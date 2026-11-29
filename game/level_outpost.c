/* =============================================================================
 * game/level_outpost.c: the outpost, a futuristic base on a planet's surface
 *
 * The level the game is played in (level_build_play). Built in code with the
 * helpers of level.h. Metres; x east, y up, z north; the dust's top is
 * y = 0. The playable ground is about 100 m square (x and z -51..51, held
 * in by invisible MAT_CLIP walls); beyond it a plain runs out to mountains
 * and mesas on the horizon, under a dusk sky with a ringed gas giant.
 *
 * The places, from the player's start in the south-west (looking north-east):
 *   - the MAIN HALL in the north middle (x -12..12, z 12..32): an airlock
 *     corridor from the south, a lit room with a holo-table and a window,
 *     a door to the east, and outside stairs on its east wall to the roof;
 *   - the TOWER in the west (x -38..-30, z 10..22, its deck 6.4 m up): stairs
 *     from the south, and a WALKWAY east from it to the hall's roof;
 *   - the LAVA FISSURE across the east half (z about -6..-1, from x 8 to the
 *     edge), its lips of rock, crossed by a BRIDGE at x 34;
 *   - the LANDING PAD in the south-east with a parked shuttle, and cargo;
 *   - the MESA in the north-east, 3 m up a ramp, with antenna masts and a hut
 *     (a store room behind a door locked with the red key, found in the hall);
 *   - crystals in the north-west, rock outcrops and terraces everywhere.
 * Walkable throughout with Quake's movement: steps at most 0.49 m, slopes
 * under 20 degrees; the lava lies 1.2 m below the lips, low enough to jump
 * out of.
 *
 * Every brush is a few faces, so the whole level is a few thousand
 * triangles, far inside the 3D pass's budget (tests/test_level.c counts).
 * ============================================================================= */
#include "game/level.h"
#include "game/monster.h"   /* MonsterKind: the placed monsters */
#include "game/objective.h" /* level_terminal, level_beacon */
#include "game/flora.h"     /* the alien plants on the open ground */
#include "game/door.h"      /* level_door, level_keycard */

#include <SDL3/SDL.h>

/* Light colours (HDR: 1 is bright). */
static const Color LAVA_GLOW = { 2.40f, 0.80f, 0.20f, 1 };
static const Color LAMP      = { 1.05f, 1.00f, 0.90f, 1 };
static const Color TEAL      = { 0.35f, 0.95f, 1.05f, 1 };
static const Color RED       = { 1.60f, 0.12f, 0.05f, 1 };

/* The heights everything is built to. */
static const float FLOOR_TOP = 0.3f;    /* the hall's floor: one step up from the dust */
static const float WALL_TOP  = 5.8f;    /* the hall's walls; the roof and the walkways lie on top */
static const float DECK_TOP  = 6.4f;    /* the roof, the walkway, the tower's deck */
static const float LAVA_TOP  = -1.2f;
static const float MESA_TOP  = 3.04f;   /* the mesa's dust */

/* A repeatable number 0..1 for 'i' (an integer hash): the variety of the
 * rocks, the same on every build (the level is part of the rules). */
static float vary(int i)
{
    Uint32 x = (Uint32)i * 2654435761u;
    x ^= x >> 15;
    x *= 2246822519u;
    x ^= x >> 13;
    return (float)(x & 0xffffu) / 65535.0f;
}

/* A rock: an upright prism of 5 to 7 sides with its top cut off at two
 * slants, each 'seed' a different shape. */
static void rock(Level *l, Vec3 base, float radius, float height, int seed)
{
    Brush3 *b = level_prism(l, base, radius, height, 5 + (int)(vary(seed) * 2.99f), MAT_ROCK);
    if (b == NULL) return;
    const float a = vary(seed + 1) * 2.0f * SDL_PI_F, c = vary(seed + 2) * 2.0f * SDL_PI_F;
    const float lean = 0.25f + 0.35f * vary(seed + 3);   /* how steeply the slants fall */
    brush3_cut(b, vec3(base.x, base.y + height * 0.9f, base.z), vec3(SDL_cosf(a) * lean, 1.0f, SDL_sinf(a) * lean));
    brush3_cut(b, vec3(base.x, base.y + height * 0.75f, base.z), vec3(SDL_cosf(c) * lean * 2.0f, 1.0f, SDL_sinf(c) * lean * 2.0f));
}

/* A point light with a glowing box at it (a lamp you can see). */
static void lamp(Level *l, Vec3 at, float size, float radius, Color color, Material m)
{
    level_box(l, vec3(at.x - size, at.y - size, at.z - size), vec3(at.x + size, at.y + size, at.z + size), m);
    level_light(l, at, radius, color);
}

/* ---- The ground and the fissure ------------------------------------------- */

/* One stretch of the fissure: x0..x1 east, open between 'south' and 'north'. */
typedef struct Gap { float x0, x1, south, north; } Gap;

static const Gap FISSURE[] = {
    {  8.0f, 14.0f, -4.0f, -1.5f },
    { 14.0f, 22.0f, -5.0f, -1.0f },
    { 22.0f, 30.0f, -6.0f, -1.5f },
    { 30.0f, 38.0f, -5.5f, -0.5f },
    { 38.0f, 46.0f, -6.5f, -1.5f },
    { 46.0f, 52.0f, -6.0f, -1.0f },
};
enum { FISSURE_COUNT = (int)(sizeof FISSURE / sizeof FISSURE[0]) };   /* sizeof: the array's bytes over one entry's */

static void build_ground(Level *l)
{
    const float LIP = 1.2f;   /* the rock along each side of the fissure */
    level_box(l, vec3(-52, -3, -52), vec3(8, 0, 52), MAT_SAND);   /* west of it: one slab */
    for (int i = 0; i < FISSURE_COUNT; i++) {
        const Gap *g = &FISSURE[i];
        level_box(l, vec3(g->x0, -3, -52), vec3(g->x1, 0, g->south - LIP), MAT_SAND);
        level_box(l, vec3(g->x0, -3, g->south - LIP), vec3(g->x1, 0, g->south), MAT_ROCK);
        level_box(l, vec3(g->x0, -3, g->north), vec3(g->x1, 0, g->north + LIP), MAT_ROCK);
        level_box(l, vec3(g->x0, -3, g->north + LIP), vec3(g->x1, 0, 52), MAT_SAND);
        /* Its glow, low in it, and a few rocks on its lips (none at the bridge). */
        level_light(l, vec3((g->x0 + g->x1) * 0.5f, -0.5f, (g->south + g->north) * 0.5f), 10.0f, LAVA_GLOW);
        if (i != 3) {
            rock(l, vec3(g->x0 + 2.0f, LAVA_TOP, g->south - 0.2f), 0.9f, 2.0f, 100 + i);
            rock(l, vec3(g->x1 - 2.5f, LAVA_TOP, g->north + 0.2f), 0.8f, 1.8f, 110 + i);
        }
    }
    level_box(l, vec3(8, -3, -8), vec3(52, LAVA_TOP, 1), MAT_LAVA);
    rock(l, vec3(8.6f, LAVA_TOP, -2.8f), 1.0f, 2.2f, 120);   /* its west end */
    /* The plain beyond the edge, a little lower, out to the horizon. */
    level_box(l, vec3(-900, -8, 52), vec3(900, -0.25f, 900), MAT_SAND);
    level_box(l, vec3(-900, -8, -900), vec3(900, -0.25f, -52), MAT_SAND);
    level_box(l, vec3(-900, -8, -52), vec3(-52, -0.25f, 52), MAT_SAND);
    level_box(l, vec3(52, -8, -52), vec3(900, -0.25f, 52), MAT_SAND);
}

