/* =============================================================================
 * tests/test_weapons.c: the three weapons, their ammo, switching, the
 * rockets and plasma bolts in flight, and the weapon and ammo pickups, run
 * headless
 *
 * First the Arsenal on its own (the start, ammo up to its limit, a weapon
 * given, the order of the wheel), then whole games in small levels built
 * here: the shotgun spends shells and clicks when empty, then gives way to
 * a weapon with ammo; a number key lowers one weapon and raises another,
 * and nothing fires meanwhile; a rocket flies to a wall and goes off there
 * (explosion_blast is called: the Arsenal counts the blasts and keeps where
 * the last went off); plasma bolts hurt a zombie until it dies; a brute takes at least three
 * rockets; walking
 * into a weapon's pickup gives it. A World is big: it is 'static' (made
 * once, in the program's memory), never a local variable on the stack.
 * ============================================================================= */

#include "test_common.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"
#include "game/weapons.h"
#include "game/pickup.h"
#include "game/monster.h"
#include "game/combat.h"   /* combat_level_start: a test level's nav and pickups */

static World g_world;

/* One tick with 'action' newly pressed (and FIRE as given). */
static void press(World *w, Input *in, Action action)
{
    fake_input(in, false, 0.0f);   /* first: it copies 'down' into 'was_down' */
    in->down[action] = in->pressed[action] = true;
    world_update(w, in, GAME_TICK_DT);
    in->down[action] = false;
}

/* Ticks with FIRE held (or not) until 'type' is seen, or 'max_ticks' pass. */
static bool tick_until(World *w, Input *in, bool fire, EventType type, int max_ticks)
{
    for (int t = 0; t < max_ticks; t++) {
        fake_input(in, fire, 0.0f);
        world_update(w, in, GAME_TICK_DT);
        if (saw_event(w, type, -1)) return true;
    }
    return false;
}

/* A fresh game in a room built here: a floor 40 m square, a wall across it
 * 10 m north of the start, the player standing at the middle facing north. */
static World *start_in_room(Uint64 seed)
{
    World *w = &g_world;
    start_game(w, seed, DIFFICULTY_NORMAL);
    Level *l = &w->level;
    level_clear(l);
    level_box(l, vec3(-20, -1, -20), vec3(20, 0, 20), MAT_FLOOR);
    level_box(l, vec3(-20, 0, 10), vec3(20, 6, 11), MAT_WALL);
    l->spawn = vec3(0, 0.05f, 0);
    l->spawn_yaw = 0.0f;
    pmove_spawn(&w->player, l->spawn, l->spawn_yaw);
    combat_level_start(w);   /* its nav; no spawn points, so no monster rises */
    Input in = { 0 };
    run_ticks(w, &in, 30);   /* settle onto the floor */
    w->player.yaw = w->player.prev_yaw = 0.0f;
    w->player.pitch = w->player.prev_pitch = 0.0f;
    return w;
}

/* ---- The Arsenal on its own ------------------------------------------------------ */

