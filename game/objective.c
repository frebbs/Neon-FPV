/* =============================================================================
 * game/objective.c: the level's objective: terminals to switch on, the exit
 * locked until they are (see objective.h)
 *
 * A terminal is a LevelThing (THING_TERMINAL) plus a MAT_CLIP box the
 * player bumps into. Using one is a look along the view (the same axes the
 * shotgun aims with) at its screen: near enough, close enough to the middle
 * of the view, from its front, with a clear line (a trace through the
 * level). Everything said goes out as an event; the HUD reads the message.
 * ============================================================================= */
#include "game/objective.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"
#include "game/world.h"
#include "game/combat.h"         /* world_emit */
#include "game/depth3d/depth3d.h"   /* depth3_camera_axes: the view's forward */

/* The console's size, metres (the drawing builds it to the same numbers). */
static const float SCREEN_HEIGHT = 1.15f;   /* the screen's middle above the foot */
static const float SCREEN_OUT    = 0.34f;   /* how far in front of the foot the screen's face is */
static const float BODY_HALF     = 0.32f;   /* the solid box round the foot, half its side */
static const float BODY_HEIGHT   = 1.45f;

void level_terminal(Level *l, Vec3 pos, float yaw)
{
    level_thing(l, THING_TERMINAL, pos, yaw);
    level_box(l, vec3(pos.x - BODY_HALF, pos.y, pos.z - BODY_HALF), vec3(pos.x + BODY_HALF, pos.y + BODY_HEIGHT, pos.z + BODY_HALF),
              MAT_CLIP);
}

void level_beacon(Level *l, Vec3 pos)
{
    level_thing(l, THING_BEACON, pos, 0.0f);
}

Vec3 objective_facing(float yaw)
{
    return vec3(SDL_sinf(yaw), 0.0f, SDL_cosf(yaw));   /* yaw 0: +z; a quarter turn: +x (as frame3_yaw) */
}

Vec3 objective_screen(const LevelThing *t)
{
    const Vec3 f = objective_facing(t->yaw);
    return vec3(t->pos.x + f.x * SCREEN_OUT, t->pos.y + SCREEN_HEIGHT, t->pos.z + f.z * SCREEN_OUT);
}

void objective_start(World *w)
{
    Objective *o = &w->campaign.objective;
    SDL_memset(o, 0, sizeof *o);   /* sizeof *o: the whole struct o points at */
    for (int i = 0; i < w->level.thing_count; i++) o->needed += w->level.things[i].type == THING_TERMINAL ? 1 : 0;
}

bool objective_exit_open(const World *w)
{
    const Objective *o = &w->campaign.objective;
    return o->done_count >= o->needed;
}

/* True if terminal 'i' is still off, its screen within 'range' of 'eye',
 * 'eye' in front of it, and nothing solid between; 'to' is set to the way
 * from the eye to the screen and 'dist' to how far. */
static bool in_reach(const World *w, int i, Vec3 eye, float range, Vec3 *to, float *dist)
{
    const LevelThing *t = &w->level.things[i];
    if (t->type != THING_TERMINAL || w->campaign.objective.done[i]) return false;
    const Vec3 screen = objective_screen(t);
    *to = vec3_sub(screen, eye);
    *dist = vec3_length(*to);
    if (*dist > range || *dist < 0.01f) return false;
    if (vec3_dot(objective_facing(t->yaw), *to) > 0.0f) return false;   /* behind it: the screen faces away */
    Trace3 tr;
    const Vec3 front = vec3_add(screen, vec3_scale(objective_facing(t->yaw), 0.06f));   /* just off the glass */
    level_trace(&w->level, eye, front, vec3(0, 0, 0), &tr);
    return tr.fraction >= 0.999f;   /* else a wall between */
}

int objective_nearby(const World *w, float range)
{
    if (w->dead || w->phase != PHASE_PLAYING) return -1;
    const Vec3 eye = world_eye(w, 1.0f);
    int best = -1;
    for (int i = 0; i < w->level.thing_count && i < LEVEL_MAX_THINGS; i++) {
        Vec3 to;
        float d;
        if (!in_reach(w, i, eye, range, &to, &d)) continue;
        best = i;
        range = d;   /* only a nearer one now */
    }
    return best;
}

int objective_target(const World *w)
{
    if (w->dead || w->phase != PHASE_PLAYING) return -1;
    const Player *p = &w->player;
    const Vec3 eye = world_eye(w, 1.0f);
    Vec3 fwd;
    depth3_camera_axes(p->yaw, p->pitch, &fwd, NULL, NULL);
    const float min_cos = SDL_cosf(tune.terminal_use_angle);
    int best = -1;
    float range = tune.terminal_use_range;
    for (int i = 0; i < w->level.thing_count && i < LEVEL_MAX_THINGS; i++) {
        Vec3 to;
        float d;
        if (!in_reach(w, i, eye, range, &to, &d)) continue;
        if (vec3_dot(fwd, vec3_scale(to, 1.0f / d)) < min_cos) continue;   /* not looking at it */
        best = i;
        range = d;
    }
    return best;
}

static void say(Objective *o, ObjectiveMessage m)
{
    o->message = m;
    o->message_age = 0.0f;
}

/* Terminal 'i' comes on: the count, the events, and the exit if it was the last. */
static void switch_on(World *w, int i)
{
    Objective *o = &w->campaign.objective;
    if (o->done[i]) return;
    o->done[i] = true;
    o->done_count++;
    world_emit(w, EVT_OBJECTIVE_STEP, o->done_count);
    if (o->done_count >= o->needed) {
        say(o, OBJECTIVE_MSG_DONE);
        world_emit(w, EVT_OBJECTIVE_DONE, w->campaign.level + 1);
    } else {
        say(o, OBJECTIVE_MSG_STEP);
    }
}

void objective_tick(World *w, const Input *in, float dt)
{
    Objective *o = &w->campaign.objective;
    o->message_age += dt;
    if (o->needed > 0 && objective_exit_open(w)) o->open_age += dt;
    if (w->dead || !input_pressed(in, ACTION_USE)) return;
    const int i = objective_target(w);
    if (i >= 0) switch_on(w, i);
}

bool objective_at_exit(World *w, bool on)
{
    Objective *o = &w->campaign.objective;
    const bool was = o->on_exit;
    o->on_exit = on;
    if (!on) return false;
    if (objective_exit_open(w)) return true;
    if (!was) {
        say(o, OBJECTIVE_MSG_LOCKED);
        world_emit(w, EVT_EXIT_LOCKED, o->needed - o->done_count);
    }
    return false;
}

void objective_force_done(World *w)
{
    for (int i = 0; i < w->level.thing_count && i < LEVEL_MAX_THINGS; i++) {
        if (w->level.things[i].type == THING_TERMINAL) switch_on(w, i);
    }
}
