/* =============================================================================
 * tests/test_level.c: the outpost, the level the game is played in, run headless
 *
 * game/level_outpost.c builds it: it must fit its arrays, start the player
 * standing on the ground clear of the lava, stand every thing on a floor
 * with room round it, stay inside the 3D pass's budget, paint a planet's
 * sky, and be walkable: a walk round it (the TOUR below, steered as
 * game/demo_bot.c steers) reaches every leg's end, climbs the tower's
 * stairs, crosses the walkway and the roof, goes up the mesa's ramp and
 * over the bridge, and never touches the lava. The tour walks the Level
 * alone, with no World to run the doors' rules (game/door.h): its doors are
 * set open (tests/test_door.c tries them shut, and tests/test_campaign.c
 * walks every route with the doors working).
 * A Level is big (its brushes): 'static', in the program's memory, not on
 * the stack.
 * ============================================================================= */

#include "test_common.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"
#include "render3d/depth3d.h"
#include "game/level_draw.h"
#include "game/door.h"   /* door_set_open */
#include "game/pmove.h"

static Level g_level;

/* A box of half size 'half' standing with its bottom at 'feet': room for
 * it, and something solid just under its middle. */
static bool stands(const Level *l, Vec3 feet, Vec3 half)
{
    const Vec3 centre = vec3(feet.x, feet.y + half.y + 0.02f, feet.z);
    return level_box_fits(l, centre, half) && level_point_solid(l, vec3(feet.x, feet.y - 0.1f, feet.z), 0.0f);
}

/* It builds whole, with lights and things, under a planet's sky; it is the
 * level a game is played in. */
static void test_builds(void)
{
    level_build_outpost(&g_level);
    const Level *l = &g_level;
    CHECK(l->dropped == 0);
    CHECK(l->brush_count > 200 && l->brush_count < LEVEL_MAX_BRUSHES);
    CHECK(l->light_count > 16 && l->light_count <= LEVEL_MAX_LIGHTS);
    CHECK(l->look.sky == LEVEL_SKY_ATMOSPHERE && l->look.planet_radius > 0.0f && l->look.fog_density > 0.0f);
    bool lava = false;
    for (int i = 0; i < l->brush_count; i++) lava = lava || material_def(l->brushes[i].material)->lava;
    CHECK(lava);
    static Level play;
    level_build_play(&play);
    CHECK(play.brush_count == l->brush_count && play.look.sky == LEVEL_SKY_ATMOSPHERE);
}

/* The player starts in open air just over the ground, settles onto it and
 * is nowhere near the lava. */
static void test_spawn(void)
{
    const Level *l = &g_level;
    const Vec3 half = pmove_half(false);
    CHECK(level_box_fits(l, pmove_centre(l->spawn, false), half));
    CHECK(stands(l, vec3(l->spawn.x, 0.0f, l->spawn.z), half));
    CHECK(!level_box_touches_lava(l, pmove_centre(l->spawn, false), half, 5.0f));
    Player p;
    SDL_memset(&p, 0, sizeof p);
    pmove_spawn(&p, l->spawn, l->spawn_yaw);
    const MoveCmd none = { 0 };
    for (int i = 0; i < GAME_TICK_RATE; i++) pmove_tick(&p, l, &none, GAME_TICK_DT);
    CHECK(p.on_ground && !p.in_lava && SDL_fabsf(p.pos.y) < 0.01f);
}

/* Every thing stands on a floor with room round it: a monster the
 * player's size, a pickup half a metre each way. Monsters may rise in
 * at least six places, some far from the start. */
static void test_things(void)
{
    const Level *l = &g_level;
    int monsters = 0, far = 0, health = 0, armour = 0;
    for (int i = 0; i < l->thing_count; i++) {
        const LevelThing *t = &l->things[i];
        if (t->type == THING_TERMINAL || t->type == THING_BEACON) continue;   /* solid themselves: tests/test_objective.c */
        const bool monster = t->type == THING_MONSTER_SPAWN;
        const Vec3 half = monster ? pmove_half(false) : vec3(0.25f, 0.25f, 0.25f);
        if (!stands(l, t->pos, half)) fprintf(stderr, "thing %d at (%.1f, %.1f, %.1f) does not stand\n", i, (double)t->pos.x, (double)t->pos.y, (double)t->pos.z);
        CHECK(stands(l, t->pos, half));
        CHECK(!level_box_touches_lava(l, vec3_add(t->pos, vec3(0, half.y, 0)), half, 1.0f));
        monsters += monster;
        far += monster && vec3_length(vec3_sub(t->pos, l->spawn)) > 40.0f;
        health += t->type == THING_HEALTH;
        armour += t->type == THING_ARMOUR_GREEN || t->type == THING_ARMOUR_YELLOW;
    }
    CHECK(monsters >= 6 && far >= 3 && health >= 2 && armour >= 2);
}

