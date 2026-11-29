/* =============================================================================
 * game/world.h: one play session of Neon FPV (all the state of a game in
 * progress)
 *
 * STAGE 3 (DESIGN.md, build order): the player walks, runs, jumps and
 * crouches through the test level (a hangar on a space station) with
 * Quake's movement (game/pmove.h). There is nothing to shoot yet: the
 * shotgun and the zombie come in stage 4. The kit's screens round the game (menus, settings, scores) work
 * as before.
 *
 * The World is plain data plus the rules that change it. It never draws
 * during an update and never touches the window, so the tests can run whole
 * games headless, fast and repeatably (same seed + same inputs = same game).
 *
 * THE CONTRACT WITH THE KIT. The kit's screens (src/states) and the App
 * (src/core/app.c) use only what is marked "kit" below: the functions
 * world_start / world_update / world_draw / world_hiscore_counts /
 * world_set_speed / world_music_intensity / world_apply_autofire and the
 * cheats, and the fields setup, mode, difficulty, phase, phase_time, wave,
 * score, lives, hi_score, cheated, demo, speed_percent, shake_strength,
 * ship, events and cheat_immortal. Everything else is the game's own.
 *
 * Ownership: the World holds no pointers it owns. Everything is embedded
 * (fixed-size arrays with counts instead of malloc), so a World can be
 * copied, reset with world_start, or thrown away without any clean-up.
 * It is big (the level's brushes: about 220 KB): keep it static, not on the stack.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include <SDL3/SDL_stdinc.h>
#include "core/events.h"
#include "render/shake.h"
#include "core/math.h"
#include "core/rng.h"
#include "input/input.h"
#include "render/renderer.h"
#include "render/art.h"
#include "render3d/math3d.h"
#include "core/difficulty.h"
#include "core/game_mode.h"
#include "game/ship.h"
#include "game/level.h"
#include "game/pmove.h"   /* Player */
#include "game/vitals.h"
#include "game/shotgun.h"
#include "game/pickup.h"
#include "game/weapons.h"
#include "game/monster.h"
#include "game/effects.h"
#include "game/projectile.h"
#include "game/campaign.h"
#include "game/barrel.h"
#include "game/gibs.h"
#include "game/decals.h"
#include "game/gore.h"
#include "game/door.h"

/* kit: the screens ask for PHASE_PLAYING (play time counts) and
 * PHASE_GAME_OVER (the score tables, "play again"). */
typedef enum WorldPhase {
    PHASE_PLAYING,
    PHASE_GAME_OVER,
} WorldPhase;

/* kit: everything needed to start a game. Filled in by the App (or a test). */
typedef struct GameSetup {
    GameMode   mode;
    Difficulty difficulty;
    Uint64     seed;            /* the same seed always plays the same game */
    bool       infinite_lives;  /* dev cheat: the run is marked cheated */
    bool       demo;            /* attract mode: nothing counts */
    int        speed_percent;   /* the game speed setting (100 / 85 / 70); 0 = 100 */
    ShipType   ship;            /* the loadout chosen on the launch screen (the kit's "craft": game/ship.h); 0 = the trooper */
    bool       cheat_ship;      /* that loadout is only open thanks to the dev cheat: the run is marked cheated */
} GameSetup;

