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
    MAT_CLIP,         /* invisible: blocks the player, never drawn (a window's pane, a level's edge) */
    MAT_SAND,         /* a planet's wind-blown dust: the ground outside */
    MAT_HULL,         /* painted hull plating: the outpost's buildings */
    MAT_GLASS,        /* glowing glass panels, screens, crystals (glow) */
    /* The forest's (game/level_forest.c): */
    MAT_MOSS,         /* a jungle's mossy ground */
    MAT_TOXIC,        /* a glowing green pool: hurts as lava does */
    MAT_RUIN,         /* old carved stone: the ruins' blocks and pillars */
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

/* SURFACE DETAIL: the greyscale pictures of fine wear laid over materials
 * (game/depth3d/depth3d.h's details; the files: scene3d.c). A missing file
 * leaves its surfaces flat, as they were before details. */
typedef enum SurfaceDetail {
    SURFACE_NONE,       /* no picture */
    SURFACE_GRIME,      /* scuffed, scratched metal: decks, walls, hulls */
    SURFACE_PLATING,    /* small plates with seams and rivets: trim, crates */
    SURFACE_CONCRETE,   /* pores, stains, hairline cracks: old stone */
    SURFACE_ROCK,       /* grainy rock and packed sand */
    SURFACE_ORGANIC,    /* fibrous alien bark */
    SURFACE_COUNT
} SurfaceDetail;

/* Which picture a material wears, and how strongly (1: as tuned by
 * texture_detail_strength; up to 2). Design, kept in code beside the colours. */
typedef struct MaterialDetail {
    SurfaceDetail detail;
    float         strength;
} MaterialDetail;

/* The detail of material 'm' (an out-of-range one gives MAT_WALL's). Static. */
const MaterialDetail *material_detail(int m);

enum { LEVEL_MAX_BRUSHES = 1024, LEVEL_MAX_LIGHTS = 96, LEVEL_MAX_THINGS = 64 };

/* What stands in a level besides its brushes (stage 4): where monsters come
 * from, and the pickups (pickup_type_of_thing, game/pickup.h, says which
 * things are pickups and of which type). */
typedef enum ThingType {
    THING_MONSTER_SPAWN,   /* a monster may appear here (pos: its feet; yaw: where it faces) */
    THING_MONSTER,         /* a monster placed by the level, standing here at the start ('kind': its MonsterKind) */
    THING_EXIT,            /* the level's way out: reaching it ends the level */
    THING_HEALTH,
    THING_ARMOUR_GREEN,
    THING_ARMOUR_YELLOW,
    THING_TERMINAL,        /* the objective: a console to switch on with USE (yaw: where its screen faces; game/objective.h) */
    THING_BEACON,          /* the objective: a lamp that lights once the level's terminals are all on */
    THING_BARREL,          /* an explosive barrel standing here (game/barrel.h) */
    THING_FIRE,            /* a burning brazier: flames, smoke, a flickering light (game/barrel.h) */
    THING_WEAPON_ROCKETS,  /* the rocket launcher (game/weapons.h) */
    THING_WEAPON_PLASMA,   /* the plasma rifle */
    THING_SHELLS,          /* ammo: a box of shells */
    THING_ROCKETS,         /* ammo: rockets */
    THING_CELLS,           /* ammo: plasma cells */
    /* Keycards (game/door.h): each opens the locked doors of its colour. */
    THING_KEY_RED,
    THING_KEY_BLUE,
    THING_KEY_YELLOW,
    THING_TYPE_COUNT
} ThingType;

/* One leg of a level's DEMO ROUTE: the walk the bot (game/demo_bot.c) takes
 * when nothing is in sight. Its feet head for (x, z) for 'seconds'; 'hop':
 * it holds JUMP on the way. Each leg is a straight walkable line. */
typedef struct LevelLeg {
    float x, z;
    float seconds;
    bool  hop;
} LevelLeg;

enum { LEVEL_MAX_LEGS = 48 };

typedef struct LevelThing {
    ThingType type;
    Vec3      pos;     /* on the floor */
    float     yaw;
    int       kind;    /* THING_MONSTER: its MonsterKind (game/monster.h) */
} LevelThing;

/* The light and air of a level: its sky, sun, fog and ambient light (read by
 * game/scene3d.c). Art direction: each level's builder sets it. */
