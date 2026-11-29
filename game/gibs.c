/* =============================================================================
 * game/gibs.c: flying body parts and drops (see gibs.h)
 *
 * A burst: the parts start where they sit in the body (the head at the top
 * of its box, the limbs round the middle, chunks anywhere inside), each
 * thrown along the blow (tune.gib_push), out in a random direction
 * (tune.gib_speed) and up (tune.gib_up), turning about a random axis
 * (tune.gib_spin). Every tick each falls (tune.gravity), and its little box
 * is traced from where it is to where it would be. On a strike the speed
 * into the surface is turned back (times tune.gib_bounce) and the rest is
 * scraped down (tune.gib_friction); on a floor (a surface facing up) and
 * slower than tune.gib_rest_speed it rests, laid flat. The first hard
 * strike leaves a splat; a drop splats and is gone.
 * ============================================================================= */
#include "game/gibs.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"

/* The method's numbers (not design): */
static const float FLOOR_UP = 0.7f;        /* a surface whose normal's y is above this is a floor */
static const float SPLAT_SPEED = 2.0f;     /* a strike faster than this, m/s, leaves a splat */

void gibs_clear(Gibs *g)
{
    SDL_memset(g, 0, sizeof *g);
}

SplatKind gibs_splat_kind(MonsterKind kind)
{
    switch (kind) {
    case MONSTER_STALKER:
    case MONSTER_SPITTER: return SPLAT_ACID;
    case MONSTER_DRONE: return SPLAT_OIL;
    case MONSTER_ZOMBIE:
    case MONSTER_BRUTE:
    case MONSTER_KIND_COUNT:
    default: return SPLAT_BLOOD;
    }
}

/* A random direction of length 1 (picked inside a ball, then made length 1). */
static Vec3 random_dir(Rng *rng)
{
    for (int tries = 0; tries < 8; tries++) {
        const Vec3 v = vec3(rng_float_range(rng, -1, 1), rng_float_range(rng, -1, 1), rng_float_range(rng, -1, 1));
        const float len = vec3_length(v);
        if (len > 0.05f && len <= 1.0f) return vec3_scale(v, 1.0f / len);
    }
    return vec3(0, 1, 0);
}

/* The next place in the ring, filled in as a new part of 'kind'. */
static Gib *add(Gibs *g, MonsterKind kind, GibPart part, Vec3 pos, float size, Rng *rng)
{
    Gib *p = &g->items[g->next];   /* the oldest place: reused if still in use */
    g->next = (g->next + 1) % GIB_MAX;
    SDL_memset(p, 0, sizeof *p);
    p->active = true;
    p->kind = kind;
    p->part = part;
    p->pos = p->prev_pos = pos;
    p->size = size;
    p->angle = p->prev_angle = vec3(rng_float_range(rng, -3.1f, 3.1f), rng_float_range(rng, -3.1f, 3.1f), 0.0f);
    p->life = (part == GIB_DROP ? tune.gib_drop_life : tune.gib_life) * rng_float_range(rng, 0.8f, 1.2f);
    return p;
}

/* Throws a part: along the push, out and up, turning. */
static void throw_part(Gib *p, Vec3 push, float strength, Rng *rng)
{
    const Vec3 out = vec3_scale(random_dir(rng), tune.gib_speed * rng_float_range(rng, 0.3f, 1.0f));
    const Vec3 along = vec3_scale(push, tune.gib_push * strength * rng_float_range(rng, 0.5f, 1.0f));
    p->vel = vec3_add(vec3_add(out, along), vec3(0.0f, tune.gib_up * rng_float_range(rng, 0.5f, 1.2f), 0.0f));
    p->spin = vec3_scale(random_dir(rng), tune.gib_spin * rng_float_range(rng, 0.4f, 1.0f));
}