/* The fissure is open above its lava and solid below; the bridge holds. */
static void test_fissure(void)
{
    const Level *l = &g_level;
    CHECK(!level_point_solid(l, vec3(20, -0.6f, -3), 0.0f));
    CHECK(level_point_solid(l, vec3(20, -1.4f, -3), 0.0f));
    CHECK(level_box_touches_lava(l, vec3(20, -1.2f + 0.9f, -3), pmove_half(false), 0.05f));
    CHECK(stands(l, vec3(34, 0, -3), pmove_half(false)));
    CHECK(!level_box_touches_lava(l, pmove_centre(vec3(34, 0, -3), false), pmove_half(false), 0.05f));
}

/* The level and the sky drawn from the start fit one frame of the 3D pass
 * with most of it left for the monsters and effects. */
static void test_budget(void)
{
    const Level *l = &g_level;
    static Depth3Vertex buffer[DEPTH3_MAX_VERTICES];
    static Depth3 d;
    depth3_begin_collect(&d, buffer, DEPTH3_MAX_VERTICES);
    CHECK(depth3_begin(&d, NULL));
    level_draw_sky(&d, l->spawn);
    level_draw(&d, l);
    const Uint32 triangles = d.count / 3;
    printf("  the outpost: %d brushes, %d lights, %u triangles\n", l->brush_count, l->light_count, (unsigned)triangles);
    CHECK(d.dropped == 0 && triangles > 1000);
    CHECK(triangles < DEPTH3_MAX_VERTICES / 3 / 4);   /* a quarter of the budget at most */
}

/* ---- A walk round it ---------------------------------------------------------- */

/* One leg of the walk: walk to (x, z) for 'seconds', hopping if 'hop'.
 * Each leg is a straight walkable line from the end of the one before
 * (the last leads back to the first). Fit for the demo bot's TOUR. */
typedef struct Leg { float x, z, seconds; bool hop; } Leg;

static const Leg TOUR[] = {
    { -14.0f, -14.0f, 4.0f, false },   /* from the start, north-east over the dust */
    {   0.0f,   2.0f, 3.0f, false },   /* to the airlock's mouth */
    {   0.0f,  16.0f, 2.0f, false },   /* through the corridor into the hall */
    {   8.0f,  21.5f, 1.5f, false },   /* past the holo-table */
    {  16.0f,  21.5f, 1.5f, false },   /* out of the east door */
    {  17.0f,  33.0f, 1.8f, false },   /* north along the outside stairs */
    {  13.75f, 33.0f, 1.2f, false },   /* to their foot */
    {  13.75f, 22.0f, 2.0f, false },   /* up them to the landing */
    {   6.0f,  22.0f, 1.5f, false },   /* onto the roof */
    {   6.0f,  28.0f, 1.2f, false },   /* the yellow armour */
    {  -4.0f,  28.0f, 1.5f, false },
    {  -8.0f,  19.5f, 1.5f, false },   /* to the walkway's end */
    { -31.0f,  19.5f, 3.0f, false },   /* along it to the tower */
    { -34.0f,  11.0f, 1.5f, false },   /* across its deck to the stairs */
    { -34.0f,   0.0f, 1.8f, false },   /* down them */
    {  20.0f,   2.5f, 6.0f, false },   /* east, north of the fissure */
    {  33.0f,  12.0f, 2.2f, false },   /* to the foot of the mesa's ramp */
    {  33.0f,  30.0f, 2.5f, false },   /* up it */
    {  33.0f,  38.0f, 1.3f, false },
    {  44.0f,  38.0f, 1.6f, false },   /* among the masts */
    {  33.0f,  38.0f, 1.8f, false },
    {  33.0f,  16.0f, 2.8f, false },   /* back down the ramp */
    {  34.0f,   2.0f, 2.0f, false },
    {  34.0f,  -8.0f, 1.5f, false },   /* over the bridge */
    {  30.0f, -18.0f, 1.5f, false },
    {  22.0f, -24.0f, 1.5f, false },   /* onto the landing pad, by the shuttle's nose */
    {   8.0f, -20.0f, 2.0f, false },
    { -10.0f, -30.0f, 2.6f, false },
    { -30.0f, -38.0f, 2.8f, false },   /* back to the start */
};
enum { TOUR_COUNT = (int)(sizeof TOUR / sizeof TOUR[0]) };