static void test_arsenal(void)
{
    Arsenal a;
    weapons_reset(&a);
    CHECK(a.current == WEAPON_SHOTGUN && a.owned[WEAPON_SHOTGUN] && !a.owned[WEAPON_ROCKETS] && !a.owned[WEAPON_PLASMA]);
    CHECK(a.ammo[WEAPON_SHOTGUN] == tune.shells_start && a.ammo[WEAPON_ROCKETS] == 0);
    CHECK(weapons_usable(&a, WEAPON_SHOTGUN) && !weapons_usable(&a, WEAPON_ROCKETS));
    /* Not held: cannot be chosen, and ammo for it is still kept. */
    CHECK(!weapons_select(&a, WEAPON_ROCKETS));
    CHECK(weapons_give_ammo(&a, WEAPON_ROCKETS, 3) && a.ammo[WEAPON_ROCKETS] == 3);
    /* Up to the limit, then refused. */
    CHECK(weapons_give_ammo(&a, WEAPON_SHOTGUN, 100000) && a.ammo[WEAPON_SHOTGUN] == tune.ammo_max[WEAPON_SHOTGUN]);
    CHECK(!weapons_give_ammo(&a, WEAPON_SHOTGUN, 1));
    /* A new, better weapon: held, its ammo added, and it comes up. */
    CHECK(weapons_give(&a, WEAPON_ROCKETS));
    CHECK(a.owned[WEAPON_ROCKETS] && a.ammo[WEAPON_ROCKETS] == SDL_min(3 + tune.weapon_ammo[WEAPON_ROCKETS], tune.ammo_max[WEAPON_ROCKETS]));
    CHECK(a.wanted == WEAPON_ROCKETS && a.lowering);
    /* The same weapon again when its ammo is full: nothing to take. */
    a.ammo[WEAPON_ROCKETS] = tune.ammo_max[WEAPON_ROCKETS];
    CHECK(!weapons_give(&a, WEAPON_ROCKETS));
    /* The things that are pickups, and of which type. */
    PickupType t;
    CHECK(pickup_type_of_thing(THING_WEAPON_PLASMA, &t) && t == PICKUP_WEAPON_PLASMA && pickup_is_weapon(t));
    CHECK(pickup_type_of_thing(THING_CELLS, &t) && t == PICKUP_CELLS && !pickup_is_weapon(t));
    CHECK(pickup_type_of_thing(THING_HEALTH, &t) && t == PICKUP_HEALTH);
    CHECK(!pickup_type_of_thing(THING_EXIT, &t) && !pickup_type_of_thing(THING_MONSTER_SPAWN, &t));
}

/* ---- Whole games ------------------------------------------------------------------- */

/* Each volley takes a shell; with none, FIRE clicks and nothing fires;
 * with rockets held it then gives way to them. */
static void test_shells_and_empty(void)
{
    World *w = start_in_room(3);
    Input in = { 0 };
    const int before = w->arms.ammo[WEAPON_SHOTGUN];
    CHECK(tick_until(w, &in, true, EVT_SHOT_FIRED, 5) && saw_event(w, EVT_SHOT_FIRED, WEAPON_SHOTGUN));
    CHECK(w->arms.ammo[WEAPON_SHOTGUN] == before - 1 && w->gun.shots == 1);
    run_ticks(w, &in, 60);
    w->arms.ammo[WEAPON_SHOTGUN] = 0;
    CHECK(tick_until(w, &in, true, EVT_WEAPON_EMPTY, 5));
    CHECK(w->gun.shots == 1 && !saw_event(w, EVT_SHOT_FIRED, -1));
    CHECK(w->arms.wanted == WEAPON_SHOTGUN);   /* nothing else to go to */
    /* Rockets held: the next click brings them up. */
    w->arms.owned[WEAPON_ROCKETS] = true;
    w->arms.ammo[WEAPON_ROCKETS] = 4;
    CHECK(tick_until(w, &in, true, EVT_WEAPON_EMPTY, 60));
    CHECK(saw_event(w, EVT_WEAPON_SWITCH, WEAPON_ROCKETS) && w->arms.wanted == WEAPON_ROCKETS);
}

