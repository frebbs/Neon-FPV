/* =============================================================================
 * tests/test_campaign.c: the campaign's levels and its progression, run headless
 *
 * Every level of the campaign (game/campaign.c's table) must build whole,
 * start the player where the box fits, place its monsters on walkable
 * ground clear of the lava, have an exit the nav can walk to from the
 * start, and a demo route the bot can walk round. Then the progression:
 * touching the exit scores the bonus and builds the next level (the wave
 * goes up, the player stands at its start, its monsters are placed);
 * dying there comes back at that level's start; the last exit wins the
 * campaign and ends the game. The same seed and inputs play the same game.
 * A World is big: 'static', in the program's memory, not on the stack.
 * ============================================================================= */

#include "test_common.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"
#include "game/combat.h"
#include "game/demo_bot.h"
#include "game/door.h"
#include "game/objective.h"
#include "game/pmove.h"

static World g_world;

/* A box of half size 'half' standing with its bottom at 'feet': room for
 * it, and something solid just under its middle. */
static bool stands(const Level *l, Vec3 feet, Vec3 half)
{
    const Vec3 centre = vec3(feet.x, feet.y + half.y + 0.02f, feet.z);
    return level_box_fits(l, centre, half) && level_point_solid(l, vec3(feet.x, feet.y - 0.1f, feet.z), 0.0f);
}

/* Builds campaign level 'level' into g_world, as the campaign does. */
static World *build(int level)
{
    World *w = &g_world;
    start_game(w, 5, DIFFICULTY_NORMAL);
    w->campaign.level = level;
    campaign_build_level(w);
    combat_level_start(w);
    nav_build_step(&w->nav, &w->level, w->nav.build_steps);   /* the walking map whole now, not over the first ticks */
    return w;
}

static const LevelThing *find_exit(const Level *l)
{
    for (int i = 0; i < l->thing_count; i++) {
        if (l->things[i].type == THING_EXIT) return &l->things[i];
    }
    return NULL;
}

/* Each level: whole, a spawn that fits, an exit, monsters that stand. */
static void test_levels_build(void)
{
    CHECK(campaign_level_count() >= 2);
    for (int i = 0; i < campaign_level_count(); i++) {
        const World *w = build(i);
        const Level *l = &w->level;
        printf("  level %d %s: %d brushes, %d lights, %d monsters\n", i + 1, campaign_level_name(i), l->brush_count,
               l->light_count, w->campaign.level_monsters);
        CHECK(l->dropped == 0 && w->nav.dropped == 0);
        const Vec3 half = pmove_half(false);
        CHECK(level_box_fits(l, pmove_centre(l->spawn, false), half));
        CHECK(find_exit(l) != NULL && l->route_count > 0);
        CHECK(w->campaign.level_monsters >= 10 && world_monsters_alive(w) == w->campaign.level_monsters);
        for (int t = 0; t < l->thing_count; t++) {
            const LevelThing *k = &l->things[t];
            if (k->type != THING_MONSTER && k->type != THING_EXIT) continue;
            const bool ok = stands(l, k->pos, half) &&
                            !level_box_touches_lava(l, vec3_add(k->pos, vec3(0, half.y, 0)), half, 0.5f);
            if (!ok) fprintf(stderr, "level %d thing %d at (%.1f, %.1f, %.1f) does not stand\n", i, t, (double)k->pos.x, (double)k->pos.y, (double)k->pos.z);
            CHECK(ok);
            if (k->type == THING_MONSTER) CHECK(k->kind >= 0 && k->kind < MONSTER_KIND_COUNT);
        }
    }
}

/* The nav walks from the start to the exit, and to every monster that walks. */
static void test_nav_reaches_exit(void)
{
    for (int i = 0; i < campaign_level_count(); i++) {
        World *w = build(i);
        const LevelThing *e = find_exit(&w->level);
        const int from = nav3d_find(&w->nav, vec3(w->level.spawn.x, w->level.spawn.y - 0.05f, w->level.spawn.z), 1.0f);
        const int to = e != NULL ? nav3d_find(&w->nav, e->pos, 1.0f) : -1;
        CHECK(from >= 0 && to >= 0);
        if (from < 0 || to < 0) continue;
        nav3d_flow(&w->nav, to);
        if (nav3d_walk(&w->nav, from) >= NAV3D_FAR) fprintf(stderr, "level %d: no way from the start to the exit\n", i);
        CHECK(nav3d_walk(&w->nav, from) < NAV3D_FAR);
    }
}

static float wrap_angle(float a)
{
    while (a > SDL_PI_F) a -= 2.0f * SDL_PI_F;
    while (a < -SDL_PI_F) a += 2.0f * SDL_PI_F;
    return a;
}

/* Once round each level's demo route, steered as the bot steers: every
 * leg's end is passed within 0.8 m in its time, the lava never touched.
 * The doors (game/door.h) work meanwhile, so a route may pass a plain door
 * (it opens as the walker comes to it) but never a locked one. */