typedef struct LevelLook {
    Color fog;              /* the colour far things fade into */
    float fog_density;      /* per metre; 0 = tune.fog_density */
    Color ambient;
    Color sky_up;
    Vec3  sun_dir;          /* TOWARDS the sun */
    Color sun;
    Vec3  planet_dir;       /* a planet or moon in the sky; planet_radius 0: none */
    float planet_radius;
    Color planet_color;
    int   sky;              /* a LevelSky: which sky the shader paints */
    Color zenith;           /* LEVEL_SKY_ATMOSPHERE: the sky straight up (at the horizon it is 'fog') */
} LevelLook;

/* The same numbers as Depth3Sky (game/depth3d/depth3d.h), which scene3d.c hands on. */
typedef enum LevelSky {
    LEVEL_SKY_SPACE,        /* stars, a nebula, the planet (the station's window) */
    LEVEL_SKY_ATMOSPHERE,   /* a planet's day or dusk sky over a horizon */
} LevelSky;

/* A PROP (game/flora.h): a tree, a plant or a rock drawn as a posed shape. */
typedef enum PropKind {
    PROP_TREE,
    PROP_PLANT,
    PROP_ROCK,
    PROP_KIND_COUNT
} PropKind;

typedef struct LevelProp {
    PropKind kind;
    Vec3     pos;      /* its foot, on the ground */
    float    size;     /* metres (a tree's height) */
    Uint32   seed;     /* its shape */
} LevelProp;

enum { LEVEL_MAX_PROPS = 256 };

typedef struct LevelLight {
    Vec3  pos;
    float radius;
    Color color;
} LevelLight;

/* A GRID over the level, seen from above, for the traces: each square
 * lists the brushes over it, so a trace tests only the brushes near its
 * move instead of every brush (game/level_grid.c). Built by level_index once
 * a level is whole; brushes added after it are tested one by one, so a
 * level is always traced right, indexed or not. A brush over very many
 * squares (the ground, a mountain) is WIDE: listed once, tested always.
 * The lists are packed one after another ("first" says where each square's
 * starts: square s's brushes are refs[first[s]] .. refs[first[s + 1] - 1]). */
enum { LEVEL_GRID_SIDE = 64, LEVEL_GRID_REFS = 32768 };

typedef struct LevelGrid {
    bool   built;
    int    brush_count;                 /* the brushes indexed: 0 .. brush_count - 1 */
    float  x0, z0;                      /* the corner of square (0, 0) */
    float  cell;                        /* metres a square's side */
    int    side_x, side_z;              /* squares along x and z */
    Uint16 first[LEVEL_GRID_SIDE * LEVEL_GRID_SIDE + 1];
    Uint16 refs[LEVEL_GRID_REFS];       /* brush numbers */
    Uint64 wide[LEVEL_MAX_BRUSHES / 64];   /* a bit per brush: tested by every trace */
} LevelGrid;

/* DOORS (game/door.h has their rules): a slab that slides out of a
 * doorway when someone comes near. A door is not one of the level's
 * brushes (those never move, and the drawing keeps their faces for the
 * whole level); it is a box of its own that the traces test where it is
 * NOW: level_trace, level_point_solid and level_box_fits see a closed
 * door as a wall and an open one as gone. A door with a KEY opens only for
 * the player holding the keycard of that colour. */
typedef enum KeyColor {
    KEY_NONE,      /* a plain door: it opens for anyone near (the monsters too) */
    KEY_RED,
    KEY_BLUE,
    KEY_YELLOW,
    KEY_COUNT
} KeyColor;

/* A trace that touched door k says LEVEL_DOOR_HIT + k in Trace3.hit (the
 * brushes' numbers are all below it): level_hit_material tells either. */
enum { LEVEL_MAX_DOORS = 16, LEVEL_DOOR_HIT = LEVEL_MAX_BRUSHES };

typedef struct LevelDoor {
    Brush3 slab;        /* its solid box where it stands closed */
    Vec3   slide;       /* the way it moves to open, its length the distance (metres) */
    int    key;         /* a KeyColor: KEY_NONE for a plain door */
    float  open;        /* 0 closed .. 1 open: moved by the rules (game/door.c), read by the traces */
    float  prev_open;   /* last tick's, so the drawing can blend between ticks */
} LevelDoor;

