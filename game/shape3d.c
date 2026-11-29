/* =============================================================================
 * game/shape3d.c: boxes, prisms and pyramids for the 3D pass (see shape3d.h)
 *
 * All of it is arithmetic on a few corners on the stack, then depth3_polygon
 * for each face: no allocation, no state kept between calls. A VEIL (a soft
 * puff) is built vertex by vertex instead (depth3_triangle), because its
 * see-through changes from its middle to its rim.
 * ============================================================================= */
#include "game/shape3d.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"   /* the veils' soft edge and near fade */

Frame3 frame3_yaw(Vec3 o, float yaw)
{
    const float s = SDL_sinf(yaw), c = SDL_cosf(yaw);
    /* The same right and ahead as depth3_camera_axes with no pitch. */
    return (Frame3){ o, vec3(c, 0.0f, -s), vec3(0.0f, 1.0f, 0.0f), vec3(s, 0.0f, c), 1.0f };
}

Frame3 frame3_axes(Vec3 o, Vec3 x, Vec3 y, Vec3 z)
{
    return (Frame3){ o, x, y, z, 1.0f };
}

Frame3 frame3_scaled(Frame3 f, float k)
{
    f.s *= k;
    return f;
}

Vec3 frame3_dir(const Frame3 *f, Vec3 local)
{
    return vec3_add(vec3_add(vec3_scale(f->x, local.x), vec3_scale(f->y, local.y)), vec3_scale(f->z, local.z));
}

Vec3 frame3_point(const Frame3 *f, Vec3 local)
{
    return vec3_add(f->o, vec3_scale(frame3_dir(f, local), f->s));
}

Frame3 frame3_move(Frame3 f, Vec3 local)
{
    f.o = frame3_point(&f, local);
    return f;
}

/* Turns axes a and b by 'angle' in the plane they span: a goes towards b. */
static void turn_pair(Vec3 *a, Vec3 *b, float angle)
{
    if (angle == 0.0f) return;
    const float s = SDL_sinf(angle), c = SDL_cosf(angle);
    const Vec3 na = vec3_add(vec3_scale(*a, c), vec3_scale(*b, s));
    const Vec3 nb = vec3_sub(vec3_scale(*b, c), vec3_scale(*a, s));
    *a = na;
    *b = nb;
}

Frame3 frame3_turn(Frame3 f, float pitch, float yaw, float roll)
{
    turn_pair(&f.y, &f.z, pitch);   /* about x: up tips towards ahead */
    turn_pair(&f.z, &f.x, yaw);     /* about y: ahead turns towards the right */
    turn_pair(&f.y, &f.x, roll);    /* about z: up tips towards the right */
    return f;
}

void shape_box(Depth3 *d, Vec3 c, Vec3 ax, Vec3 ay, Vec3 az, Vec3 h, Paint p)
{
    const Vec3 x = vec3_scale(ax, h.x), y = vec3_scale(ay, h.y), z = vec3_scale(az, h.z);
    /* The eight corners: bit 0 the side along x, bit 1 along y, bit 2 along z. */
    Vec3 k[8];
    for (int i = 0; i < 8; i++) {
        Vec3 v = c;
        v = vec3_add(v, (i & 1) ? x : vec3_scale(x, -1.0f));
        v = vec3_add(v, (i & 2) ? y : vec3_scale(y, -1.0f));
        v = vec3_add(v, (i & 4) ? z : vec3_scale(z, -1.0f));
        k[i] = v;
    }
    /* Each face: its four corners in order round it, and its normal. */
    static const int FACE[6][4] = {
        { 1, 3, 7, 5 }, { 0, 4, 6, 2 },   /* +x, -x */
        { 2, 6, 7, 3 }, { 0, 1, 5, 4 },   /* +y, -y */
        { 4, 5, 7, 6 }, { 0, 2, 3, 1 },   /* +z, -z */
    };
    const Vec3 normal[6] = { ax, vec3_scale(ax, -1.0f), ay, vec3_scale(ay, -1.0f), az, vec3_scale(az, -1.0f) };
    for (int f = 0; f < 6; f++) {
        const Vec3 pts[4] = { k[FACE[f][0]], k[FACE[f][1]], k[FACE[f][2]], k[FACE[f][3]] };
        depth3_polygon(d, pts, 4, normal[f], p.color, p.glow, DEPTH3_PATTERN_PLAIN);
    }
}

void shape_box_in(Depth3 *d, const Frame3 *f, Vec3 c, Vec3 h, Paint p)
{
    shape_box(d, frame3_point(f, c), f->x, f->y, f->z, vec3_scale(h, f->s), p);
}

/* The normal of the flat face through a, b, c, turned to point away from 'inside'. */
static Vec3 face_normal(Vec3 a, Vec3 b, Vec3 c, Vec3 inside)
{
    Vec3 n = vec3_normalise(vec3_cross(vec3_sub(b, a), vec3_sub(c, a)), vec3(0, 1, 0));
    if (vec3_dot(n, vec3_sub(a, inside)) < 0.0f) n = vec3_scale(n, -1.0f);
    return n;
}