static void test_routes(void)
{
    for (int i = 0; i < campaign_level_count(); i++) {
        World *w = build(i);
        const Level *l = &w->level;
        Player *p = &w->player;   /* the World's own player, borrowed: the doors open for it */
        pmove_spawn(p, l->spawn, l->spawn_yaw);
        bool lava = false;
        for (int g = 0; g < l->route_count; g++) {
            const LevelLeg *leg = &l->route[g];
            float miss = 1e9f;
            for (int t = 0; t < (int)(leg->seconds * (float)GAME_TICK_RATE); t++) {
                const float dx = leg->x - p->pos.x, dz = leg->z - p->pos.z;
                const float dist = SDL_sqrtf(dx * dx + dz * dz);
                const float turn = dist > 0.6f ? wrap_angle(SDL_atan2f(dx, dz) - p->yaw) : 0.0f;
                p->yaw = wrap_angle(p->yaw + SDL_clamp(turn * 0.3f, -0.12f, 0.12f));
                MoveCmd cmd = { 0 };
                cmd.forward = (SDL_fabsf(turn) < 0.5f && dist > 0.4f) ? SDL_min(1.0f, dist / 1.5f) : 0.0f;
                pmove_tick(p, l, &cmd, GAME_TICK_DT);
                doors_tick(w, GAME_TICK_DT);
                lava = lava || p->in_lava;
                miss = SDL_min(miss, SDL_sqrtf((leg->x - p->pos.x) * (leg->x - p->pos.x) + (leg->z - p->pos.z) * (leg->z - p->pos.z)));
            }
            if (miss > 0.8f) fprintf(stderr, "level %d leg %d (%.1f, %.1f): ended at (%.1f, %.1f, %.1f)\n", i, g, (double)leg->x, (double)leg->z, (double)p->pos.x, (double)p->pos.y, (double)p->pos.z);
            CHECK(miss <= 0.8f);
        }
        CHECK(!lava);
    }
}

/* Opens the level's exit (its objective done: game/objective.h) and puts
 * the player's feet on its pad. */
static void step_on_exit(World *w)
{
    objective_force_done(w);
    const LevelThing *e = find_exit(&w->level);
    CHECK(e != NULL);
    if (e != NULL) pmove_spawn(&w->player, vec3_add(e->pos, vec3(0, 0.05f, 0)), 0.0f);
}

/* The exit: the bonus, the next level and wave; a death there comes back
 * at its start; the last exit wins and ends the game. */
static void test_progression(void)
{
    World *w = &g_world;
    Input in = { 0 };
    start_game(w, 9, DIFFICULTY_NORMAL);
    world_cheat_set_immortal(w, true);   /* nothing bites while it walks about */
    CHECK(w->wave == 1 && w->campaign.level == 0 && !w->campaign.won);
    run_ticks(w, &in, 10);
    CHECK(w->wave == 1);
    step_on_exit(w);
    const int before = w->score;
    run_ticks(w, &in, 1);
    const int bonus = (int)((float)tune.level_bonus * difficulty_profile(DIFFICULTY_NORMAL)->score_multiplier);
    CHECK(saw_event(w, EVT_LEVEL_EXIT, 1) && saw_event(w, EVT_WAVE_STARTED, -1));
    CHECK(w->campaign.level == 1 && w->wave == 2 && w->score == before + bonus);
    CHECK(w->phase == PHASE_PLAYING && w->campaign.level_time < 0.1f);
    static Level station;
    level_build_station(&station);
    CHECK(w->level.brush_count == station.brush_count);
    CHECK(SDL_fabsf(w->player.pos.z - station.spawn.z) < 0.5f);
    CHECK(w->campaign.level_monsters >= 10 && world_monsters_alive(w) == w->campaign.level_monsters);
    bool pickups = false;
    for (int i = 0; i < w->pickups.count; i++) pickups = pickups || pickups3_present(&w->pickups, i);
    CHECK(pickups);

    /* Down on level 2: back at its start. */
    world_cheat_set_immortal(w, false);
    w->dead = true;
    w->dead_time = 0.0f;
    w->player.pos = vec3(10, 0.05f, 0);
    run_ticks(w, &in, (int)(tune.death_time / GAME_TICK_DT) + 2);
    CHECK(!w->dead && w->campaign.level == 1);
    CHECK(SDL_fabsf(w->player.pos.x - station.spawn.x) < 0.5f && SDL_fabsf(w->player.pos.z - station.spawn.z) < 0.5f);

    /* On through the levels after it, to the last exit. */
    while (w->campaign.level + 1 < campaign_level_count() && w->phase == PHASE_PLAYING) {
        step_on_exit(w);
        run_ticks(w, &in, 1);
    }
    step_on_exit(w);
    run_ticks(w, &in, 1);
    CHECK(saw_event(w, EVT_CAMPAIGN_WON, -1) && saw_event(w, EVT_GAME_OVER, -1));
    CHECK(w->campaign.won && w->phase == PHASE_GAME_OVER && w->wave == campaign_level_count());
}

