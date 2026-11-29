/* =============================================================================
 * tests/test_draw.c: each kind of monster, the shots in flight and the
 * exits are drawn, in every state, run headless
 *
 * The 3D pass has a collecting mode (depth3_begin_collect): no GPU, the
 * triangles written into an array here. Each kind is drawn in each of its
 * states and the triangles checked: there are some, none is lost, every
 * corner is a real number, and the shape is about the size it should be
 * (standing: the brute tallest, the stalker low, the spitter wide; DEAD:
 * every kind lies low). Then the shots, the exits, and the sounds the game
 * picks for its events (game/sound_pick.c).
 * The World is big: it is 'static' (in the program's memory, made once).
 * ============================================================================= */

#include "test_common.h"

#include <SDL3/SDL.h>
#include "audio/sound_events.h"
#include "core/tuning.h"
#include "game/actor_parts.h"
#include "game/game_info.h"

enum { DRAW_CAPACITY = 60000 };

static Depth3Vertex g_vertices[DRAW_CAPACITY];
static Depth3 g_d;
static World g_world;

/* The box round what was drawn, and whether it was all sound. */
typedef struct Drawn {
    Vec3 lo, hi;
    Uint32 count;
    bool finite;
    float glow;   /* the emissive of all the corners together */
} Drawn;

static Drawn drawn(void)
{
    Drawn r = { vec3(1e9f, 1e9f, 1e9f), vec3(-1e9f, -1e9f, -1e9f), g_d.count, true, 0.0f };
    for (Uint32 i = 0; i < g_d.count; i++) {
        const Depth3Vertex *v = &g_vertices[i];
        const float all[] = { v->x, v->y, v->z, v->nx, v->ny, v->nz, v->r, v->g, v->b, v->emissive };
        for (size_t k = 0; k < sizeof all / sizeof all[0]; k++) r.finite = r.finite && SDL_isinf(all[k]) == 0 && SDL_isnan(all[k]) == 0;
        r.glow += v->emissive;
        r.lo = vec3(SDL_min(r.lo.x, v->x), SDL_min(r.lo.y, v->y), SDL_min(r.lo.z, v->z));
        r.hi = vec3(SDL_max(r.hi.x, v->x), SDL_max(r.hi.y, v->y), SDL_max(r.hi.z, v->z));
    }
    return r;
}

static void begin(void)
{
    depth3_begin_collect(&g_d, g_vertices, DRAW_CAPACITY);
    CHECK(depth3_begin(&g_d, NULL));
}

/* One kind in one state, 'state_time' seconds in, facing +z at the origin. */
static Drawn draw_kind(MonsterKind kind, MonsterState state, float state_time)
{
    static Monster m;
    monster_spawn(&m, kind, vec3(0, 0, 0), 0.0f);
    m.state = state;
    m.state_time = state_time;
    m.walk = m.prev_walk = 1.3f;
    begin();
    monster_draw(&g_d, &m, 0.5f);
    const Drawn r = drawn();
    CHECK(r.count > 0 && r.count % 3 == 0 && g_d.dropped == 0 && r.finite);
    return r;
}

static void test_every_kind_every_state(void)
{
    const MonsterState states[] = { MONSTER_CHASE, MONSTER_ATTACK, MONSTER_LEAP, MONSTER_CHARGE,
                                    MONSTER_SHOOT, MONSTER_PAIN, MONSTER_DYING, MONSTER_DEAD };
    for (int k = 0; k < MONSTER_KIND_COUNT; k++) {
        for (size_t s = 0; s < sizeof states / sizeof states[0]; s++) {
            for (int t = 0; t < 4; t++) (void)draw_kind((MonsterKind)k, states[s], 0.25f * (float)t);
        }
    }
}

