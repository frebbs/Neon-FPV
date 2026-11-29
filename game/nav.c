/* =============================================================================
 * game/nav.c: the walking map of a level and the flow field on it (see nav.h)
 *
 * Building, in three passes over the grid:
 *   1. NODES: in each column, every brush under the column's middle offers
 *      its top as a floor; the player's box is set down there (from a step
 *      above, so on stairs it lands on the higher step under its feet) and
 *      kept if it fits, stands on walkable ground and touches no lava.
 *   2. LINKS: each node and each node of the 4 columns E, NE, N and NW of it
 *      (the other 4 are those columns' own turn, so every pair is tried
 *      once): the box swept from one to the other at the higher one's
 *      height (or a step above the lower one, to step over a sill), then set
 *      down at the far end, both ways.
 *   3. EDGES: nodes that cannot walk level to all 8 neighbours.
 * A trace through every brush of the level for each of these tests would be
 * slow (a level has hundreds of brushes; the build makes about ten traces a
 * node), so the grid is built in BLOCKS of columns, each with the short list
 * of the brushes near it (a "Local"), and the traces here go through that
 * list only. The blocks can also be built a few at a time, one share per
 * tick (nav_build_begin, nav_build_step), so a level's start does not
 * freeze the game while its map is drawn up.
 *
 * The flow field is Dijkstra's search with a binary heap ("priority
 * queue") kept in the Nav, so a search allocates nothing.
 * ============================================================================= */
#include "game/nav.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"
#include "game/pmove.h"   /* pmove_half: the body that walks is the player's box */

/* The method's own numbers (not design): */
enum { BLOCK = 16, MAX_TOPS = 16 };

/* The current flow field: the row of Nav.flows that nav_flow last chose. */
#define FLOW(n) ((n)->flows[(n)->flow_slot])

/* |x|, inline (SDL_fabsf is a call into the SDL library: the build makes
 * millions of these). */
static inline float absf(float x)
{
    return x < 0.0f ? -x : x;
}
/* And its search's queue. */
#define HEAP(n)       ((n)->heap[(n)->flow_slot])
#define HEAP_POS(n)   ((n)->heap_pos[(n)->flow_slot])
#define HEAP_COUNT(n) ((n)->heap_count[(n)->flow_slot])
static const Uint16 NOT_QUEUED = 0xFFFFu;
static const float CELL_MOST = 1.0f;        /* a very big level's columns grow up to this, metres */
static const float PLAY_MARGIN = 12.0f;     /* the grid reaches this far past the played part, metres */
static const float LIFT = 0.02f;            /* the box is swept this far above the floor */
static const float SAME_FLOOR = 0.1f;       /* two floors in a column nearer than this are one */
static const float LANDS_WITHIN = 0.08f;    /* a box set down this near a node's height has reached it */
static const float LAVA_MARGIN = 0.1f;      /* no node this near lava, metres */

/* The 8 directions as column steps, counter-clockwise from east. */
static const int DX[NAV_DIRS] = { 1, 1, 0, -1, -1, -1, 0, 1 };
static const int DZ[NAV_DIRS] = { 0, 1, 1, 1, 0, -1, -1, -1 };

static int opposite(int d)
{
    return (d + NAV_DIRS / 2) % NAV_DIRS;
}

/* The direction of a step of (dx, dz) columns (each -1..1), -1 for none. */
static int dir_of(int dx, int dz)
{
    for (int d = 0; d < NAV_DIRS; d++) {
        if (DX[d] == dx && DZ[d] == dz) return d;
    }
    return -1;
}

static bool walkable(Vec3 normal)
{
    return normal.y >= SDL_cosf(tune.max_slope_degrees * SDL_PI_F / 180.0f);
}

/* ---- The grid -------------------------------------------------------------- */

static int column_x(const Nav *n, float x)
{
    return (int)SDL_floorf((x - n->x0) / n->cell + 0.5f);
}

static int column_z(const Nav *n, float z)
{
    return (int)SDL_floorf((z - n->z0) / n->cell + 0.5f);
}

static bool column_inside(const Nav *n, int cx, int cz)
{
    return cx >= 0 && cz >= 0 && cx < n->side_x && cz < n->side_z;
}

