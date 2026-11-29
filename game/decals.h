/* =============================================================================
 * game/decals.h: splats on floors and walls (blood, acid, oil)
 *
 * Where a body falls, a part lands or a pellet passes through a monster, a
 * flat splat is left on the surface: drawn as a ragged blot lying a hair
 * above it (game/gore_draw.c), fresh and wet at first, darkening as it
 * dries, shrinking away at the end of its life. Splats never change the
 * rules: they are look only, like the effects (game/effects.h), and their
 * randomness is the World's fx_rng.
 *
 * Ownership: a fixed RING of DECAL_MAX in the World (no malloc): a new
 * splat takes the oldest place when all are in use, so the pool can never
 * overflow.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include <SDL3/SDL_stdinc.h>
#include "core/rng.h"
#include "render3d/math3d.h"

/* What a splat is of: the colour it is drawn in. */
typedef enum SplatKind {
    SPLAT_BLOOD,   /* red: the zombie, the brute */
    SPLAT_ACID,    /* glowing green: the stalker, the spitter */
    SPLAT_OIL,     /* black oil: the drone */
    SPLAT_KIND_COUNT
} SplatKind;

typedef struct Decal {
    bool      active;
    SplatKind kind;
    Vec3      pos;      /* on the surface */
    Vec3      normal;   /* the surface's, length 1 (the splat lies across it) */
    float     size;     /* metres, its middle to its edge */
    float     angle;    /* radians: how it is turned on the surface */
    float     age, life;   /* seconds */
    Uint32    shape;    /* the seed of its ragged edge (each splat its own) */
} Decal;

enum { DECAL_MAX = 128 };

typedef struct Decals {
    Decal items[DECAL_MAX];
    int   next;         /* the place the next splat takes (round the ring) */
} Decals;

void decals_clear(Decals *d);

/* A splat of 'kind' at 'pos' on a surface facing 'normal', 'size' metres
 * (x a little chance from 'rng'). */
void decals_add(Decals *d, SplatKind kind, Vec3 pos, Vec3 normal, float size, Rng *rng);

/* Ages them; one whose age has reached its life is put out. */
void decals_tick(Decals *d, float dt);

/* How many are showing. */
int decals_count(const Decals *d);
