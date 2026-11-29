/* =============================================================================
 * game/combat.c: the fight, one part of the World's tick (see combat.h)
 *
 * Each tick, in this order: the timers; dying and coming back; the shot (the
 * pellets that hit one monster add up, then the monster takes them all at
 * once, as Quake's shotgun does); the monsters' minds and bodies, and their
 * blows; the lava; the pickups; a new zombie when the last is gone. Everything the player would hear
 * or count goes out as an event.
 * ============================================================================= */
#include "game/combat.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"
#include "game/depth3d/depth3d.h"   /* depth3_camera_axes: the same axes the drawing uses */

void combat_start(World *w)
{
    vitals_reset(&w->vitals);
    shotgun_reset(&w->gun);
    effects_clear(&w->effects);
    nav_build(&w->nav, &w->level);
    rng_seed(&w->fx_rng, w->seed, 2u);
    const Level *l = &w->level;
    int n = 0;
    for (int i = 0; i < l->thing_count && n < PICKUP_MAX; i++) {
        const LevelThing *t = &l->things[i];
        if (t->type >= THING_HEALTH && t->type < THING_TYPE_COUNT) {
            pickup_place(&w->pickups[n++], (PickupType)(t->type - THING_HEALTH), t->pos);
        }
    }
    w->zombie_clock = 1.0f;   /* the first one a moment after the start */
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
    w->protect_time = tune.respawn_protection;
}

/* A kill: points (x the difficulty's multiplier), the count, the events. */
static void monster_killed(World *w, const Monster *m)
{
    const int points = (int)((float)tune.zombie_points * difficulty_profile(w->difficulty)->score_multiplier);
    w->kills++;
    w->score += points;
    effects_burst(&w->effects, EFFECT_BLOOD, pmove_centre(m->body.pos, false), vec3(0, 1, 0), 24, &w->fx_rng);
    world_emit(w, EVT_KILL, points);
    world_emit(w, EVT_SCORE_CHANGED, points);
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
    if (w->dead || !input_down(in, ACTION_FIRE) || !shotgun_ready(&w->gun)) return;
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

/* The monsters: minds, bodies, blows, lava, falling out, clearing away. */
static void tick_monsters(World *w, float dt)
{
    /* The lava hurts on the ticks a new tune.lava_interval begins. */
    const bool lava_tick = (int)(w->time / tune.lava_interval) != (int)((w->time - dt) / tune.lava_interval);
    for (int i = 0; i < MONSTER_MAX; i++) {
        Monster *m = &w->monsters[i];
        if (!m->active) continue;
        MonsterTick out;
        monster_tick(m, &w->level, &w->nav, w->player.pos, !w->dead, &w->rng, dt, &out);
        if (out.swung) world_emit(w, EVT_MONSTER_SWING, 0);
        if (out.damage > 0) hurt_player(w, out.damage);
        if (m->body.in_lava && monster_alive(m)) {
            if (lava_tick && monster_hurt(m, tune.lava_damage, vec3(0, 1, 0), &w->rng)) monster_killed(w, m);
            effects_burst(&w->effects, EFFECT_EMBER, m->body.pos, vec3(0, 1, 0), 1, &w->fx_rng);
        }
        if (m->body.pos.y < w->level.spawn.y - tune.fall_reset_depth || monster_gone(m)) m->active = false;
    }
    monsters_separate(w->monsters, MONSTER_MAX, w->dead ? NULL : &w->player, &w->level);
}

/* A zombie rises at one of the level's spawn points, chosen at random among
 * those far enough from the player. */
static bool spawn_monster(World *w)
{
    const Level *l = &w->level;
    int choices[LEVEL_MAX_THINGS];
    int n = 0;
    for (int i = 0; i < l->thing_count; i++) {
        const LevelThing *t = &l->things[i];
        if (t->type != THING_MONSTER_SPAWN) continue;
        if (vec3_length(vec3_sub(t->pos, w->player.pos)) >= tune.zombie_spawn_distance) choices[n++] = i;
    }
    if (n == 0) return false;
    const LevelThing *t = &l->things[choices[rng_range(&w->rng, 0, n)]];
    monster_spawn(&w->monsters[0], t->pos, t->yaw);
    return true;
}

/* One zombie at a time (decided 2026-11-29: a test of one monster's mind):
 * when its body has been cleared away, another rises after
 * tune.zombie_return_time. */
static void tick_zombie(World *w, float dt)
{
    for (int i = 0; i < MONSTER_MAX; i++) {
        if (w->monsters[i].active) return;
    }
    w->zombie_clock -= dt;
    if (w->zombie_clock > 0.0f) return;
    w->zombie_clock = spawn_monster(w) ? tune.zombie_return_time : 0.25f;   /* none far enough: soon again */
}

void combat_tick(World *w, const Input *in, float dt)
{
    vitals_tick(&w->vitals, dt);
    shotgun_tick(&w->gun, dt);
    effects_tick(&w->effects, dt);
    w->volley_age += dt;
    w->protect_time = SDL_max(0.0f, w->protect_time - dt);
    if (w->dead) tick_death(w, dt);
    if (w->phase != PHASE_PLAYING) return;
    tick_shot(w, in);
    tick_monsters(w, dt);
    Player *p = &w->player;
    hurt_player(w, vitals_lava(&w->vitals, p->in_lava && !w->dead, dt));
    const Vec3 centre = pmove_centre(p->pos, p->crouched), half = pmove_half(p->crouched);
    for (int i = 0; i < PICKUP_MAX; i++) {
        Pickup *k = &w->pickups[i];
        pickup_tick(k, dt);
        if (!w->dead && pickup_touch(k, centre, half, &w->vitals)) world_emit(w, EVT_PICKUP, (int)k->type);
    }
    tick_zombie(w, dt);
}
