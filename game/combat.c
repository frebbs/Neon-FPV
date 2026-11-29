/* =============================================================================
 * game/combat.c: the fight, one part of the World's tick (see combat.h)
 *
 * Each tick, in this order: the timers; dying and coming back; the shot (the
 * pellets that hit one monster add up, then the monster takes them all at
 * once, as Quake's shotgun does); the monsters' minds and bodies, their
 * blows, leaps and charges, and the shots they launch; the shots in flight
 * (game/projectile.h); the lava; the pickups; a new zombie when the last is gone. Everything the player would hear
 * or count goes out as an event.
 * ============================================================================= */
#include "game/combat.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"
#include "game/campaign.h"
#include "game/objective.h"
#include "game/loadout.h"
#include "render3d/depth3d.h"   /* depth3_camera_axes: the same axes the drawing uses */

/* Blocks of the walking map built per tick at a level's start (nav_world.h's
 * nav_build_step; a method number, not a design one): the outpost's map,
 * the biggest, is whole in under a second, at well under a millisecond a
 * tick in a Release build. */
enum { NAV_BLOCKS_PER_TICK = 6 };

/* Nodes the monsters' flow searches may take out per tick, all together
 * (nav3d.h's nav3d_budget; a method number): a search over the outpost's whole
 * map (46,000 nodes, as the first one of the level is) takes a quarter of a
 * second instead of stalling one tick: about 3 ms a tick in a Debug build
 * (0.5 in a Release one). Everyday searches stay below it. */
enum { NAV_SEARCH_PER_TICK = 3000 };

/* The level's pickups, fresh (the engine's pool: game/pickup.h). */
static void place_pickups(World *w)
{
    pickups_clear(&w->pickups);
    const Level *l = &w->level;
    for (int i = 0; i < l->thing_count; i++) {
        PickupType type;
        if (pickup_type_of_thing(l->things[i].type, &type)) pickup_place(&w->pickups, type, l->things[i].pos);
    }
}

void combat_start(World *w)
{
    vitals_reset(&w->vitals);
    shotgun_reset(&w->gun);
    weapons_reset(&w->arms);
    loadout_apply(w);   /* the loadout chosen on the launch screen (game/loadout.h) */
    effects_clear(&w->effects);
    gore_clear(w);
    SDL_memset(w->projectiles, 0, sizeof w->projectiles);   /* no shot left in flight */
    nav_build_begin(&w->nav, &w->level);   /* built over the first ticks (combat_tick) */
    rng_seed(&w->fx_rng, w->seed, 2u);
    place_pickups(w);
    w->zombie_clock = 1.0f;   /* the first one a moment after the start */
    campaign_populate(w);
    hazards_start(w);
}

int world_monsters_alive(const World *w)
{
    int n = 0;
    for (int i = 0; i < MONSTER_MAX; i++) n += monster_alive(&w->monsters[i]) ? 1 : 0;
    return n;
}

/* Damage to the player from anything (a blow, the lava). */
static void hurt_player(World *w, int amount)
{
    if (w->dead || amount <= 0) return;
    if (w->cheat_immortal || w->protect_time > 0.0f) {
        w->vitals.hurt_flash = 1.0f;   /* seen, not felt */
        return;
    }
    const Damage d = vitals_damage(&w->vitals, amount);
    shake_add(&w->shake, 0.25f + 0.02f * (float)amount, 1.0f);
    world_emit(w, EVT_HURT, d.to_health);
    if (d.killed) {
        w->dead = true;
        w->dead_time = 0.0f;
        w->player.vel = vec3(0, 0, 0);
        world_emit(w, EVT_PLAYER_HIT, 0);
    }
}

/* Down: after tune.death_time a life is used and the player comes back at
 * the start, or the game ends. */
static void tick_death(World *w, float dt)
{
    w->dead_time += dt;
    if (w->dead_time < tune.death_time) return;
    if (!w->cheat_infinite_lives) w->lives--;
    if (w->lives <= 0) {
        w->lives = 0;
        w->phase = PHASE_GAME_OVER;
        w->phase_time = 0.0f;
        world_emit(w, EVT_GAME_OVER, 0);
        return;
    }
    w->dead = false;
    pmove_spawn(&w->player, w->level.spawn, w->level.spawn_yaw);
    vitals_reset(&w->vitals);
    shotgun_reset(&w->gun);
    weapons_reset(&w->arms);   /* what was picked up is lost, as in Quake ... */
    loadout_apply(w);          /* ... and the loadout's kit comes back */
    w->protect_time = tune.respawn_protection;
}

