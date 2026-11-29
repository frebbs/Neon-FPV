/* =============================================================================
 * game/hud_objective.c: the objective's words over the picture (see
 * objective_draw.h: objective_hud_draw)
 *
 * Four things, each only while it matters:
 *   - the objective's count at the upper right, under the monsters' count
 *     ("POWER RELAYS 1 / 3"), then "EXIT OPEN";
 *   - the USE prompt under the crosshair while a terminal is in reach;
 *   - the last message in the middle ("RELAY ONLINE", "PAD LOCKED"),
 *     fading out after tune.objective_message_time;
 *   - the level's briefing under its name at the start (world_draw.c draws
 *     the name), and the ending under "CAMPAIGN COMPLETE".
 * The words are the story's (game/story.h). Drawing only reads the World.
 * ============================================================================= */
#include "game/objective_draw.h"

#include <stdio.h>   /* snprintf */
#include <SDL3/SDL.h>
#include "core/config.h"
#include "core/tuning.h"
#include "game/objective.h"
#include "game/story.h"
#include "render/font.h"

static const Color GOAL_COLOR  = { 1.00f, 0.72f, 0.30f, 0.95f };
static const Color OPEN_COLOR  = { 0.30f, 0.90f, 0.40f, 0.95f };
static const Color STEP_COLOR  = { 0.45f, 0.95f, 1.00f, 1.00f };
static const Color LOCK_COLOR  = { 1.00f, 0.30f, 0.22f, 1.00f };
static const Color STORY_COLOR = { 0.92f, 0.86f, 0.74f, 0.92f };

/* 'c' with its opacity times 'k'. */
static Color faded(Color c, float k)
{
    c.a *= SDL_clamp(k, 0.0f, 1.0f);
    return c;
}

static void draw_goal(const World *w, Renderer *r, const LevelStory *s, float size)
{
    const Objective *o = &w->campaign.objective;
    if (o->needed <= 0) return;
    char text[64];   /* snprintf never writes past 'sizeof text' bytes */
    const bool open = objective_exit_open(w);
    if (open) {
        snprintf(text, sizeof text, "EXIT OPEN");
    } else {
        snprintf(text, sizeof text, "%s %d / %d", s->goal, o->done_count, o->needed);
    }
    const float m = tune.hud_margin;
    font_draw_text(r, text, vec2((float)GAME_WIDTH - m, tune.hud_text_y + size * 3.2f), size * 0.8f, FONT_ALIGN_RIGHT,
                   open ? OPEN_COLOR : GOAL_COLOR);
}

static void draw_message(const World *w, Renderer *r, const LevelStory *s, float size)
{
    const Objective *o = &w->campaign.objective;
    const float left = tune.objective_message_time - o->message_age;
    if (o->message == OBJECTIVE_MSG_NONE || left <= 0.0f) return;
    const char *text = s->step_done;
    Color c = STEP_COLOR;
    if (o->message == OBJECTIVE_MSG_DONE) {
        text = s->all_done;
        c = OPEN_COLOR;
    } else if (o->message == OBJECTIVE_MSG_LOCKED) {
        text = s->locked;
        c = LOCK_COLOR;
    }
    const Vec2 at = vec2((float)GAME_WIDTH * 0.5f, (float)GAME_HEIGHT * 0.64f);
    font_draw_text(r, text, at, size * 1.25f, FONT_ALIGN_CENTER, faded(c, left / 0.6f));
    if (o->message == OBJECTIVE_MSG_STEP) {
        char count[32];
        snprintf(count, sizeof count, "%d / %d", o->done_count, o->needed);
        font_draw_text(r, count, vec2(at.x, at.y + size * 2.0f), size * 0.9f, FONT_ALIGN_CENTER, faded(c, left / 0.6f));
    }
}

/* The briefing fades in with the level's name, and out with it. */
static void draw_briefing(const World *w, Renderer *r, const LevelStory *s, float size)
{
    const float t = w->campaign.level_time, end = tune.level_banner_time;
    if (t >= end) return;
    const float k = SDL_min(SDL_min(1.0f, t / 0.5f), end - t);
    const float y = (float)GAME_HEIGHT * 0.32f + size * 5.4f;
    for (int i = 0; i < STORY_BRIEFING_LINES; i++) {
        if (s->briefing[i] == NULL) continue;
        font_draw_text(r, s->briefing[i], vec2((float)GAME_WIDTH * 0.5f, y + (float)i * size * 1.6f), size * 0.9f,
                       FONT_ALIGN_CENTER, faded(STORY_COLOR, k));
    }
}

static void draw_ending(Renderer *r, float size)
{
    int count = 0;
    const char *const *lines = story_ending(&count);
    for (int i = 0; i < count; i++) {
        font_draw_text(r, lines[i], vec2((float)GAME_WIDTH * 0.5f, (float)GAME_HEIGHT * 0.30f + size * (4.2f + 1.7f * (float)i)),
                       size * 0.95f, FONT_ALIGN_CENTER, STORY_COLOR);
    }
}

void objective_hud_draw(const World *w, Renderer *r, float size)
{
    if (w->campaign.won) {
        draw_ending(r, size);
        return;
    }
    const LevelStory *s = story_for_level(w->campaign.level);
    draw_goal(w, r, s, size);
    draw_message(w, r, s, size);
    draw_briefing(w, r, s, size);
    if (objective_target(w) >= 0) {
        font_draw_text(r, s->use_prompt, vec2((float)GAME_WIDTH * 0.5f, (float)GAME_HEIGHT * 0.5f + size * 2.6f), size * 0.9f,
                       FONT_ALIGN_CENTER, STEP_COLOR);
    }
}
