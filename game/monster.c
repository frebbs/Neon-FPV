/* =============================================================================
 * game/monster.c: the zombie (see monster.h)
 *
 * Each tick its MIND picks what the body asks for (a MoveCmd, as the
 * player's keys would), then pmove_tick moves the body exactly as it moves
 * the player: the same box, the same steps and slopes, the same falls.
 *
 * Finding the way (CHASE):
 *   1. where it stands and where the player stands, as nav nodes;
 *   2. a few times a second (tune.zombie_repath) it asks the nav for the
 *      flow field to the player's node (nav_flow: shared by every monster,
 *      run again only when the player has moved to another node);
 *   3. if a straight walk to the player is safe (nav_line: linked nodes all
 *      the way: no wall, no gap, no lava), it walks straight at the player;
 *   4. otherwise it follows the flow downhill a few nodes ahead and walks
 *      to the FURTHEST of them it can reach in a straight line: the corners
 *      come off the grid's zigzag, and round a wall it hugs the corner;
 *   5. if it has hardly moved for tune.zombie_stuck_time (caught on a
 *      corner, or another zombie in the way), it veers aside for a moment,
 *      but only where the nav says it can walk.
 * It turns at tune.zombie_turn_rate and walks the way it wants to go even
 * while its body is still turning (slower then), so it keeps to the path on
 * a narrow bridge.
 * ============================================================================= */
#include "game/monster.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"

/* The body's own measures and the method's numbers (not design): */
enum { LOOKAHEAD = 10 };                     /* flow nodes looked ahead for a straight walk */
static const float EYE = 1.5f;               /* its eyes above its feet, metres */
static const float CHEST = 1.2f;             /* what it looks at: the player's chest above the feet */
static const float REACH_HEIGHT = 1.2f;      /* a blow reaches a player this far above or below its feet */
static const float FIND_BELOW = 0.6f;        /* its node is at most this far under its feet */
static const float TARGET_BELOW = 3.0f;      /* the player may be in the air: its node this far under it */
static const float NEAR_RADIUS = 3.0f;       /* else the player's node is the nearest this near, metres */
static const float ARRIVED = 0.05f;          /* nearer its aim than this: it stops, metres */
static const float CLOSE = 0.6f;             /* nearer the player than this share of its reach: it stops */
static const float STUCK_SHARE = 0.25f;      /* moving less than this share of its pace: stuck */
static const float VEER_PROBE = 1.0f;        /* a veer must leave this much walkable ground ahead, metres */
static const float WALK_WRAP = 128.0f * SDL_PI_F;   /* the walk cycle is wrapped back past this */

void monster_spawn(Monster *m, MonsterKind kind, Vec3 feet, float yaw)
{
    SDL_memset(m, 0, sizeof *m);
    m->active = true;
    m->kind = (kind >= 0 && kind < MONSTER_KIND_COUNT) ? kind : MONSTER_ZOMBIE;
    m->health = tune.zombie_health;
    m->node = -1;
    m->player_node = -1;
    m->goal = -1;
    m->goal_for = -1;
    m->stuck_from = feet;
    m->aim = feet;
    pmove_spawn(&m->body, feet, yaw);
}

bool monster_alive(const Monster *m)
{
    return m->active && m->state != MONSTER_DYING && m->state != MONSTER_DEAD;
}

bool monster_gone(const Monster *m)
{
    return m->state == MONSTER_DEAD && m->state_time >= tune.zombie_corpse_time;
}

void monster_box(const Monster *m, Vec3 *mins, Vec3 *maxs)
{
    const Vec3 c = pmove_centre(m->body.pos, false), h = pmove_half(false);
    *mins = vec3_sub(c, h);
    *maxs = vec3_add(c, h);
}

static void set_state(Monster *m, MonsterState s)
{
    m->state = s;
    m->state_time = 0.0f;
}

static float flat_distance(Vec3 a, Vec3 b)
{
    return SDL_sqrtf((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z));
}

/* The yaw that looks from 'from' to 'to' (0 north, a quarter turn east). */
static float yaw_to(Vec3 from, Vec3 to)
{
    return SDL_atan2f(to.x - from.x, to.z - from.z);
}

/* A clear line from its eyes to the player's chest. */
static bool sees_target(const Monster *m, const Level *l, Vec3 target)
{
    Trace3 t;
    level_trace(l, vec3_add(m->body.pos, vec3(0.0f, EYE, 0.0f)), vec3_add(target, vec3(0.0f, CHEST, 0.0f)),
                vec3(0, 0, 0), &t);
    return t.fraction >= 1.0f;
}

