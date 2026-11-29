/* =============================================================================
 * game/howto_pages.c: the words of HOW TO PLAY for Neon FPV
 *
 * The screen itself is the kit's (states/howto.c); the pages are the game's.
 * The words may only use the characters the vector font has (A-Z 0-9 - + .
 * : ! < > / % and space: no commas, brackets or apostrophes); a test checks
 * that.
 * ============================================================================= */
#include "states/howto.h"

/* 'static const': one table, built into the program, never changed. */
static const HowtoPage PAGES[] = {
    { "CONTROLS", "KEYS AND WHAT THEY DO", { 0.6f, 0.85f, 1.0f, 1.0f }, 6, {
        { ART_COUNT, { 1.0f, 1.0f, 1.0f, 1.0f }, { 1.0f, 0.85f, 0.3f, 1.0f }, false, "MOUSE", "LOOK ROUND. THE ARROW KEYS TOO" },
        { ART_COUNT, { 1.0f, 1.0f, 1.0f, 1.0f }, { 1.0f, 0.85f, 0.3f, 1.0f }, false, "W A S D", "MOVE AND STRAFE" },
        { ART_COUNT, { 1.0f, 1.0f, 1.0f, 1.0f }, { 1.0f, 0.85f, 0.3f, 1.0f }, false, "SPACE / CTRL", "JUMP AND CROUCH. HOLD JUMP TO HOP" },
        { ART_COUNT, { 1.0f, 1.0f, 1.0f, 1.0f }, { 1.0f, 0.85f, 0.3f, 1.0f }, false, "STRAFE JUMP", "HOP WHILE STRAFING AND TURN WITH THE MOUSE: FASTER" },
        { ART_COUNT, { 1.0f, 1.0f, 1.0f, 1.0f }, { 1.0f, 0.85f, 0.3f, 1.0f }, false, "LEFT BUTTON / E", "FIRE. E USES A TERMINAL" },
        { ART_COUNT, { 1.0f, 1.0f, 1.0f, 1.0f }, { 1.0f, 0.85f, 0.3f, 1.0f }, false, "SETTINGS", "CONTROLS CHANGES THE KEYS. A GAMEPAD WORKS TOO" },
    } },
    { "THE OUTPOST", "WHAT IS ON THE SCREEN", { 1.0f, 0.55f, 0.25f, 1.0f }, 5, {
        { ART_COUNT, { 1.0f, 1.0f, 1.0f, 1.0f }, { 0.55f, 0.75f, 0.45f, 1.0f }, false, "THE ZOMBIE", "SLOW BUT IT FINDS ITS WAY TO YOU. KEEP YOUR DISTANCE" },
        { ART_COUNT, { 1.0f, 1.0f, 1.0f, 1.0f }, { 1.0f, 0.85f, 0.3f, 1.0f }, false, "THE SHOTGUN", "EVERY PELLET THAT HITS COUNTS. GET CLOSE FOR MORE" },
        { ART_COUNT, { 1.0f, 1.0f, 1.0f, 1.0f }, { 0.95f, 0.95f, 0.95f, 1.0f }, false, "HEALTH", "A WHITE CASE WITH A RED CROSS: 25 HEALTH" },
        { ART_COUNT, { 1.0f, 1.0f, 1.0f, 1.0f }, { 0.4f, 0.9f, 0.4f, 1.0f }, false, "ARMOUR", "GREEN TAKES 30% OF EACH BLOW. YELLOW 60%" },
        { ART_COUNT, { 1.0f, 1.0f, 1.0f, 1.0f }, { 1.0f, 0.5f, 0.2f, 1.0f }, false, "LAVA", "IT BURNS. KEEP OUT OF THE FISSURE" },
    } },
    { "THE MISSION", "EACH LEVEL ASKS SOMETHING OF YOU", { 0.45f, 0.95f, 1.0f, 1.0f }, 4, {
        { ART_COUNT, { 1.0f, 1.0f, 1.0f, 1.0f }, { 1.0f, 0.72f, 0.3f, 1.0f }, false, "THE OBJECTIVE", "UPPER RIGHT: WHAT IS LEFT TO DO. POWER RELAYS 0 / 3" },
        { ART_COUNT, { 1.0f, 1.0f, 1.0f, 1.0f }, { 1.0f, 0.3f, 0.2f, 1.0f }, false, "TERMINALS", "A RED SCREEN IS OFF. WALK UP TO IT. LOOK AT IT. PRESS E" },
        { ART_COUNT, { 1.0f, 1.0f, 1.0f, 1.0f }, { 1.0f, 0.3f, 0.2f, 1.0f }, false, "THE EXIT", "A RED CAGE OF LIGHT HOLDS IT SHUT UNTIL THE WORK IS DONE" },
        { ART_COUNT, { 1.0f, 1.0f, 1.0f, 1.0f }, { 0.3f, 0.9f, 0.4f, 1.0f }, false, "DYING", "WHAT YOU SWITCHED ON STAYS ON. YOU COME BACK AT THE START" },
    } },
};

const HowtoPage *game_howto_pages(int *count)
{
    *count = (int)(sizeof PAGES / sizeof PAGES[0]);   /* bytes of the table / bytes of one page */
    return PAGES;   /* the array's name turns into a pointer to its first page */
}
