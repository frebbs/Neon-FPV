/* =============================================================================
 * game/weapons.c: the player's weapons, ammo and shots in flight (see
 * weapons.h)
 *
 * Each tick, in this order: a weapon asked for (a number key, the wheel);
 * the weapon in hand going down or coming up; the trigger (the rocket
 * launcher and the plasma rifle fire here; the shotgun fires in combat.c's
 * shot, which asks weapons_shotgun_trigger first; any weapon with no ammo
 * clicks and gives way to one that has some); then every rocket and bolt in
 * flight moves.
 *
 * A SHOT IN FLIGHT moves in a straight line each tick: the segment it
 * covers is traced through the level's brushes as a point (level_trace with
 * a box of no size) and tested against every living monster's box
 * (ray3_aabb, the slab method, with a direction of length 1, so a hit's 't'
 * is a distance); the nearer of the two stops it. A rocket then sets off a
 * blast (explosion_blast, game/explosion.h) a little back from what it
 * struck, so the blast's heart is in the open and not inside the wall; a
 * bolt hurts the monster it struck. No randomness is used here, so the
 * rules stay the same for the same inputs; the smoke and sparks use the
 * effects' own Rng (w->fx_rng), which never changes how the game plays.
 * ============================================================================= */
#include "game/weapons.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"
#include "physics/collide3d.h"
#include "game/world.h"
#include "game/combat.h"
#include "game/explosion.h"
#include "game/depth3d/depth3d.h"   /* depth3_camera_axes: the same axes the drawing uses */

static const char *const NAMES[WEAPON_COUNT] = { "SHOTGUN", "ROCKET LAUNCHER", "PLASMA RIFLE" };

/* The order an empty weapon gives way in: the plasma rifle first, the
 * rocket launcher last (a rocket fired by surprise at close range hurts). */
static const WeaponId FALLBACK[WEAPON_COUNT] = { WEAPON_PLASMA, WEAPON_SHOTGUN, WEAPON_ROCKETS };

/* Every weapon in key order: a number 0..2 turned into a WeaponId by a look-up, not a cast. */
static const WeaponId BY_KEY[WEAPON_COUNT] = { WEAPON_SHOTGUN, WEAPON_ROCKETS, WEAPON_PLASMA };

const char *weapon_name(WeaponId id)
{
    return (id >= 0 && id < WEAPON_COUNT) ? NAMES[id] : "";
}

void weapons_reset(Arsenal *a)
{
    SDL_memset(a, 0, sizeof *a);   /* sizeof *a: the whole Arsenal, its pool of shots too */
    a->current = a->wanted = WEAPON_SHOTGUN;
    a->owned[WEAPON_SHOTGUN] = true;
    a->ammo[WEAPON_SHOTGUN] = SDL_min(tune.shells_start, tune.ammo_max[WEAPON_SHOTGUN]);
}

void weapons_level_start(Arsenal *a)
{
    SDL_memset(a->shots, 0, sizeof a->shots);
    a->trail_clock = 0.0f;
}

bool weapons_usable(const Arsenal *a, WeaponId id)
{
    return id >= 0 && id < WEAPON_COUNT && a->owned[id] && a->ammo[id] > 0;
}

bool weapons_select(Arsenal *a, WeaponId id)
{
    if (!weapons_usable(a, id) || id == a->wanted) return false;
    a->wanted = id;
    /* In hand: it goes down first. Already going down: the new one comes up
     * instead. Coming up: it turns round and goes down again. */
    a->lowering = true;
    return true;
}

bool weapons_give_ammo(Arsenal *a, WeaponId id, int amount)
{
    if (id < 0 || id >= WEAPON_COUNT || amount <= 0 || a->ammo[id] >= tune.ammo_max[id]) return false;
    a->ammo[id] = SDL_min(a->ammo[id] + amount, tune.ammo_max[id]);
    return true;
}

bool weapons_give(Arsenal *a, WeaponId id)
{
    if (id < 0 || id >= WEAPON_COUNT) return false;
    const bool fresh = !a->owned[id];
    a->owned[id] = true;
    const bool took = weapons_give_ammo(a, id, tune.weapon_ammo[id]);
    if (fresh && id > a->current) weapons_select(a, id);
    return fresh || took;
}

/* The weapon after (step +1) or before (-1) the one asked for, round the
 * three, skipping those that cannot fire; the same one if none can. */
static WeaponId cycle(const Arsenal *a, int step)
{
    for (int k = 1; k < WEAPON_COUNT; k++) {
        const WeaponId id = BY_KEY[((int)a->wanted + step * k + WEAPON_COUNT * k) % WEAPON_COUNT];
        if (weapons_usable(a, id)) return id;
    }
    return a->wanted;
}

