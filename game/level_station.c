/* =============================================================================
 * game/level_station.c: the campaign's second level, inside a space station
 *
 * Built in code with the helpers of level.h. Metres; x east, y up, z north;
 * the floor's top is y = 0. The station's deck is 60 m wide (x -30..30) and
 * 64 m long (z -32..32) under a ceiling 12 m up, in three parts from south
 * to north:
 *   - the AIRLOCK (z -32..-16), where the player starts: a low room with
 *     one door north (it slides up as the player comes to it);
 *   - the REACTOR ROOM (z -16..10): the reactor's core rises out of a pit
 *     of molten overflow (lava: it hurts), crossed by two narrow bridges;
 *     catwalks along the west and east walls, up stairs, give the spitters
 *     a high place; crates, consoles and columns are cover;
 *   - the CARGO BAY (z 10..32), through three doors (the middle one locked:
 *     the blue keycard lies on the east catwalk): stacks of containers,
 *     a loading platform up a ramp in the north-east, and the great window
 *     on space in the north wall, where the EXIT pad is.
 * Its monsters: more spitters, brutes and drones than the outpost's.
 * ============================================================================= */
#include "game/level.h"

#include <SDL3/SDL.h>
#include "game/monster.h"   /* MonsterKind */
#include "game/objective.h" /* level_terminal */
#include "game/door.h"      /* level_door, level_keycard */

/* Light colours (HDR: 1 is bright). */
static const Color STRIP     = { 0.85f, 0.95f, 1.10f, 1 };
static const Color MOLTEN    = { 2.40f, 0.80f, 0.20f, 1 };
static const Color CORE      = { 0.35f, 0.95f, 1.20f, 1 };
static const Color ALARM     = { 1.60f, 0.12f, 0.05f, 1 };
static const Color SPACE     = { 0.35f, 0.50f, 0.90f, 1 };
static const Color EXIT_GLOW = { 0.40f, 1.40f, 0.60f, 1 };

static const float CEILING  = 12.0f;
static const float CATWALK  = 4.0f;    /* the catwalks' top */
static const float PLATFORM = 2.0f;    /* the loading platform's top */

/* The deck (with the pit cut out of it), the pit's molten floor, its two
 * bridges and the stripes round its rim. */
static void build_deck(Level *l)
{
    level_box(l, vec3(-31, -4, -33), vec3(31, 0, -8), MAT_FLOOR);
    level_box(l, vec3(-31, -4, 2), vec3(31, 0, 33), MAT_FLOOR);
    level_box(l, vec3(-31, -4, -8), vec3(-8, 0, 2), MAT_FLOOR);
    level_box(l, vec3(8, -4, -8), vec3(31, 0, 2), MAT_FLOOR);
    level_box(l, vec3(-8, -4, -8), vec3(8, -1.5f, 2), MAT_LAVA);
    level_box(l, vec3(4.5f, -0.3f, -8), vec3(6.5f, 0, 2), MAT_TRIM);
    level_box(l, vec3(-6.5f, -0.3f, -8), vec3(-4.5f, 0, 2), MAT_TRIM);
    level_box(l, vec3(-8.6f, 0, -8.6f), vec3(8.6f, 0.04f, -8), MAT_HAZARD);
    level_box(l, vec3(-8.6f, 0, 2), vec3(8.6f, 0.04f, 2.6f), MAT_HAZARD);
    level_box(l, vec3(-8.6f, 0, -8), vec3(-8, 0.04f, 2), MAT_HAZARD);
    level_box(l, vec3(8, 0, -8), vec3(8.6f, 0.04f, 2), MAT_HAZARD);
    level_light(l, vec3(-4, -0.5f, -3), 14.0f, MOLTEN);
    level_light(l, vec3(4, -0.5f, -3), 14.0f, MOLTEN);
}

/* The outer walls (the north one round the window), the ceiling, and the
 * walls between the three parts, with their doors. */
