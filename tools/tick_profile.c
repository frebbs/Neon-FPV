/* =============================================================================
 * tools/tick_profile.c: how long the rules take, tick by tick, on every level
 *
 * A command-line tool (built on request: cmake --build build --target
 * neon_neon_fpv_tick_profile). For each level of the campaign it times
 * building the level (world_start or the campaign's next level: the brushes
 * and the grid; the monsters' walking map is built over the first ticks,
 * and is timed in one go apart, for comparison), then lets the demo bot play it for a number
 * of seconds, immortal, timing every World tick. It prints the average, the
 * slow end (99th percentile) and the worst tick, and how many ticks went over
 * a budget: a tick at 60 Hz has 16.7 ms for the rules AND the drawing, so a
 * rules tick over 2 ms is a stutter waiting to happen in a slow build.
 *
 *     neon_neon_fpv_tick_profile [seconds per level]     (default 60)
 *
 * No window, no GPU: only the World (game/world.h), as the tests run it.
 * Run it on a Release build for real numbers, on a Debug build to see what
 * the sanitizers cost. The World is big: 'static', not on the stack.
 * ============================================================================= */
#include <stdio.h>
#include <stdlib.h>
#include <SDL3/SDL.h>
#include "core/config.h"
#include "game/world.h"
#include "game/combat.h"
#include "game/campaign.h"
#include "game/demo_bot.h"

enum { MAX_TICKS = 60 * 600 };

static World g_world;
static double g_ticks_ms[MAX_TICKS];   /* this level's tick times, milliseconds */

static double now_ms(void)
{
    return (double)SDL_GetPerformanceCounter() * 1000.0 / (double)SDL_GetPerformanceFrequency();
}

/* qsort's comparison: two doubles, smaller first. */
static int by_value(const void *a, const void *b)
{
    const double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

/* Plays the current level for 'ticks' ticks with the bot and prints the times. */
static void play_level(World *w, int ticks, double build_ms)
{
    static Input in;   /* static: the bot remembers what was held between ticks */
    SDL_memset(&in, 0, sizeof in);
    double total = 0.0;
    int over = 0, worst_tick = 0, nav_ticks = -1;
    for (int t = 0; t < ticks; t++) {
        demo_bot_input(w, &in, (Uint64)t);
        const double start = now_ms();
        world_update(w, &in, GAME_TICK_DT);
        g_ticks_ms[t] = now_ms() - start;
        if (nav_ticks < 0 && w->nav.built) nav_ticks = t + 1;
        total += g_ticks_ms[t];
        if (g_ticks_ms[t] > 2.0) over++;
        if (g_ticks_ms[t] > g_ticks_ms[worst_tick]) worst_tick = t;
    }
    const double worst = g_ticks_ms[worst_tick];
    qsort(g_ticks_ms, (size_t)ticks, sizeof g_ticks_ms[0], by_value);
    printf("level %d %-16s start %6.1f ms | tick avg %.3f p99 %.3f max %.2f ms (tick %d) | over 2 ms: %d of %d | kills %d\n",
           w->campaign.level + 1, campaign_level_name(w->campaign.level), build_ms, total / ticks,
           g_ticks_ms[ticks * 99 / 100], worst, worst_tick, over, ticks, w->campaign.level_kills);
    printf("        walking map whole after %d ticks (%d blocks, %d nodes)\n", nav_ticks, w->nav.build_steps,
           w->nav.node_count);
}

/* The walking map built in one go, as before it was spread over ticks: what
 * a level start would freeze for. Timed on a copy (static: a Nav is big). */
static double nav_whole_ms(const World *w)
{
    static Nav copy;
    const double start = now_ms();
    nav_build(&copy, &w->level);
    return now_ms() - start;
}

int main(int argc, char **argv)
{
    const int seconds = argc > 1 ? SDL_clamp((int)strtol(argv[1], NULL, 10), 1, 600) : 60;
    const int ticks = seconds * 60;
    World *w = &g_world;
    for (int level = 0; level < campaign_level_count(); level++) {
        const GameSetup setup = { .mode = MODE_CLASSIC, .difficulty = DIFFICULTY_NORMAL, .seed = 1 };
        double start = now_ms();
        world_start(w, &setup);
        double build_ms = now_ms() - start;
        if (level > 0) {   /* the next level, built as the campaign builds it on reaching an exit */
            start = now_ms();
            w->campaign.level = level;
            w->wave = level + 1;
            campaign_build_level(w);
            combat_level_start(w);
            build_ms = now_ms() - start;
        }
        w->cheat_immortal = true;   /* the bot plays on, whatever hits it */
        const LevelGrid *g = &w->level.grid;
        printf("level %d: %d brushes, grid %s %dx%d squares of %.1f m, %d listed\n", level + 1,
               w->level.brush_count, g->built ? "built" : "NOT built", g->side_x, g->side_z, (double)g->cell,
               g->first[g->side_x * g->side_z]);
        printf("        walking map in one go: %.1f ms\n", nav_whole_ms(w));
        play_level(w, ticks, build_ms);
    }
    return 0;
}
