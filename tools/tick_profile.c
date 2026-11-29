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
 *     neon_neon_fpv_tick_profile [seconds per level] [--mortal] [--seeds N] [--trace] [--tuning FILE]
 *
 * (60 seconds by default.) --mortal: the bot can be hurt and die (with
 * lives without end), and each level's line says how often it died and the
 * health it lost: a rough measure of a level's difficulty, for tuning.
 * --seeds N: the campaign played N times, with the seeds 1..N (the monsters'
 * dice differ), for a measure less at the mercy of one game's luck.
 * --trace: every 5 seconds where the bot is, its health, the terminals on
 * and the keys held, and where each death happened.
 * --tuning: the numbers of FILE on top of the baked ones (as F7 in a Debug
 * game), to compare a change with the numbers before it.
 *
 * No window, no GPU: only the World (game/world.h), as the tests run it.
 * Run it on a Release build for real numbers, on a Debug build to see what
 * the sanitizers cost. The World is big: 'static', not on the stack.
 * ============================================================================= */
#include <stdio.h>
#include <stdlib.h>
#include <SDL3/SDL.h>
#include "core/config.h"
#include "core/tuning.h"
#include "game/world.h"
#include "game/combat.h"
#include "game/campaign.h"
#include "game/demo_bot.h"
#include "game/door.h"

enum { MAX_TICKS = 60 * 600 };

static World g_world;
static bool g_mortal;   /* --mortal */
static bool g_trace;    /* --trace */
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

/* --trace: tick 't''s line, every 5 seconds, and a death's ('died'). */
static void trace_tick(const World *w, int t, bool died)
{
    const double s = (double)t / (double)GAME_TICK_RATE;
    const Vec3 p = w->player.pos;
    if (died) printf("        died at %.1f s at (%.1f, %.1f, %.1f)\n", s, (double)p.x, (double)p.y, (double)p.z);
    if (t % (GAME_TICK_RATE * 5) != 0) return;
    printf("        %5.1f s: at (%.1f, %.1f, %.1f), health %d, %d of %d terminals, keys", s, (double)p.x, (double)p.y,
           (double)p.z, w->vitals.health, w->campaign.objective.done_count, w->campaign.objective.needed);
    for (int k = KEY_RED; k < KEY_COUNT; k++) {
        if (w->doors.keys[k]) printf(" %s", door_key_name((KeyColor)k));
    }
    printf("\n");
}

/* Plays the current level for 'ticks' ticks with the bot (or until it
 * leaves by the exit) and prints the times. */
static void play_level(World *w, int ticks, double build_ms)
{
    const int level = w->campaign.level, kills_before = w->kills;
    static Input in;   /* static: the bot remembers what was held between ticks */
    SDL_memset(&in, 0, sizeof in);
    double total = 0.0;
    int over = 0, worst_tick = 0, nav_ticks = -1, nav_steps = 0, nav_nodes = 0, deaths = 0, lost = 0, played = 0;
    for (int t = 0; t < ticks && w->campaign.level == level && w->phase == PHASE_PLAYING; t++, played++) {
        demo_bot_input(w, &in, (Uint64)t);
        const bool was_dead = w->dead;
        const int health = w->vitals.health;
        const double start = now_ms();
        world_update(w, &in, GAME_TICK_DT);
        g_ticks_ms[t] = now_ms() - start;
        deaths += w->dead && !was_dead;
        if (g_trace) trace_tick(w, t, w->dead && !was_dead);
        if (!was_dead && w->campaign.level == level) lost += SDL_max(0, health - w->vitals.health);
        if (nav_ticks < 0 && w->nav.built) {
            nav_ticks = t + 1;
            nav_steps = w->nav.build_steps;
            nav_nodes = w->nav.node_count;
        }
        total += g_ticks_ms[t];
        if (g_ticks_ms[t] > 2.0) over++;
        if (g_ticks_ms[t] > g_ticks_ms[worst_tick]) worst_tick = t;
    }
    if (played == 0) return;
    const double worst = g_ticks_ms[worst_tick];
    qsort(g_ticks_ms, (size_t)played, sizeof g_ticks_ms[0], by_value);
    printf("level %d %-16s start %6.1f ms | tick avg %.3f p99 %.3f max %.2f ms (tick %d) | over 2 ms: %d of %d | kills %d\n",
           level + 1, campaign_level_name(level), build_ms, total / played, g_ticks_ms[played * 99 / 100], worst,
           worst_tick, over, played, w->kills - kills_before);
    printf("        walking map whole after %d ticks (%d blocks, %d nodes)\n", nav_ticks, nav_steps, nav_nodes);
    if (played < ticks) printf("        the bot left by the exit after %.1f s\n", (double)played / (double)GAME_TICK_RATE);
    if (g_mortal) printf("        mortal: died %d times, lost %d health\n", deaths, lost);
}

/* The walking map built in one go, as before it was spread over ticks: what
 * a level start would freeze for. Timed on a copy (static: a Nav3d is big). */
static double nav_whole_ms(const World *w)
{
    static Nav3d copy;
    const double start = now_ms();
    nav_build(&copy, &w->level);
    return now_ms() - start;
}

/* Every level of the campaign in turn, each from a fresh game with 'seed'. */
static void play_campaign(int ticks, Uint64 seed)
{
    World *w = &g_world;
    for (int level = 0; level < campaign_level_count(); level++) {
        const GameSetup setup = { .mode = MODE_CLASSIC, .difficulty = DIFFICULTY_NORMAL, .seed = seed };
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
        w->cheat_immortal = !g_mortal;   /* the bot plays on, whatever hits it */
        w->cheat_infinite_lives = g_mortal;   /* or dies and comes back, as often as it must */
        const LevelGrid *g = &w->level.grid;
        printf("level %d: %d brushes, grid %s %dx%d squares of %.1f m, %d listed\n", level + 1,
               w->level.brush_count, g->built ? "built" : "NOT built", g->side_x, g->side_z, (double)g->cell,
               g->first[g->side_x * g->side_z]);
        printf("        walking map in one go: %.1f ms\n", nav_whole_ms(w));
        play_level(w, ticks, build_ms);
    }
}

int main(int argc, char **argv)
{
    int seconds = 60, seeds = 1;
    for (int i = 1; i < argc; i++) {
        if (SDL_strcmp(argv[i], "--mortal") == 0) {
            g_mortal = true;
        } else if (SDL_strcmp(argv[i], "--seeds") == 0 && i + 1 < argc) {
            const int asked = (int)strtol(argv[++i], NULL, 10);   /* apart: SDL_clamp names its value more than once */
            seeds = SDL_clamp(asked, 1, 100);
        } else if (SDL_strcmp(argv[i], "--trace") == 0) {
            g_trace = true;
        } else if (SDL_strcmp(argv[i], "--tuning") == 0 && i + 1 < argc) {
            if (!tuning_load_file(&tune, argv[++i])) fprintf(stderr, "could not read %s\n", argv[i]);
        } else {
            seconds = SDL_clamp((int)strtol(argv[i], NULL, 10), 1, 600);
        }
    }
    const int ticks = seconds * 60;
    for (int seed = 1; seed <= seeds; seed++) {
        if (seeds > 1) printf("seed %d\n", seed);
        play_campaign(ticks, (Uint64)seed);
    }
    return 0;
}
