/* =============================================================================
 * game/pickup.h: things lying in the level for the player to take
 *
 * STAGE 4 (DESIGN.md): health, green and yellow armour; the weapons and
 * their ammo (game/weapons.h). Walking into one takes it if it does
 * something (health not already full, an armour better than the one worn,
 * a weapon not yet held or ammo not yet full); it comes back after
 * tune.pickup_respawn seconds. pickup_type_of_thing says which level
 * things (game/level.h) are pickups, and of which type.
 *
 * The pool is the engine's (systems/pickups3d.h, decided 2026-11-29: the
 * engine's world kit): its kind is this game's PickupType, and this file
 * answers its question "does the player take this one now?" (and applies
 * it: health, armour, a weapon, ammo). The touch is the same as before:
 * tune.pickup_radius sideways from the player's box, tune.pickup_height up.
 *
 * Pure: no drawing, no clock, no allocation.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include "render3d/math3d.h"
#include "systems/pickups3d.h"
#include "game/vitals.h"
#include "game/weapons.h"
#include "game/level.h"   /* ThingType */

typedef enum PickupType {
    PICKUP_HEALTH,
    PICKUP_ARMOUR_GREEN,
    PICKUP_ARMOUR_YELLOW,
    PICKUP_WEAPON_ROCKETS,   /* the rocket launcher (and a few rockets) */
    PICKUP_WEAPON_PLASMA,    /* the plasma rifle (and some cells) */
    PICKUP_SHELLS,           /* a box of shells */
    PICKUP_ROCKETS,          /* a crate of rockets */
    PICKUP_CELLS,            /* a pack of plasma cells */
    PICKUP_TYPE_COUNT
} PickupType;


/* The pickup a level thing of 'type' is: true and *out set, or false (not a pickup). */
bool pickup_type_of_thing(ThingType type, PickupType *out);

/* True for a weapon's pickup (the HUD and the sounds tell them apart). */
bool pickup_is_weapon(PickupType type);

/* The engine pool's numbers from the tuning (the touch, the bob and the
 * turn): set each tick, so a tuning change (F7) takes at once. */
Pickups3Config pickup_config(void);

/* Empties the pool 'ps' (the tuned numbers in it). */
void pickups_clear(Pickups3 *ps);

/* Places a pickup of 'type' standing at 'pos', there to take; it comes back
 * tune.pickup_respawn seconds after it is taken (0: never). Its index, or -1
 * when the pool is full. */
int pickup_place(Pickups3 *ps, PickupType type, Vec3 pos);

/* The player's box (centre, half size) against every pickup there to take:
 * each it touches that does something acts on 'v' (health, armour) or
 * 'arms' (weapons, ammo; NULL: those are never taken), sets v->pickup_flash
 * and is taken (a PICKUP3_EV_TAKEN event in ps->events, until the next
 * pickups3_tick). Returns how many were taken. */
int pickup_touch(Pickups3 *ps, Vec3 centre, Vec3 half, Vitals *v, Arsenal *arms);