/* The bridge over the fissure at x 33..35: a deck, rails, two piers. */
static void build_bridge(Level *l)
{
    const Gap *g = &FISSURE[3];
    level_box(l, vec3(33, -0.3f, g->south), vec3(35, 0, g->north), MAT_TRIM);
    level_box(l, vec3(32.9f, 0, g->south - 0.2f), vec3(33.05f, 1.0f, g->north + 0.2f), MAT_TRIM);
    level_box(l, vec3(34.95f, 0, g->south - 0.2f), vec3(35.1f, 1.0f, g->north + 0.2f), MAT_TRIM);
    level_prism(l, vec3(34, LAVA_TOP, -3.8f), 0.35f, 0.9f, 8, MAT_TRIM);
    level_prism(l, vec3(34, LAVA_TOP, -2.2f), 0.35f, 0.9f, 8, MAT_TRIM);
    /* Hazard stripes where it begins and ends. */
    level_box(l, vec3(33, 0, g->south - 0.8f), vec3(35, 0.03f, g->south), MAT_HAZARD);
    level_box(l, vec3(33, 0, g->north), vec3(35, 0.03f, g->north + 0.8f), MAT_HAZARD);
    level_box(l, vec3(32.85f, 1.0f, g->south - 0.25f), vec3(33.1f, 1.2f, g->south - 0.05f), MAT_WARNING);
    level_box(l, vec3(34.9f, 1.0f, g->north + 0.05f), vec3(35.15f, 1.2f, g->north + 0.25f), MAT_WARNING);
}

/* ---- The main hall ----------------------------------------------------------- */

/* Its floor, walls (round two doors and a window), roof and parapet. */
static void build_hall_shell(Level *l)
{
    level_box(l, vec3(-12, 0, 12), vec3(12, FLOOR_TOP, 32), MAT_FLOOR);
    /* South wall round the door x -2..2, 3.6 m high. */
    level_box(l, vec3(-12, 0, 12), vec3(-2, WALL_TOP, 12.5f), MAT_HULL);
    level_box(l, vec3(2, 0, 12), vec3(12, WALL_TOP, 12.5f), MAT_HULL);
    level_box(l, vec3(-2, 3.6f, 12), vec3(2, WALL_TOP, 12.5f), MAT_HULL);
    /* East wall round its door z 20..23; the west wall whole. */
    level_box(l, vec3(11.5f, 0, 12.5f), vec3(12, WALL_TOP, 20), MAT_HULL);
    level_box(l, vec3(11.5f, 0, 23), vec3(12, WALL_TOP, 31.5f), MAT_HULL);
    level_box(l, vec3(11.5f, 3.6f, 20), vec3(12, WALL_TOP, 23), MAT_HULL);
    level_box(l, vec3(-12, 0, 12.5f), vec3(-11.5f, WALL_TOP, 31.5f), MAT_HULL);
    /* North wall round a window x -6..6, y 1.5..4.2: its pane is clip, its mullions trim. */
    level_box(l, vec3(-12, 0, 31.5f), vec3(-6, WALL_TOP, 32), MAT_HULL);
    level_box(l, vec3(6, 0, 31.5f), vec3(12, WALL_TOP, 32), MAT_HULL);
    level_box(l, vec3(-6, 0, 31.5f), vec3(6, 1.5f, 32), MAT_HULL);
    level_box(l, vec3(-6, 4.2f, 31.5f), vec3(6, WALL_TOP, 32), MAT_HULL);
    level_box(l, vec3(-6, 1.5f, 31.5f), vec3(6, 4.2f, 32), MAT_CLIP);
    for (int i = -2; i <= 2; i++) {
        const float x = (float)i * 2.4f;
        level_box(l, vec3(x - 0.08f, 1.5f, 31.6f), vec3(x + 0.08f, 4.2f, 31.9f), MAT_TRIM);
    }
    /* The roof overhangs; a parapet round it, open where the walkway (west)
     * and the outside stairs' landing (east) meet it. */
    level_box(l, vec3(-12.5f, WALL_TOP, 11.5f), vec3(12.5f, DECK_TOP, 32.5f), MAT_HULL);
    const float P = DECK_TOP + 0.8f;
    level_box(l, vec3(-12.5f, DECK_TOP, 11.5f), vec3(12.5f, P, 11.8f), MAT_TRIM);
    level_box(l, vec3(-12.5f, DECK_TOP, 32.2f), vec3(12.5f, P, 32.5f), MAT_TRIM);
    level_box(l, vec3(-12.5f, DECK_TOP, 11.8f), vec3(-12.2f, P, 18), MAT_TRIM);
    level_box(l, vec3(-12.5f, DECK_TOP, 21), vec3(-12.2f, P, 32.2f), MAT_TRIM);
    level_box(l, vec3(12.2f, DECK_TOP, 11.8f), vec3(12.5f, P, 21), MAT_TRIM);
    level_box(l, vec3(12.2f, DECK_TOP, 23.05f), vec3(12.5f, P, 32.2f), MAT_TRIM);
    /* A glowing band round the outside under the eaves. */
    level_box(l, vec3(-12.06f, 5.0f, 11.94f), vec3(12.06f, 5.25f, 12), MAT_GLASS);
    level_box(l, vec3(-12.06f, 5.0f, 32), vec3(12.06f, 5.25f, 32.06f), MAT_GLASS);
    level_box(l, vec3(-12.06f, 5.0f, 12), vec3(-12, 5.25f, 32), MAT_GLASS);
    level_box(l, vec3(12, 5.0f, 12), vec3(12.06f, 5.25f, 32), MAT_GLASS);
    /* Angled buttresses down the long walls, and a skylight and a mast on the roof. */
    const float zs[2][2] = { { 14.0f, 29.0f }, { 14.0f, 17.5f } };
    for (int k = 0; k < 2; k++) {
        level_ramp(l, vec3(-15, 0, zs[0][k] - 0.5f), vec3(-12, 4.6f, zs[0][k] + 0.5f), vec3(-1, 0, 0), 0.4f, MAT_HULL);
        level_ramp(l, vec3(12, 0, zs[1][k] - 0.5f), vec3(15, 4.6f, zs[1][k] + 0.5f), vec3(1, 0, 0), 0.4f, MAT_HULL);
    }
    level_prism(l, vec3(0, DECK_TOP, 22), 3.0f, 0.5f, 8, MAT_GLASS);
    level_prism(l, vec3(-8, DECK_TOP, 28), 0.15f, 5.0f, 6, MAT_TRIM);
    lamp(l, vec3(-8, DECK_TOP + 5.2f, 28), 0.2f, 6.0f, RED, MAT_WARNING);
}

