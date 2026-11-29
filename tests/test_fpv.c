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
#include "render3d/depth3d.h"
#include "physics/brush3d.h"
#include "game/game_info.h"   /* fpv_gpu_shutdown */
#include "game/level_draw.h"
#include "game/actor_draw.h"
#include "game/effects.h"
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
    static Level hangar;
    level_build_hangar(&hangar);
    const Level *l = &hangar;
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
    w.player.yaw = w.player.prev_yaw = 0.0f;   /* looking north, whichever way the level starts */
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
    w.player.yaw = w.player.prev_yaw = 0.0f;   /* looking north, whichever way the level starts */
    Input in;
    SDL_memset(&in, 0, sizeof in);
    in.mouse_dx = 100.0f;
    world_update(&w, &in, GAME_TICK_DT);
    CHECK(near_f(w.player.yaw, 100.0f * tune.mouse_sensitivity, 1e-5f));
    in.mouse_dx = 0.0f;
    in.mouse_dy = 100000.0f;
    world_update(&w, &in, GAME_TICK_DT);
    CHECK(near_f(w.player.pitch, tune.pitch_limit, 1e-5f));
    /* Turned by the keys or the stick (not the mouse), the view is blended
     * between ticks, the short way round, even across the wrap at pi. */
    in.mouse_dy = 0.0f;
    world_update(&w, &in, GAME_TICK_DT);
    CHECK(!w.mouse_turned);
    w.player.prev_yaw = SDL_PI_F - 0.1f;
    w.player.yaw = -SDL_PI_F + 0.1f;
    CHECK(near_f(SDL_fabsf(world_yaw(&w, 0.5f)), SDL_PI_F, 1e-4f));
}

/* Turned by the mouse, the view is drawn at the last tick's direction plus
 * the motion since (GAME_FRAME_INPUT), not blended: with no tick of lag.
 * The pitch drawn stops at its limit too; the next tick takes the motion in
 * and clears it, so the view does not jump; down, the mouse turns nothing. */
