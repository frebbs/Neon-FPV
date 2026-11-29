/* =============================================================================
 * game/objective.h: what a level asks of the player before its exit opens
 *
 * Decided 2026-11-29 (DESIGN.md, "the story"): each level of the campaign
 * has an OBJECTIVE. Its exit is LOCKED (a red force field over the pad;
 * stepping on it only says so) until the objective is done. The objective
 * is data: the level places TERMINALS (THING_TERMINAL things: a relay, a
 * valve), and the player USES each one (E) while standing near it and
 * looking at its screen. When every terminal of the level is on, the exit
 * opens and the level's BEACON (THING_BEACON, if it has one) lights up.
 * A level with no terminals has no objective: its exit is open from the
 * start (the hangar of the tests).
 *
 * Decided 2026-11-29: a terminal switched on STAYS on after a death within
 * the level (the player comes back at the start with the work kept); a new
 * level starts its own objective from nothing.
 *
 * The words (what the objective is called, the briefing) are the story's:
 * game/story.h. This file is the rules only: pure, deterministic, no
 * drawing, no clock (the World's ticks count the time).
 *
 * Ownership: an Objective is plain data inside the World's Campaign
 * (game/campaign.h). It holds no pointers; a thing is named by its index
 * in the Level's things[] array.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include "game/level.h"   /* LEVEL_MAX_THINGS, Level */
#include "input/input.h"  /* Input */

typedef struct World World;

/* The last thing the objective has to say (the HUD shows it for a while). */
typedef enum ObjectiveMessage {
    OBJECTIVE_MSG_NONE,
    OBJECTIVE_MSG_STEP,          /* a terminal came on ("RELAY ONLINE") */
    OBJECTIVE_MSG_DONE,          /* the last one: the exit is open */
    OBJECTIVE_MSG_LOCKED,        /* the player stood on the locked exit */
} ObjectiveMessage;

typedef struct Objective {
    int   needed;                    /* terminals the level places */
    int   done_count;                /* how many of them are on */
    bool  done[LEVEL_MAX_THINGS];    /* by thing index: that terminal is on */
    ObjectiveMessage message;        /* the last message ... */
    float message_age;               /* ... and seconds since it was said */
    float open_age;                  /* seconds since the exit opened (the beacon's warm-up); 0 while locked */
    bool  on_exit;                   /* the feet were on the exit pad last tick (LOCKED is said once per visit) */
} Objective;

/* ---- Building a level ---------------------------------------------------- */

/* Places a terminal: a console whose foot is at 'pos', its screen facing
 * 'yaw' (0: north, +z; a quarter turn: east, +x), and an invisible solid
 * box round it (MAT_CLIP) so nothing walks through it. */
void level_terminal(Level *l, Vec3 pos, float yaw);

/* Places the level's beacon: a lamp at 'pos' that is dark until the
 * objective is done, then shines. */
void level_beacon(Level *l, Vec3 pos);

/* ---- The rules ----------------------------------------------------------- */

/* A new level: nothing done; counts the level's terminals. */
void objective_start(World *w);

/* One tick, while playing: USE on the terminal in front of the player
 * switches it on (events EVT_OBJECTIVE_STEP, then EVT_OBJECTIVE_DONE for
 * the last one); the messages age. */
void objective_tick(World *w, const Input *in, float dt);

/* The terminal the player would switch on with USE now: not yet on, its
 * screen within tune.terminal_use_range of the eye, the view within
 * tune.terminal_use_angle of it, the player in front of it and nothing
 * solid between. Its index in the level's things, or -1. */
int objective_target(const World *w);

/* The nearest terminal still off within 'range' metres of the eye, the
 * player in front of it and nothing between, wherever the view points
 * (the demo bot turns to it). Its index in the level's things, or -1. */
int objective_nearby(const World *w, float range);

/* True if the level's exit lets the player out (no objective, or it is done). */
bool objective_exit_open(const World *w);

/* The campaign's tick says whether the feet are on the exit pad ('on').
 * True: the player may leave. A locked exit says LOCKED (an event and the
 * message) once each time the player steps onto it. */
bool objective_at_exit(World *w, bool on);

/* Switches every terminal on at once (the tests, the dev cheats): the exit opens. */
void objective_force_done(World *w);

/* Where a terminal's screen is (its middle, in the world), and the way it
 * faces (length 1, level): the rules aim at it, the drawing draws it. */
Vec3 objective_screen(const LevelThing *t);
Vec3 objective_facing(float yaw);
