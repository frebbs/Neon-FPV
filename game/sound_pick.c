/* =============================================================================
 * game/sound_pick.c: the sound of an event, where game/sounds.def's one row
 * per event is not enough (the engine's GAME_SOUND_FOR_EVENT hook, named in
 * game/game_info.h)
 *
 * The engine looks up an event's row first (its own for its events, the
 * game's game/sounds.def for the game's), then asks this hook, which may
 * change the sound and its loudness, or return false for silence:
 *   EVT_SHOT_FIRED   the shotgun's boom, not the engine's "pew"
 *   EVT_MONSTER_FIRE a drone's bolt zaps; a spitter's acid hisses (the row)
 *   EVT_PROJECTILE_HIT louder when it struck the player (value 1)
 *   EVT_EXPLOSION    quieter the farther away (value: metres), never silent
 * Runs on the main thread from the event bus; it only reads the event.
 * ============================================================================= */
#include "game/game_info.h"

#include <SDL3/SDL.h>   /* SDL_clamp */
#include "game/projectile.h"

bool fpv_sound_for_event(const GameEvent *e, SfxId *id, float *volume)
{
    switch (e->type) {
    case EVT_SHOT_FIRED:
        *id = SFX_SHOTGUN;
        *volume = 0.9f;
        break;
    case EVT_MONSTER_FIRE:
        if (e->value == (int)PROJECTILE_BOLT) *id = SFX_BOLT_ZAP;
        break;
    case EVT_PROJECTILE_HIT:
        if (e->value == 1) *volume = 0.9f;
        break;
    case EVT_EXPLOSION:
        *volume = 1.0f - 0.75f * SDL_clamp((float)e->value / 60.0f, 0.0f, 1.0f);
        break;
    default: break;
    }
    return true;
}
