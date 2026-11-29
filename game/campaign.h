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
#include "game/objective.h"

typedef struct World World;

typedef struct Campaign {
    int   level;          /* the level being played, from 0 */
    float level_time;     /* seconds in it */
    int   level_kills;    /* monsters killed in it */
    int   level_monsters; /* monsters placed in it at its start */
    bool  won;            /* the last level's exit was reached */
    int   kills_at_start; /* World.kills when the level began (level_kills counts from it) */
    Objective objective;  /* what the level asks before its exit opens (game/objective.h) */
} Campaign;

/* How many levels the campaign has. */
int campaign_level_count(void);

/* Level 'level''s name (from 0; upper case, for the HUD's font). Static: never freed. */
const char *campaign_level_name(int level);

/* True if the level places its own monsters (THING_MONSTER); a level with
 * none (the hangar of the tests) keeps stage 4's one zombie at a time. */
bool campaign_level_places_monsters(const World *w);

/* Builds level number 'w->campaign.level' into w->level and places the
 * player at its start; the monsters and their shots are cleared away. */
void campaign_build_level(World *w);

/* Places the level's monsters (called by combat_start, after the nav is built). */
void campaign_populate(World *w);

/* One tick (from combat_tick, while playing): the exit (locked until the
 * level's objective is done: game/objective.h), the next level. */
void campaign_tick(World *w, float dt);

/* The dev cheat "skip a wave" (NEON_WAVE=2 in a snapshot run): straight on
 * to the next level, with no bonus; nothing on the last. */
void campaign_skip_level(World *w);
