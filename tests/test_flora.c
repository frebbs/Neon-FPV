/* =============================================================================
 * tests/test_flora.c: the alien flora and the forest level, run headless
 *
 * The flora's builders (game/flora.c) must be pure (the same seed, the same
 * tree) and give trees and rocks a solid the player cannot walk through;
 * the scatter must keep its props off the demo route and inside its arrays.
 * The forest (game/level_forest.c) must build whole, start the player on
 * the ground in a clear spot, and draw (with its trees, through
 * game/flora_draw.c) inside the 3D pass's budget with nothing dropped, every
 * corner a real number. The campaign's own tests (test_campaign.c) also walk
 * its route and its nav to the exit.
 * A Level is big (its brushes): 'static', in the program's memory.
 * ============================================================================= */

#include "test_common.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"
#include "game/depth3d/depth3d.h"
#include "game/flora.h"
#include "game/level_draw.h"
#include "game/pmove.h"

static Level g_level;
static Depth3Vertex g_vertices[DEPTH3_MAX_VERTICES];
static Depth3 g_d;

/* Every species of tree and plant comes from some seed; the same seed is
 * always the same; the hash stays in 0..1. */
static void test_species(void)
{
    int trees[TREE_SPECIES_COUNT] = { 0 }, plants[PLANT_SPECIES_COUNT] = { 0 };
    for (Uint32 s = 0; s < 300; s++) {
        trees[flora_tree_species(s)]++;
        plants[flora_plant_species(s)]++;
        const float h = flora_hash01(s, 7);
        CHECK(h >= 0.0f && h <= 1.0f && h == flora_hash01(s, 7));
        CHECK(flora_trunk_radius(s, 10.0f) > 0.3f && flora_trunk_radius(s, 10.0f) < 1.0f);
    }
    for (int i = 0; i < TREE_SPECIES_COUNT; i++) CHECK(trees[i] > 50);
    for (int i = 0; i < PLANT_SPECIES_COUNT; i++) CHECK(plants[i] > 50);
}

/* A tree's trunk and a rock stop the player; a plant does not. */
static void test_collision(void)
{
    Level *l = &g_level;
    level_clear(l);
    level_box(l, vec3(-20, -1, -20), vec3(20, 0, 20), MAT_MOSS);
    flora_tree(l, vec3(0, 0, 0), 10.0f, 3u);
    flora_rock(l, vec3(6, 0, 0), 2.0f, 4u);
    flora_plant(l, vec3(-6, 0, 0), 1.0f, 5u);
    CHECK(l->prop_count == 3 && l->dropped == 0);
    const Vec3 half = pmove_half(false);
    CHECK(!level_box_fits(l, pmove_centre(vec3(0, 0.05f, 0), false), half));
    CHECK(!level_box_fits(l, pmove_centre(vec3(6, 0.05f, 0), false), half));
    CHECK(level_box_fits(l, pmove_centre(vec3(-6, 0.05f, 0), false), half));
    /* A walk east into the trunk stops short of it. */
    Player p;
    SDL_memset(&p, 0, sizeof p);
    pmove_spawn(&p, vec3(-3, 0.05f, 0), SDL_PI_F * 0.5f);   /* facing east */
    const MoveCmd ahead = { .forward = 1.0f };
    for (int i = 0; i < GAME_TICK_RATE * 2; i++) pmove_tick(&p, l, &ahead, GAME_TICK_DT);
    CHECK(p.pos.x < -flora_trunk_radius(3u, 10.0f) - half.x + 0.05f);
}

/* The scatter keeps off the route and its keep circles, and is the same
 * every time. */
static void test_scatter(void)
{
    Level *l = &g_level;
    level_clear(l);
    level_box(l, vec3(-40, -1, -40), vec3(40, 0, 40), MAT_MOSS);
    l->spawn = vec3(0, 0.05f, -30);
    level_route(l, 0, 30, 5.0f, false);
    const FloraKeep keep[] = { { 20.0f, 0.0f, 8.0f } };
    const int n = flora_scatter(l, vec3(-40, 0, -40), vec3(40, 0, 40), 5.0f, 2.0f, keep, 1, 99u);
    CHECK(n > 60 && n == l->prop_count && l->dropped == 0);
    for (int i = 0; i < l->prop_count; i++) {
        const LevelProp *p = &l->props[i];
        CHECK(SDL_fabsf(p->pos.x) > 0.7f || p->kind == PROP_PLANT);   /* the route runs up x = 0 */
        const float dx = p->pos.x - 20.0f, dz = p->pos.z;
        CHECK(dx * dx + dz * dz > 64.0f);
    }
    static Level again;
    level_clear(&again);
    level_box(&again, vec3(-40, -1, -40), vec3(40, 0, 40), MAT_MOSS);
    again.spawn = l->spawn;
    level_route(&again, 0, 30, 5.0f, false);
    CHECK(flora_scatter(&again, vec3(-40, 0, -40), vec3(40, 0, 40), 5.0f, 2.0f, keep, 1, 99u) == n);
    CHECK(SDL_memcmp(again.props, l->props, sizeof l->props) == 0);
}

