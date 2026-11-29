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

/* What taking it does: true if it did anything. */
static bool apply(PickupType type, Vitals *v)
{
    switch (type) {
    case PICKUP_HEALTH:        return vitals_heal(v, tune.pickup_health, tune.health_max);
    case PICKUP_ARMOUR_GREEN:  return vitals_give_armour(v, ARMOUR_GREEN);
    case PICKUP_ARMOUR_YELLOW: return vitals_give_armour(v, ARMOUR_YELLOW);
    case PICKUP_TYPE_COUNT:    break;
    }
    return false;
}

bool pickup_touch(Pickup *p, Vec3 centre, Vec3 half, Vitals *v)
{
    if (!pickup_present(p) || !touches(p, centre, half) || !apply(p->type, v)) return false;
    v->pickup_flash = 1.0f;
    p->respawn = tune.pickup_respawn;
    return true;
}

void pickup_tick(Pickup *p, float dt)
{
    if (p->respawn > 0.0f) p->respawn = SDL_max(0.0f, p->respawn - dt);
}
