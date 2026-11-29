/* =============================================================================
 * tests/test_render.c: what this game gives the engine's 3D pass, run headless
 *
 * The pass itself and its pure maths (the shadow matrix, the material code,
 * the see-through and casters marks, the shapes) are the engine's and are
 * tested there (its tests/test_depth3d.c). Here: the tuned shadow and air
 * values reaching the scene (scene3d_fill); this game's LOOK (scene3d_look:
 * its patterns and sky, and the veils' tuned edge and near fade); the
 * materials' details and the level's faces wearing them; and the soft VEILS
 * (shape_veil) with the game's tuned look: thick in the middle, gone at the
 * rim, thinning away near the eye, all marked as veils.
 * ============================================================================= */

#include "test_common.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"
#include "game/level_draw.h"
#include "game/scene3d.h"
#include "game/world.h"
#include "render3d/depth3d.h"
#include "render3d/shape3d.h"

static bool near_f(float a, float b, float eps)
{
    return SDL_fabsf(a - b) <= eps;
}

/* scene3d_fill hands the tuned shadow and air values to the pass. */
static void test_scene_fill(void)
{
    static World w;
    start_game(&w, 7, DIFFICULTY_NORMAL);   /* test_common.h: the first level, as a new game */
    Depth3Scene s;
    scene3d_fill(&s, &w.level, vec3(0, 1.6f, 0), 0.0f, 0.0f, 1.0f);
    CHECK(s.shadow_map_size == tune.shadow_map_size && s.shadow_map_size > 0);
    CHECK(near_f(s.shadow_range, tune.shadow_range, 1e-6f) && s.shadow_range > 0.0f);
    CHECK(near_f(s.cloud_cover, tune.cloud_cover, 1e-6f) && near_f(s.fog_falloff, tune.fog_falloff, 1e-6f));
    CHECK(near_f(s.detail_strength, tune.texture_detail_strength, 1e-6f) && near_f(s.detail_bump, tune.texture_detail_bump, 1e-6f));
    for (int i = 0; i < SURFACE_COUNT - 1; i++) CHECK(near_f(s.detail_tile[i], tune.texture_tile[i], 1e-6f) && s.detail_tile[i] > 0.0f);
}

/* A material code taken apart as the engine's kit_depth3d.frag does. */
static void decode(float code, int *pattern, int *detail, float *strength)
{
    const int c = (int)(code + 0.5f);
    *pattern = c % DEPTH3_CODE_DETAIL;
    *detail = (c / DEPTH3_CODE_DETAIL) % DEPTH3_CODE_DETAIL;
    const int steps = c / DEPTH3_CODE_STRENGTH;   /* whole steps: the division drops the pattern and detail */
    *strength = (float)steps * DEPTH3_STRENGTH_MAX / (float)DEPTH3_STRENGTH_STEPS;
}

/* The materials' details: each a picture the game has (or none); glowing,
 * invisible and striped materials stay clean; the level's faces wear their
 * material's detail, and what is drawn after the level has none. */
static void test_level_details(void)
{
    for (int m = 0; m < MAT_COUNT; m++) {
        const MaterialDef *def = material_def(m);
        const MaterialDetail *k = material_detail(m);
        CHECK(k->detail >= SURFACE_NONE && k->detail < SURFACE_COUNT);
        CHECK(k->strength >= 0.0f && k->strength <= DEPTH3_STRENGTH_MAX);
        if (def->emissive > 0.0f || def->invisible || def->pattern == DEPTH3_PATTERN_STRIPES) CHECK(k->detail == SURFACE_NONE);
    }
    CHECK(material_detail(MAT_FLOOR)->detail != SURFACE_NONE && material_detail(MAT_ROCK)->detail == SURFACE_ROCK);
    CHECK(material_detail(-1) == material_detail(MAT_WALL));

    static World w;
    start_game(&w, 7, DIFFICULTY_NORMAL);
    static Depth3Vertex buffer[DEPTH3_MAX_VERTICES];   /* static: 12 MB, too big for the stack */
    Depth3 d;
    depth3_begin_collect(&d, buffer, DEPTH3_MAX_VERTICES);
    CHECK(depth3_begin(&d, NULL));
    level_draw(&d, &w.level);
    CHECK(d.count > 0 && d.dropped == 0);
    int with_detail = 0;
    for (Uint32 i = 0; i < d.count; i++) {
        int p = -1, k = -1;
        float s = 0.0f;
        decode(buffer[i].pattern, &p, &k, &s);
        if (k != SURFACE_NONE) with_detail++;
        CHECK(k < SURFACE_COUNT && p <= DEPTH3_PATTERN_GLASS);
    }
    CHECK(with_detail > 0 && with_detail < (int)d.count);
    CHECK(d.detail == 0);   /* reset after the level */
}

