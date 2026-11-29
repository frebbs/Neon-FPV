/* =============================================================================
 * game/barrel.c: explosive barrels, fires and blast flashes (see barrel.h)
 *
 * A barrel is an upright box tune.barrel_half_width wide either side and
 * tune.barrel_height tall, standing on its spot: what pellets and blasts
 * measure, and what the player and the monsters are pushed out of. It is
 * not in the level's brushes (a level is built once; barrels go away), so
 * the level's traces do not see it: the pellets ask barrel_trace, and the
 * bodies are pushed out here each tick.
 *
 * The fires find their vents themselves: a grid of spots over the top of
 * every lava brush, keeping only those with open air above them (a lava
 * brush may run under the ground round its fissure), then a few of those,
 * evenly spread.
 * ============================================================================= */
#include "game/barrel.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"
#include "physics/collide3d.h"   /* Ray3, Aabb3, ray3_aabb */
#include "game/explosion.h"
#include "game/world.h"

/* The square of a length (no square root: enough to compare distances). */
static float dist_sq(Vec3 v)
{
    return vec3_dot(v, v);
}

/* ---- Starting ------------------------------------------------------------------ */

/* Adds a fire at 'pos' (nothing when the pool is full). */
static void add_fire(Hazards *h, FireKind kind, Vec3 pos, float phase)
{
    for (int i = 0; i < FIRE_MAX; i++) {
        FireSpot *f = &h->fires[i];
        if (f->active) continue;
        *f = (FireSpot){ .active = true, .kind = kind, .pos = pos, .flame_clock = phase, .smoke_clock = phase * 3.0f };
        return;
    }
}

/* A few vents on the top of lava brush 'b': spots on a grid over its top
 * with open air above, then tune.lava_vents of them spread evenly. */
static void add_lava_vents(Hazards *h, const Level *l, const Brush3 *b)
{
    enum { CANDIDATES = 64 };
    Vec3 spots[CANDIDATES];   /* a small array on the stack: no allocation */
    int n = 0;
    const float step = 2.5f;
    const int across_x = (int)((b->maxs.x - b->mins.x) / step), across_z = (int)((b->maxs.z - b->mins.z) / step);
    for (int i = 0; i < across_x && n < CANDIDATES; i++) {
        for (int k = 0; k < across_z && n < CANDIDATES; k++) {
            const Vec3 p = vec3(b->mins.x + step * ((float)i + 0.5f), b->maxs.y + 0.05f, b->mins.z + step * ((float)k + 0.5f));
            Trace3 t;
            level_trace(l, p, vec3_add(p, vec3(0, 2.5f, 0)), vec3(0, 0, 0), &t);
            if (!t.start_solid && t.fraction >= 1.0f) spots[n++] = p;
        }
    }
    if (n <= 0) return;   /* a lava brush covered all over: no vents */
    const int want = SDL_min(tune.lava_vents, n);
    for (int k = 0; k < want; k++) {
        /* The k-th of 'want' evenly through the list (the middle of each share). */
        const int at = SDL_clamp((int)(((float)k + 0.5f) * (float)n / (float)want), 0, n - 1);
        add_fire(h, FIRE_LAVA, spots[at], 0.07f * (float)k);
    }
}

void hazards_start(World *w)
{
    Hazards *h = &w->hazards;
    SDL_memset(h, 0, sizeof *h);   /* sizeof *h: the whole Hazards, not the pointer */
    const Level *l = &w->level;
    int barrels = 0;
    for (int i = 0; i < l->thing_count; i++) {
        const LevelThing *t = &l->things[i];
        if (t->type == THING_BARREL && barrels < BARREL_MAX) {
            h->barrels[barrels++] = (Barrel){ .active = true, .pos = t->pos, .health = tune.barrel_health };
        } else if (t->type == THING_FIRE) {
            add_fire(h, FIRE_BRAZIER, vec3_add(t->pos, vec3(0, tune.brazier_height, 0)), 0.0f);
        }
    }
    for (int i = 0; i < l->brush_count; i++) {
        if (material_def(l->brushes[i].material)->lava) add_lava_vents(h, l, &l->brushes[i]);
    }
}

/* ---- Barrels --------------------------------------------------------------------- */

Vec3 barrel_centre(const Barrel *b)
{
    return vec3_add(b->pos, vec3(0, tune.barrel_height * 0.5f, 0));
}

