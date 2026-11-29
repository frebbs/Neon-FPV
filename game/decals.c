/* =============================================================================
 * game/decals.c: splats on floors and walls (see decals.h)
 *
 * A ring: 'next' goes round the array; each new splat is written there and
 * 'next' moves on, so the oldest splat is the one replaced when all
 * DECAL_MAX are showing. How long a splat stays: tune.decal_life.
 * ============================================================================= */
#include "game/decals.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"

void decals_clear(Decals *d)
{
    SDL_memset(d, 0, sizeof *d);   /* sizeof *d: the whole ring, not the size of the pointer */
}

void decals_add(Decals *d, SplatKind kind, Vec3 pos, Vec3 normal, float size, Rng *rng)
{
    if (kind < 0 || kind >= SPLAT_KIND_COUNT || size <= 0.0f) return;
    Decal *s = &d->items[d->next];
    d->next = (d->next + 1) % DECAL_MAX;
    s->active = true;
    s->kind = kind;
    s->pos = pos;
    s->normal = vec3_normalise(normal, vec3(0, 1, 0));
    s->size = size * rng_float_range(rng, 0.75f, 1.25f);
    s->angle = rng_float_range(rng, 0.0f, 2.0f * SDL_PI_F);
    s->age = 0.0f;
    s->life = tune.decal_life * rng_float_range(rng, 0.8f, 1.0f);
    s->shape = rng_u32(rng);
}

void decals_tick(Decals *d, float dt)
{
    for (int i = 0; i < DECAL_MAX; i++) {
        Decal *s = &d->items[i];
        if (!s->active) continue;
        s->age += dt;
        if (s->age >= s->life) s->active = false;
    }
}

int decals_count(const Decals *d)
{
    int n = 0;
    for (int i = 0; i < DECAL_MAX; i++) n += d->items[i].active ? 1 : 0;
    return n;
}
