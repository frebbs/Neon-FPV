/* =============================================================================
 * game/bot_way.h: the demo bot's own way across the walking map
 *
 * The demo bot (game/demo_bot.c) walks to the level's terminals and then
 * its exit (TD-010). To find the way it reads the monsters' walking map
 * (systems/nav3d.h) but never changes it: the Nav3d is part of the World,
 * and the bot only looks at the World, as a player looks at the screen. So the bot
 * keeps its OWN flow field: Dijkstra's search run backwards from the node
 * it is heading for, giving each node the length of the walk from it to
 * there; from where the bot stands it steps to the neighbour whose walk is
 * shortest, as a monster follows nav3d_downhill.
 *
 * The search goes only as far as the bot's own node (and on from there
 * later, if the bot is pushed further off), so a near goal costs little.
 * A field is a pure function of the walking map and the goal: two Worlds
 * in the same state get the same way (the tests run two side by side), so
 * a few fields are kept, each named by its map and goal, and reused.
 *
 * The EXTRAS: what the bot knows that the walking map does not.
 *   - BRIDGES (TD-019): the map has no way through a LOCKED door (the
 *     monsters never pass one), but the bot holding its key may. So the
 *     bot names, for each locked door it can open, a node on either side of
 *     its slab, and the search walks from one to the other as if linked.
 *   - BARRELS (game/barrel.h) are solid but not on the map (they go away):
 *     a node in the square round a standing barrel costs a long detour to
 *     step on, so the way goes round barrels where it can.
 * The extras are part of a field's key: a key picked up or a barrel gone
 * off makes new fields.
 *
 * Ownership: the fields are this file's static memory (about 0.6 MB each,
 * never freed; no malloc). Not thread-safe: one bot plays at a time. A
 * BotWayExtras is plain data the caller fills and owns; the functions only
 * read it (const), and copy it into the field they make.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include "game/nav_world.h"

enum { BOT_WAY_MAX_BRIDGES = 16, BOT_WAY_MAX_BARRELS = 32 };   /* more locked doors and barrels than a level has */

typedef struct BotWayExtras {
    /* Two-way links across doors the bot may open: from node bridge_a[k] to
     * node bridge_b[k] and back, a walk of bridge_cost[k] metres. */
    int   bridge_count;
    int   bridge_a[BOT_WAY_MAX_BRIDGES], bridge_b[BOT_WAY_MAX_BRIDGES];
    float bridge_cost[BOT_WAY_MAX_BRIDGES];
    /* The barrels standing (their feet), and the half side of the square
     * kept clear round each (the barrel's and the body's half widths, and
     * a little room), metres. */
    int   barrel_count;
    Vec3  barrels[BOT_WAY_MAX_BARRELS];
    float barrel_reach;
} BotWayExtras;

/* The walk from node 'from' to node 'goal' on 'n' (metres; NAV3D_FAR: no
 * way, or 'n' not built), searching only as far as needed, over the map's
 * links and the 'extras' (NULL: none). */
float bot_way_walk(const Nav3d *n, const BotWayExtras *extras, int goal, int from);

/* The next node from 'from' on the way to 'goal': the linked neighbour (or
 * the bridge's far end) with the shortest walk. -1: no way, or already there. */
int bot_way_next(const Nav3d *n, const BotWayExtras *extras, int goal, int from);

/* True if the flat line from 'from' to 'to' passes clear of the squares
 * round the barrels of 'extras' (NULL: none, always true). */
bool bot_way_clear(const BotWayExtras *extras, Vec3 from, Vec3 to);
