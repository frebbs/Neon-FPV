/* =============================================================================
 * tests/test_objective.c: the levels' objectives, run headless
 *
 * Every campaign level that has terminals: each one stands on solid ground
 * with a place in front of it where the player stands and can use it.
 * Then the rules: the exit stays locked (and says so once per visit) until
 * every terminal is on; USE needs the player near, in front and looking at
 * the screen; a terminal switched on stays on after a death within the
 * level; the next level starts its own objective from nothing; a level with
 * no terminals has its exit open. And the story's words: only the
 * characters the HUD's font has.
 * A World is big: 'static', in the program's memory, not on the stack.
 * ============================================================================= */

#include "test_common.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"
#include "game/combat.h"
#include "game/demo_bot.h"
#include "game/objective.h"
#include "game/pmove.h"
#include "game/story.h"

static World g_world;

/* Where the player stands to use terminal 't': 1.1 m in front of its screen, on its floor. */
static Vec3 stand_spot(const LevelThing *t)
{
    const Vec3 f = objective_facing(t->yaw), s = objective_screen(t);
    return vec3(s.x + f.x * 1.1f, t->pos.y + 0.05f, s.z + f.z * 1.1f);
}

/* Stands the player at 'feet' looking at 'at' (still: no speed). */
static void stand_looking(World *w, Vec3 feet, Vec3 at)
{
    pmove_spawn(&w->player, feet, 0.0f);
    const Vec3 to = vec3_sub(at, world_eye(w, 1.0f));
    w->player.yaw = SDL_atan2f(to.x, to.z);
    w->player.pitch = SDL_atan2f(-to.y, SDL_sqrtf(to.x * to.x + to.z * to.z));
}

/* One tick with USE pressed (a new press). */
static void press_use(World *w)
{
    Input in = { 0 };
    in.down[ACTION_USE] = in.pressed[ACTION_USE] = true;
    world_update(w, &in, GAME_TICK_DT);
}

static int find_thing(const Level *l, ThingType type, int nth)
{
    for (int i = 0; i < l->thing_count; i++) {
        if (l->things[i].type == type && nth-- == 0) return i;
    }
    return -1;
}

static World *level(int n)
{
    World *w = &g_world;
    start_game(w, 11, DIFFICULTY_NORMAL);
    world_cheat_set_immortal(w, true);   /* nothing bites while it stands about */
    if (n > 0) {
        w->campaign.level = n;
        campaign_build_level(w);
        combat_level_start(w);
    }
    return w;
}

/* Each terminal stands, and can be used from in front of it. */
static void test_terminals_placed(void)
{
    CHECK(level(0)->campaign.objective.needed == 3);
    CHECK(level(1)->campaign.objective.needed == 2);
    CHECK(level(2)->campaign.objective.needed == 3);
    for (int n = 0; n < campaign_level_count(); n++) {
        World *w = level(n);
        for (int k = 0; k < w->campaign.objective.needed; k++) {
            const int i = find_thing(&w->level, THING_TERMINAL, k);
            const LevelThing *t = &w->level.things[i];
            CHECK(level_point_solid(&w->level, vec3_add(t->pos, vec3(0, -0.1f, 0)), 0.0f));
            const Vec3 feet = stand_spot(t);
            const bool fits = level_box_fits(&w->level, pmove_centre(feet, false), pmove_half(false)) &&
                              level_point_solid(&w->level, vec3(feet.x, feet.y - 0.2f, feet.z), 0.0f);
            stand_looking(w, feet, objective_screen(t));
            const bool usable = objective_target(w) == i;
            if (!fits || !usable) fprintf(stderr, "level %d terminal %d at (%.1f, %.1f, %.1f): fits %d usable %d\n", n, k, (double)t->pos.x, (double)t->pos.y, (double)t->pos.z, fits, usable);
            CHECK(fits && usable);
        }
    }
}

/* The exit says LOCKED once per visit and lets no one out. */
static void test_exit_locked(void)
{
    World *w = level(0);
    const LevelThing *e = &w->level.things[find_thing(&w->level, THING_EXIT, 0)];
    CHECK(!objective_exit_open(w));
    pmove_spawn(&w->player, vec3_add(e->pos, vec3(0, 0.05f, 0)), 0.0f);
    Input in = { 0 };
    run_ticks(w, &in, 1);
    CHECK(saw_event(w, EVT_EXIT_LOCKED, 3) && w->campaign.level == 0);
    CHECK(w->campaign.objective.message == OBJECTIVE_MSG_LOCKED);
    run_ticks(w, &in, 30);
    CHECK(!saw_event(w, EVT_EXIT_LOCKED, -1) && w->campaign.level == 0 && w->wave == 1);
    pmove_spawn(&w->player, w->level.spawn, 0.0f);
    run_ticks(w, &in, 1);
    pmove_spawn(&w->player, vec3_add(e->pos, vec3(0, 0.05f, 0)), 0.0f);
    run_ticks(w, &in, 1);
    CHECK(saw_event(w, EVT_EXIT_LOCKED, -1));   /* a new visit: said again */
}

