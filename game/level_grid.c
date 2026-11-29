/* =============================================================================
 * game/level_grid.c: which brushes are where, so a trace tests only a few
 * (see LevelGrid in level.h)
 *
 * Without it every trace tests every brush of the level: on the outpost
 * hundreds of brushes, many times a tick for every monster's moves and
 * looks. With it a trace gathers the brushes listed in the squares its move
 * covers into a SET (one bit per brush, LEVEL_MAX_BRUSHES bits: a brush
 * listed in several squares is still tested once) and tests those in brush
 * order, as before: the same results, only quicker.
 *
 * Building is two passes over the brushes: count how many each square
 * gets, turn the counts into where each square's list starts (a running
 * sum), then fill the lists. Fixed arrays in the Level: no malloc.
 * ============================================================================= */
#include "game/level.h"

#include <SDL3/SDL.h>

enum {
    WIDE_SQUARES = 48,     /* a brush over more squares than this is WIDE (tested always) */
    GATHER_SQUARES = 256,  /* a box over more squares than this: test every brush instead */
};
#define MIN_CELL 2.0f      /* metres: squares are never smaller (the method's, not a design number) */
#define MAX_SPAN 256.0f    /* metres: the grid covers at most this much round the middle of the brushes */

/* The squares a brush's box covers, x0..x1 and z0..z1 (clamped to the grid). */
static void square_range(const LevelGrid *g, float lo_x, float lo_z, float hi_x, float hi_z, int r[4])
{
    r[0] = SDL_clamp((int)SDL_floorf((lo_x - g->x0) / g->cell), 0, g->side_x - 1);
    r[1] = SDL_clamp((int)SDL_floorf((lo_z - g->z0) / g->cell), 0, g->side_z - 1);
    r[2] = SDL_clamp((int)SDL_floorf((hi_x - g->x0) / g->cell), 0, g->side_x - 1);
    r[3] = SDL_clamp((int)SDL_floorf((hi_z - g->z0) / g->cell), 0, g->side_z - 1);
}

/* qsort's comparison: two floats, smaller first. */
static int by_value(const void *a, const void *b)
{
    const float x = *(const float *)a, y = *(const float *)b;
    return (x > y) - (x < y);
}

/* The median of the brushes' middles along x (axis 0) or z (axis 2): where
 * most of the level is. Scenery far off (mountains on a horizon) does not
 * move it, as it would move an average. */
static float median_middle(const Level *l, int axis)
{
    static float middles[LEVEL_MAX_BRUSHES];   /* static: 4 KB, off the stack */
    for (int i = 0; i < l->brush_count; i++) {
        const Brush3 *b = &l->brushes[i];
        middles[i] = axis == 0 ? (b->mins.x + b->maxs.x) * 0.5f : (b->mins.z + b->maxs.z) * 0.5f;
    }
    SDL_qsort(middles, (size_t)l->brush_count, sizeof middles[0], by_value);
    return middles[l->brush_count / 2];
}

/* Sizes the grid to the level: its brushes' boxes seen from above, at most
 * MAX_SPAN round where most brushes are. A brush beyond the grid falls in
 * its edge squares (square_range clamps), as does a trace out there: so it
 * is still found, only with the others at that edge. */
static void grid_setup(LevelGrid *g, const Level *l)
{
    const float mid_x = median_middle(l, 0), mid_z = median_middle(l, 2);
    float lo_x = l->brushes[0].mins.x, lo_z = l->brushes[0].mins.z;
    float hi_x = l->brushes[0].maxs.x, hi_z = l->brushes[0].maxs.z;
    for (int i = 1; i < l->brush_count; i++) {
        lo_x = SDL_min(lo_x, l->brushes[i].mins.x);
        lo_z = SDL_min(lo_z, l->brushes[i].mins.z);
        hi_x = SDL_max(hi_x, l->brushes[i].maxs.x);
        hi_z = SDL_max(hi_z, l->brushes[i].maxs.z);
    }
    lo_x = SDL_max(lo_x, mid_x - MAX_SPAN * 0.5f);
    lo_z = SDL_max(lo_z, mid_z - MAX_SPAN * 0.5f);
    hi_x = SDL_min(hi_x, mid_x + MAX_SPAN * 0.5f);
    hi_z = SDL_min(hi_z, mid_z + MAX_SPAN * 0.5f);
    const float extent = SDL_max(hi_x - lo_x, hi_z - lo_z);
    g->cell = SDL_max(MIN_CELL, extent / (float)LEVEL_GRID_SIDE + 0.01f);
    g->x0 = lo_x;
    g->z0 = lo_z;
    g->side_x = SDL_clamp((int)SDL_ceilf((hi_x - lo_x) / g->cell), 1, LEVEL_GRID_SIDE);
    g->side_z = SDL_clamp((int)SDL_ceilf((hi_z - lo_z) / g->cell), 1, LEVEL_GRID_SIDE);
}

