/* =============================================================================
 * game/flora_draw.c: the level's trees, plants and rocks into the 3D pass
 *
 * Each prop is rebuilt from its seed every frame (game/flora.h): the same
 * seed always gives the same shape, so nothing is stored. A tree is a few
 * tapering SEGMENTS (a ring of flat faces from one circle to a smaller one),
 * leaf STRIPS folded along their midrib, and GEMS (two pyramids base to
 * base: pods, bulbs, crystal tips, pebbles). Every corner is then moved by
 * the WIND before it is drawn (bend): the higher above the foot, the further
 * it sways, so a trunk bends from the ground up and its crown swings most.
 * The wind is a sum of two slow waves in the World's time, each prop a
 * little out of step with the next, so a stand of trees moves like a field.
 *
 * Drawing only: it reads the Level and never changes it. The faces go
 * through depth3_polygon, lit like everything else; glowing parts are
 * emissive (above 1 blooms). The pass draws both sides of every face, so a
 * leaf is one strip, lit from above.
 *
 * THE BUDGET: a near tree is about 200 to 350 triangles, a far one about a
 * third of that; props beyond tune.flora_draw_distance, or behind the eye,
 * are not drawn at all, and plants only nearer than tune.flora_plant_distance
 * (tests/test_flora.c counts a forest's triangles).
 * ============================================================================= */
#include "game/flora.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"
#include "game/depth3d/depth3d.h"
#include "game/shape3d.h"   /* Paint, color_mix */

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
static const Paint BULB_GLOW[3] = {
    { { 0.75f, 1.00f, 0.30f, 1 }, 2.8f }, { { 0.30f, 0.90f, 1.00f, 1 }, 2.8f }, { { 1.00f, 0.35f, 0.80f, 1 }, 2.8f },
};

/* How one prop is drawn this frame: where the wind has pushed it, and how
 * much detail it gets. */
typedef struct Pose {
    Depth3 *d;
    Vec3  base;      /* its foot */
    float height;    /* metres the wind's bend is measured over (a tree's height) */
    Vec3  wind;      /* how far the wind pushes its top sideways now, metres */
    float flutter;   /* how far leaves bob, metres per metre out from the trunk */
    float phase;     /* its own offset in the wind's time */
    float time;
    int   sides;     /* faces round a segment: fewer far away */
    bool  near;      /* full detail */
    int   detail;    /* the detail picture (level.h's SurfaceDetail) its rock-patterned faces wear */
} Pose;

/* A corner of the shape at rest, moved by the wind: sideways by the square
 * of its height share (the foot stays put), and bobbing up and down by how
 * far out from the trunk it is (a leaf's tip more than its root). */
static Vec3 bend(const Pose *p, Vec3 v)
{
    const float up = SDL_clamp((v.y - p->base.y) / p->height, 0.0f, 1.5f);
    Vec3 out = vec3_add(v, vec3_scale(p->wind, up * up));
    const float dx = v.x - p->base.x, dz = v.z - p->base.z;
    const float reach = SDL_sqrtf(dx * dx + dz * dz);
    out.y += p->flutter * reach * SDL_sinf(p->time * 2.7f + p->phase + reach * 1.3f);
    return out;
}

/* A flat face of 'n' corners (3 or 4, in order round it), given at rest.
 * 'inside': a point inside the solid the face belongs to, so its normal
 * points away from it; NULL: a leaf, its normal turned to face up. */
static void face(const Pose *p, const Vec3 *rest, int n, const Vec3 *inside, Paint paint, Depth3Pattern pattern)
{
    Vec3 v[4];   /* the corners, moved by the wind: a small array on the stack */
    Vec3 mid = vec3(0, 0, 0);
    for (int i = 0; i < n; i++) {
        v[i] = bend(p, rest[i]);
        mid = vec3_add(mid, vec3_scale(v[i], 1.0f / (float)n));
    }
    /* The normal: across the diagonals of a quad (fair to all four corners
     * of a slightly bent one), across two edges of a triangle. */
    Vec3 nrm = n == 4 ? vec3_cross(vec3_sub(v[2], v[0]), vec3_sub(v[3], v[1]))
                      : vec3_cross(vec3_sub(v[1], v[0]), vec3_sub(v[2], v[0]));
    const float len = vec3_length(nrm);
    if (len < 1e-9f) return;   /* a face with no area: nothing to draw */
    nrm = vec3_scale(nrm, 1.0f / len);
    const bool flip = inside != NULL ? vec3_dot(nrm, vec3_sub(mid, bend(p, *inside))) < 0.0f : nrm.y < 0.0f;
    if (flip) nrm = vec3_scale(nrm, -1.0f);
    /* Bark, caps and stones (the rock pattern) wear the prop's detail picture, a little
     * stronger than walls (small faces show it less); leaves and glowing parts stay clean. */
    depth3_set_detail(p->d, pattern == DEPTH3_PATTERN_ROCK ? p->detail : SURFACE_NONE, 1.5f);
    depth3_polygon(p->d, v, n, nrm, paint.color, paint.glow, pattern);
}

