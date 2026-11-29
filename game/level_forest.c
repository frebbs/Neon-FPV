/* =============================================================================
 * game/level_forest.c: the campaign's third level, an alien jungle
 *
 * Built in code with the helpers of level.h and the flora of flora.h.
 * Metres; x east, y up, z north; the moss's top is y = 0. The playable
 * ground is about 100 m square (x and z -51..51, held in by invisible
 * MAT_CLIP walls); trees stand on past it into the fog, under a violet dusk
 * with a great pale moon in the north.
 *
 * The places, from the player's start in the south (looking north):
 *   - a winding PATH through dense trees, west then east, to an ARCH;
 *   - the CLEARING (round x 0, z 6, about 16 m across): ruins of an older
 *     people: the arch on its south side, a STEPPED PLATFORM of three tiers
 *     in its middle with a glowing altar, broken PILLARS round its edge;
 *   - the TOXIC POOL east of it (x 19..29, z -1..9): a glowing green pit,
 *     1 m below the moss (it hurts as lava does; low enough to climb out),
 *     ringed by crystals;
 *   - the path on north-east to the great trees, then west across the north
 *     to the EXIT on a ruined DAIS (x -22, z 44) under a second arch;
 *   - back down the west side, past a broken wall, to the start; west of
 *     it a stone VAULT behind a door locked with the yellow key.
 * A stone gate stands in the south arch and sinks as anyone comes near.
 * The route the bot walks IS the path: flora_scatter keeps every tree off
 * it, so it stays a clear, walkable way (tests/test_campaign.c walks it).
 * The objective (game/objective.h, the words in game/story.c): three SPORE
 * VENTS, consoles that cap the shafts the spores rise from: one beside the
 * path in the south, one at the east foot of the platform in the clearing,
 * one on the north path; the beacon on the altar wakes when all three are
 * sealed and the exit's dais opens. They are placed before the jungle's
 * scatter, so no tree grows into them.
 * Monsters: every kind, more than the station: spitters on the ruins,
 * brutes in the open, drones over the clearing and the pool.
 * ============================================================================= */
#include "game/level.h"

#include <SDL3/SDL.h>
#include "game/flora.h"
#include "game/monster.h"   /* MonsterKind */
#include "game/objective.h" /* level_terminal, level_beacon */
#include "game/door.h"      /* level_door, level_keycard */

/* Light colours (HDR: 1 is bright). */
static const Color TOXIC_GLOW = { 0.50f, 1.80f, 0.40f, 1 };
static const Color ALTAR_GLOW = { 0.40f, 1.00f, 1.40f, 1 };
static const Color EXIT_GLOW  = { 0.40f, 1.40f, 0.60f, 1 };
static const Color SPORE_GLOW = { 0.90f, 0.40f, 1.30f, 1 };   /* round the fungus trees */
static const Color POD_GLOW   = { 0.35f, 1.10f, 1.00f, 1 };

/* The heights everything is built to. */
static const float TIER     = 0.45f;   /* one tier of the platform (under the 0.49 m step) */
static const float POOL_TOP = -1.0f;   /* the toxic pool's surface */
static const float DAIS_TOP = 0.4f;    /* the exit's dais */

/* The clearing's middle and radius, and the pool, which the trees keep off. */
static const FloraKeep KEEP[] = {
    { 0.0f, 6.0f, 15.0f },     /* the clearing */
    { 24.0f, 4.0f, 9.0f },     /* the pool and its crystals */
    { -22.0f, 44.0f, 6.0f },   /* the exit's dais */
    { 0.0f, -44.0f, 5.0f },    /* the start */
    { -44.0f, -4.0f, 6.0f },   /* the vault in the west */
    { -36.0f, -4.0f, 4.0f },   /* the way to its door */
};

/* The ground: moss over everything, with the pool's pit cut out of it, the
 * pool's surface, the invisible walls round the played part. */