/* One pass over the brushes: 'fill' false counts each square's brushes into
 * counts[]; true writes them at cursor[] (where each square's list goes). */
static void grid_pass(LevelGrid *g, const Level *l, bool fill, int *counts, int *cursor)
{
    for (int i = 0; i < l->brush_count; i++) {
        const Brush3 *b = &l->brushes[i];
        int r[4];
        square_range(g, b->mins.x, b->mins.z, b->maxs.x, b->maxs.z, r);
        if ((r[2] - r[0] + 1) * (r[3] - r[1] + 1) > WIDE_SQUARES) {
            if (fill) g->wide[i / 64] |= (Uint64)1 << (i % 64);
            continue;
        }
        for (int z = r[1]; z <= r[3]; z++) {
            for (int x = r[0]; x <= r[2]; x++) {
                const int s = z * g->side_x + x;
                if (fill) {
                    g->refs[cursor[s]++] = (Uint16)i;
                } else {
                    counts[s]++;
                }
            }
        }
    }
}

void level_index(Level *l)
{
    LevelGrid *g = &l->grid;
    SDL_memset(g, 0, sizeof *g);
    if (l->brush_count == 0) return;
    grid_setup(g, l);
    /* static: two arrays of 4096 ints are big for the stack; this is not
     * called from two threads at once (the World is one thread's). */
    static int counts[LEVEL_GRID_SIDE * LEVEL_GRID_SIDE], cursor[LEVEL_GRID_SIDE * LEVEL_GRID_SIDE];
    const int squares = g->side_x * g->side_z;
    SDL_memset(counts, 0, sizeof counts);
    grid_pass(g, l, false, counts, NULL);
    int total = 0;
    for (int s = 0; s < squares; s++) {
        g->first[s] = (Uint16)SDL_min(total, LEVEL_GRID_REFS);
        cursor[s] = total;
        total += counts[s];
    }
    if (total > LEVEL_GRID_REFS) {   /* too many to list: stay unindexed (every brush tested, as before) */
        SDL_memset(g, 0, sizeof *g);
        return;
    }
    g->first[squares] = (Uint16)total;
    grid_pass(g, l, true, counts, cursor);
    g->brush_count = l->brush_count;
    g->built = true;
}

bool level_gather(const Level *l, Vec3 lo, Vec3 hi, Uint64 *set)
{
    const LevelGrid *g = &l->grid;
    if (!g->built) return false;
    int r[4];
    square_range(g, lo.x, lo.z, hi.x, hi.z, r);
    if ((r[2] - r[0] + 1) * (r[3] - r[1] + 1) > GATHER_SQUARES) return false;
    SDL_memcpy(set, g->wide, sizeof g->wide);
    for (int z = r[1]; z <= r[3]; z++) {
        for (int x = r[0]; x <= r[2]; x++) {
            /* unsigned: the square's number is never negative (square_range clamps). */
            const unsigned s = (unsigned)(z * g->side_x + x);
            if (s >= (unsigned)(LEVEL_GRID_SIDE * LEVEL_GRID_SIDE)) continue;
            for (int k = g->first[s]; k < g->first[s + 1]; k++) set[g->refs[k] / 64] |= (Uint64)1 << (g->refs[k] % 64);
        }
    }
    /* Brushes added after level_index: not in any list, so every one of them. */
    for (int i = g->brush_count; i < l->brush_count; i++) set[i / 64] |= (Uint64)1 << (i % 64);
    return true;
}