static bool in_reach(const Monster *m, Vec3 target)
{
    return flat_distance(m->body.pos, target) <= tune.zombie_reach && SDL_fabsf(target.y - m->body.pos.y) <= REACH_HEIGHT;
}

/* Turns the body towards yaw 'want', at most the turn rate. */
static void turn_towards(Monster *m, float want, float dt)
{
    const float most = tune.zombie_turn_rate * dt;
    m->body.yaw = angle_delta(0.0f, m->body.yaw + SDL_clamp(angle_delta(m->body.yaw, want), -most, most));
}

/* Walks towards 'aim': turns to face it, and asks to go straight there at
 * the shambling pace (it lurches with its stride), slower while it still
 * faces away. The command is split into ahead and sideways along its yaw. */
static void walk_to(Monster *m, Vec3 aim, float dt, MoveCmd *cmd)
{
    float want = yaw_to(m->body.pos, aim);
    if (m->steer_time > 0.0f) want += m->steer;
    turn_towards(m, want, dt);
    const float diff = angle_delta(m->body.yaw, want);
    const float lurch = 1.0f + tune.zombie_lurch * SDL_sinf(2.0f * m->walk);
    const float facing = 1.0f - tune.zombie_turn_slow * (1.0f - SDL_max(0.0f, SDL_cosf(diff)));
    const float pace = tune.zombie_speed / tune.move_speed * lurch * facing;
    cmd->forward = pace * SDL_cosf(diff);
    cmd->side = pace * SDL_sinf(diff);
}

/* Hardly moved for a while: veer aside for a moment, to the side the dice
 * say, if the nav says the ground that way is walkable (never off a bridge). */
static void check_stuck(Monster *m, const Nav *nav, Rng *rng, float dt)
{
    m->steer_time = SDL_max(0.0f, m->steer_time - dt);
    m->stuck_clock += dt;
    if (m->stuck_clock < tune.zombie_stuck_time) return;
    const float moved = flat_distance(m->body.pos, m->stuck_from);
    m->stuck_clock = 0.0f;
    m->stuck_from = m->body.pos;
    if (moved >= STUCK_SHARE * tune.zombie_speed * tune.zombie_stuck_time) return;
    const float side = (rng_u32(rng) & 1u) ? 1.0f : -1.0f;
    const float base = yaw_to(m->body.pos, m->aim);
    m->path_clock = 0.0f;
    m->goal_for = -1;   /* look for the way again */
    for (int i = 0; i < 2; i++) {
        const float steer = side * (i == 0 ? 1.0f : -1.0f) * tune.zombie_veer;
        const Vec3 probe = vec3_add(m->body.pos, vec3(SDL_sinf(base + steer) * VEER_PROBE, 0.0f,
                                                      SDL_cosf(base + steer) * VEER_PROBE));
        if (nav == NULL || nav_line(nav, m->node, m->body.pos, probe, -1)) {
            m->steer = steer;
            m->steer_time = tune.zombie_veer_time;
            return;
        }
    }
}

/* Where to walk now (see the file's comment): the player, or the furthest
 * node down the flow (to its goal) it can walk to straight. No way on (at
 * its goal, or no way known): its own place, to wait there. */
static Vec3 choose_aim(const Monster *m, const Nav *nav, Vec3 target)
{
    if (nav == NULL || !nav->built || m->node < 0) return target;   /* off the map: straight at it */
    const Vec3 pos = m->body.pos;
    if (m->player_node >= 0 && nav_line(nav, m->node, pos, target, m->player_node)) return target;
    if (m->goal < 0 || nav->flow_target != m->goal || nav->flow[m->node] >= NAV_FAR) return pos;
    int u = m->node, best = -1;
    for (int k = 0; k < LOOKAHEAD; k++) {
        const int v = nav_downhill(nav, u);
        if (v < 0) break;
        if (nav_line(nav, m->node, pos, nav_pos(nav, v), v)) best = v;
        u = v;
    }
    if (best < 0) best = nav_downhill(nav, m->node);   /* not even one in a straight line: the next */
    return best < 0 ? pos : nav_pos(nav, best);
}