int gibs_burst(Gibs *g, const Monster *m, Vec3 push, Rng *rng)
{
    Vec3 lo, hi;
    monster_box(m, &lo, &hi);
    const Vec3 c = vec3_scale(vec3_add(lo, hi), 0.5f), h = vec3_scale(vec3_sub(hi, lo), 0.5f);
    const float scale = h.y / 0.9f;   /* the zombie's half height is 0.9 m: the parts sized to the kind */
    /* Where each piece sits in the box: a share of the half sizes from the middle (x, y). */
    static const struct { GibPart part; float x, y, size; } BODY[] = {
        { GIB_HEAD, 0.0f, 0.8f, 0.11f },
        { GIB_TORSO, 0.0f, 0.3f, 0.16f },
        { GIB_LIMB, -0.8f, 0.3f, 0.07f }, { GIB_LIMB, 0.8f, 0.3f, 0.07f },     /* the arms */
        { GIB_LIMB, -0.4f, -0.5f, 0.08f }, { GIB_LIMB, 0.4f, -0.5f, 0.08f },   /* the legs */
    };
    int made = 0;
    for (size_t i = 0; i < sizeof BODY / sizeof BODY[0]; i++) {
        const Vec3 at = vec3_add(c, vec3(BODY[i].x * h.x, BODY[i].y * h.y, 0.0f));
        Gib *p = add(g, m->kind, BODY[i].part, at, BODY[i].size * scale, rng);
        throw_part(p, push, 1.0f, rng);
        made++;
    }
    for (int i = 0; i < tune.gib_chunks; i++) {
        const Vec3 at = vec3_add(c, vec3(rng_float_range(rng, -h.x, h.x), rng_float_range(rng, -0.6f, 0.6f) * h.y,
                                         rng_float_range(rng, -h.z, h.z)));
        Gib *p = add(g, m->kind, GIB_CHUNK, at, rng_float_range(rng, 0.03f, 0.06f) * scale, rng);
        throw_part(p, push, 1.3f, rng);
        made++;
    }
    gibs_spray(g, m->kind, c, push, tune.gib_drops, rng);
    return made + tune.gib_drops;
}

void gibs_spray(Gibs *g, MonsterKind kind, Vec3 pos, Vec3 dir, int count, Rng *rng)
{
    for (int i = 0; i < count; i++) {
        Gib *p = add(g, kind, GIB_DROP, pos, rng_float_range(rng, 0.015f, 0.03f), rng);
        const Vec3 way = vec3_normalise(vec3_add(dir, vec3_scale(random_dir(rng), 0.7f)), vec3(0, 1, 0));
        p->vel = vec3_add(vec3_scale(way, tune.gore_drop_speed * rng_float_range(rng, 0.4f, 1.0f)), vec3(0, 1.0f, 0));
    }
}

/* Laid flat on the floor: each turn about the level axes to the nearest quarter. */
static float quarter(float a)
{
    const float q = SDL_PI_F * 0.5f;
    return SDL_roundf(a / q) * q;
}

/* One strike on a surface ('half': the part's box, its middle that far off
 * it): a splat (the first hard one), the bounce and the scrape, and rest on
 * a floor when slow. False: the part is gone (a drop). */
static bool strike(Gib *p, Vec3 n, float half, Decals *decals, Rng *rng)
{
    const float into = vec3_dot(p->vel, n);
    const float speed = vec3_length(p->vel);
    if (p->part == GIB_DROP || (!p->splatted && speed > SPLAT_SPEED)) {
        const float size = p->part == GIB_DROP ? tune.decal_drop_size : tune.decal_size * 0.5f;
        decals_add(decals, gibs_splat_kind(p->kind), vec3_sub(p->pos, vec3_scale(n, half)), n, size, rng);
        p->splatted = true;
    }
    if (p->part == GIB_DROP) return false;
    if (into < 0.0f) p->vel = vec3_sub(p->vel, vec3_scale(n, (1.0f + tune.gib_bounce) * into));
    p->vel = vec3_scale(p->vel, tune.gib_friction);
    p->spin = vec3_scale(p->spin, tune.gib_friction);
    if (n.y > FLOOR_UP && vec3_length(p->vel) < tune.gib_rest_speed) {
        p->resting = true;
        p->vel = vec3(0, 0, 0);
        p->angle = p->prev_angle = vec3(quarter(p->angle.x), p->angle.y, quarter(p->angle.z));
    }
    return true;
}

void gibs_tick(Gibs *g, Decals *decals, const Level *l, Rng *rng, float dt)
{
    for (int i = 0; i < GIB_MAX; i++) {
        Gib *p = &g->items[i];
        if (!p->active) continue;
        p->prev_pos = p->pos;
        p->prev_angle = p->angle;
        p->age += dt;
        if (p->age >= p->life) {
            p->active = false;
            continue;
        }
        if (p->resting) continue;
        p->vel.y -= tune.gravity * dt;
        const float half = SDL_min(p->size, tune.gib_trace_half);
        Trace3 t;
        level_trace(l, p->pos, vec3_add(p->pos, vec3_scale(p->vel, dt)), vec3(half, half, half), &t);
        if (t.all_solid) {   /* started inside a wall: it stays where it is */
            p->resting = true;
            continue;
        }
        p->pos = t.end;
        p->angle = vec3_add(p->angle, vec3_scale(p->spin, dt));
        if (t.fraction < 1.0f && !strike(p, t.normal, half, decals, rng)) p->active = false;
    }
}

int gibs_count(const Gibs *g)
{
    int n = 0;
    for (int i = 0; i < GIB_MAX; i++) n += g->items[i].active ? 1 : 0;
    return n;
}
