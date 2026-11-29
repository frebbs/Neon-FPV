/* =============================================================================
 * game/shotgun.c: the shotgun and its pellets (see shotgun.h)
 *
 * One volley: each pellet's direction is the aim turned by a random point in
 * a disc of radius tune.shotgun_spread (radians). Taking the square root of
 * the first random number spreads the points EVENLY over the disc (without
 * it they would bunch in the middle). Each pellet is a ray from the eye: it
 * is traced through the level's brushes as a box of no size (level_trace)
 * and tested against every target box (ray3_aabb, the slab method); the
 * nearest of the two wins, and nothing is hit past tune.shotgun_range.
 * Every pellet takes exactly two numbers from the Rng, hit or miss, so the
 * same seed always fires the same volleys.
 * ============================================================================= */
#include "game/shotgun.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"
#include "physics/collide3d.h"

void shotgun_reset(Shotgun *g)
{
    SDL_memset(g, 0, sizeof *g);
}

void shotgun_tick(Shotgun *g, float dt)
{
    g->prev_kick = g->kick;
    g->cooldown = SDL_max(0.0f, g->cooldown - dt);
    g->kick = SDL_max(0.0f, g->kick - tune.shotgun_kick_fade * dt);
    g->flash = SDL_max(0.0f, g->flash - dt);
}

bool shotgun_ready(const Shotgun *g)
{
    return g->cooldown <= 0.0f;
}

/* One pellet's direction: 'forward' turned by up to tune.shotgun_spread. */
static Vec3 pellet_dir(Vec3 forward, Vec3 right, Vec3 up, Rng *rng)
{
    const float radius = tune.shotgun_spread * SDL_sqrtf(rng_float01(rng));
    const float around = 2.0f * SDL_PI_F * rng_float01(rng);
    const float off = SDL_tanf(radius);   /* the sideways length that makes that angle with a forward of 1 */
    const Vec3 side = vec3_add(vec3_scale(right, off * SDL_cosf(around)), vec3_scale(up, off * SDL_sinf(around)));
    return vec3_normalise(vec3_add(forward, side), forward);
}

/* Traces one pellet from 'eye' along 'dir' (length 1). */
static void trace_pellet(Pellet *p, const Level *l, Vec3 eye, Vec3 dir,
                         const ShotTarget *targets, int target_count)
{
    const float range = tune.shotgun_range;
    float best = range;
    *p = (Pellet){ .start = eye, .normal = vec3(0, 0, 0), .target = -1, .hit_level = false };

    Trace3 t;
    level_trace(l, eye, vec3_add(eye, vec3_scale(dir, range)), vec3(0, 0, 0), &t);
    if (t.fraction < 1.0f) {
        best = t.fraction * range;
        p->normal = t.normal;
        p->hit_level = true;
    }
    /* A Ray3 with a dir of length 1: a hit's time is its distance. */
    const Ray3 ray = { .origin = eye, .dir = dir };
    for (int i = 0; i < target_count; i++) {
        const Aabb3 box = { .min = targets[i].mins, .max = targets[i].maxs };
        Hit3 hit;
        if (ray3_aabb(ray, box, &hit) && hit.t < best) {
            best = hit.t;
            p->normal = hit.normal;
            p->target = i;
            p->hit_level = false;
        }
    }
    p->end = vec3_add(eye, vec3_scale(dir, best));
}

bool shotgun_fire(Shotgun *g, const Level *l, Vec3 eye, Vec3 forward, Vec3 right, Vec3 up,
                  const ShotTarget *targets, int target_count, Rng *rng, Volley *out)
{
    out->count = 0;
    if (!shotgun_ready(g)) return false;
    g->cooldown = tune.shotgun_refire;
    g->kick = 1.0f;
    g->flash = tune.shotgun_flash_time;
    g->shots++;
    const int pellets = SDL_clamp(tune.shotgun_pellets, 1, SHOTGUN_MAX_PELLETS);
    for (int i = 0; i < pellets; i++) {
        const Vec3 dir = pellet_dir(forward, right, up, rng);
        trace_pellet(&out->pellets[i], l, eye, dir, targets, target_count);
    }
    out->count = pellets;
    return true;
}