static void build_ground(Level *l)
{
    level_box(l, vec3(-62, -4, -62), vec3(62, 0, -1), MAT_MOSS);
    level_box(l, vec3(-62, -4, 9), vec3(62, 0, 62), MAT_MOSS);
    level_box(l, vec3(-62, -4, -1), vec3(19, 0, 9), MAT_MOSS);
    level_box(l, vec3(29, -4, -1), vec3(62, 0, 9), MAT_MOSS);
    level_box(l, vec3(19, -4, -1), vec3(29, POOL_TOP, 9), MAT_TOXIC);
    level_light(l, vec3(24, 0.5f, 4), 16.0f, TOXIC_GLOW);
    level_box(l, vec3(-53, -3, -53), vec3(-51, 40, 53), MAT_CLIP);
    level_box(l, vec3(51, -3, -53), vec3(53, 40, 53), MAT_CLIP);
    level_box(l, vec3(-53, -3, -53), vec3(53, 40, -51), MAT_CLIP);
    level_box(l, vec3(-53, -3, 51), vec3(53, 40, 53), MAT_CLIP);
}

/* A carved pillar: a square shaft on a wider foot under a cap; 'broken'
 * cuts its top off at a slant (seeded by 'i'). */
static void pillar(Level *l, float x, float z, float height, bool broken, int i)
{
    level_box(l, vec3(x - 0.75f, 0, z - 0.75f), vec3(x + 0.75f, 0.4f, z + 0.75f), MAT_RUIN);
    Brush3 *b = level_box(l, vec3(x - 0.5f, 0.4f, z - 0.5f), vec3(x + 0.5f, height, z + 0.5f), MAT_RUIN);
    if (broken) {
        const float a = flora_hash01(77u, (Uint32)i) * 2.0f * SDL_PI_F;
        if (b != NULL) brush3_cut(b, vec3(x, height * 0.8f, z), vec3(SDL_cosf(a), 1.2f, SDL_sinf(a)));
        return;
    }
    level_box(l, vec3(x - 0.7f, height, z - 0.7f), vec3(x + 0.7f, height + 0.35f, z + 0.7f), MAT_RUIN);
}

/* An arch over a way north-south at 'x', 'z': two pillars and a lintel. */
static void arch(Level *l, float x, float z, float width, float height)
{
    pillar(l, x - width * 0.5f, z, height, false, 0);
    pillar(l, x + width * 0.5f, z, height, false, 0);
    level_box(l, vec3(x - width * 0.5f - 0.9f, height + 0.35f, z - 0.6f), vec3(x + width * 0.5f + 0.9f, height + 1.1f, z + 0.6f), MAT_RUIN);
    level_box(l, vec3(x - 0.5f, height + 1.1f, z - 0.4f), vec3(x + 0.5f, height + 1.5f, z + 0.4f), MAT_GLASS);   /* a glowing keystone */
}

/* The clearing's ruins: the south arch, the platform and its altar, the
 * ring of pillars (where the path does not pass), a fallen one. */
static void build_ruins(Level *l)
{
    arch(l, 0.0f, -6.0f, 5.0f, 4.6f);
    level_box(l, vec3(-7, 0, 0), vec3(7, TIER, 13), MAT_RUIN);
    level_box(l, vec3(-5, TIER, 2), vec3(5, TIER * 2, 11), MAT_RUIN);
    level_box(l, vec3(-3, TIER * 2, 4), vec3(3, TIER * 3, 9), MAT_RUIN);
    level_box(l, vec3(-0.6f, TIER * 3, 8.2f), vec3(0.6f, TIER * 3 + 1.0f, 8.8f), MAT_RUIN);   /* the altar */
    level_box(l, vec3(-0.5f, TIER * 3 + 1.0f, 8.25f), vec3(0.5f, TIER * 3 + 1.1f, 8.75f), MAT_GLASS);
    level_light(l, vec3(0, TIER * 3 + 2.0f, 7.5f), 12.0f, ALTAR_GLOW);
    for (int i = 0; i < 10; i++) {
        const float a = (float)i * 2.0f * SDL_PI_F / 10.0f + 0.2f;
        const float x = SDL_sinf(a) * 14.0f, z = 6.0f + SDL_cosf(a) * 14.0f;
        if (flora_route_distance(l, x, z) < 3.0f) continue;   /* the path goes through here */
        pillar(l, x, z, 3.5f + 2.5f * flora_hash01(78u, (Uint32)i), i % 3 != 0, i);
    }
    /* A fallen pillar lying across the moss in the north-west of the clearing. */
    Brush3 *b = level_box(l, vec3(-11, 0, 14), vec3(-5, 1.0f, 15), MAT_RUIN);
    if (b != NULL) brush3_cut(b, vec3(-5, 1.0f, 14.5f), vec3(1, 1, 0));
}

