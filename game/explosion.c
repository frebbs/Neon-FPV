/* =============================================================================
 * game/explosion.c: a blast in the world (see explosion.h)
 *
 * THE RULES. Everything in reach takes damage falling off in a straight
 * line from 'damage' at the heart to none at 'radius', measured to the
 * nearest point of its box (a big brute is reached as soon as its edge is).
 * A wall between the blast and a thing shelters it: a level trace from the
 * heart to the thing's middle and to its top; either clear is enough. The
 * monsters take it through monster_hurt with a push away from the heart;
 * the player takes it (a share tune.blast_self_share of it from their own
 * blast, as in Quake) and is thrown (tune.blast_push: a rocket jump). A
 * barrel in reach is lit and goes off a moment later (tune.barrel_chain_delay,
 * longer the farther it was): a row of barrels goes off one by one.
 *
 * WHAT IT LOOKS LIKE. Fireballs, smoke, debris that bounces on the floor
 * below, sparks and embers, a shock ring along that floor (the effects,
 * from fx_rng); a flash of light (hazards_flash); a screen shake by the
 * distance to the player; and EVT_EXPLOSION for the sound, its value the
 * distance in metres (the sound is quieter far away: game/sound_pick.c).
 *
 * 'pos' should be a little off any surface (a rocket's blast is set back
 * from the wall it struck): a heart inside a brush is sheltered from all.
 * ============================================================================= */
#include "game/explosion.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"
#include "game/combat.h"
#include "game/world.h"

/* 1 at the heart, falling in a straight line to 0 at 'radius'. */
static float falloff(float dist, float radius)
{
    return SDL_clamp(1.0f - dist / SDL_max(radius, 0.001f), 0.0f, 1.0f);
}

/* The distance from 'p' to the nearest point of the box lo..hi (0 inside it). */
static float box_distance(Vec3 p, Vec3 lo, Vec3 hi)
{
    const Vec3 q = vec3(SDL_clamp(p.x, lo.x, hi.x), SDL_clamp(p.y, lo.y, hi.y), SDL_clamp(p.z, lo.z, hi.z));
    return vec3_length(vec3_sub(p, q));
}

/* A line of open air from the heart to 'to' (no brush in the way). */
static bool open_line(const Level *l, Vec3 from, Vec3 to)
{
    Trace3 t;
    level_trace(l, from, to, vec3(0, 0, 0), &t);
    return !t.start_solid && t.fraction >= 0.999f;
}

/* The heart reaches the box lo..hi: to its middle, or to near its top. */
static bool reaches(const Level *l, Vec3 from, Vec3 lo, Vec3 hi)
{
    const Vec3 mid = vec3_scale(vec3_add(lo, hi), 0.5f);
    return open_line(l, from, mid) || open_line(l, from, vec3(mid.x, hi.y - 0.1f, mid.z));
}

/* The way from the heart to 'to', flat, length 1 (straight up close to the heart: any way will do). */
static Vec3 away(Vec3 from, Vec3 to)
{
    return vec3_normalise(vec3(to.x - from.x, 0.0f, to.z - from.z), vec3(0, 0, 1));
}

static void hurt_monsters(World *w, Vec3 pos, float radius, float damage)
{
    for (int i = 0; i < MONSTER_MAX; i++) {
        Monster *m = &w->monsters[i];
        if (!monster_alive(m)) continue;
        Vec3 lo, hi;
        monster_box(m, &lo, &hi);
        const int amount = (int)(damage * falloff(box_distance(pos, lo, hi), radius) + 0.5f);
        if (amount <= 0 || !reaches(&w->level, pos, lo, hi)) continue;
        if (monster_hurt(m, amount, away(pos, vec3_scale(vec3_add(lo, hi), 0.5f)), &w->rng)) {
            combat_monster_killed(w, m);
        } else {
            world_emit(w, EVT_MONSTER_PAIN, amount);
        }
    }
}

static void hurt_player(World *w, Vec3 pos, float radius, float damage, BlastSource source)
{
    Player *p = &w->player;
    if (w->dead) return;
    const Vec3 c = pmove_centre(p->pos, p->crouched), h = pmove_half(p->crouched);
    const Vec3 lo = vec3_sub(c, h), hi = vec3_add(c, h);
    const float near = falloff(box_distance(pos, lo, hi), radius);
    if (near <= 0.0f || !reaches(&w->level, pos, lo, hi)) return;
    const float share = source == BLAST_PLAYER ? tune.blast_self_share : 1.0f;
    /* Thrown away from the heart and a little up, even when it does no harm. */
    const Vec3 dir = vec3_normalise(vec3_add(vec3_sub(c, pos), vec3(0, 0.5f, 0)), vec3(0, 1, 0));
    p->vel = vec3_add(p->vel, vec3_scale(dir, tune.blast_push * near));
    combat_hurt_player(w, (int)(damage * share * near + 0.5f));
}

