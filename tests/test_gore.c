/* =============================================================================
 * tests/test_gore.c: deaths, gibs and splats (game/gore.c, game/gibs.c,
 * game/decals.c, the monsters' dying drawing), run headless
 *
 * monster_hurt records each hit and the killing blow (its damage, its push,
 * the state it found the monster in) and whether it bursts the body; a big
 * blow makes flying parts and a small one only drops; the parts fly, come
 * to rest on the floor (never through it) and are gone after their life;
 * the pools never overflow however much is thrown into them; the same seed
 * throws the same parts; a fallen body leaves a splat and a thud; and every
 * kind's death, its parts and the splats draw sound triangles.
 * A Level and a World are big: they are 'static' (in the program's memory,
 * made once), never local variables on the stack.
 * ============================================================================= */

#include "test_common.h"

#include <SDL3/SDL.h>
#include "core/config.h"
#include "core/tuning.h"
#include "game/actor_parts.h"
#include "game/combat.h"
#include "game/gore.h"

static Level g_level;
static Gibs g_gibs;
static Decals g_decals;
static World g_world;

enum { DRAW_CAPACITY = 120000 };
static Depth3Vertex g_vertices[DRAW_CAPACITY];
static Depth3 g_d;

/* A closed room 20 x 20 m, the floor's top at y = 0. */
static void build_room(Level *l)
{
    const float half = 10.0f;
    level_clear(l);
    level_box(l, vec3(-half - 1, -1, -half - 1), vec3(half + 1, 0, half + 1), MAT_FLOOR);
    level_box(l, vec3(-half - 1, 0, -half - 1), vec3(-half, 4, half + 1), MAT_WALL);
    level_box(l, vec3(half, 0, -half - 1), vec3(half + 1, 4, half + 1), MAT_WALL);
    level_box(l, vec3(-half, 0, -half - 1), vec3(half, 4, -half), MAT_WALL);
    level_box(l, vec3(-half, 0, half), vec3(half, 4, half + 1), MAT_WALL);
}

static int parts_not_drops(const Gibs *g)
{
    int n = 0;
    for (int i = 0; i < GIB_MAX; i++) n += (g->items[i].active && g->items[i].part != GIB_DROP) ? 1 : 0;
    return n;
}

/* ---- What monster_hurt records ---------------------------------------------------- */

static void test_hurt_records_the_blow(void)
{
    Rng rng;
    rng_seed(&rng, 7, 1);
    static Monster m;
    monster_spawn(&m, MONSTER_ZOMBIE, vec3(0, 0, 0), 0.0f);
    CHECK(!monster_hurt(&m, 10, vec3(0, 0, 1), &rng));
    CHECK(m.hit_new && m.hit_damage == 10 && m.death_damage == 0 && !m.gibbed);
    CHECK(SDL_fabsf(m.hit_dir.z - 1.0f) < 1e-4f);
    m.state = MONSTER_CHASE;
    CHECK(monster_hurt(&m, 100, vec3(1, 0.5f, 0), &rng));   /* the push's flat part, length 1 */
    CHECK(m.death_damage == 100 && m.death_from == MONSTER_CHASE && m.gibbed);
    CHECK(SDL_fabsf(m.death_dir.x - 1.0f) < 1e-4f && SDL_fabsf(m.death_dir.y) < 1e-6f);
    CHECK(!monster_hurt(&m, 100, vec3(1, 0, 0), &rng) && m.death_damage == 100);   /* once only */

    /* Killed by small blows: no burst. Straight up (the lava): it falls back, away from its facing. */
    monster_spawn(&m, MONSTER_ZOMBIE, vec3(0, 0, 0), 0.0f);
    while (!monster_hurt(&m, 12, vec3(0, 1, 0), &rng)) m.state = MONSTER_CHASE;
    CHECK(!m.gibbed && m.death_damage == 12 && SDL_fabsf(m.death_dir.z + 1.0f) < 1e-4f);

    /* Each kind has its own threshold: a blow just under it does not burst, at it does. */
    for (int k = 0; k < MONSTER_KIND_COUNT; k++) {
        monster_spawn(&m, (MonsterKind)k, vec3(0, 0, 0), 0.0f);
        m.health = 1;
        CHECK(monster_hurt(&m, tune.gib_damage[k] - 1, vec3(0, 0, 1), &rng) && !m.gibbed);
        monster_spawn(&m, (MonsterKind)k, vec3(0, 0, 0), 0.0f);
        m.health = 1;
        CHECK(monster_hurt(&m, tune.gib_damage[k], vec3(0, 0, 1), &rng) && m.gibbed);
    }
}

/* ---- Parts in a room ------------------------------------------------------------- */

/* A burst in the room: the parts fly, land, rest above the floor, splat it,
 * and are all gone after their life. */