/* The crystals round the pool's far sides, glowing. */
static void build_pool(Level *l)
{
    static const float CRYSTALS[][4] = {   /* x, z, radius, height */
        { 30.5f, 1.0f, 0.6f, 4.5f }, { 31.2f, 4.5f, 0.5f, 3.2f }, { 30.4f, 8.0f, 0.7f, 5.4f }, { 27.0f, 10.4f, 0.4f, 2.4f },
        { 22.0f, 10.6f, 0.5f, 3.0f }, { 26.0f, -2.4f, 0.45f, 2.6f }, { 21.0f, -2.2f, 0.35f, 1.8f }, { 32.5f, 6.5f, 0.4f, 2.2f },
    };
    for (int i = 0; i < (int)(sizeof CRYSTALS / sizeof CRYSTALS[0]); i++) {
        const float *c = CRYSTALS[i];
        Brush3 *b = level_prism(l, vec3(c[0], 0, c[1]), c[2], c[3], 5 + i % 2, MAT_GLASS);
        const float a = flora_hash01(79u, (Uint32)i) * 2.0f * SDL_PI_F;
        if (b != NULL) brush3_cut(b, vec3(c[0], c[3] * 0.85f, c[1]), vec3(SDL_cosf(a), 0.6f, SDL_sinf(a)));
    }
}

/* The exit's dais in the north-west under a second arch, a broken wall on
 * the west side, the exit pad. */
static void build_dais(Level *l)
{
    level_box(l, vec3(-26, 0, 40), vec3(-18, DAIS_TOP, 48), MAT_RUIN);
    level_box(l, vec3(-23.5f, DAIS_TOP, 42.5f), vec3(-20.5f, DAIS_TOP + 0.04f, 45.5f), MAT_GLASS);   /* the exit pad */
    level_light(l, vec3(-22, DAIS_TOP + 1.5f, 44), 9.0f, EXIT_GLOW);
    arch(l, -22.0f, 47.0f, 6.0f, 5.0f);
    static const float WALL[][6] = {   /* mins, maxs: a wall with gaps, its tops broken */
        { -40, 0, 0, -39, 3.2f, 6 }, { -40, 0, 8, -39, 2.2f, 12 }, { -40, 0, 14, -39, 3.6f, 18 },
    };
    for (int i = 0; i < 3; i++) {
        const float *w = WALL[i];
        Brush3 *b = level_box(l, vec3(w[0], w[1], w[2]), vec3(w[3], w[4], w[5]), MAT_RUIN);
        if (b != NULL) brush3_cut(b, vec3(w[0], w[4] * 0.8f, (w[2] + w[5]) * 0.5f), vec3(0, 1, (float)(i % 2) * 2.0f - 1.0f));
    }
}

/* The doors (game/door.h): a stone gate in the south arch that sinks into
 * the moss as anyone comes near, and the VAULT in the west (x -47..-41,
 * z -7..-1): a stone room whose door, LOCKED with the yellow key (it lies
 * on the north path), slides north into its wall. Inside: ammunition and
 * health. */
