/* =============================================================================
 * tests/test_monster.c: the zombie: its walking, steering and attacks (stage 4), run headless
 *
 * The nav (systems/nav3d.h) of small levels built here and of the hangar, then
 * the zombie hunting a player who stands still: across open floor, round a
 * wall, out of a dead end, over the only bridge of a lava pit, up the stairs
 * to the hangar's gallery and up the ramp to its deck, from every place a
 * zombie rises; never in lava on the way. Then its blows (only in reach and
 * in sight), pain, death and the body cleared away, keeping bodies apart,
 * and the same seed giving the same walk. The nav built a share at a time
 * and searched to a budget (the level-start hitch, TD-007) gives the same
 * map and the same walks.
 * A Level and a Nav3d are big: 'static', in the program's memory, not on the
 * stack.
 * ============================================================================= */

#include "test_common.h"

#include <SDL3/SDL.h>
#include "core/config.h"
#include "core/tuning.h"
#include "game/monster.h"
#include "game/nav_world.h"

static Level g_level;
static Nav3d g_nav;

/* ---- Levels built here ----------------------------------------------------------- */

/* A closed room 30 x 30 m, the floor's top at y = 0. */
static void build_room(Level *l, float half)
{
    level_clear(l);
    level_box(l, vec3(-half - 1, -1, -half - 1), vec3(half + 1, 0, half + 1), MAT_FLOOR);
    level_box(l, vec3(-half - 1, 0, -half - 1), vec3(-half, 4, half + 1), MAT_WALL);
    level_box(l, vec3(half, 0, -half - 1), vec3(half + 1, 4, half + 1), MAT_WALL);
    level_box(l, vec3(-half, 0, -half - 1), vec3(half, 4, -half), MAT_WALL);
    level_box(l, vec3(-half, 0, half), vec3(half, 4, half + 1), MAT_WALL);
}

/* A long room crossed by a lava pit from wall to wall (z -3..3), with one
 * bridge 2 m wide (x -1..1): the only way over. */
static void build_pit(Level *l)
{
    level_clear(l);
    level_box(l, vec3(-7, -3, -16), vec3(7, 0, -3), MAT_FLOOR);
    level_box(l, vec3(-7, -3, 3), vec3(7, 0, 16), MAT_FLOOR);
    level_box(l, vec3(-7, -3, -3), vec3(7, -1.2f, 3), MAT_LAVA);
    level_box(l, vec3(-1, -0.3f, -3), vec3(1, 0, 3), MAT_TRIM);
    level_box(l, vec3(-7, 0, -16), vec3(-6, 4, 16), MAT_WALL);
    level_box(l, vec3(6, 0, -16), vec3(7, 4, 16), MAT_WALL);
    level_box(l, vec3(-6, 0, -16), vec3(6, 4, -15), MAT_WALL);
    level_box(l, vec3(-6, 0, 15), vec3(6, 4, 16), MAT_WALL);
}

/* ---- Hunting ------------------------------------------------------------------- */

enum { TRAIL_MAX = GAME_TICK_RATE * 90 };
static Vec3 g_trail[TRAIL_MAX];   /* where the zombie's feet were, tick by tick */
static int g_trail_count;

typedef struct Hunt {
    int  ticks;       /* until it was in reach of the player; -1: never */
    bool lava;        /* it touched lava on the way */
    int  hits;        /* blows that landed */
    bool far_hit;     /* a blow landed on a player out of reach */
} Hunt;

/* A zombie at 'from' hunts a player standing at 'player' for at most
 * 'seconds', until it is in reach (or, with 'to_blow', until its first blow). */
