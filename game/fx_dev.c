/* =============================================================================
 * game/fx_dev.c: a Debug build's look at the blasts (see barrel.h: fx_dev_tick)
 *
 * NEON_SCENE=play NEON_FPV_FX=1: every FX_PERIOD seconds a row of four
 * barrels is stood on the floor ahead of where the player stands (a
 * little to the right, from 8 to 12 metres out, beyond the blasts' reach)
 * and a brazier to the left; the nearest barrel's fuse is lit, so it goes
 * off FX_FUSE seconds later and the others follow it, one by one. The
 * snapshot frames (NEON_SNAP_AT) can be timed on that: blasts at 1.5 s,
 * then every 4 s. NEON_FPV_FX=lava first puts the player on the outpost's
 * dust south of the lava fissure, looking north over it at its fires.
 *
 * This is a tool for looking, not a rule: it reads the environment, so it
 * is only built into Debug builds (NDEBUG unset); a Release build has an
 * empty function.
 * ============================================================================= */
#include "game/barrel.h"

#include <SDL3/SDL.h>
#include "core/config.h"   /* GAME_TICK_DT */
#include "core/tuning.h"
#include "render3d/depth3d.h"   /* depth3_camera_axes */
#include "game/world.h"

#ifndef NDEBUG
enum { FX_ROW = 4 };
static const float FX_PERIOD = 4.0f, FX_FUSE = 1.5f;

/* The floor under 'p' (searched from 2 m above it down to 6 m below). */
static Vec3 on_floor(const Level *l, Vec3 p)
{
    Trace3 t;
    const Vec3 from = vec3_add(p, vec3(0, 2.0f, 0));
    level_trace(l, from, vec3_add(p, vec3(0, -6.0f, 0)), vec3(0, 0, 0), &t);
    return t.fraction < 1.0f ? t.end : p;
}

void fx_dev_tick(World *w)
{
    static int wanted = -1;   /* read once: -1 not yet, 0 off, 1 on */
    if (wanted < 0) {
        const char *fx = SDL_getenv("NEON_FPV_FX");   /* borrowed: owned by the environment */
        wanted = fx == NULL ? 0 : SDL_strcmp(fx, "lava") == 0 ? 2 : 1;
    }
    if (wanted == 0 || w->phase != PHASE_PLAYING) return;
    if (wanted == 2 && w->time < 0.05f) pmove_spawn(&w->player, vec3(22.0f, 0.05f, -17.0f), 0.0f);
    if (SDL_fmodf(w->time, FX_PERIOD) >= GAME_TICK_DT) return;   /* only the first tick of each period */
    Vec3 fwd, right;
    depth3_camera_axes(w->player.yaw, 0.0f, &fwd, &right, NULL);
    const Vec3 start = w->player.pos;
    Hazards3 *h = &w->hazards.barrels;
    for (int i = 0; i < FX_ROW; i++) {
        const Vec3 at = vec3_add(start, vec3_add(vec3_scale(fwd, 8.0f + 1.3f * (float)i), vec3_scale(right, 1.5f + 0.4f * (float)i)));
        /* The pool's last places (the level's own barrels stay); the places between are empty, never active. */
        h->barrels[HAZARDS3_MAX - 1 - i] = (Barrel3){ .active = true, .pos = on_floor(&w->level, at), .health = tune.barrel_health };
    }
    h->count = HAZARDS3_MAX;
    hazards3_ignite(h, HAZARDS3_MAX - 1, FX_FUSE);
    FireSpot *f = &w->hazards.fires[FIRE_MAX - 1];
    const Vec3 fire = on_floor(&w->level, vec3_add(start, vec3_add(vec3_scale(fwd, 6.0f), vec3_scale(right, -2.5f))));
    *f = (FireSpot){ .active = true, .kind = FIRE_BRAZIER, .pos = vec3_add(fire, vec3(0, tune.brazier_height, 0)) };
}
#else
void fx_dev_tick(World *w)
{
    (void)w;
}
#endif