typedef struct World {
    GameSetup  setup;           /* kit: how this game was started ("play again" reuses it) */
    GameMode   mode;            /* kit */
    Difficulty difficulty;      /* kit */
    ShipType   ship;            /* kit */
    Uint64     seed;
    Rng        rng;             /* the rules' randomness (seeded from 'seed') */

    WorldPhase phase;           /* kit */
    float      phase_time;      /* kit: seconds in the current phase */
    float      time;            /* seconds since the game started (for animation) */

    int        wave;            /* kit: the level's number, from 1 */
    int        score;           /* kit */
    int        lives;           /* kit */
    int        hi_score;        /* kit: the table's best (set by the App) */

    bool       cheated;              /* kit: a dev cheat was used: nothing counts */
    bool       cheat_infinite_lives;
    bool       cheat_immortal;       /* kit */
    bool       demo;                 /* kit */
    int        speed_percent;        /* kit: < 100: a slowed game, no hi-score (accessibility) */
    float      shake_strength;       /* kit: 0..1 from the settings (accessibility) */
    Shake      shake;                /* screen shake (render/shake.h) */

    Player     player;
    Level      level;

    /* Stage 4: the fight (game/combat.c). */
    Vitals     vitals;
    Shotgun    gun;                 /* the timers of the weapon in hand (all three share them) */
    Arsenal    arms;                /* the weapons held, their ammo, the rockets and bolts in flight (game/weapons.h) */
    bool       dead;                /* the player is down: the view sinks, then a respawn or the end */
    float      dead_time;           /* seconds since dying */
    float      protect_time;        /* seconds left of the protection after a respawn */
    Monster    monsters[MONSTER_MAX];
    Nav3d      nav;                 /* where the monsters can walk (systems/nav3d.h, game/nav_world.h), built with the level */
    Pickups3   pickups;             /* the pickups lying about (the engine's pool, systems/pickups3d.h; game/pickup.h) */
    int        kills;               /* this game */
    float      zombie_clock;        /* no zombie about: seconds until one rises */
    Volley     last_volley;         /* the last shot's pellets (drawing shows their tracers briefly) */
    float      volley_age;          /* seconds since that shot */
    Effects    effects;
    Projectile projectiles[PROJECTILE_MAX];   /* the monsters' shots in flight */
    Campaign   campaign;            /* which level, and how it goes (game/campaign.h) */
    Rng        fx_rng;              /* the effects' own randomness: never changes how the game plays */
    Hazards    hazards;             /* explosive barrels, fires, blast flashes (game/barrel.h) */
    Gibs       gibs;                /* flying body parts and drops (game/gibs.h, moved by game/gore.c) */
    Decals     decals;              /* splats on floors and walls (game/decals.h) */
    GoreDev    gore_dev;            /* Debug: NEON_FPV_KILLCAM's blow (game/gore.h); 0 in a game */
    Doors      doors;               /* the keys held, the doors' timers and messages (game/door.h) */

    /* For the DRAWING only (the rules never read them): the mouse's motion
     * since the last tick (fpv_frame_input), and whether the last tick
     * turned by the mouse. The view is drawn at the last tick's direction
     * plus that motion, not blended between ticks: it follows the mouse
     * with no tick of lag and turns evenly. */
    float      look_dx, look_dy;    /* window pixels, as Input.mouse_dx */
    bool       mouse_turned;

    EventQueue events;          /* kit: this tick's events; the App dispatches them */
} World;

/* ---- kit: the functions the kit calls ----------------------------------- */

/* Starts a fresh game in the test level. Emits EVT_GAME_STARTED and
 * EVT_WAVE_STARTED. 'setup' is only read (and copied): it may even point at
 * w->setup itself. */
void world_start(World *w, const GameSetup *setup);

/* One fixed tick (dt is always GAME_TICK_DT). The events queue is cleared
 * at the start of every update, so it holds only this tick's events. */
void world_update(World *w, const Input *in, float dt);

/* Draws the 3D scene and the HUD (world_draw.c). 'alpha' (0..1)
 * interpolates between the last two ticks. 'art' may be NULL. */
void world_draw(const World *w, Renderer *r, const Art *art, Uint64 ui_tick, float alpha);

bool  world_hiscore_counts(const World *w);
void  world_set_speed(World *w, int percent);
float world_music_intensity(const World *w);
void  world_apply_autofire(const World *w, Input *in);

/* Dev cheats (Debug builds bind keys to them; the tests call them directly).
 * Each marks the run cheated. Skipping and clearing a wave mean nothing yet. */
void world_cheat_set_noclip(World *w, bool on);   /* fly through everything (F2) */
void world_cheat_set_infinite_lives(World *w, bool on);
void world_cheat_set_immortal(World *w, bool on);
void world_cheat_skip_wave(World *w);
void world_cheat_clear_wave(World *w);

/* ---- the game's own ---------------------------------------------------- */

/* The player's eye, yaw and pitch between the last tick and this one
 * ('alpha' 0..1), for drawing. */
Vec3  world_eye(const World *w, float alpha);
/* How many monsters are alive. */
int   world_monsters_alive(const World *w);
/* The view's direction to draw: blended between the last two ticks, or,
 * while the mouse turns it, the last tick's plus the mouse's motion since
 * (look_dx / look_dy). */
float world_yaw(const World *w, float alpha);
float world_pitch(const World *w, float alpha);

/* GAME_FRAME_INPUT: keeps the mouse's motion since the last tick for the
 * drawing (nothing while the player cannot look: down, or the game over). */
void fpv_frame_input(World *w, const Input *in);