/* Two directions at right angles to 'axis' and to each other, length 1. */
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

/* A SEGMENT: p->sides flat faces from a circle of radius 'ra' round 'a' to
 * one of 'rb' round 'b' (a tapering length of trunk or branch). 'turn'
 * turns its corners round the axis (a twisted trunk). */
static void segment(const Pose *p, Vec3 a, Vec3 b, float ra, float rb, float turn, Paint paint, Depth3Pattern pat)
{
    Vec3 u, w;
    across(vec3_sub(b, a), &u, &w);
    const Vec3 mid = vec3_lerp(a, b, 0.5f);
    const float step = 2.0f * SDL_PI_F / (float)p->sides;
    for (int i = 0; i < p->sides; i++) {
        const float a0 = turn + step * (float)i, a1 = a0 + step;
        const Vec3 q[4] = { ring_point(a, u, w, ra, a0), ring_point(a, u, w, ra, a1), ring_point(b, u, w, rb, a1),
                            ring_point(b, u, w, rb, a0) };
        face(p, q, 4, &mid, paint, pat);
    }
}

/* A GEM: two pyramids base to base round 'c', 'sides' corners on a circle
 * of radius 'r' across 'up', one tip 'top' along it, the other 'bottom'
 * against it (a pod, a bulb, a crystal tip, a pebble). */
static void gem(const Pose *p, Vec3 c, Vec3 up, float r, float top, float bottom, int sides, Paint paint,
                Depth3Pattern pat)
{
    Vec3 u, w;
    across(up, &u, &w);
    const Vec3 dir = vec3_normalise(up, UP);
    const Vec3 hi = vec3_add(c, vec3_scale(dir, top)), lo = vec3_sub(c, vec3_scale(dir, bottom));
    const float step = 2.0f * SDL_PI_F / (float)sides;
    for (int i = 0; i < sides; i++) {
        const Vec3 k0 = ring_point(c, u, w, r, step * (float)i), k1 = ring_point(c, u, w, r, step * (float)(i + 1));
        const Vec3 t0[3] = { k0, k1, hi }, t1[3] = { k1, k0, lo };
        face(p, t0, 3, &c, paint, pat);
        face(p, t1, 3, &c, paint, pat);
    }
}

/* A FROND: a leaf strip from 'from', heading out at 'angle' (round the up
 * axis, 0 north), first rising at 'rise' radians and bending down 'droop'
 * a step, 'len' metres over 'steps' steps, 'width' at its widest. Folded
 * along its midrib (its edges hang a little lower), so the two halves catch
 * the light apart; its colour runs from 'root' to 'tip'. */
static void frond(const Pose *p, Vec3 from, float angle, float rise, float droop, float len, float width, int steps,
                  Paint root, Paint tip)
{
    const Vec3 out = vec3(SDL_sinf(angle), 0.0f, SDL_cosf(angle));
    const Vec3 side = vec3(SDL_cosf(angle), 0.0f, -SDL_sinf(angle));
    Vec3 at = from;
    float pitch = rise, w0 = width * 0.12f;
    for (int k = 0; k < steps; k++) {
        const Vec3 dir = vec3_add(vec3_scale(out, SDL_cosf(pitch)), vec3_scale(UP, SDL_sinf(pitch)));
        const Vec3 next = vec3_add(at, vec3_scale(dir, len / (float)steps));
        const float t = (float)(k + 1) / (float)steps;
        const float w1 = width * SDL_sinf(SDL_PI_F * (0.12f + 0.88f * t)) + 0.01f;
        const float t_mid = ((float)k + 0.5f) / (float)steps;
        Paint paint = { color_mix(root.color, tip.color, t_mid * t_mid), tip.glow * t_mid * t_mid * t_mid };
        for (int s = -1; s <= 1; s += 2) {
            const Vec3 e0 = vec3_add(at, vec3_add(vec3_scale(side, w0 * (float)s), vec3(0, -0.3f * w0, 0)));
            const Vec3 e1 = vec3_add(next, vec3_add(vec3_scale(side, w1 * (float)s), vec3(0, -0.3f * w1, 0)));
            const Vec3 q[4] = { at, next, e1, e0 };
            face(p, q, 4, NULL, paint, DEPTH3_PATTERN_PLAIN);
        }
        at = next;
        pitch -= droop;
        w0 = w1;
    }
}

