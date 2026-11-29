/* =============================================================================
 * tests/test_door.c: doors and keycards (game/door.h), run headless
 *
 * In a small room built here (a floor, a wall with one doorway, a door in
 * it): a closed door stops traces (a point, a box, a shot) and an open one
 * lets them by, and one half open is solid only where its slab now is; a
 * plain door opens for the player and for a monster that comes near, stays
 * open a while, then closes, with its events; a locked door stays shut
 * without its key (and says so once a visit), opens with it, never for a
 * monster, and never closes on a body; keycards are taken once; the
 * monsters' walking map passes a plain door but not a locked one. Then the
 * campaign's levels: each has doors, its locked doors' keycards lie on
 * floors the player can walk to from the start, no key is held at a
 * level's start, and the demo bot walks through a door. The bot's own way
 * (game/bot_way.h) crosses a locked door over a bridge and goes round a
 * barrel; by its own play the bot picks up each level's keycard (TD-019)
 * and, holding the station's blue key, takes the locked door to the exit.
 * Last, the look: a door's slab is lifted from its material's colour and
 * has a faint light of its own, with a trim glowing in its key's colour.
 * A World is big: 'static', in the program's memory, not on the stack.
 * ============================================================================= */

#include "test_common.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"
#include "game/combat.h"
#include "game/bot_way.h"
#include "game/demo_bot.h"
#include "game/door.h"
#include "game/door_draw.h"
#include "game/objective.h"
#include "game/pmove.h"

static World g_world;

/* The room: a floor 20 m square, a wall across it at z = 0 with a doorway
 * (x -1..1, 3 m high) and a door in it that rises 3 m to open. */
static World *door_room(KeyColor key)
{
    World *w = &g_world;
    start_game(w, 3, DIFFICULTY_NORMAL);
    world_cheat_set_immortal(w, true);
    Level *l = &w->level;
    level_clear(l);
    level_box(l, vec3(-10, -1, -10), vec3(10, 0, 10), MAT_FLOOR);
    level_box(l, vec3(-10, 0, -0.5f), vec3(-1, 4, 0.5f), MAT_WALL);
    level_box(l, vec3(1, 0, -0.5f), vec3(10, 4, 0.5f), MAT_WALL);
    level_box(l, vec3(-1, 3, -0.5f), vec3(1, 4, 0.5f), MAT_WALL);
    level_door(l, vec3(-1, 0, -0.2f), vec3(1, 3, 0.2f), vec3(0, 3, 0), key, MAT_HULL);
    l->spawn = vec3(0, 0.05f, -8);
    level_route(l, 0, 8, 1.0f, false);   /* the played part (the nav's grid) reaches past the wall */
    level_index(l);
    nav_build(&w->nav, l);
    SDL_memset(w->monsters, 0, sizeof w->monsters);
    pickups_clear(&w->pickups);
    doors_start(w);
    pmove_spawn(&w->player, l->spawn, 0.0f);
    return w;
}

/* Puts the player's feet at (x, z) just over the room's floor, still. */
static void put_player(World *w, float x, float z)
{
    pmove_spawn(&w->player, vec3(x, 0.02f, z), 0.0f);
}

/* Runs the doors' rules for 'seconds'; counts the ticks that had an event of 'type'. */
static int run_doors(World *w, float seconds, EventType type)
{
    int seen = 0;
    for (int t = 0; t < (int)(seconds * (float)GAME_TICK_RATE); t++) {
        events_clear(&w->events);
        doors_tick(w, GAME_TICK_DT);
        seen += saw_event(w, type, -1) ? 1 : 0;
    }
    return seen;
}

/* A point moved from (x, y, -3) to (x, y, 3): through the doorway at height y. */
static Trace3 through(const World *w, float y)
{
    Trace3 t;
    level_trace(&w->level, vec3(0, y, -3), vec3(0, y, 3), vec3(0, 0, 0), &t);
    return t;
}