/* One axis of the grid: its first column's middle and how many columns,
 * covering lo..hi, or (when that is too many) the NAV_MAX_SIDE round 'keep'. */
static void grid_axis(float lo, float hi, float keep, float cell, float *first, int *side)
{
    int count = (int)SDL_ceilf((hi - lo) / cell);
    if (count > NAV_MAX_SIDE) {
        const float span = (float)NAV_MAX_SIDE * cell;
        lo = SDL_clamp(keep - span * 0.5f, lo, hi - span);
        count = NAV_MAX_SIDE;
    }
    *first = lo + cell * 0.5f;
    *side = SDL_max(count, 1);
}

/* Grows the box lo..hi (seen from above) to take in (x, z). */
static void grow(float *lo, float *hi, float x, float z)
{
    lo[0] = SDL_min(lo[0], x);
    lo[1] = SDL_min(lo[1], z);
    hi[0] = SDL_max(hi[0], x);
    hi[1] = SDL_max(hi[1], z);
}

/* The grid, seen from above: over the PLAYED part of the level, which is
 * the box round where the player starts, the things (spawn points,
 * pickups) and the bot's route, grown by PLAY_MARGIN, but no further than
 * the brushes go. An outdoor level's ground and mountains run out to the
 * horizon; a grid over all of them would need columns too coarse for
 * stairs. The columns stay NAV_CELL wide; only a played part wider than
 * NAV_MAX_SIDE columns makes them wider (up to CELL_MOST). */
static void grid_setup(Nav *n, const Level *l)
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
    const float widest = SDL_max(hi[0] - lo[0], hi[1] - lo[1]);
    n->cell = SDL_clamp(widest / (float)NAV_MAX_SIDE, NAV_CELL, CELL_MOST);
    grid_axis(lo[0], hi[0], l->spawn.x, n->cell, &n->x0, &n->side_x);
    grid_axis(lo[1], hi[1], l->spawn.z, n->cell, &n->z0, &n->side_z);
}

Vec3 nav_pos(const Nav *n, int node)
{
    const NavNode *v = &n->nodes[node];
    const int cx = v->col % n->side_x, cz = v->col / n->side_x;
    return vec3(n->x0 + (float)cx * n->cell, v->y, n->z0 + (float)cz * n->cell);
}

/* The node that 'node' links to in direction d (it must have that link). */
static int link_target(const Nav *n, int node, int d)
{
    const NavNode *v = &n->nodes[node];
    const int col = v->col + DX[d] + DZ[d] * n->side_x;
    return n->col_first[col] + ((v->link_layer >> (2 * d)) & 3);
}

/* ---- Traces through the brushes near a block ------------------------------- */

/* The brushes whose boxes come near one block of columns. Kept on the stack
 * while the block is built (2 KB: brush numbers are 16-bit). */
typedef struct Local {
    const Level *level;
    int          count;
    Uint16       ids[LEVEL_MAX_BRUSHES];
} Local;

static void local_gather(Local *s, const Level *l, float lo_x, float lo_z, float hi_x, float hi_z)
{
    s->level = l;
    s->count = 0;
    for (int i = 0; i < l->brush_count; i++) {
        const Brush3 *b = &l->brushes[i];
        if (b->maxs.x < lo_x || b->mins.x > hi_x || b->maxs.z < lo_z || b->mins.z > hi_z) continue;
        s->ids[s->count++] = (Uint16)i;
    }
}

/* level_trace, through the block's brushes only. */
static void local_trace(const Local *s, Vec3 start, Vec3 end, Vec3 half, Trace3 *t)
{
    brush3_trace_begin(t);
    for (int i = 0; i < s->count && !t->all_solid; i++) {
        const Brush3 *b = &s->level->brushes[s->ids[i]];
        if (brush3_trace_may_touch(b, start, end, half)) brush3_trace_clip(t, b, s->ids[i], start, end, half);
    }
    brush3_trace_finish(t, start, end);
}

