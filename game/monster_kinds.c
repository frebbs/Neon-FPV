/* =============================================================================
 * game/monster_kinds.c: the minds of the stalker, the spitter and the brute
 * (see monster.h), and the SHOOT state the spitter shares with the drone
 *
 * Each kind walks the nav as the zombie does (mind_chase in monster.c), and
 * adds one move of its own, which starts from CHASE when the player is seen
 * at the right range and its special_clock has run out:
 *   - STALKER, LEAP: it jumps on a ballistic arc aimed to land on the
 *     player's feet; the first tick its box touches the player's, the claws
 *     hurt (once a leap); once down it crouches for tune.stalker_land_time.
 *   - SPITTER, SHOOT: from tune.spitter_near to tune.spitter_far it stands
 *     its ground and spits; nearer it backs away (only onto ground the nav
 *     says is walkable); further, or out of sight, it closes in.
 *   - BRUTE, CHARGE: it locks the flat direction to the player and runs
 *     straight along it. Hitting the player ends it (heavy damage and a
 *     throw, MonsterTick.push); being stopped (a wall, a crate) stuns it
 *     (PAIN for tune.brute_stun_time); the edge of walkable ground (lava, a
 *     drop) stops it before it goes over; it lasts tune.brute_charge_time.
 * Pure, like the rest of the monster: only the Monster and the 'out' given.
 * ============================================================================= */
#include "game/monster_mind.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"
#include "game/projectile.h"   /* the kinds of shot */

/* The method's numbers (not design): */
static const float CHEST = 0.9f;          /* a shot aims this far above the player's feet, metres */
static const float MOUTH_AHEAD = 0.4f;    /* a shot leaves this far ahead of the eyes, metres */
static const float LEAP_HEIGHT = 1.5f;    /* it leaps only at a player at most this far above or below */
static const float MIN_FLIGHT = 0.25f;    /* an arc lasts at least this many seconds */
static const float TOUCH = 0.15f;         /* boxes this near count as touching, metres */
static const float LEAP_MOST = 3.0f;      /* a leap that has not landed by now is over, seconds */
static const float LEAVE_TIME = 0.1f;     /* a leap is in the air at least this long, seconds */
static const float CHARGE_START = 0.3f;   /* a charge is up to speed after this, seconds */
static const float STOPPED_SHARE = 0.35f; /* slower than this share of its speed along the line: stopped */
static const float EDGE_PROBE = 1.2f;     /* a charge looks this far ahead for the edge of walkable ground */
static const float BACK_PROBE = 1.0f;     /* backing away looks this far behind */
static const float FIND_BELOW = 0.6f;     /* its nav node is at most this far under its feet */

/* The flat direction from 'from' to 'to' (length 1; north when on top). */
static Vec3 flat_dir(Vec3 from, Vec3 to)
{
    return vec3_normalise(vec3(to.x - from.x, 0.0f, to.z - from.z), vec3(0, 0, 1));
}

/* The velocity that throws a point from 'from' to land on 'to', going
 * sideways at 'flat_speed', falling at 'gravity': the time of flight is the
 * flat distance over that speed, and the rise is what makes up for the fall
 * in that time (y = vy t - g t^2 / 2). */
static Vec3 ballistic(Vec3 from, Vec3 to, float flat_speed, float gravity)
{
    const float d = mind_flat_distance(from, to);
    const float t = SDL_max(MIN_FLIGHT, d / flat_speed);
    const Vec3 dir = flat_dir(from, to);
    const float vy = (to.y - from.y) / t + 0.5f * gravity * t;
    return vec3(dir.x * d / t, vy, dir.z * d / t);
}

/* The monster's box and the player's (standing at 'target') touch. */
static bool touches_player(const Monster *m, Vec3 target)
{
    Vec3 lo, hi;
    monster_box(m, &lo, &hi);
    const Vec3 c = pmove_centre(target, false), h = pmove_half(false);
    return lo.x <= c.x + h.x + TOUCH && hi.x >= c.x - h.x - TOUCH && lo.y <= c.y + h.y + TOUCH &&
           hi.y >= c.y - h.y - TOUCH && lo.z <= c.z + h.z + TOUCH && hi.z >= c.z - h.z - TOUCH;
}

