/* =============================================================================
 * game/dev_scene.c: the game's own Debug scene variables (GAME_DEV_SCENE)
 *
 * The engine's Debug builds read NEON_SCENE, NEON_SNAP and friends
 * (the engine's core/app_dev.c) to start straight into a scene and save
 * still frames, with no keyboard needed (Wayland gives no way to inject
 * keys). This file adds the game's own variables, read once at that start:
 *
 *   NEON_FPV_LEVEL=1   start on that level of the campaign (0: the outpost,
 *                      1: the station; game/campaign.c's table), so a
 *                      snapshot run can look at any level.
 *
 * The engine calls fpv_dev_scene twice (stage 0 before its NEON_WAVE jump,
 * 1 after); the level is changed at stage 0 only. A Release build never
 * calls it. Reading the environment here is fine: this is not the World's
 * rules, it only sets the World up before the first tick, as a menu would.
 * ============================================================================= */
#include <SDL3/SDL.h>
#include "game/world.h"
#include "game/campaign.h"
#include "game/combat.h"

void fpv_dev_scene(World *w, int stage)
{
    if (stage != 0) return;
    const char *level = SDL_getenv("NEON_FPV_LEVEL");   /* borrowed: owned by the environment */
    if (level == NULL) return;
    w->campaign.level = SDL_clamp(SDL_atoi(level), 0, campaign_level_count() - 1);
    campaign_build_level(w);   /* the level, the player at its spawn */
    combat_start(w);           /* its pickups and monsters */
}
