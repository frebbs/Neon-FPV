/* =============================================================================
 * game/pickup.c: pickups (see pickup.h)
 *
 * A pickup is touched when the player's box comes within tune.pickup_radius
 * of its middle, sideways (measured from the nearest side of the box, so a
 * wide box reaches as far as its edge), and overlaps it in height (the
 * pickup stands tune.pickup_height tall on its spot). It is taken only if it
 * does something; a taken one waits tune.pickup_respawn seconds to return.
 * ============================================================================= */
#include "game/pickup.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"

void pickup_place(Pickup *p, PickupType type, Vec3 pos)
{
    *p = (Pickup){ .active = true, .type = type, .pos = pos, .respawn = 0.0f };
}

bool pickup_present(const Pickup *p)
{
    return p->active && p->respawn <= 0.0f;
}

/* The box (centre, half size) reaches the pickup. */
static bool touches(const Pickup *p, Vec3 centre, Vec3 half)
{
    /* Sideways: how far the pickup's middle is outside the box, per axis. */
    const float dx = SDL_max(0.0f, SDL_fabsf(p->pos.x - centre.x) - half.x);
    const float dz = SDL_max(0.0f, SDL_fabsf(p->pos.z - centre.z) - half.z);
    if (dx * dx + dz * dz > tune.pickup_radius * tune.pickup_radius) return false;
    /* Upright: the box's bottom..top against the pickup's foot..top. */
    const float bottom = centre.y - half.y, top = centre.y + half.y;
    return bottom <= p->pos.y + tune.pickup_height && top >= p->pos.y;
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
    case PICKUP_HEALTH:         return vitals_heal(v, tune.pickup_health, tune.health_max);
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

bool pickup_touch(Pickup *p, Vec3 centre, Vec3 half, Vitals *v, Arsenal *arms)
{
    if (!pickup_present(p) || !touches(p, centre, half) || !apply(p->type, v, arms)) return false;
    v->pickup_flash = 1.0f;
    p->respawn = tune.pickup_respawn;
    return true;
}

void pickup_tick(Pickup *p, float dt)
{
    if (p->respawn > 0.0f) p->respawn = SDL_max(0.0f, p->respawn - dt);
}
