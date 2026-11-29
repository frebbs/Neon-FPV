/* =============================================================================
 * game/nav_world.c: the level's answers to the walking map (see nav_world.h)
 *
 * The map's build asks about ten traces a node. A trace through every brush
 * of the level would be slow (a level has hundreds), so the map builds in
 * BLOCKS of columns and says each block's area first (Nav3dWorld.region);
 * the answers here then go through the short list of the brushes near it
 * (a Local) only. The Local lives on the stack of the build call that made
 * it (2 KB: brush numbers are 16-bit) and is handed to the map as its user
 * pointer; the map keeps no pointer to it.
 * ============================================================================= */
#include "game/nav_world.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"
#include "game/pmove.h"   /* pmove_half: the body that walks is the player's box */

static const float CELL_MOST = 1.0f;        /* a very big level's columns grow up to this, metres */
static const float PLAY_MARGIN = 12.0f;     /* the grid reaches this far past the played part, metres */
static const float LAVA_MARGIN = 0.1f;      /* no node this near lava, metres */

/* The brushes whose boxes come near one block of columns. */
typedef struct Local {
    const Level *level;
    int          count;
    Uint16       ids[LEVEL_MAX_BRUSHES];
} Local;

/* Nav3dWorld.region: gathers the brushes near the block. */
static void local_gather(void *user, float lo_x, float lo_z, float hi_x, float hi_z)
{
    Local *s = user;
    const Level *l = s->level;
    s->count = 0;
    for (int i = 0; i < l->brush_count; i++) {
        const Brush3 *b = &l->brushes[i];
        if (b->maxs.x < lo_x || b->mins.x > hi_x || b->maxs.z < lo_z || b->mins.z > hi_z) continue;
        s->ids[s->count++] = (Uint16)i;
    }
}

/* Nav3dWorld.trace: level_trace, through the block's brushes only. */
static void local_trace(void *user, Vec3 start, Vec3 end, Vec3 half, Nav3dTrace *out)
{
    const Local *s = user;
    Trace3 t;
    brush3_trace_begin(&t);
    for (int i = 0; i < s->count && !t.all_solid; i++) {
        const Brush3 *b = &s->level->brushes[s->ids[i]];
        if (brush3_trace_may_touch(b, start, end, half)) brush3_trace_clip(&t, b, s->ids[i], start, end, half);
    }
    brush3_trace_finish(&t, start, end);
    *out = (Nav3dTrace){ .fraction = t.fraction, .start_solid = t.start_solid, .end = t.end, .normal = t.normal };
}

/* Nav3dWorld.forbidden: level_box_touches_lava, through the block's brushes
 * only ('half' comes grown by the margin already). */
static bool local_lava(void *user, Vec3 centre, Vec3 half)
{
    const Local *s = user;
    for (int i = 0; i < s->count; i++) {
        const Brush3 *b = &s->level->brushes[s->ids[i]];
        if (!material_def(b->material)->lava || !brush3_trace_may_touch(b, centre, centre, half)) continue;
        Trace3 t;
        brush3_trace_begin(&t);
        brush3_trace_clip(&t, b, s->ids[i], centre, centre, half);
        if (t.start_solid) return true;
    }
    return false;
}

/* The top of brush 'b' straight above (x, z), if it is a floor (a point
 * dropped onto it lands on a face whose normal's y is at least 'min_y'). */
static bool brush_top(const Brush3 *b, float x, float z, float min_y, float *top)
{
    const Vec3 from = vec3(x, b->maxs.y + 1.0f, z), to = vec3(x, b->mins.y - 1.0f, z);
    Trace3 t;
    brush3_trace_begin(&t);
    brush3_trace_clip(&t, b, 0, from, to, vec3(0, 0, 0));
    brush3_trace_finish(&t, from, to);
    if (t.fraction >= 1.0f || t.normal.y < min_y) return false;
    *top = t.end.y;
    return true;
}

/* Nav3dWorld.floors: the tops of the block's brushes under (x, z), in brush order. */
static int local_floors(void *user, float x, float z, float min_normal_y, float *tops, int max)
{
    const Local *s = user;
    int count = 0;
    for (int i = 0; i < s->count && count < max; i++) {
        const Brush3 *b = &s->level->brushes[s->ids[i]];
        if (x < b->mins.x || x > b->maxs.x || z < b->mins.z || z > b->maxs.z) continue;
        if (brush_top(b, x, z, min_normal_y, &tops[count])) count++;
    }
    return count;
}

/* Nav3dWorld.barrier: door i's slab, if it is a locked door. */
static bool locked_door(void *user, int i, Vec3 *lo, Vec3 *hi)
{
    const Local *s = user;
    const LevelDoor *door = &s->level->doors[i];
    if (door->key == KEY_NONE) return false;
    *lo = door->slab.mins;
    *hi = door->slab.maxs;
    return true;
}

/* Grows the box lo..hi (seen from above) to take in (x, z). */
static void grow(float *lo, float *hi, float x, float z)
{
    lo[0] = SDL_min(lo[0], x);
    lo[1] = SDL_min(lo[1], z);
    hi[0] = SDL_max(hi[0], x);
    hi[1] = SDL_max(hi[1], z);
}

Nav3dConfig nav_world_config(const Level *l)
{
    float lo[2] = { l->spawn.x, l->spawn.z }, hi[2] = { l->spawn.x, l->spawn.z };
    for (int i = 0; i < l->thing_count; i++) grow(lo, hi, l->things[i].pos.x, l->things[i].pos.z);
    for (int i = 0; i < l->route_count; i++) grow(lo, hi, l->route[i].x, l->route[i].z);
    float blo[2] = { lo[0], lo[1] }, bhi[2] = { hi[0], hi[1] };
    for (int i = 0; i < l->brush_count; i++) {
        grow(blo, bhi, l->brushes[i].mins.x, l->brushes[i].mins.z);
        grow(blo, bhi, l->brushes[i].maxs.x, l->brushes[i].maxs.z);
    }
    for (int k = 0; k < 2; k++) {
        lo[k] = SDL_max(lo[k] - PLAY_MARGIN, blo[k]);
        hi[k] = SDL_min(hi[k] + PLAY_MARGIN, bhi[k]);
    }
    Nav3dConfig c = nav3d_config_default();
    c.lo_x = lo[0];
    c.lo_z = lo[1];
    c.hi_x = hi[0];
    c.hi_z = hi[1];
    c.keep_x = l->spawn.x;
    c.keep_z = l->spawn.z;
    c.cell = NAV_CELL;
    c.cell_most = CELL_MOST;
    c.half = pmove_half(false);
    c.step_height = tune.step_height;
    c.max_drop = tune.zombie_max_drop;
    c.edge_cost = tune.zombie_edge_cost;
    c.max_slope_degrees = tune.max_slope_degrees;
    c.forbidden_margin = LAVA_MARGIN;
    return c;
}

void nav_build_begin(Nav3d *n, const Level *l)
{
    const Nav3dConfig c = nav_world_config(l);
    nav3d_build_begin(n, &c);
}

bool nav_build_step(Nav3d *n, const Level *l, int blocks)
{
    Local s = { .level = l, .count = 0 };   /* filled for each block (local_gather) */
    const Nav3dWorld w = {
        .user = &s, .trace = local_trace, .floors = local_floors, .forbidden = local_lava,
        .region = local_gather, .barrier = locked_door, .barrier_count = l->door_count,
    };
    return nav3d_build_step(n, &w, blocks);
}

void nav_build(Nav3d *n, const Level *l)
{
    nav_build_begin(n, l);
    nav_build_step(n, l, n->build_steps);
}
