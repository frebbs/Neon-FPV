/* =============================================================================
 * game/door.c: doors and keycards (see door.h)
 *
 * The doors' rules are the engine's (systems/doors3d.h): who is near each
 * door, measured from its CLOSED slab to each body's box, holds it open
 * tune.door_hold_time more; it slides at tune.door_speed; a closing door
 * that would touch a body stops and opens again. This file hands it the
 * bodies each tick (the player, told about locked doors, holding its keys;
 * each living monster, which opens only plain doors; a dead player only
 * holds a door open) and turns its events into this game's messages and
 * sounds. A keycard is taken as a pickup is (tune.pickup_radius sideways
 * from the box).
 * ============================================================================= */
#include "game/door.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"
#include "game/world.h"
#include "game/combat.h"   /* world_emit */

void level_door(Level *l, Vec3 mins, Vec3 maxs, Vec3 slide, KeyColor key, Material m)
{
    if (doors3_add(&l->doors, mins, maxs, slide, (int)key, (int)m) < 0) l->dropped++;
}

void level_keycard(Level *l, KeyColor key, Vec3 pos)
{
    const ThingType types[KEY_COUNT] = { THING_KEY_RED, THING_KEY_RED, THING_KEY_BLUE, THING_KEY_YELLOW };
    level_thing(l, types[SDL_clamp((int)key, 0, KEY_COUNT - 1)], pos, 0.0f);
}

KeyColor door_key_of_thing(ThingType type)
{
    switch (type) {
    case THING_KEY_RED:    return KEY_RED;
    case THING_KEY_BLUE:   return KEY_BLUE;
    case THING_KEY_YELLOW: return KEY_YELLOW;
    default:               return KEY_NONE;
    }
}

const char *door_key_name(KeyColor key)
{
    static const char *const NAMES[KEY_COUNT] = { "", "RED", "BLUE", "YELLOW" };
    return NAMES[SDL_clamp((int)key, 0, KEY_COUNT - 1)];
}

void door_set_open(Level *l, int k, float open)
{
    if (k < 0 || k >= l->doors.count) return;
    Door3 *d = &l->doors.doors[k];
    open = SDL_clamp(open, 0.0f, 1.0f);
    d->open = d->prev_open = open;
    d->mover.offset = mover3_slide_offset(d->slide, open);
    d->mover.passable = open >= 1.0f;   /* fully open: out of the traces' way */
    d->state = open >= 1.0f ? DOOR3_OPEN : open <= 0.0f ? DOOR3_SHUT : DOOR3_OPENING;
    d->hold = 0.0f;
    d->refused = false;
}

void doors_start(World *w)
{
    SDL_memset(&w->doors, 0, sizeof w->doors);   /* sizeof a struct: all of it, in bytes */
    for (int k = 0; k < w->level.doors.count; k++) door_set_open(&w->level, k, 0.0f);
}

Keys3 doors_keys(const World *w)
{
    Keys3 set = 0;
    for (int k = KEY_RED; k < KEY_COUNT; k++) {
        if (w->doors.keys[k]) set = keys3_with(set, k);
    }
    return set;
}

bool doors_may_pass(const World *w, int k)
{
    return doors3_may_pass(&w->level.doors, k, doors_keys(w));
}

/* How far apart two boxes are (0 when they touch or overlap). */
static float box_gap(Vec3 alo, Vec3 ahi, Vec3 blo, Vec3 bhi)
{
    const float dx = SDL_max(0.0f, SDL_max(alo.x - bhi.x, blo.x - ahi.x));
    const float dy = SDL_max(0.0f, SDL_max(alo.y - bhi.y, blo.y - ahi.y));
    const float dz = SDL_max(0.0f, SDL_max(alo.z - bhi.z, blo.z - ahi.z));
    return SDL_sqrtf(dx * dx + dy * dy + dz * dz);
}

static void player_box(const World *w, Vec3 *lo, Vec3 *hi)
{
    const Vec3 c = pmove_centre(w->player.pos, w->player.crouched), h = pmove_half(w->player.crouched);
    *lo = vec3_sub(c, h);
    *hi = vec3_add(c, h);
}