static void build_shell(Level *l)
{
    level_box(l, vec3(-31, 0, -33), vec3(-30, CEILING, 33), MAT_WALL);
    level_box(l, vec3(30, 0, -33), vec3(31, CEILING, 33), MAT_WALL);
    level_box(l, vec3(-31, 0, -33), vec3(31, CEILING, -32), MAT_WALL);
    /* North: round a window x -12..12, y 2..9; its pane keeps everyone in. */
    level_box(l, vec3(-31, 0, 32), vec3(31, 2, 33), MAT_WALL);
    level_box(l, vec3(-31, 9, 32), vec3(31, CEILING, 33), MAT_WALL);
    level_box(l, vec3(-31, 2, 32), vec3(-12, 9, 33), MAT_WALL);
    level_box(l, vec3(12, 2, 32), vec3(31, 9, 33), MAT_WALL);
    level_box(l, vec3(-12.3f, 1.7f, 31.6f), vec3(12.3f, 2.0f, 32.4f), MAT_TRIM);
    level_box(l, vec3(-12.3f, 9.0f, 31.6f), vec3(12.3f, 9.3f, 32.4f), MAT_TRIM);
    for (int i = -2; i <= 2; i++) {
        level_box(l, vec3((float)i * 4.0f - 0.2f, 2, 31.7f), vec3((float)i * 4.0f + 0.2f, 9, 32.3f), MAT_TRIM);
    }
    level_box(l, vec3(-12, 2, 32), vec3(12, 9, 33), MAT_CLIP);
    level_light(l, vec3(0, 6, 29), 16.0f, SPACE);
    level_box(l, vec3(-31, CEILING, -33), vec3(31, CEILING + 1, 33), MAT_WALL);
    /* The airlock: solid station on either side of it, a low ceiling. */
    level_box(l, vec3(-30, 0, -32), vec3(-8, CEILING, -15.5f), MAT_WALL);
    level_box(l, vec3(8, 0, -32), vec3(30, CEILING, -15.5f), MAT_WALL);
    level_box(l, vec3(-8, 5, -32), vec3(8, CEILING, -15.5f), MAT_WALL);
    level_box(l, vec3(-8, 0, -16.5f), vec3(-2, 5, -15.5f), MAT_WALL);
    level_box(l, vec3(2, 0, -16.5f), vec3(8, 5, -15.5f), MAT_WALL);
    level_box(l, vec3(-2, 3.5f, -16.5f), vec3(2, 5, -15.5f), MAT_TRIM);
    level_box(l, vec3(-1.2f, 3.6f, -15.5f), vec3(1.2f, 3.8f, -15.3f), MAT_WARNING);
    /* Reactor room | cargo bay: three doors (x -20..-15, -2..2, 15..20), 4 m high. */
    level_box(l, vec3(-30, 4, 9.5f), vec3(30, CEILING, 10.5f), MAT_WALL);
    static const float SEGMENTS[][2] = { { -30, -20 }, { -15, -2 }, { 2, 15 }, { 20, 30 } };
    for (int i = 0; i < 4; i++) {
        level_box(l, vec3(SEGMENTS[i][0], 0, 9.5f), vec3(SEGMENTS[i][1], 4, 10.5f), MAT_WALL);
    }
    static const float DOORS[] = { -17.5f, 0.0f, 17.5f };
    for (int i = 0; i < 3; i++) {
        level_box(l, vec3(DOORS[i] - 1.2f, 4.2f, 9.3f), vec3(DOORS[i] + 1.2f, 4.4f, 9.5f), MAT_WARNING);
        level_light(l, vec3(DOORS[i], 4.8f, 8.5f), 7.0f, ALARM);
    }
}

/* The airlock's few things: a crate, a light. */
static void build_airlock(Level *l)
{
    level_box(l, vec3(-7, 0, -31), vec3(-4, 2, -29), MAT_CRATE);
    level_box(l, vec3(4.5f, 0, -24), vec3(7.5f, 1.2f, -21), MAT_CRATE);
    level_box(l, vec3(-6, 4.8f, -30), vec3(6, 5.0f, -29.6f), MAT_LIGHT);
    level_box(l, vec3(-6, 4.8f, -21), vec3(6, 5.0f, -20.6f), MAT_LIGHT);
    level_light(l, vec3(0, 4.2f, -28), 10.0f, STRIP);
    level_light(l, vec3(0, 4.2f, -20), 10.0f, STRIP);
}