/* level_box_touches_lava, through the block's brushes only. */
static bool local_lava(const Local *s, Vec3 centre, Vec3 half)
{
    const Vec3 grown = vec3_add(half, vec3(LAVA_MARGIN, LAVA_MARGIN, LAVA_MARGIN));
    for (int i = 0; i < s->count; i++) {
        const Brush3 *b = &s->level->brushes[s->ids[i]];
        if (!material_def(b->material)->lava || !brush3_trace_may_touch(b, centre, centre, grown)) continue;
        Trace3 t;
        brush3_trace_begin(&t);
        brush3_trace_clip(&t, b, s->ids[i], centre, centre, grown);
        if (t.start_solid) return true;
    }
    return false;
}

/* ---- Pass 1: the nodes ------------------------------------------------------ */

/* The top of brush 'b' straight above (x, z), if it is a floor (a point
 * dropped onto it lands on a walkable face). */
static bool brush_top(const Brush3 *b, float x, float z, float *top)
{
    const Vec3 from = vec3(x, b->maxs.y + 1.0f, z), to = vec3(x, b->mins.y - 1.0f, z);
    Trace3 t;
    brush3_trace_begin(&t);
    brush3_trace_clip(&t, b, 0, from, to, vec3(0, 0, 0));
    brush3_trace_finish(&t, from, to);
    if (t.fraction >= 1.0f || !walkable(t.normal)) return false;
    *top = t.end.y;
    return true;
}

/* Sets the box down at (x, z) onto the floor at 'top': from a step above
 * it, or (under a low roof) from just above. True, with the feet's height,
 * if it stands there on walkable ground clear of lava. */
static bool stand(const Local *s, float x, float z, float top, float *feet)
{
    const Vec3 half = pmove_half(false);
    const float lifts[2] = { tune.step_height, LIFT };
    for (int i = 0; i < 2; i++) {
        const Vec3 c = vec3(x, top + lifts[i] + half.y, z);
        Trace3 t;
        local_trace(s, c, vec3_sub(c, vec3(0.0f, lifts[i] + SAME_FLOOR, 0.0f)), half, &t);
        if (t.start_solid) continue;
        if (t.fraction >= 1.0f || !walkable(t.normal) || local_lava(s, t.end, half)) return false;
        *feet = t.end.y - half.y;
        return true;
    }
    return false;
}

static void build_column(Nav *n, const Local *s, int cx, int cz)
{
    const int col = cz * n->side_x + cx;
    const float x = n->x0 + (float)cx * n->cell, z = n->z0 + (float)cz * n->cell;
    n->col_first[col] = (Uint16)SDL_min(n->node_count, NAV_MAX_NODES - 1);
    n->col_count[col] = 0;
    /* The floors on offer, lowest first (an insertion sort: there are few). */
    float tops[MAX_TOPS];
    int count = 0;
    for (int i = 0; i < s->count && count < MAX_TOPS; i++) {
        const Brush3 *b = &s->level->brushes[s->ids[i]];
        float top;
        if (x < b->mins.x || x > b->maxs.x || z < b->mins.z || z > b->maxs.z || !brush_top(b, x, z, &top)) continue;
        int j = count++;
        for (; j > 0 && tops[j - 1] > top; j--) tops[j] = tops[j - 1];
        tops[j] = top;
    }
    for (int i = 0; i < count; i++) {
        float feet;
        if (!stand(s, x, z, tops[i], &feet)) continue;
        bool known = false;
        for (int k = 0; k < n->col_count[col]; k++) known = known || SDL_fabsf(n->nodes[n->col_first[col] + k].y - feet) < SAME_FLOOR;
        if (known) continue;
        if (n->col_count[col] >= NAV_MAX_LAYERS || n->node_count >= NAV_MAX_NODES) {
            n->dropped++;
            continue;
        }
        n->nodes[n->node_count++] = (NavNode){ .y = feet, .col = (Uint16)col };
        n->col_count[col]++;
    }
}

/* ---- Pass 2: the links ------------------------------------------------------ */

/* Sweeps the box from above node a to above node b: at the higher one's
 * height, or else a step above the lower one (over a sill). True, with the
 * feet's height it went at, if nothing was in the way. */
