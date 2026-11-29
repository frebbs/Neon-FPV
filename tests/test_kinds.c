/* =============================================================================
 * tests/test_kinds.c: the four monster kinds and their shots, run headless
 *
 * Each kind is put in a closed room built here, with a player standing
 * still, and the fight is run tick by tick the way game/combat.c runs it
 * (the monster's tick, the shots it fires launched into a pool, each shot
 * ticked against the brushes and the player's box): the stalker leaps and
 * its claws hurt; the spitter's acid arcs onto a standing player, and a
 * spitter too near backs off; the brute charges and throws the player, and
 * a charge into a wall stuns it; the drone rises into the air, keeps its
 * range and hits with bolts, and falls when it dies. Then the shots on
 * their own (a bolt stops on a wall, acid on the floor, a dead player is
 * passed through), the boxes of the kinds, a mixed fight run twice from
 * the same seed giving the same fight, and the kinds in a whole World
 * (game/combat.c launching the shots and sending out their events).
 * A Level and a Nav3d are big: 'static', in the program's memory, not on the
 * stack.
 * ============================================================================= */

#include "test_common.h"

#include <SDL3/SDL.h>
#include "core/config.h"
#include "core/tuning.h"
#include "game/monster.h"
#include "game/nav_world.h"
#include "game/projectile.h"

static Level g_level;
static Nav3d g_nav;
static Projectile g_shots[PROJECTILE_MAX];

/* A closed room 2 * half metres square, the floor's top at y = 0, walls 6 m tall. */
static void build_room(Level *l, float half)
{
    level_clear(l);
    level_box(l, vec3(-half - 1, -1, -half - 1), vec3(half + 1, 0, half + 1), MAT_FLOOR);
    level_box(l, vec3(-half - 1, 0, -half - 1), vec3(-half, 6, half + 1), MAT_WALL);
    level_box(l, vec3(half, 0, -half - 1), vec3(half + 1, 6, half + 1), MAT_WALL);
    level_box(l, vec3(-half, 0, -half - 1), vec3(half, 6, -half), MAT_WALL);
    level_box(l, vec3(-half, 0, half), vec3(half, 6, half + 1), MAT_WALL);
}

/* What a fight did. */
typedef struct Fight {
    int   damage;        /* to the player, all told */
    int   blow_damage;   /* of which from blows, leaps and charges (not shots) */
    int   leaps, charges, shots;
    int   shot_hits;     /* shots that struck the player */
    int   leap_hits;     /* damage dealt while leaping */
    int   charge_hits;   /* damage dealt by a charge (with a push) */
    Vec3  first_hit;     /* where the first shot that struck stopped */
    bool  any_hit;
    float lowest;        /* the lowest the first monster's feet were, after the first 3 s */
    float nearest, furthest;   /* its flat distance to the player then */
} Fight;

static float flat(Vec3 a, Vec3 b)
{
    return SDL_sqrtf((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z));
}

/* Runs 'count' monsters against a player standing at 'player' for 'seconds'. */
static Fight fight(Monster *ms, int count, Nav3d *nav, Vec3 player, float seconds, Uint64 seed)
{
    Rng rng;
    rng_seed(&rng, seed, 1u);
    SDL_memset(g_shots, 0, sizeof g_shots);
    Fight f = { .lowest = 1e9f, .nearest = 1e9f };
    const Vec3 centre = pmove_centre(player, false), half = pmove_half(false);
    const int ticks = (int)(seconds * (float)GAME_TICK_RATE);
    for (int t = 0; t < ticks; t++) {
        for (int i = 0; i < count; i++) {
            MonsterTick out;
            monster_tick(&ms[i], &g_level, nav, player, true, &rng, GAME_TICK_DT, &out);
            f.leaps += out.leapt ? 1 : 0;
            f.charges += out.charged ? 1 : 0;
            if (out.damage > 0) {
                f.damage += out.damage;
                f.blow_damage += out.damage;
                if (ms[i].state == MONSTER_LEAP) f.leap_hits += out.damage;
                if (vec3_length(out.push) > 0.0f) f.charge_hits += out.damage;
            }
            if (out.fired && projectile_launch(g_shots, PROJECTILE_MAX, (ProjectileKind)out.shot_kind, out.shot_from,
                                               out.shot_vel)) {
                f.shots++;
            }
        }
        for (int i = 0; i < PROJECTILE_MAX; i++) {
            if (!g_shots[i].active) continue;
            ProjectileHit hit;
            projectile_tick(&g_shots[i], &g_level, centre, half, true, GAME_TICK_DT, &hit);
            if (!hit.hit_player) continue;
            f.damage += hit.damage;
            f.shot_hits++;
            if (!f.any_hit) f.first_hit = hit.at;
            f.any_hit = true;
        }
        if (t >= 3 * GAME_TICK_RATE) {
            f.lowest = SDL_min(f.lowest, ms[0].body.pos.y);
            const float d = flat(ms[0].body.pos, player);
            f.nearest = SDL_min(f.nearest, d);
            f.furthest = SDL_max(f.furthest, d);
        }
    }
    return f;
}

