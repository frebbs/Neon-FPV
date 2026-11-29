/* =============================================================================
 * game/level.h: a level: its brushes, its lights, where the player starts
 *
 * A level is built IN CODE (decided 2026-11-29, DESIGN.md): C functions place
 * brushes (game/brush3d/brush3d.h) with the helpers below: boxes, ramps,
 * stairs, prisms, and lights. The World holds one Level as plain data, so
 * the rules (collision, later) and the drawing read the same thing.
 *
 * Materials say what a brush is made of: how it looks (an albedo, a glow, a
 * surface pattern drawn by the shader) and, later, what it does (lava hurts).
 * Their look is art direction and stays in code (level.c's table).
 *
 * Ownership: everything is embedded (fixed arrays with counts): a Level can
 * be copied or zeroed, and owns nothing to free.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include "game/brush3d/brush3d.h"
#include "render/renderer.h"   /* Color */

typedef enum Material {
    MAT_FLOOR,        /* metal deck plates */
    MAT_WALL,         /* wall panels */
    MAT_TRIM,         /* dark metal frames, steps, edges */
    MAT_LIGHT,        /* light strips (glow) */
    MAT_LAVA,         /* molten rock: glows, hurts (later) */
    MAT_ROCK,         /* alien rock */
    MAT_HAZARD,       /* yellow and black stripes */
    MAT_CRATE,        /* cargo containers */
    MAT_WARNING,      /* red warning lights (glow) */
    MAT_CLIP,         /* invisible: blocks the player, never drawn (the window's pane) */
    MAT_COUNT
} Material;

typedef struct MaterialDef {
    const char *name;
    Color       albedo;
    float       emissive;
    int         pattern;   /* a Depth3Pattern (game/depth3d/depth3d.h): how the shader details it */
    bool        lava;      /* hurts while touched (stage 4) */
    bool        invisible; /* never drawn; still solid */
} MaterialDef;

/* The row for 'm' (an out-of-range one gives MAT_WALL's). Static: never freed. */
const MaterialDef *material_def(int m);

enum { LEVEL_MAX_BRUSHES = 512, LEVEL_MAX_LIGHTS = 64 };

typedef struct LevelLight {
    Vec3  pos;
    float radius;
    Color color;
} LevelLight;

typedef struct Level {
    Brush3     brushes[LEVEL_MAX_BRUSHES];
    int        brush_count;
    LevelLight lights[LEVEL_MAX_LIGHTS];
    int        light_count;
    int        dropped;        /* brushes or lights refused (a full array): should stay 0 */
    Vec3       spawn;          /* where the player's FEET start (the middle of the bottom of their box) */
    float      spawn_yaw;      /* and which way it looks (radians, 0 = north) */
} Level;

/* ---- Building --------------------------------------------------------------- */

/* Empties the level. */
void level_clear(Level *l);

/* A box brush; returns it (to cut it further) or NULL when the level is full. */
Brush3 *level_box(Level *l, Vec3 mins, Vec3 maxs, Material m);

/* A RAMP: the box mins..maxs with its top sloping down towards 'low_side'
 * (one of +x, -x, +z, -z as a vector, e.g. vec3(-1, 0, 0) for west): full
 * height at the opposite side, 'low_height' above mins.y at that side. */
Brush3 *level_ramp(Level *l, Vec3 mins, Vec3 maxs, Vec3 low_side, float low_height, Material m);

/* A flight of 'steps' stairs going UP along 'dir' (a unit vector along x or
 * z) from 'start' (the middle of the bottom step's front edge, on the
 * floor), each 'rise' high and 'tread' deep, 'width' wide. Each step is one
 * solid box down to start.y. */
void level_stairs(Level *l, Vec3 start, Vec3 dir, int steps, float rise, float tread, float width, Material m);

/* An upright prism (a column): see brush3_prism. */
Brush3 *level_prism(Level *l, Vec3 base, float radius, float height, int sides, Material m);

/* A point light. */
void level_light(Level *l, Vec3 pos, float radius, Color color);

/* True if 'p' is inside any brush, deeper than 'margin'. */
bool level_point_solid(const Level *l, Vec3 p, float margin);

/* Sweeps an upright box (centre 'start' to 'end', 'half' its half size)
 * through every brush of the level (brush3d.h: Trace3). t->hit is the
 * number of the brush touched, -1 none. */
void level_trace(const Level *l, Vec3 start, Vec3 end, Vec3 half, Trace3 *t);

/* True if the box (centre, half size) is clear of every brush. */
bool level_box_fits(const Level *l, Vec3 centre, Vec3 half);

/* True if the box, grown by 'margin', touches a brush of a lava material. */
bool level_box_touches_lava(const Level *l, Vec3 centre, Vec3 half, float margin);

/* ---- The levels ------------------------------------------------------------- */

/* The test level of stage 1 (level_hangar.c): a hangar on a space station,
 * with stairs to a gallery, a ramp, a lava pit, columns, crates and a great
 * window on space. */
void level_build_hangar(Level *l);