static bool sweep(const Local *s, Vec3 a, Vec3 b, float *height)
{
    const Vec3 half = pmove_half(false);
    const float heights[2] = { SDL_max(a.y, b.y) + LIFT, SDL_min(a.y, b.y) + tune.step_height };
    for (int i = 0; i < 2; i++) {
        if (i == 1 && heights[1] <= heights[0]) break;
        const Vec3 from = vec3(a.x, heights[i] + half.y, a.z), to = vec3(b.x, heights[i] + half.y, b.z);
        Trace3 t;
        local_trace(s, from, to, half, &t);
        if (!t.start_solid && t.fraction >= 1.0f) {
            *height = heights[i];
            return true;
        }
    }
    return false;
}

/* The box set down at 'at' from 'height' lands on the node there. */
static bool lands(const Local *s, Vec3 at, float height)
{
    const Vec3 half = pmove_half(false);
    const Vec3 from = vec3(at.x, height + half.y, at.z);
    Trace3 t;
    local_trace(s, from, vec3(at.x, at.y + half.y - SAME_FLOOR, at.z), half, &t);
    return !t.start_solid && absf(t.end.y - half.y - at.y) < LANDS_WITHIN;
}

static void set_link(Nav *n, int from, int d, int to)
{
    NavNode *v = &n->nodes[from];
    const int layer = to - n->col_first[n->nodes[to].col];
    v->links |= (Uint8)(1u << d);
    v->link_layer |= (Uint16)(layer << (2 * d));
}

/* Tries the walk between node u and node v (v in direction d from u), both ways. */
static void link_pair(Nav *n, const Local *s, int u, int v, int d)
{
    const NavNode *a = &n->nodes[u], *b = &n->nodes[v];
    const float dy = b->y - a->y;
    const bool a_to_b = dy <= tune.step_height && -dy <= tune.zombie_max_drop && !(a->links & (1u << d));
    const bool b_to_a = -dy <= tune.step_height && dy <= tune.zombie_max_drop && !(b->links & (1u << opposite(d)));
    if (!a_to_b && !b_to_a) return;
    const Vec3 pa = nav_pos(n, u), pb = nav_pos(n, v);
    float height;
    if (!sweep(s, pa, pb, &height)) return;
    /* Level with each other (most pairs): swept clear at their height, the box is already on both. */
    const bool level = absf(dy) <= LIFT && height <= SDL_max(a->y, b->y) + LIFT;
    if (a_to_b && (level || lands(s, pb, height))) set_link(n, u, d, v);
    if (b_to_a && (level || lands(s, pa, height))) set_link(n, v, opposite(d), u);
}

static void link_column(Nav *n, const Local *s, int cx, int cz)
{
    const int col = cz * n->side_x + cx;
    for (int d = 0; d < NAV_DIRS / 2; d++) {
        const int ox = cx + DX[d], oz = cz + DZ[d];
        if (!column_inside(n, ox, oz)) continue;
        const int other = oz * n->side_x + ox;
        for (int i = 0; i < n->col_count[col]; i++) {
            for (int j = 0; j < n->col_count[other]; j++) {
                link_pair(n, s, n->col_first[col] + i, n->col_first[other] + j, d);
            }
        }
    }
}

/* ---- Building ---------------------------------------------------------------- */

typedef void (*ColumnPass)(Nav *n, const Local *s, int cx, int cz);

/* How many blocks of BLOCK x BLOCK columns cover the grid. */
static int block_count(const Nav *n)
{
    return ((n->side_x + BLOCK - 1) / BLOCK) * ((n->side_z + BLOCK - 1) / BLOCK);
}

/* Runs one pass over block number 'block' of the grid (counted along x,
 * then z), with the brushes near it. */
static void run_block(Nav *n, const Level *l, ColumnPass pass, int block)
{
    /* A block's brushes: those within reach of a box in it or its neighbours. */
    const float reach = pmove_half(false).x + n->cell * 1.5f;
    const int across = (n->side_x + BLOCK - 1) / BLOCK;
    const int bx = (block % across) * BLOCK, bz = (block / across) * BLOCK;
    const int ex = SDL_min(bx + BLOCK, n->side_x), ez = SDL_min(bz + BLOCK, n->side_z);
    Local s;
    local_gather(&s, l, n->x0 + (float)bx * n->cell - reach, n->z0 + (float)bz * n->cell - reach,
                 n->x0 + (float)(ex - 1) * n->cell + reach, n->z0 + (float)(ez - 1) * n->cell + reach);
    for (int cz = bz; cz < ez; cz++) {
        for (int cx = bx; cx < ex; cx++) pass(n, &s, cx, cz);
    }
}

