/* =============================================================================
 * tests/test_combat.c: health, armour, lava, the shotgun, pickups, dying and
 * coming back (stage 4), run headless
 *
 * First the parts on their own: Vitals (Quake's armour shares, armour
 * running out, a better or worse armour, healing, the lava's timing), the
 * shotgun's volley in small levels built here (pellet count, the cone,
 * the same seed firing the same pellets, walls, target boxes, the nearer of
 * the two) and pickups. Then whole games: a zombie placed in front of the
 * player is shot until it dies; the lava hurts and kills; dying leads to a
 * respawn and, when the lives run out, the end; the immortal cheat.
 * A Level and a World are big: they are 'static' (in the program's memory,
 * made once), never local variables on the stack.
 * ============================================================================= */

#include "test_common.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"
#include "game/vitals.h"
#include "game/shotgun.h"
#include "game/pickup.h"
#include "game/monster.h"
#include "game/combat.h"   /* combat_level_start: a test level's nav, pickups and monsters */

static bool near_f(float a, float b, float eps)
{
    return SDL_fabsf(a - b) <= eps;
}

/* ---- Vitals -------------------------------------------------------------------- */

/* Armour takes ceil(share x damage), the health the rest. */
static void test_armour_shares(void)
{
    Vitals v;
    vitals_reset(&v);
    CHECK(v.health == tune.player_health && v.armour == 0 && v.armour_type == ARMOUR_NONE);
    /* No armour: all of it to the health. */
    Damage d = vitals_damage(&v, 10);
    CHECK(d.to_health == 10 && d.to_armour == 0 && !d.killed);
    CHECK(v.health == tune.player_health - 10 && v.hurt_flash == 1.0f);

    for (int type = ARMOUR_GREEN; type < ARMOUR_TYPE_COUNT; type++) {
        vitals_reset(&v);
        v.armour_type = (ArmourType)type;
        v.armour = 1000;
        d = vitals_damage(&v, 25);
        const int save = (int)SDL_ceilf(tune.armour_absorb[type] * 25.0f);
        CHECK(d.to_armour == save && d.to_health == 25 - save);
        CHECK(v.armour == 1000 - save && v.health == tune.player_health - (25 - save));
    }
}

/* Armour that runs out takes only what it has and loses its type. */
static void test_armour_runs_out(void)
{
    Vitals v;
    vitals_reset(&v);
    v.armour_type = ARMOUR_RED;
    v.armour = 3;
    const Damage d = vitals_damage(&v, 50);
    CHECK(d.to_armour == 3 && d.to_health == 47);
    CHECK(v.armour == 0 && v.armour_type == ARMOUR_NONE);
    /* Then everything goes to the health. */
    const Damage e = vitals_damage(&v, 5);
    CHECK(e.to_armour == 0 && e.to_health == 5);
}

/* Death: once, and the dead take no more. */
static void test_death(void)
{
    Vitals v;
    vitals_reset(&v);
    Damage d = vitals_damage(&v, tune.player_health - 1);
    CHECK(!d.killed && v.health == 1);
    d = vitals_damage(&v, 5);
    CHECK(d.killed && v.health <= 0);
    d = vitals_damage(&v, 5);
    CHECK(!d.killed && d.to_health == 0);
    CHECK(!vitals_heal(&v, 10, tune.health_max));
}

/* A better armour replaces a worse one; a worse one is refused. */
static void test_better_armour(void)
{
    Vitals v;
    vitals_reset(&v);
    CHECK(vitals_give_armour(&v, ARMOUR_GREEN));
    CHECK(v.armour_type == ARMOUR_GREEN && v.armour == tune.armour_amount[ARMOUR_GREEN]);
    CHECK(!vitals_give_armour(&v, ARMOUR_GREEN));    /* the same, full: no better */
    CHECK(vitals_give_armour(&v, ARMOUR_YELLOW));
    CHECK(v.armour_type == ARMOUR_YELLOW && v.armour == tune.armour_amount[ARMOUR_YELLOW]);
    CHECK(!vitals_give_armour(&v, ARMOUR_GREEN));    /* a full yellow beats a green */
    /* A worn-down yellow protects less than a fresh green: the green is taken. */
    v.armour = 10;
    CHECK(vitals_give_armour(&v, ARMOUR_GREEN));
    CHECK(v.armour_type == ARMOUR_GREEN && v.armour == tune.armour_amount[ARMOUR_GREEN]);
}

