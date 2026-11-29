/* =============================================================================
 * game/projectile.c: what monsters throw and shoot (see projectile.h)
 * ============================================================================= */
#include "game/projectile.h"

#include <SDL3/SDL.h>

bool projectile_launch(Projectile *pool, int count, ProjectileKind kind, Vec3 from, Vec3 vel)
{
    for (int i = 0; i < count; i++) {
        if (pool[i].active) continue;
        pool[i] = (Projectile){ .active = true, .kind = kind, .pos = from, .prev_pos = from, .vel = vel };
        return true;
    }
    return false;
}

void projectile_tick(Projectile *p, const Level *l, Vec3 player_centre, Vec3 player_half, bool player_alive,
                     float dt, ProjectileHit *out)
{
    /* STUB (skeleton): moves straight, hits nothing. */
    (void)l; (void)player_centre; (void)player_half; (void)player_alive;
    SDL_memset(out, 0, sizeof *out);
    p->prev_pos = p->pos;
    p->pos = vec3_add(p->pos, vec3_scale(p->vel, dt));
    p->age += dt;
    if (p->age > 5.0f) p->active = false;
}
