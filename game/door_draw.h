/* =============================================================================
 * game/door_draw.h: drawing the doors, the keycards, and the keys on the HUD
 *
 * Drawing only READS the World. The 3D parts go into the frame's Depth3
 * after the level (world_draw.c's draw_extra); the lights into its scene
 * before the pass; the HUD over the picture.
 * ============================================================================= */
#pragma once

#include "game/depth3d/depth3d.h"
#include "game/world.h"

/* Every door where it is (blended between ticks), with light strips in its
 * key's colour, and every keycard not yet taken, turning over the floor. */
void doors_draw(Depth3 *d, const World *w, float alpha);

/* Each keycard's glow, and each locked door's. */
void doors_add_lights(Depth3Scene *scene, const World *w);

/* The keys held, as coloured cards at the lower left, and the doors' last
 * message in the middle ("YOU NEED THE BLUE KEY"). 'size': the HUD's text size. */
void doors_hud_draw(const World *w, Renderer *r, float size);

/* A key's colour (KEY_NONE: a plain door's teal), as the HUD and the 3D pass show it. */
Color door_key_color(int key);