/* ---- The kinds ------------------------------------------------------------------ */

static void test_stalker(void)
{
    build_room(&g_level, 15.0f);
    nav_build(&g_nav, &g_level);
    static Monster m;
    monster_spawn(&m, MONSTER_STALKER, vec3(0, 0, -12), 0.0f);
    CHECK(m.health == tune.kind_health[MONSTER_STALKER - 1] && m.health < tune.zombie_health);
    const Fight f = fight(&m, 1, &g_nav, vec3(0, 0, 0), 6.0f, 3);
    printf("  stalker: %d leaps, %d damage (%d from leaps)\n", f.leaps, f.damage, f.leap_hits);
    CHECK(f.leaps >= 1);
    CHECK(f.leap_hits >= tune.stalker_leap_damage);
    CHECK(f.shots == 0);
}

static void test_spitter(void)
{
    build_room(&g_level, 15.0f);
    nav_build(&g_nav, &g_level);
    static Monster m;
    monster_spawn(&m, MONSTER_SPITTER, vec3(0, 0, -10), 0.0f);
    const Vec3 player = vec3(0, 0, 0);
    const Fight f = fight(&m, 1, &g_nav, player, 8.0f, 4);
    printf("  spitter: %d shots, %d struck, first at (%.2f %.2f %.2f)\n", f.shots, f.shot_hits, (double)f.first_hit.x,
           (double)f.first_hit.y, (double)f.first_hit.z);
    CHECK(f.shots >= 2);
    CHECK(f.shot_hits >= 1 && f.shot_hits >= f.shots - 1);   /* a standing player is hit (the last may be in flight) */
    CHECK(f.any_hit && flat(f.first_hit, player) < 1.0f);
    CHECK(f.damage >= tune.projectile_damage[PROJECTILE_ACID]);
    CHECK(f.blow_damage == 0);   /* it kept its distance */
    CHECK(f.nearest >= tune.spitter_near - 1.0f);
    /* Too near: it backs off. */
    monster_spawn(&m, MONSTER_SPITTER, vec3(0, 0, -2.5f), 0.0f);
    m.special_clock = 100.0f;   /* no shot: only its walking is looked at */
    (void)fight(&m, 1, &g_nav, player, 3.0f, 5);
    CHECK(flat(m.body.pos, player) > 4.0f);
}