/* Inside: ceiling lights, columns, a holo-table, consoles, lockers. */
static void build_hall_inside(Level *l)
{
    const float strips[3] = { 16.0f, 22.0f, 28.0f };
    for (int i = 0; i < 3; i++) {
        level_box(l, vec3(-9, WALL_TOP - 0.2f, strips[i] - 0.25f), vec3(9, WALL_TOP, strips[i] + 0.25f), MAT_LIGHT);
        level_light(l, vec3(-6, 4.8f, strips[i]), 11.0f, LAMP);
        level_light(l, vec3(6, 4.8f, strips[i]), 11.0f, LAMP);
    }
    const float cx[2] = { -6.0f, 6.0f }, cz[2] = { 17.5f, 26.5f };
    for (int i = 0; i < 2; i++) {
        for (int j = 0; j < 2; j++) {
            level_prism(l, vec3(cx[i], FLOOR_TOP, cz[j]), 0.45f, WALL_TOP - FLOOR_TOP, 8, MAT_TRIM);
            level_prism(l, vec3(cx[i], 2.6f, cz[j]), 0.52f, 0.2f, 8, MAT_LIGHT);
        }
    }
    level_prism(l, vec3(0, FLOOR_TOP, 22), 1.8f, 0.8f, 8, MAT_TRIM);
    level_prism(l, vec3(0, FLOOR_TOP + 0.8f, 22), 1.95f, 0.08f, 8, MAT_GLASS);
    level_light(l, vec3(0, 2.4f, 22), 7.0f, TEAL);
    /* Consoles along the west wall, their screens on the wall above them. */
    const float desks[3] = { 15.5f, 22.0f, 28.5f };
    for (int i = 0; i < 3; i++) {
        level_box(l, vec3(-11.5f, FLOOR_TOP, desks[i] - 1.0f), vec3(-10.7f, 1.15f, desks[i] + 1.0f), MAT_TRIM);
        level_box(l, vec3(-11.5f, 1.5f, desks[i] - 0.9f), vec3(-11.42f, 2.5f, desks[i] + 0.9f), MAT_GLASS);
    }
    /* Lockers on the east wall north of the door, crates by the south door. */
    level_box(l, vec3(10.8f, FLOOR_TOP, 24.0f), vec3(11.5f, 2.4f, 27.4f), MAT_HULL);
    level_box(l, vec3(10.8f, FLOOR_TOP, 27.6f), vec3(11.5f, 2.4f, 31.0f), MAT_HULL);
    level_box(l, vec3(8, FLOOR_TOP, 13.0f), vec3(10, 1.5f, 15.0f), MAT_CRATE);
    level_box(l, vec3(-10, FLOOR_TOP, 13.0f), vec3(-8.6f, 1.0f, 14.4f), MAT_CRATE);
    /* A skirting of trim along the inside of the walls. */
    level_box(l, vec3(-11.5f, FLOOR_TOP, 12.5f), vec3(-11.4f, 0.55f, 31.5f), MAT_TRIM);
    level_box(l, vec3(11.4f, FLOOR_TOP, 12.5f), vec3(11.5f, 0.55f, 20), MAT_TRIM);
}

/* The airlock corridor from the south (z 4..12) and the light over its mouth. */
static void build_corridor(Level *l)
{
    level_box(l, vec3(-2, 0, 4), vec3(2, FLOOR_TOP, 12), MAT_FLOOR);
    level_box(l, vec3(-2.5f, 0, 4), vec3(-2, 4, 12), MAT_HULL);
    level_box(l, vec3(2, 0, 4), vec3(2.5f, 4, 12), MAT_HULL);
    level_box(l, vec3(-2.6f, 4, 3.8f), vec3(2.6f, 4.4f, 12), MAT_HULL);
    /* The frame round its mouth: two jambs and a header; hazard on the sill. */
    level_box(l, vec3(-2.7f, 0, 3.7f), vec3(-1.9f, 4.4f, 4.1f), MAT_TRIM);
    level_box(l, vec3(1.9f, 0, 3.7f), vec3(2.7f, 4.4f, 4.1f), MAT_TRIM);
    level_box(l, vec3(-1.9f, 3.4f, 3.7f), vec3(1.9f, 4.4f, 4.1f), MAT_TRIM);
    level_box(l, vec3(-1.5f, 3.5f, 3.62f), vec3(1.5f, 3.7f, 3.7f), MAT_LIGHT);
    level_box(l, vec3(-1.9f, FLOOR_TOP, 4.1f), vec3(1.9f, FLOOR_TOP + 0.02f, 4.6f), MAT_HAZARD);
    level_box(l, vec3(-0.3f, 3.85f, 5), vec3(0.3f, 4.0f, 11), MAT_LIGHT);
    level_light(l, vec3(0, 3.2f, 8), 8.0f, LAMP);
    level_light(l, vec3(0, 3.2f, 2.4f), 9.0f, LAMP);
    /* Windows down its sides. */
    level_box(l, vec3(-2.56f, 1.5f, 6), vec3(-2.5f, 2.6f, 10), MAT_GLASS);
    level_box(l, vec3(2.5f, 1.5f, 6), vec3(2.56f, 2.6f, 10), MAT_GLASS);
}

/* Outside stairs up the hall's east wall (rising south) to a landing at the
 * roof, over the east door; a lamp by that door. */
static void build_hall_stairs(Level *l)
{
    level_stairs(l, vec3(13.75f, 0, 31.5f), vec3(0, 0, -1), 13, DECK_TOP / 13.0f, 0.65f, 2.5f, MAT_TRIM);
    level_box(l, vec3(12.5f, WALL_TOP, 21), vec3(15, DECK_TOP, 23.05f), MAT_FLOOR);
    level_box(l, vec3(14.85f, DECK_TOP, 21), vec3(15, DECK_TOP + 1.0f, 23.05f), MAT_TRIM);
    level_box(l, vec3(12.5f, DECK_TOP, 20.85f), vec3(15, DECK_TOP + 1.0f, 21), MAT_TRIM);
    level_box(l, vec3(12, 3.7f, 20.2f), vec3(12.2f, 3.9f, 22.8f), MAT_LIGHT);
    level_light(l, vec3(13.2f, 3.0f, 21.5f), 8.0f, LAMP);
}

/* ---- The tower and the walkway ---------------------------------------------- */