/* A catwalk along a side wall ('side' -1 west, +1 east), up 16 stairs. */
static void catwalk(Level *l, float side)
{
    const float outer = 30.0f * side, inner = 25.0f * side, mid = 27.5f * side;
    level_stairs(l, vec3(mid, 0, -10.4f), vec3(0, 0, 1), 16, CATWALK / 16.0f, 0.4f, 5.0f, MAT_TRIM);
    level_box(l, vec3(SDL_min(outer, inner), CATWALK - 0.3f, -4), vec3(SDL_max(outer, inner), CATWALK, 9.5f), MAT_FLOOR);
    const float rail = inner + 0.2f * side;
    level_box(l, vec3(SDL_min(inner, rail), CATWALK, -4), vec3(SDL_max(inner, rail), CATWALK + 1.0f, 9.5f), MAT_TRIM);
    level_light(l, vec3(mid, CATWALK + 3.0f, 2), 9.0f, STRIP);
}

/* The core, the cover round the pit, the columns, the catwalks, the lights. */
static void build_reactor(Level *l)
{
    level_prism(l, vec3(0, -1.5f, -3), 2.0f, CEILING + 1.5f, 12, MAT_TRIM);
    for (int i = 0; i < 3; i++) level_prism(l, vec3(0, 2.0f + 4.0f * (float)i, -3), 2.15f, 0.4f, 12, MAT_GLASS);
    level_light(l, vec3(0, 6, -3), 12.0f, CORE);
    level_light(l, vec3(0, 10.5f, -3), 10.0f, CORE);
    level_box(l, vec3(-17, 0, -12), vec3(-14, 2, -10), MAT_CRATE);
    level_box(l, vec3(14, 0, -12), vec3(17, 2, -10), MAT_CRATE);
    level_box(l, vec3(-18, 0, 3), vec3(-15, 1.3f, 5), MAT_CRATE);
    level_box(l, vec3(15, 0, 4), vec3(18, 2.4f, 6.5f), MAT_CRATE);
    level_box(l, vec3(-11, 0, -13), vec3(-9, 1.1f, -12.4f), MAT_TRIM);
    level_box(l, vec3(-11, 1.1f, -13), vec3(-9, 1.15f, -12.4f), MAT_GLASS);
    level_box(l, vec3(9, 0, -13), vec3(11, 1.1f, -12.4f), MAT_TRIM);
    level_box(l, vec3(9, 1.1f, -13), vec3(11, 1.15f, -12.4f), MAT_GLASS);
    static const float COLUMNS[][2] = { { -21, -12 }, { 21, -12 }, { -21, 5 }, { 21, 5 } };
    for (int i = 0; i < 4; i++) level_prism(l, vec3(COLUMNS[i][0], 0, COLUMNS[i][1]), 0.8f, CEILING, 8, MAT_TRIM);
    catwalk(l, -1.0f);
    catwalk(l, 1.0f);
    for (int s = -1; s <= 1; s += 2) {
        const float x0 = (float)s * 10.0f, x1 = (float)s * 22.0f;
        for (int k = 0; k < 2; k++) {
            const float z = k == 0 ? -11.0f : 5.0f;
            level_box(l, vec3(SDL_min(x0, x1), CEILING - 0.2f, z), vec3(SDL_max(x0, x1), CEILING, z + 0.4f), MAT_LIGHT);
            level_light(l, vec3((float)s * 16.0f, CEILING - 2.0f, z), 14.0f, STRIP);
        }
    }
}

/* The cargo bay: containers, the platform and its ramp, the exit pad. */
static void build_cargo_bay(Level *l)
{
    level_box(l, vec3(18, 0, 22), vec3(30, PLATFORM, 32), MAT_TRIM);
    level_ramp(l, vec3(12, 0, 24), vec3(18, PLATFORM, 30), vec3(-1, 0, 0), 0.0f, MAT_TRIM);
    level_box(l, vec3(22, PLATFORM, 22), vec3(30, PLATFORM + 0.9f, 22.2f), MAT_TRIM);
    level_box(l, vec3(18, PLATFORM, 22), vec3(22, PLATFORM + 0.04f, 22.6f), MAT_HAZARD);
    static const float CRATES[][6] = {   /* mins, maxs */
        { -21, 0, 15, -17, 2.5f, 19 }, { -9, 0, 14, -5, 2.5f, 17 }, { 5, 0, 15, 9, 2.5f, 18 },
        { -27, 0, 23, -21, 2.5f, 27 }, { -26, 2.5f, 23.5f, -23, 5, 26.5f }, { -4, 0, 21, 4, 1.2f, 22.5f },
        { 8, 0, 26, 11, 2.5f, 29 }, { 25, PLATFORM, 28, 28, PLATFORM + 2.5f, 31 },
    };
    for (int i = 0; i < (int)(sizeof CRATES / sizeof CRATES[0]); i++) {
        const float *c = CRATES[i];
        level_box(l, vec3(c[0], c[1], c[2]), vec3(c[3], c[4], c[5]), MAT_CRATE);
    }
    level_box(l, vec3(-1.5f, 0, 27), vec3(1.5f, 0.04f, 30), MAT_GLASS);   /* the exit pad */
    level_light(l, vec3(0, 1.5f, 28.5f), 6.0f, EXIT_GLOW);
    static const float LAMPS[][2] = { { -15, 15 }, { 15, 15 }, { -15, 27 }, { 15, 27 } };
    for (int i = 0; i < 4; i++) {
        const float x = LAMPS[i][0], z = LAMPS[i][1];
        level_box(l, vec3(x - 4, CEILING - 0.2f, z - 0.2f), vec3(x + 4, CEILING, z + 0.2f), MAT_LIGHT);
        level_light(l, vec3(x, CEILING - 2.0f, z), 15.0f, STRIP);
    }
}

