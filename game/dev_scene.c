/* =============================================================================
 * game/dev_scene.c: the game's own scene variables for Debug snapshot runs
 * (the engine's GAME_DEV_SCENE hook, named in game/game_info.h)
 *
 * With NEON_SCENE set (play, bot...), the engine calls this twice after the
 * game has started: stage 0 before its NEON_WAVE jump, stage 1 after. It
 * reads, from the environment:
 *   NEON_FPV_LEVEL=2    start on the campaign's level 2 (from 1): the station
 *   NEON_FPV_WEAPON=3   every weapon held with full ammo, weapon 3 (1 the
 *                       shotgun, 2 the rocket launcher, 3 the plasma rifle) in hand
 *   NEON_FPV_AT=x,y,z,yaw,pitch   the player's feet there, looking that way
 *                       (radians: yaw 0 north, pitch > 0 down); for still
 *                       frames of a place (NEON_SCENE=play stands still)
 * Either one marks the run cheated. A Release build never calls it.
 * ============================================================================= */
#include "game/game_info.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"
#include "game/world.h"
#include "game/combat.h"
#include "game/campaign.h"

void fpv_dev_scene(World *w, int stage)
{
    if (stage != 0) return;
    const char *level = SDL_getenv("NEON_FPV_LEVEL");   /* borrowed: owned by the environment */
    if (level != NULL) {
        w->campaign.level = SDL_clamp(SDL_atoi(level) - 1, 0, campaign_level_count() - 1);
        w->wave = w->campaign.level + 1;
        campaign_build_level(w);
        combat_level_start(w);
        w->cheated = true;
    }
    const char *at = SDL_getenv("NEON_FPV_AT");
    if (at != NULL) {
        float v[5] = { 0 };
        int n = 0;
        const char *p = at;
        while (*p != '\0' && n < 5) {   /* "x,y,z,yaw,pitch": strtof reads a number and says where it stopped */
            char *end = NULL;
            v[n++] = (float)SDL_strtod(p, &end);
            if (end == p) break;
            p = (*end == ',') ? end + 1 : end;
        }
        pmove_spawn(&w->player, vec3(v[0], v[1], v[2]), v[3]);
        w->player.pitch = w->player.prev_pitch = v[4];
        w->cheated = true;
    }
    const char *weapon = SDL_getenv("NEON_FPV_WEAPON");
    if (weapon != NULL) {
        Arsenal *a = &w->arms;
        for (int i = 0; i < WEAPON_COUNT; i++) {
            a->owned[i] = true;
            a->ammo[i] = tune.ammo_max[i];
        }
        static const WeaponId BY_KEY[WEAPON_COUNT] = { WEAPON_SHOTGUN, WEAPON_ROCKETS, WEAPON_PLASMA };
        a->current = a->wanted = BY_KEY[SDL_clamp(SDL_atoi(weapon) - 1, 0, WEAPON_COUNT - 1)];
        a->swap = a->prev_swap = 0.0f;
        a->lowering = false;
        w->cheated = true;
    }
}