void shape_taper_in(Depth3 *d, const Frame3 *f, Vec3 c, float half_y, float top_x, float top_z, float bottom_x,
                    float bottom_z, Paint p)
{
    /* Four corners on top, four below, each going round the same way. */
    static const float SX[4] = { -1, 1, 1, -1 }, SZ[4] = { -1, -1, 1, 1 };
    Vec3 top[4], bot[4];
    for (int i = 0; i < 4; i++) {
        top[i] = frame3_point(f, vec3(c.x + SX[i] * top_x, c.y + half_y, c.z + SZ[i] * top_z));
        bot[i] = frame3_point(f, vec3(c.x + SX[i] * bottom_x, c.y - half_y, c.z + SZ[i] * bottom_z));
    }
    const Vec3 mid = frame3_point(f, c);
    depth3_polygon(d, top, 4, f->y, p.color, p.glow, DEPTH3_PATTERN_PLAIN);
    depth3_polygon(d, bot, 4, vec3_scale(f->y, -1.0f), p.color, p.glow, DEPTH3_PATTERN_PLAIN);
    for (int i = 0; i < 4; i++) {
        const int j = (i + 1) % 4;
        const Vec3 side[4] = { bot[i], bot[j], top[j], top[i] };
        depth3_polygon(d, side, 4, face_normal(side[0], side[1], side[2], mid), p.color, p.glow, DEPTH3_PATTERN_PLAIN);
    }
}

void shape_prism_in(Depth3 *d, const Frame3 *f, Vec3 c, float radius, float half_len, int sides, Paint p)
{
    enum { MAX_SIDES = 12 };
    if (sides < 3) sides = 3;
    if (sides > MAX_SIDES) sides = MAX_SIDES;
    Vec3 near_ring[MAX_SIDES], far_ring[MAX_SIDES];
    for (int i = 0; i < sides; i++) {
        const float a = (float)i * 2.0f * SDL_PI_F / (float)sides;
        const float x = c.x + SDL_cosf(a) * radius, y = c.y + SDL_sinf(a) * radius;
        near_ring[i] = frame3_point(f, vec3(x, y, c.z - half_len));
        far_ring[i] = frame3_point(f, vec3(x, y, c.z + half_len));
    }
    depth3_polygon(d, far_ring, sides, f->z, p.color, p.glow, DEPTH3_PATTERN_PLAIN);
    depth3_polygon(d, near_ring, sides, vec3_scale(f->z, -1.0f), p.color, p.glow, DEPTH3_PATTERN_PLAIN);
    for (int i = 0; i < sides; i++) {
        const int j = (i + 1) % sides;
        const float a = ((float)i + 0.5f) * 2.0f * SDL_PI_F / (float)sides;   /* the side's middle */
        const Vec3 n = frame3_dir(f, vec3(SDL_cosf(a), SDL_sinf(a), 0.0f));
        const Vec3 side[4] = { near_ring[i], near_ring[j], far_ring[j], far_ring[i] };
        depth3_polygon(d, side, 4, n, p.color, p.glow, DEPTH3_PATTERN_PLAIN);
    }
}

void shape_spike_in(Depth3 *d, const Frame3 *f, Vec3 base, float half, float len, Paint p)
{
    Vec3 b[4];
    static const float SX[4] = { -1, 1, 1, -1 }, SY[4] = { -1, -1, 1, 1 };
    for (int i = 0; i < 4; i++) b[i] = frame3_point(f, vec3(base.x + SX[i] * half, base.y + SY[i] * half, base.z));
    const Vec3 tip = frame3_point(f, vec3(base.x, base.y, base.z + len));
    const Vec3 mid = frame3_point(f, vec3(base.x, base.y, base.z + len * 0.25f));
    depth3_polygon(d, b, 4, vec3_scale(f->z, -1.0f), p.color, p.glow, DEPTH3_PATTERN_PLAIN);
    for (int i = 0; i < 4; i++) {
        const Vec3 tri[3] = { b[i], b[(i + 1) % 4], tip };
        depth3_polygon(d, tri, 3, face_normal(tri[0], tri[1], tri[2], mid), p.color, p.glow, DEPTH3_PATTERN_PLAIN);
    }
}

void shape_quad_facing(Depth3 *d, Vec3 c, Vec3 right, Vec3 up, float half, Paint p)
{
    const Vec3 r = vec3_scale(right, half), u = vec3_scale(up, half);
    const Vec3 pts[4] = { vec3_sub(vec3_sub(c, r), u), vec3_sub(vec3_add(c, r), u), vec3_add(vec3_add(c, r), u),
                          vec3_add(vec3_sub(c, r), u) };
    /* right x up points away from the eye (x east, y up, z north): the normal is its opposite. */
    depth3_polygon(d, pts, 4, vec3_normalise(vec3_cross(up, right), vec3(0, 0, -1)), p.color, p.glow,
                   DEPTH3_PATTERN_PLAIN);
}