static void test_traces(void)
{
    World *w = door_room(KEY_NONE);
    Trace3 t = through(w, 1.0f);
    CHECK(t.fraction < 1.0f && t.hit == LEVEL_DOOR_HIT && t.normal.z < -0.9f);
    CHECK(level_hit_material(&w->level, t.hit) == MAT_HULL && level_hit_material(&w->level, 0) == MAT_FLOOR);
    CHECK(level_point_solid(&w->level, vec3(0, 1, 0), 0.0f));
    CHECK(!level_box_fits(&w->level, vec3(0, 1.0f, 0), pmove_half(false)));   /* a body in the doorway: in the slab */
    door_set_open(&w->level, 0, 0.5f);   /* the slab from 1.5 m to 4.5 m up */
    CHECK(through(w, 1.0f).fraction >= 1.0f && through(w, 2.0f).fraction < 1.0f);
    CHECK(!level_point_solid(&w->level, vec3(0, 1, 0), 0.0f) && level_point_solid(&w->level, vec3(0, 2, 0), 0.0f));
    door_set_open(&w->level, 0, 1.0f);
    CHECK(through(w, 1.0f).fraction >= 1.0f && through(w, 2.5f).fraction >= 1.0f);
    Trace3 box;   /* the player's box walks through */
    level_trace(&w->level, vec3(0, 0.95f, -3), vec3(0, 0.95f, 3), pmove_half(false), &box);
    CHECK(box.fraction >= 1.0f && !box.start_solid);
}

static void test_plain_door(void)
{
    World *w = door_room(KEY_NONE);
    const Door3 *d = &w->level.doors.doors[0];
    CHECK(run_doors(w, 1.0f, EVT_DOOR_OPEN) == 0 && d->open == 0.0f);   /* the player far off */
    put_player(w, 0.0f, -2.5f);
    CHECK(run_doors(w, 1.0f, EVT_DOOR_OPEN) == 1 && d->open >= 1.0f);
    CHECK(through(w, 1.0f).fraction >= 1.0f);
    put_player(w, 0.0f, -8.0f);   /* walks away: open a while yet, then shut */
    CHECK(run_doors(w, tune.door_hold_time - 0.2f, EVT_DOOR_CLOSE) == 0 && d->open >= 1.0f);
    CHECK(run_doors(w, 1.5f, EVT_DOOR_CLOSE) == 1 && d->open == 0.0f);
    CHECK(through(w, 1.0f).fraction < 1.0f);
    /* A monster near it opens it too. */
    monster_spawn(&w->monsters[0], MONSTER_ZOMBIE, vec3(0, 0, 2.5f), SDL_PI_F);
    CHECK(monster_alive(&w->monsters[0]));
    CHECK(run_doors(w, 1.0f, EVT_DOOR_OPEN) == 1 && d->open >= 1.0f);
}

static void test_locked_door(void)
{
    World *w = door_room(KEY_BLUE);
    const Door3 *d = &w->level.doors.doors[0];
    put_player(w, 0.0f, -1.4f);   /* right up to it */
    events_clear(&w->events);
    doors_tick(w, GAME_TICK_DT);
    CHECK(saw_event(w, EVT_DOOR_LOCKED, KEY_BLUE) && w->doors.message == DOOR_MSG_NEED_KEY && w->doors.message_key == KEY_BLUE);
    CHECK(run_doors(w, 2.0f, EVT_DOOR_LOCKED) == 0 && d->open == 0.0f);   /* said once a visit; shut */
    put_player(w, 0.0f, -8.0f);
    run_doors(w, 0.2f, EVT_DOOR_OPEN);
    put_player(w, 0.0f, -1.4f);
    CHECK(run_doors(w, 0.5f, EVT_DOOR_LOCKED) == 1);   /* a new visit is told again */
    w->doors.keys[KEY_RED] = true;   /* the wrong key */
    CHECK(run_doors(w, 1.0f, EVT_DOOR_OPEN) == 0 && d->open == 0.0f);
    /* No monster opens it. */
    monster_spawn(&w->monsters[0], MONSTER_ZOMBIE, vec3(0, 0, 1.5f), SDL_PI_F);
    put_player(w, 0.0f, -8.0f);
    CHECK(run_doors(w, 1.0f, EVT_DOOR_OPEN) == 0 && d->open == 0.0f);
    w->monsters[0].active = false;
    /* The blue keycard, lying in the room: taken once, then the door opens. */
    level_keycard(&w->level, KEY_BLUE, vec3(4, 0, -4));
    put_player(w, 4.0f, -4.0f);
    events_clear(&w->events);
    doors_tick(w, GAME_TICK_DT);
    CHECK(saw_event(w, EVT_KEY_PICKUP, KEY_BLUE) && w->doors.keys[KEY_BLUE] && w->doors.message == DOOR_MSG_GOT_KEY);
    CHECK(run_doors(w, 1.0f, EVT_KEY_PICKUP) == 0);
    put_player(w, 0.0f, -2.5f);
    CHECK(run_doors(w, 1.0f, EVT_DOOR_OPEN) == 1 && d->open >= 1.0f && doors_may_pass(w, 0));
}

