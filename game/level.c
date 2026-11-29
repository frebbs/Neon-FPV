/* =============================================================================
 * game/level.c: the materials and the helpers that build levels (level.h)
 * ============================================================================= */
#include "game/level.h"

#include <SDL3/SDL.h>
#include "game/depth3d/depth3d.h"   /* the pattern numbers */

/* The look of each material: design, so it stays in code. Colours are
 * albedo (0..1, the share of light a surface sends back); 'emissive' is its
 * own glow (above 1 blooms). A cool, grey-blue station with warm accents. */
static const MaterialDef MATERIALS[MAT_COUNT] = {
    [MAT_FLOOR]   = { "floor",   { 0.36f, 0.38f, 0.42f, 1 }, 0.0f, DEPTH3_PATTERN_GRATING, false, false },
    [MAT_WALL]    = { "wall",    { 0.46f, 0.50f, 0.56f, 1 }, 0.0f, DEPTH3_PATTERN_PANELS,  false, false },
    [MAT_TRIM]    = { "trim",    { 0.16f, 0.17f, 0.20f, 1 }, 0.0f, DEPTH3_PATTERN_PLAIN,   false, false },
    [MAT_LIGHT]   = { "light",   { 0.75f, 0.92f, 1.00f, 1 }, 3.5f, DEPTH3_PATTERN_PLAIN,   false, false },
    [MAT_LAVA]    = { "lava",    { 1.00f, 0.42f, 0.10f, 1 }, 2.6f, DEPTH3_PATTERN_LAVA,    true,  false },
    [MAT_ROCK]    = { "rock",    { 0.34f, 0.24f, 0.30f, 1 }, 0.0f, DEPTH3_PATTERN_ROCK,    false, false },
    [MAT_HAZARD]  = { "hazard",  { 0.85f, 0.65f, 0.10f, 1 }, 0.0f, DEPTH3_PATTERN_STRIPES, false, false },
    [MAT_CRATE]   = { "crate",   { 0.55f, 0.36f, 0.20f, 1 }, 0.0f, DEPTH3_PATTERN_PANELS,  false, false },
    [MAT_WARNING] = { "warning", { 1.00f, 0.15f, 0.08f, 1 }, 3.0f, DEPTH3_PATTERN_PLAIN,   false, false },
    [MAT_CLIP]    = { "clip",    { 0.00f, 0.00f, 0.00f, 1 }, 0.0f, DEPTH3_PATTERN_PLAIN,   false, true },
    /* The outpost's: rust-ochre dust, off-white plating, teal glass. */
    [MAT_SAND]    = { "sand",    { 0.56f, 0.36f, 0.25f, 1 }, 0.0f, DEPTH3_PATTERN_SAND,    false, false },
    [MAT_HULL]    = { "hull",    { 0.66f, 0.66f, 0.63f, 1 }, 0.0f, DEPTH3_PATTERN_HULL,    false, false },
    [MAT_GLASS]   = { "glass",   { 0.30f, 0.85f, 0.95f, 1 }, 1.8f, DEPTH3_PATTERN_GLASS,   false, false },
    /* The forest's: dark moss, a toxic green pool, pale old stone. */
    [MAT_MOSS]    = { "moss",    { 0.13f, 0.22f, 0.15f, 1 }, 0.0f, DEPTH3_PATTERN_SAND,    false, false },
    [MAT_TOXIC]   = { "toxic",   { 0.35f, 1.00f, 0.30f, 1 }, 2.2f, DEPTH3_PATTERN_LAVA,    true,  false },
    [MAT_RUIN]    = { "ruin",    { 0.42f, 0.44f, 0.38f, 1 }, 0.0f, DEPTH3_PATTERN_PANELS,  false, false },
};

const MaterialDef *material_def(int m)
{
    return &MATERIALS[(m >= 0 && m < MAT_COUNT) ? m : MAT_WALL];
}

/* The wear each material shows (level.h's SurfaceDetail): faint, over its
 * pattern. Glowing materials (lights, lava, glass) and the hazard stripes
 * stay clean: the neon look is in them. Unlisted rows are zero: no detail. */
static const MaterialDetail DETAILS[MAT_COUNT] = {
    [MAT_FLOOR] = { SURFACE_GRIME,    1.0f },
    [MAT_WALL]  = { SURFACE_GRIME,    0.8f },
    [MAT_TRIM]  = { SURFACE_PLATING,  0.9f },
    [MAT_ROCK]  = { SURFACE_ROCK,     1.2f },
    [MAT_CRATE] = { SURFACE_PLATING,  0.8f },
    [MAT_SAND]  = { SURFACE_ROCK,     0.8f },
    [MAT_HULL]  = { SURFACE_GRIME,    0.7f },
    [MAT_MOSS]  = { SURFACE_ROCK,     0.8f },   /* grain: the bark's long fibres read as planks on the ground */
    [MAT_RUIN]  = { SURFACE_CONCRETE, 1.2f },
};

