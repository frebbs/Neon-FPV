/* =============================================================================
 * game/pmove.c: the player's movement, through the engine's (see pmove.h)
 *
 * The method (Quake's acceleration, friction, air control, slide move and
 * steps) is the engine's physics/pmove3d.c. Here the game hands it three
 * things: its numbers (a PmoveTuning made from tune.*), its world (a trace
 * callback over the Level) and the body (the engine's fields of a Player,
 * copied into a PmoveBody and back: a few dozen bytes). Then the game's
 * own parts: the Material underfoot and the lava.
 * ============================================================================= */
#include "game/pmove.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"

static const float LAVA_REACH = 0.01f;   /* lava is felt this far from the box, metres (the method's, not a design number) */

/* The game's numbers for the engine: read from tune.* at every call, so a
 * changed value (the tuning file reloaded, a test) acts at once. */
static PmoveTuning tuning(void)
{
    return (PmoveTuning){
        .half_width = tune.player_half_width,
        .height = tune.player_height,
        .crouch_height = tune.crouch_height,
        .eye_height = tune.eye_height,
        .crouch_eye_height = tune.crouch_eye_height,
        .eye_ease_speed = tune.eye_ease_speed,
        .eye_near = tune.eye_near,
        .move_speed = tune.move_speed,
        .crouch_speed = tune.crouch_speed,
        .ground_accelerate = tune.ground_accelerate,
        .friction = tune.friction,
        .stop_speed = tune.stop_speed,
        .air_accelerate = tune.air_accelerate,
        .air_speed_cap = tune.air_speed_cap,
        .gravity = tune.gravity,
        .jump_speed = tune.jump_speed,
        .jump_hold_repeats = tune.jump_hold_repeats != 0,
        .step_height = tune.step_height,
        .max_slope_degrees = tune.max_slope_degrees,
        .fly_speed = tune.fly_speed,
        .fly_response = tune.fly_response,
    };
}

/* The engine's trace callback: 'user' is the Level. The engine keeps it as
 * a plain void * (it never looks inside); it was a const Level * here, so
 * casting back to one is safe. */
static void trace_level(void *user, Vec3 start, Vec3 end, Vec3 half, Trace3 *out)
{
    level_trace((const Level *)user, start, end, half, out);
}

/* The engine's part of a Player, out ... */
static PmoveBody body_of(const Player *p)
{
    return (PmoveBody){
        .pos = p->pos, .prev_pos = p->prev_pos, .vel = p->vel,
        .yaw = p->yaw, .prev_yaw = p->prev_yaw, .pitch = p->pitch, .prev_pitch = p->prev_pitch,
        .eye = p->eye, .prev_eye = p->prev_eye,
        .on_ground = p->on_ground, .ground_normal = p->ground_normal, .ground_hit = -1,
        .crouched = p->crouched, .jump_held = p->jump_held, .speed_scale = p->speed_scale,
    };
}

/* ... and back in. The ground's hit number becomes its Material (a brush's
 * or a door's: level_hit_material; -1 for none). */
static void set_body(Player *p, const PmoveBody *b, const Level *l)
{
    p->pos = b->pos;
    p->prev_pos = b->prev_pos;
    p->vel = b->vel;
    p->yaw = b->yaw;
    p->prev_yaw = b->prev_yaw;
    p->pitch = b->pitch;
    p->prev_pitch = b->prev_pitch;
    p->eye = b->eye;
    p->prev_eye = b->prev_eye;
    p->on_ground = b->on_ground;
    p->ground_normal = b->ground_normal;
    p->ground_material = (l != NULL && b->ground_hit >= 0) ? level_hit_material(l, b->ground_hit) : -1;
    p->crouched = b->crouched;
    p->jump_held = b->jump_held;
    p->speed_scale = b->speed_scale;
}

Vec3 pmove_half(bool crouched)
{
    const PmoveTuning t = tuning();
    return pmove3_half(&t, crouched);
}

Vec3 pmove_centre(Vec3 feet, bool crouched)
{
    const PmoveTuning t = tuning();
    return pmove3_centre(&t, feet, crouched);
}

void pmove_spawn(Player *p, Vec3 feet, float yaw)
{
    const bool noclip = p->noclip;   /* a cheat outlives a respawn (the speed scale does too: pmove3_spawn) */
    const PmoveTuning t = tuning();
    PmoveBody b = body_of(p);
    pmove3_spawn(&b, &t, feet, yaw);
    SDL_memset(p, 0, sizeof *p);
    set_body(p, &b, NULL);
    p->noclip = noclip;
}

float pmove_ground_speed(const Player *p)
{
    const PmoveBody b = body_of(p);
    return pmove3_ground_speed(&b);
}

void pmove_tick(Player *p, const Level *l, const MoveCmd *cmd, float dt)
{
    const PmoveTuning t = tuning();
    /* The cast drops const for the void * the engine hands back: trace_level
     * puts it back, and nothing writes through it. */
    const PmoveWorld world = { trace_level, (void *)l };
    PmoveBody b = body_of(p);
    pmove3_tick(&b, &t, &world, cmd, dt);
    set_body(p, &b, l);
    p->in_lava = level_box_touches_lava(l, pmove3_centre(&t, p->pos, p->crouched), pmove3_half(&t, p->crouched), LAVA_REACH);
}

void pmove_fly(Player *p, const MoveCmd *cmd, float dt)
{
    const PmoveTuning t = tuning();
    PmoveBody b = body_of(p);
    pmove3_fly(&b, &t, cmd, dt);
    set_body(p, &b, NULL);
}
