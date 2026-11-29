/* =============================================================================
 * game/vitals.h: the player's health and armour, and what hurts them
 *
 * STAGE 4 (DESIGN.md): Quake's rules. Damage is taken by the ARMOUR first,
 * up to its share (tune.armour_absorb: green 30%, yellow 60%, red 80%), the
 * rest by the HEALTH; when the armour runs out its type goes with it. A new
 * armour is taken only if it would protect more than the one worn (its
 * share times its amount). Lava hurts while touched, tune.lava_damage every
 * tune.lava_interval seconds, the first time at once.
 *
 * Pure: no drawing, no clock, no allocation. A Vitals is plain data.
 * ============================================================================= */
#pragma once

#include <stdbool.h>

typedef enum ArmourType {
    ARMOUR_NONE = -1,
    ARMOUR_GREEN,
    ARMOUR_YELLOW,
    ARMOUR_RED,
    ARMOUR_TYPE_COUNT
} ArmourType;

typedef struct Vitals {
    int        health;        /* 0 or less: dead */
    int        health_max;    /* a health pickup heals up to this (tune.health_max, or the loadout's: game/loadout.h) */
    int        armour;        /* points of armour left */
    ArmourType armour_type;   /* ARMOUR_NONE when armour is 0 */
    float      lava_clock;    /* seconds until the lava may hurt again (0: at once) */
    float      hurt_flash;    /* 0..1: the red flash after damage, fading (drawing reads it) */
    float      pickup_flash;  /* 0..1: the flash after a pickup, fading */
} Vitals;

/* What one blow did. */
typedef struct Damage {
    int  to_health;   /* health taken */
    int  to_armour;   /* armour used up */
    bool killed;      /* health went from above 0 to 0 or less with this blow */
} Damage;

/* Full health (tune.player_health), a pickup cap of tune.health_max, no
 * armour, no flashes. */
void vitals_reset(Vitals *v);

/* Takes 'amount' (> 0) of damage, the armour first (Quake's rule). Sets the
 * hurt flash. A dead Vitals takes no more. */
Damage vitals_damage(Vitals *v, int amount);

/* Adds health up to 'limit'. False (nothing changes) if already there. */
bool vitals_heal(Vitals *v, int amount, int limit);

/* Puts on a full armour of 'type' (tune.armour_amount) if it protects more
 * than what is worn. False if it does not (nothing changes). */
bool vitals_give_armour(Vitals *v, ArmourType type);

/* The lava: while 'in_lava', returns the damage due this tick (0 most
 * ticks); out of it the clock is reset so the next touch hurts at once.
 * Does not apply the damage: the caller calls vitals_damage. */
int vitals_lava(Vitals *v, bool in_lava, float dt);

/* Fades the flashes. */
void vitals_tick(Vitals *v, float dt);