/* ---- The trees ---------------------------------------------------------------- */

/* A tall twisted trunk, spiralling as it leans, under drooping fronds and a
 * glowing bud. */
static void frond_tree(const Pose *p, Uint32 seed)
{
    const float h = p->height, r0 = flora_trunk_radius(seed, h);
    const int segs = p->near ? 6 : 3;
    const float lean_dir = flora_hash01(seed, 20) * 2.0f * SDL_PI_F, lean = 0.12f + 0.3f * flora_hash01(seed, 21);
    const float twist = 0.4f + 0.6f * flora_hash01(seed, 22);
    Vec3 at = p->base;
    float r = r0;
    for (int k = 0; k < segs; k++) {
        const float t = (float)(k + 1) / (float)segs, a = lean_dir + twist * (float)k, tilt = lean * t;
        const Vec3 dir = vec3_add(vec3_scale(UP, SDL_cosf(tilt)), vec3(SDL_sinf(a) * SDL_sinf(tilt), 0, SDL_cosf(a) * SDL_sinf(tilt)));
        const Vec3 next = vec3_add(at, vec3_scale(dir, h * 0.84f / (float)segs));
        const float rn = r0 * (1.0f - 0.62f * t);
        segment(p, at, next, r, rn, twist * (float)k, BARK, DEPTH3_PATTERN_ROCK);
        at = next;
        r = rn;
    }
    const int fronds = p->near ? 8 : 5;
    for (int i = 0; i < fronds; i++) {
        const float a = 2.0f * SDL_PI_F * (float)i / (float)fronds + 0.5f * flora_hash01(seed, 30 + (Uint32)i);
        const float len = h * (0.30f + 0.14f * flora_hash01(seed, 40 + (Uint32)i));
        frond(p, at, a, 0.45f + 0.35f * flora_hash01(seed, 50 + (Uint32)i), p->near ? 0.30f : 0.5f, len, h * 0.06f,
              p->near ? 5 : 3, FROND, FROND_TIP);
    }
    gem(p, at, UP, r * 1.6f, r * 3.0f, r * 1.2f, 5, BUD, DEPTH3_PATTERN_PLAIN);
}

/* The fungus's cap over the top of its stalk 'top': gills underneath
 * (glowing), a dome on top, pods hanging round the rim. */
static void fungus_cap(const Pose *p, Uint32 seed, Vec3 top)
{
    const float h = p->height, R = h * (0.30f + 0.10f * flora_hash01(seed, 23));
    const int n = p->near ? 10 : 6;
    const float step = 2.0f * SDL_PI_F / (float)n;
    const Vec3 under = vec3_add(top, vec3(0, -0.02f * h, 0)), inside = vec3_add(top, vec3(0, 0.08f * h, 0));
    const Vec3 rim_c = vec3_add(top, vec3(0, -0.09f * h, 0)), mid_c = vec3_add(top, vec3(0, 0.09f * h, 0));
    const Vec3 hi_c = vec3_add(top, vec3(0, 0.16f * h, 0)), apex = vec3_add(top, vec3(0, 0.19f * h, 0));
    for (int i = 0; i < n; i++) {
        const float a0 = step * (float)i, a1 = a0 + step;
        const Vec3 r0 = ring_point(rim_c, vec3(1, 0, 0), vec3(0, 0, 1), R, a0), r1 = ring_point(rim_c, vec3(1, 0, 0), vec3(0, 0, 1), R, a1);
        const Vec3 m0 = ring_point(mid_c, vec3(1, 0, 0), vec3(0, 0, 1), R * 0.78f, a0), m1 = ring_point(mid_c, vec3(1, 0, 0), vec3(0, 0, 1), R * 0.78f, a1);
        const Vec3 h0 = ring_point(hi_c, vec3(1, 0, 0), vec3(0, 0, 1), R * 0.35f, a0), h1 = ring_point(hi_c, vec3(1, 0, 0), vec3(0, 0, 1), R * 0.35f, a1);
        const Vec3 gill[3] = { under, r1, r0 }, dome0[4] = { r0, r1, m1, m0 }, dome1[4] = { m0, m1, h1, h0 }, cap[3] = { h0, h1, apex };
        face(p, gill, 3, &inside, GILLS, DEPTH3_PATTERN_PLAIN);
        face(p, dome0, 4, &top, CAP, DEPTH3_PATTERN_ROCK);
        face(p, dome1, 4, &top, CAP, DEPTH3_PATTERN_ROCK);
        face(p, cap, 3, &top, CAP, DEPTH3_PATTERN_ROCK);
    }
    const int pods = p->near ? 7 : 4;
    for (int i = 0; i < pods; i++) {
        const float a = 2.0f * SDL_PI_F * flora_hash01(seed, 60 + (Uint32)i);
        const float out = R * (0.45f + 0.45f * flora_hash01(seed, 70 + (Uint32)i));
        const float drop = h * (0.04f + 0.10f * flora_hash01(seed, 80 + (Uint32)i));
        const Vec3 at = vec3_add(rim_c, vec3(SDL_cosf(a) * out, -drop, SDL_sinf(a) * out));
        gem(p, at, UP, h * 0.03f, h * 0.035f, h * 0.05f, p->near ? 5 : 4, POD, DEPTH3_PATTERN_PLAIN);
    }
}

