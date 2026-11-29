/* =============================================================================
 * game/objective_draw.c: the objective in the 3D pass (see objective_draw.h)
 *
 * A TERMINAL is a console on a pedestal: a plinth, a column, a head with a
 * screen on its front, a lamp on top and a thin mast. The screen glows red
 * while the terminal is off (brighter, pulsing, while the player could use
 * it) and green once it is on, with lines of "text" scrolling across it.
 * A LOCKED EXIT stands in a cage of red light: bars round the pad, rings,
 * and a scan ring running up and down (the 3D pass has no see-through, so a
 * force field is drawn as glowing bars, which bloom). Once open, the cage
 * sinks into the pad. The BEACON is a lamp on a mast: a dull red blink
 * while dark, then a white-teal glare with two beams sweeping round.
 * Sizes are the terminal's in objective.c; colours are art direction.
 * ============================================================================= */
#include "game/objective_draw.h"

#include <SDL3/SDL.h>
#include "core/config.h"   /* GAME_TICK_DT */
#include "core/tuning.h"
#include "game/objective.h"
#include "render3d/shape3d.h"

static const Color CASE_DARK  = { 0.10f, 0.11f, 0.13f, 1 };
static const Color CASE_HULL  = { 0.36f, 0.38f, 0.42f, 1 };
static const Color SCREEN_OFF = { 1.00f, 0.14f, 0.08f, 1 };
static const Color SCREEN_ON  = { 0.25f, 1.00f, 0.45f, 1 };
static const Color FIELD      = { 1.00f, 0.10f, 0.06f, 1 };
static const Color BEAM       = { 0.75f, 1.00f, 0.95f, 1 };

/* The screen's lines of text: bars across it, scrolling up once it is on. */
static void draw_screen_text(Depth3 *d, const Frame3 *f, bool on, float time, Color c)
{
    const int lines = 4;
    for (int k = 0; k < lines; k++) {
        float u = (float)k / (float)lines + (on ? time * 0.35f : 0.0f);
        u -= SDL_floorf(u);   /* 0 at the bottom .. 1 at the top, then round again */
        const float width = 0.08f + 0.12f * (float)((k * 7 + 3) % 5) / 4.0f;
        shape_box_in(d, f, vec3(-0.18f + width, 1.02f + u * 0.24f, 0.343f), vec3(width, 0.012f, 0.002f),
                     (Paint){ color_scale(c, 1.3f), on ? 5.0f : 1.2f });
    }
}

static void draw_terminal(Depth3 *d, const LevelThing *t, bool on, bool aimed, float time)
{
    const Frame3 f = frame3_yaw(t->pos, t->yaw);
    shape_box_in(d, &f, vec3(0, 0.06f, 0), vec3(0.3f, 0.06f, 0.28f), (Paint){ CASE_DARK, 0.02f });           /* the plinth */
    shape_box_in(d, &f, vec3(0, 0.5f, -0.05f), vec3(0.15f, 0.40f, 0.13f), (Paint){ CASE_HULL, 0.05f });       /* the column */
    shape_box_in(d, &f, vec3(0, 1.13f, 0.12f), vec3(0.30f, 0.25f, 0.20f), (Paint){ CASE_HULL, 0.05f });       /* the head */
    shape_box_in(d, &f, vec3(0, 1.13f, 0.322f), vec3(0.31f, 0.27f, 0.012f), (Paint){ CASE_DARK, 0.02f });     /* the bezel */
    const float pulse = 0.5f + 0.5f * SDL_sinf(time * (aimed ? 9.0f : 3.0f));
    const Color c = on ? SCREEN_ON : SCREEN_OFF;
    const float glow = on ? 2.2f : (aimed ? 2.0f + 3.0f * pulse : 0.8f + 0.8f * pulse);
    shape_box_in(d, &f, vec3(0, 1.15f, 0.334f), vec3(0.24f, 0.18f, 0.006f), (Paint){ color_scale(c, 0.6f), glow });
    draw_screen_text(d, &f, on, time, c);
    shape_box_in(d, &f, vec3(0.2f, 1.43f, 0.12f), vec3(0.04f, 0.035f, 0.04f), (Paint){ c, on ? 6.0f : 3.0f * pulse });
    shape_box_in(d, &f, vec3(-0.22f, 1.75f, -0.02f), vec3(0.012f, 0.38f, 0.012f), (Paint){ CASE_DARK, 0.02f });   /* the mast */
    const float blink = SDL_fmodf(time + t->pos.x * 0.13f, 1.2f) < 0.15f ? 7.0f : 0.4f;
    shape_box_in(d, &f, vec3(-0.22f, 2.15f, -0.02f), vec3(0.03f, 0.03f, 0.03f), (Paint){ c, blink });
}

