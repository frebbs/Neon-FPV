/* =============================================================================
 * game/flora.h: alien plants and other props standing in a level
 *
 * A PROP is something a level places that is drawn as a posed shape (a tree,
 * a glowing plant, a rock) rather than as brushes. Where it should block the
 * player, its builder also adds an invisible or solid brush (a trunk). The
 * props are plain data in the Level (LevelProp); flora_draw (later) turns
 * them into triangles, swaying with the wind by 'time'.
 *
 * Ownership: the props live in the Level's fixed array; nothing to free.
 * ============================================================================= */
#pragma once

#include <SDL3/SDL_stdinc.h>
#include "game/level.h"

/* A tree of 'height' metres standing at 'base' (its foot, on the ground),
 * shaped by 'seed' (the same seed is always the same tree). Adds a prop and
 * a solid trunk brush. */
void flora_tree(Level *l, Vec3 base, float height, Uint32 seed);

/* A small plant or bush (no collision). */
void flora_plant(Level *l, Vec3 base, float size, Uint32 seed);

/* A rock (a solid brush, drawn as a prop). */
void flora_rock(Level *l, Vec3 base, float size, Uint32 seed);
