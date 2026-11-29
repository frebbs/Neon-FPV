/* =============================================================================
 * game/monster.c: the zombie, and what every kind shares (see monster.h)
 *
 * Each tick its MIND picks what the body asks for (a MoveCmd, as the
 * player's keys would), then pmove_tick moves the body exactly as it moves
 * the player: the same box, the same steps and slopes, the same falls.
 *
 * Finding the way (CHASE):
 *   1. where it stands and where the player stands, as nav nodes;
 *   2. a few times a second (tune.zombie_repath) it asks the nav for the
 *      flow field to the player's node (nav3d_flow: shared by every monster,
 *      run again only when the player has moved to another node);
 *   3. if a straight walk to the player is safe (nav3d_line: linked nodes all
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
 *
 * The other kinds use the same pieces (game/monster_mind.h), each with its
 * own numbers (monster_stats); their own moves are in game/monster_kinds.c
 * and game/monster_drone.c. This file picks which mind runs (monster_tick).
 * ============================================================================= */
#include "game/monster.h"
#include "game/monster_mind.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"

/* The body's own measures and the method's numbers (not design): */
enum { LOOKAHEAD = 10 };                     /* flow nodes looked ahead for a straight walk */
static const float EYE_SHARE = 0.85f;        /* its eyes this share of its box's height above its feet */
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

MonsterStats monster_stats(MonsterKind kind)
{
    MonsterStats s;
    if (kind <= MONSTER_ZOMBIE || kind >= MONSTER_KIND_COUNT) {
        s = (MonsterStats){
            .health = tune.zombie_health, .speed = tune.zombie_speed, .turn_rate = tune.zombie_turn_rate,
            .reach = tune.zombie_reach, .damage = tune.zombie_damage, .windup = tune.zombie_windup,
            .recover = tune.zombie_recover, .cooldown = tune.zombie_attack_cooldown,
            .pain_time = tune.zombie_pain_time, .pain_chance = tune.zombie_pain_chance,
            .points = tune.zombie_points, .half_width = pmove_half(false).x, .height = 2.0f * pmove_half(false).y,
        };
    } else {
        const int k = (int)kind - 1;   /* the kind_* rows start with the stalker */
        s = (MonsterStats){
            .health = tune.kind_health[k], .speed = tune.kind_speed[k], .turn_rate = tune.kind_turn_rate[k],
            .reach = tune.kind_reach[k], .damage = tune.kind_damage[k], .windup = tune.kind_windup[k],
            .recover = tune.kind_recover[k], .cooldown = tune.kind_cooldown[k],
            .pain_time = tune.kind_pain_time[k], .pain_chance = tune.kind_pain_chance[k],
            .points = tune.kind_points[k], .half_width = tune.kind_box_half_width[k],
            .height = tune.kind_box_height[k],
        };
    }
    s.eye = kind == MONSTER_DRONE ? 0.5f * s.height : EYE_SHARE * s.height;
    return s;
}

void monster_spawn(Monster *m, MonsterKind kind, Vec3 feet, float yaw)
{
    SDL_memset(m, 0, sizeof *m);
    m->active = true;
    m->kind = (kind >= 0 && kind < MONSTER_KIND_COUNT) ? kind : MONSTER_ZOMBIE;
    m->health = monster_stats(m->kind).health;
    m->strafe = 1.0f;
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
    /* The walkers' boxes stand on their feet, as tall as their kind; the drone's hangs round its middle. */
    const MonsterStats s = monster_stats(m->kind);
    const Vec3 h = vec3(s.half_width, 0.5f * s.height, s.half_width);
    const Vec3 c = vec3_add(m->body.pos, vec3(0.0f, h.y, 0.0f));
    *mins = vec3_sub(c, h);
    *maxs = vec3_add(c, h);
}

void mind_set_state(Monster *m, MonsterState s)
{
    m->state = s;
    m->state_time = 0.0f;
    m->stunned = false;
}

float mind_flat_distance(Vec3 a, Vec3 b)
{
    return SDL_sqrtf((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z));
}

float mind_yaw_to(Vec3 from, Vec3 to)
{
    return SDL_atan2f(to.x - from.x, to.z - from.z);
}

bool mind_sees(const Monster *m, const Level *l, Vec3 target)
{
    Trace3 t;
    level_trace(l, vec3_add(m->body.pos, vec3(0.0f, monster_stats(m->kind).eye, 0.0f)), vec3_add(target, vec3(0.0f, CHEST, 0.0f)),
                vec3(0, 0, 0), &t);
    return t.fraction >= 1.0f;
}

static bool in_reach(const Monster *m, Vec3 target)
{
    const float reach = monster_stats(m->kind).reach;
    return reach > 0.0f && mind_flat_distance(m->body.pos, target) <= reach && SDL_fabsf(target.y - m->body.pos.y) <= REACH_HEIGHT;
}

