/* =============================================================================
 * game/effects.h: little things that fly and fade (sparks, blood, puffs)
 *
 * Kept in the World so they move with the game's ticks and a frame can be
 * drawn any number of times between two; they never change the rules. Their
 * randomness is the World's second Rng (fx_rng), so more or fewer sparks
 * never change how the game plays.
 *
 * Ownership: a fixed ring of EFFECT_MAX; the oldest is reused when full.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include "core/rng.h"
#include "render3d/math3d.h"

typedef enum EffectKind {
    EFFECT_SPARK,    /* a pellet on metal: bright, quick, falls */
    EFFECT_PUFF,     /* dust where it struck: slow, grey, grows */
    EFFECT_BLOOD,    /* a pellet in a monster */
    EFFECT_EMBER,    /* lava spitting where something falls in */
    EFFECT_KIND_COUNT
} EffectKind;

typedef struct Effect {
    bool       active;
    EffectKind kind;
    Vec3       pos, prev_pos, vel;
    float      age, life;     /* seconds; gone when age reaches life */
    float      size;          /* metres */
} Effect;

enum { EFFECT_MAX = 512 };

typedef struct Effects {
    Effect items[EFFECT_MAX];
    int    next;              /* where the next one goes (round the ring) */
} Effects;

void effects_clear(Effects *e);

/* 'count' effects of 'kind' at 'pos', thrown out round 'normal'. */
void effects_burst(Effects *e, EffectKind kind, Vec3 pos, Vec3 normal, int count, Rng *rng);

/* Moves them (gravity for sparks and blood), ages them, ends the old ones. */
void effects_tick(Effects *e, float dt);