/* Pass 3: a node that cannot walk level (within a step) to all 8 round it. */
static void mark_edges(Nav *n)
{
    for (int u = 0; u < n->node_count; u++) {
        NavNode *v = &n->nodes[u];
        int level = 0;
        for (int d = 0; d < NAV_DIRS; d++) {
            if (v->links & (1u << d)) level += absf(n->nodes[link_target(n, u, d)].y - v->y) <= tune.step_height;
        }
        if (level < NAV_DIRS) v->flags |= NAV_EDGE;
    }
}

/* True if the walk from a to b (feet, seen from above) passes through the
 * box lo..hi in x and z: the segment clipped by the box's two slabs. */
static bool walk_crosses(Vec3 a, Vec3 b, Vec3 lo, Vec3 hi)
{
    float t0 = 0.0f, t1 = 1.0f;
    const float from[2] = { a.x, a.z }, way[2] = { b.x - a.x, b.z - a.z };
    const float box_lo[2] = { lo.x, lo.z }, box_hi[2] = { hi.x, hi.z };
    for (int k = 0; k < 2; k++) {
        if (absf(way[k]) < 1e-6f) {
            if (from[k] < box_lo[k] || from[k] > box_hi[k]) return false;   /* beside it all the way */
            continue;
        }
        float e0 = (box_lo[k] - from[k]) / way[k], e1 = (box_hi[k] - from[k]) / way[k];
        if (e0 > e1) {
            const float swap = e0;
            e0 = e1;
            e1 = swap;
        }
        t0 = SDL_max(t0, e0);
        t1 = SDL_min(t1, e1);
        if (t0 > t1) return false;
    }
    return true;
}

/* Pass 4: a LOCKED door (level.h) is a wall to the monsters for good (it
 * opens only for the player), so every link whose walk passes through its
 * slab, grown by the body's half width, is cut. A plain door stays out of
 * the map: it opens as a monster comes to it (game/door.c). */
static void block_locked_doors(Nav *n, const Level *l)
{
    const Vec3 half = pmove_half(false);
    for (int k = 0; k < l->door_count; k++) {
        const LevelDoor *door = &l->doors[k];
        if (door->key == KEY_NONE) continue;
        const Vec3 lo = vec3_sub(door->slab.mins, vec3(half.x, 0.0f, half.z));
        const Vec3 hi = vec3_add(door->slab.maxs, vec3(half.x, 0.0f, half.z));
        for (int u = 0; u < n->node_count; u++) {
            NavNode *v = &n->nodes[u];
            for (int d = 0; d < NAV_DIRS; d++) {
                if (!(v->links & (1u << d))) continue;
                const Vec3 a = nav_pos(n, u), b = nav_pos(n, link_target(n, u, d));
                const float bottom = SDL_min(a.y, b.y), top = SDL_max(a.y, b.y) + half.y * 2.0f;
                if (top < lo.y || bottom > hi.y || !walk_crosses(a, b, lo, hi)) continue;
                v->links &= (Uint8)~(1u << d);
            }
        }
    }
}

void nav_build_begin(Nav *n, const Level *l)
{
    n->built = false;
    n->node_count = 0;
    n->dropped = 0;
    n->flow_target = -1;
    n->flow_slot = 0;
    n->flow_clock = 0;
    for (int s = 0; s < NAV_FLOW_SLOTS; s++) {
        n->flow_targets[s] = -1;
        n->flow_used[s] = 0;
        n->heap_count[s] = 0;
    }
    SDL_memset(n->seen, 0, sizeof n->seen);
    n->search_budget = -1;
    grid_setup(n, l);
    n->build_step = 0;
    n->build_steps = 2 * block_count(n);   /* every block's nodes, then every block's links */
}