static void build_tower(Level *l)
{
    /* Its core and four legs; the deck on them; stairs up from the south. */
    level_box(l, vec3(-36, 0, 13), vec3(-32, WALL_TOP, 19), MAT_HULL);
    const float lx[2] = { -37.6f, -30.4f }, lz[2] = { 10.4f, 21.6f };
    for (int i = 0; i < 2; i++) {
        for (int j = 0; j < 2; j++) level_prism(l, vec3(lx[i], 0, lz[j]), 0.35f, WALL_TOP, 6, MAT_TRIM);
    }
    level_box(l, vec3(-38, WALL_TOP, 10), vec3(-30, DECK_TOP, 22), MAT_FLOOR);
    level_stairs(l, vec3(-34, 0, 1.55f), vec3(0, 0, 1), 13, DECK_TOP / 13.0f, 0.65f, 3.0f, MAT_TRIM);
    /* Railings, open at the stairs (south) and at the walkway (east). */
    const float R = DECK_TOP + 1.0f;
    level_box(l, vec3(-38, DECK_TOP, 10), vec3(-37.85f, R, 22), MAT_TRIM);
    level_box(l, vec3(-38, DECK_TOP, 21.85f), vec3(-30, R, 22), MAT_TRIM);
    level_box(l, vec3(-30.15f, DECK_TOP, 10), vec3(-30, R, 18), MAT_TRIM);
    level_box(l, vec3(-30.15f, DECK_TOP, 21), vec3(-30, R, 21.85f), MAT_TRIM);
    level_box(l, vec3(-38, DECK_TOP, 10), vec3(-35.5f, R, 10.15f), MAT_TRIM);
    level_box(l, vec3(-32.5f, DECK_TOP, 10), vec3(-30, R, 10.15f), MAT_TRIM);
    /* A lookout booth with a window, a mast with a beacon, a lamp. */
    level_box(l, vec3(-37.85f, DECK_TOP, 12), vec3(-35.8f, DECK_TOP + 2.4f, 15), MAT_HULL);
    level_box(l, vec3(-35.8f, DECK_TOP + 1.2f, 12.3f), vec3(-35.74f, DECK_TOP + 2.0f, 14.7f), MAT_GLASS);
    level_prism(l, vec3(-36.8f, DECK_TOP, 20.8f), 0.15f, 9.0f, 6, MAT_TRIM);
    lamp(l, vec3(-36.8f, DECK_TOP + 9.2f, 20.8f), 0.22f, 7.0f, RED, MAT_WARNING);
    level_light(l, vec3(-33, DECK_TOP + 2.5f, 16), 10.0f, LAMP);
    level_light(l, vec3(-34, 3.0f, 0.5f), 9.0f, LAMP);   /* the foot of the stairs */
}

/* From the tower's deck east to the hall's roof, 6.4 m up. */
static void build_walkway(Level *l)
{
    level_box(l, vec3(-30, WALL_TOP, 18), vec3(-12.5f, DECK_TOP, 21), MAT_FLOOR);
    level_box(l, vec3(-30, DECK_TOP, 18), vec3(-12.5f, DECK_TOP + 1.0f, 18.12f), MAT_TRIM);
    level_box(l, vec3(-30, DECK_TOP, 20.88f), vec3(-12.5f, DECK_TOP + 1.0f, 21), MAT_TRIM);
    level_box(l, vec3(-30, WALL_TOP - 0.12f, 17.94f), vec3(-12.5f, WALL_TOP, 18.0f), MAT_GLASS);
    level_box(l, vec3(-30, WALL_TOP - 0.12f, 21.0f), vec3(-12.5f, WALL_TOP, 21.06f), MAT_GLASS);
    const float sx[2] = { -24.0f, -18.0f };
    for (int i = 0; i < 2; i++) {
        level_prism(l, vec3(sx[i], 0, 18.3f), 0.25f, WALL_TOP, 6, MAT_TRIM);
        level_prism(l, vec3(sx[i], 0, 20.7f), 0.25f, WALL_TOP, 6, MAT_TRIM);
    }
    level_light(l, vec3(-21, DECK_TOP + 1.5f, 19.5f), 9.0f, TEAL);
}

/* ---- The landing pad, its shuttle, the cargo --------------------------------- */

static const Vec3 PAD = { 28.0f, 0.0f, -30.0f };

static void build_pad(Level *l)
{
    level_prism(l, PAD, 9.0f, 0.4f, 8, MAT_HAZARD);
    level_prism(l, PAD, 8.2f, 0.42f, 8, MAT_FLOOR);
    /* Beacons at its corners (the corners of the octagon lie between its sides). */
    for (int k = 0; k < 8; k++) {
        const float a = ((float)k + 0.5f) * SDL_PI_F * 0.25f;
        const Vec3 at = vec3(PAD.x + SDL_sinf(a) * 9.0f, 0.55f, PAD.z + SDL_cosf(a) * 9.0f);
        level_box(l, vec3(at.x - 0.15f, 0.4f, at.z - 0.15f), vec3(at.x + 0.15f, 0.7f, at.z + 0.15f), MAT_LIGHT);
    }
    level_light(l, vec3(PAD.x - 6, 3.0f, PAD.z + 5), 12.0f, TEAL);
    level_light(l, vec3(PAD.x + 6, 3.0f, PAD.z - 5), 12.0f, TEAL);
}

/* A shuttle parked on the pad, nose north: a wedge of a body, swept wings,
 * a fin, a canopy, glowing engines, three legs. */
static void build_shuttle(Level *l)
{
    Brush3 *b = level_box(l, vec3(26.6f, 1.0f, -36), vec3(29.4f, 3.3f, -25.5f), MAT_HULL);
    if (b != NULL) {
        brush3_cut(b, vec3(28, 3.3f, -28.5f), vec3(0, 1, 0.9f));     /* the top slopes down to the nose */
        brush3_cut(b, vec3(28, 1.0f, -27.0f), vec3(0, -1, 0.7f));    /* the belly rises to it */
        brush3_cut(b, vec3(29.4f, 2, -28.5f), vec3(1, 0, 0.35f));    /* the sides taper */
        brush3_cut(b, vec3(26.6f, 2, -28.5f), vec3(-1, 0, 0.35f));
        brush3_cut(b, vec3(29.4f, 3.0f, -30), vec3(1, 1.2f, 0));     /* chamfered shoulders */
        brush3_cut(b, vec3(26.6f, 3.0f, -30), vec3(-1, 1.2f, 0));
    }
    Brush3 *canopy = level_box(l, vec3(27.3f, 3.0f, -30.8f), vec3(28.7f, 3.6f, -28.6f), MAT_GLASS);
    if (canopy != NULL) brush3_cut(canopy, vec3(28, 3.6f, -29.6f), vec3(0, 1, 1.1f));
    Brush3 *wings = level_box(l, vec3(22.5f, 1.5f, -35), vec3(33.5f, 1.8f, -30), MAT_HULL);
    if (wings != NULL) {
        brush3_cut(wings, vec3(33.5f, 1.6f, -33), vec3(1, 0, 0.8f));
        brush3_cut(wings, vec3(22.5f, 1.6f, -33), vec3(-1, 0, 0.8f));
    }
    Brush3 *fin = level_box(l, vec3(27.85f, 3.0f, -36), vec3(28.15f, 5.4f, -33), MAT_HULL);
    if (fin != NULL) brush3_cut(fin, vec3(28, 5.4f, -35.2f), vec3(0, 1, 0.8f));
    level_box(l, vec3(26.9f, 1.3f, -36.5f), vec3(29.1f, 2.9f, -35.9f), MAT_TRIM);
    level_box(l, vec3(27.2f, 1.5f, -36.6f), vec3(28.8f, 2.7f, -36.5f), MAT_LIGHT);
    level_light(l, vec3(28, 2.1f, -38.0f), 6.0f, TEAL);
    level_box(l, vec3(22.55f, 1.5f, -35.0f), vec3(22.85f, 1.8f, -34.3f), MAT_WARNING);
    level_box(l, vec3(33.15f, 1.5f, -35.0f), vec3(33.45f, 1.8f, -34.3f), MAT_WARNING);
    /* Its legs, down to the pad. */
    level_box(l, vec3(27.85f, 0.42f, -28.2f), vec3(28.15f, 1.2f, -27.9f), MAT_TRIM);
    level_box(l, vec3(26.75f, 0.42f, -34.2f), vec3(27.05f, 1.2f, -33.9f), MAT_TRIM);
    level_box(l, vec3(28.95f, 0.42f, -34.2f), vec3(29.25f, 1.2f, -33.9f), MAT_TRIM);
}