static void build_doors(Level *l)
{
    level_door(l, vec3(-2, 0, -6.2f), vec3(2, 4.6f, -5.8f), vec3(0, -4.6f, 0), KEY_NONE, MAT_RUIN);
    const float H = 3.6f;
    level_box(l, vec3(-47, 0, -7), vec3(-46.4f, H, -1), MAT_RUIN);
    level_box(l, vec3(-46.4f, 0, -1.6f), vec3(-41, H, -1), MAT_RUIN);
    level_box(l, vec3(-46.4f, 0, -7), vec3(-41, H, -6.4f), MAT_RUIN);
    level_box(l, vec3(-41.6f, 0, -6.4f), vec3(-41, H, -4.6f), MAT_RUIN);
    level_box(l, vec3(-41.6f, 0, -3.2f), vec3(-41, H, -1.6f), MAT_RUIN);
    level_box(l, vec3(-41.6f, 2.6f, -4.6f), vec3(-41, H, -3.2f), MAT_RUIN);
    level_box(l, vec3(-47.3f, H, -7.3f), vec3(-40.7f, H + 0.6f, -0.7f), MAT_RUIN);
    level_box(l, vec3(-41.0f, 2.8f, -4.2f), vec3(-40.9f, 3.2f, -3.6f), MAT_GLASS);   /* a glowing stone over the door */
    level_light(l, vec3(-44, 2.4f, -4), 6.0f, ALTAR_GLOW);
    level_door(l, vec3(-41.5f, 0, -4.6f), vec3(-41.1f, 2.6f, -3.2f), vec3(0, 0, 1.45f), KEY_YELLOW, MAT_RUIN);
    level_keycard(l, KEY_YELLOW, vec3(2.0f, 0, 41.0f));
    level_thing(l, THING_HEALTH, vec3(-45.5f, 0, -5.5f), 0);
    level_thing(l, THING_ROCKETS, vec3(-45.5f, 0, -2.6f), 0);
    level_thing(l, THING_CELLS, vec3(-43.5f, 0, -2.6f), 0);
}

/* The monsters (every kind, more than the station's), the pickups, the exit. */
static void build_things(Level *l)
{
    const float PI = SDL_PI_F;
    level_monster(l, MONSTER_ZOMBIE, vec3(-12, 0, -20), PI);
    level_monster(l, MONSTER_STALKER, vec3(6, 0, -16), -PI * 0.5f);
    level_monster(l, MONSTER_ZOMBIE, vec3(-15, 0, -8), PI);
    level_monster(l, MONSTER_DRONE, vec3(14, 0, -4), PI);
    level_monster(l, MONSTER_SPITTER, vec3(-1.5f, TIER * 3, 5.5f), PI);
    level_monster(l, MONSTER_SPITTER, vec3(-4.0f, TIER * 2, 10.0f), PI);
    level_monster(l, MONSTER_STALKER, vec3(16, 0, 12), -PI * 0.5f);
    level_monster(l, MONSTER_DRONE, vec3(-8, 0, 13), PI);
    level_monster(l, MONSTER_BRUTE, vec3(0, 0, 20), PI);
    level_monster(l, MONSTER_ZOMBIE, vec3(20, 0, 26), PI);
    level_monster(l, MONSTER_STALKER, vec3(28, 0, 30), PI);
    level_monster(l, MONSTER_DRONE, vec3(24, 0, 40), PI);
    level_monster(l, MONSTER_ZOMBIE, vec3(8, 0, 40), -PI * 0.5f);
    level_monster(l, MONSTER_BRUTE, vec3(-14, 0, 40), PI * 0.5f);
    level_monster(l, MONSTER_SPITTER, vec3(-24.5f, DAIS_TOP, 41), PI);
    level_monster(l, MONSTER_ZOMBIE, vec3(-30, 0, 24), PI);
    level_monster(l, MONSTER_STALKER, vec3(-32, 0, 8), PI);
    level_thing(l, THING_HEALTH, vec3(-4, 0, -30), 0);
    level_thing(l, THING_ARMOUR_GREEN, vec3(-10, 0, -14), 0);
    level_thing(l, THING_ARMOUR_YELLOW, vec3(1.5f, TIER * 3, 7.0f), 0);
    level_thing(l, THING_HEALTH, vec3(30, 0, 24), 0);
    level_thing(l, THING_HEALTH, vec3(-34, 0, 16), 0);
    level_thing(l, THING_HEALTH, vec3(4, 0, 44), 0);
    /* Ammo along the path (the level gave none, so a player who came with
     * little had nothing to fight with): shells near the start and on the
     * north path, rockets in the clearing, cells on the way north-east. */
    level_thing(l, THING_SHELLS, vec3(-9, 0, -26.5f), 0);
    level_thing(l, THING_ROCKETS, vec3(11.5f, 0, 10.25f), 0);
    level_thing(l, THING_CELLS, vec3(26, 0, 28), 0);
    level_thing(l, THING_SHELLS, vec3(0.5f, 0, 40.8f), 0);
    level_exit(l, vec3(-22, DAIS_TOP + 0.04f, 44));   /* on its pad */
    /* The objective: three spore vents, each facing the open path (yaw: a
     * quarter turn faces east, +x; a half turn south, -z), and the beacon on
     * the altar's glowing top. */
    level_terminal(l, vec3(-14.6f, 0, -18.0f), PI * 0.5f);   /* west of the path, south */
    level_terminal(l, vec3(9.0f, 0, 6.0f), PI * 0.5f);       /* the clearing, by the platform's east side */
    level_terminal(l, vec3(8.0f, 0, 43.4f), PI);             /* north of the path, north */
    level_beacon(l, vec3(0.0f, TIER * 3 + 1.1f, 8.5f));
}