static Hunt hunt(const Level *l, Nav3d *nav, Vec3 from, Vec3 player, float seconds, bool to_blow, Uint64 seed)
{
    static Monster m;
    Rng rng;
    rng_seed(&rng, seed, 1u);
    monster_spawn(&m, MONSTER_ZOMBIE, from, 0.0f);
    Hunt h = { .ticks = -1 };
    g_trail_count = 0;
    const int most = SDL_min((int)(seconds * (float)GAME_TICK_RATE), TRAIL_MAX);
    for (int t = 0; t < most; t++) {
        MonsterTick out;
        monster_tick(&m, l, nav, player, true, &rng, GAME_TICK_DT, &out);
        g_trail[g_trail_count++] = m.body.pos;
        h.lava = h.lava || m.body.in_lava;
        const float flat = SDL_sqrtf((m.body.pos.x - player.x) * (m.body.pos.x - player.x) +
                                     (m.body.pos.z - player.z) * (m.body.pos.z - player.z));
        const bool reach = flat <= tune.zombie_reach + 0.05f && SDL_fabsf(m.body.pos.y - player.y) < 1.2f;
        if (out.damage > 0) {
            h.hits++;
            h.far_hit = h.far_hit || !reach;
        }
        if (h.ticks < 0 && reach) h.ticks = t;
        if (reach && !to_blow) break;
        if (to_blow && h.hits > 0) break;
    }
    return h;
}

/* The trail went through the box lo..hi (feet). */
static bool trail_through(Vec3 lo, Vec3 hi)
{
    for (int i = 0; i < g_trail_count; i++) {
        const Vec3 p = g_trail[i];
        if (p.x >= lo.x && p.x <= hi.x && p.y >= lo.y && p.y <= hi.y && p.z >= lo.z && p.z <= hi.z) return true;
    }
    return false;
}

/* ---- The nav --------------------------------------------------------------------- */

/* The hangar's nav: no node touches lava; the bridge, the gallery and the
 * deck are on it; the stairs lead up and the gallery's edge only down. */
static void test_nav_hangar(void)
{
    level_build_hangar(&g_level);
    const Uint64 start = SDL_GetTicksNS();
    nav_build(&g_nav, &g_level);
    const double ms = (double)(SDL_GetTicksNS() - start) / 1.0e6;
    printf("  hangar nav: %d nodes, %d dropped, %.1f ms\n", g_nav.node_count, g_nav.dropped, ms);
    CHECK(g_nav.built && g_nav.node_count > 1000 && g_nav.dropped == 0);
    int lava = 0;
    for (int i = 0; i < g_nav.node_count; i++) {
        const Vec3 p = nav3d_pos(&g_nav, i);
        lava += level_box_touches_lava(&g_level, pmove_centre(p, false), pmove_half(false), 0.02f);
    }
    CHECK(lava == 0);
    const int bridge = nav3d_find(&g_nav, vec3(0.25f, 0, -12), 0.5f);
    CHECK(bridge >= 0 && SDL_fabsf(nav3d_pos(&g_nav, bridge).y) < 0.05f);
    CHECK(!(g_nav.nodes[bridge].flags & NAV3D_EDGE));         /* the middle of the bridge */
    const int rim = nav3d_find(&g_nav, vec3(0.75f, 0, -12), 0.5f);
    CHECK(rim >= 0 && (g_nav.nodes[rim].flags & NAV3D_EDGE));   /* its side */
    CHECK(nav3d_find(&g_nav, vec3(3, 0, -12), 0.5f) < 0);       /* over the lava: nothing */
    const int gallery = nav3d_find(&g_nav, vec3(17, 4, 10), 0.5f);
    CHECK(gallery >= 0 && nav3d_pos(&g_nav, gallery).y > 3.9f);
    const int deck = nav3d_find(&g_nav, vec3(-16, 2.5f, 16), 0.5f);
    CHECK(deck >= 0 && nav3d_pos(&g_nav, deck).y > 2.4f);
    /* From the gallery the flow leads down the stairs; from the floor below the
     * gallery's edge there is no way straight up. */
    const int floor = nav3d_find(&g_nav, vec3(10, 0, 10), 0.5f);
    nav3d_flow(&g_nav, gallery);
    CHECK(floor >= 0 && nav3d_walk(&g_nav, floor) < NAV3D_FAR);
    CHECK(nav3d_walk(&g_nav, floor) > 30.0f);   /* round by the stairs, not 7 m over the railing */
    CHECK(!nav3d_line(&g_nav, floor, vec3(10, 0, 10), vec3(17, 4, 10), gallery));
    /* A level with no brushes builds an empty nav and finds nothing. */
    static Level empty;
    level_clear(&empty);
    nav_build(&g_nav, &empty);
    CHECK(g_nav.built && g_nav.node_count == 0 && nav3d_find(&g_nav, vec3(0, 0, 0), 1.0f) < 0);
}

