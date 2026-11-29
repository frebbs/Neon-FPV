/* =============================================================================
 * game/barrel.h: explosive barrels, fires, and the flashes of blasts
 *
 * THE BARRELS. A level places them (THING_BARREL); the World keeps them in
 * the engine's pool (systems/hazards3d.h, decided 2026-11-29: the engine's
 * world kit), its numbers from the tuning. A barrel is solid (the player and
 * the monsters are pushed out of it, here), the shotgun's pellets stop on it,
 * and when its health runs out a short FUSE starts: then it goes off, and
 * what its blast does is this game's (game/explosion.h: the damage, the
 * effects, the shake, the sound). A blast in reach of another barrel lights
 * that one's fuse, so a row of barrels goes off one after another, a moment
 * apart; the engine sets off every barrel whose fuse ends in a tick at once,
 * so the order they lie in never matters. Barrels do not come back.
 *
 * THE FIRES. A burning brazier placed by a level (THING_FIRE), and a few
 * vents along every lava brush (found when the level starts): each keeps
 * throwing up flames and smoke (effects, game/effects.h) and, while drawn,
 * a flickering light.
 *
 * THE FLASHES. Each blast leaves a short flash of light for the drawing
 * (game/effects_draw.c); the rules never read them.
 *
 * All of it is rules (pure, headless): the fire's effects come from the
 * World's fx_rng, so more or fewer flames never change how the game plays.
 * Ownership: plain arrays with 'active' flags inside the World; nothing to free.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include "render3d/math3d.h"
#include "systems/hazards3d.h"

struct World;
struct Volley;

enum { FIRE_MAX = 24, FLASH_MAX = 8 };

typedef enum FireKind {
    FIRE_BRAZIER,      /* a metal bowl of burning fuel on legs (THING_FIRE) */
    FIRE_LAVA,         /* a vent in the lava: lower flames, more smoke, no bowl */
} FireKind;

typedef struct FireSpot {
    bool     active;
    FireKind kind;
    Vec3     pos;      /* where the flames start */
    float    flame_clock, smoke_clock;   /* seconds until the next flame, the next puff */
} FireSpot;

typedef struct BlastFlash {
    bool  active;
    Vec3  pos;
    float radius;      /* the blast's */
    float age;         /* seconds since it went off */
} BlastFlash;

typedef struct Hazards {
    Hazards3   barrels;      /* the explosive barrels: the engine's pool (systems/hazards3d.h) */
    FireSpot   fires[FIRE_MAX];
    BlastFlash flashes[FLASH_MAX];
    int        next_flash;   /* the ring's next place */
} Hazards;

/* The level's barrels and fires, fresh (combat_start and combat_level_start). */
void hazards_start(struct World *w);

/* One tick: fuses (a barrel whose fuse runs out goes off), the fires'
 * flames and smoke, the flashes' age, and the barrels keeping the player
 * and the monsters out of them. */
void hazards_tick(struct World *w, float dt);

/* The pellets of a shot that stop on a barrel before anything else: their
 * damage goes to the barrel, and the pellet ends there (target -1, not on
 * the level), so the monster behind it is not hit. Also a hit wall's bright
 * glint and dust. Call it right after shotgun_fire, before the damage. */
void hazards_take_volley(struct World *w, struct Volley *v);

/* The barrels' numbers from the tuning (their size, health, fuses and
 * blasts): set each tick, so a tuning change (F7) takes at once. */
Hazards3Config barrel_config(void);

/* Remembers a blast's flash for the drawing. */
void hazards_flash(struct World *w, Vec3 pos, float radius);

/* A Debug build's look at the effects: NEON_FPV_FX=1 with NEON_SCENE=play
 * sets a row of barrels and a brazier before the player and a barrel off
 * every few seconds (game/fx_dev.c). Called from the dev keys; nothing in Release. */
void fx_dev_tick(struct World *w);