static void test_sizes(void)
{
    const Drawn stalker = draw_kind(MONSTER_STALKER, MONSTER_CHASE, 0.0f);
    const Drawn spitter = draw_kind(MONSTER_SPITTER, MONSTER_CHASE, 0.0f);
    const Drawn brute = draw_kind(MONSTER_BRUTE, MONSTER_CHASE, 0.0f);
    const Drawn drone = draw_kind(MONSTER_DRONE, MONSTER_CHASE, 0.0f);
    CHECK(stalker.hi.y > 1.1f && stalker.hi.y < 1.7f);
    CHECK(spitter.hi.y > 0.9f && spitter.hi.y < 1.5f && spitter.hi.x - spitter.lo.x > 1.1f);
    CHECK(brute.hi.y > 2.1f && brute.hi.y < 2.8f && brute.hi.y > stalker.hi.y + 0.6f);
    CHECK(drone.hi.x - drone.lo.x > 0.6f && drone.hi.x - drone.lo.x < 1.2f && drone.hi.y - drone.lo.y < 0.6f);
    /* Lying down (or slumped). Not the drone: it hangs where its box is, and
     * its fall to the floor is the rules' (tests/test_kinds.c). */
    for (int k = 0; k < MONSTER_KIND_COUNT; k++) {
        if (k == MONSTER_DRONE) continue;
        const Drawn up = draw_kind((MonsterKind)k, MONSTER_CHASE, 0.0f);
        const Drawn dead = draw_kind((MonsterKind)k, MONSTER_DEAD, 1.0f);
        CHECK(dead.hi.y < 1.25f && dead.hi.y < up.hi.y * 0.85f);
    }
    /* The spitter's sac swells and brightens as it winds up a shot. */
    const Drawn early = draw_kind(MONSTER_SPITTER, MONSTER_SHOOT, 0.0f);
    const Drawn full = draw_kind(MONSTER_SPITTER, MONSTER_SHOOT, tune.spitter_swell_time);
    CHECK(full.glow > early.glow * 1.2f);
}

static void test_shots_and_exits(void)
{
    SDL_zero(g_world);
    begin();
    projectiles_draw(&g_d, &g_world, 0.5f);
    exits_draw(&g_d, &g_world, 0.5f);
    CHECK(g_d.count == 0);   /* nothing in flight, no exit: nothing drawn */
    CHECK(projectile_launch(g_world.projectiles, PROJECTILE_MAX, PROJECTILE_ACID, vec3(0, 1, 5), vec3(0, 0, -6)));
    CHECK(projectile_launch(g_world.projectiles, PROJECTILE_MAX, PROJECTILE_BOLT, vec3(1, 1, 5), vec3(0, 0, -15)));
    begin();
    projectiles_draw(&g_d, &g_world, 0.5f);
    const Drawn shots = drawn();
    CHECK(shots.count > 0 && shots.finite && shots.lo.z > 4.0f && shots.hi.z < 5.7f);
    g_world.level.things[0] = (LevelThing){ THING_EXIT, vec3(3, 0, 3), 0.0f, 0 };
    g_world.level.thing_count = 1;
    for (int i = 0; i < 8; i++) {
        g_world.time = 0.37f * (float)i;
        begin();
        exits_draw(&g_d, &g_world, 0.0f);
        const Drawn pad = drawn();
        CHECK(pad.count > 0 && pad.finite && g_d.dropped == 0);
        CHECK(pad.lo.y > -0.01f && pad.hi.y > 0.9f && pad.hi.y < tune.exit_column_height + 0.5f);
        CHECK(SDL_fabsf((pad.lo.x + pad.hi.x) * 0.5f - 3.0f) < 0.2f);
    }
}

static void test_sounds(void)
{
    SfxId id = SFX_SHOT;
    float volume = 1.0f, pan = 0.0f;
    GameEvent e = { .type = EVT_SHOT_FIRED };
    CHECK(sound_for_event(&e, &id, &volume, &pan) && id == SFX_SHOTGUN);
    e = (GameEvent){ .type = EVT_MONSTER_FIRE, .value = PROJECTILE_BOLT };
    CHECK(sound_for_event(&e, &id, &volume, &pan) && id == SFX_BOLT_ZAP);
    e = (GameEvent){ .type = EVT_MONSTER_FIRE, .value = PROJECTILE_ACID };
    CHECK(sound_for_event(&e, &id, &volume, &pan) && id == SFX_ACID_SPIT);
    const int heard[] = { EVT_KILL, EVT_HURT, EVT_MONSTER_PAIN, EVT_MONSTER_SWING, EVT_MONSTER_LEAP,
                                    EVT_MONSTER_CHARGE, EVT_PROJECTILE_HIT, EVT_LEVEL_EXIT, EVT_CAMPAIGN_WON };
    for (size_t i = 0; i < sizeof heard / sizeof heard[0]; i++) {
        e = (GameEvent){ .type = heard[i] };
        CHECK(sound_for_event(&e, &id, &volume, &pan) && volume > 0.0f);
    }
}

int main(void)
{
    printf("test_draw\n");
    test_every_kind_every_state();
    test_sizes();
    test_shots_and_exits();
    test_sounds();
    return test_finish();
}