/* Containers and crates: by the pad, along the south, by the corridor. */
static void build_cargo(Level *l)
{
    level_box(l, vec3(14, 0, -40), vec3(16.4f, 2.4f, -37.6f), MAT_CRATE);
    level_box(l, vec3(16.6f, 0, -40), vec3(19, 2.4f, -37.6f), MAT_CRATE);
    level_box(l, vec3(15.2f, 2.4f, -39.6f), vec3(17.6f, 4.8f, -37.2f), MAT_CRATE);
    level_box(l, vec3(18, 0, -47), vec3(30, 2.6f, -44.4f), MAT_HULL);
    level_box(l, vec3(18, 2.6f, -46.8f), vec3(30, 2.75f, -44.6f), MAT_TRIM);
    level_box(l, vec3(31, 0, -47), vec3(43, 2.6f, -44.4f), MAT_CRATE);
    level_box(l, vec3(36, 2.6f, -46.8f), vec3(42, 5.2f, -44.6f), MAT_HULL);
    level_box(l, vec3(5, 0, 6), vec3(6.8f, 1.2f, 7.8f), MAT_CRATE);
    level_box(l, vec3(6, 0, 8.2f), vec3(7.2f, 0.8f, 9.4f), MAT_CRATE);
    level_box(l, vec3(-6.8f, 0, 6), vec3(-5, 1.6f, 9), MAT_CRATE);
    /* A low crate to step onto, and a stack on it. */
    level_box(l, vec3(-18, 0, -46), vec3(-16, 0.45f, -44), MAT_CRATE);
    level_box(l, vec3(-18, 0, -43.8f), vec3(-15.6f, 0.9f, -41.4f), MAT_CRATE);
    level_box(l, vec3(-18, 0, -41.2f), vec3(-15.6f, 2.0f, -38.8f), MAT_CRATE);
}

/* ---- The mesa, the terraces, the crystals ------------------------------------ */

/* An antenna mast standing at (x, y, z): a footing, the mast, two cross
 * bars, a red beacon on top. */
static void mast(Level *l, Vec3 at, float height)
{
    level_box(l, vec3(at.x - 1, at.y, at.z - 1), vec3(at.x + 1, at.y + 0.5f, at.z + 1), MAT_TRIM);
    level_prism(l, vec3(at.x, at.y + 0.5f, at.z), 0.22f, height, 6, MAT_HULL);
    for (int i = 1; i <= 2; i++) {
        const float h = at.y + 0.5f + height * (0.45f + 0.25f * (float)i);
        level_box(l, vec3(at.x - 1.4f, h, at.z - 0.08f), vec3(at.x + 1.4f, h + 0.12f, at.z + 0.08f), MAT_TRIM);
    }
    lamp(l, vec3(at.x, at.y + height + 0.75f, at.z), 0.25f, 7.0f, RED, MAT_WARNING);
}

/* The hut on the mesa (x 36..41, z 30..34): a store room behind a door
 * LOCKED with the red key (game/door.h), which lies in the hall. Its
 * walls, its roof, the door sliding west into the wall, a lamp inside. */
static void build_hut(Level *l)
{
    const float T = MESA_TOP, ROOF = 5.7f;
    level_box(l, vec3(36, T, 30), vec3(36.3f, ROOF, 34), MAT_HULL);
    level_box(l, vec3(40.7f, T, 30), vec3(41, ROOF, 34), MAT_HULL);
    level_box(l, vec3(36.3f, T, 33.7f), vec3(40.7f, ROOF, 34), MAT_HULL);
    level_box(l, vec3(36.3f, T, 30), vec3(37.8f, ROOF, 30.3f), MAT_HULL);
    level_box(l, vec3(39.2f, T, 30), vec3(40.7f, ROOF, 30.3f), MAT_HULL);
    level_box(l, vec3(37.8f, T + 2.3f, 30), vec3(39.2f, ROOF, 30.3f), MAT_HULL);
    level_box(l, vec3(36, ROOF, 30), vec3(41, 6.0f, 34), MAT_HULL);
    level_box(l, vec3(37.5f, ROOF - 0.08f, 31.5f), vec3(39.5f, ROOF, 32.2f), MAT_LIGHT);
    level_light(l, vec3(38.5f, ROOF - 1.0f, 32.0f), 5.0f, LAMP);
    level_door(l, vec3(37.8f, T, 30.05f), vec3(39.2f, T + 2.3f, 30.25f), vec3(-1.45f, 0, 0), KEY_RED, MAT_TRIM);
    /* A window either side of the door, high on the front. */
    level_box(l, vec3(36.5f, 4.4f, 29.94f), vec3(37.6f, 5.2f, 30), MAT_GLASS);
    level_box(l, vec3(39.4f, 4.4f, 29.94f), vec3(40.5f, 5.2f, 30), MAT_GLASS);
}

/* The mesa in the north-east, 3 m up, its ramp from the south, rocks round
 * its foot, masts, a hut with a dish, solar panels. */
static void build_mesa(Level *l)
{
    level_box(l, vec3(24, -3, 24), vec3(52, 3, 52), MAT_ROCK);
    level_box(l, vec3(24.6f, 3, 24.6f), vec3(52, MESA_TOP, 52), MAT_SAND);
    level_ramp(l, vec3(30, 0, 14), vec3(36, MESA_TOP, 24.6f), vec3(0, 0, -1), 0.0f, MAT_ROCK);
    const float along[4] = { 28.5f, 35.0f, 42.0f, 48.5f };
    for (int i = 0; i < 4; i++) {
        rock(l, vec3(24.0f, 0, along[i]), 1.6f + vary(200 + i), 3.6f + 1.5f * vary(210 + i), 220 + i);
    }
    rock(l, vec3(26.5f, 0, 24.0f), 2.0f, 4.2f, 230);
    rock(l, vec3(40.0f, 0, 24.0f), 1.8f, 3.8f, 231);
    rock(l, vec3(46.5f, 0, 24.0f), 2.2f, 4.6f, 232);
    mast(l, vec3(40, MESA_TOP, 41), 18.0f);
    mast(l, vec3(47, MESA_TOP, 31), 24.0f);
    mast(l, vec3(31, MESA_TOP, 47), 13.0f);
    build_hut(l);
    level_prism(l, vec3(38.5f, 6.0f, 32), 0.15f, 1.0f, 6, MAT_TRIM);
    level_prism(l, vec3(38.5f, 7.0f, 32), 1.6f, 0.12f, 10, MAT_TRIM);
    level_light(l, vec3(38.5f, 5.0f, 28.0f), 10.0f, LAMP);
    for (int i = 0; i < 2; i++) {
        const float z = 44.0f + 3.0f * (float)i;
        level_ramp(l, vec3(42, MESA_TOP + 0.6f, z), vec3(48, MESA_TOP + 1.6f, z + 2), vec3(0, 0, -1), 0.2f, MAT_TRIM);
        level_box(l, vec3(44.9f, MESA_TOP, z + 0.9f), vec3(45.1f, MESA_TOP + 0.6f, z + 1.1f), MAT_TRIM);
    }
}

/* Terraces of rock in the south-west, a shelf with a dune ramp in the
 * west, glowing crystals in the north-west, outcrops here and there. */