/* How far door k's closed slab is from the player, whole metres: how far away its sound is heard. */
static int heard_at(const World *w, int k)
{
    Vec3 lo, hi;
    player_box(w, &lo, &hi);
    const Brush3 *slab = &w->level.doors.doors[k].mover.shape;
    return (int)box_gap(lo, hi, slab->mins, slab->maxs);
}

static void say(World *w, DoorMessage m, int key)
{
    w->doors.message = m;
    w->doors.message_key = key;
    w->doors.message_age = 0.0f;
}

/* The keycards: one the player's box reaches is taken. */
static void take_keycards(World *w)
{
    Vec3 lo, hi;
    player_box(w, &lo, &hi);
    const float r = tune.pickup_radius;
    for (int i = 0; i < w->level.thing_count && i < LEVEL_MAX_THINGS; i++) {
        const LevelThing *t = &w->level.things[i];
        const KeyColor key = door_key_of_thing(t->type);
        if (key == KEY_NONE || w->doors.taken[i]) continue;
        const Vec3 klo = vec3(t->pos.x - r, t->pos.y, t->pos.z - r), khi = vec3(t->pos.x + r, t->pos.y + tune.pickup_height, t->pos.z + r);
        if (box_gap(lo, hi, klo, khi) > 0.0f) continue;
        w->doors.taken[i] = true;
        w->doors.keys[key] = true;
        w->vitals.pickup_flash = 1.0f;
        say(w, DOOR_MSG_GOT_KEY, (int)key);
        world_emit(w, EVT_KEY_PICKUP, (int)key);
    }
}

/* The bodies the doors hear about this tick, into 'out' (room for
 * 1 + MONSTER_MAX): the player first (its id -1), then each living monster
 * (its id its slot). Returns how many. */
static int door_bodies(const World *w, Door3Body *out)
{
    int n = 0;
    Vec3 lo, hi;
    player_box(w, &lo, &hi);
    /* A dead player opens nothing and is told nothing, but a door still never closes on the body. */
    out[n++] = (Door3Body){ lo, hi, doors_keys(w), w->dead ? 0 : (DOOR3_BODY_OPENS | DOOR3_BODY_TOLD), -1 };
    for (int i = 0; i < MONSTER_MAX; i++) {
        const Monster *m = &w->monsters[i];
        if (!monster_alive(m)) continue;
        monster_box(m, &lo, &hi);
        out[n++] = (Door3Body){ lo, hi, 0, DOOR3_BODY_OPENS, i };   /* no keys: the plain doors only */
    }
    return n;
}

void doors_tick(World *w, float dt)
{
    Doors3 *ds = &w->level.doors;
    w->doors.message_age += dt;
    if (!w->dead) take_keycards(w);
    /* The tuned numbers, every tick (so a tuning change, F7, takes at once). */
    ds->cfg = (Doors3Config){ .speed = tune.door_speed, .hold_time = tune.door_hold_time,
                              .trigger_range = tune.door_trigger_range, .lock_range = tune.door_lock_range };
    Door3Body bodies[1 + MONSTER_MAX];   /* on the stack, made afresh each tick */
    doors3_tick(ds, bodies, door_bodies(w, bodies), dt);
    for (int e = 0; e < ds->event_count; e++) {
        const Door3Event *ev = &ds->events[e];
        if (ev->kind == DOOR3_EV_LOCKED_BUMP) {
            say(w, DOOR_MSG_NEED_KEY, ev->key);
            world_emit(w, EVT_DOOR_LOCKED, ev->key);
        } else if (ev->kind == DOOR3_EV_OPENED) {
            world_emit(w, EVT_DOOR_OPEN, heard_at(w, ev->door));
        }
    }
    /* This game's closing sound starts as the slab leaves the fully open place (its whine runs down as it shuts). */
    for (int k = 0; k < ds->count; k++) {
        const Door3 *d = &ds->doors[k];
        if (d->prev_open >= 1.0f && d->open < 1.0f) world_emit(w, EVT_DOOR_CLOSE, heard_at(w, k));
    }
}