bool nav_build_step(Nav *n, const Level *l, int blocks)
{
    if (n->built) return true;
    const int per_pass = block_count(n);
    /* The same blocks in the same order as a build in one go: the same nav. */
    for (; blocks > 0 && n->build_step < n->build_steps; blocks--, n->build_step++) {
        const bool nodes = n->build_step < per_pass;
        run_block(n, l, nodes ? build_column : link_column, nodes ? n->build_step : n->build_step - per_pass);
    }
    if (n->build_step < n->build_steps) return false;
    block_locked_doors(n, l);   /* once the links are all made */
    mark_edges(n);
    n->built = true;
    return true;
}

void nav_build(Nav *n, const Level *l)
{
    nav_build_begin(n, l);
    nav_build_step(n, l, n->build_steps);
}

/* ---- Finding and following ---------------------------------------------------- */

/* In column (cx, cz): the highest node from 'below' under the feet to a step above them. */
static int find_in_column(const Nav *n, int cx, int cz, Vec3 feet, float below)
{
    if (!column_inside(n, cx, cz)) return -1;
    const int col = cz * n->side_x + cx;
    int best = -1;
    for (int i = 0; i < n->col_count[col]; i++) {
        const int u = n->col_first[col] + i;
        const float y = n->nodes[u].y;
        if (y > feet.y + tune.step_height || y < feet.y - below) continue;
        if (best < 0 || y > n->nodes[best].y) best = u;
    }
    return best;
}

int nav_find(const Nav *n, Vec3 feet, float below)
{
    if (!n->built) return -1;
    const int cx = column_x(n, feet.x), cz = column_z(n, feet.z);
    const int own = find_in_column(n, cx, cz, feet, below);
    if (own >= 0) return own;
    int best = -1;
    float nearest = 0.0f;
    for (int d = 0; d < NAV_DIRS; d++) {
        const int u = find_in_column(n, cx + DX[d], cz + DZ[d], feet, below);
        if (u < 0) continue;
        const Vec3 p = nav_pos(n, u);
        const float dist = (p.x - feet.x) * (p.x - feet.x) + (p.z - feet.z) * (p.z - feet.z);
        if (best < 0 || dist < nearest) {
            best = u;
            nearest = dist;
        }
    }
    return best;
}

/* What a step from 'from' in direction d costs, metres: its length, more along an edge. */
static float step_cost(const Nav *n, int from, int d)
{
    const float length = (d & 1) ? n->cell * 1.41421356f : n->cell;   /* a diagonal: the cell times the square root of 2 */
    return (n->nodes[from].flags & NAV_EDGE) ? length * (1.0f + tune.zombie_edge_cost) : length;
}

int nav_downhill(const Nav *n, int node)
{
    if (!n->built || node < 0 || n->flow_target < 0) return -1;
    const NavNode *v = &n->nodes[node];
    int best = -1;
    float least = FLOW(n)[node];
    for (int d = 0; d < NAV_DIRS; d++) {
        if (!(v->links & (1u << d))) continue;
        const int u = link_target(n, node, d);
        const float walk = FLOW(n)[u] + step_cost(n, node, d);
        if (FLOW(n)[u] < FLOW(n)[node] && walk <= least + 0.001f) {
            best = u;
            least = walk;
        }
    }
    return best;
}

bool nav_line(const Nav *n, int from_node, Vec3 from, Vec3 to, int to_node)
{
    if (!n->built || from_node < 0) return false;
    const float dx = to.x - from.x, dz = to.z - from.z;
    const int steps = SDL_min((int)SDL_ceilf(SDL_sqrtf(dx * dx + dz * dz) / (n->cell * 0.25f)), 4096);
    int cur = from_node;
    int ccx = n->nodes[cur].col % n->side_x, ccz = n->nodes[cur].col / n->side_x;
    for (int i = 1; i <= steps; i++) {
        const float f = (float)i / (float)steps;
        const int cx = column_x(n, from.x + dx * f), cz = column_z(n, from.z + dz * f);
        if (cx == ccx && cz == ccz) continue;
        const int d = dir_of(cx - ccx, cz - ccz);
        if (d < 0 || !(n->nodes[cur].links & (1u << d))) return false;
        cur = link_target(n, cur, d);
        ccx = cx;
        ccz = cz;
    }
    return to_node < 0 || cur == to_node;
}

