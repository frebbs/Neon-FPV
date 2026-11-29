/* =============================================================================
 * game/projectile.h: what monsters throw and shoot (the spitter's acid, the
 * drone's bolts)
 *
 * A projectile is a point with a velocity, falling (acid: an arc) or not (a
 * bolt), moved each tick by a straight trace through the level's brushes. It
 * stops on the first brush it meets, or on the player's box, and then is
 * gone; the World learns how much damage it dealt. The player can see them
 * coming and step aside: a monster's shot is never instant.
 *
 * Ownership: plain data in the World's pool (an 'active' flag, no malloc).
 * Pure: no drawing, no clock.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include "render3d/math3d.h"
#include "game/level.h"

typedef enum ProjectileKind {
    PROJECTILE_ACID,   /* the spitter's glob: falls in an arc, splashes */
    PROJECTILE_BOLT,   /* the drone's bolt: straight and quick */
    PROJECTILE_KIND_COUNT
} ProjectileKind;

typedef struct Projectile {
    bool           active;
    ProjectileKind kind;
    Vec3           pos, prev_pos;   /* this tick and the last (drawing goes between) */
    Vec3           vel;             /* m/s */
    float          age;             /* seconds in flight */
} Projectile;

enum { PROJECTILE_MAX = 64 };

/* What one tick of one projectile did. */
typedef struct ProjectileHit {
    bool hit;          /* it stopped this tick (on a brush or the player) */
    bool hit_player;
    int  damage;       /* to deal to the player (0 unless hit_player) */
    Vec3 at;           /* where it stopped */
    Vec3 normal;       /* the surface it stopped on (up for the player) */
} ProjectileHit;

/* Takes a free place in 'pool' (count places) for a new projectile; false if
 * the pool is full (the shot is lost). */
bool projectile_launch(Projectile *pool, int count, ProjectileKind kind, Vec3 from, Vec3 vel);

/* One tick of one active projectile: it falls (by its kind), moves, and stops
 * on a brush or the player's box (centre, half size; player_alive false:
 * it passes through). Fills 'out'. */
void projectile_tick(Projectile *p, const Level *l, Vec3 player_centre, Vec3 player_half, bool player_alive,
                     float dt, ProjectileHit *out);
