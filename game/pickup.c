/* =============================================================================
 * game/pickup.c: pickups (see pickup.h)
 *
 * The pool and its touch are the engine's (systems/pickups3d.h): a pickup
 * is touched when the player's box comes within tune.pickup_radius of its
 * middle, sideways (measured from the nearest side of the box, so a wide
 * box reaches as far as its edge), and overlaps it in height (it stands
 * tune.pickup_height tall on its spot). This file says what each type does:
 * it is taken only if it does something; a taken one waits
 * tune.pickup_respawn seconds to return.
 * ============================================================================= */
#include "game/pickup.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"

Pickups3Config pickup_config(void)
{
    /* The bob's floor height (0.12 m) is the drawing's, art direction: as before. */
    return (Pickups3Config){ .radius = tune.pickup_radius, .height = tune.pickup_height, .bob = tune.pickup_bob,
                             .bob_rate = tune.pickup_bob_rate, .lift = 0.12f, .spin_rate = tune.pickup_spin };
}

void pickups_clear(Pickups3 *ps)
{
    const Pickups3Config cfg = pickup_config();
    pickups3_init(ps, &cfg);
}

int pickup_place(Pickups3 *ps, PickupType type, Vec3 pos)
{
    return pickups3_add(ps, (int)type, 0, pos, tune.pickup_respawn);   /* the amounts are the tuning's, read when taken */
}

bool pickup_type_of_thing(ThingType type, PickupType *out)
{
    switch (type) {
    case THING_HEALTH:         *out = PICKUP_HEALTH; return true;
    case THING_ARMOUR_GREEN:   *out = PICKUP_ARMOUR_GREEN; return true;
    case THING_ARMOUR_YELLOW:  *out = PICKUP_ARMOUR_YELLOW; return true;
    case THING_WEAPON_ROCKETS: *out = PICKUP_WEAPON_ROCKETS; return true;
    case THING_WEAPON_PLASMA:  *out = PICKUP_WEAPON_PLASMA; return true;
    case THING_SHELLS:         *out = PICKUP_SHELLS; return true;
    case THING_ROCKETS:        *out = PICKUP_ROCKETS; return true;
    case THING_CELLS:          *out = PICKUP_CELLS; return true;
    default:                   return false;   /* spawn points, monsters, exits, and anything added later */
    }
}

bool pickup_is_weapon(PickupType type)
{
    return type == PICKUP_WEAPON_ROCKETS || type == PICKUP_WEAPON_PLASMA;
}

/* What taking it does: true if it did anything. 'arms' may be NULL. */
static bool apply(PickupType type, Vitals *v, Arsenal *arms)
{
    switch (type) {
    case PICKUP_HEALTH:         return vitals_heal(v, tune.pickup_health, v->health_max);
    case PICKUP_ARMOUR_GREEN:   return vitals_give_armour(v, ARMOUR_GREEN);
    case PICKUP_ARMOUR_YELLOW:  return vitals_give_armour(v, ARMOUR_YELLOW);
    case PICKUP_WEAPON_ROCKETS: return arms != NULL && weapons_give(arms, WEAPON_ROCKETS);
    case PICKUP_WEAPON_PLASMA:  return arms != NULL && weapons_give(arms, WEAPON_PLASMA);
    case PICKUP_SHELLS:  return arms != NULL && weapons_give_ammo(arms, WEAPON_SHOTGUN, tune.ammo_pickup[WEAPON_SHOTGUN]);
    case PICKUP_ROCKETS: return arms != NULL && weapons_give_ammo(arms, WEAPON_ROCKETS, tune.ammo_pickup[WEAPON_ROCKETS]);
    case PICKUP_CELLS:   return arms != NULL && weapons_give_ammo(arms, WEAPON_PLASMA, tune.ammo_pickup[WEAPON_PLASMA]);
    case PICKUP_TYPE_COUNT:     break;
    }
    return false;
}

/* Who takes a pickup: the player's vitals and weapons (pickup_touch's 'user'). */
typedef struct Taker {
    Vitals  *vitals;
    Arsenal *arms;   /* NULL: weapons and ammo are never taken */
} Taker;

/* The engine pool's question (Pickups3WantFn): does the player take a
 * pickup of 'kind' now? Yes if it does something, and then it is done. */
static bool takes(void *user, int body, int kind, int amount)
{
    (void)body;     /* one body takes pickups: the player */
    (void)amount;   /* the amounts are the tuning's (apply) */
    Taker *t = user;
    if (kind < 0 || kind >= PICKUP_TYPE_COUNT || !apply((PickupType)kind, t->vitals, t->arms)) return false;
    t->vitals->pickup_flash = 1.0f;
    return true;
}

int pickup_touch(Pickups3 *ps, Vec3 centre, Vec3 half, Vitals *v, Arsenal *arms)
{
    Taker taker = { v, arms };   /* on the stack: the callback borrows it for this call only */
    return pickups3_collect(ps, 0, centre, half, takes, &taker);
}