static void test_parts_rest_and_expire(void)
{
    build_room(&g_level);
    gibs_clear(&g_gibs);
    decals_clear(&g_decals);
    Rng rng;
    rng_seed(&rng, 11, 2);
    static Monster m;
    monster_spawn(&m, MONSTER_ZOMBIE, vec3(0, 0, 0), 0.0f);
    const int made = gibs_burst(&g_gibs, &m, vec3(1, 0, 0), &rng);
    CHECK(made > 6 && gibs_count(&g_gibs) == made);
    for (int t = 0; t < GAME_TICK_RATE * 4; t++) gibs_tick(&g_gibs, &g_decals, &g_level, &rng, GAME_TICK_DT);
    int resting = 0;
    for (int i = 0; i < GIB_MAX; i++) {
        const Gib *p = &g_gibs.items[i];
        if (!p->active) continue;
        CHECK(p->part != GIB_DROP);   /* every drop has landed and splatted */
        CHECK(p->pos.y > 0.0f && p->pos.y < 1.0f && SDL_fabsf(p->pos.x) < 10.0f && SDL_fabsf(p->pos.z) < 10.0f);
        resting += p->resting ? 1 : 0;
    }
    CHECK(resting == parts_not_drops(&g_gibs) && resting == 6 + tune.gib_chunks);
    CHECK(decals_count(&g_decals) > 0);
    for (int i = 0; i < DECAL_MAX; i++) {
        if (g_decals.items[i].active) CHECK(SDL_fabsf(g_decals.items[i].pos.y) < 0.1f && g_decals.items[i].normal.y > 0.9f);
    }
    for (int t = 0; t < (int)((tune.gib_life * 1.25f) * (float)GAME_TICK_RATE); t++) gibs_tick(&g_gibs, &g_decals, &g_level, &rng, GAME_TICK_DT);
    CHECK(gibs_count(&g_gibs) == 0);
    for (int t = 0; t < (int)(tune.decal_life * (float)GAME_TICK_RATE); t++) decals_tick(&g_decals, GAME_TICK_DT);
    CHECK(decals_count(&g_decals) == 0);
}

/* Far more than the pools hold: they stay full, never over, every part finite. */
static void test_pools_never_overflow(void)
{
    build_room(&g_level);
    gibs_clear(&g_gibs);
    decals_clear(&g_decals);
    Rng rng;
    rng_seed(&rng, 3, 3);
    static Monster m;
    for (int i = 0; i < 40; i++) {
        monster_spawn(&m, (MonsterKind)(i % MONSTER_KIND_COUNT), vec3(0, 0, 0), 0.0f);
        gibs_burst(&g_gibs, &m, vec3(0, 0, -1), &rng);
        gibs_tick(&g_gibs, &g_decals, &g_level, &rng, GAME_TICK_DT);
    }
    for (int i = 0; i < 1000; i++) decals_add(&g_decals, SPLAT_ACID, vec3(0, 0, 0), vec3(0, 1, 0), 0.3f, &rng);
    CHECK(gibs_count(&g_gibs) <= GIB_MAX && gibs_count(&g_gibs) > GIB_MAX / 2);
    CHECK(decals_count(&g_decals) == DECAL_MAX);
    CHECK(g_gibs.next >= 0 && g_gibs.next < GIB_MAX && g_decals.next >= 0 && g_decals.next < DECAL_MAX);
    for (int i = 0; i < GIB_MAX; i++) {
        const Vec3 p = g_gibs.items[i].pos;
        CHECK(p.x == p.x && p.y == p.y && p.z == p.z);   /* not NaN */
    }
}

/* The same seed throws the same parts the same way. */
static void test_same_seed_same_parts(void)
{
    build_room(&g_level);
    static Gibs a, b;
    static Decals da, db;
    static Monster m;
    monster_spawn(&m, MONSTER_BRUTE, vec3(1, 0, 2), 0.5f);
    for (int run = 0; run < 2; run++) {
        Gibs *g = run == 0 ? &a : &b;
        Decals *d = run == 0 ? &da : &db;
        gibs_clear(g);
        decals_clear(d);
        Rng rng;
        rng_seed(&rng, 99, 2);
        gibs_burst(g, &m, vec3(0, 0, 1), &rng);
        for (int t = 0; t < GAME_TICK_RATE * 2; t++) gibs_tick(g, d, &g_level, &rng, GAME_TICK_DT);
    }
    CHECK(SDL_memcmp(&a, &b, sizeof a) == 0 && SDL_memcmp(&da, &db, sizeof da) == 0);
}

/* ---- In a game ---------------------------------------------------------------- */

static void start_room(World *w)
{
    const GameSetup s = { .seed = 5 };
    world_start(w, &s);
    build_room(&w->level);
    w->level.spawn = vec3(0, 0.05f, -6);
    w->level.spawn_yaw = 0.0f;
    pmove_spawn(&w->player, w->level.spawn, w->level.spawn_yaw);
    combat_level_start(w);
    SDL_memset(w->monsters, 0, sizeof w->monsters);
    w->cheat_immortal = true;
}

