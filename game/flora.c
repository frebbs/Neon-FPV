/* =============================================================================
 * game/flora.c: alien plants and props in a level (see flora.h)
 *
 * The builders' side: placing a prop and its solid, picking a species from
 * a seed, and scattering many over open ground. Everything is pure
 * arithmetic on the Level it is handed: the same calls always build the same
 * level (the level is part of the rules, so it must).
 * ============================================================================= */
#include "game/flora.h"

#include <SDL3/SDL.h>

/* What share of a scatter's tries become trees and rocks (the rest plants).
 * Art direction: the look of a stand of jungle, so it stays in code. */
static const float SCATTER_TREES = 0.50f;
static const float SCATTER_ROCKS = 0.12f;

float flora_hash01(Uint32 seed, Uint32 k)
{
    /* Mixes the two numbers so that a small change to either changes every
     * bit of the result (multiplying by large odd numbers and folding the
     * high bits down), then keeps 16 bits as a fraction. */
    Uint32 x = seed * 2654435761u ^ (k + 0x9E3779B9u) * 2246822519u;
    x ^= x >> 15;
    x *= 2246822519u;
    x ^= x >> 13;
    x *= 3266489917u;
    x ^= x >> 16;
    return (float)(x & 0xffffu) / 65535.0f;
}

TreeSpecies flora_tree_species(Uint32 seed)
{
    return (TreeSpecies)(Uint32)(flora_hash01(seed, 1) * 2.999f);
}

PlantSpecies flora_plant_species(Uint32 seed)
{
    return (PlantSpecies)(Uint32)(flora_hash01(seed, 1) * 2.999f);
}

float flora_trunk_radius(Uint32 seed, float height)
{
    static const float SHARE[TREE_SPECIES_COUNT] = { 0.045f, 0.085f, 0.055f };   /* of the height */
    return height * SHARE[flora_tree_species(seed)];
}

static void add_prop(Level *l, PropKind kind, Vec3 base, float size, Uint32 seed)
{
    if (l->prop_count >= LEVEL_MAX_PROPS) {
        l->dropped++;
        return;
    }
    LevelProp *p = &l->props[l->prop_count++];
    p->kind = kind;
    p->pos  = base;
    p->size = size;
    p->seed = seed;
}

void flora_tree(Level *l, Vec3 base, float height, Uint32 seed)
{
    add_prop(l, PROP_TREE, base, height, seed);
    /* The trunk's solid: invisible (the drawing shows the trunk), as tall as
     * the trunk's lower part, which is all a body can walk into. */
    const float tall = flora_tree_species(seed) == TREE_FUNGUS ? height * 0.7f : height * 0.6f;
    (void)level_prism(l, base, flora_trunk_radius(seed, height), tall, 6, MAT_CLIP);
}

void flora_plant(Level *l, Vec3 base, float size, Uint32 seed)
{
    add_prop(l, PROP_PLANT, base, size, seed);
}

void flora_rock(Level *l, Vec3 base, float size, Uint32 seed)
{
    add_prop(l, PROP_ROCK, base, size, seed);
    /* The boulder itself is a brush (drawn with the level, rock-patterned):
     * a prism of 6 or 7 sides, its top cut off by two seeded slants, so each
     * seed is a different faceted shape. The prop draws the stones round it. */
    const float r = size * 0.5f, h = size * (0.45f + 0.3f * flora_hash01(seed, 2));
    Brush3 *b = level_prism(l, base, r, h, 6 + (int)(seed & 1u), MAT_ROCK);
    if (b == NULL) return;
    for (int k = 0; k < 2; k++) {
        const float a = flora_hash01(seed, 3 + (Uint32)k) * 2.0f * SDL_PI_F;
        const float tip = 0.6f + 0.8f * flora_hash01(seed, 5 + (Uint32)k);
        (void)brush3_cut(b, vec3(base.x, base.y + h * (0.75f + 0.1f * (float)k), base.z),
                         vec3(SDL_cosf(a) * tip, 1.0f, SDL_sinf(a) * tip));
    }
}