/* TD-007: the nav built a few blocks at a time is the nav built in one go,
 * node for node; a search held to a budget of nodes per call goes on where
 * it stopped and ends with the same walk as a whole search. */
static void test_nav_spread(void)
{
    static Nav3d whole;
    level_build_hangar(&g_level);
    nav_build(&whole, &g_level);
    nav_build_begin(&g_nav, &g_level);
    int calls = 0;
    while (!nav_build_step(&g_nav, &g_level, 3)) {
        CHECK(nav3d_find(&g_nav, vec3(10, 0, 10), 0.5f) < 0);   /* half built: it finds nothing yet */
        calls++;
    }
    printf("  hangar nav spread over %d steps of 3 blocks\n", calls + 1);
    CHECK(calls > 1 && g_nav.built && g_nav.node_count == whole.node_count);
    CHECK(SDL_memcmp(g_nav.nodes, whole.nodes, sizeof(NavNode3d) * (size_t)whole.node_count) == 0);
    CHECK(SDL_memcmp(g_nav.col_count, whole.col_count, sizeof whole.col_count) == 0);

    const int from = nav3d_find(&g_nav, vec3(10, 0, 10), 0.5f), to = nav3d_find(&g_nav, vec3(17, 4, 10), 0.5f);
    nav3d_flow(&whole, to);
    nav3d_select(&g_nav, to);
    int ticks = 0;
    do {
        nav3d_budget(&g_nav, 200);   /* as the World gives it each tick */
        nav3d_reach(&g_nav, from);
        ticks++;
    } while (!nav3d_known(&g_nav, from) && ticks < 1000);
    CHECK(ticks > 1 && nav3d_known(&g_nav, from));
    CHECK(SDL_fabsf(nav3d_walk(&g_nav, from) - nav3d_walk(&whole, from)) < 0.001f);
    nav3d_budget(&g_nav, -1);
}

/* The pit level: only the bridge links one side to the other. */
static void test_nav_pit(void)
{
    build_pit(&g_level);
    nav_build(&g_nav, &g_level);
    const int south = nav3d_find(&g_nav, vec3(4, 0, -10), 0.5f), north = nav3d_find(&g_nav, vec3(-4, 0, 10), 0.5f);
    CHECK(south >= 0 && north >= 0);
    nav3d_flow(&g_nav, north);
    CHECK(nav3d_walk(&g_nav, south) < NAV3D_FAR);
    CHECK(!nav3d_line(&g_nav, south, vec3(4, 0, -10), vec3(-4, 0, 10), north));   /* straight: over the lava */
    /* Follow the flow: it keeps to the bridge. */
    int u = south, steps = 0;
    bool off_bridge = false;
    while (u >= 0 && u != north && steps++ < 500) {
        const Vec3 p = nav3d_pos(&g_nav, u);
        off_bridge = off_bridge || (p.z > -3.0f && p.z < 3.0f && SDL_fabsf(p.x) > 0.8f);
        u = nav3d_downhill(&g_nav, u);
    }
    CHECK(u == north && !off_bridge);
}

/* ---- The hunt ---------------------------------------------------------------------- */

static void test_open_floor(void)
{
    build_room(&g_level, 15.0f);
    nav_build(&g_nav, &g_level);
    const Hunt h = hunt(&g_level, &g_nav, vec3(-10, 0, -10), vec3(9, 0, 8), 30.0f, false, 1);
    /* Straight there: about 26 m at the zombie's pace, in little more time than that takes. */
    CHECK(h.ticks > 0 && !h.lava);
    CHECK((float)h.ticks * GAME_TICK_DT < 26.2f / tune.zombie_speed * 1.25f + 1.0f);
    /* Without a nav it walks straight at the player too. */
    const Hunt blind = hunt(&g_level, NULL, vec3(-10, 0, -10), vec3(9, 0, 8), 30.0f, false, 1);
    CHECK(blind.ticks > 0);
}