/* A door that may not stay open (its key gone) with the player in its
 * doorway: it comes down only as far as the head, and backs up. */
static void test_never_crushes(void)
{
    World *w = door_room(KEY_YELLOW);
    w->doors.keys[KEY_YELLOW] = true;
    put_player(w, 0.0f, 0.0f);
    run_doors(w, 1.0f, EVT_DOOR_OPEN);
    CHECK(w->level.doors.doors[0].open >= 1.0f);
    w->doors.keys[KEY_YELLOW] = false;
    float lowest = 1.0f;
    bool fits = true;
    for (int t = 0; t < GAME_TICK_RATE * 8; t++) {
        doors_tick(w, GAME_TICK_DT);
        lowest = SDL_min(lowest, w->level.doors.doors[0].open);
        fits = fits && level_box_fits(&w->level, pmove_centre(w->player.pos, false), pmove_half(false));
    }
    printf("  a door coming down on the player stops at %.2f open\n", (double)lowest);
    CHECK(fits && lowest > 0.5f && lowest < 0.95f);
}

/* The walking map: from one side of the wall to the other through a plain door, never a locked one. */
static void test_nav(void)
{
    for (int k = 0; k < 2; k++) {
        World *w = door_room(k == 0 ? KEY_NONE : KEY_RED);
        const int from = nav3d_find(&w->nav, vec3(0, 0, -5), 1.0f), to = nav3d_find(&w->nav, vec3(0, 0, 5), 1.0f);
        CHECK(from >= 0 && to >= 0);
        if (from < 0 || to < 0) continue;
        nav3d_flow(&w->nav, to);
        CHECK(k == 0 ? nav3d_walk(&w->nav, from) < NAV3D_FAR : nav3d_walk(&w->nav, from) >= NAV3D_FAR);
    }
}

/* Builds campaign level 'n' as the campaign does. */
static World *campaign(int n)
{
    World *w = &g_world;
    start_game(w, 7, DIFFICULTY_NORMAL);
    world_cheat_set_immortal(w, true);
    w->doors.keys[KEY_RED] = true;   /* held from before: a new level takes it away */
    w->campaign.level = n;
    campaign_build_level(w);
    combat_level_start(w);
    nav_build_step(&w->nav, &w->level, w->nav.build_steps);   /* the walking map whole now, not over the first ticks */
    return w;
}

/* Every level: doors; a locked one, its keycard on a floor the start can walk to; no key held. */
static void test_levels(void)
{
    for (int n = 0; n < campaign_level_count(); n++) {
        World *w = campaign(n);
        const Level *l = &w->level;
        int locked = 0;
        for (int k = 0; k < l->doors.count; k++) {
            const Door3 *d = &l->doors.doors[k];
            CHECK(d->open == 0.0f && vec3_length(d->slide) > 0.5f);
            if (d->key == KEY_NONE) continue;
            locked++;
            int cards = 0;
            for (int i = 0; i < l->thing_count; i++) {
                const LevelThing *t = &l->things[i];
                if (door_key_of_thing(t->type) != (KeyColor)d->key) continue;
                cards++;
                const Vec3 half = pmove_half(false);
                CHECK(level_box_fits(l, vec3(t->pos.x, t->pos.y + half.y + 0.05f, t->pos.z), half));
                CHECK(level_point_solid(l, vec3(t->pos.x, t->pos.y - 0.1f, t->pos.z), 0.0f));
                const int from = nav3d_find(&w->nav, vec3(l->spawn.x, l->spawn.y - 0.05f, l->spawn.z), 1.0f);
                const int to = nav3d_find(&w->nav, t->pos, 1.0f);
                CHECK(from >= 0 && to >= 0);
                if (from >= 0 && to >= 0) {
                    nav3d_flow(&w->nav, to);
                    CHECK(nav3d_walk(&w->nav, from) < NAV3D_FAR);   /* reached with no key (the nav never passes a locked door) */
                }
            }
            CHECK(cards == 1);
        }
        printf("  level %d: %d doors, %d locked\n", n + 1, l->doors.count, locked);
        CHECK(l->doors.count >= 2 && locked >= 1);
        for (int c = 0; c < KEY_COUNT; c++) CHECK(!w->doors.keys[c]);
    }
}

/* True if the player's middle is inside a doorway: within a door's closed slab, seen from above. */
static bool in_doorway(const World *w)
{
    const Vec3 p = w->player.pos;
    for (int k = 0; k < w->level.doors.count; k++) {
        const Brush3 *s = &w->level.doors.doors[k].mover.shape;
        if (p.x >= s->mins.x && p.x <= s->maxs.x && p.z >= s->mins.z && p.z <= s->maxs.z) return true;
    }
    return false;
}

