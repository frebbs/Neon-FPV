/* =============================================================================
 * tests/test_fx.c: blasts, barrels and fires (game/explosion.c, game/barrel.c),
 * run headless
 *
 * A blast's damage falls off with the distance and a wall shelters what is
 * behind it; the player's own blast hurts them less and throws them; a
 * barrel shot until its health runs out goes off a moment later, and a row
 * of barrels goes off one by one (a chain); a barrel stops pellets and the
 * player cannot walk through it; the levels' barrels stand on their floors,
 * clear of the walls; a lava brush gets its fires.
 * A Level and a World are big: they are 'static' (in the program's memory,
 * made once), never local variables on the stack.
 * ============================================================================= */

#include "test_common.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"
#include "game/combat.h"
#include "game/explosion.h"

static World g_world;

/* A fresh game on a flat floor 60 m square (no monsters, no spawn points),
 * the player at the south end, facing north. 'wall': a wall across the
 * middle (z 0 .. 0.5). */
static World *start_flat(bool wall)
{
    World *w = &g_world;
    start_game(w, 7, DIFFICULTY_NORMAL);
    Level *l = &w->level;
    level_clear(l);
    level_box(l, vec3(-30, -1, -30), vec3(30, 0, 30), MAT_FLOOR);
    if (wall) level_box(l, vec3(-30, 0, 0), vec3(30, 6, 0.5f), MAT_WALL);
    l->spawn = vec3(0, 0.05f, -25);
    l->spawn_yaw = 0.0f;
    pmove_spawn(&w->player, l->spawn, l->spawn_yaw);
    combat_level_start(w);
    for (int i = 0; i < MONSTER_MAX; i++) w->monsters[i].active = false;
    w->zombie_clock = 1.0e6f;   /* no zombie rises in the middle of a test */
    return w;
}

/* A brute (plenty of health, so it lives to show the damage) standing at (x, z). */
static Monster *place(World *w, int slot, float x, float z)
{
    Monster *m = &w->monsters[slot];
    monster_spawn(m, MONSTER_BRUTE, vec3(x, 0.0f, z), 0.0f);
    return m;
}

/* Nearer takes more; beyond the radius takes nothing; a kill counts. */
static void test_falloff(void)
{
    World *w = start_flat(false);
    Monster *near = place(w, 0, 0, 2), *far = place(w, 1, 0, 6), *out = place(w, 2, 0, 15);
    const int full = near->health;
    explosion_blast(w, vec3(0, 1, 0), 8.0f, 80.0f, BLAST_BARREL);
    const int lost_near = full - near->health, lost_far = full - far->health;
    CHECK(lost_near > lost_far && lost_far > 0);
    CHECK(out->health == full);
    CHECK(near->knock.z > 0.0f);   /* pushed away from the heart (north of it) */
    bool heard = false;
    for (int i = 0; i < w->events.count; i++) heard = heard || w->events.items[i].type == EVT_EXPLOSION;
    CHECK(heard && w->shake.trauma >= 0.0f);
    /* Enough damage kills, and the kill is scored. */
    explosion_blast(w, vec3(0, 1, 0), 8.0f, 5000.0f, BLAST_BARREL);
    CHECK(!monster_alive(near) && w->kills >= 1 && w->score > 0);
}

/* The same blast behind a wall: the monster beyond it is untouched. */
static void test_wall_shelters(void)
{
    World *w = start_flat(true);
    Monster *open = place(w, 0, 3, -3), *behind = place(w, 1, 0, 3);
    const int full = behind->health;
    explosion_blast(w, vec3(0, 1, -1.5f), 8.0f, 80.0f, BLAST_BARREL);
    CHECK(open->health < full);
    CHECK(behind->health == full);
}

/* The player's own blast hurts half as much as a barrel's, and throws them. */
static void test_player_blast(void)
{
    World *w = start_flat(false);
    const Vec3 at = vec3_add(w->player.pos, vec3(0, 1, 2));
    const int before = w->vitals.health;
    explosion_blast(w, at, 6.0f, 40.0f, BLAST_PLAYER);
    const int own = before - w->vitals.health;
    CHECK(own > 0 && w->player.vel.z < 0.0f && w->player.vel.y > 0.0f);
    vitals_reset(&w->vitals);
    w->protect_time = 0.0f;
    explosion_blast(w, at, 6.0f, 40.0f, BLAST_BARREL);
    const int theirs = before - w->vitals.health;
    CHECK(theirs > own);
}