/* A wall across the room between them: it goes round an end. */
static void test_round_wall(void)
{
    build_room(&g_level, 15.0f);
    level_box(&g_level, vec3(-9, 0, -0.25f), vec3(9, 3, 0.25f), MAT_WALL);
    nav_build(&g_nav, &g_level);
    const Hunt h = hunt(&g_level, &g_nav, vec3(1, 0, -5), vec3(-1, 0, 5), 40.0f, false, 2);
    CHECK(h.ticks > 0);
    CHECK(trail_through(vec3(-15, -1, -1), vec3(-9, 1, 1)) || trail_through(vec3(9, -1, -1), vec3(15, 1, 1)));
}

/* Standing in a dead end (a U of walls open away from the player): it
 * walks back out of it and round, not into the corner. */
static void test_dead_end(void)
{
    build_room(&g_level, 15.0f);
    level_box(&g_level, vec3(-4, 0, -2.25f), vec3(4, 3, -1.75f), MAT_WALL);
    level_box(&g_level, vec3(-4.25f, 0, -9), vec3(-3.75f, 3, -1.75f), MAT_WALL);
    level_box(&g_level, vec3(3.75f, 0, -9), vec3(4.25f, 3, -1.75f), MAT_WALL);
    nav_build(&g_nav, &g_level);
    const Hunt h = hunt(&g_level, &g_nav, vec3(0, 0, -4), vec3(0, 0, 8), 40.0f, false, 3);
    CHECK(h.ticks > 0);
    CHECK(trail_through(vec3(-3.7f, -1, -12), vec3(3.7f, 1, -9.0f)));   /* out of the open end */
}

/* The pit: from the south side, a little off the bridge's line, to the far side. */
static void test_bridge(void)
{
    build_pit(&g_level);
    nav_build(&g_nav, &g_level);
    const Hunt h = hunt(&g_level, &g_nav, vec3(4, 0, -11), vec3(-4, 0, 11), 40.0f, false, 4);
    CHECK(h.ticks > 0 && !h.lava);
    CHECK(trail_through(vec3(-1, -0.1f, -1), vec3(1, 0.1f, 1)));   /* on the bridge */
    /* And back the other way. */
    const Hunt back = hunt(&g_level, &g_nav, vec3(-5, 0, 12), vec3(5, 0, -12), 40.0f, false, 5);
    CHECK(back.ticks > 0 && !back.lava);
}

/* The hangar: up the stairs to the gallery, up the ramp to the deck, over
 * or round the lava pit, never in it. */
static void test_hangar(void)
{
    level_build_hangar(&g_level);
    nav_build(&g_nav, &g_level);
    Hunt h = hunt(&g_level, &g_nav, vec3(5, 0, -18), vec3(17, 4.0f, 10), 60.0f, false, 6);
    CHECK(h.ticks > 0 && !h.lava && g_trail[g_trail_count - 1].y > 3.9f);
    CHECK(trail_through(vec3(14.75f, 1.0f, -14), vec3(18.25f, 3.5f, -8)));   /* by the stairs */
    h = hunt(&g_level, &g_nav, vec3(5, 0, 0), vec3(-16, 2.5f, 18), 60.0f, false, 7);
    CHECK(h.ticks > 0 && !h.lava && g_trail[g_trail_count - 1].y > 2.4f);
    CHECK(trail_through(vec3(-20, 0.5f, -4), vec3(-15, 2.4f, 8)));          /* by the ramp */
    h = hunt(&g_level, &g_nav, vec3(0, 0, -21), vec3(0, 0, -4), 40.0f, false, 8);
    CHECK(h.ticks > 0 && !h.lava);
    /* Down from the gallery to a player on the floor at the far end. */
    h = hunt(&g_level, &g_nav, vec3(17, 4.0f, 16), vec3(-5, 0, -20), 60.0f, false, 9);
    CHECK(h.ticks > 0 && !h.lava);
    /* From every place a zombie rises to where the player starts. */
    for (int i = 0; i < g_level.thing_count; i++) {
        const LevelThing *t = &g_level.things[i];
        if (t->type != THING_MONSTER_SPAWN) continue;
        if (!level_box_fits(&g_level, pmove_centre(vec3_add(t->pos, vec3(0, 0.01f, 0)), false), pmove_half(false))) {
            printf("  spawn point %d (%.1f %.1f %.1f) is inside a brush: skipped\n", i, t->pos.x, t->pos.y, t->pos.z);
            continue;
        }
        h = hunt(&g_level, &g_nav, t->pos, g_level.spawn, 60.0f, false, 10 + (Uint64)i);
        if (h.ticks < 0 || h.lava) printf("  from spawn %d (%.1f %.1f %.1f): ticks %d lava %d\n", i, t->pos.x, t->pos.y, t->pos.z, h.ticks, h.lava);
        CHECK(h.ticks > 0 && !h.lava);
    }
}