static void build_terrain(Level *l)
{
    level_box(l, vec3(-48, -1, -26), vec3(-36, 0.45f, -14), MAT_ROCK);
    level_box(l, vec3(-46, 0.45f, -24), vec3(-40, 0.9f, -18), MAT_ROCK);
    level_box(l, vec3(-50, -1, -8), vec3(-44, 2.2f, 6), MAT_ROCK);
    level_ramp(l, vec3(-44, -1, -8), vec3(-38, 2.2f, 6), vec3(1, 0, 0), 1.0f, MAT_SAND);
    static const float CRYSTALS[][4] = {   /* x, z, radius, height */
        { -38.0f, 38.0f, 0.7f, 5.5f }, { -36.4f, 39.6f, 0.5f, 3.6f }, { -39.6f, 36.6f, 0.45f, 3.0f },
        { -37.0f, 35.8f, 0.4f, 2.2f }, { -40.2f, 39.4f, 0.6f, 4.2f }, { -35.6f, 37.0f, 0.35f, 1.8f },
    };
    for (int i = 0; i < (int)(sizeof CRYSTALS / sizeof CRYSTALS[0]); i++) {
        const float *c = CRYSTALS[i];
        Brush3 *b = level_prism(l, vec3(c[0], 0, c[1]), c[2], c[3], 5 + i % 2, MAT_GLASS);
        const float a = vary(300 + i) * 2.0f * SDL_PI_F;
        if (b != NULL) brush3_cut(b, vec3(c[0], c[3] * 0.85f, c[1]), vec3(SDL_cosf(a), 0.6f, SDL_sinf(a)));
    }
    level_light(l, vec3(-38, 2.0f, 38), 12.0f, TEAL);
    static const float OUTCROPS[][4] = {   /* x, z, radius, height */
        { -14.0f, -24.0f, 2.2f, 2.6f }, { -6.0f, -36.0f, 1.6f, 1.6f }, { 2.0f, -16.0f, 2.6f, 3.4f },
        { -24.0f, 30.0f, 3.0f, 4.0f }, { -18.0f, 42.0f, 2.0f, 2.4f }, { 4.0f, 42.0f, 2.6f, 3.2f },
        { 18.0f, 44.0f, 2.0f, 2.8f }, { -44.0f, 24.0f, 2.4f, 3.0f }, { -14.0f, 4.0f, 1.4f, 1.2f },
        { 46.0f, -20.0f, 2.4f, 3.0f }, { 20.0f, -14.0f, 1.2f, 1.0f }, { -46.0f, -38.0f, 2.8f, 3.6f },
    };
    for (int i = 0; i < (int)(sizeof OUTCROPS / sizeof OUTCROPS[0]); i++) {
        const float *c = OUTCROPS[i];
        rock(l, vec3(c[0], 0, c[1]), c[2], c[3], 400 + i);
    }
}

/* Lamp posts along the ways between the places. */
static void build_lamp_posts(Level *l)
{
    static const float POSTS[][2] = { { -26.0f, -22.0f }, { -2.0f, -8.0f }, { 24.0f, 1.0f }, { 38.0f, 6.0f }, { 10.0f, -26.0f } };
    for (int i = 0; i < (int)(sizeof POSTS / sizeof POSTS[0]); i++) {
        const float x = POSTS[i][0], z = POSTS[i][1];
        level_prism(l, vec3(x, 0, z), 0.12f, 4.0f, 6, MAT_TRIM);
        level_box(l, vec3(x - 0.3f, 4.0f, z - 0.3f), vec3(x + 0.3f, 4.25f, z + 0.3f), MAT_TRIM);
        level_box(l, vec3(x - 0.25f, 3.9f, z - 0.25f), vec3(x + 0.25f, 4.0f, z + 0.25f), MAT_LIGHT);
        level_light(l, vec3(x, 3.5f, z), 10.0f, LAMP);
    }
}

/* ---- The rim and the horizon -------------------------------------------------- */

/* Invisible walls a little inside the rim; cliffs behind the north; low
 * ridges of rock along the south, the west and the south-east, so the
 * plain beyond shows over them. */
static void build_rim(Level *l)
{
    level_box(l, vec3(-53, -3, -53), vec3(-51, 60, 53), MAT_CLIP);
    level_box(l, vec3(51, -3, -53), vec3(53, 60, 53), MAT_CLIP);
    level_box(l, vec3(-53, -3, -53), vec3(53, 60, -51), MAT_CLIP);
    level_box(l, vec3(-53, -3, 51), vec3(53, 60, 53), MAT_CLIP);
    for (int i = 0; i < 8; i++) {
        const float x0 = -54.0f + 14.0f * (float)i, h = 9.0f + 10.0f * vary(500 + i);
        Brush3 *b = level_box(l, vec3(x0, -3, 51), vec3(x0 + 15.0f, h, 68), MAT_ROCK);
        if (b == NULL) continue;
        brush3_cut(b, vec3(x0, 0, 51.0f + 2.0f * vary(510 + i)), vec3(0, 0.3f + 0.2f * vary(520 + i), -1));   /* a face leaning back */
        brush3_cut(b, vec3(x0 + 7.5f, h, 60), vec3(vary(530 + i) - 0.5f, 1.0f, -0.2f));                    /* a broken top */
    }
    for (int i = 0; i < 14; i++) {
        const float t = -47.0f + 7.2f * (float)i;
        rock(l, vec3(t + 2.0f * vary(600 + i), 0, -51.5f + vary(610 + i)), 2.4f + 1.5f * vary(620 + i), 1.4f + 2.5f * vary(630 + i), 640 + i);
        rock(l, vec3(-51.5f + vary(650 + i), 0, t + 2.0f * vary(660 + i)), 2.4f + 1.5f * vary(670 + i), 1.4f + 2.5f * vary(680 + i), 690 + i);
    }
    for (int i = 0; i < 6; i++) {
        const float z = -46.0f + 7.0f * (float)i;
        rock(l, vec3(51.5f, 0, z), 2.2f + 1.2f * vary(700 + i), 1.5f + 2.0f * vary(710 + i), 720 + i);
    }
    rock(l, vec3(52.0f, LAVA_TOP, -3.5f), 4.0f, 5.0f, 730);   /* the fissure runs under the rim */
}

/* One far mountain: where it lies (degrees from north, clockwise; metres
 * away), how broad and high; a mesa has a flat top. */
typedef struct Peak { float bearing, distance, radius, height; bool mesa; } Peak;

static const Peak PEAKS[] = {
    { -10.0f, 260.0f, 70.0f, 60.0f, false }, {  15.0f, 340.0f, 90.0f, 70.0f, false },
    {  48.0f, 230.0f, 70.0f, 26.0f, true },  {  70.0f, 300.0f, 60.0f, 55.0f, false },
    {  98.0f, 210.0f, 65.0f, 22.0f, true },  { 122.0f, 330.0f, 80.0f, 85.0f, false },
    { 150.0f, 250.0f, 75.0f, 30.0f, true },  { 180.0f, 380.0f, 100.0f, 120.0f, false },
    { 205.0f, 220.0f, 65.0f, 24.0f, true },  { 232.0f, 300.0f, 70.0f, 78.0f, false },
    { 258.0f, 200.0f, 60.0f, 20.0f, true },  { 285.0f, 280.0f, 75.0f, 92.0f, false },
    { 315.0f, 240.0f, 75.0f, 32.0f, true },  { 340.0f, 360.0f, 95.0f, 125.0f, false },
};

