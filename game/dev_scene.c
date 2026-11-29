/* =============================================================================
 * game/dev_scene.c: the game's own snapshot variables (the engine's
 * GAME_DEV_SCENE hook, named in game/game_info.h; Debug builds only call it)
 *
 * With NEON_SCENE=play or bot (the engine's core/app_dev.c), before and
 * after the engine's NEON_WAVE jump ('after' 0, then 1):
 *   NEON_WAVE=2             the engine's: here it starts the campaign's level 2
 *   NEON_OBJECTIVE=done     the level's objective done at once: the exit
 *                           open, the beacon lit (game/objective.h)
 *   NEON_SPOT=x,y,z,yaw,pitch   the player's feet put there, looking that way
 *                           (radians): a fixed camera for NEON_SCENE=play
 * A dev hook, not the rules: it reads the environment, once, at the start.
 * ============================================================================= */
#include "game/game_info.h"

#include <SDL3/SDL.h>
#include "game/world.h"
#include "game/objective.h"

void fpv_dev_scene(struct World *w, int after)
{
    if (after == 0) return;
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
