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

/* What stepping onto a node by a barrel costs, on top of the step: metres
 * of walk (the method's own number: long enough that any way round is shorter). */
static const float BARREL_DETOUR = 12.0f;
/* How far above or below a node's feet a barrel's feet may stand and still be in its way, metres. */
static const float BARREL_LEVEL = 1.0f;

/* Fields kept: a World's bot heads for a keycard and for its next goal
 * (a terminal, the exit) by turns, and a test plays two Worlds side by side. */
enum { WAY_SLOTS = 6 };

static const Uint16 NOT_QUEUED = 0xFFFFu;
/* The 8 directions in nav.h's order: E, NE, N, NW, W, SW, S, SE. */
static const int DX[NAV_DIRS] = { 1, 1, 0, -1, -1, -1, 0, 1 };
static const int DZ[NAV_DIRS] = { 0, 1, 1, 1, 0, -1, -1, -1 };

/* One field: what it was made for (its key), and its search. */
typedef struct WayField {
    bool   used;
    int    node_count, side_x, side_z, goal;   /* the key: the map ... */
    float  x0, z0, goal_y;                     /* ... and the goal ... */
    BotWayExtras extras;                       /* ... and the extras (a copy) */
    Uint8  by_barrel[NAV_MAX_NODES];           /* 1: the node is in a barrel's square (the detour) */
    Uint32 last_used;
    float  walk[NAV_MAX_NODES];                /* metres to the goal; NAV_FAR: not reached (yet) */
    Uint16 heap[NAV_MAX_NODES];
    Uint16 heap_pos[NAV_MAX_NODES];
    int    heap_count;
} WayField;

static WayField g_fields[WAY_SLOTS];   /* static: about 3.5 MB, in the program's memory */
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

/* True if two sets of extras are the same, bridge for bridge and barrel for barrel. */
static bool same_extras(const BotWayExtras *x, const BotWayExtras *y)
{
    if (x->bridge_count != y->bridge_count || x->barrel_count != y->barrel_count || x->barrel_reach != y->barrel_reach) {
        return false;
    }
    for (int k = 0; k < x->bridge_count; k++) {
        if (x->bridge_a[k] != y->bridge_a[k] || x->bridge_b[k] != y->bridge_b[k] || x->bridge_cost[k] != y->bridge_cost[k]) {
            return false;
        }
    }
    for (int k = 0; k < x->barrel_count; k++) {
        const Vec3 p = x->barrels[k], q = y->barrels[k];
        if (p.x != q.x || p.y != q.y || p.z != q.z) return false;
    }
    return true;
}

static bool same_key(const WayField *f, const Nav *n, const BotWayExtras *x, int goal)
{
    return f->used && same_extras(&f->extras, x) && f->goal == goal && f->node_count == n->node_count && f->side_x == n->side_x &&
           f->side_z == n->side_z && f->x0 == n->x0 && f->z0 == n->z0 && f->goal_y == n->nodes[goal].y;
}

/* The field for 'goal' on 'n': a kept one, or a new one in the slot used
 * longest ago, its search only begun. */
/* Marks the nodes of 'f' in the squares round its barrels (f->by_barrel). */
static void mark_barrels(WayField *f, const Nav *n)
{
    SDL_memset(f->by_barrel, 0, sizeof f->by_barrel);
    const BotWayExtras *x = &f->extras;
    for (int k = 0; k < x->barrel_count; k++) {
        const Vec3 b = x->barrels[k];
        /* The columns whose middles (x0 + i * cell) lie within the square. */
        const int i0 = SDL_max(0, (int)SDL_ceilf((b.x - x->barrel_reach - n->x0) / n->cell));
        const int i1 = SDL_min(n->side_x - 1, (int)SDL_floorf((b.x + x->barrel_reach - n->x0) / n->cell));
        const int j0 = SDL_max(0, (int)SDL_ceilf((b.z - x->barrel_reach - n->z0) / n->cell));
        const int j1 = SDL_min(n->side_z - 1, (int)SDL_floorf((b.z + x->barrel_reach - n->z0) / n->cell));
        for (int j = j0; j <= j1; j++) {
            for (int i = i0; i <= i1; i++) {
                const int col = j * n->side_x + i;
                for (int m = 0; m < n->col_count[col]; m++) {
                    const int v = n->col_first[col] + m;
                    if (SDL_fabsf(n->nodes[v].y - b.y) < BARREL_LEVEL) f->by_barrel[v] = 1;
                }
            }
        }
    }
}

