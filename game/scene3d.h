/* =============================================================================
 * game/scene3d.h: the one 3D pass, and the light and air of a scene
 *
 * The depth-buffered pass (game/depth3d/) owns GPU objects: there is ONE for
 * the whole run, made the first time a real frame asks for it and released by
 * the engine's shutdown (GAME_GPU_SHUTDOWN: fpv_gpu_shutdown, game_info.h).
 * Two places draw through it: the game (world_draw.c) and the title screens'
 * backdrop (backdrop.c), never in the same frame.
 * ============================================================================= */
#pragma once

#include "game/depth3d/depth3d.h"
#include "game/level.h"
#include "render/renderer.h"

/* The pass, ready for this frame: made on first use. NULL when it cannot draw
 * (a collecting renderer in the drawing tests, or a GPU without what it needs).
 * The pointer is BORROWED: the pass belongs to scene3d.c. */
Depth3 *scene3d_depth(Renderer *r);

/* Fills 'out' for an eye at 'eye' looking along 'yaw' and 'pitch' (radians),
 * at 'time' seconds (animated patterns), lit by the nearest lights of 'level':
 * the fog, the sun, the sky and the planet are the same everywhere. */
void scene3d_fill(Depth3Scene *out, const Level *level, Vec3 eye, float yaw, float pitch, float time);

/* More to draw in the same pass after the level (the game's monsters, the
 * gun in view): called with the pass and the caller's 'ctx' (BORROWED). */
typedef void (*Scene3Extra)(Depth3 *d, const void *ctx);

/* Draws 'level' (and the sky round it) seen as 'scene' says, then 'extra'
 * (may be NULL): the picture goes into the renderer's batch over the whole
 * game area. Nothing when the pass cannot draw. */
void scene3d_draw(Renderer *r, const Level *level, const Depth3Scene *scene, Scene3Extra extra, const void *ctx);
