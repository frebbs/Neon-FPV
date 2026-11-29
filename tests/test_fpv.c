/* =============================================================================
 * tests/test_fpv.c: Neon FPV's rules and geometry, run headless
 *
 * The World needs only an Input struct (filled in by hand) and a fixed dt,
 * so these tests play in milliseconds: no window, no GPU. The 3D pass is
 * checked through its collecting mode (depth3_begin_collect) and its pure
 * camera maths; brushes through their faces.
 * 'static World' everywhere: a World is big (the level's brushes), so it
 * lives in the program's static memory, not on the stack.
 * ============================================================================= */

#include "test_common.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"
#include "game/demo_bot.h"
#include "game/depth3d/depth3d.h"
#include "game/brush3d/brush3d.h"
#include "game/game_info.h"   /* fpv_gpu_shutdown */
#include "game/level_draw.h"
#include "states/state.h"   /* howto_*: the HOW TO PLAY pages */

static bool near_f(float a, float b, float eps)
{
    return SDL_fabsf(a - b) <= eps;
}

/* True if the vector font can draw every character of 's'. */
static bool drawable(const char *s)
{
    for (; s != NULL && *s != '\0'; s++) {
        if (SDL_strchr("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-+.:!<>/% ", *s) == NULL) return false;
    }
    return true;
}

/* ---- Brushes ---------------------------------------------------------------- */

/* A box's six faces: four corners each, and their areas add up to its surface. */
static void test_brush_box(void)
{
    Brush3 b;
    brush3_box(&b, vec3(0, 0, 0), vec3(2, 3, 4), 7);
    CHECK(b.plane_count == 6 && b.material == 7);
    Vec3 face[BRUSH3_MAX_FACE_POINTS];
    float area = 0.0f;
    for (int i = 0; i < b.plane_count; i++) {
        const int n = brush3_face(&b, i, face);
        CHECK(n == 4);
        area += brush3_polygon_area(face, n);
        /* Every corner lies on the box's surface (inside by at most a hair). */
        for (int k = 0; k < n; k++) CHECK(brush3_contains(&b, face[k], -0.001f));
        /* Counter-clockwise seen from outside: the corners' turn agrees with the normal. */
        const Vec3 turn = vec3_cross(vec3_sub(face[1], face[0]), vec3_sub(face[2], face[0]));
        CHECK(vec3_dot(turn, b.planes[i].normal) > 0.0f);
    }
    CHECK(near_f(area, 2.0f * (2 * 3 + 2 * 4 + 3 * 4), 0.01f));
    CHECK(brush3_contains(&b, vec3(1, 1, 1), 0.0f));
    CHECK(!brush3_contains(&b, vec3(3, 1, 1), 0.0f));
}

/* A cut corner: a ramp has five faces (the top is gone, the slope is new). */
static void test_brush_cut(void)
{
    Brush3 b;
    brush3_box(&b, vec3(0, 0, 0), vec3(4, 2, 1), 0);
    CHECK(brush3_cut(&b, vec3(4, 2, 0), vec3(-2, 4, 0)));   /* high at x = 4, down to 0 at x = 0 */
    Vec3 face[BRUSH3_MAX_FACE_POINTS];
    int faces = 0;
    for (int i = 0; i < b.plane_count; i++) faces += brush3_face(&b, i, face) >= 3;
    CHECK(faces == 5);
    CHECK(brush3_contains(&b, vec3(3.5f, 1.0f, 0.5f), 0.0f));    /* under the slope */
    CHECK(!brush3_contains(&b, vec3(0.5f, 1.5f, 0.5f), 0.0f));   /* above it */
    CHECK(!brush3_cut(&b, vec3(0, 0, 0), vec3(0, 0, 0)));        /* no normal: refused */
}

/* An octagonal column: 10 faces, its sides touching the circle. */
static void test_brush_prism(void)
{
    Brush3 b;
    brush3_prism(&b, vec3(5, 0, 5), 1.0f, 3.0f, 8, 0);
    Vec3 face[BRUSH3_MAX_FACE_POINTS];
    int faces = 0;
    for (int i = 0; i < b.plane_count; i++) faces += brush3_face(&b, i, face) >= 3;
    CHECK(faces == 10);
    CHECK(brush3_contains(&b, vec3(5.9f, 1, 5), 0.0f) && !brush3_contains(&b, vec3(6.1f, 1, 5), 0.0f));
    CHECK(brush3_face(&b, 2, face) == 4);
}

/* ---- The 3D pass ------------------------------------------------------------- */

/* The camera: yaw 0 looks north; a point ahead lands mid-screen, one to the
 * east to the right, one above it higher; depth falls with distance. */