/* The mountains and mesas on the horizon: broad prisms, a peak cut by
 * five planes leaning out round it, or a flat top with a slanted shoulder. */
static void build_horizon(Level *l)
{
    for (int i = 0; i < (int)(sizeof PEAKS / sizeof PEAKS[0]); i++) {
        const Peak *p = &PEAKS[i];
        const float a = p->bearing * SDL_PI_F / 180.0f;
        const Vec3 base = vec3(SDL_sinf(a) * p->distance, -8.0f, SDL_cosf(a) * p->distance);
        Brush3 *b = level_prism(l, base, p->radius, p->height + 8.0f, 7 + i % 3, MAT_ROCK);
        if (b == NULL) continue;
        if (p->mesa) {
            /* A slanted shoulder, and a narrower tier on top. */
            const float s = vary(800 + i) * 2.0f * SDL_PI_F;
            brush3_cut(b, vec3(base.x + SDL_cosf(s) * p->radius * 0.5f, p->height, base.z + SDL_sinf(s) * p->radius * 0.5f),
                       vec3(SDL_cosf(s) * 1.6f, 1.0f, SDL_sinf(s) * 1.6f));
            Brush3 *tier = level_prism(l, vec3(base.x - SDL_cosf(s) * p->radius * 0.2f, p->height, base.z - SDL_sinf(s) * p->radius * 0.2f),
                                       p->radius * 0.55f, p->height * 0.35f, 6 + i % 2, MAT_ROCK);
            if (tier != NULL) brush3_cut(tier, vec3(base.x, p->height * 1.3f, base.z), vec3(SDL_sinf(s), 1.5f, -SDL_cosf(s)));
            continue;
        }
        const float lean = p->height / p->radius * 1.2f;
        for (int k = 0; k < 5; k++) {
            const float d = ((float)k + vary(810 + i * 5 + k) * 0.6f) * 2.0f * SDL_PI_F / 5.0f;
            const Vec3 top = vec3(base.x + (vary(860 + i) - 0.5f) * p->radius * 0.6f, p->height, base.z + (vary(865 + i) - 0.5f) * p->radius * 0.6f);
            const float steep = lean * (0.55f + 0.9f * vary(870 + i * 5 + k));
            brush3_cut(b, vec3(top.x, top.y * (0.8f + 0.2f * vary(880 + i * 5 + k)), top.z), vec3(SDL_cosf(d) * steep, 1.0f, SDL_sinf(d) * steep));
        }
    }
}

/* ---- Flora ------------------------------------------------------------------------ */

/* A sparse scatter of alien trees, plants and rocks over the open dust
 * (flora_scatter keeps them off the bot's route, the things, the buildings
 * and the lava), clear of the landing pad and the hall's front. */
static void build_flora(Level *l)
{
    static const FloraKeep KEEP[] = {
        { 30.0f, -32.0f, 14.0f },   /* the landing pad and the shuttle */
        { 0.0f, 6.0f, 8.0f },       /* the hall's airlock */
        { -30.0f, -40.0f, 5.0f },   /* the start */
        { 38.5f, 32.0f, 4.0f },     /* the hut on the mesa, and its door */
    };
    flora_scatter(l, vec3(-50, 0, -50), vec3(50, 0, 50), 11.0f, 3.0f, KEEP, (int)(sizeof KEEP / sizeof KEEP[0]), 0x0D057u);
}

/* ---- Things, the look, the whole level ---------------------------------------- */

/* Where the zombie may rise (far corners, the mesa, the hall, the tower)
 * and the pickups (the climbs are rewarded). */
static void build_things(Level *l)
{
    const float PI = SDL_PI_F;
    level_thing(l, THING_MONSTER_SPAWN, vec3(-40, 0, 42), PI * 0.75f);
    level_thing(l, THING_MONSTER_SPAWN, vec3(37, MESA_TOP, 47), -PI * 0.75f);
    level_thing(l, THING_MONSTER_SPAWN, vec3(0, FLOOR_TOP, 28), PI);
    level_thing(l, THING_MONSTER_SPAWN, vec3(-33, DECK_TOP, 16), PI);
    level_thing(l, THING_MONSTER_SPAWN, vec3(42, 0, -38), -PI * 0.5f);
    level_thing(l, THING_MONSTER_SPAWN, vec3(-6, 0, -16), PI);
    level_thing(l, THING_MONSTER_SPAWN, vec3(20, 0, 12), -PI * 0.5f);
    level_thing(l, THING_HEALTH, vec3(-6, FLOOR_TOP, 30), 0);
    level_thing(l, THING_HEALTH, vec3(44, MESA_TOP, 36), 0);
    level_thing(l, THING_HEALTH, vec3(-43, 0.9f, -21), 0);
    level_thing(l, THING_HEALTH, vec3(-46, 2.2f, 0), 0);
    level_thing(l, THING_ARMOUR_GREEN, vec3(28, 0.42f, -23), 0);
    level_thing(l, THING_ARMOUR_YELLOW, vec3(6, DECK_TOP, 29), 0);
    /* The weapons (game/weapons.h): the rocket launcher waits up on the
     * tower's deck, the reward for the climb; its rockets on the walkway and
     * the mesa; shells in the hall and by the pad. */
    level_thing(l, THING_WEAPON_ROCKETS, vec3(-31.5f, DECK_TOP, 12), 0);
    level_thing(l, THING_ROCKETS, vec3(-21, DECK_TOP, 19.5f), 0);
    level_thing(l, THING_ROCKETS, vec3(42.5f, MESA_TOP, 36), 0);
    level_thing(l, THING_SHELLS, vec3(-4.5f, FLOOR_TOP, 30), 0);
    level_thing(l, THING_SHELLS, vec3(29.5f, 0.42f, -23), 0);
    /* The campaign's monsters: zombies and stalkers first on the way in,
     * then the hall, the tower and its walkway, a brute by the fissure,
     * drones over the pad and the mesa, spitters holding the mesa round
     * the exit among the masts. */
    level_monster(l, MONSTER_ZOMBIE, vec3(-14, 0, -14), PI * 0.75f);
    level_monster(l, MONSTER_STALKER, vec3(8, 0, -20), -PI * 0.5f);
    level_monster(l, MONSTER_ZOMBIE, vec3(-6, 0, -16), PI);
    level_monster(l, MONSTER_ZOMBIE, vec3(0, FLOOR_TOP, 28), PI);
    level_monster(l, MONSTER_STALKER, vec3(8, FLOOR_TOP, 21.5f), PI);
    level_monster(l, MONSTER_DRONE, vec3(-20, DECK_TOP, 19.5f), PI * 0.5f);
    level_monster(l, MONSTER_ZOMBIE, vec3(-33, DECK_TOP, 16), PI);
    level_monster(l, MONSTER_STALKER, vec3(20, 0, 12), -PI * 0.5f);
    level_monster(l, MONSTER_BRUTE, vec3(20, 0, 2.5f), -PI * 0.5f);
    level_monster(l, MONSTER_DRONE, vec3(16, 0, -26), PI);
    level_monster(l, MONSTER_BRUTE, vec3(42, 0, -38), -PI * 0.5f);
    level_monster(l, MONSTER_SPITTER, vec3(37, MESA_TOP, 47), -PI * 0.75f);
    level_monster(l, MONSTER_SPITTER, vec3(44, MESA_TOP, 40), -PI * 0.75f);
    level_monster(l, MONSTER_DRONE, vec3(40, MESA_TOP, 38), PI);
    level_exit(l, vec3(40, MESA_TOP, 44));
    /* The objective (game/objective.h): three power relays (one by the
     * landing field, one in the hall, one on the tower beside the beacon's
     * mast); the beacon on the mast's top lights when all three are on. */
    level_terminal(l, vec3(-15.2f, 0, -13.3f), 2.12f);
    level_terminal(l, vec3(-1.6f, FLOOR_TOP, 16.0f), PI * 0.5f);
    level_terminal(l, vec3(-31.0f, DECK_TOP, 21.2f), PI);
    level_beacon(l, vec3(-36.8f, DECK_TOP + 9.45f, 20.8f));

    /* Explosive barrels by the monsters (game/barrel.h): a stack on the way
     * in, by the fissure's brute, by the drone's pad, by the far brute;
     * braziers burning along the way. */
    static const float BARRELS[][2] = {
        { -11.0f, -18.0f }, { -10.2f, -18.6f }, { -9.5f, -17.7f }, { -16.0f, -10.0f }, { 24.0f, 4.0f },
        { 24.8f, 4.6f }, { 12.0f, -23.0f }, { 12.8f, -22.4f }, { 39.0f, -34.0f }, { 39.8f, -34.7f },
    };
    for (int i = 0; i < (int)SDL_arraysize(BARRELS); i++) level_thing(l, THING_BARREL, vec3(BARRELS[i][0], 0, BARRELS[i][1]), 0);
    level_thing(l, THING_FIRE, vec3(-18, 0, -30), 0);
    level_thing(l, THING_FIRE, vec3(14, 0, -11), 0);
    level_thing(l, THING_FIRE, vec3(28, 0, 6), 0);
    /* The red keycard (game/door.h) in the hall, on the way through; behind
     * the hut's red door on the mesa: health, rockets and shells. */
    level_keycard(l, KEY_RED, vec3(1.0f, FLOOR_TOP, 28.0f));
    level_thing(l, THING_HEALTH, vec3(37.4f, MESA_TOP, 33.0f), 0);
    level_thing(l, THING_ROCKETS, vec3(39.6f, MESA_TOP, 33.0f), 0);
    level_thing(l, THING_SHELLS, vec3(38.5f, MESA_TOP, 32.8f), 0);
}

