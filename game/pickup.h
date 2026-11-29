/* =============================================================================
 * game/pickup.h: things lying in the level for the player to take
 *
 * STAGE 4 (DESIGN.md): health, green and yellow armour. Walking into
 * one takes it if it does something (health not already full, an armour
 * better than the one worn); it comes back after
 * tune.pickup_respawn seconds. The order of PickupType follows ThingType's
 * pickups (game/level.h), so a thing's type turns into a pickup's.
 *
 * Pure: no drawing, no clock, no allocation.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include "render3d/math3d.h"
#include "game/vitals.h"

typedef enum PickupType {
    PICKUP_HEALTH,
    PICKUP_ARMOUR_GREEN,
    PICKUP_ARMOUR_YELLOW,
    PICKUP_TYPE_COUNT
} PickupType;

typedef struct Pickup {
    bool       active;    /* placed in this level (the pool's flag) */
    PickupType type;
    Vec3       pos;       /* where it stands: the middle of its base, on the floor */
    float      respawn;   /* > 0: taken; back in this many seconds */
} Pickup;

enum { PICKUP_MAX = 32 };

/* Places a pickup of 'type' standing at 'pos', there to take. */
void pickup_place(Pickup *p, PickupType type, Vec3 pos);

/* There to take (active and not waiting to come back). */
bool pickup_present(const Pickup *p);

/* The player's box (centre, half size) against it: if it is present, they
 * touch (tune.pickup_radius round its middle) and it does something, it
 * acts on 'v', sets v->pickup_flash and is taken: true. */
bool pickup_touch(Pickup *p, Vec3 centre, Vec3 half, Vitals *v);

/* Counts down a taken pickup's return. */
void pickup_tick(Pickup *p, float dt);