/* The monsters (spitters up high, brutes and drones in the open), the
 * pickups and the exit. */
static void build_things(Level *l)
{
    const float PI = SDL_PI_F;
    level_monster(l, MONSTER_ZOMBIE, vec3(-15, 0, -6), PI);
    level_monster(l, MONSTER_ZOMBIE, vec3(15, 0, -6), PI);
    level_monster(l, MONSTER_STALKER, vec3(-12, 0, 6), PI);
    level_monster(l, MONSTER_STALKER, vec3(12, 0, -13), PI);
    level_monster(l, MONSTER_SPITTER, vec3(-27.5f, CATWALK, 4), PI);
    level_monster(l, MONSTER_SPITTER, vec3(27.5f, CATWALK, 2), PI);
    level_monster(l, MONSTER_BRUTE, vec3(0, 0, 6), PI);
    level_monster(l, MONSTER_DRONE, vec3(-12, 0, -3), PI);
    level_monster(l, MONSTER_BRUTE, vec3(-10, 0, 25), PI);
    level_monster(l, MONSTER_SPITTER, vec3(24, PLATFORM, 27), -PI * 0.5f);
    level_monster(l, MONSTER_DRONE, vec3(-18, 0, 29), PI);
    /* The reactor room's second drone, moved here (south of the ramp): with
     * it there, the whole room fell on the player at the airlock door at once. */
    level_monster(l, MONSTER_DRONE, vec3(11, 0, 21), PI);
    level_monster(l, MONSTER_STALKER, vec3(18, 0, 14), PI);
    level_monster(l, MONSTER_ZOMBIE, vec3(-25, 0, 13), PI);
    level_monster(l, MONSTER_SPITTER, vec3(0, 0, 24.5f), PI);
    level_thing(l, THING_HEALTH, vec3(5, 0, -29), 0);
    level_thing(l, THING_ARMOUR_GREEN, vec3(-5, 0, -20), 0);
    level_thing(l, THING_HEALTH, vec3(-27.5f, CATWALK, 8), 0);
    level_thing(l, THING_HEALTH, vec3(27.5f, CATWALK, 8), 0);
    level_thing(l, THING_HEALTH, vec3(-12, 0, 18), 0);
    level_thing(l, THING_ARMOUR_YELLOW, vec3(22, PLATFORM, 30), 0);
    /* The plasma rifle (game/weapons.h) on the west catwalk over the
     * reactor; its cells on the east one and in the airlock; shells below. */
    level_thing(l, THING_WEAPON_PLASMA, vec3(-27.5f, CATWALK, 0), 0);
    level_thing(l, THING_CELLS, vec3(27.5f, CATWALK, 6), 0);
    level_thing(l, THING_CELLS, vec3(6.5f, 0, -29), 0);
    level_thing(l, THING_SHELLS, vec3(-10.5f, 0, 18), 0);
    level_thing(l, THING_SHELLS, vec3(-3.5f, 0, -20), 0);
    level_exit(l, vec3(0, 0.04f, 28.5f));   /* on its pad */
    /* The objective (game/objective.h): two coolant valves, one each side
     * of the reactor room, vent the core and unseal the cargo bay. */
    level_terminal(l, vec3(-12.5f, 0, 8.9f), PI);
    level_terminal(l, vec3(13.4f, 0, -13.6f), 0.0f);

    /* Explosive barrels by the monsters (game/barrel.h): round the reactor's
     * zombies and its brute, by the cargo bay's brute and stalker; a brazier
     * of burning fuel in the cargo bay. */
    static const float BARRELS[][2] = {
        { -13.0f, -9.0f }, { -12.3f, -9.6f }, { 13.0f, -9.0f }, { 13.6f, -8.4f }, { 3.5f, 8.5f },
        { -7.0f, 27.0f }, { -7.7f, 27.6f }, { 20.0f, 16.5f },
    };
    for (int i = 0; i < (int)SDL_arraysize(BARRELS); i++) level_thing(l, THING_BARREL, vec3(BARRELS[i][0], 0, BARRELS[i][1]), 0);
    level_thing(l, THING_FIRE, vec3(-20, 0, 20), 0);
    /* The blue keycard (game/door.h) on the east catwalk: it opens the
     * cargo bay's middle door, the short way to the exit. */
    level_keycard(l, KEY_BLUE, vec3(27.5f, CATWALK, -1.0f));
}