/* A ring of 'sides' thin glowing boxes round the frame's y axis. */
static void draw_ring(Depth3 *d, const Frame3 *f, float y, float radius, float half, Paint p)
{
    const int sides = 12;
    const float edge = radius * SDL_tanf(SDL_PI_F / (float)sides);
    for (int i = 0; i < sides; i++) {
        const Frame3 s = frame3_turn(*f, 0, (float)i * 2.0f * SDL_PI_F / (float)sides, 0);
        shape_box_in(d, &s, vec3(0, y, radius), vec3(edge, half, half), p);
    }
}

/* The cage of red light over a locked exit; 'sink' 0..1 lowers it into the pad. */
static void draw_field(Depth3 *d, Vec3 pos, float time, float sink)
{
    const float height = tune.exit_field_height * (1.0f - sink);
    if (height <= 0.02f) return;
    const Frame3 f = frame3_yaw(pos, time * 0.4f);
    const float flicker = 0.75f + 0.25f * SDL_sinf(time * 23.0f) * SDL_sinf(time * 7.0f);
    const Paint bar = { FIELD, 3.0f * flicker }, ring = { FIELD, 4.0f * flicker };
    const float radius = 1.15f;
    for (int i = 0; i < 12; i++) {
        const Frame3 s = frame3_turn(f, 0, (float)i * 2.0f * SDL_PI_F / 12.0f, 0);
        shape_box_in(d, &s, vec3(0, height * 0.5f, radius), vec3(0.012f, height * 0.5f, 0.012f), bar);
    }
    draw_ring(d, &f, 0.05f, radius, 0.03f, ring);
    draw_ring(d, &f, height, radius, 0.03f, ring);
    float u = SDL_fmodf(time * 0.6f, 2.0f);
    u = u > 1.0f ? 2.0f - u : u;   /* up, then down again */
    draw_ring(d, &f, 0.1f + u * (height - 0.2f), radius - 0.02f, 0.02f, (Paint){ FIELD, 6.0f });
}

/* The beacon: dark (a slow red blink) or lit (a glare and two sweeping beams). */
static void draw_beacon(Depth3 *d, Vec3 pos, float time, float lit)
{
    const Frame3 f = frame3_yaw(pos, 0.0f);
    const Frame3 up = frame3_turn(f, SDL_PI_F * 0.5f, 0, 0);   /* z straight up, for the prisms */
    shape_prism_in(d, &up, vec3(0, 0, -0.08f), 0.32f, 0.08f, 8, (Paint){ CASE_DARK, 0.02f });
    if (lit <= 0.0f) {
        const float blink = SDL_fmodf(time, 2.0f) < 0.2f ? 2.5f : 0.15f;
        shape_prism_in(d, &up, vec3(0, 0, -0.35f), 0.24f, 0.2f, 8, (Paint){ { 0.6f, 0.1f, 0.08f, 1 }, blink });
        shape_prism_in(d, &up, vec3(0, 0, -0.6f), 0.3f, 0.05f, 8, (Paint){ CASE_DARK, 0.02f });
        return;
    }
    shape_prism_in(d, &up, vec3(0, 0, -0.35f), 0.24f, 0.2f, 8, (Paint){ BEAM, 10.0f * lit });
    shape_prism_in(d, &up, vec3(0, 0, -0.6f), 0.3f, 0.05f, 8, (Paint){ CASE_DARK, 0.02f });
    const Vec3 lamp = vec3_add(pos, vec3(0, 0.35f, 0));
    for (int k = 0; k < 2; k++) {
        const float a = time * tune.beacon_sweep_rate + (float)k * SDL_PI_F;
        const Vec3 dir = vec3(SDL_sinf(a), -0.08f, SDL_cosf(a));
        const Vec3 tip = vec3_add(lamp, vec3_scale(dir, tune.beacon_beam_length * lit));
        shape_streak(d, lamp, tip, 0.18f, 0.9f, vec3_add(lamp, vec3(0, 6.0f, 0)), (Paint){ BEAM, 2.5f * lit });
    }
}

