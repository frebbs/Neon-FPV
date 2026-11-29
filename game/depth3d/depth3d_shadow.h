/* =============================================================================
 * game/depth3d/depth3d_shadow.h: the sun's shadow pass, inside depth3d
 *
 * PRIVATE to game/depth3d/: depth3d.c calls these; a game uses depth3d.h
 * only (its Depth3Scene's shadow_ fields, depth3_shadow_matrix and
 * depth3_end_casters).
 * ============================================================================= */
#pragma once

#include "game/depth3d/depth3d.h"

/* Records the shadow pass on r->cmd: the frame's casting triangles (the
 * vertex buffer already holds them), depth only, through 'sun_matrix'
 * ('sun_matrices': DEPTH3_SHADOW_CASCADES matrices of 16 floats one after
 * the other, from depth3_shadow_matrix), one draw per cascade into its half
 * of the map. Makes the shadow map, its sampler and pipeline
 * first if needed. False: no shadow map could be made (logged); then the
 * main pass cannot bind one and draws nothing. */
bool depth3_shadow_pass(Depth3 *d, Renderer *r, const Depth3Scene *scene, const float *sun_matrices);

/* Releases the shadow objects (safe if there are none). */
void depth3_shadow_release(Depth3 *d);
