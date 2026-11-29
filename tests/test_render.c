/* =============================================================================
 * tests/test_render.c: the sun's shadow map maths and the 3D pass's casters
 * mark, run headless
 *
 * The shadow pass itself needs a GPU, but WHERE a point lands on the shadow
 * map is pure arithmetic (depth3_shadow_matrix), and that is what decides
 * whether shadows sit under their casters: these tests check it. A point
 * and its shadow on the ground (the point moved along the sun's rays) must
 * land on the same texel; the map must hold the eye; nearer the sun must
 * be smaller depth; the map's middle must move in whole texels only (no
 * shimmer). Then depth3_end_casters in the collecting mode, and the tuned
 * shadow and air values reaching the scene (scene3d_fill). Then the surface
 * details: the material code a vertex carries (pattern, detail, strength in
 * one float), depth3_set_detail, the materials' details and the level's
 * faces wearing them. Last, the soft VEILS (shape_veil): thick in the
 * middle, gone at the rim, thinning away near the eye, all marked as veils.
 * ============================================================================= */

#include "test_common.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"
#include "game/depth3d/depth3d.h"
#include "game/level_draw.h"
#include "game/scene3d.h"
#include "game/shape3d.h"
#include "game/world.h"

static bool near_f(float a, float b, float eps)
{
    return SDL_fabsf(a - b) <= eps;
}

/* A world point through a 4 x 4 matrix stored column by column. */
static void transform(const float m[16], Vec3 p, float out[4])
{
    const float in[4] = { p.x, p.y, p.z, 1.0f };
    for (int row = 0; row < 4; row++) {
        out[row] = 0.0f;
        for (int col = 0; col < 4; col++) out[row] += m[col * 4 + row] * in[col];
    }
}

/* An outdoor scene with a low sun in the west, as the outpost's. */
static Depth3Scene sunny_scene(Vec3 eye, float yaw)
{
    Depth3Scene s;
    SDL_memset(&s, 0, sizeof s);
    s.eye = eye;
    s.yaw = yaw;
    s.pitch = 0.2f;
    s.sun_dir = vec3_normalise(vec3(-0.62f, 0.30f, 0.22f), vec3(0, 1, 0));
    s.shadow_map_size = 4096;
    s.shadow_range = 45.0f;
    s.shadow_far_range = 140.0f;
    s.shadow_depth = 150.0f;
    return s;
}

/* A point and its shadow on the ground land on the same spot of the map,
 * the one nearer the sun with the smaller depth; the eye is on the map. */
static void test_shadow_lines_up(void)
{
    const Depth3Scene s = sunny_scene(vec3(3.0f, 1.6f, -7.0f), 0.7f);
    float m[16];
    depth3_shadow_matrix(&s, 0, m);
    const Vec3 top = vec3(5.0f, 6.0f, -2.0f);
    const Vec3 ground = vec3_sub(top, vec3_scale(s.sun_dir, top.y / s.sun_dir.y));   /* along the rays to y = 0 */
    CHECK(near_f(ground.y, 0.0f, 1e-4f));
    float a[4], b[4], e[4];
    transform(m, top, a);
    transform(m, ground, b);
    transform(m, s.eye, e);
    CHECK(near_f(a[0], b[0], 1e-4f) && near_f(a[1], b[1], 1e-4f));
    CHECK(a[2] < b[2] && a[2] > 0.0f && b[2] < 1.0f);
    CHECK(near_f(a[3], 1.0f, 1e-6f));   /* orthographic: w stays 1 */
    CHECK(SDL_fabsf(e[0]) < 0.6f && SDL_fabsf(e[1]) < 0.6f && e[2] > 0.0f && e[2] < 1.0f);
    /* A point farther than the range is off the map. */
    float far[4];
    transform(m, vec3_add(s.eye, vec3(0.0f, 0.0f, 200.0f)), far);
    CHECK(SDL_fabsf(far[0]) > 1.0f || SDL_fabsf(far[1]) > 1.0f);
    /* The FAR cascade holds a point 100 m off, and lines a point up with its shadow too. */
    float mf[16], fa[4], fb[4];
    depth3_shadow_matrix(&s, 1, mf);
    transform(mf, vec3_add(s.eye, vec3(0.0f, 0.0f, 100.0f)), fa);
    CHECK(SDL_fabsf(fa[0]) < 1.0f && SDL_fabsf(fa[1]) < 1.0f && fa[2] > 0.0f && fa[2] < 1.0f);
    transform(mf, top, fa);
    transform(mf, ground, fb);
    CHECK(near_f(fa[0], fb[0], 1e-4f) && near_f(fa[1], fb[1], 1e-4f) && fa[2] < fb[2]);
}

