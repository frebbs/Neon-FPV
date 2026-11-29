/* =============================================================================
 * game/level_hangar.c: the test level of stage 1, a hangar on a station
 *
 * Built in code with the helpers of level.h. Metres; x east, y up, z north;
 * the floor's top is y = 0. The hall is 40 m wide (x -20..20), 48 m long
 * (z -24..24) and 14 m high. The player starts at the south end looking
 * north: a lava pit with a bridge in front, columns down the hall, stairs to
 * a gallery on the east side, a ramp to a raised deck in the north-west
 * corner, and the north wall open on space through a great framed window.
 * ============================================================================= */
#include "game/level.h"

/* Light colours (HDR: 1 is bright). */
static const Color CEILING_LIGHT = { 0.85f, 0.95f, 1.10f, 1 };
static const Color LAVA_LIGHT    = { 2.40f, 0.80f, 0.20f, 1 };
static const Color WARNING_LIGHT = { 1.60f, 0.12f, 0.05f, 1 };
static const Color WINDOW_LIGHT  = { 0.35f, 0.50f, 0.90f, 1 };

/* The floor (with a hole for the lava pit) and the pit itself. */
static void build_floor(Level *l)
{
    /* The pit: x -6..6, z -16..-8; the lava 1.2 m below the floor. */
    level_box(l, vec3(-21, -4, -8), vec3(21, 0, 25), MAT_FLOOR);
    level_box(l, vec3(-21, -4, -25), vec3(21, 0, -16), MAT_FLOOR);
    level_box(l, vec3(-21, -4, -16), vec3(-6, 0, -8), MAT_FLOOR);
    level_box(l, vec3(6, -4, -16), vec3(21, 0, -8), MAT_FLOOR);
    level_box(l, vec3(-6, -4, -16), vec3(6, -1.2f, -8), MAT_LAVA);
    /* A narrow bridge across it, and hazard stripes round its edge. */
    level_box(l, vec3(-1, -0.3f, -16), vec3(1, 0, -8), MAT_TRIM);
    level_box(l, vec3(-6.6f, 0, -16.6f), vec3(6.6f, 0.04f, -16), MAT_HAZARD);
    level_box(l, vec3(-6.6f, 0, -8), vec3(6.6f, 0.04f, -7.4f), MAT_HAZARD);
    level_box(l, vec3(-6.6f, 0, -16), vec3(-6, 0.04f, -8), MAT_HAZARD);
    level_box(l, vec3(6, 0, -16), vec3(6.6f, 0.04f, -8), MAT_HAZARD);
    /* Its glow on everything round it. */
    level_light(l, vec3(-3, -0.4f, -12), 13.0f, LAVA_LIGHT);
    level_light(l, vec3(3, -0.4f, -12), 13.0f, LAVA_LIGHT);
}

