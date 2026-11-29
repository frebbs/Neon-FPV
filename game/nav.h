/* =============================================================================
 * game/nav.h: where a monster can walk, and the way from anywhere to the player
 *
 * STAGE 4 (DESIGN.md): the zombie walks to the player round the walls. To
 * find its way it needs a map of the floors. The NAV is that map, built once
 * per level from the level's brushes (any level: nothing in it knows the
 * hangar):
 *   - a GRID of square COLUMNS over the level, seen from above (NAV_CELL
 *     metres a side, larger only for a very big level);
 *   - in each column, up to NAV_MAX_LAYERS NODES: the heights where a body
 *     (the player's box, pmove.h) can stand there: the floor, a gallery
 *     above it, the top of a crate. A place where the body would touch lava
 *     is never a node, so nothing that walks by the nav walks into lava;
 *   - LINKS from a node to a node in each of the 8 columns round it, where
 *     the body can walk from one to the other: a step up of at most
 *     tune.step_height (stairs, ramps), or a drop of at most
 *     tune.zombie_max_drop (off a ledge; a drop is one way), with nothing
 *     in the way (a box swept from one to the other: walls, columns,
 *     crates, railings stop it);
 *   - no link through a LOCKED door's slab (game/door.h): only the player
 *     with its key passes it; a plain door is left out of the map (it
 *     opens as a monster comes to it);
 *   - an EDGE flag on a node that cannot walk level to all 8 round it: the
 *     foot of a wall, the rim of a pit, the side of a bridge. Walking along
 *     an edge costs more (tune.zombie_edge_cost), so paths keep to the
 *     middle of a bridge and clear of corners.
 *
 * THE WAY: a FLOW FIELD. Dijkstra's search, run backwards from the node the
 * player stands on, gives every node the length of the shortest walk from it
 * to the player (nav_flow). A monster anywhere then only has to step to the
 * neighbour whose walk is shortest (nav_downhill), and every monster shares
 * one search. It is run again only when the player has moved to another
 * node, and the monsters ask for it a few times a second.
 *
 * Building it can be spread over the first ticks of a level (nav_build_begin
 * and nav_build_step): the monsters wait until it is whole.
 *
 * Ownership: a Nav is plain data (fixed arrays, no pointers, no malloc), kept
 * in the World (about 1.5 MB: the World is static). Building it is pure: the
 * same level always gives the same nav. Node and column numbers are 16-bit
 * (Uint16) to keep it small, so there are at most 65535 of each.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include <SDL3/SDL_stdinc.h>
#include "render3d/math3d.h"
#include "game/level.h"

enum {
    NAV_MAX_SIDE = 255,                            /* columns along x or z at most */
    NAV_MAX_COLUMNS = NAV_MAX_SIDE * NAV_MAX_SIDE, /* 65025: a column's number fits a Uint16 */
    NAV_MAX_LAYERS = 4,                            /* nodes in one column at most (2 bits each in a link) */
    NAV_MAX_NODES = 65535,
    NAV_DIRS = 8,                                  /* the columns round a column: E, NE, N, NW, W, SW, S, SE */
    NAV_FLOW_SLOTS = 6,                            /* flow fields kept at once (see Nav.flows) */
};

#define NAV_CELL 0.5f       /* metres: a column's side (the method's, not a design number) */
#define NAV_FAR  1.0e30f    /* a node's flow when the player cannot be walked to from it */

/* What a node is. */
enum { NAV_EDGE = 1 };

typedef struct NavNode {
    float  y;            /* the FEET's height standing here */
    Uint16 col;          /* its column's number (z * side_x + x) */
    Uint16 link_layer;   /* for each direction d, bits 2d..2d+1: which node (layer) of that column it links to */
    Uint8  links;        /* bit d: it can walk to the column in direction d */
    Uint8  flags;        /* NAV_EDGE */
} NavNode;

typedef struct Nav {
    bool    built;
    float   cell;                          /* metres a column's side */
    float   x0, z0;                        /* the middle of column (0, 0) */
    int     side_x, side_z;                /* columns along x and z */
    Uint16  col_first[NAV_MAX_COLUMNS];    /* the column's first node (its nodes follow in order, lowest first) */
    Uint8   col_count[NAV_MAX_COLUMNS];    /* how many */
    NavNode nodes[NAV_MAX_NODES];
    int     node_count;
    int     dropped;                       /* nodes refused (a full array or column): should stay 0 */
    int     build_step;                    /* a build spread over ticks: the blocks of columns done so far ... */
    int     build_steps;                   /* ... of these (nav_build_step) */

    /* The flow fields (nav_flow). Several are KEPT, each leading to its own
     * target node: the player's, and the places monsters that cannot reach
     * the player head for instead. Monsters with different goals then share
     * the searches already made, instead of each running a whole new one
     * every tick (a search of the outpost's map is the slowest thing in a
     * tick). A new target takes the slot used longest ago. */
    int     flow_target;                   /* the CURRENT field's target, -1 none yet (nav_walk reads that field) */
    int     flow_slot;                     /* which of flows[] it is */
    int     flow_targets[NAV_FLOW_SLOTS];  /* each slot's target, -1 empty */
    Uint32  flow_used[NAV_FLOW_SLOTS];     /* when each slot was last asked for (a counter) */
    Uint32  flow_clock;                    /* that counter */
    float   flows[NAV_FLOW_SLOTS][NAV_MAX_NODES];  /* metres of walk from each node to the slot's target (NAV_FAR: no way) */
    /* Each field's search goes only as far as it is needed (nav_reach) and
     * goes on later from where it stopped: so each slot keeps its own queue. */
    Uint16  heap[NAV_FLOW_SLOTS][NAV_MAX_NODES];      /* the search's queue: a binary heap of node numbers, nearest first */
    Uint16  heap_pos[NAV_FLOW_SLOTS][NAV_MAX_NODES];  /* where each node is in it (0xFFFF: not there) */
    int     heap_count[NAV_FLOW_SLOTS];
    int     search_budget;                 /* nodes nav_reach may still take out this tick; -1: no limit (nav_budget) */
    Uint16  scratch[NAV_MAX_NODES];        /* nav_nearest_reachable's own queue */
    Uint8   seen[NAV_MAX_NODES];           /* and what it has met */
} Nav;

