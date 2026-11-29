/* =============================================================================
 * game/arms_draw.h: the drawing of the weapons (game/weapons.h): the rocket
 * launcher and the plasma rifle in view, the rockets and bolts in flight,
 * the weapon and ammo pickups, and the weapons' part of the HUD
 *
 * Shared between the drawing files only (game/viewmodel.c and
 * game/viewmodel_arms.c, game/actor_draw.c, game/arms_draw.c,
 * game/hud_weapons.c, game/world_draw.c). Like all drawing, these only READ
 * what they are given: a 'const World *' cannot be changed through.
 * ============================================================================= */
#pragma once

#include "game/depth3d/depth3d.h"
#include "game/shape3d.h"
#include "game/world.h"

/* The rocket launcher or the plasma rifle (not the shotgun: viewmodel.c)
 * built in the gun's frame 'g' (the shotgun's: x right, y up, z ahead, at
 * its natural size; the frame shows it smaller). 'time' turns the plasma's glow. */
void viewmodel_arm_draw(Depth3 *d, const Frame3 *g, WeaponId id, float time);

/* Where weapon 'id''s muzzle is in the gun's frame (all three). */
Vec3 viewmodel_arm_muzzle(WeaponId id);

/* The colour of weapon 'id''s muzzle flash (and of its light). */
Color viewmodel_arm_flash_color(WeaponId id);

/* The player's rockets and plasma bolts in flight. */
void player_shots_draw(Depth3 *d, const World *w, float alpha);

/* A weapon or ammo pickup's shape in its spinning frame 'f' (on its spot,
 * y up); false if 'type' is not one of them (the caller draws the others). */
bool pickup_arms_draw(Depth3 *d, const Frame3 *f, PickupType type, float time);

/* The weapon in hand and the ammo of each, at the lower right of the HUD
 * ('size': the HUD's text size). */
void hud_weapons_draw(const World *w, Renderer *r, float size);
