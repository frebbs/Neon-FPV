/* =============================================================================
 * game/brush3d/brush3d.h: convex solids made of planes ("brushes")
 *
 * ENGINE CANDIDATE (ENGINE_CANDIDATES.md): as it would be in the engine
 * (physics/brush3d.h): pure functions on caller-owned fixed-size data, no
 * game includes, no allocation.
 *
 * A BRUSH is the shape levels are made of in the 1990s first-person games:
 * a convex solid described by the PLANES round it. Each plane has a normal
 * pointing OUT of the solid and a distance: a point p is inside the brush
 * when, for every plane, dot(normal, p) <= dist. A box has 6 planes; a ramp
 * is a box with one more, slanted plane cutting a corner off; a column is a
 * prism of 8 sides and a top and bottom.
 *
 * The same planes serve twice:
 *   - DRAWING: each plane's FACE (the part of the plane on the brush) is
 *     found by starting with a big square on the plane and cutting it by
 *     every other plane (brush3_face). Faces of a convex solid are convex
 *     polygons, ready for depth3_polygon.
 *   - COLLISION: a box moved against a brush is a point moved against the
 *     planes pushed out by the box's size, the method of the Quake engine's
 *     "clip brushes" (brush3_trace_clip, below).
 *
 * Axes as in render3d/math3d.h: x east, y up, z north.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include "render3d/math3d.h"

/* At most this many planes round one brush, and points round one face. */
enum { BRUSH3_MAX_PLANES = 24, BRUSH3_MAX_FACE_POINTS = 32 };

/* The points p with dot(normal, p) <= dist are on its inside. 'normal' has length 1. */
typedef struct Plane3 {
    Vec3  normal;
    float dist;
} Plane3;

typedef struct Brush3 {
    Plane3 planes[BRUSH3_MAX_PLANES];
    int    plane_count;
    /* The box round the whole solid, fitted to its corners after every cut.
     * It sizes the squares the faces are cut from, is a quick first test
     * for collisions, and its planes are the traces' bevels. */
    Vec3   mins, maxs;
    int    material;      /* the caller's own number (what it is made of, how it looks) */
} Brush3;

/* A box from corner 'mins' to corner 'maxs' (each of mins' coordinates
 * below maxs'). */
void brush3_box(Brush3 *b, Vec3 mins, Vec3 maxs, int material);

/* Cuts the brush by the plane through 'point' whose OUTWARD normal is
 * 'normal' (any length but 0): everything on the normal's side goes. False
 * (and nothing changes) if the brush already has BRUSH3_MAX_PLANES planes or
 * the normal is zero. */
bool brush3_cut(Brush3 *b, Vec3 point, Vec3 normal);

/* An upright prism: 'sides' (3..BRUSH3_MAX_PLANES - 2) flat sides round a
 * circle of 'radius' about the vertical line through 'base' (the middle of
 * its bottom), 'height' tall. The first side faces north (+z). */
void brush3_prism(Brush3 *b, Vec3 base, float radius, float height, int sides, int material);

/* The face on plane 'plane' of the brush: its corners in '*out' (at most
 * BRUSH3_MAX_FACE_POINTS), counter-clockwise seen from OUTSIDE (from the side
 * the normal points to). Returns how many: 0 when the plane does not touch
 * the solid (a cut that removed nothing, or a plane made useless by others). */
int brush3_face(const Brush3 *b, int plane, Vec3 *out);

/* True if 'p' is inside the brush, deeper than 'margin' from every plane
 * (a negative margin also counts points that far outside). */
bool brush3_contains(const Brush3 *b, Vec3 p, float margin);

/* The area of a flat polygon of 'count' points (for tests and level checks). */
float brush3_polygon_area(const Vec3 *points, int count);

/* ---- Collision: a box swept through brushes ("traces") ----------------------
 *
 * A TRACE moves an upright box (its centre and half size) in a straight
 * line from 'start' to 'end' and says how far it got before touching a
 * brush. The Quake way: a box touching the brush is its centre inside the
 * brush grown by the box, so every plane moves out by dot(|normal|, half)
 * and the box becomes a point. The point's line enters the grown solid
 * where it has crossed in through every plane: the LAST plane it enters
 * by, before it leaves by any. The six planes of the brush's own box
 * (mins, maxs) are always tested too ("bevels"): without them the grown
 * planes of a slanted face would stick out past its corners.
 *
 * The box always stops BRUSH3_TRACE_EPSILON short of a surface, so the
 * next trace starts outside it; one with start == end tests whether a box
 * fits where it is (start_solid). Edges where a slanted face meets
 * another face off the axes have no bevel of their own: near them a box
 * may stop a little early (TECH_DEBT.md, TD-006). */
#define BRUSH3_TRACE_EPSILON (1.0f / 256.0f)

typedef struct Trace3 {
    float fraction;      /* 0..1: the share of the move made before the first touch (1: nothing touched) */
    Vec3  end;           /* where the box's centre stops */
    Vec3  normal;        /* the outward normal of the surface touched (when fraction < 1) */
    int   hit;           /* the caller's number of the brush touched, -1 none */
    bool  start_solid;   /* the box started inside a brush */
    bool  all_solid;     /* ... and never got out of it: the move is refused (fraction 0) */
} Trace3;

/* Starts a trace (nothing touched yet). */
void brush3_trace_begin(Trace3 *t);

/* Clips the move of the box (centre start..end, 'half' its half size) by
 * one brush, numbered 'index' by the caller: a nearer touch replaces the
 * trace's. Call it for every brush the move might touch, then finish. */
void brush3_trace_clip(Trace3 *t, const Brush3 *b, int index, Vec3 start, Vec3 end, Vec3 half);

/* Works out 'end' from the fraction. */
void brush3_trace_finish(Trace3 *t, Vec3 start, Vec3 end);

/* True if the box round the move (start..end grown by 'half') overlaps the
 * brush's own box: the cheap test before brush3_trace_clip. */
bool brush3_trace_may_touch(const Brush3 *b, Vec3 start, Vec3 end, Vec3 half);
