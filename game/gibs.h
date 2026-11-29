/* =============================================================================
 * game/gibs.h: flying body parts, and the drops of blood (or acid, or oil)
 *
 * A killing blow bigger than the kind's tune.gib_damage bursts the body
 * apart (game/monster.c records it: Monster.gibbed): a head, the limbs, the
 * torso and a few chunks fly out along the blow with gravity, tumbling,
 * bounce off the floor and walls and come to rest, leaving splats
 * (game/decals.h) where they strike; they shrink away after tune.gib_life.
 * Drops are the smallest parts: thrown out by every hit, they splat where
 * they land and are gone.
 *
 * Each part moves with a cheap trace of its small box through the level's
 * brushes (level_trace). The parts are LOOK only: nothing in the rules
 * reads them, and their randomness is the World's fx_rng, so the game plays
 * the same with them or without. Still deterministic: same seed, same parts.
 *
 * Ownership: a fixed RING of GIB_MAX in the World (no malloc): a new part
 * takes the oldest place when all are in use, so the pool never overflows.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include "core/rng.h"
#include "render3d/math3d.h"
#include "game/decals.h"
#include "game/level.h"
#include "game/monster.h"

/* Which piece of the body a part is (drawn with its kind's own shapes and
 * colours: a drone's head is its dome, its limbs the rotor arms). */
typedef enum GibPart {
    GIB_HEAD,
    GIB_LIMB,
    GIB_TORSO,
    GIB_CHUNK,
    GIB_DROP,     /* a drop: splats where it lands and is gone */
    GIB_PART_COUNT
} GibPart;

typedef struct Gib {
    bool        active;
    MonsterKind kind;     /* whose part: its shapes and colours */
    GibPart     part;
    Vec3        pos, prev_pos, vel;   /* metres, m/s */
    Vec3        angle, prev_angle;    /* how it is turned: pitch, yaw, roll, radians */
    Vec3        spin;                 /* radians per second about each */
    float       size;                 /* metres: half its box (and the drawn scale) */
    float       age, life;            /* seconds */
    bool        resting;              /* on the floor and still: no more tracing */
    bool        splatted;             /* left its splat at its first hard landing */
} Gib;

enum { GIB_MAX = 192 };

typedef struct Gibs {
    Gib items[GIB_MAX];
    int next;            /* the place the next part takes (round the ring) */
} Gibs;

void gibs_clear(Gibs *g);

/* The splat a kind leaves (blood, acid, oil). */
SplatKind gibs_splat_kind(MonsterKind kind);

/* Bursts a monster apart: its parts thrown out from its box along 'push'
 * (flat, length 1; its last blow). Returns how many parts were made. */
int gibs_burst(Gibs *g, const Monster *m, Vec3 push, Rng *rng);

/* 'count' drops of a kind's blood from 'pos', thrown along 'dir' (and a
 * little round it). */
void gibs_spray(Gibs *g, MonsterKind kind, Vec3 pos, Vec3 dir, int count, Rng *rng);

/* Moves them: gravity, the trace, a bounce (tune.gib_bounce) and a scrape
 * (tune.gib_friction) on each strike, resting when slow on a floor; splats
 * into 'decals'; ages them out. */
void gibs_tick(Gibs *g, Decals *decals, const Level *l, Rng *rng, float dt);

/* How many are in use (of every part, drops too). */
int gibs_count(const Gibs *g);