static void test_brute(void)
{
    build_room(&g_level, 15.0f);
    nav_build(&g_nav, &g_level);
    static Monster m;
    monster_spawn(&m, MONSTER_BRUTE, vec3(0, 0, -12), 0.0f);
    CHECK(m.health >= 3 * tune.zombie_health);
    const Fight f = fight(&m, 1, &g_nav, vec3(0, 0, 0), 5.0f, 6);
    printf("  brute: %d charges, %d damage from charges\n", f.charges, f.charge_hits);
    CHECK(f.charges >= 1);
    CHECK(f.charge_hits >= tune.brute_charge_damage);
    /* A charge into a wall (the north wall, 2 m ahead) ends stunned. */
    monster_spawn(&m, MONSTER_BRUTE, vec3(0, 0, 12), 0.0f);
    m.state = MONSTER_CHARGE;
    m.lock_dir = vec3(0, 0, 1);
    bool stunned = false;
    Rng rng;
    rng_seed(&rng, 7, 1u);
    for (int t = 0; t < 2 * GAME_TICK_RATE && !stunned; t++) {
        MonsterTick out;
        monster_tick(&m, &g_level, NULL, vec3(0, 0, -14), true, &rng, GAME_TICK_DT, &out);
        stunned = m.state == MONSTER_PAIN && m.stunned;
    }
    CHECK(stunned);
}

static void test_drone(void)
{
    build_room(&g_level, 15.0f);
    static Monster m;
    monster_spawn(&m, MONSTER_DRONE, vec3(0, 0, -10), 0.0f);
    const Vec3 player = vec3(0, 0, 0);
    const Fight f = fight(&m, 1, NULL, player, 10.0f, 8);
    printf("  drone: lowest %.2f m, %.1f..%.1f m away, %d bolts, %d struck\n", (double)f.lowest, (double)f.nearest,
           (double)f.furthest, f.shots, f.shot_hits);
    CHECK(f.lowest > tune.eye_height + tune.drone_height - tune.drone_bob - 0.8f);   /* in the air */
    CHECK(f.nearest > tune.drone_near - 1.5f && f.furthest < tune.drone_far + 1.5f);
    CHECK(f.shots >= 2 && f.shot_hits >= 1);
    CHECK(f.blow_damage == 0);
    /* Killed, it falls to the floor and stays there. */
    Rng rng;
    rng_seed(&rng, 9, 1u);
    CHECK(monster_hurt(&m, 1000, vec3(0, 0, 1), &rng));
    for (int t = 0; t < 3 * GAME_TICK_RATE; t++) {
        MonsterTick out;
        monster_tick(&m, &g_level, NULL, player, true, &rng, GAME_TICK_DT, &out);
        CHECK(!out.fired);
    }
    CHECK(m.body.pos.y < 0.05f && m.body.pos.y > -0.05f);
}

/* A dead player is not hunted: nothing is fired at it. */
static void test_no_shots_at_the_dead(void)
{
    build_room(&g_level, 15.0f);
    static Monster ms[2];
    monster_spawn(&ms[0], MONSTER_DRONE, vec3(0, 0, -10), 0.0f);
    monster_spawn(&ms[1], MONSTER_SPITTER, vec3(5, 0, -10), 0.0f);
    Rng rng;
    rng_seed(&rng, 10, 1u);
    int fired = 0;
    for (int t = 0; t < 5 * GAME_TICK_RATE; t++) {
        for (int i = 0; i < 2; i++) {
            MonsterTick out;
            monster_tick(&ms[i], &g_level, NULL, vec3(0, 0, 0), false, &rng, GAME_TICK_DT, &out);
            fired += out.fired ? 1 : 0;
        }
    }
    CHECK(fired == 0);
}

/* ---- The shots ------------------------------------------------------------------- */

