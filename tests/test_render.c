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
 * shadow and air values reaching the scene (scene3d_fill).
 * ============================================================================= */

#include "test_common.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"
#include "game/depth3d/depth3d.h"
#include "game/scene3d.h"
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
    return test_finish();
}