/* Where it stands and where the player stands, as nav nodes, and (a few
 * times a second) its GOAL: the player's node, or, when there is no way
 * from here to there, the node it can reach nearest the player (it goes as
 * near as it can and waits). The player's node: the one under the feet, or
 * the nearest within NEAR_RADIUS (in the air, on a spot the grid lacks), or
 * the last one known. */
static void find_way(Monster *m, Nav *nav, Vec3 target, float dt)
{
    const int here = nav_find(nav, m->body.pos, FIND_BELOW);
    if (here >= 0 && (m->body.on_ground || m->node < 0)) m->node = here;
    int player = nav_find(nav, target, TARGET_BELOW);
    if (player < 0) player = nav_nearest(nav, target, NEAR_RADIUS);
    if (player >= 0) m->player_node = player;
    m->path_clock -= dt;
    if (m->path_clock <= 0.0f && m->player_node >= 0) {
        m->path_clock = tune.zombie_repath;
        if (m->player_node != m->goal_for || m->goal < 0) {
            m->goal_for = m->player_node;
            m->goal = m->player_node;
            nav_flow(nav, m->goal);
            if (m->node >= 0 && nav->flow[m->node] >= NAV_FAR) m->goal = nav_nearest_reachable(nav, m->node, target);
        }
    }
    if (m->goal >= 0) nav_flow(nav, m->goal);   /* shared: another monster may have led it elsewhere */
}

/* CHASE: find the way, walk it; near enough and seeing the player: swing. */
static void chase(Monster *m, const Level *l, Nav *nav, Vec3 target, Rng *rng, float dt, MoveCmd *cmd,
                  MonsterTick *out)
{
    if (nav != NULL && nav->built) find_way(m, nav, target, dt);
    m->sees = sees_target(m, l, target);
    if (m->sees && in_reach(m, target) && m->attack_clock <= 0.0f) {
        set_state(m, MONSTER_ATTACK);
        m->struck = false;
        m->attack_clock = tune.zombie_attack_cooldown;
        out->swung = true;
        return;
    }
    check_stuck(m, nav, rng, dt);
    m->aim = choose_aim(m, nav, target);
    const bool close = m->sees && flat_distance(m->body.pos, target) < tune.zombie_reach * CLOSE;
    if (close || flat_distance(m->aim, m->body.pos) < ARRIVED) {
        turn_towards(m, yaw_to(m->body.pos, target), dt);   /* there: face the player, wait for the swing */
        return;
    }
    walk_to(m, m->aim, dt, cmd);
}

/* ATTACK: it stands and faces the player; at the end of the wind-up the
 * blow lands if the player is still in reach and in sight; then a pause. */
static void attack(Monster *m, const Level *l, Vec3 target, bool target_alive, float dt, MonsterTick *out)
{
    turn_towards(m, yaw_to(m->body.pos, target), dt);
    if (!m->struck && m->state_time >= tune.zombie_windup) {
        m->struck = true;
        if (target_alive && in_reach(m, target) && sees_target(m, l, target)) out->damage = tune.zombie_damage;
    }
    if (m->state_time >= tune.zombie_windup + tune.zombie_recover) set_state(m, MONSTER_CHASE);
}

void monster_tick(Monster *m, const Level *l, Nav *nav, Vec3 target, bool target_alive, Rng *rng, float dt,
                  MonsterTick *out)
{
    out->damage = 0;
    out->swung = false;
    Player *b = &m->body;
    b->prev_pos = b->pos;
    b->prev_yaw = b->yaw;
    b->prev_eye = b->eye;
    m->prev_walk = m->walk;
    m->state_time += dt;
    m->attack_clock = SDL_max(0.0f, m->attack_clock - dt);
    m->hurt_flash = SDL_max(0.0f, m->hurt_flash - tune.zombie_flash_fade * dt);
    m->knock = vec3_scale(m->knock, SDL_max(0.0f, 1.0f - tune.zombie_flash_fade * dt));
    MoveCmd cmd = { 0 };
    switch (m->state) {
    case MONSTER_CHASE:
        if (target_alive) {
            chase(m, l, nav, target, rng, dt, &cmd, out);
        } else {
            m->sees = false;   /* nobody to hunt: it stands */
        }
        break;
    case MONSTER_ATTACK:
        attack(m, l, target, target_alive, dt, out);
        break;
    case MONSTER_PAIN:
        if (m->state_time >= tune.zombie_pain_time) set_state(m, MONSTER_CHASE);
        break;
    case MONSTER_DYING:
        if (m->state_time >= tune.zombie_dying_time) set_state(m, MONSTER_DEAD);
        break;
    case MONSTER_LEAP:     /* the kinds' own states: filled in by the kinds' minds */
    case MONSTER_CHARGE:
    case MONSTER_SHOOT:
        set_state(m, MONSTER_CHASE);
        break;
    case MONSTER_DEAD:
        break;
    }
    pmove_tick(b, l, &cmd, dt);   /* the dead too: a body falls and slides to rest */
    if (monster_alive(m)) m->walk += pmove_ground_speed(b) * tune.zombie_stride * dt;
    if (m->walk > WALK_WRAP) {   /* both together, so drawing between them sees no jump */
        m->walk -= WALK_WRAP;
        m->prev_walk -= WALK_WRAP;
    }
}