void mind_turn_towards(Monster *m, float want, float dt)
{
    const float most = monster_stats(m->kind).turn_rate * dt;
    m->body.yaw = angle_delta(0.0f, m->body.yaw + SDL_clamp(angle_delta(m->body.yaw, want), -most, most));
}

/* Walks towards 'aim': turns to face it, and asks to go straight there at
 * the shambling pace (it lurches with its stride), slower while it still
 * faces away. The command is split into ahead and sideways along its yaw. */
void mind_walk_to(Monster *m, Vec3 aim, float dt, MoveCmd *cmd)
{
    float want = mind_yaw_to(m->body.pos, aim);
    if (m->steer_time > 0.0f) want += m->steer;
    mind_turn_towards(m, want, dt);
    const float diff = angle_delta(m->body.yaw, want);
    const float lurch = 1.0f + tune.zombie_lurch * SDL_sinf(2.0f * m->walk);
    const float facing = 1.0f - tune.zombie_turn_slow * (1.0f - SDL_max(0.0f, SDL_cosf(diff)));
    const float pace = monster_stats(m->kind).speed / tune.move_speed * lurch * facing;
    cmd->forward = pace * SDL_cosf(diff);
    cmd->side = pace * SDL_sinf(diff);
}

/* Hardly moved for a while: veer aside for a moment, to the side the dice
 * say, if the nav says the ground that way is walkable (never off a bridge). */
static void check_stuck(Monster *m, const Nav3d *nav, Rng *rng, float dt)
{
    m->steer_time = SDL_max(0.0f, m->steer_time - dt);
    m->stuck_clock += dt;
    if (m->stuck_clock < tune.zombie_stuck_time) return;
    const float moved = mind_flat_distance(m->body.pos, m->stuck_from);
    m->stuck_clock = 0.0f;
    m->stuck_from = m->body.pos;
    if (moved >= STUCK_SHARE * monster_stats(m->kind).speed * tune.zombie_stuck_time) return;
    const float side = (rng_u32(rng) & 1u) ? 1.0f : -1.0f;
    const float base = mind_yaw_to(m->body.pos, m->aim);
    m->path_clock = 0.0f;
    m->goal_for = -1;   /* look for the way again */
    for (int i = 0; i < 2; i++) {
        const float steer = side * (i == 0 ? 1.0f : -1.0f) * tune.zombie_veer;
        const Vec3 probe = vec3_add(m->body.pos, vec3(SDL_sinf(base + steer) * VEER_PROBE, 0.0f,
                                                      SDL_cosf(base + steer) * VEER_PROBE));
        if (nav == NULL || nav3d_line(nav, m->node, m->body.pos, probe, -1)) {
            m->steer = steer;
            m->steer_time = tune.zombie_veer_time;
            return;
        }
    }
}

/* Where to walk now (see the file's comment): the player, or the furthest
 * node down the flow (to its goal) it can walk to straight. No way on (at
 * its goal, or no way known): its own place, to wait there. */
static Vec3 choose_aim(const Monster *m, const Nav3d *nav, Vec3 target)
{
    if (nav == NULL || !nav->built || m->node < 0) return target;   /* off the map: straight at it */
    const Vec3 pos = m->body.pos;
    if (m->player_node >= 0 && nav3d_line(nav, m->node, pos, target, m->player_node)) return target;
    if (m->goal < 0 || nav->flow_target != m->goal || nav3d_walk(nav, m->node) >= NAV3D_FAR) return pos;
    int u = m->node, best = -1;
    for (int k = 0; k < LOOKAHEAD; k++) {
        const int v = nav3d_downhill(nav, u);
        if (v < 0) break;
        if (nav3d_line(nav, m->node, pos, nav3d_pos(nav, v), v)) best = v;
        u = v;
    }
    if (best < 0) best = nav3d_downhill(nav, m->node);   /* not even one in a straight line: the next */
    return best < 0 ? pos : nav3d_pos(nav, best);
}

/* Where it stands and where the player stands, as nav nodes, and (a few
 * times a second) its GOAL: the player's node, or, when there is no way
 * from here to there, the node it can reach nearest the player (it goes as
 * near as it can and waits). The player's node: the one under the feet, or
 * the nearest within NEAR_RADIUS (in the air, on a spot the grid lacks), or
 * the last one known. */
/* True when the goal was chosen for a player's place too far from where
 * the player is now: further than tune.zombie_goal_slack of the way between
 * monster and player (sideways), or a step up or down. A near monster
 * follows every move; a far one keeps its way a while, and the walking map
 * is searched again less often (each new search must reach the furthest
 * monster that asks for it). */