static void test_projection(void)
{
    Depth3Scene s;
    SDL_memset(&s, 0, sizeof s);
    s.eye = vec3(0, 1, 0);
    s.fov_x = SDL_PI_F * 0.5f;
    s.near = 0.1f;
    Vec2 p;
    float d1 = 0.0f, d2 = 0.0f;
    CHECK(depth3_project(&s, vec3(0, 1, 10), &p, &d1));
    CHECK(near_f(p.x, (float)GAME_WIDTH * 0.5f, 0.5f) && near_f(p.y, (float)GAME_HEIGHT * 0.5f, 0.5f));
    CHECK(near_f(d1, 0.01f, 1e-5f));   /* near / distance */
    CHECK(depth3_project(&s, vec3(10, 1, 10), &p, NULL) && near_f(p.x, (float)GAME_WIDTH, 0.5f));   /* 45 degrees right: the edge */
    CHECK(depth3_project(&s, vec3(0, 3, 10), &p, &d2) && p.y < (float)GAME_HEIGHT * 0.5f && near_f(d1, d2, 1e-6f));
    CHECK(!depth3_project(&s, vec3(0, 1, -5), &p, NULL));   /* behind */
    /* A quarter turn right looks east; looking down puts a point ahead above the middle. */
    s.yaw = SDL_PI_F * 0.5f;
    CHECK(depth3_project(&s, vec3(10, 1, 0), &p, NULL) && near_f(p.x, (float)GAME_WIDTH * 0.5f, 0.5f));
    s.pitch = 0.3f;
    CHECK(depth3_project(&s, vec3(10, 1, 0), &p, NULL) && p.y < (float)GAME_HEIGHT * 0.5f);
}

/* The collecting Depth3: a polygon of n points is n - 2 triangles; a full
 * buffer refuses and counts. */
static void test_collect(void)
{
    static Depth3Vertex buffer[12];
    static Depth3 d;
    depth3_begin_collect(&d, buffer, 12);
    CHECK(depth3_begin(&d, NULL));
    const Vec3 hexagon[6] = { { 0, 0, 0 }, { 1, 0, 0 }, { 2, 1, 0 }, { 1, 2, 0 }, { 0, 2, 0 }, { -1, 1, 0 } };
    depth3_polygon(&d, hexagon, 6, vec3(0, 0, -1), (Color){ 1, 0, 0, 1 }, 0.5f, DEPTH3_PATTERN_PANELS);
    CHECK(d.count == 12 && d.dropped == 0);
    CHECK(buffer[0].r == 1.0f && buffer[0].emissive == 0.5f && buffer[0].pattern == (float)DEPTH3_PATTERN_PANELS);
    depth3_polygon(&d, hexagon, 3, vec3(0, 0, -1), (Color){ 1, 0, 0, 1 }, 0.0f, DEPTH3_PATTERN_PLAIN);
    CHECK(d.count == 12 && d.dropped == 3);
    depth3_end(&d, NULL, NULL);
    depth3_triangle(&d, &buffer[0], &buffer[1], &buffer[2]);   /* outside a frame: refused */
    CHECK(d.count == 12 && d.dropped == 6);
    /* Shutting down is safe on a collecting Depth3, on a zeroed one, and
     * through the engine's hook before any frame made GPU objects. */
    depth3_shutdown(&d);
    CHECK(d.vertices == NULL && !d.collecting);
    depth3_shutdown(&d);
    fpv_gpu_shutdown(NULL);
}

/* ---- The level ---------------------------------------------------------------- */

/* The hangar builds without running out of room, the spawn is in open air,
 * and the whole level and sky fit one frame of the 3D pass. */
static void test_hangar(void)
{
    static World w;
    start_game(&w, 1, DIFFICULTY_NORMAL);
    const Level *l = &w.level;
    CHECK(l->dropped == 0 && l->brush_count > 40 && l->light_count > 4);
    CHECK(l->light_count <= DEPTH3_MAX_LIGHTS);   /* all of them light it at once */
    CHECK(!level_point_solid(l, l->spawn, 0.0f));
    CHECK(level_point_solid(l, vec3(0, -1, 0), 0.0f));        /* the floor */
    CHECK(!level_point_solid(l, vec3(0, -0.5f, -12), 0.0f));  /* the pit is open above the lava */
    static Depth3Vertex buffer[DEPTH3_MAX_VERTICES];
    static Depth3 d;
    depth3_begin_collect(&d, buffer, DEPTH3_MAX_VERTICES);
    CHECK(depth3_begin(&d, NULL));
    level_draw_sky(&d, l->spawn);
    level_draw(&d, l);
    CHECK(d.dropped == 0 && d.count > 3 * 300 && d.count % 3 == 0);
    /* Every face's normal has length 1. */
    for (Uint32 i = 0; i < d.count; i += 97) {
        CHECK(near_f(buffer[i].nx * buffer[i].nx + buffer[i].ny * buffer[i].ny + buffer[i].nz * buffer[i].nz, 1.0f, 1e-3f));
    }
    Depth3Light lights[4];
    CHECK(level_pick_lights(l, l->spawn, lights, 4) == 4);
}

/* ---- The player ------------------------------------------------------------------ */

static void test_start(void)
{
    static World w;
    start_game(&w, 1, DIFFICULTY_NORMAL);
    CHECK(w.phase == PHASE_PLAYING && w.wave == 1 && w.score == 0 && w.lives == NORMAL_LIVES);
    CHECK(saw_event(&w, EVT_GAME_STARTED, -1) && saw_event(&w, EVT_WAVE_STARTED, -1));
    CHECK(world_hiscore_counts(&w));
    CHECK(w.player.pos.x == w.level.spawn.x && w.player.yaw == w.level.spawn_yaw);
}

