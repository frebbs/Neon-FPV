/* =============================================================================
 * game/actor_parts.h: the pieces of actor_draw.h's drawing, shared between
 * its files (game/actor_draw.c, game/zombie_draw.c, game/viewmodel.c)
 *
 * Not for the rest of the game: world_draw.c uses actor_draw.h only.
 * Like all drawing, these only READ what they are given.
 * ============================================================================= */
#pragma once

#include "game/depth3d/depth3d.h"
#include "game/monster.h"
#include "game/world.h"

/* One zombie, posed by its state, between its last tick and this ('alpha'). */
void zombie_draw(Depth3 *d, const Monster *m, float alpha);

/* Any monster: the drawing of its kind (game/monster_draw.c). */
void monster_draw(Depth3 *d, const Monster *m, float alpha);

/* The monsters' shots in flight, and the level's exits (game/monster_draw.c). */
void projectiles_draw(Depth3 *d, const World *w, float alpha);
void exits_draw(Depth3 *d, const World *w, float alpha);

/* Where the shotgun's muzzle is in the world this frame (the tracers start
 * there and the muzzle flash lights from there). */
Vec3 viewmodel_muzzle(const World *w, float alpha);
