/* =============================================================================
 * game/level_draw.h: a level's brushes, lights and sky into the 3D pass
 *
 * Drawing only READS the level. Every brush face becomes one polygon of the
 * depth-buffered pass (game/depth3d/depth3d.h) with its material's look.
 * ============================================================================= */
#pragma once

#include "game/depth3d/depth3d.h"
#include "game/level.h"

/* Every face of every brush. */
void level_draw(Depth3 *d, const Level *l);

/* A great cube round the eye, drawn with the sky pattern: stars and the
 * planet, which therefore never come nearer however far one walks. */
void level_draw_sky(Depth3 *d, Vec3 eye);

/* Puts the level's lights that reach nearest the eye into 'out' (at most
 * 'max'), nearest first; returns how many. */
int level_pick_lights(const Level *l, Vec3 eye, Depth3Light *out, int max);
