/* =============================================================================
 * game/projectile.c: what monsters throw and shoot (see projectile.h)
 *
 * Each tick a projectile falls (tune.projectile_gravity of its kind: the
 * acid arcs, a bolt flies straight), then the segment it moves along this
 * tick is traced through the brushes (a zero-size box: a point) and tested
 * against the player's box (the "slab" test below). Whichever it meets first
 * stops it. A projectile that meets nothing for tune.projectile_life seconds
 * is gone without a hit.
 * ============================================================================= */
#include "game/projectile.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"

bool projectile_launch(Projectile *pool, int count, ProjectileKind kind, Vec3 from, Vec3 vel)
{
    for (int i = 0; i < count; i++) {
        if (pool[i].active) continue;
        pool[i] = (Projectile){ .active = true, .kind = kind, .pos = from, .prev_pos = from, .vel = vel };
        return true;
    }
    return false;
}

/* One axis of the slab test: narrows [*t0, *t1], the share of the segment
 * (start s, move d) inside the box's slab lo..hi along this axis. False:
 * the segment misses the slab. */
static bool clip_slab(float s, float d, float lo, float hi, float *t0, float *t1)
{
    if (SDL_fabsf(d) < 1e-9f) return s >= lo && s <= hi;   /* moving along the slab: in it or never */
    float a = (lo - s) / d, b = (hi - s) / d;
    if (a > b) {
        const float swap = a;
        a = b;
        b = swap;
    }
    *t0 = SDL_max(*t0, a);
    *t1 = SDL_min(*t1, b);
    return *t0 <= *t1;
}

/* The share (0..1) of the segment from 's' moving by 'd' where it first
 * enters the box (centre c, half size h), or -1 if it misses. A segment
 * starting inside counts as entering at once. */
static float segment_box(Vec3 s, Vec3 d, Vec3 c, Vec3 h)
{
    float t0 = 0.0f, t1 = 1.0f;
    if (!clip_slab(s.x, d.x, c.x - h.x, c.x + h.x, &t0, &t1)) return -1.0f;
    if (!clip_slab(s.y, d.y, c.y - h.y, c.y + h.y, &t0, &t1)) return -1.0f;
    if (!clip_slab(s.z, d.z, c.z - h.z, c.z + h.z, &t0, &t1)) return -1.0f;
    return t0;
}

void projectile_tick(Projectile *p, const Level *l, Vec3 player_centre, Vec3 player_half, bool player_alive,
                     float dt, ProjectileHit *out)
{
    SDL_memset(out, 0, sizeof *out);
    const int k = (int)p->kind;
    p->prev_pos = p->pos;
    p->age += dt;
    p->vel.y -= tune.projectile_gravity[k] * dt;
    const Vec3 move = vec3_scale(p->vel, dt);
    Trace3 t;
    level_trace(l, p->pos, vec3_add(p->pos, move), vec3(0, 0, 0), &t);
    const float wall = t.all_solid ? 0.0f : t.fraction;
    const float body = player_alive ? segment_box(p->pos, move, player_centre, player_half) : -1.0f;
    if (body >= 0.0f && body <= wall) {
        out->hit = true;
        out->hit_player = true;
        out->damage = tune.projectile_damage[k];
        out->at = vec3_add(p->pos, vec3_scale(move, body));
        out->normal = vec3(0, 1, 0);
    } else if (wall < 1.0f) {
        out->hit = true;
        out->at = t.all_solid ? p->pos : t.end;
        out->normal = t.all_solid ? vec3(0, 1, 0) : t.normal;
    }
    if (out->hit) {
        p->pos = out->at;
        p->active = false;
        return;
    }
    p->pos = vec3_add(p->pos, move);
    if (p->age >= tune.projectile_life) p->active = false;
}
