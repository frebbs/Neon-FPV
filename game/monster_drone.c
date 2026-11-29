/* =============================================================================
 * game/monster_drone.c: the drone's mind and its flying body (see monster.h)
 *
 * The drone does not walk, so pmove does not move it. Its body (the Monster's
 * Player 'body': pos is the bottom of its small box, vel its velocity) is
 * moved here: each tick it chooses the velocity it WANTS, eases its velocity
 * towards it (tune.drone_accel), and sweeps its box (monster_box) through the
 * level's brushes with level_trace, sliding along what it meets.
 *
 * What it wants: its place is on the circle round the player at the range
 * it has now, kept within tune.drone_near .. tune.drone_far, at the player's
 * eye height + tune.drone_height, bobbing (tune.drone_bob, the phase is the
 * Monster's 'walk'). It steers back to that place (tune.drone_follow per
 * metre off) and slides along the circle (tune.drone_strafe), to its right
 * or its left ('strafe'): every tune.drone_strafe_time the dice may turn the
 * slide round, and a wall it slides into turns it at once. It needs no nav:
 * it flies over lava and gaps. Seeing the player within a half again its far
 * range, it SHOOTS (mind_shoot in monster_kinds.c: a bolt at the eye).
 * Dying, it falls (tune.gravity, its sideways speed fading) and lies where it
 * lands.
 * ============================================================================= */
#include "game/monster_mind.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"

static const float SHOOT_RANGE = 1.5f;    /* it shoots within this times tune.drone_far */
static const float WALL_NORMAL = 0.5f;    /* a surface flatter than this (|n.y| below) is a wall */

void drone_chase(Monster *m, const Level *l, Vec3 target, float dt, MonsterTick *out)
{
    (void)out;
    m->sees = mind_sees(m, l, target);
    mind_turn_towards(m, mind_yaw_to(m->body.pos, target), dt);
    const float d = mind_flat_distance(m->body.pos, target);
    if (m->sees && m->special_clock <= 0.0f && d <= tune.drone_far * SHOOT_RANGE) {
        mind_set_state(m, MONSTER_SHOOT);
        m->struck = false;
    }
}

/* The velocity it wants: back to its place round the player, and along the
 * circle. 'target_alive' false: it holds where it is, bobbing. */
static Vec3 wanted_velocity(const Monster *m, Vec3 centre, Vec3 target, bool target_alive)
{
    const float bob = tune.drone_bob * SDL_sinf(m->walk);
    if (!target_alive) return vec3(0.0f, bob * tune.drone_bob_rate * SDL_cosf(m->walk), 0.0f);
    float dx = centre.x - target.x, dz = centre.z - target.z;
    const float d = SDL_sqrtf(dx * dx + dz * dz);
    if (d > 1e-3f) {
        dx /= d;
        dz /= d;
    } else {
        dx = -SDL_sinf(m->body.yaw);   /* right above the player: out behind its own back */
        dz = -SDL_cosf(m->body.yaw);
    }
    const float range = SDL_clamp(d, tune.drone_near, tune.drone_far);
    const Vec3 place = vec3(target.x + dx * range, target.y + tune.eye_height + tune.drone_height + bob,
                            target.z + dz * range);
    Vec3 v = vec3_scale(vec3_sub(place, centre), tune.drone_follow);
    v = vec3_add(v, vec3(-dz * m->strafe * tune.drone_strafe, 0.0f, dx * m->strafe * tune.drone_strafe));
    const float speed = vec3_length(v), most = monster_stats(m->kind).speed;
    return speed > most ? vec3_scale(v, most / speed) : v;
}

/* Sweeps the box along vel * dt, sliding along what it meets (two goes, so
 * a corner does not stop it dead). True if it touched a wall. */
static bool fly(Monster *m, const Level *l, Vec3 half, float dt)
{
    bool wall = false;
    Vec3 c = vec3_add(m->body.pos, vec3(0.0f, half.y, 0.0f));
    float left = dt;
    for (int go = 0; go < 2 && left > 0.0f; go++) {
        Trace3 t;
        level_trace(l, c, vec3_add(c, vec3_scale(m->body.vel, left)), half, &t);
        if (t.all_solid) break;
        c = t.end;
        if (t.fraction >= 1.0f) break;
        left *= 1.0f - t.fraction;
        m->body.vel = vec3_sub(m->body.vel, vec3_scale(t.normal, vec3_dot(m->body.vel, t.normal)));
        if (SDL_fabsf(t.normal.y) < WALL_NORMAL) wall = true;
        if (t.normal.y >= WALL_NORMAL) m->body.on_ground = true;
    }
    m->body.pos = vec3_sub(c, vec3(0.0f, half.y, 0.0f));
    return wall;
}

void drone_move(Monster *m, const Level *l, Vec3 target, bool target_alive, Rng *rng, float dt)
{
    Vec3 lo, hi;
    monster_box(m, &lo, &hi);
    const Vec3 half = vec3_scale(vec3_sub(hi, lo), 0.5f);
    Player *b = &m->body;
    b->on_ground = false;
    b->in_lava = false;
    b->ground_material = -1;
    if (!monster_alive(m)) {
        const float keep = SDL_max(0.0f, 1.0f - tune.drone_fall_drag * dt);
        b->vel = vec3(b->vel.x * keep, b->vel.y - tune.gravity * dt, b->vel.z * keep);
        fly(m, l, half, dt);
        if (b->on_ground) b->vel = vec3(0, 0, 0);   /* down: it lies there */
        return;
    }
    const Vec3 want = wanted_velocity(m, vec3_add(b->pos, vec3(0.0f, half.y, 0.0f)), target, target_alive);
    b->vel = vec3_lerp(b->vel, want, SDL_min(1.0f, tune.drone_accel * dt));
    m->stuck_clock += dt;
    if (m->stuck_clock >= tune.drone_strafe_time) {   /* the dice are thrown on a clock: the same every game */
        m->stuck_clock = 0.0f;
        if (rng_u32(rng) & 1u) m->strafe = -m->strafe;
    }
    if (fly(m, l, half, dt)) m->strafe = -m->strafe;
}