/* ---- The stalker ---------------------------------------------------------------- */

void stalker_chase(Monster *m, const Level *l, Nav3d *nav, Vec3 target, Rng *rng, float dt, MoveCmd *cmd,
                   MonsterTick *out)
{
    mind_chase(m, l, nav, target, rng, dt, cmd, out);
    if (m->state != MONSTER_CHASE || !m->sees || !m->body.on_ground || m->special_clock > 0.0f) return;
    const float d = mind_flat_distance(m->body.pos, target);
    if (d < tune.stalker_leap_min || d > tune.stalker_leap_max) return;
    if (SDL_fabsf(target.y - m->body.pos.y) > LEAP_HEIGHT) return;
    Vec3 v = ballistic(m->body.pos, target, tune.stalker_leap_speed, tune.gravity);
    v.y = SDL_min(v.y, tune.stalker_leap_up_max);
    mind_set_state(m, MONSTER_LEAP);
    m->lock_dir = flat_dir(m->body.pos, target);
    m->body.yaw = mind_yaw_to(m->body.pos, target);
    m->body.vel = v;
    m->struck = false;
    m->landed = false;
    *cmd = (MoveCmd){ 0 };   /* in the air it only flies */
    out->leapt = true;
}

void stalker_leap(Monster *m, Vec3 target, bool target_alive, float dt, MonsterTick *out)
{
    (void)dt;
    if (!m->landed) {
        if (!m->struck && target_alive && touches_player(m, target)) {
            m->struck = true;
            out->damage = tune.stalker_leap_damage;
        }
        if ((m->state_time >= LEAVE_TIME && m->body.on_ground) || m->state_time >= LEAP_MOST) {
            m->landed = true;
            m->state_time = 0.0f;   /* from here it counts the crouch */
        }
        return;
    }
    if (m->state_time >= tune.stalker_land_time) {
        mind_set_state(m, MONSTER_CHASE);
        m->special_clock = tune.stalker_leap_cooldown;
    }
}

/* ---- The spitter and the drone's SHOOT ------------------------------------------ */

/* The shot leaves: acid on its arc from the spitter's mouth, a bolt straight
 * from the drone's middle to the player's eye. */
static void fire(Monster *m, Vec3 target, MonsterTick *out)
{
    const MonsterStats s = monster_stats(m->kind);
    const Vec3 ahead = vec3(SDL_sinf(m->body.yaw) * MOUTH_AHEAD, 0.0f, SDL_cosf(m->body.yaw) * MOUTH_AHEAD);
    const Vec3 from = vec3_add(vec3_add(m->body.pos, vec3(0.0f, s.eye, 0.0f)), ahead);
    out->fired = true;
    out->shot_from = from;
    if (m->kind == MONSTER_DRONE) {
        const Vec3 eye = vec3_add(target, vec3(0.0f, tune.eye_height, 0.0f));
        out->shot_kind = PROJECTILE_BOLT;
        out->shot_vel = vec3_scale(vec3_normalise(vec3_sub(eye, from), vec3(0, 0, 1)), tune.projectile_speed[PROJECTILE_BOLT]);
    } else {
        out->shot_kind = PROJECTILE_ACID;
        out->shot_vel = ballistic(from, vec3_add(target, vec3(0.0f, CHEST, 0.0f)), tune.projectile_speed[PROJECTILE_ACID],
                                  tune.projectile_gravity[PROJECTILE_ACID]);
    }
}

void mind_shoot(Monster *m, const Level *l, Vec3 target, bool target_alive, float dt, MonsterTick *out)
{
    const MonsterStats s = monster_stats(m->kind);
    mind_turn_towards(m, mind_yaw_to(m->body.pos, target), dt);
    if (!m->struck && m->state_time >= s.windup) {
        m->struck = true;
        if (target_alive && mind_sees(m, l, target)) fire(m, target, out);   /* gone from sight: held */
    }
    if (m->state_time >= s.windup + s.recover) {
        mind_set_state(m, MONSTER_CHASE);
        m->special_clock = s.cooldown;
    }
}