/* USE: only near, in front and looking; once per terminal; the last opens the exit. */
static void test_use_rules(void)
{
    World *w = level(0);
    const int i = find_thing(&w->level, THING_TERMINAL, 0);
    const LevelThing *t = &w->level.things[i];
    const Vec3 screen = objective_screen(t), f = objective_facing(t->yaw);
    /* Near but looking away. */
    stand_looking(w, stand_spot(t), vec3_add(screen, vec3_scale(f, 6.0f)));
    press_use(w);
    CHECK(w->campaign.objective.done_count == 0);
    /* Looking at it from too far. */
    stand_looking(w, vec3(screen.x + f.x * 5.0f, t->pos.y + 0.05f, screen.z + f.z * 5.0f), screen);
    press_use(w);
    CHECK(w->campaign.objective.done_count == 0 && !saw_event(w, EVT_OBJECTIVE_STEP, -1));
    /* Near and looking: on. */
    stand_looking(w, stand_spot(t), screen);
    CHECK(objective_target(w) == i);
    press_use(w);
    CHECK(saw_event(w, EVT_OBJECTIVE_STEP, 1) && w->campaign.objective.done[i] && w->campaign.objective.done_count == 1);
    CHECK(objective_target(w) == -1);   /* already on: nothing more to use */
    press_use(w);
    CHECK(w->campaign.objective.done_count == 1);
    /* The others: the last one says DONE and the exit opens. */
    for (int k = 1; k < w->campaign.objective.needed; k++) {
        const LevelThing *o = &w->level.things[find_thing(&w->level, THING_TERMINAL, k)];
        CHECK(!objective_exit_open(w));
        stand_looking(w, stand_spot(o), objective_screen(o));
        press_use(w);
    }
    CHECK(saw_event(w, EVT_OBJECTIVE_DONE, 1) && objective_exit_open(w));
    CHECK(w->campaign.objective.message == OBJECTIVE_MSG_DONE);
    const LevelThing *e = &w->level.things[find_thing(&w->level, THING_EXIT, 0)];
    pmove_spawn(&w->player, vec3_add(e->pos, vec3(0, 0.05f, 0)), 0.0f);
    Input in = { 0 };
    run_ticks(w, &in, 1);
    CHECK(saw_event(w, EVT_LEVEL_EXIT, 1) && w->campaign.level == 1);
    /* The next level: its own objective, from nothing. */
    CHECK(w->campaign.objective.needed == 2 && w->campaign.objective.done_count == 0 && !objective_exit_open(w));
}

/* A death within the level keeps what was switched on. */
static void test_death_keeps_progress(void)
{
    World *w = level(0);
    world_cheat_set_immortal(w, false);
    const int i = find_thing(&w->level, THING_TERMINAL, 0);
    stand_looking(w, stand_spot(&w->level.things[i]), objective_screen(&w->level.things[i]));
    press_use(w);
    CHECK(w->campaign.objective.done_count == 1);
    w->dead = true;
    w->dead_time = 0.0f;
    Input in = { 0 };
    run_ticks(w, &in, (int)(tune.death_time / GAME_TICK_DT) + 2);
    CHECK(!w->dead && w->campaign.level == 0);
    CHECK(w->campaign.objective.done_count == 1 && w->campaign.objective.done[i]);
}

/* No terminals: no objective; the exit is open (the hangar of the tests). */
static void test_no_objective(void)
{
    World *w = level(0);
    level_build_hangar(&w->level);
    objective_start(w);
    CHECK(w->campaign.objective.needed == 0 && objective_exit_open(w));
}

/* The demo bot switches on a terminal it passes. */
static void test_bot_uses(void)
{
    World *w = level(0);
    Input in = { 0 };
    for (int t = 0; t < GAME_TICK_RATE * 40 && w->campaign.objective.done_count == 0; t++) {
        demo_bot_input(w, &in, (Uint64)t);
        world_update(w, &in, GAME_TICK_DT);
    }
    printf("  the bot switched on %d terminal(s) by %.1f s\n", w->campaign.objective.done_count, (double)w->time);
    CHECK(w->campaign.objective.done_count >= 1);
}

/* Only the font's characters: A-Z 0-9 - + . : ! < > / % and space. */
static bool font_safe(const char *s)
{
    if (s == NULL) return true;
    for (; *s != '\0'; s++) {
        const char c = *s;
        if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || SDL_strchr("-+.:!<>/% ", c) != NULL)) return false;
    }
    return true;
}

static void test_story_words(void)
{
    for (int n = 0; n < campaign_level_count() + 2; n++) {   /* past the end too: the plain row */
        const LevelStory *s = story_for_level(n);
        CHECK(s != NULL && s->goal != NULL && s->use_prompt != NULL && s->step_done != NULL && s->all_done != NULL &&
              s->locked != NULL);
        bool ok = font_safe(s->goal) && font_safe(s->use_prompt) && font_safe(s->step_done) && font_safe(s->all_done) &&
                  font_safe(s->locked);
        for (int k = 0; k < STORY_BRIEFING_LINES; k++) ok = ok && font_safe(s->briefing[k]);
        CHECK(ok);
    }
    int count = 0;
    const char *const *end = story_ending(&count);
    CHECK(count > 0);
    for (int k = 0; k < count; k++) CHECK(font_safe(end[k]));
}

int main(void)
{
    printf("test_objective\n");
    test_terminals_placed();
    test_exit_locked();
    test_use_rules();
    test_death_keeps_progress();
    test_no_objective();
    test_bot_uses();
    test_story_words();
    return test_finish();
}