/* The four walls, the north one round the window, and the ceiling. */
static void build_shell(Level *l)
{
    level_box(l, vec3(-21, 0, -25), vec3(-20, 14, 25), MAT_WALL);   /* west */
    level_box(l, vec3(20, 0, -25), vec3(21, 14, 25), MAT_WALL);     /* east */
    level_box(l, vec3(-21, 0, -25), vec3(21, 14, -24), MAT_WALL);   /* south */
    /* North: round a window x -12..12, y 3..11. */
    level_box(l, vec3(-21, 0, 24), vec3(21, 3, 25), MAT_WALL);
    level_box(l, vec3(-21, 11, 24), vec3(21, 14, 25), MAT_WALL);
    level_box(l, vec3(-21, 3, 24), vec3(-12, 11, 25), MAT_WALL);
    level_box(l, vec3(12, 3, 24), vec3(21, 11, 25), MAT_WALL);
    /* The window's frame: mullions and a transom. */
    level_box(l, vec3(-12.3f, 2.7f, 23.6f), vec3(12.3f, 3.0f, 24.4f), MAT_TRIM);
    level_box(l, vec3(-12.3f, 11.0f, 23.6f), vec3(12.3f, 11.3f, 24.4f), MAT_TRIM);
    for (int i = -3; i <= 3; i += 2) {
        level_box(l, vec3((float)i * 4.0f - 0.2f, 3, 23.7f), vec3((float)i * 4.0f + 0.2f, 11, 24.3f), MAT_TRIM);
    }
    level_box(l, vec3(-12, 6.85f, 23.75f), vec3(12, 7.15f, 24.25f), MAT_TRIM);
    level_box(l, vec3(-12, 3, 24), vec3(12, 11, 25), MAT_CLIP);   /* the pane: nobody walks out into space */
    level_light(l, vec3(0, 7, 21), 18.0f, WINDOW_LIGHT);
    /* Ceiling, with four light strips across it. */
    level_box(l, vec3(-21, 14, -25), vec3(21, 15, 25), MAT_WALL);
    const float strips[4] = { -17.0f, -5.0f, 7.0f, 18.0f };
    for (int i = 0; i < 4; i++) {
        level_box(l, vec3(-15, 13.8f, strips[i] - 0.3f), vec3(15, 14, strips[i] + 0.3f), MAT_LIGHT);
        level_light(l, vec3(-8, 12.5f, strips[i]), 20.0f, CEILING_LIGHT);
        level_light(l, vec3(8, 12.5f, strips[i]), 20.0f, CEILING_LIGHT);
    }
    /* Skirting along the long walls and a glowing band at head height. */
    level_box(l, vec3(-20, 0, -24), vec3(-19.8f, 0.4f, 24), MAT_TRIM);
    level_box(l, vec3(19.8f, 0, -24), vec3(20, 0.4f, 24), MAT_TRIM);
    level_box(l, vec3(-20, 5.0f, -24), vec3(-19.9f, 5.15f, 24), MAT_LIGHT);
    level_box(l, vec3(19.9f, 7.4f, -24), vec3(20, 7.55f, 24), MAT_LIGHT);
    /* Warning lights over the pit on the south wall. */
    level_box(l, vec3(-7, 3.0f, -24), vec3(-6, 3.4f, -23.8f), MAT_WARNING);
    level_box(l, vec3(6, 3.0f, -24), vec3(7, 3.4f, -23.8f), MAT_WARNING);
    level_light(l, vec3(-6.5f, 3.2f, -23.2f), 7.0f, WARNING_LIGHT);
    level_light(l, vec3(6.5f, 3.2f, -23.2f), 7.0f, WARNING_LIGHT);
}

/* The east gallery: a deck 4 m up, stairs from the south, a railing. */
static void build_gallery(Level *l)
{
    level_box(l, vec3(13, 3.6f, -8), vec3(20, 4.0f, 20), MAT_FLOOR);
    level_stairs(l, vec3(16.5f, 0, -14), vec3(0, 0, 1), 12, 4.0f / 12.0f, 0.5f, 3.5f, MAT_TRIM);
    level_box(l, vec3(13, 4.0f, -8), vec3(13.2f, 5.0f, 20), MAT_TRIM);       /* railing */
    level_box(l, vec3(13, 4.0f, -8.2f), vec3(14.75f, 5.0f, -8), MAT_TRIM);
    for (int i = 0; i < 4; i++) {
        level_prism(l, vec3(13.5f, 0, -5.0f + 8.0f * (float)i), 0.3f, 3.6f, 8, MAT_TRIM);   /* its supports */
    }
}

/* The north-west deck, 2.5 m up, and the ramp to it from the south. */
static void build_deck(Level *l)
{
    level_box(l, vec3(-20, 0, 8), vec3(-12, 2.5f, 24), MAT_FLOOR);
    level_ramp(l, vec3(-20, 0, -4), vec3(-15, 2.5f, 8), vec3(0, 0, -1), 0.0f, MAT_FLOOR);
    level_box(l, vec3(-12.2f, 0, 8), vec3(-12, 2.5f, 24), MAT_HAZARD);   /* its striped front */
}

/* Columns down the hall, each with a glowing ring; crates. */
static void build_props(Level *l)
{
    const float xs[2] = { -9.0f, 9.0f };
    const float zs[2] = { 0.0f, 13.0f };
    for (int i = 0; i < 2; i++) {
        for (int j = 0; j < 2; j++) {
            level_prism(l, vec3(xs[i], 0, zs[j]), 0.7f, 14.0f, 8, MAT_TRIM);
            level_prism(l, vec3(xs[i], 5.5f, zs[j]), 0.78f, 0.25f, 8, MAT_LIGHT);
        }
    }
    level_box(l, vec3(-17, 0, -21), vec3(-14.6f, 2.4f, -18.6f), MAT_CRATE);
    level_box(l, vec3(-14.4f, 0, -21), vec3(-12.0f, 2.4f, -18.6f), MAT_CRATE);
    level_box(l, vec3(-16.2f, 2.4f, -20.6f), vec3(-13.8f, 4.8f, -18.2f), MAT_CRATE);
    level_box(l, vec3(3, 0, 9), vec3(5, 1.6f, 11), MAT_CRATE);
    level_box(l, vec3(5.4f, 0, 8.6f), vec3(6.6f, 1.2f, 9.8f), MAT_CRATE);
    /* An outcrop of alien rock the station was built round, in the south-east corner. */
    Brush3 *rock = level_prism(l, vec3(15, 0, -20), 3.0f, 3.2f, 7, MAT_ROCK);
    if (rock != NULL) {
        brush3_cut(rock, vec3(15, 3.0f, -20), vec3(0.4f, 1.0f, 0.3f));
        brush3_cut(rock, vec3(15, 2.6f, -20), vec3(-0.5f, 1.0f, -0.2f));
    }
}

