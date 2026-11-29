/* =============================================================================
 * game/story.c: the campaign's words (see story.h)
 *
 * THE PREMISE (DESIGN.md, "the story"): the player is the last technician
 * of Relay Seven, a signal outpost on the dusk world of Ossery. Spores came
 * up out of the deep forest; the colonists who breathed them turned. The
 * outpost has been dark for nine days and nobody beyond the sky knows.
 *   1 THE OUTPOST: restore three power relays; the beacon on the tower
 *     calls the station in orbit.
 *   2 ORBITAL STATION: the station answers with silence. Its reactor runs
 *     hot and the cargo bay is sealed: open two coolant valves to vent it;
 *     the logs say the spores came from below.
 *   3 THE FOREST: go down to where it began. Three spore vents breathe
 *     out of the old ruins; seal them and the altar's beacon opens the way.
 * ============================================================================= */
#include "game/story.h"

#include <SDL3/SDL.h>

/* 'static const': one table, built into the program, never changed. */
static const LevelStory STORIES[] = {
    { { "RELAY SEVEN HAS BEEN DARK FOR NINE DAYS.",
        "THE COLONISTS ARE NOT THE COLONISTS ANY MORE.",
        "RESTORE THE THREE POWER RELAYS AND LIGHT THE BEACON." },
      "POWER RELAYS", "E: RESTORE RELAY", "RELAY ONLINE", "BEACON LIT: THE PAD ON THE MESA IS OPEN",
      "PAD LOCKED: RESTORE THE RELAYS" },
    { { "THE STATION ANSWERED THE BEACON WITH SILENCE.",
        "ITS REACTOR RUNS HOT AND THE CARGO BAY IS SEALED.",
        "OPEN THE TWO COOLANT VALVES TO VENT THE CORE." },
      "COOLANT VALVES", "E: OPEN VALVE", "VALVE OPEN", "CORE VENTED: THE CARGO BAY IS OPEN",
      "BAY SEALED: OPEN THE VALVES" },
    { { "THE LOGS POINT DOWN: INTO THE DEEP FOREST.",
        "UNDER THE RUINS THREE VENTS BREATHE SPORES INTO THE DUSK.",
        "SEAL THE SPORE VENTS. GO DOWN TO WHERE IT BEGAN." },
      "SPORE VENTS", "E: SEAL VENT", "VENT SEALED", "THE ALTAR WAKES: THE DAIS IS OPEN",
      "THE DAIS IS SHUT: SEAL THE VENTS" },
};
enum { STORY_COUNT = (int)(sizeof STORIES / sizeof STORIES[0]) };

/* A level the table does not reach yet. */
static const LevelStory PLAIN = {
    { "FIND THE WAY ON.", NULL, NULL },
    "TERMINALS", "E: USE", "TERMINAL ON", "THE EXIT IS OPEN", "EXIT LOCKED",
};

static const char *const ENDING[] = {
    "THE SIGNAL CARRIES BEYOND THE SKY OF OSSERY.",
    "SOMEONE IS COMING.",
    "UNTIL THEN THE BEACON BURNS AND RELAY SEVEN HOLDS.",
};

const LevelStory *story_for_level(int level)
{
    if (level < 0 || level >= STORY_COUNT) return &PLAIN;
    return &STORIES[level];
}

const char *const *story_ending(int *count)
{
    *count = (int)SDL_arraysize(ENDING);
    return ENDING;
}