/* A row of barrels 3 m apart: hurting the first sets it off after its
 * fuse, then each of the others in turn, a moment apart (a chain). */
static void test_barrel_chain(void)
{
    World *w = start_flat(false);
    Input in = { 0 };
    Hazards3 *h = &w->hazards.barrels;   /* the engine's pool (systems/hazards3d.h): empty on the flat floor */
    for (int i = 0; i < 4; i++) CHECK(hazards3_add(h, vec3(-6.0f + 3.0f * (float)i, 0, 10), 0) == i);
    hazards3_hurt(h, 0, tune.barrel_health - 1);
    CHECK(!h->barrels[0].lit);   /* not enough yet */
    hazards3_hurt(h, 0, 1);
    CHECK(h->barrels[0].lit && h->barrels[0].fuse > 0.0f);
    int gone_at[4] = { -1, -1, -1, -1 };
    for (int t = 0; t < 600; t++) {
        fake_input(&in, false, 0.0f);
        world_update(w, &in, GAME_TICK_DT);
        for (int i = 0; i < 4; i++) {
            if (gone_at[i] < 0 && !h->barrels[i].active) gone_at[i] = t;
        }
    }
    for (int i = 0; i < 4; i++) CHECK(gone_at[i] >= 0);
    for (int i = 1; i < 4; i++) CHECK(gone_at[i] > gone_at[i - 1]);   /* one after another, not all at once */
}

/* A barrel stops the pellets that meet it (and takes their damage), and
 * the player walking into it is held out of it. */
static void test_barrel_solid(void)
{
    World *w = start_flat(false);
    Input in = { 0 };
    const Vec3 at = vec3_add(w->player.pos, vec3(0, 0, 3));
    Hazards3 *h = &w->hazards.barrels;
    CHECK(hazards3_add(h, at, 0) == 0);
    h->barrels[0].health = 1000;
    run_ticks(w, &in, 20);
    w->player.yaw = w->player.prev_yaw = 0.0f;
    w->player.pitch = w->player.prev_pitch = 0.25f;   /* a little down: at the barrel's middle */
    fake_input(&in, true, 0.0f);
    world_update(w, &in, GAME_TICK_DT);
    int stopped = 0;
    for (int i = 0; i < w->last_volley.count; i++) stopped += w->last_volley.pellets[i].end.z < at.z ? 1 : 0;
    CHECK(stopped > 0 && h->barrels[0].health < 1000);
    /* Walk north into it for two seconds: the feet stay south of it. */
    for (int t = 0; t < 120; t++) {
        in = (Input){ 0 };
        in.move_y = -1.0f;   /* forward */
        world_update(w, &in, GAME_TICK_DT);
    }
    CHECK(w->player.pos.z < at.z - tune.barrel_half_width);
}

/* Every level's barrels stand on a floor and clear of the walls; lava has fires. */
static void test_level_barrels(void)
{
    void (*builds[])(Level *) = { level_build_outpost, level_build_station, level_build_hangar };
    for (int b = 0; b < 3; b++) {
        World *w = start_flat(false);
        builds[b](&w->level);
        level_index(&w->level);
        hazards_start(w);
        int fires = 0;
        for (int i = 0; i < FIRE_MAX; i++) fires += w->hazards.fires[i].active ? 1 : 0;
        CHECK(fires > 0);
        for (int i = 0; i < w->hazards.barrels.count; i++) {
            const Barrel3 *br = &w->hazards.barrels.barrels[i];
            if (!br->active) continue;
            const float hw = tune.barrel_half_width, h = tune.barrel_height;
            const bool fits = level_box_fits(&w->level, vec3_add(br->pos, vec3(0, h * 0.5f + 0.05f, 0)), vec3(hw, h * 0.5f, hw));
            Trace3 t;
            const Vec3 foot = vec3_add(br->pos, vec3(0, 0.3f, 0));
            level_trace(&w->level, foot, vec3_add(foot, vec3(0, -0.6f, 0)), vec3(0, 0, 0), &t);
            if (!fits || t.fraction >= 1.0f) SDL_Log("level %d barrel %d at %.1f %.1f %.1f: fits %d floor %d", b, i,
                                                    (double)br->pos.x, (double)br->pos.y, (double)br->pos.z, fits, t.fraction < 1.0f);
            CHECK(fits && t.fraction < 1.0f);
        }
    }
}

int main(void)
{
    printf("test_fx\n");
    test_falloff();
    test_wall_shelters();
    test_player_blast();
    test_barrel_chain();
    test_barrel_solid();
    test_level_barrels();
    return test_finish();
}
