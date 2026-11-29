/* =============================================================================
 * game/campaign.c: the campaign (see campaign.h)
 *
 * A table of levels, each a builder function (game/level_*.c) and a name.
 * The World plays them in order: campaign_build_level builds the current
 * one, campaign_populate stands its monsters where the level placed them,
 * and campaign_tick watches the exit: locked until the level's objective
 * is done (game/objective.h); touching it then scores a bonus, emits
 * EVT_LEVEL_EXIT, and builds the next level (or, after the last, wins).
 * A level that places no monsters (the hangar, which the tests use) keeps
 * stage 4's loop of one zombie at a time.
 * ============================================================================= */
#include "game/campaign.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"
#include "game/world.h"
#include "game/combat.h"

typedef struct CampaignLevel {
    void (*build)(Level *l);   /* a pointer to a function: the level's builder */
    const char *name;
} CampaignLevel;

static const CampaignLevel LEVELS[] = {
    { level_build_outpost, "THE OUTPOST" },
    { level_build_station, "ORBITAL STATION" },
    { level_build_forest,  "THE FOREST" },
};
enum { LEVEL_COUNT = (int)(sizeof LEVELS / sizeof LEVELS[0]) };

int campaign_level_count(void)
{
    return LEVEL_COUNT;
}

const char *campaign_level_name(int level)
{
    return LEVELS[SDL_clamp(level, 0, LEVEL_COUNT - 1)].name;
}

void campaign_build_level(World *w)
{
    Campaign *c = &w->campaign;
    c->level = SDL_clamp(c->level, 0, LEVEL_COUNT - 1);
    LEVELS[c->level].build(&w->level);
    level_index(&w->level);   /* the traces' grid, once the level is whole */
    pmove_spawn(&w->player, w->level.spawn, w->level.spawn_yaw);
    SDL_memset(w->monsters, 0, sizeof w->monsters);         /* sizeof an array: all of it, in bytes */
    SDL_memset(w->projectiles, 0, sizeof w->projectiles);
    c->level_time = 0.0f;
    c->level_kills = 0;
    c->level_monsters = 0;
    c->kills_at_start = w->kills;
    objective_start(w);
    doors_start(w);   /* no keys, every door shut (game/door.h) */
}

bool campaign_level_places_monsters(const World *w)
{
    for (int i = 0; i < w->level.thing_count; i++) {
        if (w->level.things[i].type == THING_MONSTER) return true;
    }
    return false;
}

void campaign_populate(World *w)
{
    Campaign *c = &w->campaign;
    SDL_memset(w->monsters, 0, sizeof w->monsters);
    c->level_monsters = 0;
    const Level *l = &w->level;
    for (int i = 0; i < l->thing_count && c->level_monsters < MONSTER_MAX; i++) {
        const LevelThing *t = &l->things[i];
        if (t->type != THING_MONSTER) continue;
        const MonsterKind kind = (t->kind >= 0 && t->kind < MONSTER_KIND_COUNT) ? (MonsterKind)t->kind : MONSTER_ZOMBIE;
        monster_spawn(&w->monsters[c->level_monsters++], kind, t->pos, t->yaw);
    }
    c->kills_at_start = w->kills;
    c->level_kills = 0;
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

/* One zombie at a time (stage 4: a test of one monster's mind): when its
 * body has been cleared away, another rises after tune.zombie_return_time. */
static void one_zombie(World *w, float dt)
{
    for (int i = 0; i < MONSTER_MAX; i++) {
        if (w->monsters[i].active) return;
    }
    w->zombie_clock -= dt;
    if (w->zombie_clock > 0.0f) return;
    w->zombie_clock = spawn_monster(w) ? tune.zombie_return_time : 0.25f;   /* none far enough: soon again */
}

/* True if the player's feet are on an exit pad: within tune.exit_radius
 * of it sideways, and near its height. */
static bool on_exit(const World *w)
{
    const Vec3 p = w->player.pos;
    for (int i = 0; i < w->level.thing_count; i++) {
        const LevelThing *t = &w->level.things[i];
        if (t->type != THING_EXIT) continue;
        const float dx = p.x - t->pos.x, dz = p.z - t->pos.z;
        if (dx * dx + dz * dz <= tune.exit_radius * tune.exit_radius && SDL_fabsf(p.y - t->pos.y) < 1.5f) return true;
    }
    return false;
}

/* The exit reached: the bonus, then the next level or the campaign won. */
static void finish_level(World *w)
{
    Campaign *c = &w->campaign;
    const int bonus = (int)((float)tune.level_bonus * difficulty_profile(w->difficulty)->score_multiplier);
    w->score += bonus;
    world_emit(w, EVT_SCORE_CHANGED, bonus);
    world_emit(w, EVT_LEVEL_EXIT, c->level + 1);
    world_emit(w, EVT_WAVE_CLEARED, 0);
    if (c->level + 1 >= LEVEL_COUNT) {
        c->won = true;
        world_emit(w, EVT_CAMPAIGN_WON, 0);
        w->phase = PHASE_GAME_OVER;
        w->phase_time = 0.0f;
        world_emit(w, EVT_GAME_OVER, 0);
        return;
    }
    c->level++;
    w->wave = c->level + 1;
    campaign_build_level(w);
    combat_level_start(w);
    world_emit(w, EVT_WAVE_STARTED, 0);
}

void campaign_tick(World *w, float dt)
{
    Campaign *c = &w->campaign;
    c->level_time += dt;
    c->level_kills = w->kills - c->kills_at_start;
    if (!campaign_level_places_monsters(w)) one_zombie(w, dt);
    const bool on = !w->dead && !c->won && w->phase == PHASE_PLAYING && on_exit(w);
    if (objective_at_exit(w, on)) finish_level(w);   /* a locked exit only says so */
}

void campaign_skip_level(World *w)
{
    Campaign *c = &w->campaign;
    w->cheated = true;
    if (c->won || c->level + 1 >= LEVEL_COUNT) {
        w->wave++;   /* no level after it: only the count goes up (the engine's NEON_WAVE loop waits for it) */
        return;
    }
    c->level++;
    w->wave = c->level + 1;
    campaign_build_level(w);
    combat_level_start(w);
    world_emit(w, EVT_WAVE_STARTED, 0);
}