static void test_heal(void)
{
    Vitals v;
    vitals_reset(&v);
    CHECK(!vitals_heal(&v, 25, tune.player_health));   /* already full */
    v.health = 10;
    CHECK(vitals_heal(&v, 25, 100) && v.health == 35);
    v.health = 90;
    CHECK(vitals_heal(&v, 25, 100) && v.health == 100);
}

/* The lava: at once on the first touch, then every tune.lava_interval. */
static void test_lava_timing(void)
{
    Vitals v;
    vitals_reset(&v);
    const float dt = GAME_TICK_DT;
    CHECK(vitals_lava(&v, false, dt) == 0);
    CHECK(vitals_lava(&v, true, dt) == tune.lava_damage);   /* first touch */
    /* Over 'seconds' in the lava: one hurt per interval, near enough. */
    const float seconds = 3.0f;
    int hurts = 0;
    const int ticks = (int)(seconds / dt);
    for (int i = 0; i < ticks; i++) hurts += vitals_lava(&v, true, dt) > 0 ? 1 : 0;
    const int expected = (int)(seconds / tune.lava_interval);
    CHECK(hurts >= expected - 1 && hurts <= expected + 1);
    /* Out and back in: at once again. */
    CHECK(vitals_lava(&v, false, dt) == 0);
    CHECK(vitals_lava(&v, true, dt) == tune.lava_damage);
    /* The flashes fade. */
    v.hurt_flash = 1.0f;
    v.pickup_flash = 1.0f;
    for (int i = 0; i < 600; i++) vitals_tick(&v, dt);
    CHECK(v.hurt_flash == 0.0f && v.pickup_flash == 0.0f);
}

/* ---- The shotgun ------------------------------------------------------------- */

static Level g_level;
static const Vec3 EYE = { 0.0f, 1.6f, 0.0f };
static const Vec3 FWD = { 0.0f, 0.0f, 1.0f }, RIGHT = { 1.0f, 0.0f, 0.0f }, UP = { 0.0f, 1.0f, 0.0f };

/* Fires one volley from EYE along +z, from a fresh gun and a seeded Rng. */
static void fire(const ShotTarget *targets, int count, Uint64 seed, Volley *v)
{
    Shotgun g;
    shotgun_reset(&g);
    Rng rng;
    rng_seed(&rng, seed, 1u);
    CHECK(shotgun_fire(&g, &g_level, EYE, FWD, RIGHT, UP, targets, count, &rng, v));
}

/* An empty level: every pellet flies its full range, inside the cone. */
static void test_shotgun_cone(void)
{
    level_clear(&g_level);
    Volley v;
    fire(NULL, 0, 3, &v);
    CHECK(v.count == tune.shotgun_pellets);
    bool all_same = true;
    for (int i = 0; i < v.count; i++) {
        const Pellet *p = &v.pellets[i];
        const Vec3 d = vec3_sub(p->end, p->start);
        CHECK(near_f(vec3_length(d), tune.shotgun_range, 1e-2f));
        const float angle = SDL_acosf(SDL_min(1.0f, vec3_dot(vec3_normalise(d, FWD), FWD)));
        CHECK(angle <= tune.shotgun_spread + 1e-3f);
        CHECK(p->target == -1 && !p->hit_level && vec3_length(p->normal) == 0.0f);
        if (!near_f(p->end.x, v.pellets[0].end.x, 1e-4f)) all_same = false;
    }
    CHECK(!all_same);   /* a spread, not one line */
}

/* The same seed fires the same pellets; another seed others. */
static void test_shotgun_determinism(void)
{
    level_clear(&g_level);
    Volley a, b, c;
    fire(NULL, 0, 11, &a);
    fire(NULL, 0, 11, &b);
    fire(NULL, 0, 12, &c);
    bool same = a.count == b.count, differ = false;
    for (int i = 0; i < a.count; i++) {
        same = same && SDL_memcmp(&a.pellets[i].end, &b.pellets[i].end, sizeof a.pellets[i].end) == 0;
        differ = differ || !near_f(a.pellets[i].end.x, c.pellets[i].end.x, 1e-4f);
    }
    CHECK(same && differ);
}