static Aabb3 barrel_box(const Barrel *b)
{
    const float hw = tune.barrel_half_width;
    return (Aabb3){ .min = vec3(b->pos.x - hw, b->pos.y, b->pos.z - hw),
                    .max = vec3(b->pos.x + hw, b->pos.y + tune.barrel_height, b->pos.z + hw) };
}

int barrel_trace(const World *w, Vec3 a, Vec3 b, float *t, Vec3 *normal)
{
    const Vec3 along = vec3_sub(b, a);
    const float len = vec3_length(along);
    if (len <= 1e-5f) return -1;
    const Ray3 ray = { .origin = a, .dir = vec3_scale(along, 1.0f / len) };   /* dir of length 1: hit.t is a distance */
    int best = -1;
    float best_t = len;
    for (int i = 0; i < BARREL_MAX; i++) {
        const Barrel *br = &w->hazards.barrels[i];
        Hit3 hit;
        if (br->active && ray3_aabb(ray, barrel_box(br), &hit) && hit.t >= 0.0f && hit.t < best_t) {
            best = i;
            best_t = hit.t;
            if (normal != NULL) *normal = hit.normal;
        }
    }
    if (best >= 0 && t != NULL) *t = best_t / len;
    return best;
}

void barrel_ignite(World *w, int index, float seconds)
{
    if (index < 0 || index >= BARREL_MAX) return;
    Barrel *b = &w->hazards.barrels[index];
    if (!b->active) return;
    seconds = SDL_max(seconds, 0.001f);   /* never 0: 0 means "not lit" */
    if (b->fuse <= 0.0f || seconds < b->fuse) b->fuse = seconds;
}

void barrel_hurt(World *w, int index, int amount)
{
    if (index < 0 || index >= BARREL_MAX || amount <= 0) return;
    Barrel *b = &w->hazards.barrels[index];
    if (!b->active) return;
    b->health -= amount;
    b->hurt_flash = 1.0f;
    if (b->health <= 0) barrel_ignite(w, index, tune.barrel_shot_fuse);
}

void hazards_take_volley(World *w, Volley *v)
{
    int damage[BARREL_MAX] = { 0 };
    for (int i = 0; i < v->count; i++) {
        Pellet *p = &v->pellets[i];
        float t = 1.0f;
        Vec3 n = vec3(0, 1, 0);
        const int hit = barrel_trace(w, p->start, p->end, &t, &n);
        if (hit >= 0) {
            damage[hit] += tune.shotgun_pellet_damage;
            p->end = vec3_lerp(p->start, p->end, t);
            p->normal = n;
            p->target = -1;
            p->hit_level = false;
            effects_burst(&w->effects, EFFECT_SPARK, p->end, n, 4, &w->fx_rng);
            effects_spawn(&w->effects, EFFECT_GLINT, vec3_add(p->end, vec3_scale(n, 0.03f)), vec3(0, 0, 0), &w->fx_rng);
        } else if (p->hit_level) {
            /* A wall: an instant's white star, and more dust than the puff alone. */
            effects_spawn(&w->effects, EFFECT_GLINT, vec3_add(p->end, vec3_scale(p->normal, 0.03f)), vec3(0, 0, 0), &w->fx_rng);
            effects_burst(&w->effects, EFFECT_PUFF, p->end, p->normal, 1, &w->fx_rng);
        }
    }
    for (int b = 0; b < BARREL_MAX; b++) barrel_hurt(w, b, damage[b]);
}

/* Pushes 'body' sideways out of barrel 'b' (the shorter way out), never into a wall. */
static void push_out(Player *body, const Barrel *b, const Level *l)
{
    const Vec3 half = pmove_half(body->crouched);
    if (body->pos.y >= b->pos.y + tune.barrel_height || body->pos.y + half.y * 2.0f <= b->pos.y) return;   /* above or below */
    const float hw = tune.barrel_half_width;
    const float dx = body->pos.x - b->pos.x, dz = body->pos.z - b->pos.z;
    const float ox = half.x + hw - SDL_fabsf(dx), oz = half.z + hw - SDL_fabsf(dz);
    if (ox <= 0.0f || oz <= 0.0f) return;
    Vec3 push;
    if (ox <= oz) {
        push = vec3((dx >= 0.0f ? 1.0f : -1.0f) * (ox + BRUSH3_TRACE_EPSILON), 0, 0);
        if (body->vel.x * push.x < 0.0f) body->vel.x = 0.0f;   /* no more speed into it */
    } else {
        push = vec3(0, 0, (dz >= 0.0f ? 1.0f : -1.0f) * (oz + BRUSH3_TRACE_EPSILON));
        if (body->vel.z * push.z < 0.0f) body->vel.z = 0.0f;
    }
    const Vec3 c = pmove_centre(body->pos, body->crouched);
    Trace3 t;
    level_trace(l, c, vec3_add(c, push), half, &t);
    if (!t.all_solid && t.fraction > 0.0f) body->pos = vec3_sub(t.end, vec3(0.0f, half.y, 0.0f));
}

