/* =============================================================================
 * game/demo_bot.h: a simple player made of code
 *
 * Stage 3: it walks a tour of the test level on foot, turning towards one
 * place after another (each for a few seconds) and walking ahead: over the
 * lava pit's bridge, up the stairs to the gallery, up the ramp to the deck,
 * hopping on some legs. It only reads
 * what a player could see, and has no randomness or memory of its own (the
 * place it heads for follows from the tick), so the same World always gets
 * the same inputs: good for the attract mode, the snapshots and the tests.
 * ============================================================================= */
#pragma once

#include "game/world.h"

/* Fills 'in' with this tick's presses for World 'w'. 'in' must be the same
 * struct every tick (it remembers what was held, to tell new presses). */
void demo_bot_input(const World *w, Input *in, Uint64 tick);
