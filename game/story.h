/* =============================================================================
 * game/story.h: the words of the campaign: each level's briefing, what its
 * objective is called, what is said as it goes, and the ending
 *
 * Decided 2026-11-29 (DESIGN.md, "the story"). The words are data, one row
 * per level of the campaign in order; a level past the table's end (a new
 * one not yet written for) gets a plain row, so a level can be added before
 * its words are. The HUD's vector font has only A-Z 0-9 - + . : ! < > / %
 * and space (no commas or apostrophes); a test checks every line.
 *
 * Ownership: every string is a literal built into the program: never freed,
 * never changed (const char *).
 * ============================================================================= */
#pragma once

enum { STORY_BRIEFING_LINES = 3 };

typedef struct LevelStory {
    const char *briefing[STORY_BRIEFING_LINES];   /* under the level's name at its start (NULL: no line) */
    const char *goal;          /* the HUD's objective, before the count: "POWER RELAYS" */
    const char *use_prompt;    /* beside the crosshair at a terminal: "E: RESTORE RELAY" */
    const char *step_done;     /* one terminal on: "RELAY ONLINE" */
    const char *all_done;      /* the last one: "BEACON LIT: EXIT OPEN" */
    const char *locked;        /* on the locked exit: "EXIT LOCKED: RESTORE POWER" */
} LevelStory;

/* Level 'level''s words (from 0). Never NULL. */
const LevelStory *story_for_level(int level);

/* The lines shown when the campaign is won, after "CAMPAIGN COMPLETE".
 * 'count' is set to how many. */
const char *const *story_ending(int *count);
