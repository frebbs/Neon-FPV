/* =============================================================================
 * game/gore.c: hits and deaths turned into blood, splats and parts (see gore.h)
 *
 * Every tick, for each monster:
 *   - a new hit (Monster.hit_new): drops thrown along the push (more for a
 *     bigger hit, tune.gore_damage_per_drop each, at most tune.gore_drops_max),
 *     and a splat on the wall behind it if one is within tune.gore_wall_reach
 *     (where the pellets went on through);
 *   - burst (Monster.gibbed): its parts fly (game/gibs.c), a big splat under
 *     it, a burst of the effects, a small shake, EVT_GIB_BURST;
 *   - a drone going down: sparks and smoke trail it; on the floor it breaks
 *     apart (a burst of its parts);
 *   - any other body: at the moment its fall lands (tune.death_land_share of
 *     tune.zombie_dying_time, the same moment the drawing has it strike the
 *     floor) a splat under it and EVT_BODY_THUD; a brute's shakes the view.
 * Each death is handled once (Monster.gore_done).
 * ============================================================================= */
#include "game/gore.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"
#include "game/combat.h"   /* world_emit */
#include "game/world.h"

/* The method's numbers (not design): */
static const float FLOOR_UP = 0.7f;      /* a surface whose normal's y is above this is a floor */
static const float FLOOR_REACH = 4.0f;   /* a splat under a body: the floor is looked for this far down, metres */
static const float DEV_AHEAD = 4.0f;     /* NEON_FPV_KILLCAM: the monster stands this far ahead, metres */
static const float DEV_LEAD = 0.8f;      /* ... and appears this many seconds before the blow */
static const float DEV_WATCH = 4.0f;     /* ... and the player watches it die for this many seconds */
static const int DEV_HEALTH = 1000000;   /* ... and nothing else kills it before the blow */

void gore_clear(World *w)
{
    gibs_clear(&w->gibs);
    decals_clear(&w->decals);
}

static Vec3 box_middle(const Monster *m)
{
    Vec3 lo, hi;
    monster_box(m, &lo, &hi);
    return vec3_scale(vec3_add(lo, hi), 0.5f);
}

/* A splat on the floor under 'from' (if there is one within FLOOR_REACH). */
static void floor_splat(World *w, Vec3 from, SplatKind kind, float size)
{
    Trace3 t;
    level_trace(&w->level, from, vec3_add(from, vec3(0.0f, -FLOOR_REACH, 0.0f)), vec3(0, 0, 0), &t);
    if (t.fraction < 1.0f && !t.start_solid) decals_add(&w->decals, kind, t.end, t.normal, size, &w->fx_rng);
}

/* A splat on a wall behind a hit monster, along the push. */
static void wall_splat(World *w, Vec3 from, Vec3 dir, SplatKind kind, float size)
{
    Trace3 t;
    level_trace(&w->level, from, vec3_add(from, vec3_scale(dir, tune.gore_wall_reach)), vec3(0, 0, 0), &t);
    if (t.fraction < 1.0f && !t.start_solid && SDL_fabsf(t.normal.y) < FLOOR_UP && t.hit < LEVEL_DOOR_HIT) {   /* not on a door: it moves */
        decals_add(&w->decals, kind, t.end, t.normal, size, &w->fx_rng);
    }
}

/* A body bursts: its parts, a big splat, the effects, a shake, the sound. */
static void burst(World *w, Monster *m)
{
    const Vec3 c = box_middle(m);
    const bool machine = m->kind == MONSTER_DRONE;
    m->gibbed = true;
    m->gore_done = true;
    gibs_burst(&w->gibs, m, m->death_dir, &w->fx_rng);
    floor_splat(w, c, gibs_splat_kind(m->kind), tune.decal_size * 1.2f);
    effects_burst(&w->effects, machine ? EFFECT_SPARK : EFFECT_BLOOD, c, vec3(0, 1, 0), machine ? 20 : 8, &w->fx_rng);
    if (machine) effects_burst(&w->effects, EFFECT_PUFF, c, vec3(0, 1, 0), 6, &w->fx_rng);
    shake_add(&w->shake, tune.gib_shake, 1.0f);
    world_emit(w, EVT_GIB_BURST, (int)m->kind);
}

/* A new hit: drops along the push, a splat on the wall behind. */
static void hit(World *w, Monster *m)
{
    m->hit_new = false;
    const Vec3 c = vec3_add(box_middle(m), vec3(0.0f, 0.15f, 0.0f));
    const int drops = SDL_min(tune.gore_drops_max, 1 + m->hit_damage / SDL_max(1, tune.gore_damage_per_drop));
    gibs_spray(&w->gibs, m->kind, c, vec3_add(m->hit_dir, vec3(0.0f, 0.3f, 0.0f)), drops, &w->fx_rng);
    const float size = tune.decal_hit_size * SDL_min(2.0f, 0.5f + (float)m->hit_damage / 40.0f);
    wall_splat(w, c, m->hit_dir, gibs_splat_kind(m->kind), size);
}

/* A dying drone: sparks and smoke as it falls; on the floor (or dead) it breaks apart. */
static void drone_down(World *w, Monster *m)
{
    if (m->body.on_ground || m->state == MONSTER_DEAD) {
        burst(w, m);
        return;
    }
    const Vec3 c = box_middle(m);
    if (rng_float01(&w->fx_rng) < tune.drone_trail_chance) effects_burst(&w->effects, EFFECT_SPARK, c, vec3(0, 1, 0), 1, &w->fx_rng);
    if (rng_float01(&w->fx_rng) < tune.drone_trail_chance) effects_burst(&w->effects, EFFECT_PUFF, c, vec3(0, 1, 0), 1, &w->fx_rng);
}

