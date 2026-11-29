/* =============================================================================
 * game/flora_draw.c: the level's trees, plants and rocks into the 3D pass
 *
 * Each prop is rebuilt from its seed every frame (game/flora.h): the same
 * seed always gives the same shape, so nothing is stored. The shapes are the
 * engine's (render3d/props3d.h, decided 2026-11-29: the engine's world kit),
 * dressed as this world's alien jungle:
 *   - a FROND tree is the engine's palm (a leaning trunk under drooping
 *     fronds whose tips glow), with this game's glowing bud on its crown;
 *   - a FUNGUS tree is one tall mushroom (a pale stalk under a wide cap with
 *     glowing gills), with this game's glowing pods hanging from its rim;
 *   - a CORAL tree is the engine's bare dead tree in coral pink, with this
 *     game's glowing crystal on every twig's tip;
 *   - the small plants: glowing BULBS (a cluster of small glowing caps on
 *     thin stems), a FERN (a leafy bush with glowing tips), GRASS;
 *   - a ROCK is a brush (drawn with the level); round its foot lie a few
 *     small stones and, on some, a cluster of tiny glowing caps.
 * Everything sways in one WIND (Props3View): two slow waves in the World's
 * time, each prop a little out of step with the next, its top swinging most.
 *
 * The parts this game adds (the bud, the pods, the crystals) are GEMS (two
 * pyramids base to base), placed where the engine's shape puts its crown,
 * rim or twigs and bent by the same wind, so they stay on as it sways: the
 * engine has no public way to bend a point of a prop, so this file follows
 * render3d/props3d.c's wind and the walk of its trunks and branches (a gap
 * logged in ENGINE_CANDIDATES.md). Drawing only: it reads the Level and
 * never changes it.
 *
 * THE BUDGET: a near tree is about 150 to 350 triangles, a far one about a
 * third of that; props beyond tune.flora_draw_distance, or behind the eye,
 * are not drawn at all, and plants only nearer than tune.flora_plant_distance
 * (tests/test_flora.c counts a forest's triangles).
 * ============================================================================= */
#include "game/flora.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"
#include "render3d/depth3d.h"
#include "render3d/props3d.h"
#include "render3d/shape3d.h"   /* Paint, color_mix */

static const Vec3 UP = { 0.0f, 1.0f, 0.0f };

/* The colours of the jungle (art direction: stays in code). */
static const Paint BARK      = { { 0.20f, 0.12f, 0.19f, 1 }, 0.0f };
static const Paint FROND     = { { 0.08f, 0.42f, 0.36f, 1 }, 0.0f };
static const Paint FROND_TIP = { { 0.30f, 1.00f, 0.75f, 1 }, 0.9f };
static const Paint BUD       = { { 1.00f, 0.55f, 0.95f, 1 }, 2.5f };
static const Paint STALK     = { { 0.70f, 0.64f, 0.55f, 1 }, 0.0f };
static const Paint CAP       = { { 0.40f, 0.12f, 0.50f, 1 }, 0.0f };
static const Paint GILLS     = { { 1.00f, 0.35f, 0.85f, 1 }, 1.1f };
static const Paint POD       = { { 0.35f, 1.00f, 0.90f, 1 }, 3.2f };
static const Paint CORAL     = { { 0.85f, 0.42f, 0.38f, 1 }, 0.0f };
static const Paint CRYSTAL   = { { 0.50f, 0.30f, 1.00f, 1 }, 1.1f };
static const Paint FERN      = { { 0.10f, 0.36f, 0.20f, 1 }, 0.0f };
static const Paint GRASS     = { { 0.12f, 0.30f, 0.32f, 1 }, 0.0f };
static const Paint PEBBLE    = { { 0.30f, 0.24f, 0.28f, 1 }, 0.0f };
static const Paint NONE      = { { 0.0f, 0.0f, 0.0f, 1 }, 0.0f };   /* a part left off (black, no glow) */
static const Paint BULB_GLOW[3] = {
    { { 0.75f, 1.00f, 0.30f, 1 }, 2.8f }, { { 0.30f, 0.90f, 1.00f, 1 }, 2.8f }, { { 1.00f, 0.35f, 0.80f, 1 }, 2.8f },
};

/* The share of the wind each engine shape feels (render3d/props3d.c: a tree
 * 1, a mushroom 0.5), for the parts this game adds to them. */