static bool goal_stale(const Monster *m, const Nav3d *nav, Vec3 target)
{
    if (m->goal < 0 || m->goal_for < 0) return true;
    if (m->player_node == m->goal_for) return false;
    const Vec3 was = nav3d_pos(nav, m->goal_for), now = nav3d_pos(nav, m->player_node);
    if (SDL_fabsf(was.y - now.y) > tune.step_height) return true;
    const float moved = mind_flat_distance(was, now);
    return moved > tune.zombie_goal_slack * mind_flat_distance(m->body.pos, target);
}

void mind_find_way(Monster *m, Nav3d *nav, Vec3 target, float dt)
{
    const int here = nav3d_find(nav, m->body.pos, FIND_BELOW);
    if (here >= 0 && (m->body.on_ground || m->node < 0)) m->node = here;
    int player = nav3d_find(nav, target, TARGET_BELOW);
    if (player < 0) player = nav3d_nearest(nav, target, NEAR_RADIUS);
    if (player >= 0) m->player_node = player;
    m->path_clock -= dt;
    if (m->path_clock <= 0.0f && m->player_node >= 0) {
        m->path_clock = tune.zombie_repath;
        if (goal_stale(m, nav, target)) {
            m->goal_for = m->player_node;
            m->goal = m->player_node;
        }
    }
    if (m->goal >= 0) {   /* shared: another monster may have led it elsewhere */
        nav3d_select(nav, m->goal);
        nav3d_reach(nav, m->node);   /* the search only as far as this monster (and the tick's budget) */
        /* No way to the player: as near as it can get instead. Asked only
         * once the search has truly finished (nav3d_known), not while a
         * budgeted search is still on its way here. */
        const bool no_way = m->node >= 0 && nav3d_known(nav, m->node) && nav3d_walk(nav, m->node) >= NAV3D_FAR;
        if (no_way && m->goal == m->goal_for) m->goal = nav3d_nearest_reachable(nav, m->node, target);
    }
}

/* CHASE: find the way, walk it; near enough and seeing the player: swing. */
void mind_chase(Monster *m, const Level *l, Nav3d *nav, Vec3 target, Rng *rng, float dt, MoveCmd *cmd,
                MonsterTick *out)
{
    if (nav != NULL && nav->built) mind_find_way(m, nav, target, dt);
    m->sees = mind_sees(m, l, target);
    if (m->sees && in_reach(m, target) && m->attack_clock <= 0.0f) {
        mind_set_state(m, MONSTER_ATTACK);
        m->struck = false;
        m->attack_clock = monster_stats(m->kind).cooldown;
        out->swung = true;
        return;
    }
    check_stuck(m, nav, rng, dt);
    m->aim = choose_aim(m, nav, target);
    const bool close = m->sees && mind_flat_distance(m->body.pos, target) < monster_stats(m->kind).reach * CLOSE;
    if (close || mind_flat_distance(m->aim, m->body.pos) < ARRIVED) {
        mind_turn_towards(m, mind_yaw_to(m->body.pos, target), dt);   /* there: face the player, wait for the swing */
        return;
    }
    mind_walk_to(m, m->aim, dt, cmd);
}

/* ATTACK: it stands and faces the player; at the end of the wind-up the
 * blow lands if the player is still in reach and in sight; then a pause. */
static void attack(Monster *m, const Level *l, Vec3 target, bool target_alive, float dt, MonsterTick *out)
{
    const MonsterStats s = monster_stats(m->kind);
    mind_turn_towards(m, mind_yaw_to(m->body.pos, target), dt);
    if (!m->struck && m->state_time >= s.windup) {
        m->struck = true;
        if (target_alive && in_reach(m, target) && mind_sees(m, l, target)) out->damage = s.damage;
    }
    if (m->state_time >= s.windup + s.recover) mind_set_state(m, MONSTER_CHASE);
}

/* CHASE, by kind: each kind's own mind (the zombie's is mind_chase). */
static void chase_by_kind(Monster *m, const Level *l, Nav3d *nav, Vec3 target, Rng *rng, float dt, MoveCmd *cmd,
                          MonsterTick *out)
{
    switch (m->kind) {
    case MONSTER_STALKER: stalker_chase(m, l, nav, target, rng, dt, cmd, out); break;
    case MONSTER_SPITTER: spitter_chase(m, l, nav, target, rng, dt, cmd, out); break;
    case MONSTER_BRUTE:   brute_chase(m, l, nav, target, rng, dt, cmd, out); break;
    case MONSTER_DRONE:   drone_chase(m, l, target, dt, out); break;
    case MONSTER_ZOMBIE:
    case MONSTER_KIND_COUNT:
    default:              mind_chase(m, l, nav, target, rng, dt, cmd, out); break;
    }
}