bool monster_hurt(Monster *m, int amount, Vec3 dir, Rng *rng)
{
    if (!monster_alive(m)) return false;
    m->health -= amount;
    m->hurt_flash = 1.0f;
    m->knock = vec3_scale(vec3(dir.x, 0.0f, dir.z), (float)amount * tune.zombie_knockback);
    m->body.vel = vec3_add(m->body.vel, m->knock);
    m->path_clock = 0.0f;   /* pushed off its way: look again */
    m->goal_for = -1;
    if (m->health <= 0) {
        set_state(m, MONSTER_DYING);
        return true;
    }
    /* The dice are thrown on every hit, so the game's randomness moves on the same however it ends. */
    if (rng_float01(rng) < tune.zombie_pain_chance) set_state(m, MONSTER_PAIN);
    return false;
}

/* ---- Keeping bodies apart ------------------------------------------------------ */

/* Moves a body sideways by 'push', as far as it goes before a wall. A box
 * resting exactly on the floor counts as stuck in it, so then it is moved
 * a hair above (pmove sets it down again). */
static void shove(Player *b, const Level *l, Vec3 push)
{
    Vec3 c = pmove_centre(b->pos, b->crouched);
    const Vec3 h = pmove_half(b->crouched);
    Trace3 t;
    level_trace(l, c, vec3_add(c, push), h, &t);
    if (t.all_solid) {
        c.y += 2.0f * BRUSH3_TRACE_EPSILON;
        level_trace(l, c, vec3_add(c, push), h, &t);
    }
    if (!t.all_solid && t.fraction > 0.0f) b->pos = vec3_sub(t.end, vec3(0.0f, h.y, 0.0f));
}

/* Two upright boxes overlapping: each moved half the overlap apart, along
 * the axis where they overlap least. 'tie' says which way when they stand
 * exactly on top of each other. */
static void push_apart(Player *a, Player *b, const Level *l, float tie)
{
    const Vec3 ha = pmove_half(a->crouched), hb = pmove_half(b->crouched);
    if (a->pos.y >= b->pos.y + hb.y * 2.0f || b->pos.y >= a->pos.y + ha.y * 2.0f) return;   /* one above the other */
    const float dx = b->pos.x - a->pos.x, dz = b->pos.z - a->pos.z;
    const float ox = ha.x + hb.x - SDL_fabsf(dx), oz = ha.z + hb.z - SDL_fabsf(dz);
    if (ox <= 0.0f || oz <= 0.0f) return;
    Vec3 push;
    if (ox <= oz) {
        push = vec3((dx > 0.0f ? 1.0f : dx < 0.0f ? -1.0f : tie) * (ox * 0.5f + BRUSH3_TRACE_EPSILON), 0.0f, 0.0f);
    } else {
        push = vec3(0.0f, 0.0f, (dz > 0.0f ? 1.0f : dz < 0.0f ? -1.0f : tie) * (oz * 0.5f + BRUSH3_TRACE_EPSILON));
    }
    shove(a, l, vec3_scale(push, -1.0f));
    shove(b, l, push);
}

void monsters_separate(Monster *monsters, int count, Player *player, const Level *l)
{
    for (int i = 0; i < count; i++) {
        if (!monster_alive(&monsters[i])) continue;
        for (int j = i + 1; j < count; j++) {
            if (monster_alive(&monsters[j])) push_apart(&monsters[i].body, &monsters[j].body, l, 1.0f);
        }
        if (player != NULL) push_apart(&monsters[i].body, player, l, -1.0f);
    }
}
