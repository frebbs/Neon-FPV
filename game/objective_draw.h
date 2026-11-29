/* =============================================================================
 * game/objective_draw.h: drawing the objective: the terminals, the locked
 * exit's force field, the beacon, their lights, and the objective's HUD
 *
 * Drawing only READS the World. The 3D parts go into the frame's Depth3
 * after the level (world_draw.c's draw_extra); the lights into its scene
 * before the pass; the HUD over the picture.
 * ============================================================================= */
#pragma once

#include "game/depth3d/depth3d.h"
#include "game/world.h"

/* The terminals (red screens, green once on), the force field over a
 * locked exit, the beacon. */
void objective_draw(Depth3 *d, const World *w, float alpha);

/* Each terminal's small light (red or green) and the beacon's once lit. */
void objective_add_lights(Depth3Scene *scene, const World *w);

/* The objective's line at the upper right, the USE prompt at a terminal,
 * the messages ("RELAY ONLINE"), the level's briefing at its start, and
 * the ending once the campaign is won. 'size': the HUD's text size. */
void objective_hud_draw(const World *w, Renderer *r, float size);