static const float TREE_SWAY = 1.0f, MUSHROOM_SWAY = 0.5f;

/* ---- The wind on the parts this game adds ---------------------------------------- */

/* How one prop sways this frame, as the engine's shapes sway (render3d/
 * props3d.c's props3i_ctx and props3i_bend, followed here). */
typedef struct Sway {
    Depth3 *d;
    Vec3  base;      /* the prop's foot */
    float height;    /* metres the bend is measured over */
    Vec3  wind;      /* how far the wind pushes its top sideways now, metres */
    float flutter;   /* metres a part bobs per metre out from the trunk */
    float phase, time;
} Sway;

static Sway sway_of(Depth3 *d, const Props3View *v, Vec3 base, float height, Uint32 seed, float share)
{
    const float phase = props3_hash01(seed, 9) * 6.2832f + base.x * 0.07f + base.z * 0.05f;
    const float gust = 0.6f * SDL_sinf(v->time * 0.8f + phase) + 0.4f * SDL_sinf(v->time * 1.9f + phase * 1.7f);
    const float h = SDL_max(height, 0.01f);
    return (Sway){ d, base, h, vec3_scale(v->wind, height * share * (0.35f + 0.65f * gust)), v->flutter * share / 0.035f,
                   phase, v->time };
}

/* A point of the prop at rest, moved by the wind: sideways by the square of
 * its height share (the foot stays put), bobbing by how far out it is. */
static Vec3 bend(const Sway *s, Vec3 p)
{
    const float up = SDL_clamp((p.y - s->base.y) / s->height, 0.0f, 1.5f);
    Vec3 out = vec3_add(p, vec3_scale(s->wind, up * up));
    const float dx = p.x - s->base.x, dz = p.z - s->base.z;
    const float reach = SDL_sqrtf(dx * dx + dz * dz);
    out.y += s->flutter * reach * SDL_sinf(s->time * 2.7f + s->phase + reach * 1.3f);
    return out;
}

/* Two directions at right angles to 'axis' and to each other, length 1 (as the engine's). */
static void across(Vec3 axis, Vec3 *u, Vec3 *w)
{
    const Vec3 a = vec3_normalise(axis, UP);
    const Vec3 helper = SDL_fabsf(a.y) < 0.9f ? UP : vec3(1, 0, 0);
    *u = vec3_normalise(vec3_cross(a, helper), vec3(1, 0, 0));
    *w = vec3_cross(a, *u);
}

static Vec3 ring_point(Vec3 c, Vec3 u, Vec3 w, float r, float angle)
{
    return vec3_add(c, vec3_add(vec3_scale(u, r * SDL_cosf(angle)), vec3_scale(w, r * SDL_sinf(angle))));
}

/* A triangle of a gem, bent by the wind, its normal turned away from 'inside'. */
static void tri(const Sway *s, Vec3 a, Vec3 b, Vec3 c, Vec3 inside, Paint paint)
{
    const Vec3 v[3] = { bend(s, a), bend(s, b), bend(s, c) };   /* a small array on the stack */
    Vec3 n = vec3_cross(vec3_sub(v[1], v[0]), vec3_sub(v[2], v[0]));
    const float len = vec3_length(n);
    if (len < 1e-9f) return;   /* no area: nothing to draw */
    n = vec3_scale(n, 1.0f / len);
    const Vec3 mid = vec3_scale(vec3_add(vec3_add(v[0], v[1]), v[2]), 1.0f / 3.0f);
    if (vec3_dot(n, vec3_sub(mid, bend(s, inside))) < 0.0f) n = vec3_scale(n, -1.0f);
    depth3_polygon(s->d, v, 3, n, paint.color, paint.glow, DEPTH3_PATTERN_PLAIN);
}

/* A GEM: two pyramids base to base round 'c', 'sides' corners on a circle
 * of radius 'r' across 'up', one tip 'top' along it, the other 'bottom'
 * against it (a bud, a pod, a crystal). */
static void gem(const Sway *s, Vec3 c, Vec3 up, float r, float top, float bottom, int sides, Paint paint)
{
    Vec3 u, w;
    across(up, &u, &w);
    const Vec3 dir = vec3_normalise(up, UP);
    const Vec3 hi = vec3_add(c, vec3_scale(dir, top)), lo = vec3_sub(c, vec3_scale(dir, bottom));
    const float step = 2.0f * SDL_PI_F / (float)sides;
    for (int i = 0; i < sides; i++) {
        const Vec3 k0 = ring_point(c, u, w, r, step * (float)i), k1 = ring_point(c, u, w, r, step * (float)(i + 1));
        tri(s, k0, k1, hi, c, paint);
        tri(s, k1, k0, lo, c, paint);
    }
}