/* Kills count into the level's. */
static void test_level_kills(void)
{
    World *w = &g_world;
    Input in = { 0 };
    start_game(w, 3, DIFFICULTY_NORMAL);
    w->kills += 2;   /* as combat.c counts them */
    run_ticks(w, &in, 1);
    CHECK(w->campaign.level_kills == 2);
}

/* The same seed and the bot's inputs play the same game, over both levels. */
static void test_determinism(void)
{
    static World a, b;
    Input ia = { 0 }, ib = { 0 };
    start_game(&a, 77, DIFFICULTY_NORMAL);
    start_game(&b, 77, DIFFICULTY_NORMAL);
    world_cheat_set_immortal(&a, true);
    world_cheat_set_immortal(&b, true);
    for (int t = 0; t < GAME_TICK_RATE * 20; t++) {
        if (t == GAME_TICK_RATE * 10) {   /* on to the station half way */
            step_on_exit(&a);
            step_on_exit(&b);
        }
        demo_bot_input(&a, &ia, (Uint64)t);
        demo_bot_input(&b, &ib, (Uint64)t);
        world_update(&a, &ia, GAME_TICK_DT);
        world_update(&b, &ib, GAME_TICK_DT);
    }
    CHECK(a.campaign.level == 1 && b.campaign.level == 1);
    CHECK(a.score == b.score && a.kills == b.kills && a.gun.shots == b.gun.shots);
    CHECK(SDL_memcmp(&a.player.pos, &b.player.pos, sizeof a.player.pos) == 0);
    bool same = true;
    for (int i = 0; i < MONSTER_MAX; i++) {
        same = same && a.monsters[i].active == b.monsters[i].active &&
               SDL_memcmp(&a.monsters[i].body.pos, &b.monsters[i].body.pos, sizeof(Vec3)) == 0;
    }
    CHECK(same);
}

/* The attract mode's bot finds monsters to shoot on each level. */
static void test_bot_fights(void)
{
    for (int i = 0; i < campaign_level_count(); i++) {
        World *w = build(i);
        world_cheat_set_immortal(w, true);
        Input in = { 0 };
        for (int t = 0; t < GAME_TICK_RATE * 60 && w->gun.shots == 0; t++) {
            demo_bot_input(w, &in, (Uint64)t);
            world_update(w, &in, GAME_TICK_DT);
        }
        printf("  level %d: the bot fired %d, killed %d\n", i + 1, w->gun.shots, w->kills);
        CHECK(w->gun.shots > 0);
    }
}

/* Plays the bot on 'w' (immortal) for at most 'seconds', until the level
 * changes or the game ends. True if it left the level by its exit. */
static bool bot_leaves_level(World *w, int seconds)
{
    static Input in;   /* static: the bot remembers what was held between ticks */
    SDL_memset(&in, 0, sizeof in);
    const int level = w->campaign.level;
    for (int t = 0; t < GAME_TICK_RATE * seconds; t++) {
        const int terminals = w->campaign.objective.done_count;   /* before the exit starts the next level's */
        demo_bot_input(w, &in, (Uint64)t);
        world_update(w, &in, GAME_TICK_DT);
        if (saw_event(w, EVT_LEVEL_EXIT, level + 1)) {
            printf("  level %d: the bot left by the exit after %.1f s, %d terminal(s) switched on, %d kills\n",
                   level + 1, (double)t / (double)GAME_TICK_RATE, terminals, w->kills);
            return true;
        }
    }
    printf("  level %d: the bot did not reach the exit in %d s (at %.1f, %.1f, %.1f; %d of %d terminals)\n", level + 1,
           seconds, (double)w->player.pos.x, (double)w->player.pos.y, (double)w->player.pos.z,
           w->campaign.objective.done_count, w->campaign.objective.needed);
    return false;
}

/* TD-010: the bot finishes levels. On level 1 by its own play: it switches
 * on the terminals and walks out by the exit. On every level with the
 * objective done for it (NEON_OBJECTIVE=done's way): it heads for the exit. */
static void test_bot_finishes(void)
{
    World *w = build(0);
    world_cheat_set_immortal(w, true);
    CHECK(bot_leaves_level(w, 240));
    CHECK(w->campaign.level == 1);
    for (int i = 0; i < campaign_level_count(); i++) {
        w = build(i);
        world_cheat_set_immortal(w, true);
        objective_force_done(w);
        CHECK(bot_leaves_level(w, 180));
    }
}

int main(void)
{
    printf("test_campaign\n");
    test_levels_build();
    test_nav_reaches_exit();
    test_routes();
    test_progression();
    test_level_kills();
    test_determinism();
    test_bot_fights();
    test_bot_finishes();
    return test_finish();
}