/* A bulbous pale stalk, swelling and narrowing, under a wide cap. */
static void fungus_tree(const Pose *p, Uint32 seed)
{
    static const float PROFILE[4] = { 1.0f, 0.78f, 0.52f, 0.62f };   /* the radius up the stalk, of the foot's */
    const float h = p->height, r0 = flora_trunk_radius(seed, h);
    const float lean_dir = flora_hash01(seed, 20) * 2.0f * SDL_PI_F, lean = 0.06f + 0.14f * flora_hash01(seed, 21);
    const Vec3 tilt = vec3(SDL_sinf(lean_dir) * lean, 1.0f, SDL_cosf(lean_dir) * lean);
    Vec3 at = p->base;
    for (int k = 0; k < 3; k++) {
        const Vec3 next = vec3_add(at, vec3_scale(vec3_normalise(tilt, UP), h * 0.24f));
        segment(p, at, next, r0 * PROFILE[k], r0 * PROFILE[k + 1], 0.3f * (float)k, STALK, DEPTH3_PATTERN_ROCK);
        at = next;
    }
    fungus_cap(p, seed, at);
}

/* One branch of a coral tree from 'from' along 'dir' and, unless it is a
 * tip ('depth' 0: a glowing crystal), its two or three branches. */
static void coral_branch(const Pose *p, Vec3 from, Vec3 dir, float len, float r, int depth, Uint32 seed)
{
    const Vec3 to = vec3_add(from, vec3_scale(dir, len));
    segment(p, from, to, r, r * 0.62f, 0.0f, CORAL, DEPTH3_PATTERN_ROCK);
    if (depth == 0) {
        gem(p, to, dir, r * 1.5f, len * 0.55f, r * 0.8f, 4, CRYSTAL, DEPTH3_PATTERN_PLAIN);
        return;
    }
    Vec3 u, w;
    across(dir, &u, &w);
    const int kids = depth >= 2 ? 3 : 2;
    for (int i = 0; i < kids; i++) {
        const Uint32 s = seed * 31u + (Uint32)i + 1u;
        const float az = 2.0f * SDL_PI_F * ((float)i / (float)kids + 0.3f * flora_hash01(s, 1));
        const float spread = 0.45f + 0.35f * flora_hash01(s, 2);
        Vec3 nd = vec3_add(vec3_scale(dir, SDL_cosf(spread)), vec3_scale(ring_point(vec3(0, 0, 0), u, w, 1.0f, az), SDL_sinf(spread)));
        nd = vec3_normalise(vec3_add(nd, vec3(0, 0.25f, 0)), UP);   /* coral reaches up */
        coral_branch(p, to, nd, len * 0.68f, r * 0.62f, depth - 1, s);
    }
}

static void coral_tree(const Pose *p, Uint32 seed)
{
    const float h = p->height;
    const float a = flora_hash01(seed, 20) * 2.0f * SDL_PI_F, lean = 0.1f * flora_hash01(seed, 21);
    const Vec3 dir = vec3_normalise(vec3(SDL_sinf(a) * lean, 1.0f, SDL_cosf(a) * lean), UP);
    coral_branch(p, p->base, dir, h * 0.38f, flora_trunk_radius(seed, h), p->near ? 3 : 2, seed);
}