void shape_streak(Depth3 *d, Vec3 a, Vec3 b, float half_a, float half_b, Vec3 eye, Paint p)
{
    const Vec3 along = vec3_sub(b, a);
    const Vec3 to_eye = vec3_sub(eye, vec3_lerp(a, b, 0.5f));
    /* Across the streak and across the way to the eye: the strip shows its face. */
    const Vec3 side = vec3_normalise(vec3_cross(along, to_eye), vec3(1, 0, 0));
    const Vec3 sa = vec3_scale(side, half_a), sb = vec3_scale(side, half_b);
    const Vec3 pts[4] = { vec3_sub(a, sa), vec3_add(a, sa), vec3_add(b, sb), vec3_sub(b, sb) };
    depth3_polygon(d, pts, 4, vec3_normalise(to_eye, vec3(0, 1, 0)), p.color, p.glow, DEPTH3_PATTERN_PLAIN);
}

/* ---- Veils -------------------------------------------------------------------- */

/* 0 at or inside the near plane, rising smoothly to 1 at tune.veil_near_fade
 * metres from the eye: how much of a veil's corner 'p' is left so near it. */
static float veil_near_keep(Vec3 p, Vec3 eye)
{
    const float near = tune.eye_near, reach = tune.veil_near_fade;
    if (reach <= near) return 1.0f;   /* 0 (or less than the near plane): no fade */
    const float k = SDL_clamp((vec3_length(vec3_sub(p, eye)) - near) / (reach - near), 0.0f, 1.0f);
    return k * k * (3.0f - 2.0f * k);   /* smoothstep: no crease where the fade starts or ends */
}

/* A copy of 'base' at 'p' with 'opacity' (0..1) left of it, less the near
 * fade, stored as a veil's see-through (DEPTH3_VEIL + see-through). */
static Depth3Vertex veil_vertex(const Depth3Vertex *base, Vec3 p, Vec3 eye, float opacity)
{
    Depth3Vertex v = *base;   /* a copy: 'base' is only read */
    v.x = p.x;
    v.y = p.y;
    v.z = p.z;
    v.see_through = DEPTH3_VEIL + 1.0f - SDL_clamp(opacity, 0.0f, 1.0f) * veil_near_keep(p, eye);
    return v;
}

void shape_veil(Depth3 *d, Vec3 c, Vec3 eye, Vec3 right, Vec3 up, float radius, int sides, float turn, float see_through,
                Paint p)
{
    enum { MAX_SIDES = 12 };
    sides = SDL_clamp(sides, 3, MAX_SIDES);
    const float opacity = 1.0f - SDL_clamp(see_through, 0.0f, 1.0f);
    if (opacity <= 0.0f || radius <= 0.0f) return;
    const float soft = SDL_clamp(tune.veil_soft_edge, 0.0f, 1.0f);
    const Vec3 n = vec3_normalise(vec3_sub(eye, c), vec3(0, 0, -1));   /* lit on the side the eye sees */
    const Depth3Vertex base = {
        .nx = n.x, .ny = n.y, .nz = n.z, .r = p.color.r, .g = p.color.g, .b = p.color.b, .emissive = p.glow,
        .pattern = depth3_material_code(DEPTH3_PATTERN_PLAIN, 0, 0.0f),
    };
    /* Two rings of corners: the INNER one (as thick as the middle) and the
     * RIM (nothing left), so the see-through rises from one to the other. */
    Depth3Vertex inner[MAX_SIDES], rim[MAX_SIDES];   /* small arrays on the stack */
    for (int i = 0; i < sides; i++) {
        const float a = turn + 2.0f * SDL_PI_F * (float)i / (float)sides;
        const Vec3 dir = vec3_add(vec3_scale(right, SDL_cosf(a)), vec3_scale(up, SDL_sinf(a)));
        inner[i] = veil_vertex(&base, vec3_add(c, vec3_scale(dir, radius * (1.0f - soft))), eye, opacity);
        rim[i] = veil_vertex(&base, vec3_add(c, vec3_scale(dir, radius)), eye, 0.0f);
    }
    const Depth3Vertex mid = veil_vertex(&base, c, eye, opacity);
    for (int i = 0; i < sides; i++) {
        const int j = (i + 1) % sides;
        depth3_triangle(d, &mid, &inner[i], &inner[j]);
        if (soft <= 0.0f) continue;   /* a hard edge: the inner ring is the rim */
        depth3_triangle(d, &inner[i], &rim[i], &rim[j]);   /* the soft band: two triangles a side */
        depth3_triangle(d, &inner[i], &rim[j], &inner[j]);
    }
}

Color color_mix(Color c, Color to, float t)
{
    t = SDL_clamp(t, 0.0f, 1.0f);
    return (Color){ c.r + (to.r - c.r) * t, c.g + (to.g - c.g) * t, c.b + (to.b - c.b) * t, c.a };
}