/* The forest builds whole, with many trees, a sky and fog; the player
 * starts clear, over the moss, and settles onto it. */
static void test_forest(void)
{
    Level *l = &g_level;
    level_build_forest(l);
    int trees = 0;
    for (int i = 0; i < l->prop_count; i++) trees += l->props[i].kind == PROP_TREE;
    printf("  the forest: %d brushes, %d lights, %d props (%d trees)\n", l->brush_count, l->light_count, l->prop_count, trees);
    CHECK(l->dropped == 0 && trees > 60);
    CHECK(l->look.sky == LEVEL_SKY_ATMOSPHERE && l->look.planet_radius > 0.0f && l->look.fog_density > 0.0f);
    const Vec3 half = pmove_half(false);
    CHECK(level_box_fits(l, pmove_centre(l->spawn, false), half));
    Player p;
    SDL_memset(&p, 0, sizeof p);
    pmove_spawn(&p, l->spawn, l->spawn_yaw);
    const MoveCmd none = { 0 };
    for (int i = 0; i < GAME_TICK_RATE; i++) pmove_tick(&p, l, &none, GAME_TICK_DT);
    CHECK(p.on_ground && !p.in_lava && SDL_fabsf(p.pos.y) < 0.01f);
}

/* Drawn from the start and from the clearing (with the level, the sky and
 * every prop in view): inside the budget, nothing dropped, every corner a
 * real number; trees in view give triangles. Then the wind moves them. */
static void test_forest_draw(void)
{
    const Level *l = &g_level;
    const Vec3 eyes[] = { vec3_add(l->spawn, vec3(0, 1.6f, 0)), vec3(0, 1.6f, -8), vec3(-20, 1.6f, 30) };
    for (int e = 0; e < 3; e++) {
        depth3_begin_collect(&g_d, g_vertices, DEPTH3_MAX_VERTICES);
        CHECK(depth3_begin(&g_d, NULL));
        level_draw_sky(&g_d, eyes[e]);
        level_draw(&g_d, l);
        const Uint32 level_count = g_d.count;
        flora_draw(&g_d, l, eyes[e], 0.0f, 0.0f, 3.0f);
        const Uint32 flora = (g_d.count - level_count) / 3;
        printf("  the forest from (%.0f, %.0f): %u level triangles, %u flora\n", (double)eyes[e].x, (double)eyes[e].z,
               (unsigned)(level_count / 3), (unsigned)flora);
        CHECK(g_d.dropped == 0 && flora > 2000);
        CHECK(g_d.count / 3 < DEPTH3_MAX_VERTICES / 3 / 2);   /* half the budget at most: room for the fight */
        bool finite = true;
        for (Uint32 i = level_count; i < g_d.count; i++) {
            const Depth3Vertex *v = &g_vertices[i];
            finite = finite && SDL_isinf(v->x) == 0 && SDL_isnan(v->x) == 0 && SDL_isnan(v->y) == 0 && SDL_isnan(v->nz) == 0;
        }
        CHECK(finite);
    }
    /* The same view a second later: the same number of faces, moved. */
    depth3_begin_collect(&g_d, g_vertices, DEPTH3_MAX_VERTICES);
    CHECK(depth3_begin(&g_d, NULL));
    flora_draw(&g_d, l, eyes[1], 0.0f, 0.0f, 3.0f);
    const Uint32 n = g_d.count;
    const Depth3Vertex last = g_vertices[n - 1];
    depth3_begin_collect(&g_d, g_vertices, DEPTH3_MAX_VERTICES);
    CHECK(depth3_begin(&g_d, NULL));
    flora_draw(&g_d, l, eyes[1], 0.0f, 0.0f, 4.0f);
    CHECK(g_d.count == n && (g_vertices[n - 1].x != last.x || g_vertices[n - 1].y != last.y));
}

int main(void)
{
    printf("test_flora\n");
    test_species();
    test_collision();
    test_scatter();
    test_forest();
    test_forest_draw();
    return test_finish();
}