/* ---- The trees ---------------------------------------------------------------- */

/* A FROND tree: the engine's palm, and a glowing bud at the top of its trunk
 * (found by the palm's own walk up its segments, render3d/props3d.c). */
static void frond_tree(Depth3 *d, const Props3View *v, const LevelProp *pr)
{
    const float h = pr->size, r0 = flora_trunk_radius(pr->seed, h);
    Props3Tree t = props3_tree_default(PROPS3_TREE_PALM);
    t.height = h;
    t.trunk_share = r0 / h;
    t.lean = 0.42f;
    t.bark = BARK;
    t.leaf = FROND;
    t.leaf_tip = FROND_TIP;
    props3_tree(d, v, pr->pos, &t, pr->seed);
    const int segs = v->low ? 3 : 6;
    const float lean_dir = props3_hash01(pr->seed, 20) * 2.0f * SDL_PI_F;
    const float lean = t.lean * (0.4f + 0.6f * props3_hash01(pr->seed, 21));
    Vec3 at = pr->pos;
    float r = r0;
    for (int k = 0; k < segs; k++) {
        const float share = (float)(k + 1) / (float)segs, tilt = lean * share;
        const Vec3 dir = vec3_add(vec3_scale(UP, SDL_cosf(tilt)), vec3(SDL_sinf(lean_dir) * SDL_sinf(tilt), 0, SDL_cosf(lean_dir) * SDL_sinf(tilt)));
        at = vec3_add(at, vec3_scale(dir, h * 0.86f / (float)segs));
        r = r0 * (1.0f - 0.35f * share);
    }
    const Sway s = sway_of(d, v, pr->pos, h, pr->seed, TREE_SWAY);
    gem(&s, at, UP, r * 1.6f, r * 3.0f, r * 1.2f, 5, BUD);
}

/* A FUNGUS tree: one tall engine mushroom, and glowing pods hanging round
 * its cap's rim (the cap where the engine's first mushroom of a cluster has
 * it: its seed seed * 17). */
static void fungus_tree(Depth3 *d, const Props3View *v, const LevelProp *pr)
{
    const float h = pr->size;
    Props3Mushroom m = props3_mushroom_default();
    m.height = h;
    /* The engine's stalk is a quarter of the cap's radius wide (render3d/props3d.c): a cap a little
     * narrower than this game's first fungi (0.30..0.40 of the height) keeps the stalk as slender. */
    m.cap_share = 0.26f + 0.08f * props3_hash01(pr->seed, 23);
    m.count = 1;
    m.stalk = STALK;
    m.cap = CAP;
    m.gills = GILLS;
    m.spots = NONE;
    props3_mushroom(d, v, pr->pos, &m, pr->seed);
    const Uint32 cap_seed = pr->seed * 17u;
    const Vec3 top = vec3_add(pr->pos, vec3(0.15f * (props3_hash01(cap_seed, 1) - 0.5f) * h, h * 0.82f,
                                            0.15f * (props3_hash01(cap_seed, 2) - 0.5f) * h));
    const Vec3 rim = vec3_add(top, vec3(0, -0.05f * h, 0));
    const float R = h * m.cap_share;
    const Sway s = sway_of(d, v, pr->pos, h, pr->seed, MUSHROOM_SWAY);
    const int pods = v->low ? 4 : 7;
    for (int i = 0; i < pods; i++) {
        const float a = 2.0f * SDL_PI_F * props3_hash01(pr->seed, 60 + (Uint32)i);
        const float out = R * (0.45f + 0.45f * props3_hash01(pr->seed, 70 + (Uint32)i));
        const float drop = h * (0.04f + 0.10f * props3_hash01(pr->seed, 80 + (Uint32)i));
        const Vec3 at = vec3_add(rim, vec3(SDL_cosf(a) * out, -drop, SDL_sinf(a) * out));
        gem(&s, at, UP, h * 0.03f, h * 0.035f, h * 0.05f, v->low ? 4 : 5, POD);
    }
}

/* The crystals on a coral tree's twigs: the walk of the engine's bare
 * branches (render3d/props3d.c's bare_branch) from 'from' along 'dir', a
 * crystal where each twig ends. */