/* This game's look: its veils follow the tuning; its patterns and sky are
 * the engine's defaults' values (Neon FPV's look is where they came from). */
static void test_look(void)
{
    Depth3Look k, engine;
    scene3d_look(&k);
    depth3_look_default(&engine);
    CHECK(k.veil_soft_edge == tune.veil_soft_edge && k.veil_near_fade == tune.veil_near_fade && k.veil_near == tune.eye_near);
    CHECK(k.panel_width == engine.panel_width && k.hull_band.r == engine.hull_band.r && k.ring_gap == engine.ring_gap);
    CHECK(k.cloud_height == engine.cloud_height && k.star_share == engine.star_share && k.space.b == engine.space.b);
}

/* A veil drawn into a fresh collecting buffer with the game's look (the
 * tuned veils): how many vertices it made. */
static Uint32 draw_veil(Depth3 *d, Depth3Vertex *buffer, Uint32 capacity, Vec3 c, float radius, float see_through)
{
    depth3_begin_collect(d, buffer, capacity);
    Depth3Look look;
    scene3d_look(&look);
    depth3_set_look(d, &look);
    CHECK(depth3_begin(d, NULL));
    shape_veil(d, c, vec3(0, 0, 0), vec3(1, 0, 0), vec3(0, 1, 0), radius, 8, 0.0f, see_through, (Paint){ { 0.5f, 0.5f, 0.5f, 1 }, 0.0f });
    return d->count;
}

/* A veil: a middle as thick as asked, a rim with nothing left, every corner
 * marked as a veil (DEPTH3_VEIL + 0..1: no shadow); near the eye it thins,
 * and inside the near plane it is gone; no soft edge: a plain fan; a veil
 * fully see-through draws nothing. */
static void test_veil(void)
{
    static Depth3Vertex buffer[256];
    Depth3 d;
    const float soft = tune.veil_soft_edge, fade = tune.veil_near_fade;   /* put back at the end */
    tune.veil_soft_edge = 0.5f;
    tune.veil_near_fade = 1.5f;
    CHECK(draw_veil(&d, buffer, 256, vec3(0, 0, 10), 1.0f, 0.4f) == 8 * 3 * 3);   /* 8 sides: a fan and a band of 2 */
    bool marked = true;
    for (Uint32 i = 0; i < d.count; i++) marked = marked && buffer[i].see_through >= DEPTH3_VEIL && buffer[i].see_through <= DEPTH3_VEIL + 1.0f;
    CHECK(marked);
    CHECK(near_f(buffer[0].see_through, DEPTH3_VEIL + 0.4f, 1e-5f));   /* the fan's middle */
    CHECK(near_f(buffer[1].see_through, DEPTH3_VEIL + 0.4f, 1e-5f));   /* the inner ring */
    CHECK(near_f(buffer[4].see_through, DEPTH3_VEIL + 1.0f, 1e-5f));   /* the band's first rim corner */
    CHECK(near_f(buffer[0].nz, -1.0f, 1e-5f));                         /* facing the eye */
    /* Half way into the fade: thinner than far away, not yet gone. */
    draw_veil(&d, buffer, 256, vec3(0, 0, 0.75f), 0.2f, 0.4f);
    CHECK(buffer[0].see_through > DEPTH3_VEIL + 0.45f && buffer[0].see_through < DEPTH3_VEIL + 0.95f);
    /* Inside the near plane: nothing left anywhere. */
    draw_veil(&d, buffer, 256, vec3(0, 0, tune.eye_near * 0.5f), tune.eye_near * 0.3f, 0.0f);
    bool gone = d.count > 0;
    for (Uint32 i = 0; i < d.count; i++) gone = gone && near_f(buffer[i].see_through, DEPTH3_VEIL + 1.0f, 1e-5f);
    CHECK(gone);
    tune.veil_soft_edge = 0.0f;
    CHECK(draw_veil(&d, buffer, 256, vec3(0, 0, 10), 1.0f, 0.4f) == 8 * 3);   /* a hard edge: the fan only */
    CHECK(draw_veil(&d, buffer, 256, vec3(0, 0, 10), 1.0f, 1.0f) == 0);       /* fully see-through: nothing */
    tune.veil_soft_edge = soft;
    tune.veil_near_fade = fade;
}

int main(void)
{
    printf("test_render\n");
    test_scene_fill();
    test_look();
    test_level_details();
    test_veil();
    return test_finish();
}