/* A kill: points (x the difficulty's multiplier), the count, the events. */
static void monster_killed(World *w, const Monster *m)
{
    const int points = (int)((float)monster_stats(m->kind).points * difficulty_profile(w->difficulty)->score_multiplier);
    w->kills++;
    w->score += points;
    Vec3 lo, hi;
    monster_box(m, &lo, &hi);
    const EffectKind kind = m->kind == MONSTER_DRONE ? EFFECT_SPARK : EFFECT_BLOOD;   /* a machine: sparks */
    effects_burst(&w->effects, kind, vec3_scale(vec3_add(lo, hi), 0.5f), vec3(0, 1, 0), 24, &w->fx_rng);
    world_emit(w, EVT_KILL, points);
    world_emit(w, EVT_SCORE_CHANGED, points);
}

bool combat_hurt_monster(World *w, Monster *m, int damage, Vec3 dir)
{
    if (!monster_alive(m) || damage <= 0) return false;
    if (monster_hurt(m, damage, dir, &w->rng)) {
        monster_killed(w, m);
        return true;
    }
    world_emit(w, EVT_MONSTER_PAIN, damage);
    return false;
}

/* The effects where each pellet stopped. */
static void volley_effects(World *w, const Volley *v)
{
    for (int i = 0; i < v->count; i++) {
        const Pellet *p = &v->pellets[i];
        if (p->target >= 0) {
            effects_burst(&w->effects, EFFECT_BLOOD, p->end, p->normal, 3, &w->fx_rng);
        } else if (p->hit_level) {
            effects_burst(&w->effects, EFFECT_SPARK, p->end, p->normal, 2, &w->fx_rng);
            effects_burst(&w->effects, EFFECT_PUFF, p->end, p->normal, 1, &w->fx_rng);
        }
    }
}

/* FIRE held and the gun ready: one volley, its hits added up per monster. */
static void tick_shot(World *w, const Input *in)
{
    if (w->dead || !input_down(in, ACTION_FIRE) || !shotgun_ready(&w->gun) || !weapons_shotgun_trigger(w)) return;
    ShotTarget targets[MONSTER_MAX];
    int owner[MONSTER_MAX];   /* the monster each target is */
    int count = 0;
    for (int i = 0; i < MONSTER_MAX; i++) {
        if (!monster_alive(&w->monsters[i])) continue;
        monster_box(&w->monsters[i], &targets[count].mins, &targets[count].maxs);
        owner[count++] = i;
    }
    const Player *p = &w->player;
    Vec3 fwd, right, up;
    depth3_camera_axes(p->yaw, p->pitch, &fwd, &right, &up);
    Volley *v = &w->last_volley;
    shotgun_fire(&w->gun, &w->level, world_eye(w, 1.0f), fwd, right, up, targets, count, &w->rng, v);
    hazards_take_volley(w, v);   /* pellets that stop on a barrel first (game/barrel.h) */
    w->volley_age = 0.0f;
    world_emit(w, EVT_SHOT_FIRED, 0);
    shake_add(&w->shake, 0.15f, 1.0f);
    volley_effects(w, v);
    int damage[MONSTER_MAX] = { 0 };
    for (int i = 0; i < v->count; i++) {
        if (v->pellets[i].target >= 0) damage[v->pellets[i].target] += tune.shotgun_pellet_damage;
    }
    for (int t = 0; t < count; t++) {
        if (damage[t] == 0) continue;
        Monster *m = &w->monsters[owner[t]];
        const Vec3 dir = vec3_normalise(vec3(fwd.x, 0.0f, fwd.z), vec3(0, 0, 1));
        if (monster_hurt(m, damage[t], dir, &w->rng)) {
            monster_killed(w, m);
        } else {
            world_emit(w, EVT_MONSTER_PAIN, damage[t]);
        }
    }
}

/* What one monster's tick did: the sounds, a blow (and the throw of a
 * charge), a shot launched into the pool. */
static void monster_events(World *w, const MonsterTick *out)
{
    if (out->swung) world_emit(w, EVT_MONSTER_SWING, 0);
    if (out->leapt) world_emit(w, EVT_MONSTER_LEAP, 0);
    if (out->charged) world_emit(w, EVT_MONSTER_CHARGE, 0);
    if (out->damage > 0 && !w->dead) {
        hurt_player(w, out->damage);
        if (!w->dead) w->player.vel = vec3_add(w->player.vel, out->push);
    }
    if (out->fired && !w->dead &&
        projectile_launch(w->projectiles, PROJECTILE_MAX, (ProjectileKind)out->shot_kind, out->shot_from, out->shot_vel)) {
        world_emit(w, EVT_MONSTER_FIRE, out->shot_kind);
    }
}

/* The shots in flight: each moves, and where it stops, a burst (sparks for
 * a bolt, a puff for the acid) and the damage if it struck the player. */