/* What stepping onto node 'u' costs besides the step: the detour round a barrel. */
static float extra_cost(const WayField *f, int u)
{
    return f->by_barrel[u] ? BARREL_DETOUR : 0.0f;
}

static WayField *field_for(const Nav *n, const BotWayExtras *x, int goal)
{
    WayField *oldest = &g_fields[0];
    for (int s = 0; s < WAY_SLOTS; s++) {
        WayField *f = &g_fields[s];
        if (same_key(f, n, x, goal)) {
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
    f->extras = *x;   /* a copy: the caller's may change next tick */
    mark_barrels(f, n);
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
                const float walk = f->walk[u] + step_cost(n, v, back) + extra_cost(f, u);
                if (walk < f->walk[v]) heap_offer(f, v, walk);
            }
        }
        /* The bridges: both ways, so the node at u's other end walks here over it. */
        const BotWayExtras *x = &f->extras;
        for (int k = 0; k < x->bridge_count; k++) {
            const int v = x->bridge_a[k] == u ? x->bridge_b[k] : x->bridge_b[k] == u ? x->bridge_a[k] : -1;
            const float walk = f->walk[u] + x->bridge_cost[k] + extra_cost(f, u);
            if (v >= 0 && walk < f->walk[v]) heap_offer(f, v, walk);
        }
    }
}

/* The field for 'goal', searched as far as 'from'; NULL when there can be none. */
static WayField *ready(const Nav *n, const BotWayExtras *extras, int goal, int from)
{
    static const BotWayExtras NONE = { 0 };
    if (!n->built || goal < 0 || from < 0 || goal >= n->node_count || from >= n->node_count) return NULL;
    WayField *f = field_for(n, extras != NULL ? extras : &NONE, goal);
    search(f, n, from);
    return f;
}

float bot_way_walk(const Nav *n, const BotWayExtras *extras, int goal, int from)
{
    const WayField *f = ready(n, extras, goal, from);
    return f != NULL ? f->walk[from] : NAV_FAR;
}

int bot_way_next(const Nav *n, const BotWayExtras *extras, int goal, int from)
{
    const WayField *f = ready(n, extras, goal, from);
    if (f == NULL || f->walk[from] >= NAV_FAR) return -1;
    const NavNode *v = &n->nodes[from];
    int best = -1;
    float least = f->walk[from];
    for (int d = 0; d < NAV_DIRS; d++) {
        if (!(v->links & (1u << d))) continue;
        const int u = link_target(n, from, d);
        const float walk = f->walk[u] + step_cost(n, from, d) + extra_cost(f, u);
        if (f->walk[u] < f->walk[from] && walk <= least + 0.001f) {
            best = u;
            least = walk;
        }
    }
    const BotWayExtras *x = &f->extras;   /* a bridge from here, if it is shorter still */
    for (int k = 0; k < x->bridge_count; k++) {
        const int u = x->bridge_a[k] == from ? x->bridge_b[k] : x->bridge_b[k] == from ? x->bridge_a[k] : -1;
        if (u < 0) continue;
        const float walk = f->walk[u] + x->bridge_cost[k] + extra_cost(f, u);
        if (f->walk[u] < f->walk[from] && walk <= least + 0.001f) {
            best = u;
            least = walk;
        }
    }
    return best;
}

bool bot_way_clear(const BotWayExtras *extras, Vec3 from, Vec3 to)
{
    if (extras == NULL) return true;
    const float dx = to.x - from.x, dz = to.z - from.z;
    for (int k = 0; k < extras->barrel_count; k++) {
        const Vec3 b = extras->barrels[k];
        const float r = extras->barrel_reach;
        /* The share of the line inside the square, axis by axis (slabs). */
        float t0 = 0.0f, t1 = 1.0f;
        const float starts[2] = { from.x - b.x, from.z - b.z }, ways[2] = { dx, dz };
        for (int a = 0; a < 2 && t0 <= t1; a++) {
            if (SDL_fabsf(ways[a]) < 1e-6f) {
                if (SDL_fabsf(starts[a]) >= r) t0 = 2.0f;   /* alongside, outside: misses */
                continue;
            }
            float e0 = (-r - starts[a]) / ways[a], e1 = (r - starts[a]) / ways[a];
            if (e0 > e1) {
                const float swap = e0;
                e0 = e1;
                e1 = swap;
            }
            t0 = SDL_max(t0, e0);
            t1 = SDL_min(t1, e1);
        }
        if (t0 <= t1 && SDL_fabsf(from.y - b.y) < BARREL_LEVEL) return false;
    }
    return true;
}