/* A player on the move (in the hangar: over the floor past the pit, to the
 * stairs, up to the gallery and along it): it follows, finding the way again
 * as the player goes, and ends up on the gallery beside the player. */
static void test_moving_target(void)
{
    level_build_hangar(&g_level);
    nav_build(&g_nav, &g_level);
    static const Vec3 route[] = { { -2, 0, -4 }, { 10, 0, -16 }, { 16.5f, 0, -15.5f }, { 16.5f, 4.0f, -7.5f },
                                  { 16.5f, 4.0f, 6 } };
    enum { LEGS = (int)(sizeof route / sizeof route[0]) - 1 };
    static Monster m;
    Rng rng;
    rng_seed(&rng, 31, 1u);
    monster_spawn(&m, MONSTER_ZOMBIE, vec3(-10, 0, 15), 0.0f);
    bool lava = false;
    float nearest = 100.0f;
    const int leg_ticks = 6 * GAME_TICK_RATE;
    for (int t = 0; t < leg_ticks * (LEGS + 4); t++) {
        const int leg = SDL_min(t / leg_ticks, LEGS);
        const float f = leg < LEGS ? (float)(t % leg_ticks) / (float)leg_ticks : 0.0f;
        const Vec3 player = leg < LEGS ? vec3_lerp(route[leg], route[leg + 1], f) : route[LEGS];
        MonsterTick out;
        monster_tick(&m, &g_level, &g_nav, player, true, &rng, GAME_TICK_DT, &out);
        lava = lava || m.body.in_lava;
        if (leg == LEGS) nearest = SDL_min(nearest, vec3_length(vec3_sub(m.body.pos, player)));
    }
    CHECK(!lava && nearest < tune.zombie_reach + 0.1f && m.body.pos.y > 3.9f);
}

/* The outpost (the level the game is played in; about 100 m across): from
 * a far corner to a player on the tower's deck, on the hall's roof and on
 * the mesa, over or round the lava fissure, never in it. */
static void test_outpost(void)
{
    level_build_outpost(&g_level);
    const Uint64 start = SDL_GetTicksNS();
    nav_build(&g_nav, &g_level);
    const double ms = (double)(SDL_GetTicksNS() - start) / 1.0e6;
    printf("  outpost nav: %d x %d columns of %.2f m, %d nodes, %d dropped, %.1f ms\n", g_nav.side_x, g_nav.side_z,
           g_nav.cell, g_nav.node_count, g_nav.dropped, ms);
    CHECK(g_nav.cell <= NAV_CELL && g_nav.dropped == 0);
    static const Vec3 PLAYERS[] = { { -33, 6.4f, 16 }, { -21, 6.4f, 19.5f }, { 6, 6.4f, 29 }, { 44, 3.04f, 36 } };
    static const Vec3 FROM[] = { { 42, 0, -38 }, { -40, 0, 42 } };
    for (int f = 0; f < 2; f++) {
        for (int p = 0; p < (int)(sizeof PLAYERS / sizeof PLAYERS[0]); p++) {
            const Hunt h = hunt(&g_level, &g_nav, FROM[f], PLAYERS[p], 85.0f, false, 40 + (Uint64)(f * 10 + p));
            const Vec3 end = g_trail[g_trail_count - 1];
            if (h.ticks < 0 || h.lava) {
                printf("  outpost: from %.0f %.0f to %.1f %.1f %.1f: ticks %d lava %d, ended at %.1f %.1f %.1f\n",
                       FROM[f].x, FROM[f].z, PLAYERS[p].x, PLAYERS[p].y, PLAYERS[p].z, h.ticks, h.lava, end.x, end.y, end.z);
            }
            CHECK(h.ticks > 0 && !h.lava && SDL_fabsf(end.y - PLAYERS[p].y) < 0.5f);
        }
    }
}

