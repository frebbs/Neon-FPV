/* =============================================================================
 * tests/test_move.c: collision and Quake movement (stage 3), run headless
 *
 * Traces of a box through brushes (game/brush3d/brush3d.h, level_trace),
 * then the player's movement (game/pmove.h) in small levels built here and
 * in the hangar: standing, running, friction, walls, jumps, stairs, the
 * ramp, crouching under a low roof, strafe-jumping, lava, falling out, the
 * NOCLIP cheat and the bot's walk.
 * A Level is big (its brushes): 'static', in the program's memory, not on
 * the stack.
 * ============================================================================= */

#include "test_common.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"
#include "game/demo_bot.h"
#include "game/pmove.h"

static bool near_f(float a, float b, float eps)
{
    return SDL_fabsf(a - b) <= eps;
}

static const Vec3 HALF = { 0.4f, 0.9f, 0.4f };

/* ---- Traces ------------------------------------------------------------------- */

/* Straight into a wall: stopped a hair short of it, its normal facing back. */
static void test_trace_wall(void)
{
    Brush3 b;
    brush3_box(&b, vec3(5, 0, -5), vec3(6, 3, 5), 0);
    Trace3 t;
    brush3_trace_begin(&t);
    brush3_trace_clip(&t, &b, 7, vec3(0, 1, 0), vec3(10, 1, 0), HALF);
    brush3_trace_finish(&t, vec3(0, 1, 0), vec3(10, 1, 0));
    CHECK(t.hit == 7 && !t.start_solid);
    CHECK(near_f(t.end.x, 4.6f - BRUSH3_TRACE_EPSILON, 1e-3f) && t.end.x < 4.6f);
    CHECK(near_f(t.normal.x, -1.0f, 1e-6f));
    /* Along it, a hair away: nothing touched. */
    brush3_trace_begin(&t);
    brush3_trace_clip(&t, &b, 7, t.end, vec3_add(t.end, vec3(0, 0, 4)), HALF);
    CHECK(t.fraction == 1.0f && t.hit == -1);
    /* Away from it: nothing. Past its end: nothing. */
    brush3_trace_begin(&t);
    brush3_trace_clip(&t, &b, 7, vec3(0, 1, 0), vec3(-10, 1, 0), HALF);
    CHECK(t.fraction == 1.0f);
    brush3_trace_begin(&t);
    brush3_trace_clip(&t, &b, 7, vec3(0, 1, 6), vec3(10, 1, 6), HALF);
    CHECK(t.fraction == 1.0f);
    /* Inside it: start_solid; moving out it is free, staying it is all_solid. */
    brush3_trace_begin(&t);
    brush3_trace_clip(&t, &b, 7, vec3(5.5f, 1, 0), vec3(9, 1, 0), HALF);
    CHECK(t.start_solid && !t.all_solid && t.fraction == 1.0f);
    brush3_trace_begin(&t);
    brush3_trace_clip(&t, &b, 7, vec3(5.5f, 1, 0), vec3(5.5f, 1, 0.1f), HALF);
    CHECK(t.all_solid && t.fraction == 0.0f);
}

/* Down onto a ramp: the slanted normal; onto a corner: the bevel stops it
 * where the box's corner meets the brush's, not further out. */