/* The demo bot walks each level's route (its monsters cleared away, so it
 * never stops to fight) and through a doorway on its way: the door opened
 * for it and let it by. */
static void test_bot_doors(void)
{
    for (int n = 0; n < campaign_level_count(); n++) {
        World *w = campaign(n);
        SDL_memset(w->monsters, 0, sizeof w->monsters);   /* none to stop and fight: it walks its route */
        Input in = { 0 };
        bool through = false;
        int t = 0;
        for (; t < GAME_TICK_RATE * 90 && !through; t++) {
            demo_bot_input(w, &in, (Uint64)t);
            world_update(w, &in, GAME_TICK_DT);
            through = in_doorway(w);
        }
        printf("  level %d: the bot walked through a doorway after %.1f s\n", n + 1, (double)t / (double)GAME_TICK_RATE);
        CHECK(through && w->phase == PHASE_PLAYING);
    }
}

/* The door room's door drawn: how many of its vertices glow as 'glow' in 'c'. */
static int count_glowing(const Depth3Vertex *v, Uint32 count, float glow, Color c)
{
    int n = 0;
    for (Uint32 i = 0; i < count; i++) {
        if (SDL_fabsf(v[i].emissive - glow) < 1e-5f && SDL_fabsf(v[i].r - c.r) < 1e-5f && SDL_fabsf(v[i].b - c.b) < 1e-5f) n++;
    }
    return n;
}

/* A door of a dark material reads in the dark: its slab (the first box
 * drawn) is lighter than the material and glows faintly; its trim glows in
 * the key's colour; with the three tunings at 0 the slab is the material. */
static void test_door_look(void)
{
    static Depth3Vertex buffer[4096];
    World *w = door_room(KEY_NONE);
    w->level.doors.doors[0].material = MAT_TRIM;   /* the darkest door material */
    const Color dark = material_def(MAT_TRIM)->albedo;
    Depth3 d;
    depth3_begin_collect(&d, buffer, 4096);
    CHECK(depth3_begin(&d, NULL));
    doors_draw(&d, w, 0.0f);
    CHECK(d.count > 36 && d.dropped == 0);
    CHECK(SDL_fabsf(buffer[0].emissive - tune.door_body_glow) < 1e-5f && tune.door_body_glow > 0.0f);
    CHECK(buffer[0].r + buffer[0].g + buffer[0].b > (dark.r + dark.g + dark.b) * 1.5f);
    CHECK(count_glowing(buffer, d.count, tune.door_trim_glow, door_key_color(KEY_NONE)) >= 2 * 4 * 36);   /* 4 trim boxes a face */
    const float lift = tune.door_body_lift, glow = tune.door_body_glow;   /* put back at the end */
    tune.door_body_lift = 0.0f;
    tune.door_body_glow = 0.0f;
    depth3_begin_collect(&d, buffer, 4096);
    CHECK(depth3_begin(&d, NULL));
    doors_draw(&d, w, 0.0f);
    CHECK(SDL_fabsf(buffer[0].r - dark.r) < 1e-5f && buffer[0].emissive == 0.0f);
    tune.door_body_lift = lift;
    tune.door_body_glow = glow;
}

/* The bot's way (game/bot_way.h) in the room: no way through the locked
 * door until a bridge crosses it, and then the steps lead over it; a
 * barrel in the straight way is gone round, and blocks the straight line. */
