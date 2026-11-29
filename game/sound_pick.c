/* =============================================================================
 * game/sound_pick.c: the sound of an event, where game/sounds.def's one row
 * per event is not enough (the engine's GAME_SOUND_FOR_EVENT hook, named in
 * game/game_info.h)
 *
 * The engine looks up an event's row first (its own for its events, the
 * game's game/sounds.def for the game's), then asks this hook, which may
 * change the sound and its loudness, or return false for silence:
 *   EVT_SHOT_FIRED   by its weapon (value: game/weapons.h's WeaponId): the
 *                    shotgun's boom, the rocket's whoomp, the plasma's zip
 *   EVT_PICKUP       a weapon's chord, ammo's tick, else the row's sparkle
 *   EVT_MONSTER_FIRE a drone's bolt zaps; a spitter's acid hisses (the row)
 *   EVT_PROJECTILE_HIT louder when it struck the player (value 1)
 *   EVT_EXPLOSION    quieter the farther away (value: metres), never silent
 *   EVT_GIB_BURST    a drone breaking up crashes like metal (value: the kind)
 *   EVT_BODY_THUD    a brute's body lands loudest
 *   EVT_DOOR_OPEN / EVT_DOOR_CLOSE  quieter the farther away (value: metres)
 * Runs on the main thread from the event bus; it only reads the event.
 * ============================================================================= */
#include "game/game_info.h"

#include <SDL3/SDL.h>   /* SDL_clamp */
#include "game/monster.h"
#include "game/projectile.h"
#include "game/weapons.h"
#include "game/pickup.h"

bool fpv_sound_for_event(const GameEvent *e, SfxId *id, float *volume)
{
    switch (e->type) {
    case EVT_SHOT_FIRED:
        *id = e->value == (int)WEAPON_ROCKETS ? SFX_ROCKET_LAUNCH : e->value == (int)WEAPON_PLASMA ? SFX_PLASMA_SHOT : SFX_SHOTGUN;
        *volume = e->value == (int)WEAPON_PLASMA ? 0.55f : 0.9f;
        break;
    case EVT_PICKUP:
        if (pickup_is_weapon((PickupType)e->value)) *id = SFX_WEAPON_PICKUP;
        if (e->value >= (int)PICKUP_SHELLS && e->value <= (int)PICKUP_CELLS) *id = SFX_AMMO_PICKUP;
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
    case EVT_GIB_BURST:   /* a drone breaking up is metal, not flesh */
        if (e->value == (int)MONSTER_DRONE) *id = SFX_METAL_BREAK;
        break;
    case EVT_BODY_THUD:   /* the brute is heavy */
        if (e->value == (int)MONSTER_BRUTE) *volume = 1.0f;
        break;
    case EVT_DOOR_OPEN:   /* a door across the level is barely heard */
    case EVT_DOOR_CLOSE:
        if (e->value > 40) return false;
        *volume *= 1.0f - 0.8f * SDL_clamp((float)e->value / 40.0f, 0.0f, 1.0f);
        break;
    default: break;
    }
    return true;
}
