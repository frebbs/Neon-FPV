/* =============================================================================
 * game/effects.h: little things that fly and fade (sparks, blood, puffs,
 * and a blast's fireballs, smoke, debris and shock ring; flames)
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
    /* The blasts and fires (game/explosion.c, game/barrel.c; drawn by game/effects_draw.c): */
    EFFECT_FIREBALL, /* a blast's heart: a bright ball swelling, cooling from white to red */
    EFFECT_SMOKE,    /* dark smoke rising slowly and growing */
    EFFECT_FLAME,    /* a tongue of fire licking up, flickering */
    EFFECT_DEBRIS,   /* a hot chunk thrown out: falls, tumbles, bounces on the floor */
    EFFECT_SHOCKWAVE,/* a flat ring racing out over the ground ('size' is its last radius) */
    EFFECT_GLINT,    /* a white star where a pellet strikes a wall: there for an instant */
    EFFECT_KIND_COUNT
} EffectKind;

typedef struct Effect {
    bool       active;
    EffectKind kind;
    Vec3       pos, prev_pos, vel;
    float      age, life;     /* seconds; gone when age reaches life */
    float      size;          /* metres */
    float      floor_y;       /* it bounces off this height (EFFECT_NO_FLOOR: falls through) */
    float      spin;          /* radians per second it tumbles (debris), or a phase (flicker) */
} Effect;

/* More room than sparks alone need: a blast throws out about a hundred,
 * and every fire keeps a few dozen flames and puffs of smoke in the air. */
enum { EFFECT_MAX = 2048 };

/* An effect's floor_y when it has no floor to bounce on. */
#define EFFECT_NO_FLOOR (-1.0e9f)

typedef struct Effects {
    Effect items[EFFECT_MAX];
    int    next;              /* where the next one goes (round the ring) */
} Effects;

void effects_clear(Effects *e);

/* 'count' effects of 'kind' at 'pos', thrown out round 'normal'. */
void effects_burst(Effects *e, EffectKind kind, Vec3 pos, Vec3 normal, int count, Rng *rng);

/* One effect of 'kind' at 'pos' moving at 'vel' (its life and size from
 * tune.effect_*, a little varied by 'rng'); no floor. The pointer is
 * BORROWED (a place in the ring), to set more of it at once: a later
 * spawn may reuse the place. */
Effect *effects_spawn(Effects *e, EffectKind kind, Vec3 pos, Vec3 vel, Rng *rng);

/* Moves them (gravity for sparks and blood), ages them, ends the old ones. */
void effects_tick(Effects *e, float dt);
