/* =============================================================================
 * game/dev_scene.c: the game's own Debug scene variables (GAME_DEV_SCENE)
 *
 * The engine's Debug builds read NEON_SCENE, NEON_SNAP and friends
 * (the engine's core/app_dev.c) to start straight into a scene and save
 * still frames, with no keyboard needed (Wayland gives no way to inject
 * keys). This file adds the game's own variables, read once at that start:
 *
 *   NEON_FPV_LEVEL=2        start on the campaign's level 2 (counted from 1,
 *                           as the HUD shows it): 1 the outpost, 2 the
 *                           station, 3 the forest (game/campaign.c's table)
 *   NEON_FPV_LOADOUT=2      the run played with loadout 2 (1 the trooper, 2
 *                           demolition, 3 the scout: game/ship.h), open or not
 *   NEON_FPV_WEAPON=3       every weapon held with full ammo, weapon 3 (1 the
 *                           shotgun, 2 the rocket launcher, 3 the plasma
 *                           rifle) in hand
 *   NEON_OBJECTIVE=done     the level's objective done at once: the exit
 *                           open, the beacon lit (game/objective.h)
 *   NEON_SPOT=x,y,z,yaw,pitch   (or NEON_FPV_AT) the player's feet put there,
 *                           looking that way (radians: yaw 0 north, pitch > 0
 *                           down): a fixed camera for NEON_SCENE=play
 *   NEON_FPV_KILLCAM=at,damage[,kind]   a monster struck down before the
 *                           player (game/gore.h: fpv_gore_dev_scene)
 *   NEON_FPV_FX=1 or lava   a row of barrels blown up every few seconds
 *                           (game/fx_dev.c)
 *   NEON_FPV_KEYS=1         every keycard held: the locked doors open
 *                           (game/door.h)
 *
 * The engine calls fpv_dev_scene twice (stage 0 before its NEON_WAVE jump,
 * 1 after); the level and the weapons are set at stage 0, the rest at stage
 * 1. Any of them marks the run cheated. A Release build never calls it.
 * Reading the environment here is fine: this is not the World's rules, it
 * only sets the World up before the first tick, as a menu would.
 * ============================================================================= */
#include "game/game_info.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"
#include "game/world.h"
#include "game/campaign.h"
#include "game/combat.h"
#include "game/objective.h"
#include "game/gore.h"
#include "game/loadout.h"

/* NEON_FPV_LEVEL: the campaign's level chosen, built, and its things placed. */
static void dev_level(World *w)
{
    const char *level = SDL_getenv("NEON_FPV_LEVEL");   /* borrowed: owned by the environment */
    if (level == NULL) return;
    w->campaign.level = SDL_clamp(SDL_atoi(level) - 1, 0, campaign_level_count() - 1);
    w->wave = w->campaign.level + 1;
    campaign_build_level(w);   /* the level, the player at its spawn */
    combat_level_start(w);     /* its pickups and monsters */
    w->campaign.level_time = tune.level_banner_time;   /* no "LEVEL COMPLETE" banner over the picture */
    w->cheated = true;
}

/* NEON_FPV_LOADOUT: the loadout asked for put on the player at the start. */
static void dev_loadout(World *w)
{
    const char *loadout = SDL_getenv("NEON_FPV_LOADOUT");
    if (loadout == NULL) return;
    static const ShipType BY_NUMBER[SHIP_COUNT] = { SHIP_TROOPER, SHIP_DEMOLITION, SHIP_SCOUT };
    w->ship = w->setup.ship = BY_NUMBER[SDL_clamp(SDL_atoi(loadout) - 1, 0, SHIP_COUNT - 1)];   /* "play again" keeps it */
    vitals_reset(&w->vitals);
    weapons_reset(&w->arms);
    loadout_apply(w);
    w->cheated = true;
}

/* NEON_FPV_WEAPON: every weapon, full, the one asked for in hand. */
static void dev_weapon(World *w)
{
    const char *weapon = SDL_getenv("NEON_FPV_WEAPON");
    if (weapon == NULL) return;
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

/* NEON_OBJECTIVE and NEON_SPOT (NEON_FPV_AT). */
static void dev_objective_and_spot(World *w)
{
    const char *done = SDL_getenv("NEON_OBJECTIVE");
    if (done != NULL && SDL_strcmp(done, "done") == 0) {
        objective_force_done(w);
        w->cheated = true;
    }
    const char *spot = SDL_getenv("NEON_SPOT");
    if (spot == NULL) spot = SDL_getenv("NEON_FPV_AT");
    if (spot == NULL) return;
    float v[5];   /* x, y, z, yaw, pitch */
    char *end = NULL;
    for (int i = 0; i < 5; i++) {
        v[i] = (float)SDL_strtod(spot, &end);
        if (end == spot) return;   /* not a number: the variable is ignored */
        spot = *end == ',' ? end + 1 : end;
    }
    pmove_spawn(&w->player, vec3(v[0], v[1], v[2]), v[3]);
    w->player.prev_pos = w->player.pos;
    w->player.pitch = w->player.prev_pitch = v[4];
    w->cheated = true;
}

void fpv_dev_scene(struct World *w, int stage)
{
    if (stage == 0) {
        dev_level(w);
        dev_loadout(w);
        dev_weapon(w);
    } else {
        dev_objective_and_spot(w);
        if (SDL_getenv("NEON_FPV_KEYS") != NULL) {   /* every key (a new level takes them away again) */
            for (int k = KEY_RED; k < KEY_COUNT; k++) w->doors.keys[k] = true;
            w->cheated = true;
        }
    }
    fpv_gore_dev_scene(w, stage);
}
