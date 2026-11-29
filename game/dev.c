/* =============================================================================
 * game/dev.c: the game's own Debug-build scene variables (the engine's
 * GAME_DEV_SCENE hook, named in game/game_info.h)
 *
 *   NEON_LEVEL=3   the game (or the bot's demo) starts at that level of the
 *                  campaign (1 is the first), to look at it in a snapshot
 *                  run: NEON_SCENE=bot NEON_LEVEL=3 NEON_SNAP=... ./neon_fpv
 *   NEON_SPOT=x,z,yaw   the player starts standing at (x, z) on the level
 *                  (metres), looking 'yaw' degrees east of north: a camera
 *                  spot for looking at one place (with NEON_SCENE=play);
 *                  the player there is immortal
 * Starting past the first level is a cheat: the run never counts. Only the
 * engine's scene code calls this (Debug builds, or a media build).
 * ============================================================================= */
#include "game/world.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"
#include "game/campaign.h"
#include "game/combat.h"
#include "game/pmove.h"

/* NEON_SPOT: the player put down at a spot, a little over the ground there
 * (it falls onto whatever is under it). */
static void place_at_spot(World *w, const char *spot)
{
    float x = 0.0f, z = 0.0f, yaw = 0.0f;
    if (SDL_sscanf(spot, "%f,%f,%f", &x, &z, &yaw) < 2) return;
    pmove_spawn(&w->player, vec3(x, w->level.spawn.y + 2.0f, z), yaw * SDL_PI_F / 180.0f);
    w->cheated = true;
    w->cheat_immortal = true;   /* a camera: the monsters' blows never put it down */
}

void fpv_dev_scene(World *w, int stage)
{
    if (stage != 1) return;   /* once the engine's own variables are done */
    const char *want = SDL_getenv("NEON_LEVEL");   /* borrowed: owned by the environment */
    if (want != NULL) {
        const int level = SDL_clamp(SDL_atoi(want), 1, campaign_level_count()) - 1;
        if (level != w->campaign.level) {
            w->campaign.level = level;
            w->wave = level + 1;
            w->cheated = true;
            campaign_build_level(w);
            combat_level_start(w);
            w->campaign.level_time = tune.level_banner_time;   /* no "LEVEL COMPLETE" banner over the picture */
        }
    }
    const char *spot = SDL_getenv("NEON_SPOT");
    if (spot != NULL) place_at_spot(w, spot);
}
