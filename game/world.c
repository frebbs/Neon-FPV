/* =============================================================================
 * game/world.c: the rules of Neon FPV (see world.h)
 *
 * Stage 3: every tick the player looks (the mouse, the LOOK keys or stick),
 * then moves through the level (game/pmove.h: walking, jumping, crouching,
 * Quake's movement), or flies with the NOCLIP cheat. Falling far below
 * the start (out of the level) puts the player back at the start.
 * The rules never play a sound or draw: they EMIT events (core/events.h).
 * ============================================================================= */
#include "game/world.h"

#include <SDL3/SDL.h>
#include "core/config.h"
#include "core/tuning.h"
#include "systems/run.h"
#include "game/combat.h"
#include "game/campaign.h"

/* Adds an event to this tick's queue, with the snapshot every event carries. */
void world_emit(World *w, EventType type, int value)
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

    w->cheat_immortal = s.demo;   /* the attract mode's bot plays on for ever (a demo counts nothing) */

    campaign_build_level(w);
    combat_start(w);
    w->phase = PHASE_PLAYING;
    world_emit(w, EVT_GAME_STARTED, 0);
    world_emit(w, EVT_WAVE_STARTED, 0);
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

/* The keys and sticks as a movement command (MOVE_Y is -1 for FORWARD). */
static MoveCmd move_cmd(const Input *in)
{
    return (MoveCmd){
        .forward = -in->move_y, .side = in->move_x,
        .jump = input_down(in, ACTION_JUMP), .crouch = input_down(in, ACTION_CROUCH),
    };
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
    p->prev_eye = p->eye;
    if (w->phase != PHASE_PLAYING) return;
    if (w->dead) {
        /* Down: no looking or walking (the body still falls and slides to
         * a stop); the eye sinks to the floor. */
        const MoveCmd still = { 0 };
        pmove_tick(p, &w->level, &still, dt);
        p->eye = SDL_max(tune.dead_eye_height, p->eye - tune.eye_ease_speed * dt);
        combat_tick(w, in, dt);
        return;
    }
    look(p, in, dt);
    w->mouse_turned = in->mouse_dx != 0.0f || in->mouse_dy != 0.0f;
    w->look_dx = w->look_dy = 0.0f;   /* used by this tick: the next frame brings what has come since */
    const MoveCmd cmd = move_cmd(in);
    if (p->noclip_ending && level_box_fits(&w->level, pmove_centre(p->pos, p->crouched), pmove_half(p->crouched))) {
        p->noclip = p->noclip_ending = false;
    }
    if (p->noclip) {
        pmove_fly(p, &cmd, dt);
    } else {
        pmove_tick(p, &w->level, &cmd, dt);
    }
    if (p->pos.y < w->level.spawn.y - tune.fall_reset_depth) {   /* fell out of the level */
        pmove_spawn(p, w->level.spawn, w->level.spawn_yaw);
    }
    combat_tick(w, in, dt);
}

Vec3 world_eye(const World *w, float alpha)
{
    const Player *p = &w->player;
    const Vec3 feet = vec3_lerp(p->prev_pos, p->pos, alpha);
    return vec3_add(feet, vec3(0.0f, p->prev_eye + (p->eye - p->prev_eye) * alpha, 0.0f));
}

/* True while the view follows the mouse directly (see World.look_dx). */
static bool mouse_drawn(const World *w)
{
    return w->mouse_turned || w->look_dx != 0.0f || w->look_dy != 0.0f;
}

float world_yaw(const World *w, float alpha)
{
    if (mouse_drawn(w)) return w->player.yaw + w->look_dx * tune.mouse_sensitivity;
    /* The short way round from the last tick's yaw (it may have wrapped past pi). */
    return w->player.prev_yaw + angle_delta(w->player.prev_yaw, w->player.yaw) * alpha;
}

float world_pitch(const World *w, float alpha)
{
    if (mouse_drawn(w)) return clampf(w->player.pitch + w->look_dy * tune.mouse_sensitivity, -tune.pitch_limit, tune.pitch_limit);
    return w->player.prev_pitch + (w->player.pitch - w->player.prev_pitch) * alpha;
}

void fpv_frame_input(World *w, const Input *in)
{
    const bool looking = w->phase == PHASE_PLAYING && !w->dead;
    w->look_dx = looking ? in->mouse_dx_pending : 0.0f;
    w->look_dy = looking ? in->mouse_dy_pending : 0.0f;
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
    /* Calm with nothing about, louder with every monster hunting the player. */
    return SDL_min(1.0f, 0.3f + 0.1f * (float)world_monsters_alive(w));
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

void world_cheat_set_noclip(World *w, bool on)
{
    Player *p = &w->player;
    p->vel = vec3(0, 0, 0);
    p->noclip_ending = false;
    if (on) {
        run_cheat_switch(&p->noclip, &w->cheated, true);
        return;
    }
    /* Off inside a wall would leave the box stuck for good: it flies on
     * until it is clear (world_update). */
    if (level_box_fits(&w->level, pmove_centre(p->pos, p->crouched), pmove_half(p->crouched))) {
        p->noclip = false;
    } else if (p->noclip) {
        p->noclip_ending = true;
    }
}

void fpv_dev_keys(World *w, const Input *in)
{
    if (input_pressed(in, ACTION_DEV_GAME_1)) world_cheat_set_noclip(w, !w->player.noclip);
    fx_dev_tick(w);   /* NEON_FPV_FX: barrels going off before the player (game/fx_dev.c) */
}

void world_cheat_clear_wave(World *w)
{
    w->cheated = true;
    objective_force_done(w);   /* the level's objective done: its exit opens */
}

void world_cheat_skip_wave(World *w)
{
    campaign_skip_level(w);    /* on to the next level (marks the run cheated) */
}