/* As the eye moves a little, a fixed point moves on the map by whole
 * texels (or not at all): the map's middle is snapped, so edges hold still. */
static void test_shadow_snaps(void)
{
    const float texel_clip = 2.0f / 4096.0f;   /* one texel, in the map's -1..1 */
    const Vec3 p = vec3(10.0f, 2.0f, 4.0f);
    Depth3Scene s = sunny_scene(vec3(0.0f, 1.6f, 0.0f), 0.0f);
    float m[16], first[4];
    depth3_shadow_matrix(&s, 0, m);
    transform(m, p, first);
    for (int i = 1; i < 40; i++) {
        s.eye = vec3(0.0137f * (float)i, 1.6f, 0.0071f * (float)i);
        depth3_shadow_matrix(&s, 0, m);
        float now[4];
        transform(m, p, now);
        for (int k = 0; k < 2; k++) {
            const float texels = (now[k] - first[k]) / texel_clip;
            CHECK(near_f(texels, SDL_roundf(texels), 0.02f));
        }
    }
}

/* A sun straight overhead (no "up" across it) still gives a sound matrix. */
static void test_shadow_overhead_sun(void)
{
    Depth3Scene s = sunny_scene(vec3(0, 1.6f, 0), 0.0f);
    s.sun_dir = vec3(0, 1, 0);
    float m[16], a[4];
    depth3_shadow_matrix(&s, 0, m);
    transform(m, vec3(1.0f, 3.0f, 2.0f), a);
    for (int k = 0; k < 4; k++) CHECK(SDL_isnan(a[k]) == 0 && SDL_isinf(a[k]) == 0);
}

/* The casters mark: everything casts until depth3_end_casters; the mark
 * stays where it was set while more is drawn. */
static void test_casters_mark(void)
{
    static Depth3Vertex buffer[64];
    Depth3 d;
    depth3_begin_collect(&d, buffer, 64);
    CHECK(depth3_begin(&d, NULL));
    CHECK(d.cast_end >= d.capacity);
    const Vec3 tri[3] = { vec3(0, 0, 0), vec3(1, 0, 0), vec3(0, 1, 0) };
    depth3_polygon(&d, tri, 3, vec3(0, 0, 1), (Color){ 1, 1, 1, 1 }, 0.0f, DEPTH3_PATTERN_PLAIN);
    depth3_end_casters(&d);
    depth3_polygon(&d, tri, 3, vec3(0, 0, 1), (Color){ 1, 1, 1, 1 }, 0.0f, DEPTH3_PATTERN_PLAIN);
    CHECK(d.cast_end == 3 && d.count == 6);
    depth3_end(&d, NULL, NULL);   /* collecting: only ends the frame */
    depth3_end_casters(&d);       /* outside a frame: nothing */
    CHECK(d.cast_end == 3);
}

/* Screen-door see-through: polygons take the value set (clamped 0..1), it
 * stays until changed, and a new frame starts solid. */
