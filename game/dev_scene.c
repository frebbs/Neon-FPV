/* =============================================================================
 * game/dev_scene.c: the game's own Debug scene variables (GAME_DEV_SCENE)
 *
 * The engine's Debug builds read NEON_SCENE, NEON_SNAP and friends
 * (the engine's core/app_dev.c) to start straight into a scene and save
 * still frames, with no keyboard needed (Wayland gives no way to inject
 * keys). This file adds the game's own variables, read once at that start:
 *
 *   NEON_FPV_LEVEL=1        start on that level of the campaign (0: the
 *                           outpost, 1: the station; game/campaign.c's table)
 *   NEON_OBJECTIVE=done     the level's objective done at once: the exit
 *                           open, the beacon lit (game/objective.h)
 *   NEON_SPOT=x,y,z,yaw,pitch   the player's feet put there, looking that way
 *                           (radians): a fixed camera for NEON_SCENE=play
 *   NEON_FPV_KILLCAM=at,damage[,kind]   a monster struck down before the
 *                           player (game/gore.h: fpv_gore_dev_scene)
 *
 * The engine calls fpv_dev_scene twice (stage 0 before its NEON_WAVE jump,
 * 1 after); the level is changed at stage 0, the rest at stage 1. A Release
 * build never calls it. Reading the environment here is fine: this is not
 * the World's rules, it only sets the World up before the first tick, as a
 * menu would.
 * ============================================================================= */
#include "game/game_info.h"

#include <SDL3/SDL.h>
#include "game/world.h"
#include "game/campaign.h"
#include "game/combat.h"
#include "game/objective.h"
#include "game/gore.h"

/* NEON_FPV_LEVEL: the campaign's level chosen, built, and its things placed. */
static void dev_level(World *w)
{
    const char *level = SDL_getenv("NEON_FPV_LEVEL");   /* borrowed: owned by the environment */
    if (level == NULL) return;
    w->campaign.level = SDL_clamp(SDL_atoi(level), 0, campaign_level_count() - 1);
    campaign_build_level(w);   /* the level, the player at its spawn */
    combat_start(w);           /* its pickups and monsters */
}

/* NEON_OBJECTIVE and NEON_SPOT. */
static void dev_objective_and_spot(World *w)
{
    const char *done = SDL_getenv("NEON_OBJECTIVE");   /* borrowed: owned by the environment */
    if (done != NULL && SDL_strcmp(done, "done") == 0) {
        objective_force_done(w);
        w->cheated = true;
    }
    const char *spot = SDL_getenv("NEON_SPOT");
    if (spot == NULL) return;
    float v[5];   /* x, y, z, yaw, pitch */
    char *end = NULL;
    for (int i = 0; i < 5; i++) {
        v[i] = (float)SDL_strtod(spot, &end);
        if (end == spot) return;   /* not a number: the variable is ignored */
        spot = *end == ',' ? end + 1 : end;
    }
    pmove_spawn(&w->player, vec3(v[0], v[1], v[2]), v[3]);
    w->player.pitch = w->player.prev_pitch = v[4];
    w->cheated = true;
}

void fpv_dev_scene(struct World *w, int stage)
{
    if (stage == 0) dev_level(w);
    else dev_objective_and_spot(w);
    fpv_gore_dev_scene(w, stage);
}
