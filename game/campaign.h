/* =============================================================================
 * game/campaign.h: the campaign: the levels played one after another
 *
 * Decided 2026-11-29 (DESIGN.md): the game is a CAMPAIGN of hand-built
 * levels. Each level places its monsters (THING_MONSTER things, each of a
 * MonsterKind) and has an EXIT (THING_EXIT): reaching it ends the level and
 * the next one is built; after the last, the campaign is won. World.wave is
 * the level's number from 1 (the kit's screens show it).
 *
 * Ownership: a Campaign is plain data inside the World. Pure: no drawing,
 * no clock.
 * ============================================================================= */
#pragma once

#include <stdbool.h>

typedef struct World World;

typedef struct Campaign {
    int   level;          /* the level being played, from 0 */
    float level_time;     /* seconds in it */
    int   level_kills;    /* monsters killed in it */
    int   level_monsters; /* monsters placed in it at its start */
    bool  won;            /* the last level's exit was reached */
} Campaign;

/* Builds level number 'w->campaign.level' into w->level and places the player at its start. */
void campaign_build_level(World *w);

/* Places the level's monsters (called by combat_start, after the nav is built). */
void campaign_populate(World *w);

/* One tick (from combat_tick, while playing): the exit, the next level. */
void campaign_tick(World *w, float dt);
