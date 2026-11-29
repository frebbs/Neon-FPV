/* =============================================================================
 * game/door.c: doors and keycards (see door.h)
 *
 * Each tick, for every door: who is near it (the player, and for a plain
 * door any living monster), measured from its CLOSED slab to the body's
 * box, so a door that has slid away still knows who stands in its doorway.
 * Someone near who may pass: it is held open for tune.door_hold_time more.
 * Then it moves towards open or shut at tune.door_speed metres a second;
 * a closing door that would touch a body stops and opens again. A keycard
 * is taken as a pickup is (tune.pickup_radius sideways from the box).
 * ============================================================================= */
#include "game/door.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"
#include "game/world.h"
#include "game/combat.h"   /* world_emit */

void level_door(Level *l, Vec3 mins, Vec3 maxs, Vec3 slide, KeyColor key, Material m)
{
    if (l->door_count >= LEVEL_MAX_DOORS) {
        l->dropped++;
        return;
    }
    LevelDoor *d = &l->doors[l->door_count++];
    *d = (LevelDoor){ .slide = slide, .key = (int)key };
    brush3_box(&d->slab, mins, maxs, (int)m);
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

void doors_start(World *w)
{
    SDL_memset(&w->doors, 0, sizeof w->doors);   /* sizeof a struct: all of it, in bytes */
    for (int k = 0; k < w->level.door_count; k++) w->level.doors[k].open = w->level.doors[k].prev_open = 0.0f;
}

bool doors_may_pass(const World *w, const LevelDoor *d)
{
    return d->key <= KEY_NONE || d->key >= KEY_COUNT || w->doors.keys[d->key];
}

float door_open_between(const LevelDoor *d, float alpha)
{
    return d->prev_open + (d->open - d->prev_open) * alpha;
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

/* How far the player's box is from door 'd''s slab moved by 'offset'. */
static float player_gap(const World *w, const LevelDoor *d, Vec3 offset)
{
    Vec3 lo, hi;
    player_box(w, &lo, &hi);
    return box_gap(lo, hi, vec3_add(d->slab.mins, offset), vec3_add(d->slab.maxs, offset));
}

/* True if a living monster's box is within 'range' of the slab moved by 'offset'. */
static bool monster_near(const World *w, const LevelDoor *d, Vec3 offset, float range)
{
    const Vec3 slo = vec3_add(d->slab.mins, offset), shi = vec3_add(d->slab.maxs, offset);
    for (int i = 0; i < MONSTER_MAX; i++) {
        const Monster *m = &w->monsters[i];
        if (!monster_alive(m)) continue;
        Vec3 lo, hi;
        monster_box(m, &lo, &hi);
        if (box_gap(lo, hi, slo, shi) <= range) return true;
    }
    return false;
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

/* Whether door k should be held open this tick; tells the player about a
 * locked one once per visit. */
static bool wanted_open(World *w, int k)
{
    const LevelDoor *d = &w->level.doors[k];
    const float gap = w->dead ? 1e9f : player_gap(w, d, vec3(0, 0, 0));
    const bool may = doors_may_pass(w, d);
    if (!may && gap <= tune.door_lock_range && !w->doors.refused[k]) {
        w->doors.refused[k] = true;
        say(w, DOOR_MSG_NEED_KEY, d->key);
        world_emit(w, EVT_DOOR_LOCKED, d->key);
    }
    if (gap > tune.door_lock_range + 1.0f) w->doors.refused[k] = false;   /* walked away: the next visit is told again */
    if (may && gap <= tune.door_trigger_range) return true;
    return d->key == KEY_NONE && monster_near(w, d, vec3(0, 0, 0), tune.door_trigger_range);
}

/* True if the slab moved to 'open' would touch the player or a living monster. */
static bool blocked_at(const World *w, const LevelDoor *d, float open)
{
    const Vec3 offset = vec3_scale(d->slide, open);
    return player_gap(w, d, offset) <= 0.0f || monster_near(w, d, offset, 0.0f);
}

/* Moves door k a tick's way towards open (or shut), with its sounds. */
static void move_door(World *w, int k, bool opening, float dt)
{
    LevelDoor *d = &w->level.doors[k];
    const float length = SDL_max(vec3_length(d->slide), 0.01f);
    const float step = tune.door_speed * dt / length;
    const int metres = (int)player_gap(w, d, vec3(0, 0, 0));   /* how far away it is heard */
    if (opening) {
        if (d->open <= 0.0f) world_emit(w, EVT_DOOR_OPEN, metres);
        d->open = SDL_min(1.0f, d->open + step);
        return;
    }
    if (d->open <= 0.0f) return;
    const float next = SDL_max(0.0f, d->open - step);
    if (blocked_at(w, d, next)) {   /* someone in the way: back up, and wait */
        w->doors.hold[k] = tune.door_hold_time * 0.5f;
        return;
    }
    if (d->open >= 1.0f) world_emit(w, EVT_DOOR_CLOSE, metres);
    d->open = next;
}

void doors_tick(World *w, float dt)
{
    Doors *s = &w->doors;
    s->message_age += dt;
    if (!w->dead) take_keycards(w);
    for (int k = 0; k < w->level.door_count && k < LEVEL_MAX_DOORS; k++) {
        LevelDoor *d = &w->level.doors[k];
        d->prev_open = d->open;
        if (wanted_open(w, k)) s->hold[k] = tune.door_hold_time;
        else s->hold[k] = SDL_max(0.0f, s->hold[k] - dt);
        move_door(w, k, s->hold[k] > 0.0f, dt);
    }
}
