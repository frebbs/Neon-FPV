/* =============================================================================
 * game/bot_way.c: the demo bot's own flow fields (see bot_way.h)
 *
 * The same search as the monsters' (game/nav.c): a binary min-heap of node
 * numbers, nearest first, run backwards from the goal over the links that
 * lead INTO each node. Kept apart from nav.c because that one writes into
 * the World's Nav, and the bot may only read it.
 * ============================================================================= */
#include "game/bot_way.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"

enum { WAY_SLOTS = 2 };   /* fields kept: one per World a test plays side by side */

static const Uint16 NOT_QUEUED = 0xFFFFu;
/* The 8 directions in nav.h's order: E, NE, N, NW, W, SW, S, SE. */
static const int DX[NAV_DIRS] = { 1, 1, 0, -1, -1, -1, 0, 1 };
static const int DZ[NAV_DIRS] = { 0, 1, 1, 1, 0, -1, -1, -1 };

/* One field: what it was made for (its key), and its search. */
typedef struct WayField {
    bool   used;
    int    node_count, side_x, side_z, goal;   /* the key: the map ... */
    float  x0, z0, goal_y;                     /* ... and the goal */
    Uint32 last_used;
    float  walk[NAV_MAX_NODES];                /* metres to the goal; NAV_FAR: not reached (yet) */
    Uint16 heap[NAV_MAX_NODES];
    Uint16 heap_pos[NAV_MAX_NODES];
    int    heap_count;
} WayField;

static WayField g_fields[WAY_SLOTS];   /* static: 1 MB, in the program's memory */
static Uint32 g_clock;

/* The node 'v' links to in direction d (it has that link). */
static int link_target(const Nav *n, int v, int d)
{
    const NavNode *a = &n->nodes[v];
    const int col = a->col + DX[d] + DZ[d] * n->side_x;
    return n->col_first[col] + ((a->link_layer >> (2 * d)) & 3);
}

/* What the walk from 'from' in direction d costs: its length, more along an edge (as nav.c counts it). */
static float step_cost(const Nav *n, int from, int d)
{
    const float length = (d & 1) ? n->cell * 1.41421356f : n->cell;
    return (n->nodes[from].flags & NAV_EDGE) ? length * (1.0f + tune.zombie_edge_cost) : length;
}

static void heap_place(WayField *f, int i, int node)
{
    f->heap[i] = (Uint16)node;
    f->heap_pos[node] = (Uint16)i;
}

static void heap_up(WayField *f, int i)
{
    const int node = f->heap[i];
    while (i > 0) {
        const int parent = (i - 1) / 2;
        if (f->walk[f->heap[parent]] <= f->walk[node]) break;
        heap_place(f, i, f->heap[parent]);
        i = parent;
    }
    heap_place(f, i, node);
}

static int heap_pop(WayField *f)
{
    const int top = f->heap[0];
    f->heap_pos[top] = NOT_QUEUED;
    const int last = f->heap[--f->heap_count];
    if (f->heap_count == 0) return top;
    int i = 0;
    for (;;) {
        const int l = 2 * i + 1, r = l + 1;
        if (l >= f->heap_count) break;
        const int child = (r < f->heap_count && f->walk[f->heap[r]] < f->walk[f->heap[l]]) ? r : l;
        if (f->walk[f->heap[child]] >= f->walk[last]) break;
        heap_place(f, i, f->heap[child]);
        i = child;
    }
    heap_place(f, i, last);
    return top;
}

static void heap_offer(WayField *f, int node, float walk)
{
    f->walk[node] = walk;
    if (f->heap_pos[node] == NOT_QUEUED) heap_place(f, f->heap_count++, node);
    heap_up(f, f->heap_pos[node]);
}

static bool same_key(const WayField *f, const Nav *n, int goal)
{
    return f->used && f->goal == goal && f->node_count == n->node_count && f->side_x == n->side_x &&
           f->side_z == n->side_z && f->x0 == n->x0 && f->z0 == n->z0 && f->goal_y == n->nodes[goal].y;
}

/* The field for 'goal' on 'n': a kept one, or a new one in the slot used
 * longest ago, its search only begun. */
static WayField *field_for(const Nav *n, int goal)
{
    WayField *oldest = &g_fields[0];
    for (int s = 0; s < WAY_SLOTS; s++) {
        WayField *f = &g_fields[s];
        if (same_key(f, n, goal)) {
            f->last_used = ++g_clock;
            return f;
        }
        if (f->last_used < oldest->last_used) oldest = f;
    }
    /* Field by field: a WayField is far too big for a compound literal on the stack. */
    WayField *f = oldest;
    f->used = true;
    f->node_count = n->node_count;
    f->side_x = n->side_x;
    f->side_z = n->side_z;
    f->goal = goal;
    f->x0 = n->x0;
    f->z0 = n->z0;
    f->goal_y = n->nodes[goal].y;
    f->last_used = ++g_clock;
    f->heap_count = 0;
    for (int i = 0; i < n->node_count; i++) {
        f->walk[i] = NAV_FAR;
        f->heap_pos[i] = NOT_QUEUED;
    }
    heap_offer(f, goal, 0.0f);
    return f;
}

/* Goes on with the search until node 'until' is final, or nothing is left. */
static void search(WayField *f, const Nav *n, int until)
{
    while (f->heap_count > 0) {
        if (f->walk[until] < NAV_FAR && f->heap_pos[until] == NOT_QUEUED) return;   /* final */
        const int u = heap_pop(f);
        const int cx = n->nodes[u].col % n->side_x, cz = n->nodes[u].col / n->side_x;
        /* Every node v that links TO u: in the column in direction d, linking back the opposite way. */
        for (int d = 0; d < NAV_DIRS; d++) {
            const int ox = cx + DX[d], oz = cz + DZ[d];
            if (ox < 0 || oz < 0 || ox >= n->side_x || oz >= n->side_z) continue;
            const int col = oz * n->side_x + ox, back = (d + NAV_DIRS / 2) % NAV_DIRS;
            for (int j = 0; j < n->col_count[col]; j++) {
                const int v = n->col_first[col] + j;
                if (!(n->nodes[v].links & (1u << back)) || link_target(n, v, back) != u) continue;
                const float walk = f->walk[u] + step_cost(n, v, back);
                if (walk < f->walk[v]) heap_offer(f, v, walk);
            }
        }
    }
}

/* The field for 'goal', searched as far as 'from'; NULL when there can be none. */
static WayField *ready(const Nav *n, int goal, int from)
{
    if (!n->built || goal < 0 || from < 0 || goal >= n->node_count || from >= n->node_count) return NULL;
    WayField *f = field_for(n, goal);
    search(f, n, from);
    return f;
}

float bot_way_walk(const Nav *n, int goal, int from)
{
    const WayField *f = ready(n, goal, from);
    return f != NULL ? f->walk[from] : NAV_FAR;
}

int bot_way_next(const Nav *n, int goal, int from)
{
    const WayField *f = ready(n, goal, from);
    if (f == NULL || f->walk[from] >= NAV_FAR) return -1;
    const NavNode *v = &n->nodes[from];
    int best = -1;
    float least = f->walk[from];
    for (int d = 0; d < NAV_DIRS; d++) {
        if (!(v->links & (1u << d))) continue;
        const int u = link_target(n, from, d);
        const float walk = f->walk[u] + step_cost(n, from, d);
        if (f->walk[u] < f->walk[from] && walk <= least + 0.001f) {
            best = u;
            least = walk;
        }
    }
    return best;
}