/* No way to the player (on top of a tall crate; in the air over the lava):
 * it goes as near as it can (the crate's foot; the bridge beside the
 * player), and waits there, out of the lava. */
static void test_no_way(void)
{
    build_room(&g_level, 15.0f);
    level_box(&g_level, vec3(4, 0, 4), vec3(7, 3, 7), MAT_CRATE);
    nav_build(&g_nav, &g_level);
    Hunt h = hunt(&g_level, &g_nav, vec3(-10, 0, -10), vec3(5.5f, 3.0f, 5.5f), 20.0f, false, 50);
    Vec3 end = g_trail[g_trail_count - 1];
    CHECK(h.ticks < 0 && SDL_fabsf(end.y) < 0.05f);   /* never up there */
    CHECK(SDL_sqrtf((end.x - 5.5f) * (end.x - 5.5f) + (end.z - 5.5f) * (end.z - 5.5f)) < 2.5f);   /* at its foot */
    build_pit(&g_level);
    nav_build(&g_nav, &g_level);
    CHECK(nav3d_find(&g_nav, vec3(3, 1.0f, 0), 3.0f) < 0);   /* nothing under a player over the lava */
    h = hunt(&g_level, &g_nav, vec3(4, 0, -12), vec3(3, 1.0f, 0), 20.0f, false, 51);
    end = g_trail[g_trail_count - 1];
    CHECK(!h.lava && SDL_fabsf(end.y) < 0.05f);   /* out on the bridge, as near as it can get */
    CHECK(SDL_sqrtf((end.x - 3.0f) * (end.x - 3.0f) + end.z * end.z) < 2.6f);
}

/* ---- Blows, pain, death ------------------------------------------------------------ */

/* Next to the player: it swings at once; the blow lands at the end of the
 * wind-up, once; then it recovers, and waits out its cooldown. */
static void test_attack(void)
{
    build_room(&g_level, 15.0f);
    nav_build(&g_nav, &g_level);
    static Monster m;
    Rng rng;
    rng_seed(&rng, 11, 1u);
    monster_spawn(&m, MONSTER_ZOMBIE, vec3(0, 0, 0), 0.0f);
    const Vec3 player = vec3(0, 0, 1.0f);
    MonsterTick out;
    monster_tick(&m, &g_level, &g_nav, player, true, &rng, GAME_TICK_DT, &out);
    CHECK(out.swung && m.state == MONSTER_ATTACK && out.damage == 0);
    int damage = 0, swings = 1, ticks = 1;
    for (; ticks < (int)((tune.zombie_windup + tune.zombie_recover) * (float)GAME_TICK_RATE) + 2; ticks++) {
        monster_tick(&m, &g_level, &g_nav, player, true, &rng, GAME_TICK_DT, &out);
        damage += out.damage;
        swings += out.swung;
        if (out.damage > 0) CHECK(SDL_fabsf((float)ticks * GAME_TICK_DT - tune.zombie_windup) < 2.0f * GAME_TICK_DT);
    }
    CHECK(damage == tune.zombie_damage && swings == 1 && m.state == MONSTER_CHASE);
    /* A whole hunt: every blow lands on a player in reach. */
    const Hunt h = hunt(&g_level, &g_nav, vec3(-6, 0, -6), vec3(4, 0, 5), 30.0f, true, 12);
    CHECK(h.hits == 1 && !h.far_hit);
}

/* The player steps out of reach during the wind-up: the blow misses. Out
 * of sight (a wall between, though near): no swing at all. */