static void gore_monster(World *w, Monster *m)
{
    if (!m->active) return;
    if (m->hit_new) hit(w, m);
    if (monster_alive(m) || m->gore_done) return;
    if (m->gibbed) {
        burst(w, m);
        return;
    }
    if (m->kind == MONSTER_DRONE) {
        drone_down(w, m);
        return;
    }
    const bool landed = m->state == MONSTER_DEAD ||
                        (m->state_time >= tune.death_land_share * tune.zombie_dying_time && m->body.on_ground);
    if (!landed) return;
    m->gore_done = true;
    floor_splat(w, box_middle(m), gibs_splat_kind(m->kind), tune.decal_size);
    if (m->kind == MONSTER_BRUTE) shake_add(&w->shake, tune.brute_thud_shake, 1.0f);
    world_emit(w, EVT_BODY_THUD, (int)m->kind);
}

/* ---- NEON_FPV_KILLCAM (Debug) -------------------------------------------------- */

/* The living monster nearest the player, or NULL. */
static Monster *nearest(World *w)
{
    Monster *best = NULL;
    float best_d = 1e9f;
    for (int i = 0; i < MONSTER_MAX; i++) {
        Monster *m = &w->monsters[i];
        if (!monster_alive(m)) continue;
        const float d = vec3_length(vec3_sub(m->body.pos, w->player.pos));
        if (d < best_d) {
            best = m;
            best_d = d;
        }
    }
    return best;
}

/* After the blow: the player held still, looking at the monster's place. */
static void dev_watch(World *w)
{
    GoreDev *g = &w->gore_dev;
    if (w->time > g->watch_until) return;
    Player *p = &w->player;
    p->pos = p->prev_pos = g->hold;
    p->vel = vec3(0, 0, 0);
    const Vec3 to = vec3_sub(g->watch, vec3_add(g->hold, vec3(0.0f, p->eye, 0.0f)));
    p->yaw = p->prev_yaw = SDL_atan2f(to.x, to.z);
    p->pitch = p->prev_pitch = SDL_atan2f(-to.y, SDL_sqrtf(to.x * to.x + to.z * to.z));
}

static void dev_kill(World *w)
{
    GoreDev *g = &w->gore_dev;
    if (g->struck) dev_watch(w);
    if (g->at <= 0.0f || g->struck) return;
    const Player *p = &w->player;
    if (!g->spawned && g->kind >= 0 && w->time >= g->at - DEV_LEAD) {
        g->spawned = true;
        for (int i = 0; i < MONSTER_MAX; i++) {
            if (w->monsters[i].active) continue;
            const Vec3 fwd = vec3(SDL_sinf(p->yaw), 0.0f, SDL_cosf(p->yaw));
            monster_spawn(&w->monsters[i], (MonsterKind)g->kind, vec3_add(p->pos, vec3_scale(fwd, DEV_AHEAD)), p->yaw + SDL_PI_F);
            w->monsters[i].health = DEV_HEALTH;   /* the bot's shots must not kill it before the blow */
            g->target = i;
            break;
        }
    }
    if (w->time < g->at) return;
    g->struck = true;
    Monster *m = (g->target >= 0 && monster_alive(&w->monsters[g->target])) ? &w->monsters[g->target] : nearest(w);
    if (m == NULL) return;
    w->cheated = true;
    m->health = SDL_min(m->health, g->damage);   /* the blow always kills: a small one to see a fall */
    const Vec3 dir = vec3_normalise(vec3(m->body.pos.x - p->pos.x, 0.0f, m->body.pos.z - p->pos.z), vec3(0, 0, 1));
    monster_hurt(m, g->damage, dir, &w->rng);
    g->hold = p->pos;
    g->watch = vec3_add(m->body.pos, vec3(0.0f, 0.4f, 0.0f));
    g->watch_until = w->time + DEV_WATCH;
}

void gore_tick(World *w, float dt)
{
    dev_kill(w);
    for (int i = 0; i < MONSTER_MAX; i++) gore_monster(w, &w->monsters[i]);
    gibs_tick(&w->gibs, &w->decals, &w->level, &w->fx_rng, dt);
    decals_tick(&w->decals, dt);
}

void fpv_gore_dev_scene(World *w, int after)
{
    const char *want = SDL_getenv("NEON_FPV_KILLCAM");   /* borrowed: owned by the environment */
    if (after == 0 || want == NULL) return;
    static const char *const KINDS[] = { "zombie", "stalker", "spitter", "brute", "drone" };
    char kind[16] = { 0 };
    float at = 0.0f;
    int damage = 0;
    const int got = SDL_sscanf(want, "%f,%d,%15s", &at, &damage, kind);
    if (got < 2) {
        SDL_Log("NEON_FPV_KILLCAM=%s: want at,damage[,kind]", want);
        return;
    }
    w->gore_dev = (GoreDev){ .at = at, .damage = damage, .kind = -1, .target = -1 };
    for (int k = 0; k < (int)(sizeof KINDS / sizeof KINDS[0]); k++) {
        if (SDL_strcmp(kind, KINDS[k]) == 0) w->gore_dev.kind = k;
    }
}