static void light_barrels(World *w, Vec3 pos, float radius)
{
    for (int i = 0; i < BARREL_MAX; i++) {
        const Barrel *b = &w->hazards.barrels[i];
        if (!b->active) continue;
        const float dist = SDL_max(0.0f, vec3_length(vec3_sub(barrel_centre(b), pos)) - tune.barrel_half_width);
        if (dist > radius || !open_line(&w->level, pos, barrel_centre(b))) continue;
        barrel_ignite(w, i, tune.barrel_chain_delay * (0.5f + dist / SDL_max(radius, 0.001f)));
    }
}

/* The floor under the heart (EFFECT_NO_FLOOR when there is none within 30 m). */
static float floor_below(const Level *l, Vec3 pos)
{
    Trace3 t;
    level_trace(l, pos, vec3_add(pos, vec3(0, -30.0f, 0)), vec3(0, 0, 0), &t);
    return (!t.start_solid && t.fraction < 1.0f) ? t.end.y : EFFECT_NO_FLOOR;
}

/* A random way out, weighted upwards (a blast throws more up than down). */
static Vec3 up_dir(Rng *rng, float lift)
{
    const Vec3 v = vec3(rng_float_range(rng, -1, 1), rng_float_range(rng, -0.3f, 1.0f) + lift, rng_float_range(rng, -1, 1));
    return vec3_normalise(v, vec3(0, 1, 0));
}

static void blast_effects(World *w, Vec3 pos, float radius)
{
    Effects *e = &w->effects;
    Rng *rng = &w->fx_rng;
    const float k = radius / 6.0f;   /* the tuned sizes are for a blast of 6 m */
    const float floor_y = floor_below(&w->level, pos);
    Effect *heart = effects_spawn(e, EFFECT_FIREBALL, pos, vec3(0, 0.5f, 0), rng);
    heart->size *= 1.5f * k;
    for (int i = 0; i < tune.blast_fireballs; i++) {
        const Vec3 dir = up_dir(rng, 0.2f);
        const Vec3 at = vec3_add(pos, vec3_scale(dir, radius * 0.08f));
        Effect *f = effects_spawn(e, EFFECT_FIREBALL, at, vec3_scale(dir, tune.effect_speed[EFFECT_FIREBALL] * k * rng_float_range(rng, 0.3f, 1.0f)), rng);
        f->size *= k * rng_float_range(rng, 0.6f, 1.1f);
    }
    for (int i = 0; i < tune.blast_smoke; i++) {
        const Vec3 dir = up_dir(rng, 0.6f);
        Effect *s = effects_spawn(e, EFFECT_SMOKE, vec3_add(pos, vec3_scale(dir, radius * 0.1f)),
                                  vec3_scale(dir, tune.effect_speed[EFFECT_SMOKE] * k * rng_float_range(rng, 0.5f, 1.2f)), rng);
        s->size *= k * 0.9f;
        s->life *= rng_float_range(rng, 1.0f, 1.5f);
    }
    for (int i = 0; i < tune.blast_debris; i++) {
        Effect *d = effects_spawn(e, EFFECT_DEBRIS, pos, vec3_scale(up_dir(rng, 0.5f), tune.effect_speed[EFFECT_DEBRIS] * rng_float_range(rng, 0.4f, 1.0f)), rng);
        d->floor_y = floor_y;
    }
    effects_burst(e, EFFECT_SPARK, pos, vec3(0, 1, 0), tune.blast_sparks, rng);
    effects_burst(e, EFFECT_EMBER, pos, vec3(0, 1, 0), tune.blast_sparks / 2, rng);
    if (floor_y > EFFECT_NO_FLOOR && pos.y - floor_y < radius * 0.5f) {
        Effect *ring = effects_spawn(e, EFFECT_SHOCKWAVE, vec3(pos.x, floor_y + 0.04f, pos.z), vec3(0, 0, 0), rng);
        ring->size = radius * tune.blast_ring_reach;
    }
}

void explosion_blast(World *w, Vec3 pos, float radius, float damage, BlastSource source)
{
    if (radius <= 0.0f) return;
    blast_effects(w, pos, radius);
    hazards_flash(w, pos, radius);
    hurt_monsters(w, pos, radius, damage);
    hurt_player(w, pos, radius, damage, source);
    light_barrels(w, pos, radius);
    const float dist = vec3_length(vec3_sub(world_eye(w, 1.0f), pos));
    const float shake = tune.blast_shake * falloff(dist, tune.blast_shake_range);
    if (shake > 0.0f) shake_add(&w->shake, shake, 1.0f);
    world_emit(w, EVT_EXPLOSION, (int)dist);
}
