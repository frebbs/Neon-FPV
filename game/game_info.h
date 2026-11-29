/* =============================================================================
 * game/game_info.h: the game's name and where its files live
 *
 * The one place the kit asks the game "what are you called". The title screen,
 * the window title and the folder the saves go in all read it. Part of the
 * game manifest (the headers a game supplies to the kit).
 *
 * "Neon FPV" is a working name, to be confirmed. The rest of the code is
 * still the engine's sample template (a fixed shooter), renamed: it is
 * replaced once the design is agreed (HANDOVER.md).
 *
 * EVERY GAME NEEDS ITS OWN SAVE NAMES: two games with the same GAME_SAVE_ORG
 * and GAME_SAVE_APP would read and overwrite each other's settings, scores
 * and progress. Changing them after a game is out hides the players' old
 * files (they stay on disk, under the old folder).
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include <stddef.h>            /* size_t: the loadout stats hook below */
#include "audio/sfx.h"         /* SfxId: the sound hook below */
#include "core/events.h"       /* GameEvent */

#define GAME_NAME         "NEON FPV"             /* the logo on the title screen (the vector font: A-Z 0-9 and a few signs) */
#define GAME_TAGLINE      "INTO THE DARK"        /* the line under it */
#define GAME_WINDOW_NAME  "Neon FPV"             /* the window's title */
#define GAME_SAVE_ORG     "neonfpv"              /* SDL pref path: the folder of the maker ...  */
#define GAME_SAVE_APP     "neon-fpv"             /* ... and the game: ~/.local/share/neonfpv/neon-fpv/ */

/* The mouse looks round while playing (input/input.h: the pointer is
 * captured, Input.mouse_dx / mouse_dy count its motion). */
#define GAME_MOUSE_LOOK   1

/* The 3D pass's GPU objects (render3d/depth3d.h), released by the engine's
 * shutdown while the GPU device still exists (game/world_draw.c). */
struct SDL_GPUDevice;
void fpv_gpu_shutdown(struct SDL_GPUDevice *gpu);
#define GAME_GPU_SHUTDOWN fpv_gpu_shutdown

/* Debug builds: the game's own cheat key (game/world.c). F2 is the
 * engine's first key for a game's cheats (ACTION_DEV_GAME_1). */
struct World;
struct Input;
void fpv_dev_keys(struct World *w, const struct Input *in);
/* The sound of an event by its value (a drone's bolt), and the game's own
 * sound for an engine event (the shotgun's boom): game/sound_pick.c. */
bool fpv_sound_for_event(const GameEvent *e, SfxId *id, float *volume);
#define GAME_SOUND_FOR_EVENT fpv_sound_for_event

#define GAME_DEV_KEYS(w, in) fpv_dev_keys((w), (in))
/* Debug builds: the game's own scene variables (NEON_FPV_LEVEL, NEON_OBJECTIVE, NEON_SPOT, NEON_FPV_KILLCAM: game/dev_scene.c). */
void fpv_dev_scene(struct World *w, int stage);
#define GAME_DEV_SCENE(w, stage) fpv_dev_scene((w), (stage))

/* Every drawn frame of play: the mouse's motion since the last tick, kept
 * for the drawing (the view turns with it between ticks: world_yaw). */
void fpv_frame_input(struct World *w, const struct Input *in);
#define GAME_FRAME_INPUT fpv_frame_input

#define GAME_DEV_HELP "F2  NOCLIP: FLY THROUGH WALLS"

/* The launch screen's "craft" are this game's LOADOUTS (game/ship.h): the
 * engine's screens say LOADOUT, and the line of numbers under the chosen
 * one is the game's own (game/ship.c). */
#define GAME_WORD_CRAFT "LOADOUT"
struct ShipDef;
void fpv_loadout_stats(const struct ShipDef *def, char *text, size_t size);
#define GAME_SHIP_STATS fpv_loadout_stats

