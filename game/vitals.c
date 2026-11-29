/* =============================================================================
 * game/vitals.c: health, armour and lava (see vitals.h)
 *
 * Quake's rules, in whole points:
 *   - a blow of 'amount': the armour SAVES ceil(absorb * amount), but never
 *     more than it has left; the rest is taken from the health. Armour that
 *     runs out loses its type too (a new pickup of any kind then helps);
 *   - an armour pickup is worn only if it protects more than what is worn,
 *     measured as share x points (yellow 0.6 x 150 = 90 beats green
 *     0.3 x 100 = 30, but a worn yellow with 40 left, 24, loses to a fresh
 *     green, 30);
 *   - the lava hurts the first tick it is touched, then every
 *     tune.lava_interval seconds while it is touched.
 * Everything here works on the one Vitals it is given; nothing else changes.
 * ============================================================================= */
#include "game/vitals.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"

void vitals_reset(Vitals *v)
{
    /* sizeof *v is the size of the struct v points at (not of the pointer),
     * so every field is zeroed, whatever fields are added later. */
    SDL_memset(v, 0, sizeof *v);
    v->health = tune.player_health;
    v->health_max = tune.health_max;
    v->armour_type = ARMOUR_NONE;
}

Damage vitals_damage(Vitals *v, int amount)
{
    Damage d = { 0, 0, false };
    if (v->health <= 0 || amount <= 0) return d;   /* the dead take no more; nothing to take */
    if (v->armour_type != ARMOUR_NONE && v->armour > 0) {
        int save = (int)SDL_ceilf(tune.armour_absorb[v->armour_type] * (float)amount);
        if (save >= v->armour) {
            save = v->armour;               /* the last of it: the armour is gone */
            v->armour_type = ARMOUR_NONE;
        }
        v->armour -= save;
        d.to_armour = save;
    }
    d.to_health = amount - d.to_armour;
    v->health -= d.to_health;
    d.killed = v->health <= 0;
    v->hurt_flash = 1.0f;
    return d;
}

bool vitals_heal(Vitals *v, int amount, int limit)
{
    if (v->health <= 0 || v->health >= limit || amount <= 0) return false;
    v->health = SDL_min(limit, v->health + amount);
    return true;
}

/* How much an armour protects: its share of each blow times its points. */
static float protection(ArmourType type, int points)
{
    if (type == ARMOUR_NONE || points <= 0) return 0.0f;
    return tune.armour_absorb[type] * (float)points;
}

bool vitals_give_armour(Vitals *v, ArmourType type)
{
    if (type < 0 || type >= ARMOUR_TYPE_COUNT || v->health <= 0) return false;
    const int points = tune.armour_amount[type];
    if (protection(type, points) <= protection(v->armour_type, v->armour)) return false;
    v->armour_type = type;
    v->armour = points;
    return true;
}

int vitals_lava(Vitals *v, bool in_lava, float dt)
{
    if (!in_lava) {
        v->lava_clock = 0.0f;   /* the next touch hurts at once */
        return 0;
    }
    v->lava_clock -= dt;
    if (v->lava_clock > 0.0f) return 0;
    /* Adding the interval (rather than setting it) keeps the rate steady
     * when it does not divide into ticks evenly. */
    v->lava_clock += tune.lava_interval;
    if (v->lava_clock <= 0.0f) v->lava_clock = tune.lava_interval;   /* a long tick: no backlog */
    return tune.lava_damage;
}

void vitals_tick(Vitals *v, float dt)
{
    v->hurt_flash = SDL_max(0.0f, v->hurt_flash - tune.hurt_flash_fade * dt);
    v->pickup_flash = SDL_max(0.0f, v->pickup_flash - tune.pickup_flash_fade * dt);
}