static void test_attack_misses(void)
{
    build_room(&g_level, 15.0f);
    nav_build(&g_nav, &g_level);
    static Monster m;
    Rng rng;
    rng_seed(&rng, 13, 1u);
    monster_spawn(&m, MONSTER_ZOMBIE, vec3(0, 0, 0), 0.0f);
    MonsterTick out;
    monster_tick(&m, &g_level, &g_nav, vec3(0, 0, 1.0f), true, &rng, GAME_TICK_DT, &out);
    CHECK(out.swung);
    int damage = 0;
    for (int t = 0; t < GAME_TICK_RATE; t++) {
        monster_tick(&m, &g_level, &g_nav, vec3(0, 0, 4.0f), true, &rng, GAME_TICK_DT, &out);
        damage += out.damage;
    }
    CHECK(damage == 0);
    /* A wall between them, 1.3 m apart: in reach but not in sight. */
    level_box(&g_level, vec3(-6, 0, -0.25f), vec3(6, 3, 0.25f), MAT_WALL);
    nav_build(&g_nav, &g_level);
    monster_spawn(&m, MONSTER_ZOMBIE, vec3(0, 0, -0.66f), 0.0f);
    bool swung = false;
    for (int t = 0; t < GAME_TICK_RATE / 2; t++) {
        monster_tick(&m, &g_level, &g_nav, vec3(0, 0, 0.66f), true, &rng, GAME_TICK_DT, &out);
        swung = swung || out.swung;
    }
    CHECK(!swung && !m.sees);
    /* The player down: it stops hunting. */
    monster_spawn(&m, MONSTER_ZOMBIE, vec3(0, 0, -5), 0.0f);
    for (int t = 0; t < GAME_TICK_RATE; t++) {
        monster_tick(&m, &g_level, &g_nav, vec3(0, 0, -4), false, &rng, GAME_TICK_DT, &out);
        swung = swung || out.swung;
    }
    CHECK(!swung && SDL_fabsf(m.body.pos.z + 5.0f) < 0.01f);
}

static void tick_for(Monster *m, Rng *rng, float seconds)
{
    MonsterTick out;
    for (int t = 0; t < (int)(seconds * (float)GAME_TICK_RATE + 0.5f); t++) {
        monster_tick(m, &g_level, &g_nav, vec3(0, 0, 10), true, rng, GAME_TICK_DT, &out);
    }
}

/* A hit: knocked back along the shot, it staggers (when the dice say so)
 * and walks on. Enough hits: it falls (killed once), lies, is cleared away. */
static void test_pain_and_death(void)
{
    build_room(&g_level, 15.0f);
    nav_build(&g_nav, &g_level);
    static Monster m;
    Rng rng;
    rng_seed(&rng, 17, 1u);
    const float chance = tune.zombie_pain_chance;
    tune.zombie_pain_chance = 1.0f;
    monster_spawn(&m, MONSTER_ZOMBIE, vec3(0, 0, 0), 0.0f);
    CHECK(monster_alive(&m) && m.health == tune.zombie_health);
    CHECK(!monster_hurt(&m, 5, vec3(1, 0, 0), &rng));
    CHECK(m.state == MONSTER_PAIN && m.health == tune.zombie_health - 5 && m.body.vel.x > 0.0f && m.hurt_flash > 0.9f);
    tick_for(&m, &rng, tune.zombie_pain_time + 0.05f);
    CHECK(m.state == MONSTER_CHASE && m.body.pos.x > 0.0f && m.hurt_flash < 0.9f);
    tune.zombie_pain_chance = 0.0f;
    CHECK(!monster_hurt(&m, 5, vec3(1, 0, 0), &rng) && m.state == MONSTER_CHASE);
    tune.zombie_pain_chance = chance;
    CHECK(monster_hurt(&m, tune.zombie_health, vec3(0, 0, 1), &rng));
    CHECK(m.state == MONSTER_DYING && !monster_alive(&m) && m.active);
    CHECK(!monster_hurt(&m, 10, vec3(0, 0, 1), &rng));   /* killed only once */
    tick_for(&m, &rng, tune.zombie_dying_time + 0.05f);
    CHECK(m.state == MONSTER_DEAD && !monster_gone(&m));
    const Vec3 lying = m.body.pos;
    tick_for(&m, &rng, tune.zombie_corpse_time);
    CHECK(monster_gone(&m) && SDL_fabsf(m.body.pos.z - lying.z) < 0.01f);   /* the dead do not walk */
}