static void tick_projectiles(World *w, float dt)
{
    const Player *p = &w->player;
    const Vec3 centre = pmove_centre(p->pos, p->crouched), half = pmove_half(p->crouched);
    for (int i = 0; i < PROJECTILE_MAX; i++) {
        Projectile *s = &w->projectiles[i];
        if (!s->active) continue;
        ProjectileHit hit;
        projectile_tick(s, &w->level, centre, half, !w->dead, dt, &hit);
        if (!hit.hit) continue;
        const bool bolt = s->kind == PROJECTILE_BOLT;
        effects_burst(&w->effects, bolt ? EFFECT_SPARK : EFFECT_PUFF, hit.at, hit.normal, bolt ? 4 : 6, &w->fx_rng);
        world_emit(w, EVT_PROJECTILE_HIT, hit.hit_player ? 1 : 0);
        if (hit.hit_player) hurt_player(w, hit.damage);
    }
}

/* The monsters: minds, bodies, blows, lava, falling out, clearing away. */
static void tick_monsters(World *w, float dt)
{
    if (!w->nav.built) return;   /* their map is still being drawn up: they stand a moment longer */
    /* The lava hurts on the ticks a new tune.lava_interval begins. */
    const bool lava_tick = (int)(w->time / tune.lava_interval) != (int)((w->time - dt) / tune.lava_interval);
    for (int i = 0; i < MONSTER_MAX; i++) {
        Monster *m = &w->monsters[i];
        if (!m->active) continue;
        MonsterTick out;
        monster_tick(m, &w->level, &w->nav, w->player.pos, !w->dead, &w->rng, dt, &out);
        monster_events(w, &out);
        if (m->body.in_lava && monster_alive(m)) {
            if (lava_tick && monster_hurt(m, tune.lava_damage, vec3(0, 1, 0), &w->rng)) monster_killed(w, m);
            effects_burst(&w->effects, EFFECT_EMBER, m->body.pos, vec3(0, 1, 0), 1, &w->fx_rng);
        }
        if (m->body.pos.y < w->level.spawn.y - tune.fall_reset_depth || monster_gone(m)) m->active = false;
    }
    monsters_separate(w->monsters, MONSTER_MAX, w->dead ? NULL : &w->player, &w->level);
}

void combat_tick(World *w, const Input *in, float dt)
{
    /* The walking map is built a share at a time over a level's first ticks
     * (TD-007: built in one go it froze the game for a moment at every
     * level start); the monsters wait for it (tick_monsters). */
    nav_build_step(&w->nav, &w->level, NAV_BLOCKS_PER_TICK);
    nav3d_budget(&w->nav, NAV_SEARCH_PER_TICK);
    vitals_tick(&w->vitals, dt);
    shotgun_tick(&w->gun, dt);
    effects_tick(&w->effects, dt);
    w->volley_age += dt;
    w->protect_time = SDL_max(0.0f, w->protect_time - dt);
    if (w->dead) tick_death(w, dt);
    if (w->phase != PHASE_PLAYING) return;
    weapons_tick(w, in, dt);   /* switching, the rocket launcher and the plasma rifle, their shots in flight */
    tick_shot(w, in);
    tick_monsters(w, dt);
    gore_tick(w, dt);   /* blood, splats and parts from this tick's hits and deaths (game/gore.h) */
    tick_projectiles(w, dt);
    hazards_tick(w, dt);
    Player *p = &w->player;
    hurt_player(w, vitals_lava(&w->vitals, p->in_lava && !w->dead, dt));
    const Vec3 centre = pmove_centre(p->pos, p->crouched), half = pmove_half(p->crouched);
    w->pickups.cfg = pickup_config();   /* the tuned numbers (F7 takes at once) */
    pickups3_tick(&w->pickups, dt);      /* the taken ones count down to their return */
    if (!w->dead && pickup_touch(&w->pickups, centre, half, &w->vitals, &w->arms) > 0) {
        for (int e = 0; e < w->pickups.event_count; e++) {
            if (w->pickups.events[e].kind == PICKUP3_EV_TAKEN) world_emit(w, EVT_PICKUP, w->pickups.events[e].type);
        }
    }
    doors_tick(w, dt);           /* keycards, and the doors opening for whoever is near (game/door.h) */
    objective_tick(w, in, dt);   /* USE on a terminal (game/objective.h) */
    campaign_tick(w, dt);
}

void combat_level_start(World *w)
{
    effects_clear(&w->effects);
    gore_clear(w);
    weapons_level_start(&w->arms);
    nav_build_begin(&w->nav, &w->level);   /* built over the first ticks (combat_tick) */
    place_pickups(w);
    w->zombie_clock = 1.0f;
    w->dead = false;
    w->protect_time = 0.0f;
    campaign_populate(w);
    hazards_start(w);
}

/* For the blasts (game/explosion.c): the same kill and hurt as a shot's and a blow's. */
void combat_monster_killed(World *w, const Monster *m)
{
    monster_killed(w, m);
}

void combat_hurt_player(World *w, int amount)
{
    hurt_player(w, amount);
}
