/* =============================================================================
 * game/demo_bot.c: the scripted player (see demo_bot.h)
 * ============================================================================= */
#include "game/demo_bot.h"

#include <SDL3/SDL.h>
#include "core/config.h"
#include "core/tuning.h"

/* The walk: places in the hangar (level_hangar.c) where the FEET go, and
 * how many seconds each leg is given. Each leg is a straight line clear of
 * the pit and the columns. 'hop': hold JUMP along the way. */
typedef struct Leg {
    float x, z;
    float seconds;
    bool  hop;
} Leg;

static const Leg TOUR[] = {
    { 0.0f, -17.5f, 2.0f, false },    /* up to the bridge */
    { 0.0f, -6.0f, 3.0f, false },     /* across the lava pit */
    { 0.0f, -2.0f, 1.5f, false },
    { 16.5f, -15.5f, 4.0f, true },    /* hopping to the foot of the stairs */
    { 16.5f, -6.0f, 3.0f, false },    /* up the stairs to the gallery */
    { 16.5f, 17.0f, 4.0f, false },    /* along the gallery (a hop there would clear the railing) */
    { 16.5f, -6.5f, 4.0f, false },    /* back */
    { 16.5f, -15.5f, 3.0f, false },   /* down the stairs */
    { 8.0f, -5.0f, 3.0f, false },
    { -17.5f, -5.5f, 4.5f, false },   /* to the foot of the ramp */
    { -17.5f, 7.0f, 3.0f, false },    /* up the ramp */
    { -17.5f, 16.0f, 2.0f, false },   /* onto the deck */
    { -7.0f, 16.0f, 2.5f, false },    /* off its edge, down to the floor */
    { -3.0f, 4.0f, 2.5f, true },
    { 0.0f, -2.0f, 1.5f, false },
    { 0.0f, -8.0f, 1.5f, false },     /* and back over the bridge */
    { 0.0f, -18.0f, 2.5f, false },
};
enum { TOUR_COUNT = (int)(sizeof TOUR / sizeof TOUR[0]) };

/* The leg the tick falls in: the tour's seconds added up, round and round. */
static const Leg *leg_at(Uint64 tick)
{
    float total = 0.0f;
    for (int i = 0; i < TOUR_COUNT; i++) total += TOUR[i].seconds;
    const Uint64 period = (Uint64)(total * (float)GAME_TICK_RATE);
    float t = (float)(tick % period) / (float)GAME_TICK_RATE;
    for (int i = 0; i < TOUR_COUNT; i++) {
        if (t < TOUR[i].seconds) return &TOUR[i];
        t -= TOUR[i].seconds;
    }
    return &TOUR[TOUR_COUNT - 1];
}

void demo_bot_input(const World *w, Input *in, Uint64 tick)
{
    for (int a = 0; a < ACTION_COUNT; a++) in->was_down[a] = in->down[a];
    for (int a = 0; a < ACTION_COUNT; a++) in->down[a] = false;
    const Leg *leg = leg_at(tick);
    const Player *p = &w->player;   /* borrowed: a look into the World, never changed */
    const float dx = leg->x - p->pos.x, dz = leg->z - p->pos.z;
    const float dist = SDL_sqrtf(dx * dx + dz * dz);
    /* Turn towards it (yaw 0 is +z) with the mouse, as a player does: a
     * share of the way each tick, at most BOT_TURN radians; looking a
     * little down, as a player walks. */
    const float BOT_TURN = 0.12f;
    /* Arrived: keep the heading (the way to a point underfoot is noise). */
    const float turn = dist > 0.6f ? angle_delta(p->yaw, SDL_atan2f(dx, dz)) : 0.0f;
    in->axis[AXIS_LOOK_X] = in->axis[AXIS_LOOK_Y] = 0.0f;
    in->mouse_dx = SDL_clamp(turn * 0.3f, -BOT_TURN, BOT_TURN) / tune.mouse_sensitivity;
    in->mouse_dy = (0.12f - p->pitch) * 0.1f / tune.mouse_sensitivity;
    /* Ahead when roughly facing it and not there yet; slower when close. */
    const bool facing = SDL_fabsf(turn) < 0.5f;
    in->move_x = 0.0f;
    in->move_y = (facing && dist > 0.4f) ? -SDL_min(1.0f, dist / 1.5f) : 0.0f;
    /* Hops only from a run: the tick a jump goes off is an air move, so
     * hopping from a standstill gets nowhere (as in Quake). */
    const bool running = pmove_ground_speed(p) > tune.move_speed * 0.8f;
    in->down[ACTION_JUMP] = leg->hop && facing && dist > 3.0f && (running || !p->on_ground);
    in->down[ACTION_FIRE] = w->phase == PHASE_GAME_OVER && (tick % 30) == 0;
    for (int a = 0; a < ACTION_COUNT; a++) in->pressed[a] = in->down[a] && !in->was_down[a];
}