static void test_bot_way(void)
{
    World *w = door_room(KEY_RED);
    const Nav3d *n = &w->nav;
    const int from = nav3d_find(n, vec3(0, 0, -5), 1.0f), to = nav3d_find(n, vec3(0, 0, 5), 1.0f);
    const int a = nav3d_find(n, vec3(0, 0, -1.2f), 1.0f), b = nav3d_find(n, vec3(0, 0, 1.2f), 1.0f);
    CHECK(from >= 0 && to >= 0 && a >= 0 && b >= 0);
    if (from < 0 || to < 0 || a < 0 || b < 0) return;
    CHECK(bot_way_walk(n, NULL, to, from) >= NAV3D_FAR);
    static BotWayExtras x;   /* static: zeroed, and kept off the stack */
    x.bridge_count = 1;
    x.bridge_a[0] = a;
    x.bridge_b[0] = b;
    x.bridge_cost[0] = 2.4f;
    const float walk = bot_way_walk(n, &x, to, from);
    CHECK(walk > 9.0f && walk < 13.0f);
    int u = from, steps = 0;
    while (u != to && u >= 0 && steps < 100) {
        u = bot_way_next(n, &x, to, u);
        steps++;
    }
    CHECK(u == to);
    /* A barrel on the straight way from (0, -8) to (0, -3): the way goes round its square. */
    x.bridge_count = 0;
    x.barrel_count = 1;
    x.barrels[0] = vec3(0, 0, -5.5f);
    x.barrel_reach = 0.9f;
    const int south = nav3d_find(n, vec3(0, 0, -8), 1.0f), north = nav3d_find(n, vec3(0, 0, -3), 1.0f);
    CHECK(south >= 0 && north >= 0);
    if (south < 0 || north < 0) return;
    bool clear = true;
    for (u = south, steps = 0; u != north && u >= 0 && steps < 100; steps++) {
        u = bot_way_next(n, &x, north, u);
        if (u < 0) break;
        const Vec3 p = nav3d_pos(n, u);
        clear = clear && (SDL_fabsf(p.x) > 0.9f || SDL_fabsf(p.z + 5.5f) > 0.9f);
    }
    CHECK(u == north && clear);
    CHECK(bot_way_walk(n, &x, north, south) < 7.0f);   /* round it, not a long way off */
    CHECK(!bot_way_clear(&x, vec3(0, 0, -8), vec3(0, 0, -3)) && bot_way_clear(&x, vec3(2, 0, -8), vec3(2, 0, -3)));
}

/* TD-019: on every level, its monsters cleared away, the bot goes and
 * picks the keycard up by its own play. */
static void test_bot_takes_keys(void)
{
    for (int n = 0; n < campaign_level_count(); n++) {
        World *w = campaign(n);
        SDL_memset(w->monsters, 0, sizeof w->monsters);
        KeyColor key = KEY_NONE;
        for (int i = 0; i < w->level.thing_count && key == KEY_NONE; i++) key = door_key_of_thing(w->level.things[i].type);
        CHECK(key != KEY_NONE);
        if (key == KEY_NONE) continue;
        Input in = { 0 };
        int t = 0;
        for (; t < GAME_TICK_RATE * 150 && !w->doors.keys[key]; t++) {
            demo_bot_input(w, &in, (Uint64)t);
            world_update(w, &in, GAME_TICK_DT);
        }
        printf("  level %d: the bot took the %s key after %.1f s\n", n + 1, door_key_name(key), (double)t / (double)GAME_TICK_RATE);
        CHECK(w->doors.keys[key] && w->phase == PHASE_PLAYING);
    }
}

/* Holding the station's blue key, just south of the locked middle door
 * with the exit open, the bot takes that door (the short way) to the exit. */
static void test_bot_passes_locked(void)
{
    World *w = campaign(1);
    SDL_memset(w->monsters, 0, sizeof w->monsters);
    w->doors.keys[KEY_BLUE] = true;
    objective_force_done(w);
    pmove_spawn(&w->player, vec3(0, 0.05f, 5.0f), 0.0f);
    int locked = -1;
    for (int k = 0; k < w->level.doors.count; k++) {
        if (w->level.doors.doors[k].key == KEY_BLUE) locked = k;
    }
    CHECK(locked >= 0);
    if (locked < 0) return;
    const Brush3 *s = &w->level.doors.doors[locked].mover.shape;
    Input in = { 0 };
    bool through = false, left = false;
    int t = 0;
    for (; t < GAME_TICK_RATE * 30 && !left; t++) {
        demo_bot_input(w, &in, (Uint64)t);
        world_update(w, &in, GAME_TICK_DT);
        const Vec3 p = w->player.pos;
        through = through || (p.x >= s->mins.x && p.x <= s->maxs.x && p.z >= s->mins.z && p.z <= s->maxs.z);
        left = saw_event(w, EVT_LEVEL_EXIT, 2);
    }
    printf("  the bot took the locked door to the exit: %s, after %.1f s\n", through && left ? "yes" : "no",
           (double)t / (double)GAME_TICK_RATE);
    CHECK(through && left);
}

int main(void)
{
    printf("test_door\n");
    test_traces();
    test_plain_door();
    test_locked_door();
    test_never_crushes();
    test_nav();
    test_levels();
    test_bot_doors();
    test_door_look();
    test_bot_way();
    test_bot_takes_keys();
    test_bot_passes_locked();
    return test_finish();
}