/* The doors (game/door.h): the airlock's rises into its lintel; of the
 * three into the cargo bay, the west and east ones slide sideways into the
 * wall and open for anyone; the middle one rises, locked: it needs the
 * blue key (the monsters never pass it). */
static void build_doors(Level *l)
{
    level_door(l, vec3(-2, 0, -16.2f), vec3(2, 3.5f, -15.8f), vec3(0, 3.5f, 0), KEY_NONE, MAT_HULL);
    level_door(l, vec3(-20, 0, 9.8f), vec3(-15, 4, 10.2f), vec3(-5, 0, 0), KEY_NONE, MAT_HULL);
    level_door(l, vec3(15, 0, 9.8f), vec3(20, 4, 10.2f), vec3(5, 0, 0), KEY_NONE, MAT_HULL);
    level_door(l, vec3(-2, 0, 9.8f), vec3(2, 4, 10.2f), vec3(0, 4, 0), KEY_BLUE, MAT_HULL);
}

/* The bot's walk: out of the airlock, up the west side of the reactor room,
 * through the west door, across the cargo bay south of the exit, back
 * through the east door and down the east side to the airlock. */
static void build_route(Level *l)
{
    level_route(l, 0.0f, -18.0f, 2.2f, false);
    level_route(l, 0.0f, -12.0f, 1.4f, false);
    level_route(l, -12.5f, -12.0f, 2.2f, false);
    level_route(l, -12.5f, 7.0f, 3.6f, false);
    level_route(l, -17.5f, 8.0f, 1.6f, false);
    level_route(l, -17.5f, 13.0f, 1.4f, false);
    level_route(l, -12.0f, 20.0f, 1.9f, false);
    level_route(l, 12.0f, 20.0f, 4.0f, false);
    level_route(l, 17.5f, 13.0f, 1.9f, false);
    level_route(l, 17.5f, 8.0f, 1.4f, false);
    level_route(l, 12.5f, 8.0f, 1.4f, false);
    level_route(l, 12.5f, -12.0f, 3.8f, false);
    level_route(l, 0.0f, -12.0f, 2.2f, false);
    level_route(l, 0.0f, -18.0f, 1.4f, false);
    level_route(l, 0.0f, -28.0f, 2.2f, false);
}

void level_build_station(Level *l)
{
    level_clear(l);
    build_deck(l);
    build_shell(l);
    build_airlock(l);
    build_reactor(l);
    build_cargo_bay(l);
    build_things(l);
    build_doors(l);
    build_route(l);
    l->spawn = vec3(0.0f, 0.05f, -28.0f);   /* just above the deck: the player settles onto it */
    l->spawn_yaw = 0.0f;                     /* north: the door to the reactor room */
    /* Indoors: dark, cool air; the window shows space and a blue planet. */
    l->look = (LevelLook){
        .fog = { 0.012f, 0.015f, 0.024f, 1 }, .ambient = { 0.080f, 0.085f, 0.105f, 1 },
        .sky_up = { 0.030f, 0.035f, 0.050f, 1 }, .sun_dir = { -0.60f, 0.50f, 0.30f },
        .sun = { 0.110f, 0.100f, 0.095f, 1 }, .planet_dir = { -0.25f, 0.20f, 1.0f },
        .planet_radius = 0.25f, .planet_color = { 0.300f, 0.600f, 0.750f, 1 }, .sky = LEVEL_SKY_SPACE,
    };
}