static void crystal_tips(const Sway *s, Vec3 from, Vec3 dir, float len, float r, int depth, Uint32 seed)
{
    const Vec3 to = vec3_add(from, vec3_scale(dir, len));
    if (depth == 0) {
        gem(s, to, dir, r * 1.5f, len * 0.55f, r * 0.8f, 4, CRYSTAL);
        return;
    }
    Vec3 u, w;
    across(dir, &u, &w);
    const int kids = depth >= 2 ? 3 : 2;
    for (int i = 0; i < kids; i++) {
        const Uint32 k = seed * 31u + (Uint32)i + 1u;
        const float az = 2.0f * SDL_PI_F * ((float)i / (float)kids + 0.3f * props3_hash01(k, 1));
        const float spread = 0.45f + 0.4f * props3_hash01(k, 2);
        Vec3 nd = vec3_add(vec3_scale(dir, SDL_cosf(spread)), vec3_scale(ring_point(vec3(0, 0, 0), u, w, 1.0f, az), SDL_sinf(spread)));
        nd = vec3_normalise(vec3_add(nd, vec3(0, 0.15f, 0)), UP);
        crystal_tips(s, to, nd, len * 0.66f, r * 0.6f, depth - 1, k);
    }
}

/* A CORAL tree: the engine's bare tree in coral, a glowing crystal on every twig. */
static void coral_tree(Depth3 *d, const Props3View *v, const LevelProp *pr)
{
    const float h = pr->size, r0 = flora_trunk_radius(pr->seed, h);
    Props3Tree t = props3_tree_default(PROPS3_TREE_DEAD);
    t.height = h;
    t.trunk_share = r0 / h;
    t.lean = 0.1f;
    t.crown = v->low ? 2 : 3;   /* how many times the branches split */
    t.bark = t.leaf = t.leaf_tip = CORAL;
    props3_tree(d, v, pr->pos, &t, pr->seed);
    const float a = props3_hash01(pr->seed, 20) * 2.0f * SDL_PI_F, lean = t.lean * props3_hash01(pr->seed, 21);
    const Vec3 dir = vec3_normalise(vec3(SDL_sinf(a) * lean, 1.0f, SDL_cosf(a) * lean), UP);
    const Sway s = sway_of(d, v, pr->pos, h, pr->seed, TREE_SWAY);
    crystal_tips(&s, pr->pos, dir, h * 0.42f, r0, t.crown, pr->seed);
}

/* ---- Plants and rocks --------------------------------------------------------- */

/* A small cluster of the engine's mushrooms at 'base': caps and gills in
 * one glowing paint, on thin stems ('count' 0: from the seed). */
static void glowing_caps(Depth3 *d, const Props3View *v, Vec3 base, float height, float cap, int count, Paint glow,
                         Paint stem, Uint32 seed)
{
    Props3Mushroom m = props3_mushroom_default();
    m.height = height;
    m.cap_share = cap;
    m.count = count;
    m.stalk = stem;
    m.cap = m.gills = glow;
    m.spots = NONE;
    props3_mushroom(d, v, base, &m, seed);
}

static void draw_plant(Depth3 *d, const Props3View *v, const LevelProp *pr)
{
    const float s = pr->size;
    const Uint32 seed = pr->seed;
    const PlantSpecies sp = flora_plant_species(seed);
    if (sp == PLANT_BULBS) {   /* thin stems, each with a glowing bulb */
        const Paint glow = BULB_GLOW[(int)(props3_hash01(seed, 20) * 2.999f)];
        glowing_caps(d, v, pr->pos, s * 0.75f, 0.16f, 3 + (int)(props3_hash01(seed, 21) * 2.999f), glow, FERN, seed);
    } else if (sp == PLANT_FERN) {   /* a leafy clump, its tips glowing */
        Props3Bush b = props3_bush_default();
        b.size = s * 0.9f;
        b.leaf = FERN;
        b.leaf_tip = (Paint){ color_mix(FERN.color, FROND_TIP.color, 0.5f), 0.25f };
        b.berry = FROND_TIP;
        b.berry.glow = 2.0f;
        b.berry_share = 0.6f;
        props3_bush(d, v, pr->pos, &b, seed);
    } else {   /* a tuft of tall blades */
        Props3Grass g = props3_grass_default();
        g.height = s;
        g.width = s * 0.03f;
        g.blade = GRASS;
        /* The engine paints a blade's top 0.6 of the way to its tip colour: this one's top as before. */
        g.tip = (Paint){ color_mix(GRASS.color, FROND_TIP.color, 0.4f / 0.6f), 0.5f };
        props3_grass(d, v, pr->pos, &g, seed);
    }
}