typedef struct Level {
    Brush3     brushes[LEVEL_MAX_BRUSHES];
    int        brush_count;
    LevelLight lights[LEVEL_MAX_LIGHTS];
    int        light_count;
    int        dropped;        /* brushes or lights refused (a full array): should stay 0 */
    Vec3       spawn;          /* where the player's FEET start (the middle of the bottom of their box) */
    float      spawn_yaw;      /* and which way it looks (radians, 0 = north) */
    LevelThing things[LEVEL_MAX_THINGS];
    int        thing_count;
    LevelProp  props[LEVEL_MAX_PROPS];   /* trees, plants, rocks (game/flora.h) */
    int        prop_count;
    LevelLeg   route[LEVEL_MAX_LEGS];   /* the bot's walk, round and round */
    int        route_count;
    LevelLook  look;
    LevelGrid  grid;           /* level_index: which brushes are where */
    LevelDoor  doors[LEVEL_MAX_DOORS];   /* game/door.h: level_door places them */
    int        door_count;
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

/* Adds a leg to the level's demo route. */
void level_route(Level *l, float x, float z, float seconds, bool hop);

/* A thing (a monster's spawn point, a pickup) standing at 'pos'. */
void level_thing(Level *l, ThingType type, Vec3 pos, float yaw);

/* A monster of 'kind' (a MonsterKind, game/monster.h) standing at 'pos' at
 * the level's start, facing 'yaw' (a THING_MONSTER). */
void level_monster(Level *l, int kind, Vec3 pos, float yaw);

/* The level's way out (a THING_EXIT): a pad on the floor at 'pos'. */
void level_exit(Level *l, Vec3 pos);

/* Indexes the level's brushes for the traces (the grid above). Call it once
 * the level is built; the campaign does. Without it the traces still work,
 * only slower. */
void level_index(Level *l);

/* The brushes that may touch the box from 'lo' to 'hi' (any heights): sets
 * their bits in 'set' (LEVEL_MAX_BRUSHES / 64 words, cleared here), in
 * brush order when read lowest bit first. False when the level is not
 * indexed or the box covers much of it: then the caller tests every brush. */
bool level_gather(const Level *l, Vec3 lo, Vec3 hi, Uint64 *set);

/* True if 'p' is inside any brush, deeper than 'margin'. */
bool level_point_solid(const Level *l, Vec3 p, float margin);

/* Sweeps an upright box (centre 'start' to 'end', 'half' its half size)
 * through every brush of the level (brush3d.h: Trace3). t->hit is the
 * number of the brush touched, -1 none. */
void level_trace(const Level *l, Vec3 start, Vec3 end, Vec3 half, Trace3 *t);

/* True if the box (centre, half size) is clear of every brush. */
bool level_box_fits(const Level *l, Vec3 centre, Vec3 half);

/* Where door 'd''s slab is moved to now: its slide times how open it is. */
Vec3 level_door_offset(const LevelDoor *d);

/* The material of what a trace touched (t.hit: a brush's number or
 * LEVEL_DOOR_HIT + a door's); -1 for nothing. */
int level_hit_material(const Level *l, int hit);

/* True if the box, grown by 'margin', touches a brush of a lava material. */
bool level_box_touches_lava(const Level *l, Vec3 centre, Vec3 half, float margin);

/* ---- The levels ------------------------------------------------------------- */

/* The test level of stage 1 (level_hangar.c): a hangar on a space station,
 * with stairs to a gallery, a ramp, a lava pit, columns, crates and a great
 * window on space. */
void level_build_hangar(Level *l);

/* The outpost (level_outpost.c): a futuristic base on a planet's surface,
 * under a dusk sky with a ringed gas giant: a landing pad, a building to
 * walk into, a tower and a walkway to its roof, a lava fissure with a
 * bridge, a mesa with antenna masts, mountains on the horizon. */
void level_build_outpost(Level *l);

/* The station (level_station.c): the campaign's second level, inside a
 * space station: an airlock, a reactor room round a coolant pit with
 * catwalks along its walls, and a cargo bay with a window on space. */
void level_build_station(Level *l);

/* The forest (level_forest.c): the campaign's third level, an alien jungle
 * under a violet dusk and a great moon: a winding path through dense trees
 * to a clearing with ruins (an arch, a stepped platform, broken pillars), a
 * glowing toxic pool ringed by crystals, and the exit on a ruined dais. */
void level_build_forest(Level *l);

/* The level a game is played in (world_start builds it): the outpost. */
void level_build_play(Level *l);