static void test_trace_ramp(void)
{
    Brush3 b;
    brush3_box(&b, vec3(0, 0, 0), vec3(4, 2, 4), 0);
    CHECK(brush3_cut(&b, vec3(4, 2, 0), vec3(-2, 4, 0)));   /* up towards +x */
    Trace3 t;
    brush3_trace_begin(&t);
    brush3_trace_clip(&t, &b, 0, vec3(2, 5, 2), vec3(2, -1, 2), HALF);
    brush3_trace_finish(&t, vec3(2, 5, 2), vec3(2, -1, 2));
    CHECK(t.hit == 0 && t.normal.y > 0.8f && t.normal.y < 0.95f && t.normal.x < 0.0f);
    /* The slope (y = x / 2) rises to +x: the box's bottom rests on it at its high edge, x = 2.4. */
    CHECK(near_f(t.end.y - HALF.y, 1.2f, 0.02f));
    /* A box sliding past the top corner at x = 4 meets the bevel x = 4 + half, not the slope's grown plane. */
    brush3_trace_begin(&t);
    brush3_trace_clip(&t, &b, 0, vec3(9, 1.0f, 2), vec3(3, 1.0f, 2), HALF);
    brush3_trace_finish(&t, vec3(9, 1.0f, 2), vec3(3, 1.0f, 2));
    CHECK(near_f(t.end.x, 4.4f, 0.01f) && near_f(t.normal.x, 1.0f, 1e-6f));
    /* A cut or an odd prism fits its bounds to its corners (they are the bevels). */
    CHECK(near_f(b.maxs.y, 2.0f, 1e-4f));
    Brush3 rock;
    brush3_prism(&rock, vec3(0, 0, 0), 3.0f, 3.2f, 7, 0);
    const float corner = 3.0f / SDL_cosf(SDL_PI_F / 7.0f);   /* a side faces +z: a corner points to -z */
    CHECK(rock.maxs.x < corner - 0.01f && near_f(rock.maxs.z, 3.0f, 1e-3f) && near_f(rock.mins.z, -corner, 1e-3f));
    CHECK(brush3_cut(&rock, vec3(0, 2.0f, 0), vec3(0, 1, 0)) && near_f(rock.maxs.y, 2.0f, 1e-4f));
}

/* A level's trace finds the nearest of several brushes, and its box test. */
static void test_level_trace(void)
{
    static Level l;
    level_clear(&l);
    level_box(&l, vec3(10, 0, -1), vec3(11, 3, 1), MAT_WALL);
    level_box(&l, vec3(5, 0, -1), vec3(6, 3, 1), MAT_CRATE);
    level_box(&l, vec3(-50, -1, -50), vec3(50, 0, 50), MAT_FLOOR);
    Trace3 t;
    level_trace(&l, vec3(0, 1, 0), vec3(20, 1, 0), HALF, &t);
    CHECK(t.hit == 1 && near_f(t.end.x, 4.6f, 0.01f));
    CHECK(level_box_fits(&l, vec3(0, 0.91f, 0), HALF) && !level_box_fits(&l, vec3(0, 0.85f, 0), HALF));
    CHECK(!level_box_touches_lava(&l, vec3(0, 1, 0), HALF, 0.1f));
}

/* ---- Moving ------------------------------------------------------------------- */

/* A flat floor 100 m square (top at y = 0), and what each test adds. */
static void flat_level(Level *l)
{
    level_clear(l);
    level_box(l, vec3(-50, -1, -50), vec3(50, 0, 50), MAT_FLOOR);
}

/* A game started in the hangar (level_build_hangar) rather than the level
 * a game is played in: these tests walk the hangar's stairs, ramp and pit. */
static void start_in_hangar(World *w, Uint64 seed)
{
    start_game(w, seed, DIFFICULTY_NORMAL);
    level_build_hangar(&w->level);
    pmove_spawn(&w->player, w->level.spawn, w->level.spawn_yaw);
    campaign_populate(w);   /* the hangar places no monsters: the campaign's are cleared away */
}

static void step(Player *p, const Level *l, const MoveCmd *cmd, int ticks)
{
    for (int i = 0; i < ticks; i++) {
        p->prev_pos = p->pos;
        p->prev_eye = p->eye;
        pmove_tick(p, l, cmd, GAME_TICK_DT);
    }
}

/* At rest on the floor: it settles, stays, and is on the ground. */
static void test_stand(void)
{
    static Level l;
    flat_level(&l);
    Player p;
    SDL_memset(&p, 0, sizeof p);
    pmove_spawn(&p, vec3(0, 0.5f, 0), 0.0f);
    const MoveCmd none = { 0 };
    step(&p, &l, &none, GAME_TICK_RATE * 2);
    CHECK(p.on_ground && p.ground_material == MAT_FLOOR);
    CHECK(p.pos.y >= 0.0f && p.pos.y < 0.01f);
    CHECK(vec3_length(p.vel) < 0.01f && near_f(p.eye, tune.eye_height, 1e-4f));
}

/* Running: up to the running speed, no faster, north at yaw 0; friction
 * stops it soon after the keys let go. */