/* Where the zombie rises (the far corners, the gallery, the hall) and the pickups. */
static void build_things(Level *l)
{
    const float PI = 3.14159265f;
    level_thing(l, THING_MONSTER_SPAWN, vec3(-16, 2.5f, 20), PI);   /* on the deck */
    level_thing(l, THING_MONSTER_SPAWN, vec3(8, 0, 21), PI);
    level_thing(l, THING_MONSTER_SPAWN, vec3(-2, 0, 18), PI);
    level_thing(l, THING_MONSTER_SPAWN, vec3(17, 4.0f, 16), PI);
    level_thing(l, THING_MONSTER_SPAWN, vec3(-17, 0, -10), PI * 0.5f);
    level_thing(l, THING_MONSTER_SPAWN, vec3(10, 0, 4), -PI * 0.5f);
    level_thing(l, THING_HEALTH, vec3(-15, 2.5f, 20), 0);
    level_thing(l, THING_HEALTH, vec3(12, 0, -20), 0);
    level_thing(l, THING_ARMOUR_GREEN, vec3(17, 4.0f, 18), 0);
    level_thing(l, THING_ARMOUR_YELLOW, vec3(0, 0, 22), 0);
}

/* The bot's walk: over the bridge, up the stairs to the gallery and back,
 * up the ramp to the deck and off its edge (each leg a straight line clear
 * of the pit and the columns). */
static void build_route(Level *l)
{
    level_route(l, 0.0f, -17.5f, 2.0f, false);   /* up to the bridge */
    level_route(l, 0.0f, -6.0f, 3.0f, false);   /* across the lava pit */
    level_route(l, 0.0f, -2.0f, 1.5f, false);
    level_route(l, 16.5f, -15.5f, 4.0f, true);   /* hopping to the foot of the stairs */
    level_route(l, 16.5f, -6.0f, 3.0f, false);   /* up the stairs to the gallery */
    level_route(l, 16.5f, 17.0f, 4.0f, false);   /* along the gallery (a hop there would clear the railing) */
    level_route(l, 16.5f, -6.5f, 4.0f, false);   /* back */
    level_route(l, 16.5f, -15.5f, 3.0f, false);   /* down the stairs */
    level_route(l, 8.0f, -5.0f, 3.0f, false);
    level_route(l, -17.5f, -5.5f, 4.5f, false);   /* to the foot of the ramp */
    level_route(l, -17.5f, 7.0f, 3.0f, false);   /* up the ramp */
    level_route(l, -17.5f, 16.0f, 2.0f, false);   /* onto the deck */
    level_route(l, -7.0f, 16.0f, 2.5f, false);   /* off its edge, down to the floor */
    level_route(l, -3.0f, 4.0f, 2.5f, true);
    level_route(l, 0.0f, -2.0f, 1.5f, false);
    level_route(l, 0.0f, -8.0f, 1.5f, false);   /* and back over the bridge */
    level_route(l, 0.0f, -18.0f, 2.5f, false);
}

void level_build_hangar(Level *l)
{
    level_clear(l);
    build_floor(l);
    build_shell(l);
    build_gallery(l);
    build_deck(l);
    build_props(l);
    l->spawn = vec3(0.0f, 0.05f, -21.0f);   /* just above the deck: the player settles onto it */
    l->spawn_yaw = 0.0f;   /* north: the pit, the hall, the window */
    build_things(l);
    build_route(l);
    l->look = (LevelLook){
        .fog = { 0.012f, 0.015f, 0.024f, 1 }, .ambient = { 0.050f, 0.055f, 0.070f, 1 },
        .sky_up = { 0.030f, 0.035f, 0.050f, 1 }, .sun_dir = { -0.75f, 0.45f, -0.10f },
        .sun = { 0.120f, 0.110f, 0.100f, 1 }, .planet_dir = { 0.30f, 0.16f, 1.0f },
        .planet_radius = 0.30f, .planet_color = { 0.380f, 0.520f, 0.700f, 1 }, .sky = LEVEL_SKY_SPACE,
    };
}

void level_build_play(Level *l)
{
    level_build_outpost(l);   /* the hangar stays: the title's backdrop and the tests use it */
}