/* A number key: down, across, up; no shot meanwhile; then the wheel. */
static void test_switching(void)
{
    World *w = start_in_room(4);
    Input in = { 0 };
    Arsenal *a = &w->arms;
    a->owned[WEAPON_PLASMA] = a->owned[WEAPON_ROCKETS] = true;
    a->ammo[WEAPON_PLASMA] = 50;
    a->ammo[WEAPON_ROCKETS] = 5;
    press(w, &in, ACTION_WEAPON_3);
    CHECK(saw_event(w, EVT_WEAPON_SWITCH, WEAPON_PLASMA) && a->wanted == WEAPON_PLASMA && a->current == WEAPON_SHOTGUN);
    /* Asking again for the one on its way does nothing. */
    press(w, &in, ACTION_WEAPON_3);
    CHECK(!saw_event(w, EVT_WEAPON_SWITCH, -1));
    /* While it changes, FIRE does nothing. */
    const int swap_ticks = (int)SDL_ceilf((tune.weapon_lower_time + tune.weapon_raise_time) / GAME_TICK_DT);
    bool fired_early = false;
    for (int t = 0; t < swap_ticks - 3; t++) {
        fake_input(&in, true, 0.0f);
        world_update(w, &in, GAME_TICK_DT);
        fired_early = fired_early || saw_event(w, EVT_SHOT_FIRED, -1);
    }
    CHECK(!fired_early && a->current == WEAPON_PLASMA);
    CHECK(tick_until(w, &in, true, EVT_SHOT_FIRED, 10) && saw_event(w, EVT_SHOT_FIRED, WEAPON_PLASMA));
    CHECK(a->ammo[WEAPON_PLASMA] == 49);
    /* The wheel: from the plasma rifle on round to the shotgun, and back. */
    run_ticks(w, &in, 30);
    press(w, &in, ACTION_NEXT_WEAPON);
    CHECK(a->wanted == WEAPON_SHOTGUN);
    press(w, &in, ACTION_PREV_WEAPON);
    CHECK(a->wanted == WEAPON_PLASMA);
    press(w, &in, ACTION_PREV_WEAPON);
    CHECK(a->wanted == WEAPON_ROCKETS);
    /* A weapon with no ammo is skipped. */
    a->ammo[WEAPON_SHOTGUN] = 0;
    run_ticks(w, &in, swap_ticks + 2);
    press(w, &in, ACTION_NEXT_WEAPON);
    CHECK(a->wanted == WEAPON_PLASMA);
}

/* A rocket flies north to the wall 10 m away, at its speed, and goes off
 * just in front of it: once. */
static void test_rocket_wall(void)
{
    World *w = start_in_room(5);
    Input in = { 0 };
    Arsenal *a = &w->arms;
    a->owned[WEAPON_ROCKETS] = true;
    a->ammo[WEAPON_ROCKETS] = 3;
    a->current = a->wanted = WEAPON_ROCKETS;
    CHECK(tick_until(w, &in, true, EVT_SHOT_FIRED, 5) && saw_event(w, EVT_SHOT_FIRED, WEAPON_ROCKETS));
    CHECK(a->ammo[WEAPON_ROCKETS] == 2 && a->blasts == 0);
    int flying = -1;
    for (int i = 0; i < PLAYER_SHOT_MAX; i++) flying = a->shots[i].active ? i : flying;
    CHECK(flying >= 0 && a->shots[flying].weapon == WEAPON_ROCKETS);
    int ticks = 0;
    while (a->shots[flying].active && ticks < 600) {
        run_ticks(w, &in, 1);
        ticks++;
        if (a->shots[flying].active) CHECK(a->shots[flying].pos.z < 10.0f);   /* never through the wall */
    }
    CHECK(!a->shots[flying].active && a->blasts == 1);
    CHECK(a->last_blast.z < 10.0f && a->last_blast.z > 10.0f - tune.rocket_blast_back - 0.1f);
    const float expect = 10.0f / tune.rocket_speed / GAME_TICK_DT;   /* ticks to fly 10 m */
    CHECK(SDL_fabsf((float)ticks - expect) <= 3.0f);
    run_ticks(w, &in, 60);
    CHECK(a->blasts == 1);
}

/* Plasma bolts, held down, strike a zombie 6 m ahead in steps of their
 * damage until it dies. */
static void test_plasma_zombie(void)
{
    World *w = start_in_room(6);
    Input in = { 0 };
    Arsenal *a = &w->arms;
    a->owned[WEAPON_PLASMA] = true;
    a->ammo[WEAPON_PLASMA] = 200;
    a->current = a->wanted = WEAPON_PLASMA;
    Monster *m = &w->monsters[0];
    monster_spawn(m, MONSTER_ZOMBIE, vec3_add(w->player.pos, vec3(0, 0, 6.0f)), SDL_PI_F);
    run_ticks(w, &in, 5);
    CHECK(tick_until(w, &in, true, EVT_PLASMA_HIT, 60) && saw_event(w, EVT_PLASMA_HIT, 1));
    const int taken = tune.zombie_health - m->health;
    CHECK(taken > 0 && taken % tune.plasma_damage == 0);
    CHECK(tick_until(w, &in, true, EVT_KILL, 1200) && !monster_alive(m) && w->kills == 1);
    CHECK(a->ammo[WEAPON_PLASMA] < 200 && a->fired[WEAPON_PLASMA] == 200 - a->ammo[WEAPON_PLASMA]);
}