/* The mind: what the state does this tick, and which state comes next. */
static void think(Monster *m, const Level *l, Nav3d *nav, Vec3 target, bool target_alive, Rng *rng, float dt,
                  MoveCmd *cmd, MonsterTick *out)
{
    switch (m->state) {
    case MONSTER_CHASE:
        if (target_alive) {
            chase_by_kind(m, l, nav, target, rng, dt, cmd, out);
        } else {
            m->sees = false;   /* nobody to hunt: it stands (a drone hovers) */
        }
        break;
    case MONSTER_ATTACK:
        attack(m, l, target, target_alive, dt, out);
        break;
    case MONSTER_LEAP:
        stalker_leap(m, target, target_alive, dt, out);
        break;
    case MONSTER_CHARGE:
        brute_charge(m, nav, target, target_alive, dt, cmd, out);
        break;
    case MONSTER_SHOOT:
        mind_shoot(m, l, target, target_alive, dt, out);
        break;
    case MONSTER_PAIN:
        if (m->state_time >= (m->stunned ? tune.brute_stun_time : monster_stats(m->kind).pain_time)) {
            mind_set_state(m, MONSTER_CHASE);
        }
        break;
    case MONSTER_DYING:
        if (m->state_time >= tune.zombie_dying_time) mind_set_state(m, MONSTER_DEAD);
        break;
    case MONSTER_DEAD:
        break;
    }
}

void monster_tick(Monster *m, const Level *l, Nav3d *nav, Vec3 target, bool target_alive, Rng *rng, float dt,
                  MonsterTick *out)
{
    SDL_memset(out, 0, sizeof *out);
    Player *b = &m->body;
    b->prev_pos = b->pos;
    b->prev_yaw = b->yaw;
    b->prev_eye = b->eye;
    m->prev_walk = m->walk;
    m->state_time += dt;
    m->attack_clock = SDL_max(0.0f, m->attack_clock - dt);
    m->special_clock = SDL_max(0.0f, m->special_clock - dt);
    m->hurt_flash = SDL_max(0.0f, m->hurt_flash - tune.zombie_flash_fade * dt);
    m->knock = vec3_scale(m->knock, SDL_max(0.0f, 1.0f - tune.zombie_flash_fade * dt));
    MoveCmd cmd = { 0 };
    think(m, l, nav, target, target_alive, rng, dt, &cmd, out);
    if (m->kind == MONSTER_DRONE) {
        drone_move(m, l, target, target_alive, rng, dt);   /* it flies (or falls): no pmove */
        if (monster_alive(m)) m->walk += tune.drone_bob_rate * dt;   /* its bob */
    } else {
        pmove_tick(b, l, &cmd, dt);   /* the dead too: a body falls and slides to rest */
        if (monster_alive(m)) m->walk += pmove_ground_speed(b) * tune.zombie_stride * dt;
    }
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
    /* A push with no flat part (the lava's, straight up) counts as from ahead: it falls back. */
    const Vec3 back = vec3(-SDL_sinf(m->body.yaw), 0.0f, -SDL_cosf(m->body.yaw));
    m->hit_dir = vec3_normalise(vec3(dir.x, 0.0f, dir.z), back);
    m->hit_damage = amount;
    m->hit_new = true;
    m->knock = vec3_scale(vec3(dir.x, 0.0f, dir.z), (float)amount * tune.zombie_knockback);
    if (m->state != MONSTER_CHARGE) m->body.vel = vec3_add(m->body.vel, m->knock);   /* a charge is not stopped */
    m->path_clock = 0.0f;   /* pushed off its way: look again */
    m->goal_for = -1;
    if (m->health <= 0) {
        m->death_damage = amount;
        m->death_dir = m->hit_dir;
        m->death_from = m->state;
        m->gibbed = amount >= tune.gib_damage[m->kind];
        mind_set_state(m, MONSTER_DYING);
        return true;
    }
    /* The dice are thrown on every hit, so the game's randomness moves on the same however it ends. */
    const bool staggers = rng_float01(rng) < monster_stats(m->kind).pain_chance;
    /* In the air (a leap) or charging, a hit does not stop it. */
    if (staggers && m->state != MONSTER_LEAP && m->state != MONSTER_CHARGE) mind_set_state(m, MONSTER_PAIN);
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
        if (!monster_alive(&monsters[i]) || monsters[i].kind == MONSTER_DRONE) continue;   /* drones fly over */
        for (int j = i + 1; j < count; j++) {
            if (monster_alive(&monsters[j]) && monsters[j].kind != MONSTER_DRONE) push_apart(&monsters[i].body, &monsters[j].body, l, 1.0f);
        }
        if (player != NULL) push_apart(&monsters[i].body, player, l, -1.0f);
    }
}