/* A wall 10 m ahead stops every pellet on it. */
static void test_shotgun_wall(void)
{
    level_clear(&g_level);
    level_box(&g_level, vec3(-5, -5, 10), vec3(5, 5, 11), MAT_WALL);
    Volley v;
    fire(NULL, 0, 5, &v);
    for (int i = 0; i < v.count; i++) {
        const Pellet *p = &v.pellets[i];
        CHECK(p->hit_level && p->target == -1);
        CHECK(near_f(p->end.z, 10.0f, 0.05f) && near_f(p->normal.z, -1.0f, 1e-4f));
    }
}

/* A box in front is hit; of a box and a wall, the nearer wins. */
static void test_shotgun_targets(void)
{
    level_clear(&g_level);
    level_box(&g_level, vec3(-5, -5, 10), vec3(5, 5, 11), MAT_WALL);
    /* Two boxes, the first BEHIND the wall, the second in front of it. */
    const ShotTarget targets[2] = {
        { .mins = { -2, -1, 15 }, .maxs = { 2, 4, 16 } },
        { .mins = { -2, -1, 5 }, .maxs = { 2, 4, 6 } },
    };
    Volley v;
    fire(targets, 2, 7, &v);
    for (int i = 0; i < v.count; i++) {
        const Pellet *p = &v.pellets[i];
        CHECK(p->target == 1 && !p->hit_level);
        CHECK(near_f(p->end.z, 5.0f, 0.05f) && near_f(p->normal.z, -1.0f, 1e-4f));
    }
    /* Only the one behind the wall: the wall wins. */
    fire(targets, 1, 7, &v);
    for (int i = 0; i < v.count; i++) CHECK(v.pellets[i].hit_level && v.pellets[i].target == -1);
    /* Out of range: missed. */
    level_clear(&g_level);
    const float far = tune.shotgun_range + 5.0f;
    const ShotTarget beyond = { .mins = { -2, -1, far }, .maxs = { 2, 4, far + 1.0f } };
    fire(&beyond, 1, 7, &v);
    for (int i = 0; i < v.count; i++) CHECK(v.pellets[i].target == -1);
}

/* The cooldown, the kick and the flash. */
static void test_shotgun_timing(void)
{
    level_clear(&g_level);
    Shotgun g;
    shotgun_reset(&g);
    Rng rng;
    rng_seed(&rng, 1, 1u);
    Volley v;
    CHECK(shotgun_ready(&g));
    CHECK(shotgun_fire(&g, &g_level, EYE, FWD, RIGHT, UP, NULL, 0, &rng, &v) && g.shots == 1);
    CHECK(g.kick == 1.0f && g.flash > 0.0f && !shotgun_ready(&g));
    CHECK(!shotgun_fire(&g, &g_level, EYE, FWD, RIGHT, UP, NULL, 0, &rng, &v) && v.count == 0);
    int ticks = 0;
    while (!shotgun_ready(&g) && ticks < 1000) {
        shotgun_tick(&g, GAME_TICK_DT);
        ticks++;
    }
    CHECK(near_f((float)ticks * GAME_TICK_DT, tune.shotgun_refire, 2.0f * GAME_TICK_DT));
    CHECK(g.flash == 0.0f && g.kick < 1.0f && g.prev_kick >= g.kick);
}

/* ---- Pickups ------------------------------------------------------------------- */

