/* =============================================================================
 * game/ship.h: the three LOADOUTS the player can start a run with
 *
 * The engine's launch screen offers three "craft" (its word; this game's is
 * LOADOUT, GAME_WORD_CRAFT in game/game_info.h). Decided 2026-11-29
 * (DESIGN.md): they are the kit a run starts with, and starts again with
 * after every death:
 *
 *   TROOPER     the balanced start: the shotgun, full health, no armour,
 *               the plain speed. Always open
 *   DEMOLITION  the rocket launcher in hand with a few rockets, fewer
 *               shells, yellow armour, slower on foot
 *   SCOUT       the plasma rifle in hand with cells, less health (and a
 *               lower cap for the health pickups), faster on foot
 *
 * The table is data in code (a ShipDef per loadout: the name, the line about
 * it, the colour); its NUMBERS come from data/tuning.cfg (one row per number,
 * a column per loadout: loadout_health, loadout_speed...). The World puts a
 * loadout on the player in game/loadout.c (loadout_apply).
 *
 * UNLOCKS are decided by events (ship_unlocked_by): the App listens on the
 * event bus and remembers what was earned in the save file, so the game
 * rules never know which loadouts are open. A loadout opens when the exit of
 * the campaign's level tune.loadout_unlock_level[i] is reached (0: on the
 * first game started).
 *
 * The kit uses ShipType, SHIP_BALANCED (the one always open), SHIP_FAST and
 * SHIP_HEAVY (the names of the second and third in its save file), SHIP_COUNT,
 * ship_def (name, about, unlock_text, color), ship_unlocked_by and
 * ship_draw; the launch screen's line of numbers comes from the game's own
 * GAME_SHIP_STATS hook (fpv_loadout_stats). The save file and the
 * high-score table keep the loadout as its number (0..2): keep the order.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include "core/events.h"
#include "core/math.h"
#include "render/renderer.h"
#include "render/art.h"
#include "game/weapons.h"   /* WeaponId */
#include "game/vitals.h"    /* ArmourType */

typedef enum ShipType {
    SHIP_TROOPER,                    /* the balanced start */
    SHIP_DEMOLITION,                 /* rockets and armour, slower */
    SHIP_SCOUT,                      /* plasma, faster, less health */
    SHIP_COUNT,
    /* The kit's names for the three places (its save file, systems/save.c,
     * keeps "ship_fast_unlocked" and "ship_heavy_unlocked" by them): */
    SHIP_BALANCED = SHIP_TROOPER,    /* the one that is always open */
    SHIP_FAST     = SHIP_DEMOLITION,
    SHIP_HEAVY    = SHIP_SCOUT
} ShipType;

typedef struct ShipDef {
    const char *name;         /* "SCOUT" */
    const char *about;        /* one line for the launch screen */
    const char *unlock_text;  /* how to earn it ("" for the one that is always open) */
    ArtId       art;          /* its picture (optional: the vector icon of its weapon is drawn without it) */
    Color       color;        /* its neon colour (the icon, its name) */
    /* Filled in from the tuning file every time the row is read: */
    WeaponId    weapon;       /* the weapon in hand at the start (the shotgun is always held too) */
    int         weapon_ammo;  /* that weapon's ammo at the start (none for the shotgun: see 'shells') */
    int         shells;       /* the shotgun's shells at the start */
    float       health;       /* x tune.player_health at the start, and x tune.health_max for pickups */
    int         armour;       /* armour points worn at the start (0: none) */
    ArmourType  armour_type;  /* its kind (ARMOUR_NONE when 'armour' is 0) */
    float       speed;        /* x the walking and running speed */
    int         unlock_level; /* the level (from 1) whose exit opens it; 0: the first game started */
} ShipDef;

/* The loadout's row (an out-of-range type gives the trooper's). The pointer
 * is into a static table: never free it, and read it at once (the next call
 * may refresh the numbers). */
const ShipDef *ship_def(ShipType type);

/* True if event 'e' earns loadout 'type': the exit of its unlock level
 * reached (EVT_LEVEL_EXIT), or with an unlock level of 0 the first game
 * started. Never from a cheated game or the demo; never for the trooper
 * (it needs no earning). */
bool ship_unlocked_by(ShipType type, const GameEvent *e);

/* Draws loadout 'type''s icon centred on 'pos', 'height' units tall: its
 * weapon from the side, muzzle to the right, in its colour, lit by 'lit'
 * (1 = normal); 'tilt' (-1..1) leans a picture. The picture if 'art' has
 * it, else the vector icon. 'art' may be NULL. */
void ship_draw(Renderer *r, const Art *art, ShipType type, Vec2 pos, float height, float tilt, float lit);

/* GAME_SHIP_STATS: the launch screen's line of numbers about a loadout
 * ("HEALTH 75  ARMOUR 0  SPEED 120%  CELLS 60") into 'text' ('size' bytes,
 * always ended). */
void fpv_loadout_stats(const ShipDef *def, char *text, size_t size);