/* The keys and the wheel: a number key asks for its weapon, the wheel for the next or the one before. */
static void read_switch(World *w, const Input *in)
{
    Arsenal *a = &w->arms;
    WeaponId want = a->wanted;
    if (input_pressed(in, ACTION_WEAPON_1)) want = WEAPON_SHOTGUN;
    if (input_pressed(in, ACTION_WEAPON_2)) want = WEAPON_ROCKETS;
    if (input_pressed(in, ACTION_WEAPON_3)) want = WEAPON_PLASMA;
    if (input_pressed(in, ACTION_NEXT_WEAPON)) want = cycle(a, 1);
    if (input_pressed(in, ACTION_PREV_WEAPON)) want = cycle(a, -1);
    if (weapons_select(a, want)) world_emit(w, EVT_WEAPON_SWITCH, (int)want);
}

/* Down, then the wanted one up: 'swap' runs 0..1 and back. */
static void tick_swap(Arsenal *a, float dt)
{
    a->prev_swap = a->swap;
    if (a->lowering) {
        a->swap += dt / SDL_max(tune.weapon_lower_time, 0.001f);
        if (a->swap < 1.0f) return;
        a->swap = 1.0f;
        a->current = a->wanted;
        a->lowering = false;
        return;
    }
    if (a->current != a->wanted) {   /* asked for again on the way up: down once more */
        a->lowering = true;
        return;
    }
    a->swap = SDL_max(0.0f, a->swap - dt / SDL_max(tune.weapon_raise_time, 0.001f));
}

/* The weapon in hand is up and still. */
static bool in_hand(const Arsenal *a)
{
    return a->swap <= 0.0f && !a->lowering && a->current == a->wanted;
}

/* Where the player's shots start: a little below the eye (out of the gun's
 * side of the view), pulled back to the eye if a wall is that near. */
static Vec3 shot_start(const World *w, Vec3 eye, Vec3 up)
{
    const Vec3 from = vec3_sub(eye, vec3_scale(up, tune.shot_start_drop));
    Trace3 t;
    level_trace(&w->level, eye, from, vec3(0, 0, 0), &t);
    return t.fraction < 1.0f ? eye : from;
}

/* Takes a free place in the pool for a new shot; false when full (the shot is lost). */
static bool launch(Arsenal *a, WeaponId weapon, Vec3 from, Vec3 vel)
{
    for (int i = 0; i < PLAYER_SHOT_MAX; i++) {
        if (a->shots[i].active) continue;
        a->shots[i] = (PlayerShot){ .active = true, .weapon = weapon, .pos = from, .prev_pos = from, .vel = vel };
        return true;
    }
    return false;
}

/* The rocket launcher or the plasma rifle fires one shot. */
static void fire_shot(World *w, WeaponId weapon)
{
    Arsenal *a = &w->arms;
    const Player *p = &w->player;
    Vec3 fwd, right, up;
    depth3_camera_axes(p->yaw, p->pitch, &fwd, &right, &up);
    const bool rocket = weapon == WEAPON_ROCKETS;
    const float speed = rocket ? tune.rocket_speed : tune.plasma_speed;
    launch(a, weapon, shot_start(w, world_eye(w, 1.0f), up), vec3_scale(fwd, speed));
    if (!w->demo) a->ammo[weapon]--;
    a->fired[weapon]++;
    w->gun.cooldown = rocket ? tune.rocket_refire : tune.plasma_refire;
    w->gun.kick = tune.weapon_kick[weapon];
    w->gun.flash = tune.shotgun_flash_time;
    shake_add(&w->shake, tune.weapon_shake[weapon], 1.0f);
    world_emit(w, EVT_SHOT_FIRED, (int)weapon);
}

/* FIRE held with the gun ready: the rocket launcher or the plasma rifle
 * fires; any weapon with no ammo clicks and the best one with ammo comes up. */
static void read_trigger(World *w, const Input *in)
{
    Arsenal *a = &w->arms;
    if (w->dead || !input_down(in, ACTION_FIRE) || !shotgun_ready(&w->gun) || !in_hand(a)) return;
    if (!weapons_usable(a, a->current)) {
        w->gun.cooldown = tune.empty_click_delay;
        world_emit(w, EVT_WEAPON_EMPTY, (int)a->current);
        for (int i = 0; i < WEAPON_COUNT; i++) {
            if (weapons_select(a, FALLBACK[i])) {
                world_emit(w, EVT_WEAPON_SWITCH, (int)FALLBACK[i]);
                break;
            }
        }
        return;
    }
    if (a->current != WEAPON_SHOTGUN) fire_shot(w, a->current);
}

bool weapons_shotgun_trigger(World *w)
{
    Arsenal *a = &w->arms;
    if (a->current != WEAPON_SHOTGUN || !in_hand(a) || a->ammo[WEAPON_SHOTGUN] <= 0) return false;
    if (!w->demo) a->ammo[WEAPON_SHOTGUN]--;
    a->fired[WEAPON_SHOTGUN]++;
    return true;
}

/* What a shot's move this tick met first. */
typedef struct ShotHit {
    bool hit;
    int  monster;     /* the monster struck, -1 a brush */
    Vec3 at, normal;
} ShotHit;

