/* =============================================================================
 * game/explosion.c: a blast in the world (see explosion.h)
 *
 * THE RULES. Everything in reach takes damage falling off in a straight
 * line from 'damage' at the heart to none at 'radius', measured to the
 * nearest point of its box (a big brute is reached as soon as its edge is).
 * A wall between the blast and a thing shelters it: a level trace from the
 * heart to the thing's middle and to its top; either clear is enough. The
 * monsters take it through monster_hurt with a push away from the heart;
 * the player takes it (a share tune.blast_self_share of it from their own
 * blast, as in Quake) and is thrown (tune.blast_push: a rocket jump). A
 * barrel in reach is lit and goes off a moment later (tune.barrel_chain_delay,
 * longer the farther it was): a row of barrels goes off one by one.
 *
 * The blasts are the engine's (systems/hazards3d.h): its falloff, its
 * shelter test and its barrels' fuses; a rocket's blast is handed to it
 * (hazards3_blast), a barrel's starts in it. Each calls back here once
 * (blast_hits) for this game's part: the bodies hurt, what is seen and heard.
 *
 * WHAT IT LOOKS LIKE. Fireballs, smoke, debris that bounces on the floor
 * below, sparks and embers, a shock ring along that floor (the effects,
 * from fx_rng); a flash of light (hazards_flash); a screen shake by the
 * distance to the player; and EVT_EXPLOSION for the sound, its value the
 * distance in metres (the sound is quieter far away: game/sound_pick.c).
 *
 * 'pos' should be a little off any surface (a rocket's blast is set back
 * from the wall it struck): a heart inside a brush is sheltered from all.
 * ============================================================================= */
#include "game/explosion.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"
#include "game/combat.h"
#include "game/world.h"

/* A line of open air from the heart to 'to' (no brush in the way). */
static bool open_line(const Level *l, Vec3 from, Vec3 to)
{
    Trace3 t;
    level_trace(l, from, to, vec3(0, 0, 0), &t);
    return !t.start_solid && t.fraction >= 0.999f;
}

/* Hazards3World.open_line: nothing solid of the level between the two points. */
static bool line_open(void *user, Vec3 from, Vec3 to)
{
    const World *w = user;
    return open_line(&w->level, from, to);
}

/* The way from the heart to 'to', flat, length 1 (straight up close to the heart: any way will do). */
static Vec3 away(Vec3 from, Vec3 to)
{
    return vec3_normalise(vec3(to.x - from.x, 0.0f, to.z - from.z), vec3(0, 0, 1));
}

static void hurt_monsters(World *w, const Hazards3World *world, const Blast3 *b)
{
    for (int i = 0; i < MONSTER_MAX; i++) {
        Monster *m = &w->monsters[i];
        if (!monster_alive(m)) continue;
        Vec3 lo, hi;
        monster_box(m, &lo, &hi);
        const int amount = hazards3_damage_to_box(b, lo, hi);
        if (amount <= 0 || !hazards3_reaches(world, b->pos, lo, hi)) continue;
        if (monster_hurt(m, amount, away(b->pos, vec3_scale(vec3_add(lo, hi), 0.5f)), &w->rng)) {
            combat_monster_killed(w, m);
        } else {
            world_emit(w, EVT_MONSTER_PAIN, amount);
        }
    }
}

static void hurt_player(World *w, const Hazards3World *world, const Blast3 *b, BlastSource source)
{
    Player *p = &w->player;
    if (w->dead) return;
    const Vec3 pos = b->pos;
    const float damage = b->damage;
    const Vec3 c = pmove_centre(p->pos, p->crouched), h = pmove_half(p->crouched);
    const Vec3 lo = vec3_sub(c, h), hi = vec3_add(c, h);
    const float near = hazards3_falloff(hazards3_box_distance(pos, lo, hi), b->radius);
    if (near <= 0.0f || !hazards3_reaches(world, pos, lo, hi)) return;
    const float share = source == BLAST_PLAYER ? tune.blast_self_share : 1.0f;
    /* Thrown away from the heart and a little up, even when it does no harm. */
    const Vec3 dir = vec3_normalise(vec3_add(vec3_sub(c, pos), vec3(0, 0.5f, 0)), vec3(0, 1, 0));
    p->vel = vec3_add(p->vel, vec3_scale(dir, tune.blast_push * near));
    combat_hurt_player(w, (int)(damage * share * near + 0.5f));
}

