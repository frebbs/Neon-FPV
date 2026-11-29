/* =============================================================================
 * game/effects.c: sparks, blood, puffs and embers (see effects.h)
 *
 * A burst throws its effects out round the surface's normal: each one's way
 * is the normal plus a random direction (from the effects' own Rng), at a
 * random share of its kind's speed. Each tick they fall (or, puffs, rise
 * a little), slow down in the air, move, and age; an effect whose age has
 * reached its life is put out. How long, how fast, how big, how heavy and
 * how slowed each kind is: tune.effect_* (one column per kind).
 * An effect given a floor (a blast's debris) bounces on it, losing most of
 * its speed each time.
 * ============================================================================= */
#include "game/effects.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"

void effects_clear(Effects *e)
{
    SDL_memset(e, 0, sizeof *e);   /* sizeof *e: the whole ring, not the size of the pointer */
}

/* A random direction of length 1 (picked inside a ball, then made length 1:
 * picking inside a cube would favour the corners). */
static Vec3 random_dir(Rng *rng)
{
    for (int tries = 0; tries < 8; tries++) {
        const Vec3 v = vec3(rng_float_range(rng, -1, 1), rng_float_range(rng, -1, 1), rng_float_range(rng, -1, 1));
        const float len = vec3_length(v);
        if (len > 0.05f && len <= 1.0f) return vec3_scale(v, 1.0f / len);
    }
    return vec3(0, 1, 0);
}

void effects_burst(Effects *e, EffectKind kind, Vec3 pos, Vec3 normal, int count, Rng *rng)
{
    if (kind < 0 || kind >= EFFECT_KIND_COUNT) return;
    const Vec3 n = vec3_normalise(normal, vec3(0, 1, 0));   /* a pellet that hit nothing has no normal */
    for (int i = 0; i < count; i++) {
        Effect *f = &e->items[e->next];   /* the oldest place in the ring: reused if still in use */
        e->next = (e->next + 1) % EFFECT_MAX;
        const Vec3 dir = vec3_normalise(vec3_add(n, vec3_scale(random_dir(rng), 0.9f)), n);
        f->active = true;
        f->kind = kind;
        f->pos = f->prev_pos = vec3_add(pos, vec3_scale(n, 0.02f));   /* just off the surface, not inside it */
        f->vel = vec3_scale(dir, tune.effect_speed[kind] * rng_float_range(rng, 0.35f, 1.0f));
        f->age = 0.0f;
        f->life = tune.effect_life[kind] * rng_float_range(rng, 0.6f, 1.0f);
        f->size = tune.effect_size[kind] * rng_float_range(rng, 0.7f, 1.3f);
        f->floor_y = EFFECT_NO_FLOOR;
        f->spin = rng_float_range(rng, 0.0f, 6.28f);
    }
}

Effect *effects_spawn(Effects *e, EffectKind kind, Vec3 pos, Vec3 vel, Rng *rng)
{
    if (kind < 0 || kind >= EFFECT_KIND_COUNT) kind = EFFECT_PUFF;
    Effect *f = &e->items[e->next];
    e->next = (e->next + 1) % EFFECT_MAX;
    *f = (Effect){
        .active = true, .kind = kind, .pos = pos, .prev_pos = pos, .vel = vel, .age = 0.0f,
        .life = tune.effect_life[kind] * rng_float_range(rng, 0.75f, 1.0f),
        .size = tune.effect_size[kind] * rng_float_range(rng, 0.8f, 1.2f),
        .floor_y = EFFECT_NO_FLOOR, .spin = rng_float_range(rng, -12.0f, 12.0f),
    };
    return f;
}

void effects_tick(Effects *e, float dt)
{
    for (int i = 0; i < EFFECT_MAX; i++) {
        Effect *f = &e->items[i];
        if (!f->active) continue;
        f->prev_pos = f->pos;
        f->vel.y -= tune.effect_gravity[f->kind] * dt;
        /* The air slows it: a share of the speed lost per second (never more than all of it). */
        f->vel = vec3_scale(f->vel, SDL_max(0.0f, 1.0f - tune.effect_drag[f->kind] * dt));
        f->pos = vec3_add(f->pos, vec3_scale(f->vel, dt));
        if (f->pos.y < f->floor_y && f->vel.y < 0.0f) {
            /* A bounce: up again with a third of the speed it fell at, and slowed along the floor. */
            f->pos.y = f->floor_y;
            f->vel = vec3(f->vel.x * 0.5f, -f->vel.y * 0.35f, f->vel.z * 0.5f);
            f->spin *= 0.5f;
        }
        f->age += dt;
        if (f->age >= f->life) f->active = false;
    }
}
