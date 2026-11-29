/* =============================================================================
 * game/brush3d/brush3d.c: convex solids made of planes (see brush3d.h)
 *
 * ENGINE CANDIDATE: no game includes.
 * ============================================================================= */
#include "game/brush3d/brush3d.h"

#include <SDL3/SDL.h>

/* How far from a plane still counts as ON it, in the world's units: the
 * corners where three planes meet are found by cutting, and rounding makes
 * them miss each plane by a hair. */
static const float ON_PLANE = 1.0e-4f;

static void set_plane(Plane3 *p, Vec3 normal, float dist)
{
    p->normal = normal;
    p->dist = dist;
}

void brush3_box(Brush3 *b, Vec3 mins, Vec3 maxs, int material)
{
    SDL_memset(b, 0, sizeof *b);
    set_plane(&b->planes[0], vec3(1, 0, 0), maxs.x);
    set_plane(&b->planes[1], vec3(-1, 0, 0), -mins.x);
    set_plane(&b->planes[2], vec3(0, 1, 0), maxs.y);
    set_plane(&b->planes[3], vec3(0, -1, 0), -mins.y);
    set_plane(&b->planes[4], vec3(0, 0, 1), maxs.z);
    set_plane(&b->planes[5], vec3(0, 0, -1), -mins.z);
    b->plane_count = 6;
    b->mins = mins;
    b->maxs = maxs;
    b->material = material;
}

bool brush3_cut(Brush3 *b, Vec3 point, Vec3 normal)
{
    if (b->plane_count >= BRUSH3_MAX_PLANES) return false;
    const float len = vec3_length(normal);
    if (len <= 0.0f) return false;
    const Vec3 n = vec3_scale(normal, 1.0f / len);
    set_plane(&b->planes[b->plane_count++], n, vec3_dot(n, point));
    return true;
}

void brush3_prism(Brush3 *b, Vec3 base, float radius, float height, int sides, int material)
{
    sides = SDL_clamp(sides, 3, BRUSH3_MAX_PLANES - 2);
    /* The box round it first (its 6 planes are replaced below). */
    brush3_box(b, vec3(base.x - radius, base.y, base.z - radius), vec3(base.x + radius, base.y + height, base.z + radius), material);
    b->plane_count = 0;
    set_plane(&b->planes[b->plane_count++], vec3(0, 1, 0), base.y + height);
    set_plane(&b->planes[b->plane_count++], vec3(0, -1, 0), -base.y);
    /* Each side's plane touches the circle (the circle is INSIDE the prism). */
    for (int i = 0; i < sides; i++) {
        const float a = (float)i * 2.0f * SDL_PI_F / (float)sides;
        const Vec3 n = vec3(SDL_sinf(a), 0.0f, SDL_cosf(a));
        set_plane(&b->planes[b->plane_count++], n, vec3_dot(n, base) + radius);
    }
    /* The corners stick out past the circle: the box round it must hold them. */
    const float corner = radius / SDL_cosf(SDL_PI_F / (float)sides);
    b->mins = vec3(base.x - corner, base.y, base.z - corner);
    b->maxs = vec3(base.x + corner, base.y + height, base.z + corner);
}

/* Cuts polygon 'in' (n points) by plane 'p', keeping the inside (dot <=
 * dist), into 'out' (room for BRUSH3_MAX_FACE_POINTS). Sutherland-Hodgman:
 * walk round the edges; keep the points inside, and where an edge crosses
 * the plane, add the crossing point. Returns the new count. */
static int clip_polygon(const Vec3 *in, int n, const Plane3 *p, Vec3 *out)
{
    int count = 0;
    for (int i = 0; i < n; i++) {
        const Vec3 a = in[i], b = in[(i + 1) % n];
        const float da = vec3_dot(p->normal, a) - p->dist;
        const float db = vec3_dot(p->normal, b) - p->dist;
        if (da <= ON_PLANE && count < BRUSH3_MAX_FACE_POINTS) out[count++] = a;
        if ((da > ON_PLANE && db < -ON_PLANE) || (da < -ON_PLANE && db > ON_PLANE)) {
            if (count < BRUSH3_MAX_FACE_POINTS) out[count++] = vec3_lerp(a, b, da / (da - db));
        }
    }
    return count;
}

int brush3_face(const Brush3 *b, int plane, Vec3 *out)
{
    if (plane < 0 || plane >= b->plane_count) return 0;
    const Plane3 *p = &b->planes[plane];
    /* Two directions along the plane, u and v, with u x v = the normal, so
     * the square below goes round counter-clockwise seen from outside. */
    const Vec3 n = p->normal;
    const Vec3 helper = SDL_fabsf(n.y) < 0.9f ? vec3(0, 1, 0) : vec3(1, 0, 0);
    const Vec3 u = vec3_normalise(vec3_cross(helper, n), vec3(1, 0, 0));
    const Vec3 v = vec3_cross(n, u);
    /* A square on the plane big enough to cover the whole brush: centred
     * on the box's middle pushed onto the plane, as wide as the box's diagonal. */
    const Vec3 middle = vec3_scale(vec3_add(b->mins, b->maxs), 0.5f);
    const Vec3 centre = vec3_sub(middle, vec3_scale(n, vec3_dot(n, middle) - p->dist));
    const float size = vec3_length(vec3_sub(b->maxs, b->mins)) + 1.0f;
    const Vec3 su = vec3_scale(u, size), sv = vec3_scale(v, size);
    Vec3 poly[2][BRUSH3_MAX_FACE_POINTS];   /* two buffers, cut from one into the other in turn */
    poly[0][0] = vec3_sub(vec3_sub(centre, su), sv);
    poly[0][1] = vec3_sub(vec3_add(centre, su), sv);
    poly[0][2] = vec3_add(vec3_add(centre, su), sv);
    poly[0][3] = vec3_add(vec3_sub(centre, su), sv);
    int count = 4, cur = 0;
    for (int i = 0; i < b->plane_count && count >= 3; i++) {
        if (i == plane) continue;
        count = clip_polygon(poly[cur], count, &b->planes[i], poly[1 - cur]);
        cur = 1 - cur;
    }
    if (count < 3 || brush3_polygon_area(poly[cur], count) < 1.0e-6f) return 0;
    SDL_memcpy(out, poly[cur], (size_t)count * sizeof(Vec3));
    return count;
}

bool brush3_contains(const Brush3 *b, Vec3 p, float margin)
{
    for (int i = 0; i < b->plane_count; i++) {
        if (vec3_dot(b->planes[i].normal, p) - b->planes[i].dist > -margin) return false;
    }
    return true;
}

float brush3_polygon_area(const Vec3 *points, int count)
{
    /* Half the length of the sum of the cross products of a fan from the first point. */
    Vec3 sum = vec3(0, 0, 0);
    for (int i = 1; i + 1 < count; i++) {
        sum = vec3_add(sum, vec3_cross(vec3_sub(points[i], points[0]), vec3_sub(points[i + 1], points[0])));
    }
    return vec3_length(sum) * 0.5f;
}