static void test_look_between_ticks(void)
{
    static World w;
    start_game(&w, 1, DIFFICULTY_NORMAL);
    w.player.yaw = w.player.prev_yaw = 0.0f;
    Input in;
    SDL_memset(&in, 0, sizeof in);
    in.mouse_dx = 40.0f;
    world_update(&w, &in, GAME_TICK_DT);
    CHECK(w.mouse_turned);
    const float yaw = w.player.yaw;
    in.mouse_dx_pending = 25.0f;
    in.mouse_dy_pending = 1.0e6f;
    fpv_frame_input(&w, &in);
    CHECK(near_f(world_yaw(&w, 0.1f), yaw + 25.0f * tune.mouse_sensitivity, 1e-5f));
    CHECK(near_f(world_yaw(&w, 0.9f), yaw + 25.0f * tune.mouse_sensitivity, 1e-5f));   /* not blended */
    CHECK(near_f(world_pitch(&w, 0.5f), tune.pitch_limit, 1e-5f));
    /* The tick uses the motion: the drawn view stays where it was. */
    in.mouse_dx = 25.0f;
    in.mouse_dy = 0.0f;
    world_update(&w, &in, GAME_TICK_DT);
    CHECK(w.look_dx == 0.0f && near_f(world_yaw(&w, 0.0f), yaw + 25.0f * tune.mouse_sensitivity, 1e-5f));
    w.dead = true;
    fpv_frame_input(&w, &in);
    CHECK(w.look_dx == 0.0f && w.look_dy == 0.0f);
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

/* ---- What is seen of the fight (stage 4) ---------------------------------------- */

/* Collects what 'draw' puts in the 3D pass for World 'w'. */
static Uint32 collect(void (*draw)(Depth3 *, const World *, float), const World *w, Depth3Vertex *buffer, Uint32 cap,
                      Uint32 *dropped)
{
    static Depth3 d;
    depth3_begin_collect(&d, buffer, cap);
    CHECK(depth3_begin(&d, NULL));
    draw(&d, w, 0.5f);
    *dropped = d.dropped;
    return d.count;
}

/* Every normal of the first 'count' vertices has length 1. */
static bool normals_ok(const Depth3Vertex *v, Uint32 count)
{
    for (Uint32 i = 0; i < count; i++) {
        if (!near_f(v[i].nx * v[i].nx + v[i].ny * v[i].ny + v[i].nz * v[i].nz, 1.0f, 1e-3f)) return false;
    }
    return true;
}

/* A World with nothing in it to draw but what a test puts there. */
static void empty_fight(World *w)
{
    start_game(w, 7, DIFFICULTY_NORMAL);
    SDL_memset(w->monsters, 0, sizeof w->monsters);
    pickups_clear(&w->pickups);
    SDL_memset(w->projectiles, 0, sizeof w->projectiles);
    /* No exit pads either (actors_draw draws them): only what a test places. */
    int kept = 0;
    for (int i = 0; i < w->level.thing_count; i++) {
        if (w->level.things[i].type != THING_EXIT) w->level.things[kept++] = w->level.things[i];
    }
    w->level.thing_count = kept;
    effects_clear(&w->effects);
    w->last_volley.count = 0;
}

/* The zombie draws as whole triangles in every state, standing, swinging,
 * staggering, falling and lying; it stays near its box until it falls. */
static void test_zombie_draws(void)
{
    static World w;
    static Depth3Vertex buffer[16384];
    empty_fight(&w);
    Monster *m = &w.monsters[0];
    const Vec3 feet = vec3_add(w.level.spawn, vec3(0, 0, 4));
    monster_spawn(m, MONSTER_ZOMBIE, feet, 1.0f);
    static const MonsterState STATES[] = { MONSTER_CHASE, MONSTER_ATTACK, MONSTER_PAIN, MONSTER_DYING, MONSTER_DEAD };
    for (int s = 0; s < 5; s++) {
        for (int k = 0; k < 4; k++) {
            m->state = STATES[s];
            m->state_time = 0.3f * (float)k;
            m->prev_walk = (float)k;
            m->walk = (float)k + 0.2f;
            m->hurt_flash = k == 1 ? 1.0f : 0.0f;
            Uint32 dropped = 0;
            const Uint32 n = collect(actors_draw, &w, buffer, 16384, &dropped);
            CHECK(n > 3 * 100 && n % 3 == 0 && dropped == 0 && normals_ok(buffer, n));
            float top = -1e9f;
            for (Uint32 i = 0; i < n; i++) {
                top = SDL_max(top, buffer[i].y - feet.y);
                /* Lying, with an arm flung over its head, it is longer than it stands tall. */
                CHECK(SDL_fabsf(buffer[i].x - feet.x) < 2.6f && SDL_fabsf(buffer[i].z - feet.z) < 2.6f);
            }
            if (STATES[s] == MONSTER_CHASE) CHECK(top > 1.5f && top < 1.95f);   /* about the height of its box */
            if (STATES[s] == MONSTER_DEAD) CHECK(top < 0.7f);                  /* lying down */
        }
    }
    m->active = false;   /* a freed place draws nothing */
    Uint32 dropped = 0;
    CHECK(collect(actors_draw, &w, buffer, 16384, &dropped) == 0);
}

/* The gun in view draws, near the eye (inside the player's box); its flash
 * adds triangles and a light, also in a scene whose lights are full. */
static void test_viewmodel_draws(void)
{
    static World w;
    static Depth3Vertex buffer[8192];
    empty_fight(&w);
    Uint32 dropped = 0;
    const Uint32 n = collect(viewmodel_draw, &w, buffer, 8192, &dropped);
    CHECK(n > 3 * 50 && n % 3 == 0 && dropped == 0 && normals_ok(buffer, n));
    const Vec3 eye = world_eye(&w, 0.5f);
    for (Uint32 i = 0; i < n; i++) CHECK(vec3_length(vec3_sub(vec3(buffer[i].x, buffer[i].y, buffer[i].z), eye)) < 0.4f);
    Depth3Scene scene;
    SDL_memset(&scene, 0, sizeof scene);
    actors_add_lights(&scene, &w);
    CHECK(scene.light_count == 0);   /* no flash, no light */
    w.gun.flash = tune.shotgun_flash_time;
    w.gun.kick = w.gun.prev_kick = 1.0f;
    CHECK(collect(viewmodel_draw, &w, buffer, 8192, &dropped) > n);
    actors_add_lights(&scene, &w);
    CHECK(scene.light_count == 1 && scene.lights[0].radius == tune.muzzle_light_radius);
    scene.light_count = DEPTH3_MAX_LIGHTS;
    for (int i = 0; i < DEPTH3_MAX_LIGHTS; i++) scene.lights[i] = (Depth3Light){ vec3(0, 0, 0), 20.0f, { 1, 1, 1, 1 } };
    scene.lights[5].radius = 1.0f;   /* the weakest: the flash takes its place */
    actors_add_lights(&scene, &w);
    CHECK(scene.light_count == DEPTH3_MAX_LIGHTS && scene.lights[5].radius == tune.muzzle_light_radius);
}

/* A pickup draws while it is there to take and not while it is away. */
static void test_pickup_draws(void)
{
    static World w;
    static Depth3Vertex buffer[4096];
    empty_fight(&w);
    for (int t = 0; t < PICKUP_TYPE_COUNT; t++) {
        pickups_clear(&w.pickups);
        pickup_place(&w.pickups, (PickupType)t, w.level.spawn);
        Uint32 dropped = 0;
        const Uint32 n = collect(actors_draw, &w, buffer, 4096, &dropped);
        CHECK(n > 3 * 20 && dropped == 0 && normals_ok(buffer, n));
        w.pickups.items[0].wait = 5.0f;   /* taken */
        CHECK(collect(actors_draw, &w, buffer, 4096, &dropped) == 0);
    }
}

/* Effects: a burst fills the ring, they fall, they fade out; a full ring
 * reuses its oldest; each draws, and tracers show only just after a shot. */
static void test_effects(void)
{
    static World w;
    static Depth3Vertex buffer[16384];
    empty_fight(&w);
    Effects *e = &w.effects;
    Rng rng;
    rng_seed(&rng, 99, 1);
    for (int k = 0; k < EFFECT_KIND_COUNT; k++) effects_burst(e, (EffectKind)k, w.level.spawn, vec3(0, 1, 0), 5, &rng);
    int active = 0;
    for (int i = 0; i < EFFECT_MAX; i++) active += e->items[i].active ? 1 : 0;
    CHECK(active == 5 * EFFECT_KIND_COUNT && e->next == 5 * EFFECT_KIND_COUNT);
    CHECK(e->items[0].vel.y > 0.0f && e->items[0].life > 0.0f);   /* thrown out along the normal */
    Uint32 dropped = 0;
    CHECK(collect(actors_draw, &w, buffer, 16384, &dropped) > 0 && dropped == 0);
    const float vy = e->items[0].vel.y;
    effects_tick(e, 0.05f);
    CHECK(e->items[0].vel.y < vy && e->items[0].age > 0.0f);   /* a spark falls */
    for (int t = 0; t < GAME_TICK_RATE * 12; t++) effects_tick(e, GAME_TICK_DT);
    active = 0;
    for (int i = 0; i < EFFECT_MAX; i++) active += e->items[i].active ? 1 : 0;
    CHECK(active == 0);
    CHECK(collect(actors_draw, &w, buffer, 16384, &dropped) == 0);
    effects_clear(e);
    effects_burst(e, EFFECT_PUFF, w.level.spawn, vec3(0, 0, 0), EFFECT_MAX + 3, &rng);   /* no normal: up */
    CHECK(e->next == 3 && e->items[2].active);
    /* Tracers: drawn just after a shot, gone once tune.tracer_time has passed. */
    effects_clear(e);
    w.gun.shots = 1;
    w.last_volley.count = 2;
    w.last_volley.pellets[0].end = vec3_add(w.level.spawn, vec3(0, 1, 10));
    w.last_volley.pellets[1].end = vec3_add(w.level.spawn, vec3(1, 1, 10));
    w.volley_age = 0.0f;
    CHECK(collect(actors_draw, &w, buffer, 16384, &dropped) == 2 * 6);
    w.volley_age = tune.tracer_time + 0.01f;
    CHECK(collect(actors_draw, &w, buffer, 16384, &dropped) == 0);
}

/* The words of the stage 4 HUD are drawable in the vector font. */
static void test_hud_words(void)
{
    CHECK(drawable("STAGE 4: SHOTGUN AND ZOMBIE") && drawable("YOU DIED") && drawable("HEALTH 100") &&
          drawable("ARMOUR 200"));
    CHECK(drawable("MOUSE LOOK   WASD MOVE   LEFT CLICK FIRE   SPACE JUMP   CTRL CROUCH   ESC MENU"));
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
    test_look_between_ticks();
    test_deterministic();
    test_words();
    test_zombie_draws();
    test_viewmodel_draws();
    test_pickup_draws();
    test_effects();
    test_hud_words();
    return test_finish();
}