void objective_draw(Depth3 *d, const World *w, float alpha)
{
    const Objective *o = &w->campaign.objective;
    const float time = w->time + alpha * GAME_TICK_DT;
    const int aimed = objective_target(w);
    const bool open = objective_exit_open(w);
    const float since = o->needed > 0 ? o->open_age : 1e3f;   /* no objective: open all along */
    for (int i = 0; i < w->level.thing_count && i < LEVEL_MAX_THINGS; i++) {
        const LevelThing *t = &w->level.things[i];
        switch (t->type) {
        case THING_TERMINAL: draw_terminal(d, t, o->done[i], i == aimed, time); break;
        case THING_EXIT:
            if (!open || since < 1.0f) draw_field(d, t->pos, time, open ? since : 0.0f);
            break;
        case THING_BEACON: draw_beacon(d, t->pos, time, open ? SDL_min(1.0f, since / 1.5f) : 0.0f); break;
        default: break;
        }
    }
}

/* Adds a light to the scene; when it is full, it takes the weakest one's
 * place if it is stronger. */
static void push_light(Depth3Scene *scene, Vec3 pos, float radius, Color c)
{
    const Depth3Light l = { pos, radius, c };
    if (scene->light_count < DEPTH3_MAX_LIGHTS) {
        scene->lights[scene->light_count++] = l;
        return;
    }
    int weakest = 0;
    for (int i = 1; i < scene->light_count; i++) {
        const Depth3Light *a = &scene->lights[i], *b = &scene->lights[weakest];
        if (a->radius * (a->color.r + a->color.g + a->color.b) < b->radius * (b->color.r + b->color.g + b->color.b)) weakest = i;
    }
    const Depth3Light *b = &scene->lights[weakest];
    if (radius * (c.r + c.g + c.b) > b->radius * (b->color.r + b->color.g + b->color.b)) scene->lights[weakest] = l;
}

void objective_add_lights(Depth3Scene *scene, const World *w)
{
    const Objective *o = &w->campaign.objective;
    const bool open = objective_exit_open(w);
    for (int i = 0; i < w->level.thing_count && i < LEVEL_MAX_THINGS; i++) {
        const LevelThing *t = &w->level.things[i];
        if (t->type == THING_TERMINAL && tune.terminal_light_radius > 0.0f) {
            const Vec3 at = vec3_add(objective_screen(t), vec3_scale(objective_facing(t->yaw), 0.5f));
            push_light(scene, at, tune.terminal_light_radius, color_scale(o->done[i] ? SCREEN_ON : SCREEN_OFF, tune.terminal_light_strength));
        } else if (t->type == THING_BEACON && open && o->needed > 0) {
            const float lit = SDL_min(1.0f, o->open_age / 1.5f);
            push_light(scene, vec3_add(t->pos, vec3(0, 0.4f, 0)), tune.beacon_light_radius, color_scale(BEAM, tune.beacon_light_strength * lit));
        } else if (t->type == THING_EXIT && !open) {
            push_light(scene, vec3_add(t->pos, vec3(0, 1.2f, 0)), 5.0f, color_scale(FIELD, 1.2f));
        }
    }
}