/* ---- Plants and rocks --------------------------------------------------------- */

/* Thin stems leaning out, each with a glowing bulb. */
static void bulbs(const Pose *p, Uint32 seed)
{
    const float s = p->height;
    const Paint glow = BULB_GLOW[(int)(flora_hash01(seed, 20) * 2.999f)];
    const int stems = 3 + (int)(flora_hash01(seed, 21) * 3.0f);
    Pose thin = *p;
    thin.sides = 3;
    for (int i = 0; i < stems; i++) {
        const float a = 2.0f * SDL_PI_F * ((float)i / (float)stems + 0.2f * flora_hash01(seed, 30 + (Uint32)i));
        const float lean = 0.15f + 0.35f * flora_hash01(seed, 40 + (Uint32)i), tall = s * (0.5f + 0.5f * flora_hash01(seed, 50 + (Uint32)i));
        const Vec3 top = vec3_add(p->base, vec3(SDL_sinf(a) * lean * tall, tall, SDL_cosf(a) * lean * tall));
        segment(&thin, p->base, top, s * 0.025f, s * 0.012f, 0.0f, FERN, DEPTH3_PATTERN_PLAIN);
        gem(p, top, UP, s * 0.07f, s * 0.09f, s * 0.07f, p->near ? 5 : 4, glow, DEPTH3_PATTERN_PLAIN);
    }
}

/* Fern fronds rising from the ground and arching over. */
static void fern(const Pose *p, Uint32 seed)
{
    const float s = p->height;
    const int n = 5 + (int)(flora_hash01(seed, 21) * 3.0f);
    for (int i = 0; i < n; i++) {
        const float a = 2.0f * SDL_PI_F * ((float)i / (float)n + 0.15f * flora_hash01(seed, 30 + (Uint32)i));
        frond(p, p->base, a, 1.05f + 0.2f * flora_hash01(seed, 40 + (Uint32)i), p->near ? 0.42f : 0.8f, s * 0.95f,
              s * 0.13f, p->near ? 4 : 2, FERN, FROND_TIP);
    }
}

/* A tuft of tall blades, each a bent strip narrowing to a point. */
static void grass(const Pose *p, Uint32 seed)
{
    const float s = p->height;
    const int n = p->near ? 10 : 5;
    for (int i = 0; i < n; i++) {
        const float a = 2.0f * SDL_PI_F * flora_hash01(seed, 30 + (Uint32)i);
        const float tall = s * (0.55f + 0.5f * flora_hash01(seed, 40 + (Uint32)i)), lean = 0.25f + 0.3f * flora_hash01(seed, 50 + (Uint32)i);
        const Vec3 out = vec3(SDL_sinf(a), 0, SDL_cosf(a)), side = vec3(SDL_cosf(a) * s * 0.03f, 0, -SDL_sinf(a) * s * 0.03f);
        const Vec3 foot = vec3_add(p->base, vec3_scale(out, s * 0.1f));
        const Vec3 mid = vec3_add(foot, vec3_add(vec3_scale(out, tall * lean * 0.35f), vec3(0, tall * 0.55f, 0)));
        const Vec3 tip = vec3_add(foot, vec3_add(vec3_scale(out, tall * lean * 1.2f), vec3(0, tall, 0)));
        const Vec3 low[4] = { vec3_sub(foot, side), vec3_add(foot, side), vec3_add(mid, vec3_scale(side, 0.6f)),
                              vec3_sub(mid, vec3_scale(side, 0.6f)) };
        const Vec3 high[3] = { vec3_sub(mid, vec3_scale(side, 0.6f)), vec3_add(mid, vec3_scale(side, 0.6f)), tip };
        face(p, low, 4, NULL, GRASS, DEPTH3_PATTERN_PLAIN);
        face(p, high, 3, NULL, (Paint){ color_mix(GRASS.color, FROND_TIP.color, 0.4f), 0.3f }, DEPTH3_PATTERN_PLAIN);
    }
}

/* The stones round a boulder's foot (the boulder is a brush), and on some a
 * cluster of tiny glowing caps. */
