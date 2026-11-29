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
 * Pure: no drawing, no clock, no allocation.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include "render3d/math3d.h"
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

typedef struct Pickup {
    bool       active;    /* placed in this level (the pool's flag) */
    PickupType type;
    Vec3       pos;       /* where it stands: the middle of its base, on the floor */
    float      respawn;   /* > 0: taken; back in this many seconds */
} Pickup;

enum { PICKUP_MAX = 32 };

/* The pickup a level thing of 'type' is: true and *out set, or false (not a pickup). */
bool pickup_type_of_thing(ThingType type, PickupType *out);

/* True for a weapon's pickup (the HUD and the sounds tell them apart). */
bool pickup_is_weapon(PickupType type);

/* Places a pickup of 'type' standing at 'pos', there to take. */
void pickup_place(Pickup *p, PickupType type, Vec3 pos);

/* There to take (active and not waiting to come back). */
bool pickup_present(const Pickup *p);

/* The player's box (centre, half size) against it: if it is present, they
 * touch (tune.pickup_radius round its middle) and it does something, it
 * acts on 'v' (health, armour) or 'arms' (weapons, ammo; NULL: those are
 * never taken), sets v->pickup_flash and is taken: true. */
bool pickup_touch(Pickup *p, Vec3 centre, Vec3 half, Vitals *v, Arsenal *arms);

/* Counts down a taken pickup's return. */
void pickup_tick(Pickup *p, float dt);