/* Rockets do not make light work of a brute (tuned 2026-11-29): one standing
 * in their way takes at least three to bring down, where any smaller kind
 * falls to one or two. */
static void test_rockets_brute(void)
{
    World *w = start_in_room(8);
    world_cheat_set_immortal(w, true);   /* its blows and charge do not end the test */
    Input in = { 0 };
    Arsenal *a = &w->arms;
    a->owned[WEAPON_ROCKETS] = true;
    a->ammo[WEAPON_ROCKETS] = 20;
    a->current = a->wanted = WEAPON_ROCKETS;
    Monster *m = &w->monsters[0];
    monster_spawn(m, MONSTER_BRUTE, vec3_add(w->player.pos, vec3(0, 0, 7.0f)), SDL_PI_F);
    run_ticks(w, &in, 5);
    CHECK(tick_until(w, &in, true, EVT_KILL, 1200) && !monster_alive(m));
    printf("  a brute fell to %d rocket(s)\n", a->fired[WEAPON_ROCKETS]);
    CHECK(a->fired[WEAPON_ROCKETS] >= 3);
    CHECK(tune.rocket_damage + tune.rocket_hit_damage >= tune.zombie_health);   /* a zombie: one, struck directly */
}

/* Walking into the rocket launcher's pickup gives it, with some rockets;
 * its ammo pickup refuses once the rockets are full. */
static void test_weapon_pickup(void)
{
    World *w = start_in_room(7);
    Input in = { 0 };
    pickups_clear(&w->pickups);
    CHECK(pickup_place(&w->pickups, PICKUP_WEAPON_ROCKETS, w->player.pos) == 0);
    run_ticks(w, &in, 1);
    CHECK(saw_event(w, EVT_PICKUP, PICKUP_WEAPON_ROCKETS) && w->arms.owned[WEAPON_ROCKETS]);
    CHECK(w->arms.ammo[WEAPON_ROCKETS] == tune.weapon_ammo[WEAPON_ROCKETS] && w->arms.wanted == WEAPON_ROCKETS);
    w->arms.ammo[WEAPON_ROCKETS] = tune.ammo_max[WEAPON_ROCKETS];
    CHECK(pickup_place(&w->pickups, PICKUP_ROCKETS, w->player.pos) == 1);
    run_ticks(w, &in, 1);
    CHECK(!saw_event(w, EVT_PICKUP, -1) && pickups3_present(&w->pickups, 1));
    /* Dying takes it all away: back with the shotgun (as in Quake). */
    weapons_reset(&w->arms);
    CHECK(!w->arms.owned[WEAPON_ROCKETS]);
}

/* The levels place the weapons: the rocket launcher on the outpost, the plasma rifle on the station. */
static bool level_has(void (*build)(Level *), ThingType type)
{
    static Level l;   /* big: in the program's memory, not on the stack */
    build(&l);
    for (int i = 0; i < l.thing_count; i++) {
        if (l.things[i].type == type) return true;
    }
    return false;
}

static void test_levels_place_weapons(void)
{
    CHECK(level_has(level_build_outpost, THING_WEAPON_ROCKETS) && level_has(level_build_outpost, THING_SHELLS));
    CHECK(level_has(level_build_station, THING_WEAPON_PLASMA) && level_has(level_build_station, THING_CELLS));
    CHECK(level_has(level_build_forest, THING_SHELLS) && level_has(level_build_forest, THING_ROCKETS));   /* not only what is carried in */
}

int main(void)
{
    printf("test_weapons\n");
    test_arsenal();
    test_shells_and_empty();
    test_switching();
    test_rocket_wall();
    test_plasma_zombie();
    test_rockets_brute();
    test_weapon_pickup();
    test_levels_place_weapons();
    return test_finish();
}