void spitter_chase(Monster *m, const Level *l, Nav3d *nav, Vec3 target, Rng *rng, float dt, MoveCmd *cmd,
                   MonsterTick *out)
{
    const float d = mind_flat_distance(m->body.pos, target);
    m->sees = mind_sees(m, l, target);
    if (!m->sees || d > tune.spitter_far) {
        mind_chase(m, l, nav, target, rng, dt, cmd, out);   /* closes in */
        return;
    }
    if (nav != NULL && nav->built) mind_find_way(m, nav, target, dt);
    const Vec3 away = flat_dir(target, m->body.pos);
    const Vec3 probe = vec3_add(m->body.pos, vec3_scale(away, BACK_PROBE));
    if (d < tune.spitter_near && (nav == NULL || !nav->built || nav3d_line(nav, m->node, m->body.pos, probe, -1))) {
        m->aim = probe;
        mind_walk_to(m, probe, dt, cmd);   /* turns away and backs off (it turns back to shoot) */
    } else {
        mind_turn_towards(m, mind_yaw_to(m->body.pos, target), dt);   /* stands its ground */
    }
    if (m->special_clock <= 0.0f && m->body.on_ground) {
        mind_set_state(m, MONSTER_SHOOT);
        m->struck = false;
    }
}

/* ---- The brute ------------------------------------------------------------------ */

void brute_chase(Monster *m, const Level *l, Nav3d *nav, Vec3 target, Rng *rng, float dt, MoveCmd *cmd,
                 MonsterTick *out)
{
    mind_chase(m, l, nav, target, rng, dt, cmd, out);
    if (m->state != MONSTER_CHASE || !m->sees || !m->body.on_ground || m->special_clock > 0.0f) return;
    const float d = mind_flat_distance(m->body.pos, target);
    if (d < tune.brute_charge_min || d > tune.brute_charge_max) return;
    /* Only where the nav says the straight run is all walkable (no lava, no drop). */
    if (nav != NULL && nav->built && (m->node < 0 || !nav3d_line(nav, m->node, m->body.pos, target, -1))) return;
    mind_set_state(m, MONSTER_CHARGE);
    m->lock_dir = flat_dir(m->body.pos, target);
    m->struck = false;
    out->charged = true;
}

/* The end of a charge: back to CHASE, the next one some time off. */
static void end_charge(Monster *m)
{
    mind_set_state(m, MONSTER_CHASE);
    m->special_clock = tune.brute_charge_cooldown;
    m->attack_clock = monster_stats(m->kind).recover;
}

void brute_charge(Monster *m, Nav3d *nav, Vec3 target, bool target_alive, float dt, MoveCmd *cmd, MonsterTick *out)
{
    (void)dt;
    const Vec3 d = m->lock_dir;
    const float along = m->body.vel.x * d.x + m->body.vel.z * d.z;
    if (m->state_time >= CHARGE_START && along < STOPPED_SHARE * tune.brute_charge_speed) {
        mind_set_state(m, MONSTER_PAIN);   /* ran into something: stunned */
        m->stunned = true;
        m->special_clock = tune.brute_charge_cooldown;
        return;
    }
    if (target_alive && touches_player(m, target)) {
        out->damage = tune.brute_charge_damage;
        out->push = vec3(d.x * tune.brute_charge_push, tune.brute_charge_lift, d.z * tune.brute_charge_push);
        end_charge(m);
        return;
    }
    if (m->state_time >= tune.brute_charge_time) {
        end_charge(m);
        return;
    }
    if (nav != NULL && nav->built) {
        const int here = nav3d_find(nav, m->body.pos, FIND_BELOW);
        if (here >= 0) m->node = here;
        const Vec3 ahead = vec3_add(m->body.pos, vec3_scale(d, EDGE_PROBE));
        if (m->node >= 0 && !nav3d_line(nav, m->node, m->body.pos, ahead, -1)) {
            end_charge(m);   /* the edge of the walkable ground: it pulls up */
            return;
        }
    }
    m->body.yaw = SDL_atan2f(d.x, d.z);
    cmd->forward = SDL_min(1.0f, tune.brute_charge_speed / tune.move_speed);
}
