/* =============================================================================
 * game/combat.h: the fight, as one part of the World's tick
 *
 * STAGE 4 (DESIGN.md): the shotgun's shots and the hits they make, the
 * monsters' moves and blows, health, armour and lava, the pickups, dying and
 * coming back, and one zombie at a time. world.c calls
 * these; they emit events (EVT_SHOT_FIRED, EVT_KILL, EVT_HURT...) like the
 * rest of the rules. Pure: no drawing, no clock.
 * ============================================================================= */
#pragma once

#include "game/world.h"

/* A fresh fight: full health, the level's pickups, the first zombie soon. */
void combat_start(World *w);

/* The part of a fight that belongs to a level (combat_start does it too,
 * and the campaign after building the next level): the nav built from the
 * level, its pickups placed, the effects cleared, its monsters stood up.
 * The player's health, armour and gun carry over. */
void combat_level_start(World *w);

/* One tick of the fight, after the player has moved. */
void combat_tick(World *w, const Input *in, float dt);

/* Hurts monster 'm' by 'damage' from direction 'dir' (the player's
 * weapons: game/weapons.c): a kill scores (points, EVT_KILL), a wound is
 * EVT_MONSTER_PAIN. True if it died. A dead monster takes nothing. */
bool combat_hurt_monster(World *w, Monster *m, int damage, Vec3 dir);

/* The emit of world.c, shared. */
void world_emit(World *w, EventType type, int value);