/* ---- Fires ------------------------------------------------------------------------- */

static void tick_fire(World *w, FireSpot *f, float dt)
{
    Rng *rng = &w->fx_rng;
    const bool lava = f->kind == FIRE_LAVA;
    const float spread = lava ? 0.6f : 0.22f;
    f->flame_clock -= dt;
    while (f->flame_clock <= 0.0f) {
        f->flame_clock += tune.fire_flame_interval * (lava ? 1.6f : 1.0f);
        const Vec3 at = vec3_add(f->pos, vec3(rng_float_range(rng, -spread, spread), 0, rng_float_range(rng, -spread, spread)));
        const Vec3 vel = vec3(rng_float_range(rng, -0.3f, 0.3f), rng_float_range(rng, 0.9f, 2.0f), rng_float_range(rng, -0.3f, 0.3f));
        Effect *e = effects_spawn(&w->effects, EFFECT_FLAME, at, vel, rng);
        if (lava) e->size *= 1.8f;
    }
    f->smoke_clock -= dt;
    while (f->smoke_clock <= 0.0f) {
        f->smoke_clock += tune.fire_smoke_interval * (lava ? 0.8f : 1.0f);
        const Vec3 at = vec3_add(f->pos, vec3(rng_float_range(rng, -spread, spread), 0.8f, rng_float_range(rng, -spread, spread)));
        Effect *s = effects_spawn(&w->effects, EFFECT_SMOKE, at, vec3(rng_float_range(rng, -0.2f, 0.2f), 1.2f, rng_float_range(rng, -0.2f, 0.2f)), rng);
        s->size *= lava ? 0.45f : 0.3f;   /* a fire's smoke: thin wisps, not a blast's clouds */
        if (lava && rng_float01(rng) < 0.3f) effects_burst(&w->effects, EFFECT_EMBER, f->pos, vec3(0, 1, 0), 2, rng);
    }
}

/* ---- The tick ------------------------------------------------------------------------ */

void hazards_flash(World *w, Vec3 pos, float radius)
{
    Hazards *h = &w->hazards;
    h->flashes[h->next_flash] = (BlastFlash){ .active = true, .pos = pos, .radius = radius, .age = 0.0f };
    h->next_flash = (h->next_flash + 1) % FLASH_MAX;
}

void hazards_tick(World *w, float dt)
{
    Hazards *h = &w->hazards;
    for (int i = 0; i < FLASH_MAX; i++) {
        BlastFlash *f = &h->flashes[i];
        f->age += dt;
        if (f->age >= tune.blast_light_time) f->active = false;
    }
    for (int i = 0; i < BARREL_MAX; i++) {
        Barrel *b = &h->barrels[i];
        if (!b->active) continue;
        b->hurt_flash = SDL_max(0.0f, b->hurt_flash - dt * 4.0f);
        if (b->fuse > 0.0f) {
            b->fuse -= dt;
            if (b->fuse <= 0.0f) {
                b->active = false;   /* first: its own blast must not find it standing */
                explosion_blast(w, barrel_centre(b), tune.barrel_blast_radius, tune.barrel_blast_damage, BLAST_BARREL);
                continue;
            }
        }
        if (!w->dead && !w->player.noclip) push_out(&w->player, b, &w->level);
        for (int m = 0; m < MONSTER_MAX; m++) {
            Monster *mo = &w->monsters[m];
            if (monster_alive(mo) && mo->kind != MONSTER_DRONE) push_out(&mo->body, b, &w->level);
        }
    }
    const float range2 = tune.fire_active_range * tune.fire_active_range;
    for (int i = 0; i < FIRE_MAX; i++) {
        FireSpot *f = &h->fires[i];
        /* Far from the player nothing is seen: no flames are made there. */
        if (f->active && dist_sq(vec3_sub(f->pos, w->player.pos)) <= range2) tick_fire(w, f, dt);
    }
}