/* ---- The flow field: Dijkstra's search, backwards from the target -------------
 * The queue is a binary MIN-HEAP: heap[0] is the node with the shortest walk
 * found so far; each heap[i]'s children are heap[2i+1] and heap[2i+2], never
 * shorter than it. heap_pos says where a node sits, so a node whose walk
 * gets shorter can be moved up in place ("decrease key"). */

static void heap_place(Nav *n, int i, int node)
{
    HEAP(n)[i] = (Uint16)node;
    HEAP_POS(n)[node] = (Uint16)i;
}

/* Moves the node at i up while it is shorter than its parent. */
static void heap_up(Nav *n, int i)
{
    const int node = HEAP(n)[i];
    while (i > 0) {
        const int parent = (i - 1) / 2;
        if (FLOW(n)[HEAP(n)[parent]] <= FLOW(n)[node]) break;
        heap_place(n, i, HEAP(n)[parent]);
        i = parent;
    }
    heap_place(n, i, node);
}

/* Takes the shortest node out; the last one sinks from the top to its place. */
static int heap_pop(Nav *n)
{
    const int top = HEAP(n)[0];
    HEAP_POS(n)[top] = NOT_QUEUED;
    const int last = HEAP(n)[--HEAP_COUNT(n)];
    if (HEAP_COUNT(n) == 0) return top;
    int i = 0;
    for (;;) {
        const int l = 2 * i + 1, r = l + 1;
        int child = l;
        if (l >= HEAP_COUNT(n)) break;
        if (r < HEAP_COUNT(n) && FLOW(n)[HEAP(n)[r]] < FLOW(n)[HEAP(n)[l]]) child = r;
        if (FLOW(n)[HEAP(n)[child]] >= FLOW(n)[last]) break;
        heap_place(n, i, HEAP(n)[child]);
        i = child;
    }
    heap_place(n, i, last);
    return top;
}

/* A shorter walk found for 'node': into the queue, or up in it. */
static void heap_offer(Nav *n, int node, float walk)
{
    FLOW(n)[node] = walk;
    if (HEAP_POS(n)[node] == NOT_QUEUED) {
        heap_place(n, HEAP_COUNT(n)++, node);
    }
    heap_up(n, HEAP_POS(n)[node]);
}

float nav_walk(const Nav *n, int node)
{
    if (n->flow_target < 0 || node < 0 || node >= n->node_count) return NAV_FAR;
    return FLOW(n)[node];
}

/* Makes slot 'slot' the current field, and notes it was used now. */
static void use_slot(Nav *n, int slot)
{
    n->flow_slot = slot;
    n->flow_target = n->flow_targets[slot];
    n->flow_used[slot] = ++n->flow_clock;
}

/* A new search of the current field: no walk known, only the target queued. */
static void search_begin(Nav *n, int target)
{
    for (int i = 0; i < n->node_count; i++) {
        FLOW(n)[i] = NAV_FAR;
        HEAP_POS(n)[i] = NOT_QUEUED;
    }
    HEAP_COUNT(n) = 0;
    heap_offer(n, target, 0.0f);
}

/* True once 'node''s walk is final: found, and taken out of the queue. */
static bool settled(const Nav *n, int node)
{
    return FLOW(n)[node] < NAV_FAR && HEAP_POS(n)[node] == NOT_QUEUED;
}

/* Dijkstra's search, going on from where it stopped: takes out the nearest
 * queued node and offers its neighbours shorter walks, until 'node' is
 * settled (-1: until the queue is empty). 'budget': it stops there too
 * once the tick's share of nodes (Nav.search_budget) is spent. */