/* Builds the nav of 'l' in one go (a few milliseconds for the hangar, about
 * 20 for the outpost in a Release build). */
void nav_build(Nav *n, const Level *l);

/* The same build SPREAD over several calls, so no one tick pays for all of
 * it (TD-007: the level-start hitch). nav_build_begin empties the nav and
 * lays out its grid; each nav_build_step then builds 'blocks' more blocks
 * of 16 x 16 columns (the outpost has a few hundred) and returns true once
 * the nav is whole (built). Until then the nav answers as an unbuilt one
 * (no nodes found). 'l' must be the same, unchanged level at every step;
 * the result is the same nav as nav_build's, node for node. */
void nav_build_begin(Nav *n, const Level *l);
bool nav_build_step(Nav *n, const Level *l, int blocks);

/* The node a body with its feet at 'feet' stands on: in its own column (or,
 * failing that, the nearest of the 8 round it), the highest node no higher
 * than a step above the feet and no more than 'below' metres under them
 * (more for a body in the air). -1: none (off the map, over lava). */
int nav_find(const Nav *n, Vec3 feet, float below);

/* Where a node is: the middle of its column, at its feet's height. */
Vec3 nav_pos(const Nav *n, int node);

/* Makes the CURRENT flow field the one leading to 'target' (a node): a kept
 * one if there is one, else a new one in the slot used longest ago, its
 * search only begun. Then nav_reach makes it go as far as a node. */
void nav_select(Nav *n, int target);

/* Goes on with the current field's search until 'node''s walk is final
 * (Dijkstra's search takes nodes out nearest first, so every node on the
 * way from it to the target, all nearer, is final too: nav_downhill from it
 * is right) or there is nothing left to search (then a node not reached is
 * NAV_FAR: no way). A monster needs only the field from where it stands:
 * the search stops at the furthest monster instead of covering the map. */
void nav_reach(Nav *n, int node);

/* Limits how many nodes the nav_reach calls from now on may search, in all
 * (-1: no limit, as after nav_build). The World sets it each tick, so a
 * search across a whole big map (the first of a level, or a far new goal)
 * is spread over a few ticks instead of stalling one: a nav_reach that
 * runs out leaves its node's walk unknown (nav_known) until a later tick
 * goes on with it. nav_flow ignores it. */
void nav_budget(Nav *n, int nodes);

/* True once the current field's walk at 'node' is final: reached by the
 * search, or the search is over (then NAV_FAR is truly "no way"). False
 * while a budgeted search has not got there yet. */
bool nav_known(const Nav *n, int node);

/* nav_select, then the whole search (every node's walk final). */
void nav_flow(Nav *n, int target);

/* The current flow field at 'node': metres of walk from it to the target
 * (NAV_FAR: no way, or no field yet). Final once nav_reach(n, node) or
 * nav_flow has run for this field. */
float nav_walk(const Nav *n, int node);

/* The flow's next node from 'node': the linked neighbour with the shortest
 * walk to the target. -1 if there is none (no way, or already there). */
int nav_downhill(const Nav *n, int node);

/* The node nearest 'pos' (sideways and up or down alike) within 'radius'
 * metres sideways, no higher than a step above it. -1: none. */
int nav_nearest(const Nav *n, Vec3 pos, float radius);

/* Of the nodes a body can walk to from 'from', the one nearest 'to' (as
 * nav_nearest measures). For when there is no way to the player: go as
 * near as possible. Uses its own queue (Nav.scratch); the flow fields are
 * kept. 'from' itself if nothing better; -1 if from < 0. */
int nav_nearest_reachable(Nav *n, int from, Vec3 to);

/* True if a body can walk STRAIGHT from 'from' (standing on node
 * 'from_node') to 'to' over linked nodes all the way, ending on 'to_node'
 * (-1: anywhere). Used to cut corners off the flow's zigzag and to walk
 * straight at a player in the open; never true over lava or a gap. */
bool nav_line(const Nav *n, int from_node, Vec3 from, Vec3 to, int to_node);
