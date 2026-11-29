/* =============================================================================
 * game/campaign.c: the campaign (see campaign.h)
 *
 * SKELETON: one level (the outpost) and the stage 4 loop of one zombie at a
 * time, until the campaign's levels are built.
 * ============================================================================= */
#include "game/campaign.h"

#include "core/tuning.h"
#include "game/world.h"

void campaign_build_level(World *w)
{
    level_build_play(&w->level);
    pmove_spawn(&w->player, w->level.spawn, w->level.spawn_yaw);
}

void campaign_populate(World *w)
{
    (void)w;
}

/* A zombie rises at one of the level's spawn points, chosen at random among
 * those far enough from the player. */
static bool spawn_monster(World *w)
{
    const Level *l = &w->level;
    int choices[LEVEL_MAX_THINGS];
    int n = 0;
    for (int i = 0; i < l->thing_count; i++) {
        const LevelThing *t = &l->things[i];
        if (t->type != THING_MONSTER_SPAWN) continue;
        if (vec3_length(vec3_sub(t->pos, w->player.pos)) >= tune.zombie_spawn_distance) choices[n++] = i;
    }
    if (n == 0) return false;
    const LevelThing *t = &l->things[choices[rng_range(&w->rng, 0, n)]];
    monster_spawn(&w->monsters[0], MONSTER_ZOMBIE, t->pos, t->yaw);
    return true;
}

/* One zombie at a time (decided 2026-11-29: a test of one monster's mind):
 * when its body has been cleared away, another rises after
 * tune.zombie_return_time. */
void campaign_tick(World *w, float dt)
{
    for (int i = 0; i < MONSTER_MAX; i++) {
        if (w->monsters[i].active) return;
    }
    w->zombie_clock -= dt;
    if (w->zombie_clock > 0.0f) return;
    w->zombie_clock = spawn_monster(w) ? tune.zombie_return_time : 0.25f;   /* none far enough: soon again */
}

