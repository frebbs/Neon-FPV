/* =============================================================================
 * game/world.c: the rules of Neon FPV (see world.h)
 *
 * Stage 1: the player is an eye that flies through the level (no collision
 * yet). Every tick: look (the mouse, the LOOK keys or stick), then move
 * (forward and back along the view, strafe, up with JUMP, down with
 * CROUCH), easing the velocity towards what the keys ask for.
 * The rules never play a sound or draw: they EMIT events (core/events.h).
 * ============================================================================= */
#include "game/world.h"

#include <SDL3/SDL.h>
#include "core/config.h"
#include "core/tuning.h"
#include "game/depth3d/depth3d.h"   /* depth3_camera_axes: the same axes the drawing uses */
#include "systems/run.h"

/* Adds an event to this tick's queue, with the snapshot every event carries. */
static void emit(World *w, EventType type, int value)
{
    GameEvent e = {
        .type = type, .value = value, .x = (float)GAME_WIDTH * 0.5f,
        .wave = w->wave, .lives = w->lives, .score = w->score,
        .difficulty = (int)w->difficulty, .mode = (int)w->mode,
        .flawless = true, .perfect = true,
        .cheated = w->cheated || w->demo,
    };
    events_push(&w->events, &e);
}

void world_start(World *w, const GameSetup *setup)
{
    /* Copy the setup FIRST: 'setup' may point at w->setup itself ("play
     * again"), which the memset below would wipe. */
    GameSetup s = *setup;
    SDL_memset(w, 0, sizeof *w);
    w->setup      = s;
    w->mode       = s.mode;
    w->difficulty = s.difficulty;
    w->seed       = s.seed;
    w->demo       = s.demo;
    w->speed_percent = s.speed_percent > 0 ? s.speed_percent : 100;
    w->cheat_infinite_lives = s.infinite_lives;
    w->cheated    = s.infinite_lives || s.cheat_ship;
    w->ship       = (s.ship >= 0 && s.ship < SHIP_COUNT) ? s.ship : SHIP_BALANCED;
    w->lives      = difficulty_profile(w->difficulty)->lives;
    w->shake_strength = 1.0f;
    w->wave       = 1;
    rng_seed(&w->rng, s.seed, 1u);

    level_build_hangar(&w->level);
    Player *p = &w->player;
    p->pos = p->prev_pos = w->level.spawn;
    p->yaw = p->prev_yaw = w->level.spawn_yaw;
    w->phase = PHASE_PLAYING;
    emit(w, EVT_GAME_STARTED, 0);
    emit(w, EVT_WAVE_STARTED, 0);
}

/* Turns the view: the mouse (pixels moved times the sensitivity) and the
 * LOOK axes (keys or the right stick, at a steady rate). Moving the mouse
 * down looks down. The pitch stops short of straight up and down. */
static void look(Player *p, const Input *in, float dt)
{
    const float mouse = tune.mouse_sensitivity;
    p->yaw += in->mouse_dx * mouse + in->axis[AXIS_LOOK_X] * tune.look_turn_rate * dt;
    p->pitch += in->mouse_dy * mouse + in->axis[AXIS_LOOK_Y] * tune.look_turn_rate * dt;
    p->pitch = clampf(p->pitch, -tune.pitch_limit, tune.pitch_limit);
    /* Keep the yaw in -pi..pi so it never grows without end. */
    if (p->yaw > SDL_PI_F) p->yaw -= 2.0f * SDL_PI_F;
    if (p->yaw < -SDL_PI_F) p->yaw += 2.0f * SDL_PI_F;
}

/* Free flight: the keys give a wanted velocity; the real one eases towards
 * it (tune.fly_response per second), so starts and stops are smooth. */
static void fly(Player *p, const Input *in, float dt)
{
    Vec3 forward, right;
    depth3_camera_axes(p->yaw, p->pitch, &forward, &right, NULL);
    const float up = (input_down(in, ACTION_JUMP) ? 1.0f : 0.0f) - (input_down(in, ACTION_CROUCH) ? 1.0f : 0.0f);
    Vec3 wish = vec3_add(vec3_scale(forward, -in->move_y), vec3_scale(right, in->move_x));
    wish = vec3_add(wish, vec3(0.0f, up, 0.0f));
    const float len = vec3_length(wish);
    if (len > 1.0f) wish = vec3_scale(wish, 1.0f / len);   /* diagonals are not faster */
    const Vec3 target = vec3_scale(wish, tune.fly_speed);
    const float k = SDL_min(1.0f, tune.fly_response * dt);
    p->vel = vec3_lerp(p->vel, target, k);
    p->pos = vec3_add(p->pos, vec3_scale(p->vel, dt));
}

void world_update(World *w, const Input *in, float dt)
{
    events_clear(&w->events);
    w->time       += dt;
    w->phase_time += dt;
    shake_decay(&w->shake, tune.trauma_decay, dt);
    Player *p = &w->player;
    p->prev_pos = p->pos;
    p->prev_yaw = p->yaw;
    p->prev_pitch = p->pitch;
    if (w->phase != PHASE_PLAYING) return;
    look(p, in, dt);
    fly(p, in, dt);
}

Vec3 world_eye(const World *w, float alpha)
{
    return vec3_lerp(w->player.prev_pos, w->player.pos, alpha);
}

float world_yaw(const World *w, float alpha)
{
    /* The short way round from the last tick's yaw (it may have wrapped past pi). */
    return w->player.prev_yaw + angle_delta(w->player.prev_yaw, w->player.yaw) * alpha;
}

float world_pitch(const World *w, float alpha)
{
    return w->player.prev_pitch + (w->player.pitch - w->player.prev_pitch) * alpha;
}

bool world_hiscore_counts(const World *w)
{
    return !w->cheated && !w->demo && w->speed_percent >= 100;
}

void world_set_speed(World *w, int percent)
{
    w->speed_percent = run_speed_percent(w->speed_percent, percent);   /* once slowed, the run stays marked */
}

float world_music_intensity(const World *w)
{
    (void)w;
    return 0.3f;   /* calm: nothing hunts the player yet */
}

void world_apply_autofire(const World *w, Input *in)
{
    if (w->phase == PHASE_GAME_OVER) return;
    input_autofire(in, ACTION_FIRE, false);
}

void world_cheat_set_infinite_lives(World *w, bool on)
{
    run_cheat_switch(&w->cheat_infinite_lives, &w->cheated, on);
}

void world_cheat_set_immortal(World *w, bool on)
{
    run_cheat_switch(&w->cheat_immortal, &w->cheated, on);
}

void world_cheat_clear_wave(World *w)
{
    w->cheated = true;
}

void world_cheat_skip_wave(World *w)
{
    w->cheated = true;
}