static void rock_stones(const Pose *p, Uint32 seed)
{
    const float s = p->height;
    for (int i = 0; i < 3; i++) {
        const float a = 2.0f * SDL_PI_F * flora_hash01(seed, 30 + (Uint32)i), out = s * (0.6f + 0.25f * flora_hash01(seed, 40 + (Uint32)i));
        const float r = s * (0.08f + 0.08f * flora_hash01(seed, 50 + (Uint32)i));
        const Vec3 at = vec3_add(p->base, vec3(SDL_cosf(a) * out, r * 0.3f, SDL_sinf(a) * out));
        gem(p, at, vec3(0.3f * flora_hash01(seed, 60 + (Uint32)i), 1, 0.2f), r, r * 0.8f, r * 0.3f, 5, PEBBLE, DEPTH3_PATTERN_ROCK);
    }
    if (flora_hash01(seed, 70) < 0.5f) return;
    const Paint glow = BULB_GLOW[(int)(flora_hash01(seed, 71) * 2.999f)];
    for (int i = 0; i < 3; i++) {
        const float a = 2.0f * SDL_PI_F * flora_hash01(seed, 72 + (Uint32)i), out = s * 0.5f;
        const Vec3 at = vec3_add(p->base, vec3(SDL_cosf(a) * out, 0.06f, SDL_sinf(a) * out));
        gem(p, at, UP, 0.07f, 0.06f, 0.06f, 4, glow, DEPTH3_PATTERN_PLAIN);
    }
}

/* ---- Every prop ----------------------------------------------------------------- */

/* The wind's push on a prop's top now: two slow waves in time, out of step
 * by the prop's phase, along the wind's way (from the south-west). */
static Vec3 wind_at(float time, float phase, float size, float share)
{
    const float gust = 0.6f * SDL_sinf(time * 0.8f + phase) + 0.4f * SDL_sinf(time * 1.9f + phase * 1.7f);
    const float push = tune.flora_sway * size * share * (0.35f + 0.65f * gust);
    return vec3(0.71f * push, 0.0f, 0.71f * push);
}

static void draw_prop(Depth3 *d, const LevelProp *pr, float dist, float time)
{
    const bool near = dist < tune.flora_detail_distance;
    const float phase = flora_hash01(pr->seed, 9) * 6.2832f + pr->pos.x * 0.07f + pr->pos.z * 0.05f;
    Pose p = { d, pr->pos, pr->size, vec3(0, 0, 0), 0.0f, phase, time, near ? 6 : 4, near, SURFACE_ORGANIC };
    if (pr->kind == PROP_TREE) {
        p.wind = wind_at(time, phase, pr->size, 0.035f);
        p.flutter = tune.flora_flutter * 0.03f;
        const TreeSpecies sp = flora_tree_species(pr->seed);
        if (sp == TREE_FROND) frond_tree(&p, pr->seed);
        else if (sp == TREE_FUNGUS) fungus_tree(&p, pr->seed);
        else coral_tree(&p, pr->seed);
    } else if (pr->kind == PROP_PLANT) {
        p.wind = wind_at(time * 1.6f, phase, pr->size, 0.15f);
        p.flutter = tune.flora_flutter * 0.05f;
        p.sides = 4;
        const PlantSpecies sp = flora_plant_species(pr->seed);
        if (sp == PLANT_BULBS) bulbs(&p, pr->seed);
        else if (sp == PLANT_FERN) fern(&p, pr->seed);
        else grass(&p, pr->seed);
    } else {
        p.detail = SURFACE_ROCK;
        rock_stones(&p, pr->seed);   /* a stone never sways: p.wind stays zero */
    }
}

void flora_draw(Depth3 *d, const Level *l, Vec3 eye, float yaw, float pitch, float time)
{
    Vec3 ahead;
    depth3_camera_axes(yaw, pitch, &ahead, NULL, NULL);
    for (int i = 0; i < l->prop_count; i++) {
        const LevelProp *pr = &l->props[i];
        const Vec3 to = vec3_sub(vec3_add(pr->pos, vec3(0, pr->size * 0.5f, 0)), eye);   /* to its middle */
        const float dist = vec3_length(to), reach = pr->kind == PROP_TREE ? pr->size * 0.6f : pr->size;
        if (dist - reach > tune.flora_draw_distance) continue;
        if (vec3_dot(to, ahead) < -reach) continue;   /* wholly behind the eye */
        if (pr->kind != PROP_TREE && dist > tune.flora_plant_distance) continue;
        draw_prop(d, pr, dist, time);
    }
    depth3_set_detail(d, SURFACE_NONE, 0.0f);   /* what is drawn next has no detail unless it asks */
}
