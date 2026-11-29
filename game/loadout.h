/* =============================================================================
 * game/loadout.h: putting the chosen loadout on the player (the rules' side
 * of game/ship.h)
 *
 * A run starts with the loadout chosen on the launch screen (World.ship),
 * and every life after a death starts with it again (as in Quake a respawn
 * takes away what was picked up; here it gives the loadout back, not only
 * the shotgun). loadout_apply is called after the health, armour and
 * weapons are reset (combat_start, and the respawn in combat.c), and sets:
 *   - the health (x tune.player_health) and the cap of the health pickups
 *     (x tune.health_max): Vitals.health_max;
 *   - the armour worn (its points and kind), if any;
 *   - the shotgun's shells; the loadout's weapon held, with its ammo, and in
 *     hand if it has some;
 *   - the walking speed (Player.speed_scale, which pmove_spawn keeps).
 *
 * Pure: no drawing, no clock, no randomness; it reads only the World's
 * 'ship' and the tuning.
 * ============================================================================= */
#pragma once

typedef struct World World;

/* Puts loadout w->ship on the player: see above. */
void loadout_apply(World *w);