const MaterialDetail *material_detail(int m)
{
    return &DETAILS[(m >= 0 && m < MAT_COUNT) ? m : MAT_WALL];
}

void level_clear(Level *l)
{
    SDL_memset(l, 0, sizeof *l);
}

static Brush3 *new_brush(Level *l)
{
    if (l->brush_count >= LEVEL_MAX_BRUSHES) {
        l->dropped++;
        return NULL;
    }
    return &l->brushes[l->brush_count++];
}

Brush3 *level_box(Level *l, Vec3 mins, Vec3 maxs, Material m)
{
    Brush3 *b = new_brush(l);
    if (b != NULL) brush3_box(b, mins, maxs, (int)m);
    return b;
}

Brush3 *level_ramp(Level *l, Vec3 mins, Vec3 maxs, Vec3 low_side, float low_height, Material m)
{
    Brush3 *b = level_box(l, mins, maxs, m);
    if (b == NULL) return NULL;
    /* The slope runs along the axis of 'low_side', over the box's length on it. */
    const bool along_x = SDL_fabsf(low_side.x) > 0.5f;
    const float length = along_x ? maxs.x - mins.x : maxs.z - mins.z;
    const float drop = (maxs.y - mins.y) - low_height;
    /* Two points of the slope: the top edge at the high side, and the low
     * side's edge 'low_height' up. The slope's outward normal leans up and
     * towards the low side: (low_side * drop + up * length), normalised by the cut. */
    const Vec3 high_top = vec3(along_x ? (low_side.x > 0 ? mins.x : maxs.x) : mins.x, maxs.y,
                               along_x ? mins.z : (low_side.z > 0 ? mins.z : maxs.z));
    const Vec3 normal = vec3_add(vec3_scale(low_side, drop), vec3(0.0f, length, 0.0f));
    brush3_cut(b, high_top, normal);
    return b;
}

void level_stairs(Level *l, Vec3 start, Vec3 dir, int steps, float rise, float tread, float width, Material m)
{
    /* 'side' is across the stairs, in the floor. */
    const Vec3 side = vec3(SDL_fabsf(dir.z), 0.0f, SDL_fabsf(dir.x));
    for (int i = 0; i < steps; i++) {
        const Vec3 front = vec3_add(start, vec3_scale(dir, tread * (float)i));
        const Vec3 back = vec3_add(front, vec3_scale(dir, tread));
        const Vec3 a = vec3_sub(front, vec3_scale(side, width * 0.5f));
        const Vec3 b = vec3_add(back, vec3_scale(side, width * 0.5f));
        const Vec3 mins = vec3(SDL_min(a.x, b.x), start.y, SDL_min(a.z, b.z));
        const Vec3 maxs = vec3(SDL_max(a.x, b.x), start.y + rise * (float)(i + 1), SDL_max(a.z, b.z));
        level_box(l, mins, maxs, m);
    }
}

Brush3 *level_prism(Level *l, Vec3 base, float radius, float height, int sides, Material m)
{
    Brush3 *b = new_brush(l);
    if (b != NULL) brush3_prism(b, base, radius, height, sides, (int)m);
    return b;
}

void level_light(Level *l, Vec3 pos, float radius, Color color)
{
    if (l->light_count >= LEVEL_MAX_LIGHTS) {
        l->dropped++;
        return;
    }
    l->lights[l->light_count++] = (LevelLight){ .pos = pos, .radius = radius, .color = color };
}

void level_route(Level *l, float x, float z, float seconds, bool hop)
{
    if (l->route_count >= LEVEL_MAX_LEGS) {
        l->dropped++;
        return;
    }
    l->route[l->route_count++] = (LevelLeg){ .x = x, .z = z, .seconds = seconds, .hop = hop };
}

void level_thing(Level *l, ThingType type, Vec3 pos, float yaw)
{
    if (l->thing_count >= LEVEL_MAX_THINGS) {
        l->dropped++;
        return;
    }
    l->things[l->thing_count++] = (LevelThing){ .type = type, .pos = pos, .yaw = yaw };
}

void level_monster(Level *l, int kind, Vec3 pos, float yaw)
{
    const int before = l->thing_count;
    level_thing(l, THING_MONSTER, pos, yaw);
    if (l->thing_count > before) l->things[before].kind = kind;   /* added (not refused by a full array) */
}

void level_exit(Level *l, Vec3 pos)
{
    level_thing(l, THING_EXIT, pos, 0.0f);
}

/* The brushes that may touch the box lo..hi, as a set of bits (the grid's,
 * level_grid.c), or every brush when the level has no grid or the box is
 * large. Walk it with next_brush. */
typedef struct BrushSet {
    Uint64 bits[LEVEL_MAX_BRUSHES / 64];
} BrushSet;