/* Plays 'n' ticks with 'in' exactly as given (run_ticks of test_common.c
 * fills in the template's inputs of its own). */
static void ticks(World *w, const Input *in, int n)
{
    for (int t = 0; t < n; t++) world_update(w, in, GAME_TICK_DT);
}

/* With the NOCLIP cheat: forward at yaw 0 flies north; strafing right
 * flies east; JUMP rises. (Walking: tests/test_move.c.) */
static void test_fly(void)
{
    static World w;
    start_game(&w, 1, DIFFICULTY_NORMAL);
    world_cheat_set_noclip(&w, true);
    Input in;
    SDL_memset(&in, 0, sizeof in);
    const Vec3 start = w.player.pos;
    in.move_y = -1.0f;
    ticks(&w, &in, GAME_TICK_RATE);
    CHECK(w.player.pos.z > start.z + 1.0f && near_f(w.player.pos.x, start.x, 1e-3f));
    CHECK(vec3_length(w.player.vel) <= tune.fly_speed + 1e-3f);
    in.move_y = 0.0f;
    in.move_x = 1.0f;
    const Vec3 mid = w.player.pos;
    ticks(&w, &in, GAME_TICK_RATE);
    CHECK(w.player.pos.x > mid.x + 1.0f);
    in.move_x = 0.0f;
    in.down[ACTION_JUMP] = true;
    const float y = w.player.pos.y;
    ticks(&w, &in, GAME_TICK_RATE);
    CHECK(w.player.pos.y > y + 1.0f);
}

/* The mouse turns the view: right turns right (the yaw grows), down looks
 * down (the pitch grows), and the pitch stops at its limit. */
static void test_look(void)
{
    static World w;
    start_game(&w, 1, DIFFICULTY_NORMAL);
    Input in;
    SDL_memset(&in, 0, sizeof in);
    in.mouse_dx = 100.0f;
    world_update(&w, &in, GAME_TICK_DT);
    CHECK(near_f(w.player.yaw, 100.0f * tune.mouse_sensitivity, 1e-5f));
    in.mouse_dx = 0.0f;
    in.mouse_dy = 100000.0f;
    world_update(&w, &in, GAME_TICK_DT);
    CHECK(near_f(w.player.pitch, tune.pitch_limit, 1e-5f));
    /* Between ticks the view goes the short way round, even across the wrap at pi. */
    w.player.prev_yaw = SDL_PI_F - 0.1f;
    w.player.yaw = -SDL_PI_F + 0.1f;
    CHECK(near_f(SDL_fabsf(world_yaw(&w, 0.5f)), SDL_PI_F, 1e-4f));
}

/* The same seed and the same inputs play the same game; the bot flies. */
static void test_deterministic(void)
{
    static World a, b;
    GameSetup setup = { .mode = MODE_ENDLESS, .difficulty = DIFFICULTY_HARD, .seed = 4242 };
    world_start(&a, &setup);
    world_start(&b, &setup);
    Input ia, ib;
    SDL_memset(&ia, 0, sizeof ia);
    SDL_memset(&ib, 0, sizeof ib);
    for (int t = 0; t < GAME_TICK_RATE * 20; t++) {
        demo_bot_input(&a, &ia, (Uint64)t);
        demo_bot_input(&b, &ib, (Uint64)t);
        world_update(&a, &ia, GAME_TICK_DT);
        world_update(&b, &ib, GAME_TICK_DT);
    }
    CHECK(a.player.pos.x == b.player.pos.x && a.player.pos.z == b.player.pos.z && a.player.yaw == b.player.yaw);
    CHECK(vec3_length(vec3_sub(a.player.pos, a.level.spawn)) > 5.0f);   /* the bot did go somewhere */
}

/* Every word the game shows is drawable in the vector font. */
static void test_words(void)
{
    CHECK(howto_page_count() >= 1);
    for (int p = 0; p < howto_page_count(); p++) {
        CHECK(drawable(howto_title(p)) && howto_line_count(p) >= 1);
        for (int l = 0; l < howto_line_count(p); l++) CHECK(drawable(howto_name(p, l)) && drawable(howto_line(p, l)));
    }
    for (int m = 0; m < MODE_COUNT; m++) CHECK(drawable(game_mode_name((GameMode)m)) && drawable(game_mode_about((GameMode)m)));
    for (int s = 0; s < SHIP_COUNT; s++) {
        const ShipDef *d = ship_def((ShipType)s);
        CHECK(drawable(d->name) && drawable(d->about) && drawable(d->unlock_text));
    }
}

int main(void)
{
    printf("test_fpv\n");
    test_brush_box();
    test_brush_cut();
    test_brush_prism();
    test_projection();
    test_collect();
    test_hangar();
    test_start();
    test_fly();
    test_look();
    test_deterministic();
    test_words();
    return test_finish();
}
