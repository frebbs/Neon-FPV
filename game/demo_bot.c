/* =============================================================================
 * game/demo_bot.c: the scripted player (see demo_bot.h)
 * ============================================================================= */
#include "game/demo_bot.h"

#include <SDL3/SDL.h>
#include "core/config.h"
#include "core/tuning.h"
#include "game/level.h"
#include "game/objective.h"
#include "game/bot_way.h"
#include "game/pickup.h"

/* How the bot follows its way (the method's own numbers, as a player would
 * walk; not design numbers): */
static const float APPROACH = 1.4f;    /* where it stands to use a terminal: this far in front of its foot, metres */
static const int   LOOK_AHEAD = 16;    /* nodes down the way it looks for one to walk straight at */
static const float FIND_BELOW = 1.5f;  /* how far under its feet it looks for its node (more in the air) */
static const float BOT_SIGHT = 16.0f;  /* how far off it fights a monster it sees, metres */
static const float BOT_SIGHT_LEAVING = 6.0f;   /* the same once the exit is open */
static const float STEER_NEAR = 1.0f;  /* a node nearer than this, metres, is too near to walk at (walk_to stops) */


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

/* The nearest living monster the bot can see within 'sight' metres, or -1. */
static int visible_monster(const World *w, Vec3 eye, float sight)
{
    int best = -1;
    float best_d = sight;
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

/* Walks towards (x, z): turns to it, ahead when roughly facing it, slower
 * when close; 'hop': jumps on the way. */
static void walk_to(const World *w, Input *in, float x, float z, bool hop)
{
    const Player *p = &w->player;   /* borrowed: a look into the World, never changed */
    const float dx = x - p->pos.x, dz = z - p->pos.z;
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
    in->down[ACTION_JUMP] = hop && facing && dist > 3.0f && (running || !p->on_ground);
}

/* No monster in sight and nowhere to go: walk the level's demo route. */
static void tour(const World *w, Input *in, Uint64 tick)
{
    const LevelLeg *leg = leg_at(&w->level, tick);
    if (leg != NULL) walk_to(w, in, leg->x, leg->z, leg->hop);
}

/* True if a weapon held has ammo. */
static bool armed(const World *w)
{
    for (int i = 0; i < WEAPON_COUNT; i++) {
        if (weapons_usable(&w->arms, (WeaponId)i)) return true;
    }
    return false;
}

/* The nearest pickup lying in the level that would give the bot something
 * to shoot with (ammo for a weapon it has, or a weapon), as a node; -1: none. */
static int ammo_node(const World *w)
{
    int best = -1;
    float best_d = 0.0f;
    for (int i = 0; i < PICKUP_MAX; i++) {
        const Pickup *k = &w->pickups[i];
        if (!k->active || k->respawn > 0.0f) continue;
        const bool gives = k->type == PICKUP_WEAPON_ROCKETS || k->type == PICKUP_WEAPON_PLASMA ||
                           (k->type == PICKUP_SHELLS && w->arms.owned[WEAPON_SHOTGUN]) ||
                           (k->type == PICKUP_ROCKETS && w->arms.owned[WEAPON_ROCKETS]) ||
                           (k->type == PICKUP_CELLS && w->arms.owned[WEAPON_PLASMA]);
        const float d = vec3_length(vec3_sub(k->pos, w->player.pos));
        if (!gives || (best >= 0 && d >= best_d)) continue;
        best = i;
        best_d = d;
    }
    return best < 0 ? -1 : nav_find(&w->nav, vec3_add(w->pickups[best].pos, vec3(0, 0.1f, 0)), 1.0f);
}

/* Where the bot is heading, as a node of the walking map: with nothing to
 * shoot with, the nearest ammo; else the first terminal (in the order the
 * level places them) still off, standing in front of its screen; once they
 * are all on, the exit. -1: nowhere (no map yet, or no place on it). */
static int goal_node(const World *w)
{
    if (!armed(w)) {
        const int ammo = ammo_node(w);
        if (ammo >= 0) return ammo;
    }
    const Level *l = &w->level;
    const Objective *o = &w->campaign.objective;
    const bool open = objective_exit_open(w);
    for (int i = 0; i < l->thing_count; i++) {
        const LevelThing *t = &l->things[i];
        if (!open && t->type == THING_TERMINAL && !o->done[i]) {
            const Vec3 stand = vec3_add(t->pos, vec3_scale(objective_facing(t->yaw), APPROACH));
            return nav_nearest(&w->nav, vec3(stand.x, t->pos.y + 0.1f, stand.z), 1.5f);
        }
        if (open && t->type == THING_EXIT) return nav_find(&w->nav, vec3(t->pos.x, t->pos.y + 0.1f, t->pos.z), 1.0f);
    }
    return -1;
}

/* The way to the goal (game/bot_way.h): the furthest of the next few nodes
 * down it that the bot can walk to in a straight line, and walks there.
 * False when it has no way (off the map, or none to the goal): it tours. */
static bool follow_way(const World *w, Input *in)
{
    const Nav *n = &w->nav;
    const int goal = goal_node(w);
    if (goal < 0) return false;
    const Vec3 feet = w->player.pos;
    int here = nav_find(n, feet, FIND_BELOW);
    if (here < 0) here = nav_nearest(n, feet, 1.0f);
    if (here < 0 || bot_way_walk(n, goal, here) >= NAV_FAR) return false;
    int aim_at = goal;
    if (here != goal) {
        aim_at = bot_way_next(n, goal, here);
        int u = aim_at;
        for (int k = 0; k < LOOK_AHEAD && u >= 0; k++) {
            /* A node in a straight line; or, while the one chosen is too
             * near to steer by (a step at the foot of a ramp), the next. */
            const Vec3 p = nav_pos(n, aim_at);
            const bool near = (p.x - feet.x) * (p.x - feet.x) + (p.z - feet.z) * (p.z - feet.z) < STEER_NEAR * STEER_NEAR;
            if (near || nav_line(n, here, feet, nav_pos(n, u), u)) aim_at = u;
            u = bot_way_next(n, goal, u);
        }
    }
    if (aim_at < 0) aim_at = goal;
    const Vec3 to = nav_pos(n, aim_at);
    walk_to(w, in, to.x, to.z, false);
    return true;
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
    /* Out of ammo, it walks on past the monsters (to the nearest ammo).
     * With the exit open it makes for it, fighting only what comes close
     * (a drone hovering out of reach would hold it for ever). */
    const float sight = objective_exit_open(w) ? BOT_SIGHT_LEAVING : BOT_SIGHT;
    const int target = armed(w) ? visible_monster(w, world_eye(w, 1.0f), sight) : -1;
    if (target >= 0) {
        fight(w, in, &w->monsters[target]);
    } else if (!use_terminal(w, in, tick) && !follow_way(w, in)) {
        tour(w, in, tick);
    }
    if (w->phase == PHASE_GAME_OVER) in->down[ACTION_FIRE] = (tick % 30) == 0;
    for (int a = 0; a < ACTION_COUNT; a++) in->pressed[a] = in->down[a] && !in->was_down[a];
}