/* The distance from (px, pz) to the segment from (ax, az) to (bx, bz). */
static float segment_distance(float px, float pz, float ax, float az, float bx, float bz)
{
    const float dx = bx - ax, dz = bz - az, len2 = dx * dx + dz * dz;
    float t = len2 > 0.0f ? ((px - ax) * dx + (pz - az) * dz) / len2 : 0.0f;
    t = SDL_clamp(t, 0.0f, 1.0f);
    const float ex = ax + dx * t - px, ez = az + dz * t - pz;
    return SDL_sqrtf(ex * ex + ez * ez);
}

float flora_route_distance(const Level *l, float x, float z)
{
    if (l->route_count == 0) return 1.0e9f;
    float best = segment_distance(x, z, l->spawn.x, l->spawn.z, l->route[0].x, l->route[0].z);
    for (int i = 0; i < l->route_count; i++) {
        const LevelLeg *a = &l->route[i], *b = &l->route[(i + 1) % l->route_count];   /* the last leads to the first */
        best = SDL_min(best, segment_distance(x, z, a->x, a->z, b->x, b->z));
    }
    return best;
}

/* True if a prop with a footprint 'radius' wide may stand at 'base'. */
static bool spot_free(const Level *l, Vec3 base, float radius, float tall, float clear, const FloraKeep *keep,
                      int keep_count)
{
    if (flora_route_distance(l, base.x, base.z) < clear + radius) return false;
    for (int i = 0; i < l->thing_count; i++) {
        const float dx = l->things[i].pos.x - base.x, dz = l->things[i].pos.z - base.z;
        if (dx * dx + dz * dz < (clear + radius) * (clear + radius)) return false;
    }
    for (int i = 0; i < keep_count; i++) {
        const float dx = keep[i].x - base.x, dz = keep[i].z - base.z;
        if (dx * dx + dz * dz < (keep[i].radius + radius) * (keep[i].radius + radius)) return false;
    }
    const Vec3 half = vec3(radius, tall * 0.5f, radius);   /* a tree's whole height: never under a roof */
    const Vec3 centre = vec3(base.x, base.y + half.y + 0.05f, base.z);
    if (!level_box_fits(l, centre, half)) return false;   /* in a wall, a crate, another trunk */
    if (!level_point_solid(l, vec3(base.x, base.y - 0.1f, base.z), 0.0f)) return false;   /* over a pit */
    return !level_box_touches_lava(l, centre, half, 2.0f);
}

int flora_scatter(Level *l, Vec3 lo, Vec3 hi, float spacing, float clear, const FloraKeep *keep, int keep_count,
                  Uint32 seed)
{
    int placed = 0;
    const int nx = (int)((hi.x - lo.x) / spacing), nz = (int)((hi.z - lo.z) / spacing);
    for (int iz = 0; iz < nz; iz++) {
        for (int ix = 0; ix < nx; ix++) {
            /* Keep room for whatever the builder adds after (a few brushes). */
            if (l->prop_count >= LEVEL_MAX_PROPS || l->brush_count >= LEVEL_MAX_BRUSHES - 16) return placed;
            const Uint32 s = seed ^ ((Uint32)iz * 7919u + (Uint32)ix * 104729u + 1u);
            const Vec3 base = vec3(lo.x + ((float)ix + 0.15f + 0.7f * flora_hash01(s, 10)) * spacing, lo.y,
                                   lo.z + ((float)iz + 0.15f + 0.7f * flora_hash01(s, 11)) * spacing);
            const float pick = flora_hash01(s, 12), size = flora_hash01(s, 13);
            if (pick < SCATTER_TREES) {
                const float height = 6.0f + 9.0f * size;
                if (!spot_free(l, base, flora_trunk_radius(s, height) + 0.4f, height, clear, keep, keep_count)) continue;
                flora_tree(l, base, height, s);
            } else if (pick < SCATTER_TREES + SCATTER_ROCKS) {
                const float rsize = 1.0f + 1.6f * size;
                if (!spot_free(l, base, rsize * 0.5f + 0.2f, rsize, clear, keep, keep_count)) continue;
                flora_rock(l, base, rsize, s);
            } else {
                if (!spot_free(l, base, 0.3f, 1.0f, clear * 0.4f, keep, keep_count)) continue;
                flora_plant(l, base, 0.6f + 1.0f * size, s);
            }
            placed++;
        }
    }
    return placed;
}