static void test_projectiles(void)
{
    build_room(&g_level, 15.0f);
    const Vec3 far_centre = vec3(-10, 0.9f, -10), half = pmove_half(false);
    /* A bolt flying east stops on the east wall's face (x = 15). */
    Projectile p[2] = { 0 };
    CHECK(projectile_launch(p, 2, PROJECTILE_BOLT, vec3(0, 2, 0), vec3(tune.projectile_speed[PROJECTILE_BOLT], 0, 0)));
    ProjectileHit hit = { 0 };
    for (int t = 0; t < 2 * GAME_TICK_RATE && p[0].active; t++) {
        projectile_tick(&p[0], &g_level, far_centre, half, true, GAME_TICK_DT, &hit);
    }
    CHECK(hit.hit && !hit.hit_player && !p[0].active);
    CHECK(hit.at.x > 14.9f && hit.at.x <= 15.01f && SDL_fabsf(hit.at.y - 2.0f) < 0.01f);
    CHECK(hit.normal.x < -0.9f);
    /* Acid thrown up comes down on the floor. */
    CHECK(projectile_launch(p, 2, PROJECTILE_ACID, vec3(0, 1, 0), vec3(1, 5, 0)));
    hit = (ProjectileHit){ 0 };
    for (int t = 0; t < 3 * GAME_TICK_RATE && p[0].active; t++) {
        projectile_tick(&p[0], &g_level, far_centre, half, true, GAME_TICK_DT, &hit);
    }
    CHECK(hit.hit && SDL_fabsf(hit.at.y) < 0.01f && hit.normal.y > 0.9f);
    /* A full pool refuses a new one. */
    CHECK(projectile_launch(p, 2, PROJECTILE_BOLT, vec3(0, 2, 0), vec3(0, 0, 1)));
    CHECK(projectile_launch(p, 2, PROJECTILE_BOLT, vec3(0, 2, 0), vec3(0, 0, 1)));
    CHECK(!projectile_launch(p, 2, PROJECTILE_BOLT, vec3(0, 2, 0), vec3(0, 0, 1)));
    /* At the player: it strikes it alive, passes a dead one by. */
    const Vec3 at = vec3(0, 0.9f, 5);
    for (int alive = 0; alive < 2; alive++) {
        SDL_memset(p, 0, sizeof p);
        projectile_launch(p, 2, PROJECTILE_BOLT, vec3(0, 1, 0), vec3(0, 0, tune.projectile_speed[PROJECTILE_BOLT]));
        bool struck = false;
        for (int t = 0; t < 2 * GAME_TICK_RATE && p[0].active; t++) {
            projectile_tick(&p[0], &g_level, at, half, alive == 1, GAME_TICK_DT, &hit);
            struck = struck || hit.hit_player;
        }
        CHECK(struck == (alive == 1));
        if (alive == 1) CHECK(hit.damage == tune.projectile_damage[PROJECTILE_BOLT] && hit.at.z <= 5.0f - half.z + 0.01f);
    }
}

/* ---- Boxes, keeping apart, the same fight twice ------------------------------------ */

static void test_boxes(void)
{
    static Monster ms[MONSTER_KIND_COUNT];
    Vec3 lo[MONSTER_KIND_COUNT], hi[MONSTER_KIND_COUNT];
    for (int k = 0; k < MONSTER_KIND_COUNT; k++) {
        monster_spawn(&ms[k], (MonsterKind)k, vec3(0, 0, 0), 0.0f);
        monster_box(&ms[k], &lo[k], &hi[k]);
        CHECK(lo[k].y == 0.0f && hi[k].y > lo[k].y && hi[k].x > lo[k].x);
    }
    CHECK(hi[MONSTER_STALKER].y < hi[MONSTER_ZOMBIE].y && hi[MONSTER_STALKER].x < hi[MONSTER_ZOMBIE].x);
    CHECK(hi[MONSTER_BRUTE].y > hi[MONSTER_ZOMBIE].y && hi[MONSTER_BRUTE].x > hi[MONSTER_ZOMBIE].x);
    CHECK(hi[MONSTER_DRONE].y < hi[MONSTER_STALKER].y);
    /* A drone in the way is flown over: the walkers are kept apart, the drone is not moved. */
    build_room(&g_level, 15.0f);
    monster_spawn(&ms[0], MONSTER_BRUTE, vec3(0, 0, 0), 0.0f);
    monster_spawn(&ms[1], MONSTER_STALKER, vec3(0.1f, 0, 0), 0.0f);
    monster_spawn(&ms[2], MONSTER_DRONE, vec3(0.2f, 0, 0), 0.0f);
    monsters_separate(ms, 3, NULL, &g_level);
    CHECK(SDL_fabsf(ms[1].body.pos.x - ms[0].body.pos.x) > 0.5f);
    CHECK(ms[2].body.pos.x == 0.2f);
}

