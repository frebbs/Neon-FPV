/* =============================================================================
 * tests/test_loadout.c: the three loadouts of the launch screen, run headless
 *
 * The table first (every row's words drawable, the numbers from the tuning
 * file, the line of numbers the launch screen prints), then what each
 * loadout does to a game: the health and its cap, the armour, the weapon in
 * hand and the ammo at the start; the walking speed in a flat room built
 * here; the kit given back after a death; and how the loadouts are earned
 * (ship_unlocked_by: a level's exit, never in a cheated game).
 * A World is big: it is 'static' (made once, in the program's memory),
 * never a local variable on the stack.
 * ============================================================================= */

#include "test_common.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"
#include "game/ship.h"
#include "game/loadout.h"
#include "game/pickup.h"
#include "game/combat.h"   /* combat_level_start, combat_hurt_player */

static World g_world;

/* Every character in the vector font (the launch screen draws these words). */
static bool drawable(const char *s)
{
    for (; s != NULL && *s != '\0'; s++) {
        if (SDL_strchr("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-+.:!<>/% ", *s) == NULL) return false;
    }
    return true;
}

static bool near_f(float a, float b, float eps)
{
    return SDL_fabsf(a - b) <= eps;
}

/* A fresh game played with loadout 'ship'. */
static World *start_with(ShipType ship, Uint64 seed)
{
    World *w = &g_world;
    const GameSetup setup = { .mode = MODE_CLASSIC, .difficulty = DIFFICULTY_NORMAL, .seed = seed, .ship = ship };
    world_start(w, &setup);
    return w;
}

/* The health a share of tune.player_health gives, rounded as loadout.c does. */
static int health_of(float share, int base)
{
    return (int)((float)base * share + 0.5f);
}

/* ---- The table -------------------------------------------------------------- */

static void test_table(void)
{
    for (int s = 0; s < SHIP_COUNT; s++) {
        const ShipDef *d = ship_def((ShipType)s);
        CHECK(drawable(d->name) && drawable(d->about) && drawable(d->unlock_text));
        CHECK(d->speed == tune.loadout_speed[s] && d->health == tune.loadout_health[s] && d->shells == tune.loadout_shells[s]);
        char text[64];
        fpv_loadout_stats(d, text, sizeof text);
        CHECK(drawable(text) && SDL_strstr(text, "HEALTH") == text && SDL_strstr(text, "SPEED") != NULL);
    }
    CHECK(ship_def(SHIP_TROOPER)->unlock_text[0] == '\0');   /* always open: nothing to earn */
    CHECK(ship_def(SHIP_COUNT) == ship_def(SHIP_TROOPER));     /* out of range: the trooper's row */
    CHECK(SDL_strcmp(ship_def(SHIP_DEMOLITION)->name, "DEMOLITION") == 0 && SDL_strcmp(ship_def(SHIP_SCOUT)->name, "SCOUT") == 0);
    /* The three as tuned: each has its own weapon. */
    CHECK(ship_def(SHIP_TROOPER)->weapon == WEAPON_SHOTGUN);
    CHECK(ship_def(SHIP_DEMOLITION)->weapon == WEAPON_ROCKETS && ship_def(SHIP_SCOUT)->weapon == WEAPON_PLASMA);
}

/* ---- At the start of a game ----------------------------------------------------- */