static void test_run(void)
{
    static Level l;
    flat_level(&l);
    Player p;
    SDL_memset(&p, 0, sizeof p);
    pmove_spawn(&p, vec3(0, 0.01f, -40), 0.0f);
    const MoveCmd ahead = { .forward = 1.0f };
    step(&p, &l, &ahead, GAME_TICK_RATE * 2);
    CHECK(near_f(pmove_ground_speed(&p), tune.move_speed, 0.05f) && p.pos.z > -25.0f && near_f(p.pos.x, 0.0f, 1e-3f));
    const MoveCmd diagonal = { .forward = 1.0f, .side = 1.0f };
    step(&p, &l, &diagonal, GAME_TICK_RATE);
    CHECK(pmove_ground_speed(&p) <= tune.move_speed + 0.01f);   /* diagonals are not faster */
    const MoveCmd none = { 0 };
    step(&p, &l, &none, GAME_TICK_RATE);
    CHECK(pmove_ground_speed(&p) < 0.01f && p.on_ground);
}

/* Into a wall: stopped at it. At an angle: it slides along, slower. */
static void test_walls(void)
{
    static Level l;
    flat_level(&l);
    level_box(&l, vec3(-50, 0, 10), vec3(50, 4, 11), MAT_WALL);
    Player p;
    SDL_memset(&p, 0, sizeof p);
    pmove_spawn(&p, vec3(0, 0.01f, 0), 0.0f);
    const MoveCmd ahead = { .forward = 1.0f };
    step(&p, &l, &ahead, GAME_TICK_RATE * 3);
    CHECK(p.pos.z < 10.0f - tune.player_half_width && p.pos.z > 10.0f - tune.player_half_width - 0.02f);
    CHECK(p.on_ground && near_f(p.pos.x, 0.0f, 1e-3f));
    p.yaw = SDL_PI_F * 0.25f;   /* north-east: along the wall to the east */
    const float x = p.pos.x;
    step(&p, &l, &ahead, GAME_TICK_RATE);
    CHECK(p.pos.x > x + 3.0f && p.pos.z < 10.0f - tune.player_half_width);
}

/* A jump rises speed^2 / 2 gravity and lands again; a held key jumps again
 * only when held jumps repeat. */
static void test_jump(void)
{
    static Level l;
    flat_level(&l);
    Player p;
    SDL_memset(&p, 0, sizeof p);
    pmove_spawn(&p, vec3(0, 0.01f, 0), 0.0f);
    const MoveCmd none = { 0 }, jump = { .jump = true };
    step(&p, &l, &none, 10);
    step(&p, &l, &jump, 1);
    CHECK(!p.on_ground && p.vel.y > 0.0f);
    float top = 0.0f;
    for (int i = 0; i < GAME_TICK_RATE && !p.on_ground; i++) {
        step(&p, &l, &none, 1);
        top = SDL_max(top, p.pos.y);
    }
    const float want = tune.jump_speed * tune.jump_speed / (2.0f * tune.gravity);
    CHECK(near_f(top, want, want * 0.05f) && p.on_ground);
    const int repeats = tune.jump_hold_repeats;
    tune.jump_hold_repeats = 0;
    step(&p, &l, &jump, 1);   /* a new press: up */
    step(&p, &l, &jump, GAME_TICK_RATE * 2);
    CHECK(p.on_ground);       /* held through the landing: stays down */
    tune.jump_hold_repeats = 1;
    step(&p, &l, &jump, GAME_TICK_RATE / 2);
    CHECK(!p.on_ground || p.vel.y > 0.0f || p.pos.y > 0.05f);
    tune.jump_hold_repeats = repeats;
}

/* The hangar's stairs climb to the gallery, its ramp to the deck; a crate
 * is too tall to walk onto. */