/* The stones round a boulder's foot (the boulder is a brush), and on some a
 * cluster of tiny glowing caps. */
static void rock_stones(Depth3 *d, const Props3View *v, const LevelProp *pr)
{
    const float s = pr->size;
    const Uint32 seed = pr->seed;
    Props3Rock stone = props3_rock_default();
    stone.height_share = 0.55f;
    stone.roughness = 0.6f;
    stone.pebbles = 0;
    stone.rock = stone.pebble = PEBBLE;
    for (int i = 0; i < 3; i++) {
        const float a = 2.0f * SDL_PI_F * props3_hash01(seed, 30 + (Uint32)i), out = s * (0.6f + 0.25f * props3_hash01(seed, 40 + (Uint32)i));
        stone.size = s * (0.16f + 0.16f * props3_hash01(seed, 50 + (Uint32)i));
        props3_rock(d, v, vec3_add(pr->pos, vec3(SDL_cosf(a) * out, 0.0f, SDL_sinf(a) * out)), &stone, seed + (Uint32)i);
    }
    if (props3_hash01(seed, 70) < 0.5f) return;
    const Paint glow = BULB_GLOW[(int)(props3_hash01(seed, 71) * 2.999f)];
    const float a = 2.0f * SDL_PI_F * props3_hash01(seed, 72), out = s * 0.5f;
    glowing_caps(d, v, vec3_add(pr->pos, vec3(SDL_cosf(a) * out, 0.0f, SDL_sinf(a) * out)), 0.14f, 0.5f, 3, glow, PEBBLE, seed);
}

/* ---- Every prop ----------------------------------------------------------------- */

static void draw_prop(Depth3 *d, const Props3View *wind, const LevelProp *pr, float dist)
{
    Props3View v = *wind;   /* a copy: this prop's detail */
    v.low = dist >= tune.flora_detail_distance;
    if (pr->kind == PROP_TREE) {
        const TreeSpecies sp = flora_tree_species(pr->seed);
        if (sp == TREE_FROND) frond_tree(d, &v, pr);
        else if (sp == TREE_FUNGUS) fungus_tree(d, &v, pr);
        else coral_tree(d, &v, pr);
    } else if (pr->kind == PROP_PLANT) {
        draw_plant(d, &v, pr);
    } else {
        v.detail = SURFACE_ROCK;
        rock_stones(d, &v, pr);   /* a stone never sways */
    }
}

void flora_draw(Depth3 *d, const Level *l, Vec3 eye, float yaw, float pitch, float time)
{
    Vec3 ahead;
    depth3_camera_axes(yaw, pitch, &ahead, NULL, NULL);
    /* The wind from the south-west: a tree's top sways tune.flora_sway x 3.5 cm
     * a metre of its height at a full gust (the engine's plants more, by their
     * kind); leaves flutter by tune.flora_flutter. Bark, caps and stones wear
     * the organic detail picture, a little stronger than walls. */
    Props3View wind = props3_view_default();
    wind.time = time;
    wind.wind = vec3(0.71f * 0.035f * tune.flora_sway, 0.0f, 0.71f * 0.035f * tune.flora_sway);
    wind.flutter = tune.flora_flutter * 0.03f * 0.035f;
    wind.detail = SURFACE_ORGANIC;
    wind.detail_strength = 1.5f;
    for (int i = 0; i < l->prop_count; i++) {
        const LevelProp *pr = &l->props[i];
        const Vec3 to = vec3_sub(vec3_add(pr->pos, vec3(0, pr->size * 0.5f, 0)), eye);   /* to its middle */
        const float dist = vec3_length(to), reach = pr->kind == PROP_TREE ? pr->size * 0.6f : pr->size;
        if (dist - reach > tune.flora_draw_distance) continue;
        if (vec3_dot(to, ahead) < -reach) continue;   /* wholly behind the eye */
        if (pr->kind != PROP_TREE && dist > tune.flora_plant_distance) continue;
        draw_prop(d, &wind, pr, dist);
    }
    depth3_set_detail(d, SURFACE_NONE, 0.0f);   /* what is drawn next has no detail unless it asks */
}