static void test_start(void)
{
    for (int s = 0; s < SHIP_COUNT; s++) {
        const World *w = start_with((ShipType)s, 11u);
        const ShipDef *d = ship_def((ShipType)s);
        CHECK(w->ship == (ShipType)s);
        CHECK(w->vitals.health == health_of(tune.loadout_health[s], tune.player_health));
        CHECK(w->vitals.health_max == health_of(tune.loadout_health[s], tune.health_max));
        CHECK(w->vitals.armour == (d->armour_type == ARMOUR_NONE ? 0 : d->armour));
        CHECK(w->arms.owned[WEAPON_SHOTGUN] && w->arms.ammo[WEAPON_SHOTGUN] == SDL_min(d->shells, tune.ammo_max[WEAPON_SHOTGUN]));
        CHECK(w->arms.owned[d->weapon] && w->arms.current == d->weapon && w->arms.wanted == d->weapon);
        CHECK(w->player.speed_scale == d->speed);
    }
    /* The trooper is the plain start: what the game had before the loadouts. */
    const World *t = start_with(SHIP_TROOPER, 12u);
    CHECK(t->vitals.health == tune.player_health && t->vitals.armour == 0 && t->vitals.armour_type == ARMOUR_NONE);
    CHECK(!t->arms.owned[WEAPON_ROCKETS] && !t->arms.owned[WEAPON_PLASMA]);
    /* Demolition: rockets in hand and armour worn; the scout: plasma and less health. */
    const World *dm = start_with(SHIP_DEMOLITION, 13u);
    CHECK(dm->arms.ammo[WEAPON_ROCKETS] == tune.loadout_weapon_ammo[SHIP_DEMOLITION] && dm->arms.ammo[WEAPON_ROCKETS] > 0);
    CHECK(dm->vitals.armour > 0 && dm->vitals.armour_type == ARMOUR_YELLOW);
    CHECK(!dm->arms.owned[WEAPON_PLASMA] && dm->player.speed_scale < 1.0f);
    const World *sc = start_with(SHIP_SCOUT, 14u);
    CHECK(sc->arms.ammo[WEAPON_PLASMA] == tune.loadout_weapon_ammo[SHIP_SCOUT] && sc->vitals.health < tune.player_health);
    CHECK(sc->player.speed_scale > 1.0f);   /* (every start reuses the one World: 'dm' is gone now) */
}

/* A loadout whose weapon has no ammo keeps the shotgun in hand. */
static void test_no_ammo_keeps_shotgun(void)
{
    const int kept = tune.loadout_weapon_ammo[SHIP_DEMOLITION];
    tune.loadout_weapon_ammo[SHIP_DEMOLITION] = 0;
    const World *w = start_with(SHIP_DEMOLITION, 15u);
    CHECK(w->arms.owned[WEAPON_ROCKETS] && w->arms.ammo[WEAPON_ROCKETS] == 0 && w->arms.current == WEAPON_SHOTGUN);
    tune.loadout_weapon_ammo[SHIP_DEMOLITION] = kept;
}

/* The scout's health pickups heal only up to its own, lower cap. */
static void test_health_cap(void)
{
    World *w = start_with(SHIP_SCOUT, 16u);
    Vitals *v = &w->vitals;
    CHECK(v->health_max < tune.health_max);
    v->health = 1;
    static Pickups3 k;   /* static: a pool is a few kilobytes */
    pickups_clear(&k);
    for (int i = 0; i < 20; i++) {   /* far more pickups than it takes */
        pickup_place(&k, PICKUP_HEALTH, vec3(0, 0, 0));
        pickup_touch(&k, vec3(0, 0.5f, 0), vec3(0.3f, 0.5f, 0.3f), v, NULL);
    }
    CHECK(v->health == v->health_max);
}

/* ---- Speed in a flat room ----------------------------------------------------- */

/* The ground speed reached after running forward for two seconds with loadout 'ship'. */
static float run_speed(ShipType ship)
{
    World *w = start_with(ship, 17u);
    Level *l = &w->level;
    level_clear(l);
    level_box(l, vec3(-80, -1, -80), vec3(80, 0, 80), MAT_FLOOR);
    l->spawn = vec3(0, 0.05f, -60);
    l->spawn_yaw = 0.0f;
    pmove_spawn(&w->player, l->spawn, l->spawn_yaw);   /* the loadout's speed outlives a spawn */
    combat_level_start(w);   /* its nav; no spawn points, so no monster rises */
    Input in = { 0 };
    run_ticks(w, &in, 20);   /* settle onto the floor */
    for (int t = 0; t < (int)(2.0f / GAME_TICK_DT); t++) {
        fake_input(&in, false, 0.0f);
        in.move_y = -1.0f;   /* forward */
        world_update(w, &in, GAME_TICK_DT);
    }
    return pmove_ground_speed(&w->player);
}