static void test_pickups(void)
{
    const Vec3 half = pmove_half(false);
    Vitals v;
    vitals_reset(&v);
    static Pickups3 p;   /* the engine's pool (systems/pickups3d.h), static: a few kilobytes */
    pickups_clear(&p);
    CHECK(pickup_place(&p, PICKUP_HEALTH, vec3(0, 0, 0)) == 0);
    CHECK(pickups3_present(&p, 0));
    /* Full health: touched but not taken. */
    CHECK(pickup_touch(&p, pmove_centre(vec3(0, 0, 0), false), half, &v, NULL) == 0 && pickups3_present(&p, 0));
    v.health = 50;
    /* Too far sideways, or far above: not touched. */
    const float away = half.x + tune.pickup_radius + 0.1f;
    CHECK(pickup_touch(&p, pmove_centre(vec3(away, 0, 0), false), half, &v, NULL) == 0);
    CHECK(pickup_touch(&p, pmove_centre(vec3(0, 5, 0), false), half, &v, NULL) == 0);
    /* Just within reach: taken. */
    const float near = half.x + tune.pickup_radius - 0.05f;
    CHECK(pickup_touch(&p, pmove_centre(vec3(near, 0, 0), false), half, &v, NULL) == 1);
    CHECK(v.health == SDL_min(tune.health_max, 50 + tune.pickup_health) && v.pickup_flash == 1.0f);
    CHECK(!pickups3_present(&p, 0));
    /* Gone until it comes back. */
    v.health = 50;
    CHECK(pickup_touch(&p, pmove_centre(vec3(0, 0, 0), false), half, &v, NULL) == 0);
    for (int i = 0; (float)i * GAME_TICK_DT < tune.pickup_respawn + 0.1f; i++) pickups3_tick(&p, GAME_TICK_DT);
    CHECK(pickups3_present(&p, 0));
    /* Armour: green taken, then a second green refused, a yellow taken. */
    static Pickups3 g, y;
    pickups_clear(&g);
    pickups_clear(&y);
    pickup_place(&g, PICKUP_ARMOUR_GREEN, vec3(0, 0, 0));
    pickup_place(&y, PICKUP_ARMOUR_YELLOW, vec3(0, 0, 0));
    const Vec3 c = pmove_centre(vec3(0, 0, 0), false);
    CHECK(pickup_touch(&g, c, half, &v, NULL) == 1 && v.armour_type == ARMOUR_GREEN);
    pickups_clear(&g);
    pickup_place(&g, PICKUP_ARMOUR_GREEN, vec3(0, 0, 0));
    CHECK(pickup_touch(&g, c, half, &v, NULL) == 0);
    CHECK(pickup_touch(&y, c, half, &v, NULL) == 1 && v.armour_type == ARMOUR_YELLOW);
}

/* ---- Whole games ------------------------------------------------------------- */

static World g_world;

/* Ticks with FIRE held until 'type' is seen (or 'max_ticks' pass). True if seen. */
static bool tick_until(World *w, Input *in, bool fire, EventType type, int max_ticks)
{
    for (int t = 0; t < max_ticks; t++) {
        fake_input(in, fire, 0.0f);
        world_update(w, in, GAME_TICK_DT);
        if (saw_event(w, type, -1)) return true;
    }
    return false;
}

/* A zombie placed 3.5 m in front of the player is shot: it takes the
 * pellets' damage, then dies for its points; once its body is cleared away
 * another rises (one at a time). */
static void test_shoot_zombie(void)
{
    World *w = &g_world;
    Input in = { 0 };
    start_game(w, 1, DIFFICULTY_NORMAL);
    /* The hangar: it places no monsters, so stage 4's one zombie at a time rises there. */
    level_build_hangar(&w->level);
    pmove_spawn(&w->player, w->level.spawn, w->level.spawn_yaw);
    combat_level_start(w);
    run_ticks(w, &in, 30);   /* settle onto the ground */
    w->player.yaw = w->player.prev_yaw = 0.0f;   /* face north (+z), where the zombie stands */
    w->player.pitch = w->player.prev_pitch = 0.0f;
    Monster *m = &w->monsters[0];
    monster_spawn(m, MONSTER_ZOMBIE, vec3_add(w->player.pos, vec3(0, 0, 3.5f)), SDL_PI_F);
    run_ticks(w, &in, 5);    /* the zombie settles too */

    fake_input(&in, true, 0.0f);
    world_update(w, &in, GAME_TICK_DT);
    CHECK(saw_event(w, EVT_SHOT_FIRED, -1) && w->gun.shots == 1);
    CHECK(saw_event(w, EVT_MONSTER_PAIN, -1));
    const int taken = tune.zombie_health - m->health;
    CHECK(taken > 0 && taken % tune.shotgun_pellet_damage == 0);
    int hits = 0;
    for (int i = 0; i < w->last_volley.count; i++) hits += w->last_volley.pellets[i].target == 0 ? 1 : 0;
    CHECK(hits * tune.shotgun_pellet_damage == taken);

    const int points = (int)((float)tune.zombie_points * difficulty_profile(DIFFICULTY_NORMAL)->score_multiplier);
    CHECK(tick_until(w, &in, true, EVT_KILL, 600));
    CHECK(saw_event(w, EVT_KILL, points) && w->score == points && w->kills == 1);
    CHECK(!monster_alive(m) && w->gun.shots >= 2);
    /* Shooting on hits nothing: the body is not a target. */
    tick_until(w, &in, true, EVT_SHOT_FIRED, 120);
    for (int i = 0; i < w->last_volley.count; i++) CHECK(w->last_volley.pellets[i].target == -1);

    /* Cleared away, then another rises after tune.zombie_return_time. */
    const int wait = (int)((tune.zombie_corpse_time + tune.zombie_return_time + 1.0f) / GAME_TICK_DT);
    bool gone = false, back = false;
    for (int t = 0; t < wait && !back; t++) {
        run_ticks(w, &in, 1);
        gone = gone || !m->active;
        back = gone && w->monsters[0].active && monster_alive(&w->monsters[0]);
    }
    CHECK(gone && back && world_monsters_alive(w) == 1);
}

