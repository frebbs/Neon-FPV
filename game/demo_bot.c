/* =============================================================================
 * game/demo_bot.c: the scripted player (see demo_bot.h)
 * ============================================================================= */
#include "game/demo_bot.h"

#include <SDL3/SDL.h>
#include "core/config.h"
#include "core/tuning.h"
#include "game/level.h"
#include "game/objective.h"


/* The leg of the level's demo route the tick falls in: the route's seconds
 * added up, round and round. NULL: the level has no route. */
static const LevelLeg *leg_at(const Level *l, Uint64 tick)
{
    if (l->route_count <= 0) return NULL;
    float total = 0.0f;
    for (int i = 0; i < l->route_count; i++) total += l->route[i].seconds;
    const Uint64 period = (Uint64)(total * (float)GAME_TICK_RATE);
    if (period == 0) return NULL;
    float t = (float)(tick % period) / (float)GAME_TICK_RATE;
    for (int i = 0; i < l->route_count; i++) {
        if (t < l->route[i].seconds) return &l->route[i];
        t -= l->route[i].seconds;
    }
    return &l->route[l->route_count - 1];
}

/* The nearest living monster the bot can see within BOT_SIGHT metres, or -1. */
static int visible_monster(const World *w, Vec3 eye)
{
    const float BOT_SIGHT = 16.0f;
    int best = -1;
    float best_d = BOT_SIGHT;
    for (int i = 0; i < MONSTER_MAX; i++) {
        const Monster *m = &w->monsters[i];
        if (!monster_alive(m)) continue;
        const Vec3 chest = vec3_add(m->body.pos, vec3(0.0f, 1.2f, 0.0f));
        const float d = vec3_length(vec3_sub(chest, eye));
        if (d >= best_d) continue;
        Trace3 t;
        level_trace(&w->level, eye, chest, vec3(0, 0, 0), &t);
        if (t.fraction < 1.0f) continue;   /* a wall between */
        best = i;
        best_d = d;
    }
    return best;
}

/* Turns the view towards 'yaw' and 'pitch' with the mouse, as a player does:
 * a share of the way each tick, at most 'max_turn' radians. */
static void aim(const Player *p, Input *in, float yaw, float pitch, float share, float max_turn)
{
    in->mouse_dx = SDL_clamp(angle_delta(p->yaw, yaw) * share, -max_turn, max_turn) / tune.mouse_sensitivity;
    in->mouse_dy = (pitch - p->pitch) * share / tune.mouse_sensitivity;
}

/* A monster in sight: stand, face it and fire once the aim is on it.
 * (It never backs away: blind steps back can end in lava.) */
static void fight(const World *w, Input *in, const Monster *m)
{
    const Player *p = &w->player;
    const Vec3 eye = world_eye(w, 1.0f);
    const Vec3 to = vec3_sub(vec3_add(m->body.pos, vec3(0.0f, 1.1f, 0.0f)), eye);
    const float flat = SDL_sqrtf(to.x * to.x + to.z * to.z);
    const float yaw = SDL_atan2f(to.x, to.z), pitch = SDL_atan2f(-to.y, flat);
    aim(p, in, yaw, pitch, 0.35f, 0.15f);
    const float off = SDL_fabsf(angle_delta(p->yaw, yaw)) + SDL_fabsf(pitch - p->pitch);
    in->move_y = 0.0f;
    in->move_x = 0.0f;
    in->down[ACTION_FIRE] = off < 0.06f;
}

/* No monster in sight: walk the level's demo route. */
static void tour(const World *w, Input *in, Uint64 tick)
{
    const LevelLeg *leg = leg_at(&w->level, tick);
    if (leg == NULL) return;
    const Player *p = &w->player;   /* borrowed: a look into the World, never changed */
    const float dx = leg->x - p->pos.x, dz = leg->z - p->pos.z;
    const float dist = SDL_sqrtf(dx * dx + dz * dz);
    /* Arrived: keep the heading (the way to a point underfoot is noise). */
    const float turn = dist > 0.6f ? angle_delta(p->yaw, SDL_atan2f(dx, dz)) : 0.0f;
    aim(p, in, p->yaw + turn, 0.12f, 0.3f, 0.12f);   /* looking a little down, as a player walks */
    in->mouse_dy = (0.12f - p->pitch) * 0.1f / tune.mouse_sensitivity;
    /* Ahead when roughly facing it and not there yet; slower when close. */
    const bool facing = SDL_fabsf(turn) < 0.5f;
    in->move_x = 0.0f;
    in->move_y = (facing && dist > 0.4f) ? -SDL_min(1.0f, dist / 1.5f) : 0.0f;
    /* Hops only from a run: the tick a jump goes off is an air move, so
     * hopping from a standstill gets nowhere (as in Quake). */
    const bool running = pmove_ground_speed(p) > tune.move_speed * 0.8f;
    in->down[ACTION_JUMP] = leg->hop && facing && dist > 3.0f && (running || !p->on_ground);
}

/* A terminal still off within reach: stand, turn to its screen, and press
 * USE (every other tick, so each press is a new one) once it is in the
 * view. False when there is none: the tour goes on. */
static bool use_terminal(const World *w, Input *in, Uint64 tick)
{
    const int i = objective_nearby(w, tune.terminal_use_range + 0.6f);
    if (i < 0) return false;
    const Player *p = &w->player;
    const Vec3 to = vec3_sub(objective_screen(&w->level.things[i]), world_eye(w, 1.0f));
    const float flat = SDL_sqrtf(to.x * to.x + to.z * to.z);
    aim(p, in, SDL_atan2f(to.x, to.z), SDL_atan2f(-to.y, flat), 0.3f, 0.12f);
    in->move_x = 0.0f;
    /* Out of reach (a little too far): step in towards it. */
    in->move_y = vec3_length(to) > tune.terminal_use_range - 0.3f ? -0.4f : 0.0f;
    in->down[ACTION_USE] = objective_target(w) == i && (tick % 2) == 0;
    return true;
}

void demo_bot_input(const World *w, Input *in, Uint64 tick)
{
    for (int a = 0; a < ACTION_COUNT; a++) in->was_down[a] = in->down[a];
    for (int a = 0; a < ACTION_COUNT; a++) in->down[a] = false;
    in->axis[AXIS_LOOK_X] = in->axis[AXIS_LOOK_Y] = 0.0f;
    const int target = visible_monster(w, world_eye(w, 1.0f));
    if (target >= 0) {
        fight(w, in, &w->monsters[target]);
    } else if (!use_terminal(w, in, tick)) {
        tour(w, in, tick);
    }
    if (w->phase == PHASE_GAME_OVER) in->down[ACTION_FIRE] = (tick % 30) == 0;
    for (int a = 0; a < ACTION_COUNT; a++) in->pressed[a] = in->down[a] && !in->was_down[a];
}
