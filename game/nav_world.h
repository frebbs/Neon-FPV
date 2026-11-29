/* =============================================================================
 * game/nav_world.h: the monsters' walking map, built from the level
 *
 * The map itself is the engine's (systems/nav3d.h: the grid of columns, the
 * nodes where a body can stand, the links, the flow fields to a target). This
 * file is the game's side of it: it answers the questions the map asks of a
 * world from the Level's brushes (game/level.h), and gives the map the
 * game's numbers:
 *   - the area: the PLAYED part of the level (round where the player starts,
 *     the things and the bot's route, grown by a margin, but no further than
 *     the brushes go: an outdoor level's ground runs out to the horizon, and
 *     a grid over all of it would need columns too coarse for stairs);
 *   - the body: the player's box standing (pmove.h), the step
 *     (tune.step_height), the drop a monster takes (tune.zombie_max_drop),
 *     the cost of walking along an edge (tune.zombie_edge_cost);
 *   - the forbidden spots: lava (a place where the body would touch it is
 *     never a node, so nothing that walks by the map walks into lava);
 *   - the barriers: a LOCKED door's slab (game/door.h), passed only by the
 *     player with its key. A plain door is left out of the map: it opens as
 *     a monster comes to it.
 *
 * The Nav3d is kept in the World (World.nav), built at a level's start over
 * the first ticks (nav_build_begin, then nav_build_step each tick).
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include "systems/nav3d.h"
#include "game/level.h"

#define NAV_CELL 0.5f   /* metres: a column's side (the method's, not a design number) */

/* The map's numbers for level 'l' (the area, the body, the walking numbers). */
Nav3dConfig nav_world_config(const Level *l);

/* Builds the map of 'l' in one go (a few milliseconds for the hangar, about
 * 20 for the outpost in a Release build). */
void nav_build(Nav3d *n, const Level *l);

/* The same build spread over several calls (nav3d_build_begin and
 * nav3d_build_step): 'l' must be the same, unchanged level at every step. */
void nav_build_begin(Nav3d *n, const Level *l);
bool nav_build_step(Nav3d *n, const Level *l, int blocks);
