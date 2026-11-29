/* =============================================================================
 * game/actor_draw.h: what moves in the 3D pass: monsters, pickups, effects,
 * and the shotgun in the player's view
 *
 * Every shape is vector geometry made here from boxes and prisms (DESIGN.md:
 * solid lit faces), drawn into the frame's Depth3 after the level. Drawing
 * only READS the World. 'alpha' (0..1) goes between the last tick and this.
 *
 * The gun in view is small and near the eye, inside the player's own box,
 * so it never goes into a wall and needs no depth trick.
 * ============================================================================= */
#pragma once

#include "game/depth3d/depth3d.h"
#include "game/world.h"

/* The monsters, the pickups and the effects. */
void actors_draw(Depth3 *d, const World *w, float alpha);

/* The shotgun held in view, with its kick and its muzzle flash. */
void viewmodel_draw(Depth3 *d, const World *w, float alpha);

/* Adds the muzzle flash (when it shows) to the scene's lights. */
void actors_add_lights(Depth3Scene *scene, const World *w);
