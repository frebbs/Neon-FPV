/* =============================================================================
 * game/shotgun.h: the shotgun and its pellets
 *
 * STAGE 4 (DESIGN.md): one pull of the trigger fires tune.shotgun_pellets
 * pellets at once, each in a slightly different direction inside a cone
 * (tune.shotgun_spread), each traced in a straight line from the eye: it
 * stops at the first brush of the level (level_trace with a box of no size)
 * or the first TARGET box it meets, whichever is nearer, or at
 * tune.shotgun_range. Its shells, and the other weapons, are game/weapons.h's;
 * the Shotgun's timers (cooldown, kick, flash) serve whichever weapon is in hand.
 * The pellets that hit the same target add up (the World applies them).
 *
 * The spread comes from the caller's Rng, so the same game fires the same
 * pellets. Pure: no drawing, no clock, no allocation.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include "core/rng.h"
#include "render3d/math3d.h"
#include "game/level.h"

typedef struct Shotgun {
    float cooldown;            /* seconds until it may fire again */
    float kick, prev_kick;     /* 0..1: the recoil, fading (the gun in view moves with it) */
    float flash;               /* seconds the muzzle flash still shows */
    int   shots;               /* volleys fired this game */
} Shotgun;

enum { SHOTGUN_MAX_PELLETS = 32 };

/* Something a pellet can hit: an upright box (a monster). */
typedef struct ShotTarget {
    Vec3 mins, maxs;
} ShotTarget;

/* Where one pellet went. */
typedef struct Pellet {
    Vec3 start, end;    /* from the eye to where it stopped */
    Vec3 normal;        /* the surface it hit (zero if it hit nothing in range) */
    int  target;        /* the index of the ShotTarget it hit, -1 none */
    bool hit_level;     /* it stopped on a brush of the level */
} Pellet;

typedef struct Volley {
    Pellet pellets[SHOTGUN_MAX_PELLETS];
    int    count;
} Volley;

/* Cooled down, no kick or flash. */
void shotgun_reset(Shotgun *g);

/* The cooldown, the kick and the flash, one tick on. Sets prev_kick first. */
void shotgun_tick(Shotgun *g, float dt);

/* Cooled down. */
bool shotgun_ready(const Shotgun *g);

/* Pulls the trigger. Not ready: false, nothing happens. Otherwise the
 * cooldown, kick and flash start and the volley is traced from 'eye' along 'forward' ('right' and 'up' are the
 * view's other axes: depth3_camera_axes) into 'out'. */
bool shotgun_fire(Shotgun *g, const Level *l, Vec3 eye, Vec3 forward, Vec3 right, Vec3 up,
                  const ShotTarget *targets, int target_count, Rng *rng, Volley *out);