static void test_determinism(void)
{
    build_room(&g_level, 15.0f);
    nav_build(&g_nav, &g_level);
    static Monster a[MONSTER_KIND_COUNT], b[MONSTER_KIND_COUNT];
    static Projectile shots_a[PROJECTILE_MAX];
    Fight fa = { 0 }, fb = { 0 };
    for (int run = 0; run < 2; run++) {
        Monster *ms = run == 0 ? a : b;
        for (int k = 0; k < MONSTER_KIND_COUNT; k++) {
            monster_spawn(&ms[k], (MonsterKind)k, vec3(-8.0f + 4.0f * (float)k, 0, -11), 0.0f);
        }
        const Fight f = fight(ms, MONSTER_KIND_COUNT, &g_nav, vec3(0, 0, 3), 12.0f, 42);
        if (run == 0) {
            fa = f;
            SDL_memcpy(shots_a, g_shots, sizeof shots_a);
        } else {
            fb = f;
        }
    }
    printf("  mixed fight: %d damage, %d shots, %d leaps, %d charges\n", fa.damage, fa.shots, fa.leaps, fa.charges);
    CHECK(fa.damage == fb.damage && fa.shots == fb.shots && fa.leaps == fb.leaps && fa.charges == fb.charges);
    CHECK(SDL_memcmp(a, b, sizeof a) == 0);
    CHECK(SDL_memcmp(shots_a, g_shots, sizeof shots_a) == 0);
    CHECK(fa.damage > 0 && fa.shots > 0);
}

/* ---- In a whole game ------------------------------------------------------------- */

/* The World runs the kinds through game/combat.c: the shots are launched and
 * flown, the kinds' events go out, and the player is hurt. The level is
 * swapped for the room (and its nav built again), the campaign's own
 * monsters cleared away. */
static void test_world_fight(void)
{
    static World w;
    start_game(&w, 11, DIFFICULTY_NORMAL);
    world_cheat_set_infinite_lives(&w, true);
    build_room(&w.level, 15.0f);
    w.level.spawn = vec3(0, 0, 0);
    nav_build(&w.nav, &w.level);
    pmove_spawn(&w.player, vec3(0, 0, 0), 0.0f);
    SDL_memset(w.monsters, 0, sizeof w.monsters);
    w.zombie_clock = 1e9f;   /* no zombie rises in the meantime */
    monster_spawn(&w.monsters[0], MONSTER_SPITTER, vec3(-4, 0, 10), 0.0f);
    monster_spawn(&w.monsters[1], MONSTER_STALKER, vec3(4, 0, 12), 0.0f);
    monster_spawn(&w.monsters[2], MONSTER_BRUTE, vec3(0, 0, -12), 0.0f);
    monster_spawn(&w.monsters[3], MONSTER_DRONE, vec3(10, 0, 0), 0.0f);
    Input in;
    SDL_memset(&in, 0, sizeof in);
    bool fire = false, hit = false, leap = false, charge = false, hurt = false;
    for (int t = 0; t < 8 * GAME_TICK_RATE; t++) {
        world_update(&w, &in, GAME_TICK_DT);
        fire = fire || saw_event(&w, EVT_MONSTER_FIRE, -1);
        hit = hit || saw_event(&w, EVT_PROJECTILE_HIT, 1);
        leap = leap || saw_event(&w, EVT_MONSTER_LEAP, -1);
        charge = charge || saw_event(&w, EVT_MONSTER_CHARGE, -1);
        hurt = hurt || saw_event(&w, EVT_HURT, -1);
    }
    printf("  world: fire %d, struck %d, leap %d, charge %d, hurt %d\n", fire, hit, leap, charge, hurt);
    CHECK(fire && hit && leap && charge && hurt);
}

int main(void)
{
    printf("test_kinds\n");
    test_stalker();
    test_spitter();
    test_brute();
    test_drone();
    test_no_shots_at_the_dead();
    test_projectiles();
    test_boxes();
    test_determinism();
    test_world_fight();
    return test_finish();
}
