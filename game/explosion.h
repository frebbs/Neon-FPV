/* =============================================================================
 * game/explosion.h: a blast in the world (a rocket, a barrel, a grenade)
 *
 * One call does what a blast does to the RULES (damage falling off with
 * distance to monsters, the player and explosive barrels, a push) and asks
 * for what it looks like (effects, a flash of light, screen shake, a sound
 * event). Weapons and barrels call it; it never draws.
 *
 * Ownership: works on the World it is handed; keeps no state of its own.
 * ============================================================================= */
#pragma once

#include "render3d/math3d.h"
#include "systems/hazards3d.h"

struct World;

/* Who set the blast off: decides who scores the kills and whether the
 * player's own blast hurts them (as in Quake, it does, less). */
typedef enum BlastSource {
    BLAST_PLAYER,    /* the player's rocket or grenade */
    BLAST_BARREL,    /* an explosive barrel (set off by anything) */
    BLAST_MONSTER,   /* a monster's shot */
} BlastSource;

/* A blast at 'pos' reaching 'radius' metres, 'damage' at its heart. */
void explosion_blast(struct World *w, Vec3 pos, float radius, float damage, BlastSource source);

/* The World's side of the engine's barrels and blasts (systems/hazards3d.h):
 * the level's walls shelter, and a blast's work is this file's. It borrows
 * 'w' (the callbacks' user), so it is made afresh where it is used. */
Hazards3World explosion_world(struct World *w);