static void test_see_through(void)
{
    static Depth3Vertex buffer[64];
    Depth3 d;
    depth3_begin_collect(&d, buffer, 64);
    CHECK(depth3_begin(&d, NULL));
    const Vec3 tri[3] = { vec3(0, 0, 0), vec3(1, 0, 0), vec3(0, 1, 0) };
    depth3_polygon(&d, tri, 3, vec3(0, 0, 1), (Color){ 1, 1, 1, 1 }, 0.0f, DEPTH3_PATTERN_PLAIN);
    depth3_set_see_through(&d, 0.4f);
    depth3_polygon(&d, tri, 3, vec3(0, 0, 1), (Color){ 1, 1, 1, 1 }, 0.0f, DEPTH3_PATTERN_PLAIN);
    depth3_set_see_through(&d, 7.0f);
    depth3_polygon(&d, tri, 3, vec3(0, 0, 1), (Color){ 1, 1, 1, 1 }, 0.0f, DEPTH3_PATTERN_PLAIN);
    CHECK(buffer[0].see_through == 0.0f && buffer[2].see_through == 0.0f);
    CHECK(near_f(buffer[3].see_through, 0.4f, 1e-6f) && near_f(buffer[5].see_through, 0.4f, 1e-6f));
    CHECK(buffer[6].see_through == 1.0f);
    depth3_end(&d, NULL, NULL);
    CHECK(depth3_begin(&d, NULL));
    CHECK(d.see_through == 0.0f);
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

/* A material code taken apart as depth3d.frag does. */
static void decode(float code, int *pattern, int *detail, float *strength)
{
    const int c = (int)(code + 0.5f);
    *pattern = c % DEPTH3_CODE_DETAIL;
    *detail = (c / DEPTH3_CODE_DETAIL) % DEPTH3_CODE_DETAIL;
    const int steps = c / DEPTH3_CODE_STRENGTH;   /* whole steps: the division drops the pattern and detail */
    *strength = (float)steps * DEPTH3_STRENGTH_MAX / (float)DEPTH3_STRENGTH_STEPS;
}

/* The code: just the pattern with no detail (as before details); the
 * pattern, detail and strength come back out of it; out-of-range values are
 * clamped; the largest code is a whole number a float holds exactly. */
static void test_material_code(void)
{
    CHECK(depth3_material_code(DEPTH3_PATTERN_SAND, 0, 1.0f) == (float)DEPTH3_PATTERN_SAND);
    int p = -1, k = -1;
    float s = -1.0f;
    decode(depth3_material_code(DEPTH3_PATTERN_HULL, 3, 0.8f), &p, &k, &s);
    CHECK(p == DEPTH3_PATTERN_HULL && k == 3 && near_f(s, 0.8f, DEPTH3_STRENGTH_MAX / (float)DEPTH3_STRENGTH_STEPS));
    decode(depth3_material_code(DEPTH3_PATTERN_GLASS, 99, 50.0f), &p, &k, &s);
    CHECK(p == DEPTH3_PATTERN_GLASS && k == DEPTH3_MAX_DETAILS && near_f(s, DEPTH3_STRENGTH_MAX, 1e-5f));
    decode(depth3_material_code(DEPTH3_PATTERN_PLAIN, 1, -3.0f), &p, &k, &s);
    CHECK(p == DEPTH3_PATTERN_PLAIN && k == 1 && s == 0.0f);
    const float most = depth3_material_code(DEPTH3_PATTERN_GLASS, DEPTH3_MAX_DETAILS, DEPTH3_STRENGTH_MAX);
    CHECK(most < 16777216.0f && most == SDL_floorf(most));   /* below 2^24: exact in a float */
    CHECK(DEPTH3_MAX_DETAILS < DEPTH3_CODE_DETAIL && (int)DEPTH3_PATTERN_GLASS < (int)DEPTH3_CODE_DETAIL);
}

/* depth3_set_detail: polygons take the detail set (clamped), it stays until
 * changed, and a new frame starts with none. */
static void test_detail_state(void)
{
    static Depth3Vertex buffer[64];
    Depth3 d;
    depth3_begin_collect(&d, buffer, 64);
    CHECK(depth3_begin(&d, NULL));
    const Vec3 tri[3] = { vec3(0, 0, 0), vec3(1, 0, 0), vec3(0, 1, 0) };
    depth3_polygon(&d, tri, 3, vec3(0, 0, 1), (Color){ 1, 1, 1, 1 }, 0.0f, DEPTH3_PATTERN_PANELS);
    depth3_set_detail(&d, 2, 1.0f);
    depth3_polygon(&d, tri, 3, vec3(0, 0, 1), (Color){ 1, 1, 1, 1 }, 0.0f, DEPTH3_PATTERN_PANELS);
    depth3_set_detail(&d, 40, 1.0f);
    depth3_polygon(&d, tri, 3, vec3(0, 0, 1), (Color){ 1, 1, 1, 1 }, 0.0f, DEPTH3_PATTERN_PANELS);
    CHECK(buffer[0].pattern == (float)DEPTH3_PATTERN_PANELS);
    CHECK(buffer[3].pattern == depth3_material_code(DEPTH3_PATTERN_PANELS, 2, 1.0f) && buffer[5].pattern == buffer[3].pattern);
    int p = -1, k = -1;
    float s = 0.0f;
    decode(buffer[6].pattern, &p, &k, &s);
    CHECK(p == DEPTH3_PATTERN_PANELS && k == DEPTH3_MAX_DETAILS);
    depth3_end(&d, NULL, NULL);
    CHECK(depth3_begin(&d, NULL));
    CHECK(d.detail == 0 && d.detail_strength == 0.0f);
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

/* A veil drawn into a fresh collecting buffer: how many vertices it made. */
static Uint32 draw_veil(Depth3 *d, Depth3Vertex *buffer, Uint32 capacity, Vec3 c, float radius, float see_through)
{
    depth3_begin_collect(d, buffer, capacity);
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
    test_shadow_lines_up();
    test_shadow_snaps();
    test_shadow_overhead_sun();
    test_casters_mark();
    test_see_through();
    test_scene_fill();
    test_material_code();
    test_detail_state();
    test_level_details();
    test_veil();
    return test_finish();
}