/* The segment from 's->pos' along 'move' against the level and the living monsters. */
static ShotHit trace_shot(const World *w, const PlayerShot *s, Vec3 move)
{
    ShotHit out = { .hit = false, .monster = -1 };
    const float len = vec3_length(move);
    if (len <= 0.0f) return out;
    Trace3 t;
    level_trace(&w->level, s->pos, vec3_add(s->pos, move), vec3(0, 0, 0), &t);
    float best = (t.all_solid ? 0.0f : t.fraction) * len;
    if (t.fraction < 1.0f || t.all_solid) {
        out = (ShotHit){ .hit = true, .monster = -1, .at = t.all_solid ? s->pos : t.end,
                         .normal = t.all_solid ? vec3_scale(s->vel, -1.0f / SDL_max(len, 1e-6f)) : t.normal };
    }
    const Ray3 ray = { .origin = s->pos, .dir = vec3_scale(move, 1.0f / len) };
    for (int i = 0; i < MONSTER_MAX; i++) {
        if (!monster_alive(&w->monsters[i])) continue;
        Aabb3 box;
        monster_box(&w->monsters[i], &box.min, &box.max);
        Hit3 hit;
        if (ray3_aabb(ray, box, &hit) && hit.t <= best) {
            best = hit.t;
            out = (ShotHit){ .hit = true, .monster = i, .at = vec3_add(s->pos, vec3_scale(ray.dir, hit.t)), .normal = hit.normal };
        }
    }
    return out;
}

/* A rocket struck: its own blow to a monster it hit, then the blast. */
static void rocket_strikes(World *w, const PlayerShot *s, const ShotHit *h)
{
    Arsenal *a = &w->arms;
    const Vec3 dir = vec3_normalise(s->vel, vec3(0, 0, 1));
    if (h->monster >= 0) combat_hurt_monster(w, &w->monsters[h->monster], tune.rocket_hit_damage, dir);
    /* Back along the way it came, so the blast's heart is in the open. */
    const Vec3 at = vec3_sub(h->at, vec3_scale(dir, tune.rocket_blast_back));
    effects_burst(&w->effects, EFFECT_SPARK, at, h->normal, 10, &w->fx_rng);
    effects_burst(&w->effects, EFFECT_PUFF, at, h->normal, 2, &w->fx_rng);
    a->blasts++;
    a->last_blast = at;
    explosion_blast(w, at, tune.rocket_radius, (float)tune.rocket_damage, BLAST_PLAYER);
}

/* A plasma bolt struck: the monster it hit is hurt; sparks either way. */
static void bolt_strikes(World *w, const PlayerShot *s, const ShotHit *h)
{
    effects_burst(&w->effects, EFFECT_SPARK, h->at, h->normal, 3, &w->fx_rng);
    if (h->monster >= 0) {
        combat_hurt_monster(w, &w->monsters[h->monster], tune.plasma_damage, vec3_normalise(s->vel, vec3(0, 0, 1)));
    }
    world_emit(w, EVT_PLASMA_HIT, h->monster >= 0 ? 1 : 0);
}

/* Every shot in flight, one tick on; the rockets' smoke every tune.rocket_trail_interval. */
static void tick_shots(World *w, float dt)
{
    Arsenal *a = &w->arms;
    a->trail_clock -= dt;
    const bool puff = a->trail_clock <= 0.0f;
    if (puff) a->trail_clock += SDL_max(tune.rocket_trail_interval, dt);
    for (int i = 0; i < PLAYER_SHOT_MAX; i++) {
        PlayerShot *s = &a->shots[i];
        if (!s->active) continue;
        s->prev_pos = s->pos;
        s->age += dt;
        const Vec3 move = vec3_scale(s->vel, dt);
        const ShotHit h = trace_shot(w, s, move);
        const bool rocket = s->weapon == WEAPON_ROCKETS;
        if (h.hit) {
            s->pos = h.at;
            s->active = false;
            if (rocket) {
                rocket_strikes(w, s, &h);
            } else {
                bolt_strikes(w, s, &h);
            }
            continue;
        }
        s->pos = vec3_add(s->pos, move);
        if (rocket && puff && s->age >= tune.rocket_trail_delay) {
            effects_burst(&w->effects, EFFECT_PUFF, s->prev_pos, vec3_scale(s->vel, -1.0f / SDL_max(tune.rocket_speed, 0.1f)), 1, &w->fx_rng);
        }
        if (s->age >= (rocket ? tune.rocket_life : tune.plasma_life)) s->active = false;
    }
}

void weapons_tick(World *w, const Input *in, float dt)
{
    if (!w->dead && w->phase == PHASE_PLAYING) read_switch(w, in);
    tick_swap(&w->arms, dt);
    if (w->phase == PHASE_PLAYING) read_trigger(w, in);
    tick_shots(w, dt);
}