/* The hall's two doors (plain: they open for anyone near), each sliding
 * sideways into the wall beside it: the south one east, the east one north. */
static void build_doors(Level *l)
{
    level_door(l, vec3(-2, FLOOR_TOP, 12.1f), vec3(2, 3.6f, 12.4f), vec3(4.0f, 0, 0), KEY_NONE, MAT_TRIM);
    level_door(l, vec3(11.6f, FLOOR_TOP, 20), vec3(11.9f, 3.6f, 23), vec3(0, 0, 3.0f), KEY_NONE, MAT_TRIM);
}

/* The bot's walk: to the airlock, through the hall and out of its east
 * door, up the outside stairs, over the roof, along the walkway to the
 * tower's deck and down, east along the fissure, up the mesa's ramp to the
 * masts and down, over the bridge, past the shuttle's nose, and back. */
static void build_route(Level *l)
{
    level_route(l, -14.0f, -14.0f, 4.0f, false);
    level_route(l, 0.0f, 2.0f, 3.0f, false);
    level_route(l, 0.0f, 16.0f, 2.0f, false);
    level_route(l, 8.0f, 21.5f, 1.5f, false);
    level_route(l, 16.0f, 21.5f, 1.5f, false);
    level_route(l, 17.0f, 33.0f, 1.8f, false);
    level_route(l, 13.75f, 33.0f, 1.2f, false);
    level_route(l, 13.75f, 22.0f, 2.0f, false);
    level_route(l, 6.0f, 22.0f, 1.5f, false);
    level_route(l, 6.0f, 28.0f, 1.2f, false);
    level_route(l, -4.0f, 28.0f, 1.5f, false);
    level_route(l, -8.0f, 20.2f, 1.5f, false);   /* north of the walkway's middle: the turn onto it clears its south rail */
    level_route(l, -31.0f, 19.5f, 3.0f, false);
    level_route(l, -34.0f, 11.0f, 1.5f, false);
    level_route(l, -34.0f, 0.0f, 1.8f, false);
    level_route(l, 20.0f, 2.5f, 6.0f, false);
    level_route(l, 33.0f, 12.0f, 2.2f, false);
    level_route(l, 33.0f, 30.0f, 2.5f, false);
    level_route(l, 33.0f, 38.0f, 1.3f, false);
    level_route(l, 44.0f, 38.0f, 1.6f, false);
    level_route(l, 33.0f, 38.0f, 1.8f, false);
    level_route(l, 33.0f, 16.0f, 2.8f, false);
    level_route(l, 34.0f, 2.0f, 2.0f, false);
    level_route(l, 34.0f, -8.0f, 1.5f, false);
    level_route(l, 30.0f, -18.0f, 1.5f, false);
    level_route(l, 22.0f, -24.0f, 1.5f, false);
    level_route(l, 8.0f, -20.0f, 2.0f, false);
    level_route(l, -10.0f, -30.0f, 2.6f, false);
    level_route(l, -30.0f, -38.0f, 2.8f, false);
}

void level_build_outpost(Level *l)
{
    level_clear(l);
    build_ground(l);
    build_bridge(l);
    build_hall_shell(l);
    build_hall_inside(l);
    build_corridor(l);
    build_hall_stairs(l);
    build_tower(l);
    build_walkway(l);
    build_pad(l);
    build_shuttle(l);
    build_cargo(l);
    build_mesa(l);
    build_terrain(l);
    build_lamp_posts(l);
    build_rim(l);
    build_horizon(l);
    build_things(l);
    build_doors(l);
    build_route(l);
    l->spawn = vec3(-30.0f, 0.05f, -40.0f);   /* just above the dust: the player settles onto it */
    build_flora(l);
    l->spawn_yaw = 0.6f;                       /* north-east: the hall, the tower, the gas giant */
    /* Dusk: an amber haze at the horizon under a violet zenith, a low warm
     * sun in the west, a pale blue ringed gas giant up in the north-east. */
    l->look = (LevelLook){
        .fog = { 0.62f, 0.36f, 0.22f, 1 }, .fog_density = 0.0045f, .ambient = { 0.17f, 0.13f, 0.16f, 1 },
        .sky_up = { 0.10f, 0.08f, 0.17f, 1 }, .sun_dir = { -0.62f, 0.30f, 0.22f },
        .sun = { 1.30f, 0.92f, 0.66f, 1 }, .planet_dir = { 0.45f, 0.36f, 0.82f },
        .planet_radius = 0.12f, .planet_color = { 0.42f, 0.66f, 1.00f, 1 }, .sky = LEVEL_SKY_ATMOSPHERE,
        .zenith = { 0.09f, 0.05f, 0.22f, 1 },
    };
}
