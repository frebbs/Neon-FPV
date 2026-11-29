/* =============================================================================
 * game/demo_bot.h: a simple player made of code
 *
 * It plays a level through, as a player would: a monster in sight, it
 * stands and shoots; a terminal in reach, it turns to it and presses USE;
 * otherwise it walks the walking map's way (game/bot_way.h) to the next
 * terminal still off, in the order the level places them, and once the
 * exit is open, to the exit, and steps on it (TD-010). Where it has no way
 * (no walking map yet, off the map) it walks the level's demo route
 * instead, turning towards one place after another, each for a few
 * seconds. It only reads the World, never changes it, and has no
 * randomness: the same World always gets the same inputs (its kept flow
 * fields are a pure function of the map and the goal), good for the attract
 * mode, the snapshots and the tests.
 * ============================================================================= */
#pragma once

#include "game/world.h"

/* Fills 'in' with this tick's presses for World 'w'. 'in' must be the same
 * struct every tick (it remembers what was held, to tell new presses). */
void demo_bot_input(const World *w, Input *in, Uint64 tick);
