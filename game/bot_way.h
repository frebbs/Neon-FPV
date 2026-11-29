/* =============================================================================
 * game/bot_way.h: the demo bot's own way across the walking map
 *
 * The demo bot (game/demo_bot.c) walks to the level's terminals and then
 * its exit (TD-010). To find the way it reads the monsters' walking map
 * (game/nav.h) but never changes it: the Nav is part of the World, and the
 * bot only looks at the World, as a player looks at the screen. So the bot
 * keeps its OWN flow field: Dijkstra's search run backwards from the node
 * it is heading for, giving each node the length of the walk from it to
 * there; from where the bot stands it steps to the neighbour whose walk is
 * shortest, as a monster follows nav_downhill.
 *
 * The search goes only as far as the bot's own node (and on from there
 * later, if the bot is pushed further off), so a near goal costs little.
 * A field is a pure function of the walking map and the goal: two Worlds
 * in the same state get the same way (the tests run two side by side), so
 * a few fields are kept, each named by its map and goal, and reused.
 *
 * Ownership: the fields are this file's static memory (about 0.5 MB each,
 * never freed; no malloc). Not thread-safe: one bot plays at a time.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include "game/nav.h"

/* The walk from node 'from' to node 'goal' on 'n' (metres; NAV_FAR: no
 * way, or 'n' not built), searching only as far as needed. */
float bot_way_walk(const Nav *n, int goal, int from);

/* The next node from 'from' on the way to 'goal': the linked neighbour with
 * the shortest walk. -1: no way, or already there. */
int bot_way_next(const Nav *n, int goal, int from);