static bool saw(const World *w, EventType type)
{
    for (int i = 0; i < w->events.count; i++) {
        if (w->events.items[i].type == type) return true;
    }
    return false;
}

/* A big blow in a game: the burst (its event), the parts, no body drawn. A
 * small killing blow: the body falls, lands with a splat and a thud. */
static void test_deaths_in_a_game(void)
{
    World *w = &g_world;
    const Input in = { 0 };
    start_room(w);
    Monster *m = &w->monsters[0];
    monster_spawn(m, MONSTER_ZOMBIE, vec3(0, 0, 0), SDL_PI_F);
    world_update(w, &in, GAME_TICK_DT);
    CHECK(monster_hurt(m, 200, vec3(0, 0, 1), &w->rng));
    world_update(w, &in, GAME_TICK_DT);
    CHECK(saw(w, EVT_GIB_BURST) && m->gibbed && m->gore_done && parts_not_drops(&w->gibs) > 0);
    depth3_begin_collect(&g_d, g_vertices, DRAW_CAPACITY);
    CHECK(depth3_begin(&g_d, NULL));
    monster_draw(&g_d, m, 0.5f);
    CHECK(g_d.count == 0);   /* burst: no body */

    start_room(w);
    monster_spawn(m, MONSTER_BRUTE, vec3(0, 0, 0), SDL_PI_F);
    world_update(w, &in, GAME_TICK_DT);
    m->health = 5;
    CHECK(monster_hurt(m, 10, vec3(0, 0, 1), &w->rng) && !m->gibbed);
    bool thud = false;
    for (int t = 0; t < GAME_TICK_RATE * 2 && !thud; t++) {
        world_update(w, &in, GAME_TICK_DT);
        thud = saw(w, EVT_BODY_THUD);
    }
    CHECK(thud && m->gore_done && parts_not_drops(&w->gibs) == 0 && decals_count(&w->decals) > 0);
    CHECK(w->shake.trauma > 0.0f);   /* a brute's landing shakes the view */
}

/* ---- Drawing ------------------------------------------------------------------ */

static bool all_finite(void)
{
    for (Uint32 i = 0; i < g_d.count; i++) {
        const Depth3Vertex *v = &g_vertices[i];
        if (!(v->x == v->x && v->y == v->y && v->z == v->z) || SDL_fabsf(v->x) > 1e4f) return false;
    }
    return true;
}

/* Every kind dying, pushed from ahead, behind and the side, at every moment
 * of its fall; its parts and the splats. All sound, nothing dropped. */
static void test_drawing(void)
{
    static Monster m;
    const Vec3 pushes[] = { vec3(0, 0, -1), vec3(0, 0, 1), vec3(1, 0, 0) };
    for (int k = 0; k < MONSTER_KIND_COUNT; k++) {
        for (int p = 0; p < 3; p++) {
            for (int s = 0; s <= 10; s++) {
                monster_spawn(&m, (MonsterKind)k, vec3(0, 0, 0), 0.0f);
                m.hurt_flash = 1.0f;
                m.hit_dir = m.death_dir = pushes[p];
                m.death_from = (k == MONSTER_STALKER && s % 2) ? MONSTER_LEAP : MONSTER_CHASE;
                m.state = s == 10 ? MONSTER_DEAD : MONSTER_DYING;
                m.state_time = (float)s * 0.1f * tune.zombie_dying_time;
                depth3_begin_collect(&g_d, g_vertices, DRAW_CAPACITY);
                CHECK(depth3_begin(&g_d, NULL));
                monster_draw(&g_d, &m, 0.5f);
                CHECK(g_d.count > 0 && g_d.dropped == 0 && all_finite());
            }
        }
    }
    World *w = &g_world;
    start_room(w);
    for (int k = 0; k < MONSTER_KIND_COUNT; k++) {
        monster_spawn(&m, (MonsterKind)k, vec3((float)k - 2.0f, 0, 0), 0.0f);
        gibs_burst(&w->gibs, &m, vec3(0, 0, 1), &w->fx_rng);
        decals_add(&w->decals, gibs_splat_kind((MonsterKind)k), vec3((float)k, 0, 2), vec3(0, 1, 0), 0.5f, &w->fx_rng);
    }
    depth3_begin_collect(&g_d, g_vertices, DRAW_CAPACITY);
    CHECK(depth3_begin(&g_d, NULL));
    gore_draw(&g_d, w, 0.5f, vec3(1, 0, 0), vec3(0, 1, 0));
    CHECK(g_d.count > 0 && g_d.count % 3 == 0 && g_d.dropped == 0 && all_finite());
}

int main(void)
{
    printf("test_gore\n");
    test_hurt_records_the_blow();
    test_parts_rest_and_expire();
    test_pools_never_overflow();
    test_same_seed_same_parts();
    test_deaths_in_a_game();
    test_drawing();
    return test_finish();
}