static void test_speed(void)
{
    const float trooper = run_speed(SHIP_TROOPER), demolition = run_speed(SHIP_DEMOLITION), scout = run_speed(SHIP_SCOUT);
    CHECK(near_f(trooper, tune.move_speed, 0.05f * tune.move_speed));
    CHECK(near_f(scout / trooper, tune.loadout_speed[SHIP_SCOUT], 0.02f));
    CHECK(near_f(demolition / trooper, tune.loadout_speed[SHIP_DEMOLITION], 0.02f));
}

/* ---- After a death ------------------------------------------------------------- */

static void test_respawn(void)
{
    World *w = start_with(SHIP_DEMOLITION, 18u);
    const int rockets = w->arms.ammo[WEAPON_ROCKETS], armour = w->vitals.armour;
    w->arms.ammo[WEAPON_ROCKETS] = 0;   /* spent */
    w->arms.current = w->arms.wanted = WEAPON_SHOTGUN;
    w->protect_time = 0.0f;
    combat_hurt_player(w, 100000);
    CHECK(w->dead);
    Input in = { 0 };
    for (int t = 0; w->dead && t < (int)((tune.death_time + 1.0f) / GAME_TICK_DT); t++) run_ticks(w, &in, 1);
    CHECK(!w->dead && w->phase == PHASE_PLAYING);
    CHECK(w->arms.ammo[WEAPON_ROCKETS] == rockets && w->arms.current == WEAPON_ROCKETS);
    CHECK(w->vitals.armour == armour && w->vitals.health == health_of(tune.loadout_health[SHIP_DEMOLITION], tune.player_health));
    CHECK(w->player.speed_scale == tune.loadout_speed[SHIP_DEMOLITION]);
}

/* ---- How they are earned ----------------------------------------------------- */

static void test_unlocks(void)
{
    GameEvent e = { .type = EVT_LEVEL_EXIT, .value = tune.loadout_unlock_level[SHIP_DEMOLITION] };
    CHECK(ship_unlocked_by(SHIP_DEMOLITION, &e));
    CHECK(!ship_unlocked_by(SHIP_TROOPER, &e));   /* needs no earning */
    e.value = tune.loadout_unlock_level[SHIP_SCOUT] - 1;
    CHECK(!ship_unlocked_by(SHIP_SCOUT, &e));    /* not yet far enough */
    e.value = tune.loadout_unlock_level[SHIP_SCOUT];
    CHECK(ship_unlocked_by(SHIP_SCOUT, &e));
    e.cheated = true;
    CHECK(!ship_unlocked_by(SHIP_SCOUT, &e));    /* never in a cheated game or the demo */
    const GameEvent other = { .type = EVT_KILL, .value = 99 };
    CHECK(!ship_unlocked_by(SHIP_SCOUT, &other));
    /* An unlock level of 0: the first game started opens it. */
    const int kept = tune.loadout_unlock_level[SHIP_SCOUT];
    tune.loadout_unlock_level[SHIP_SCOUT] = 0;
    const GameEvent started = { .type = EVT_GAME_STARTED };
    CHECK(ship_unlocked_by(SHIP_SCOUT, &started) && drawable(ship_def(SHIP_SCOUT)->unlock_text));
    tune.loadout_unlock_level[SHIP_SCOUT] = kept;
    CHECK(SDL_strstr(ship_def(SHIP_SCOUT)->unlock_text, "TO UNLOCK") != NULL);
}

int main(void)
{
    printf("test_loadout\n");
    test_table();
    test_start();
    test_no_ammo_keeps_shotgun();
    test_health_cap();
    test_speed();
    test_respawn();
    test_unlocks();
    return test_finish();
}
