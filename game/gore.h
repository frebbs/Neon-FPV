/* =============================================================================
 * game/gore.h: what a hit and a death leave behind, one part of the World's
 * tick (game/combat.c calls it)
 *
 * Reads what game/monster.c records on each monster (Monster.hit_new, the
 * hit's push and damage; how it died: death_damage, death_dir, gibbed) and
 * turns it into look: drops of blood from every hit and a splat on the wall
 * behind, a splat under a body when it lands (a brute's landing shakes the
 * view: EVT_BODY_THUD), a burst of parts (game/gibs.h) from a big killing
 * blow (EVT_GIB_BURST), a dying drone spinning down in sparks and smoke and
 * breaking apart where it lands. Then it moves the parts and ages the
 * splats. Like the effects, none of it changes how the game plays: its
 * randomness is the World's fx_rng.
 *
 * DEBUG (NEON_FPV_KILLCAM, read by fpv_gore_dev_scene through the engine's
 * GAME_DEV_SCENE hook): to look at a death in snapshot runs,
 *   NEON_FPV_KILLCAM=at,damage[,kind]
 * puts a monster of that kind (zombie, stalker, spitter, brute, drone) 4 m
 * ahead of the player a moment before 'at' seconds, then at 'at' strikes down
 * the monster nearest the player with 'damage' (it always kills; at least
 * the kind's tune.gib_damage: it bursts). For a few seconds after it the
 * player is held still, looking at where the monster was (the demo bot
 * would turn away). The run is marked cheated.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include "render3d/math3d.h"

struct World;

/* The Debug kill (above), in the World; all 0 in a normal game. */
typedef struct GoreDev {
    float at;        /* seconds: when the blow comes (0: never) */
    int   damage;
    int   kind;      /* the MonsterKind put before the player, -1: none */
    bool  spawned, struck;
    int   target;        /* the monster put there (its place in the pool), -1: none */
    Vec3  hold, watch;   /* after the blow: the player is held here, looking there ... */
    float watch_until;   /* ... until this time (world seconds) */
} GoreDev;

/* A new level (or game): no parts, no splats. */
void gore_clear(struct World *w);

/* One tick (after the monsters have moved). */
void gore_tick(struct World *w, float dt);

/* GAME_DEV_SCENE: reads NEON_FPV_KILLCAM (Debug scene runs only). */
void fpv_gore_dev_scene(struct World *w, int after);
