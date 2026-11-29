/* =============================================================================
 * game/demo_bot.c: the scripted player (see demo_bot.h)
 * ============================================================================= */
#include "game/demo_bot.h"

#include <SDL3/SDL.h>
#include "core/config.h"

/* The tour: places in the hangar (level_hangar.c), eye positions in metres. */
static const Vec3 TOUR[] = {
    { 0.0f, 2.0f, -14.0f },    /* over the lava pit */
    { -4.0f, 4.0f, 6.0f },     /* down the hall */
    { 0.0f, 6.0f, 20.0f },     /* to the window */
    { -16.0f, 4.5f, 16.0f },   /* over the deck */
    { 16.0f, 5.8f, 10.0f },    /* the gallery */
    { 16.0f, 3.0f, -16.0f },   /* down by the stairs */
};
enum { TOUR_COUNT = (int)(sizeof TOUR / sizeof TOUR[0]), TICKS_PER_PLACE = GAME_TICK_RATE * 5 };

static float clamp1(float v)
{
    return v < -1.0f ? -1.0f : v > 1.0f ? 1.0f : v;
}

void demo_bot_input(const World *w, Input *in, Uint64 tick)
{
    for (int a = 0; a < ACTION_COUNT; a++) in->was_down[a] = in->down[a];
    for (int a = 0; a < ACTION_COUNT; a++) in->down[a] = false;
    const Vec3 target = TOUR[(tick / TICKS_PER_PLACE) % TOUR_COUNT];
    const Player *p = &w->player;   /* borrowed: a look into the World, never changed */
    const Vec3 d = vec3_sub(target, p->pos);
    const float flat = SDL_sqrtf(d.x * d.x + d.z * d.z);
    /* The yaw and pitch that would look straight at it (yaw 0 is +z). */
    const float want_yaw = SDL_atan2f(d.x, d.z);
    const float want_pitch = -SDL_atan2f(d.y, SDL_max(flat, 0.001f));
    const float turn = angle_delta(p->yaw, want_yaw);
    in->axis[AXIS_LOOK_X] = clamp1(turn * 2.0f);
    in->axis[AXIS_LOOK_Y] = clamp1((want_pitch - p->pitch) * 2.0f);
    in->mouse_dx = in->mouse_dy = 0.0f;
    /* Ahead when roughly facing it and not there yet; slower when close. */
    const float dist = vec3_length(d);
    const bool facing = SDL_fabsf(turn) < 0.6f;
    in->move_x = 0.0f;
    in->move_y = (facing && dist > 1.0f) ? -SDL_min(1.0f, dist / 4.0f) : 0.0f;
    in->down[ACTION_FIRE] = w->phase == PHASE_GAME_OVER && (tick % 30) == 0;
    for (int a = 0; a < ACTION_COUNT; a++) in->pressed[a] = in->down[a] && !in->was_down[a];
}