static float wrap_angle(float a)
{
    while (a > SDL_PI_F) a -= 2.0f * SDL_PI_F;
    while (a < -SDL_PI_F) a += 2.0f * SDL_PI_F;
    return a;
}

/* One tick of steering towards 'leg' as the demo bot steers: turning a
 * share of the way (at most 0.12 radians a tick), ahead when facing it. */
static MoveCmd steer(Player *p, const Leg *leg)
{
    const float dx = leg->x - p->pos.x, dz = leg->z - p->pos.z;
    const float dist = SDL_sqrtf(dx * dx + dz * dz);
    const float turn = dist > 0.6f ? wrap_angle(SDL_atan2f(dx, dz) - p->yaw) : 0.0f;
    p->yaw = wrap_angle(p->yaw + SDL_clamp(turn * 0.3f, -0.12f, 0.12f));
    const bool facing = SDL_fabsf(turn) < 0.5f;
    const bool running = pmove_ground_speed(p) > tune.move_speed * 0.8f;
    MoveCmd cmd = { 0 };
    cmd.forward = (facing && dist > 0.4f) ? SDL_min(1.0f, dist / 1.5f) : 0.0f;
    cmd.jump = leg->hop && facing && dist > 3.0f && (running || !p->on_ground);
    return cmd;
}

/* Twice round the walk: every leg's end is reached in its time (passed
 * within 0.8 m: the bot runs on a little past it), the climbs are made,
 * the lava is never touched. */
static void test_tour(void)
{
    for (int k = 0; k < g_level.doors.count; k++) door_set_open(&g_level, k, 1.0f);   /* out of the way (see the top) */
    const Level *l = &g_level;
    Player p;
    SDL_memset(&p, 0, sizeof p);
    pmove_spawn(&p, l->spawn, l->spawn_yaw);
    bool roof = false, tower = false, mesa = false, bridge = false, hall = false, lava = false;
    for (int round = 0; round < 2; round++) {
        for (int i = 0; i < TOUR_COUNT; i++) {
            const Leg *leg = &TOUR[i];
            float miss = 1e9f;
            for (int t = 0; t < (int)(leg->seconds * (float)GAME_TICK_RATE); t++) {
                const MoveCmd cmd = steer(&p, leg);
                pmove_tick(&p, l, &cmd, GAME_TICK_DT);
                const Vec3 q = p.pos;
                lava = lava || p.in_lava;
                roof = roof || (q.y > 6.3f && q.x > -12.0f && q.x < 12.0f);
                tower = tower || (q.y > 6.3f && q.x < -30.0f);
                mesa = mesa || (q.y > 3.0f && q.x > 36.0f && q.z > 36.0f);
                bridge = bridge || (q.z > -4.0f && q.z < -2.0f && q.x > 33.0f && q.x < 35.0f && q.y > -0.1f);
                hall = hall || (q.z > 13.0f && q.z < 31.0f && SDL_fabsf(q.x) < 11.0f && q.y < 1.0f);
                miss = SDL_min(miss, SDL_sqrtf((leg->x - q.x) * (leg->x - q.x) + (leg->z - q.z) * (leg->z - q.z)));
            }
            if (miss > 0.8f) fprintf(stderr, "leg %d (%.1f, %.1f): ended at (%.1f, %.1f, %.1f)\n", i, (double)leg->x, (double)leg->z, (double)p.pos.x, (double)p.pos.y, (double)p.pos.z);
            CHECK(miss <= 0.8f);
        }
    }
    CHECK(roof && tower && mesa && bridge && hall && !lava);
}

int main(void)
{
    printf("test_level\n");
    test_builds();
    test_spawn();
    test_things();
    test_fissure();
    test_budget();
    test_tour();
    return test_finish();
}