static void brush_set(const Level *l, Vec3 lo, Vec3 hi, BrushSet *s)
{
    if (level_gather(l, lo, hi, s->bits)) return;
    SDL_memset(s->bits, 0, sizeof s->bits);
    for (int i = 0; i < l->brush_count; i++) s->bits[i / 64] |= (Uint64)1 << (i % 64);
}

/* The lowest brush number in the set from 'from' on, -1 when none is left:
 * the brushes come out in their order, as a loop over all of them would
 * meet them (so a trace's result does not depend on the grid). */
static int next_brush(const BrushSet *s, int from)
{
    for (int w = from / 64; w < LEVEL_MAX_BRUSHES / 64; w++) {
        Uint64 bits = s->bits[w];
        if (w == from / 64) bits &= ~(Uint64)0 << (from % 64);   /* drop the ones before 'from' */
        if (bits != 0) return w * 64 + __builtin_ctzll(bits);  /* the lowest bit set: count its trailing zeros */
    }
    return -1;
}

Vec3 level_door_offset(const LevelDoor *d)
{
    return vec3_scale(d->slide, SDL_clamp(d->open, 0.0f, 1.0f));
}

int level_hit_material(const Level *l, int hit)
{
    if (hit >= LEVEL_DOOR_HIT && hit < LEVEL_DOOR_HIT + l->door_count) return l->doors[hit - LEVEL_DOOR_HIT].slab.material;
    return (hit >= 0 && hit < l->brush_count && hit < LEVEL_MAX_BRUSHES) ? l->brushes[hit].material : -1;
}

/* A door fully open is out of the way (its slab tucked into the wall or
 * the floor beside the doorway), so the traces skip it. */
static bool door_in_way(const LevelDoor *d)
{
    return d->open < 1.0f;
}

bool level_point_solid(const Level *l, Vec3 p, float margin)
{
    BrushSet s;
    brush_set(l, p, p, &s);
    for (int i = next_brush(&s, 0); i >= 0; i = next_brush(&s, i + 1)) {
        if (brush3_contains(&l->brushes[i], p, margin)) return true;
    }
    for (int k = 0; k < l->door_count; k++) {
        const LevelDoor *d = &l->doors[k];
        if (door_in_way(d) && brush3_contains(&d->slab, vec3_sub(p, level_door_offset(d)), margin)) return true;
    }
    return false;
}

/* The doors, after the brushes: rather than move a slab, the move is
 * shifted back by the slab's offset (the same thing seen from the slab),
 * and the share of the move made is the same either way. */
static void trace_doors(const Level *l, Vec3 start, Vec3 end, Vec3 half, Trace3 *t)
{
    for (int k = 0; k < l->door_count && !t->all_solid; k++) {
        const LevelDoor *d = &l->doors[k];
        if (!door_in_way(d)) continue;
        const Vec3 o = level_door_offset(d);
        const Vec3 s = vec3_sub(start, o), e = vec3_sub(end, o);
        if (brush3_trace_may_touch(&d->slab, s, e, half)) brush3_trace_clip(t, &d->slab, LEVEL_DOOR_HIT + k, s, e, half);
    }
}

void level_trace(const Level *l, Vec3 start, Vec3 end, Vec3 half, Trace3 *t)
{
    /* The brushes near the move (the grid), the cheap box test first. */
    const Vec3 lo = vec3(SDL_min(start.x, end.x) - half.x, 0.0f, SDL_min(start.z, end.z) - half.z);
    const Vec3 hi = vec3(SDL_max(start.x, end.x) + half.x, 0.0f, SDL_max(start.z, end.z) + half.z);
    BrushSet s;
    brush_set(l, lo, hi, &s);
    brush3_trace_begin(t);
    for (int i = next_brush(&s, 0); i >= 0 && !t->all_solid; i = next_brush(&s, i + 1)) {
        const Brush3 *b = &l->brushes[i];
        if (brush3_trace_may_touch(b, start, end, half)) brush3_trace_clip(t, b, i, start, end, half);
    }
    trace_doors(l, start, end, half, t);
    brush3_trace_finish(t, start, end);
}

bool level_box_fits(const Level *l, Vec3 centre, Vec3 half)
{
    Trace3 t;
    level_trace(l, centre, centre, half, &t);
    return !t.start_solid;
}

bool level_box_touches_lava(const Level *l, Vec3 centre, Vec3 half, float margin)
{
    const Vec3 grown = vec3_add(half, vec3(margin, margin, margin));
    BrushSet s;
    brush_set(l, vec3_sub(centre, grown), vec3_add(centre, grown), &s);
    for (int i = next_brush(&s, 0); i >= 0; i = next_brush(&s, i + 1)) {
        const Brush3 *b = &l->brushes[i];
        if (!material_def(b->material)->lava || !brush3_trace_may_touch(b, centre, centre, grown)) continue;
        Trace3 t;
        brush3_trace_begin(&t);
        brush3_trace_clip(&t, b, i, centre, centre, grown);
        if (t.start_solid) return true;
    }
    return false;
}
