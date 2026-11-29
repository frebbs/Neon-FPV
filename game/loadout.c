/* =============================================================================
 * game/loadout.c: the chosen loadout put on the player (see loadout.h)
 *
 * Everything is read from the loadout's row (ship_def), whose numbers come
 * from the tuning file; nothing is kept here. Amounts are kept within what
 * the player may carry (tune.ammo_max) and at least 1 health, whatever the
 * file says.
 * ============================================================================= */
#include "game/loadout.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"
#include "game/world.h"

void loadout_apply(World *w)
{
    const ShipDef *d = ship_def(w->ship);   /* borrowed from ship.c's table: read at once */

    Vitals *v = &w->vitals;
    v->health_max = SDL_max(1, (int)((float)tune.health_max * d->health + 0.5f));
    v->health = SDL_clamp((int)((float)tune.player_health * d->health + 0.5f), 1, SDL_max(v->health_max, 1));
    if (d->armour > 0 && d->armour_type != ARMOUR_NONE) {
        v->armour_type = d->armour_type;
        v->armour = d->armour;
    }

    Arsenal *a = &w->arms;
    a->ammo[WEAPON_SHOTGUN] = SDL_clamp(d->shells, 0, tune.ammo_max[WEAPON_SHOTGUN]);
    if (d->weapon != WEAPON_SHOTGUN) {
        a->owned[d->weapon] = true;
        a->ammo[d->weapon] = SDL_clamp(d->weapon_ammo, 0, tune.ammo_max[d->weapon]);
        /* In hand at once (no switching animation) if it can fire; else
         * the shotgun stays in hand. */
        if (a->ammo[d->weapon] > 0) a->current = a->wanted = d->weapon;
    }

    w->player.speed_scale = d->speed;
}