/* ---- Keeping apart ------------------------------------------------------------------ */

static bool boxes_overlap(const Player *a, const Player *b)
{
    return SDL_fabsf(a->pos.x - b->pos.x) < 0.8f - 0.001f && SDL_fabsf(a->pos.z - b->pos.z) < 0.8f - 0.001f;
}

static void test_separate(void)
{
    build_room(&g_level, 15.0f);
    static Monster ms[3];
    static Player player;
    monster_spawn(&ms[0], MONSTER_ZOMBIE, vec3(0, 0, 0), 0.0f);
    monster_spawn(&ms[1], MONSTER_ZOMBIE, vec3(0, 0, 0), 0.0f);    /* on top of each other */
    monster_spawn(&ms[2], MONSTER_ZOMBIE, vec3(0.3f, 0, 5), 0.0f);
    pmove_spawn(&player, vec3(0, 0, 5.2f), 0.0f);
    monsters_separate(ms, 3, &player, &g_level);
    CHECK(!boxes_overlap(&ms[0].body, &ms[1].body) && !boxes_overlap(&ms[2].body, &player));
    CHECK(SDL_fabsf(ms[0].body.pos.z) < 0.01f && SDL_fabsf(ms[1].body.pos.z) < 0.01f);   /* sideways only */
    /* Against the east wall (x = 15): the one by the wall stays out of it. */
    monster_spawn(&ms[0], MONSTER_ZOMBIE, vec3(14.55f, 0, -3), 0.0f);
    monster_spawn(&ms[1], MONSTER_ZOMBIE, vec3(14.2f, 0, -3), 0.0f);
    monsters_separate(ms, 2, NULL, &g_level);
    CHECK(level_box_fits(&g_level, pmove_centre(vec3_add(ms[0].body.pos, vec3(0, 0.01f, 0)), false), pmove_half(false)));
    CHECK(ms[0].body.pos.x < 14.61f && ms[1].body.pos.x < 14.2f);
    /* The dead are walked through. */
    monster_spawn(&ms[0], MONSTER_ZOMBIE, vec3(0, 0, 0), 0.0f);
    monster_spawn(&ms[1], MONSTER_ZOMBIE, vec3(0.2f, 0, 0), 0.0f);
    ms[1].state = MONSTER_DEAD;
    monsters_separate(ms, 2, NULL, &g_level);
    CHECK(ms[0].body.pos.x == 0.0f && ms[1].body.pos.x == 0.2f);
}

/* ---- The same game twice ------------------------------------------------------------ */

static void test_determinism(void)
{
    level_build_hangar(&g_level);
    nav_build(&g_nav, &g_level);
    static Vec3 first[TRAIL_MAX];
    const Hunt a = hunt(&g_level, &g_nav, vec3(-10, 0, 15), vec3(17, 4.0f, 0), 40.0f, false, 21);
    const int count = g_trail_count;
    SDL_memcpy(first, g_trail, sizeof first);
    nav_build(&g_nav, &g_level);   /* a fresh nav: the same */
    const Hunt b = hunt(&g_level, &g_nav, vec3(-10, 0, 15), vec3(17, 4.0f, 0), 40.0f, false, 21);
    CHECK(a.ticks == b.ticks && count == g_trail_count);
    CHECK(SDL_memcmp(first, g_trail, sizeof(Vec3) * (size_t)count) == 0);
}

int main(void)
{
    printf("test_monster\n");
    test_nav_hangar();
    test_nav_pit();
    test_nav_spread();
    test_open_floor();
    test_round_wall();
    test_dead_end();
    test_bridge();
    test_hangar();
    test_moving_target();
    test_outpost();
    test_no_way();
    test_attack();
    test_attack_misses();
    test_pain_and_death();
    test_separate();
    test_determinism();
    return test_finish();
}