/* The floor under the heart (EFFECT_NO_FLOOR when there is none within 30 m). */
static float floor_below(const Level *l, Vec3 pos)
{
    Trace3 t;
    level_trace(l, pos, vec3_add(pos, vec3(0, -30.0f, 0)), vec3(0, 0, 0), &t);
    return (!t.start_solid && t.fraction < 1.0f) ? t.end.y : EFFECT_NO_FLOOR;
}

/* A random way out, weighted upwards (a blast throws more up than down). */
static Vec3 up_dir(Rng *rng, float lift)
{
    const Vec3 v = vec3(rng_float_range(rng, -1, 1), rng_float_range(rng, -0.3f, 1.0f) + lift, rng_float_range(rng, -1, 1));
    return vec3_normalise(v, vec3(0, 1, 0));
}

static void blast_effects(World *w, Vec3 pos, float radius)
{
    Effects *e = &w->effects;
    Rng *rng = &w->fx_rng;
    const float k = radius / 6.0f;   /* the tuned sizes are for a blast of 6 m */
    const float floor_y = floor_below(&w->level, pos);
    Effect *heart = effects_spawn(e, EFFECT_FIREBALL, pos, vec3(0, 0.5f, 0), rng);
    heart->size *= 1.5f * k;
    for (int i = 0; i < tune.blast_fireballs; i++) {
        const Vec3 dir = up_dir(rng, 0.2f);
        const Vec3 at = vec3_add(pos, vec3_scale(dir, radius * 0.08f));
        Effect *f = effects_spawn(e, EFFECT_FIREBALL, at, vec3_scale(dir, tune.effect_speed[EFFECT_FIREBALL] * k * rng_float_range(rng, 0.3f, 1.0f)), rng);
        f->size *= k * rng_float_range(rng, 0.6f, 1.1f);
    }
    for (int i = 0; i < tune.blast_smoke; i++) {
        const Vec3 dir = up_dir(rng, 0.6f);
        Effect *s = effects_spawn(e, EFFECT_SMOKE, vec3_add(pos, vec3_scale(dir, radius * 0.1f)),
                                  vec3_scale(dir, tune.effect_speed[EFFECT_SMOKE] * k * rng_float_range(rng, 0.5f, 1.2f)), rng);
        s->size *= k * 0.9f;
        s->life *= rng_float_range(rng, 1.0f, 1.5f);
    }
    for (int i = 0; i < tune.blast_debris; i++) {
        Effect *d = effects_spawn(e, EFFECT_DEBRIS, pos, vec3_scale(up_dir(rng, 0.5f), tune.effect_speed[EFFECT_DEBRIS] * rng_float_range(rng, 0.4f, 1.0f)), rng);
        d->floor_y = floor_y;
    }
    effects_burst(e, EFFECT_SPARK, pos, vec3(0, 1, 0), tune.blast_sparks, rng);
    effects_burst(e, EFFECT_EMBER, pos, vec3(0, 1, 0), tune.blast_sparks / 2, rng);
    if (floor_y > EFFECT_NO_FLOOR && pos.y - floor_y < radius * 0.5f) {
        Effect *ring = effects_spawn(e, EFFECT_SHOCKWAVE, vec3(pos.x, floor_y + 0.04f, pos.z), vec3(0, 0, 0), rng);
        ring->size = radius * tune.blast_ring_reach;
    }
}

/* Hazards3World.damage: this game's part of a blast (called once a blast
 * by the engine, before it lights the barrels in reach): the effects and
 * the flash, the monsters and the player hurt, the shake and the sound. */
static void blast_hits(void *user, const Blast3 *b)
{
    World *w = user;
    const Hazards3World world = explosion_world(w);
    const BlastSource source = b->source < 0 ? BLAST_BARREL : (BlastSource)b->source;   /* a barrel's: -1 */
    blast_effects(w, b->pos, b->radius);
    hazards_flash(w, b->pos, b->radius);
    hurt_monsters(w, &world, b);
    hurt_player(w, &world, b, source);
    const float dist = vec3_length(vec3_sub(world_eye(w, 1.0f), b->pos));
    const float shake = tune.blast_shake * hazards3_falloff(dist, tune.blast_shake_range);
    if (shake > 0.0f) shake_add(&w->shake, shake, 1.0f);
    world_emit(w, EVT_EXPLOSION, (int)dist);
}

Hazards3World explosion_world(World *w)
{
    return (Hazards3World){ .user = w, .open_line = line_open, .damage = blast_hits };
}

void explosion_blast(World *w, Vec3 pos, float radius, float damage, BlastSource source)
{
    const Hazards3World world = explosion_world(w);
    hazards3_blast(&w->hazards.barrels, &world, pos, radius, damage, (int)source);   /* nothing for a radius of 0 */
}