static void search_until(Nav *n, int node, bool budget)
{
    while (HEAP_COUNT(n) > 0) {
        if (node >= 0 && settled(n, node)) return;
        if (budget && n->search_budget == 0) return;   /* the rest on a later tick */
        if (budget && n->search_budget > 0) n->search_budget--;
        const int u = heap_pop(n);
        const NavNode *a = &n->nodes[u];
        const int cx = a->col % n->side_x, cz = a->col / n->side_x;
        /* Every node v that links TO u: in the column in direction d, linking back in the opposite one. */
        for (int d = 0; d < NAV_DIRS; d++) {
            const int ox = cx + DX[d], oz = cz + DZ[d];
            if (!column_inside(n, ox, oz)) continue;
            const int col = oz * n->side_x + ox, back = opposite(d);
            for (int j = 0; j < n->col_count[col]; j++) {
                const int v = n->col_first[col] + j;
                if (!(n->nodes[v].links & (1u << back)) || link_target(n, v, back) != u) continue;
                const float walk = FLOW(n)[u] + step_cost(n, v, back);
                if (walk < FLOW(n)[v]) heap_offer(n, v, walk);
            }
        }
    }
}

void nav_select(Nav *n, int target)
{
    if (!n->built || target < 0 || target >= n->node_count) return;
    if (target == n->flow_target) {
        n->flow_used[n->flow_slot] = ++n->flow_clock;
        return;
    }
    int oldest = 0;
    for (int s = 0; s < NAV_FLOW_SLOTS; s++) {
        if (n->flow_targets[s] == target) {   /* kept: its search goes on from where it stopped */
            use_slot(n, s);
            return;
        }
        if (n->flow_used[s] < n->flow_used[oldest]) oldest = s;
    }
    n->flow_targets[oldest] = target;
    use_slot(n, oldest);
    search_begin(n, target);
}

void nav_reach(Nav *n, int node)
{
    if (!n->built || n->flow_target < 0 || node < 0 || node >= n->node_count) return;
    search_until(n, node, true);
}

void nav_budget(Nav *n, int nodes)
{
    n->search_budget = nodes;
}

bool nav_known(const Nav *n, int node)
{
    if (!n->built || n->flow_target < 0 || node < 0 || node >= n->node_count) return false;
    return settled(n, node) || HEAP_COUNT(n) == 0;
}

void nav_flow(Nav *n, int target)
{
    nav_select(n, target);
    if (n->built && n->flow_target == target) search_until(n, -1, false);
}

/* ---- Nearest nodes ---------------------------------------------------------------- */

static float node_distance2(const Nav *n, int node, Vec3 p)
{
    const Vec3 q = nav_pos(n, node);
    return (q.x - p.x) * (q.x - p.x) + (q.y - p.y) * (q.y - p.y) + (q.z - p.z) * (q.z - p.z);
}

int nav_nearest(const Nav *n, Vec3 pos, float radius)
{
    if (!n->built) return -1;
    const int cx = column_x(n, pos.x), cz = column_z(n, pos.z), r = (int)SDL_ceilf(radius / n->cell);
    int best = -1;
    float least = radius * radius;
    for (int z = cz - r; z <= cz + r; z++) {
        for (int x = cx - r; x <= cx + r; x++) {
            if (!column_inside(n, x, z)) continue;
            const int col = z * n->side_x + x;
            for (int i = 0; i < n->col_count[col]; i++) {
                const int u = n->col_first[col] + i;
                if (n->nodes[u].y > pos.y + tune.step_height) continue;
                const float d = node_distance2(n, u, pos);
                if (d < least) {
                    best = u;
                    least = d;
                }
            }
        }
    }
    return best;
}

/* A breadth-first walk over the links from 'from': scratch[] is the queue
 * of nodes to visit, seen[] marks those already queued (cleared again at
 * the end, for the next call). */
int nav_nearest_reachable(Nav *n, int from, Vec3 to)
{
    if (!n->built || from < 0) return -1;
    int head = 0, tail = 0, best = from;
    float least = node_distance2(n, from, to);
    n->scratch[tail++] = (Uint16)from;
    n->seen[from] = 1;
    while (head < tail) {
        const int u = n->scratch[head++];
        const float d = node_distance2(n, u, to);
        if (d < least) {
            best = u;
            least = d;
        }
        for (int dir = 0; dir < NAV_DIRS; dir++) {
            if (!(n->nodes[u].links & (1u << dir))) continue;
            const int v = link_target(n, u, dir);
            if (n->seen[v]) continue;
            n->seen[v] = 1;
            n->scratch[tail++] = (Uint16)v;
        }
    }
    for (int i = 0; i < tail; i++) n->seen[n->scratch[i]] = 0;
    return best;
}
