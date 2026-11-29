/* =============================================================================
 * game/door.h: doors that slide open, the keycards that unlock some of them
 *
 * Decided 2026-11-29 (DESIGN.md, "doors and keycards"): a level may place
 * DOORS in its doorways: slabs that slide out of the way (up into the wall
 * above, sideways into the wall beside, or down into the floor) when
 * someone comes near, stay open while anyone is about, and slide shut a
 * moment after the last one has gone. A PLAIN door opens for the player and
 * for the monsters. A LOCKED door has a colour (red, blue, yellow) and opens
 * only for the player holding the KEYCARD of that colour; without it the
 * player is told ("YOU NEED THE BLUE KEY") once each time they walk up to
 * it, and the monsters never pass it (their walking map, game/nav.c, has no
 * way through a locked door). A door never closes on a body: it waits.
 *
 * Keycards are things the level places (THING_KEY_RED, _BLUE, _YELLOW):
 * walking into one takes it for the rest of the level (a death within the
 * level keeps it, as the terminals stay on); every level starts with none.
 *
 * Where the doors are lives in the Level (level.h's LevelDoor: the traces
 * read how open each one is); the rest of their state, and the keys held,
 * in the World's Doors. Pure rules: no drawing, no sound, no clock (the
 * ticks count the time). Everything heard goes out as an event.
 *
 * Ownership: a Doors is plain data inside the World; doors and keycards are
 * named by their index in the Level's doors[] and things[] arrays.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include "game/level.h"

typedef struct World World;

/* The last thing the doors had to say (the HUD shows it for a while). */
typedef enum DoorMessage {
    DOOR_MSG_NONE,
    DOOR_MSG_NEED_KEY,   /* the player walked up to a locked door without its key */
    DOOR_MSG_GOT_KEY,    /* a keycard was picked up */
} DoorMessage;

typedef struct Doors {
    bool        keys[KEY_COUNT];             /* by KeyColor: the player holds that key (KEY_NONE's unused) */
    bool        taken[LEVEL_MAX_THINGS];     /* by thing index: that keycard has been picked up */
    float       hold[LEVEL_MAX_DOORS];       /* by door: seconds it stays open with nobody near */
    bool        refused[LEVEL_MAX_DOORS];    /* by door: the player was told about its key on this visit */
    DoorMessage message;                     /* the last message ... */
    int         message_key;                 /* ... the KeyColor it is about ... */
    float       message_age;                 /* ... and seconds since it was said */
} Doors;

/* ---- Building a level ---------------------------------------------------- */

/* Places a door: a box from 'mins' to 'maxs' filling a doorway, of
 * material 'm' (how its slab looks), opening by moving along 'slide' (the
 * way and the distance: e.g. vec3(0, 3.6f, 0) rises 3.6 m into the wall
 * above). 'key': KEY_NONE for a plain door, else the keycard it needs. */
void level_door(Level *l, Vec3 mins, Vec3 maxs, Vec3 slide, KeyColor key, Material m);

/* Places a keycard of colour 'key' lying at 'pos' (on the floor). */
void level_keycard(Level *l, KeyColor key, Vec3 pos);

/* The key a thing of 'type' is (KEY_NONE: not a keycard). */
KeyColor door_key_of_thing(ThingType type);

/* The name of a key's colour, upper case, for the HUD ("BLUE"). Static. */
const char *door_key_name(KeyColor key);

/* ---- The rules ----------------------------------------------------------- */

/* A new level: no keys, every door shut. */
void doors_start(World *w);

/* One tick, while playing: keycards picked up; each door opens for whoever
 * is near and may pass it, waits, and closes when nobody is in its way;
 * the messages age. Events: EVT_KEY_PICKUP, EVT_DOOR_LOCKED, EVT_DOOR_OPEN,
 * EVT_DOOR_CLOSE. */
void doors_tick(World *w, float dt);

/* True if the player holds the key door 'd' needs (always for a plain door). */
bool doors_may_pass(const World *w, const LevelDoor *d);

/* How open door 'd' is between the last tick and this one ('alpha' 0..1),
 * for the drawing. */
float door_open_between(const LevelDoor *d, float alpha);