/* The bot's walk, which is the path: west and north through the trees,
 * under the arch, round the platform's east side, north-east, west across
 * the north past the dais, and back down the west side. */
static void build_route(Level *l)
{
    static const float LEGS[][3] = {   /* x, z, seconds */
        { 0, -34, 2.2f }, { -12, -24, 2.6f }, { -10, -12, 2.2f }, { 0, -10, 2.0f }, { 0, -2, 1.8f },
        { 10, -1, 2.2f }, { 12, 14, 2.8f }, { 22, 22, 2.4f }, { 30, 34, 2.6f }, { 16, 42, 2.6f },
        { -10, 40, 3.8f }, { -28, 32, 3.0f }, { -34, 16, 2.8f }, { -26, 4, 2.6f }, { -24, -14, 3.0f },
    };
    for (int i = 0; i < (int)(sizeof LEGS / sizeof LEGS[0]); i++) level_route(l, LEGS[i][0], LEGS[i][1], LEGS[i][2], false);
}

/* The jungle: the scatter over the played ground and past its walls into
 * the fog, then a light under some of the fungus trees (their glow). */
static void build_jungle(Level *l)
{
    flora_scatter(l, vec3(-58, 0, -58), vec3(58, 0, 58), 6.4f, 2.2f, KEEP, (int)(sizeof KEEP / sizeof KEEP[0]), 0xF0E57u);
    for (int i = 0; i < l->prop_count && l->light_count < 48; i++) {
        const LevelProp *p = &l->props[i];
        if (p->kind != PROP_TREE || flora_tree_species(p->seed) == TREE_FROND) continue;
        if (SDL_fabsf(p->pos.x) > 50.0f || SDL_fabsf(p->pos.z) > 50.0f) continue;
        const bool fungus = flora_tree_species(p->seed) == TREE_FUNGUS;
        level_light(l, vec3_add(p->pos, vec3(0, p->size * (fungus ? 0.55f : 0.8f), 0)), p->size * 1.2f, fungus ? POD_GLOW : SPORE_GLOW);
    }
}

void level_build_forest(Level *l)
{
    level_clear(l);
    build_ground(l);
    build_things(l);
    build_route(l);
    build_doors(l);   /* after the route: the keycard and the vault's things, before the scatter */
    l->spawn = vec3(0.0f, 0.05f, -44.0f);   /* just above the moss: the player settles onto it */
    l->spawn_yaw = 0.0f;                    /* north: up the path */
    build_ruins(l);
    build_pool(l);
    build_dais(l);
    build_jungle(l);
    /* Dusk in the jungle: a violet haze, thick, under a deep purple
     * zenith; a dim cool sun low in the south; a great pale moon. */
    l->look = (LevelLook){
        .fog = { 0.20f, 0.12f, 0.30f, 1 }, .fog_density = 0.034f, .ambient = { 0.11f, 0.12f, 0.15f, 1 },
        .sky_up = { 0.06f, 0.08f, 0.12f, 1 }, .sun_dir = { 0.35f, 0.32f, -0.70f },
        .sun = { 0.60f, 0.48f, 0.80f, 1 }, .planet_dir = { -0.25f, 0.42f, 0.87f },
        .planet_radius = 0.20f, .planet_color = { 0.86f, 0.82f, 0.96f, 1 }, .sky = LEVEL_SKY_ATMOSPHERE,
        .zenith = { 0.05f, 0.02f, 0.12f, 1 },
    };
}
