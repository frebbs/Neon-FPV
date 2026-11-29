/* =============================================================================
 * game/effects_draw.h: drawing the blasts, fires and barrels, and their light
 *
 * The fireballs, smoke, flames, debris, shock rings and glints of
 * game/effects.h (the older sparks, puffs, blood and embers are drawn in
 * game/actor_draw.c), the explosive barrels and the braziers of
 * game/barrel.h; and the short-lived lights they give: a blast's flash, a
 * fire's flicker. Drawing only READS the World.
 * ============================================================================= */
#pragma once

#include "game/depth3d/depth3d.h"
#include "game/world.h"

/* Into the frame's 3D pass, after the level: the effects, barrels, braziers. */
void effects_draw(Depth3 *d, const World *w, float alpha);

/* Adds the blasts' flashes and the fires' lights to the scene's: when the
 * scene's lights are full, each takes the place of the one farthest from
 * the eye (if that one is farther than it). */
void effects_add_lights(Depth3Scene *scene, const World *w);
