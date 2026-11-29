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
        { ART_COUNT, { 1.0f, 1.0f, 1.0f, 1.0f }, { 1.0f, 0.85f, 0.3f, 1.0f }, false, "LEFT BUTTON", "FIRE" },
        { ART_COUNT, { 1.0f, 1.0f, 1.0f, 1.0f }, { 1.0f, 0.85f, 0.3f, 1.0f }, false, "SETTINGS", "CONTROLS CHANGES THE KEYS. A GAMEPAD WORKS TOO" },
    } },
    { "THE STATION", "WHAT IS ON THE SCREEN", { 1.0f, 0.55f, 0.25f, 1.0f }, 2, {
        { ART_COUNT, { 1.0f, 1.0f, 1.0f, 1.0f }, { 1.0f, 0.5f, 0.2f, 1.0f }, false, "LAVA", "IT GLOWS AND IT WILL HURT. KEEP OUT" },
        { ART_COUNT, { 1.0f, 1.0f, 1.0f, 1.0f }, { 0.6f, 0.85f, 1.0f, 1.0f }, false, "THE HANGAR", "A TEST LEVEL. MONSTERS COME LATER" },
    } },
};

const HowtoPage *game_howto_pages(int *count)
{
    *count = (int)(sizeof PAGES / sizeof PAGES[0]);   /* bytes of the table / bytes of one page */
    return PAGES;   /* the array's name turns into a pointer to its first page */
}