static void test_stairs_and_ramp(void)
{
    static World w;
    start_in_hangar(&w, 1);
    Player *p = &w.player;
    const MoveCmd ahead = { .forward = 1.0f };
    pmove_spawn(p, vec3(16.5f, 0.01f, -15.5f), 0.0f);
    step(p, &w.level, &ahead, GAME_TICK_RATE * 2);
    CHECK(near_f(p->pos.y, 4.0f, 0.02f) && p->on_ground && p->pos.z > -8.0f);
    CHECK(p->eye <= tune.eye_height + 1e-4f);   /* the eye eases after the steps */
    pmove_spawn(p, vec3(-17.5f, 0.01f, -6.0f), 0.0f);
    step(p, &w.level, &ahead, GAME_TICK_RATE / 2);
    bool grounded = true;   /* up the ramp and over its crest without leaving the ground */
    for (int i = 0; i < GAME_TICK_RATE * 3 / 2; i++) {
        step(p, &w.level, &ahead, 1);
        grounded = grounded && p->on_ground;
    }
    CHECK(grounded);
    CHECK(near_f(p->pos.y, 2.5f, 0.02f) && p->on_ground && p->pos.z > 8.0f);
    pmove_spawn(p, vec3(4.0f, 0.01f, 6.0f), 0.0f);   /* the crate x 3..5, z 9..11, 1.6 high */
    step(p, &w.level, &ahead, GAME_TICK_RATE * 2);
    CHECK(p->pos.y < 0.01f && p->pos.z < 9.0f - tune.player_half_width + 0.01f);
}

/* Crouched under a low roof: it stays crouched until there is room. */
static void test_crouch(void)
{
    static Level l;
    flat_level(&l);
    level_box(&l, vec3(-5, 1.5f, 5), vec3(5, 2.5f, 10), MAT_TRIM);   /* a roof 1.5 m up */
    Player p;
    SDL_memset(&p, 0, sizeof p);
    pmove_spawn(&p, vec3(0, 0.01f, 0), 0.0f);
    const MoveCmd ahead = { .forward = 1.0f }, low = { .forward = 1.0f, .crouch = true }, none = { 0 };
    step(&p, &l, &ahead, GAME_TICK_RATE);
    CHECK(p.pos.z < 5.0f);                         /* standing: blocked by the roof's edge */
    step(&p, &l, &low, GAME_TICK_RATE);
    CHECK(p.crouched && p.pos.z > 5.5f && near_f(p.eye, tune.crouch_eye_height, 1e-3f));
    CHECK(pmove_ground_speed(&p) <= tune.crouch_speed + 0.01f);
    step(&p, &l, &none, 5);
    CHECK(p.crouched);                             /* no room to stand */
    step(&p, &l, &ahead, GAME_TICK_RATE * 3);
    CHECK(!p.crouched && p.pos.z > 10.0f);         /* out, and up */
    /* Crouching, the eye stays inside the shorter box from the first tick. */
    step(&p, &l, &low, 1);
    CHECK(p.crouched && p.eye < tune.crouch_height);
}

/* Strafe-jumping: hopping with the strafe key held and the view turned so
 * the wanted way leads the velocity by the right angle gains speed far
 * past running; hopping straight ahead does not. */
static void test_strafe_jump(void)
{
    static Level l;
    flat_level(&l);
    Player p;
    SDL_memset(&p, 0, sizeof p);
    pmove_spawn(&p, vec3(-20, 0.01f, -45), 0.0f);
    const MoveCmd run = { .forward = 1.0f }, hop = { .forward = 1.0f, .jump = true };
    step(&p, &l, &run, GAME_TICK_RATE);   /* a jump's tick is an air move: hops start from a run */
    step(&p, &l, &hop, GAME_TICK_RATE * 2);
    CHECK(pmove_ground_speed(&p) < tune.move_speed + 0.3f && pmove_ground_speed(&p) > tune.move_speed * 0.8f);
    const MoveCmd strafe = { .side = 1.0f, .jump = true };
    for (int i = 0; i < GAME_TICK_RATE * 3; i++) {
        /* The best angle between the velocity and the wanted way: the
         * velocity's share along the wanted way at cap - push (the whole
         * push is added), or at 0 when the push is bigger than the cap. */
        const float speed = pmove_ground_speed(&p);
        const float push = tune.air_accelerate * tune.move_speed * GAME_TICK_DT;
        const float share = SDL_clamp(SDL_max(tune.air_speed_cap - push, 0.0f) / SDL_max(speed, 0.001f), -1.0f, 1.0f);
        const float heading = SDL_atan2f(p.vel.x, p.vel.z);
        p.yaw = heading + SDL_acosf(share) - SDL_PI_F * 0.5f;   /* the strafe key goes 90 degrees right of the yaw */
        step(&p, &l, &strafe, 1);
        if (SDL_fabsf(p.pos.x) > 45.0f || SDL_fabsf(p.pos.z) > 45.0f) break;
    }
    CHECK(pmove_ground_speed(&p) > tune.move_speed * 1.3f);
}