/* A fresh game on a floor of lava (no monsters: no spawn points). */
static void start_in_lava(World *w)
{
    start_game(w, 2, DIFFICULTY_NORMAL);
    Level *l = &w->level;
    level_clear(l);
    level_box(l, vec3(-10, -1, -10), vec3(10, 0, 10), MAT_LAVA);
    l->spawn = vec3(0, 0.05f, 0);
    l->spawn_yaw = 0.0f;
    pmove_spawn(&w->player, l->spawn, l->spawn_yaw);
    combat_level_start(w);   /* its nav; the campaign's monsters cleared away */
}

/* The lava hurts at once, then kills; after tune.death_time a life goes and
 * the player is back, protected for a while; with no lives left, game over. */
static void test_lava_death_and_lives(void)
{
    World *w = &g_world;
    Input in = { 0 };
    start_in_lava(w);
    CHECK(w->lives == NORMAL_LIVES);
    CHECK(tick_until(w, &in, false, EVT_HURT, 10));
    CHECK(w->vitals.health == tune.player_health - tune.lava_damage);
    CHECK(tick_until(w, &in, false, EVT_PLAYER_HIT, 60 * 30));
    CHECK(w->dead && w->vitals.health <= 0 && w->lives == NORMAL_LIVES);

    /* Down for tune.death_time, then back with a life fewer. */
    int ticks = 0;
    while (w->dead && ticks < 60 * 30) {
        run_ticks(w, &in, 1);
        ticks++;
    }
    CHECK(!w->dead && w->lives == NORMAL_LIVES - 1);
    CHECK(near_f((float)ticks * GAME_TICK_DT, tune.death_time, 2.0f * GAME_TICK_DT));
    CHECK(w->vitals.health == tune.player_health && w->protect_time > 0.0f);
    /* Protected: the lava does nothing for a while. */
    const int safe = (int)(tune.respawn_protection / GAME_TICK_DT) - 2;
    run_ticks(w, &in, safe);
    CHECK(w->vitals.health == tune.player_health && !w->dead);

    /* Then it kills again until the lives run out. */
    bool over = false;
    for (int t = 0; t < 60 * 120 && !over; t++) {
        run_ticks(w, &in, 1);
        over = saw_event(w, EVT_GAME_OVER, -1);
    }
    CHECK(over && w->phase == PHASE_GAME_OVER && w->lives == 0);
    /* Over is over: nothing changes. */
    const int score = w->score;
    run_ticks(w, &in, 60);
    CHECK(w->phase == PHASE_GAME_OVER && w->score == score);
}

/* The immortal cheat: the lava flashes but takes nothing; the run is cheated. */
static void test_immortal(void)
{
    World *w = &g_world;
    Input in = { 0 };
    start_in_lava(w);
    world_cheat_set_immortal(w, true);
    run_ticks(w, &in, 60 * 5);
    CHECK(w->vitals.health == tune.player_health && !w->dead && w->cheated);
    CHECK(w->player.in_lava && w->vitals.hurt_flash > 0.0f);
}

int main(void)
{
    printf("test_combat\n");
    test_armour_shares();
    test_armour_runs_out();
    test_death();
    test_better_armour();
    test_heal();
    test_lava_timing();
    test_shotgun_cone();
    test_shotgun_determinism();
    test_shotgun_wall();
    test_shotgun_targets();
    test_shotgun_timing();
    test_pickups();
    test_shoot_zombie();
    test_lava_death_and_lives();
    test_immortal();
    return test_finish();
}