/* Into the lava pit: touching lava. Fallen out of the level: back at the start. */
static void test_lava_and_falling(void)
{
    static World w;
    start_in_hangar(&w, 1);
    Input in;
    SDL_memset(&in, 0, sizeof in);
    pmove_spawn(&w.player, vec3(-3.0f, 0.5f, -12.0f), 0.0f);
    for (int i = 0; i < GAME_TICK_RATE; i++) world_update(&w, &in, GAME_TICK_DT);
    CHECK(w.player.in_lava && w.player.on_ground && near_f(w.player.pos.y, -1.2f, 0.02f));
    w.player.pos = vec3(0, -100, 0);
    world_update(&w, &in, GAME_TICK_DT);
    CHECK(w.player.pos.z == w.level.spawn.z && !w.player.in_lava);
}

/* NOCLIP flies through the south wall, and marks the run. */
static void test_noclip(void)
{
    static World w;
    start_in_hangar(&w, 1);
    world_cheat_set_noclip(&w, true);
    CHECK(w.cheated && w.player.noclip && !world_hiscore_counts(&w));
    Input in;
    SDL_memset(&in, 0, sizeof in);
    in.move_y = 1.0f;   /* backward: south, through the wall at z = -24 */
    for (int i = 0; i < GAME_TICK_RATE * 2; i++) world_update(&w, &in, GAME_TICK_DT);
    CHECK(w.player.pos.z < -26.0f);
    world_cheat_set_noclip(&w, false);
    CHECK(!w.player.noclip && w.cheated);
    /* Off inside a wall: it flies on until clear, then walks. */
    world_cheat_set_noclip(&w, true);
    w.player.pos = vec3(0, 1, -24.5f);   /* inside the south wall */
    world_cheat_set_noclip(&w, false);
    CHECK(w.player.noclip && w.player.noclip_ending);
    in.move_y = -1.0f;   /* forward: north, out of it */
    for (int i = 0; i < GAME_TICK_RATE; i++) world_update(&w, &in, GAME_TICK_DT);
    CHECK(!w.player.noclip && !w.player.noclip_ending && w.player.pos.z > -24.0f);
}

/* The bot walks its tour: up the stairs to the gallery and up the ramp to the deck. */
static void test_bot_walks(void)
{
    static World w;
    start_in_hangar(&w, 7);
    w.zombie_clock = 1e9f;   /* no zombie rises: the bot walks its tour, with nothing to fight */
    Input in;
    SDL_memset(&in, 0, sizeof in);
    bool gallery = false, deck = false, crossed = false;
    float lowest_on_gallery_leg = 10.0f;   /* between 14 s and 21 s it walks the gallery and back */
    for (int t = 0; t < GAME_TICK_RATE * 50; t++) {
        demo_bot_input(&w, &in, (Uint64)t);
        world_update(&w, &in, GAME_TICK_DT);
        const Vec3 p = w.player.pos;
        gallery = gallery || (p.y > 3.9f && p.x > 13.0f && p.z > 0.0f);
        deck = deck || (p.y > 2.4f && p.x < -12.0f && p.z > 8.0f);
        crossed = crossed || (p.z > -8.0f && p.z < -7.0f && p.y > -0.1f && SDL_fabsf(p.x) < 1.0f);
        CHECK(!w.player.in_lava);
        if (t > GAME_TICK_RATE * 14 && t < GAME_TICK_RATE * 21) lowest_on_gallery_leg = SDL_min(lowest_on_gallery_leg, p.y);
    }
    CHECK(gallery && deck && crossed);
    CHECK(lowest_on_gallery_leg > 3.9f);   /* it stayed up there */
}

int main(void)
{
    printf("test_move\n");
    test_trace_wall();
    test_trace_ramp();
    test_level_trace();
    test_stand();
    test_run();
    test_walls();
    test_jump();
    test_stairs_and_ramp();
    test_crouch();
    test_strafe_jump();
    test_lava_and_falling();
    test_noclip();
    test_bot_walks();
    return test_finish();
}
