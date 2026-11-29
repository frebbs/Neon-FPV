/* =============================================================================
 * game/flora.h: alien plants and other props standing in a level
 *
 * A PROP is something a level places that is drawn as a posed shape (a tree,
 * a glowing plant, a rock) rather than as brushes. Where it should block the
 * player, its builder also adds a brush: an invisible trunk for a tree (the
 * nav map is built from brushes, so monsters walk round it and shots stop at
 * it), a solid rock brush for a rock. The props are plain data in the Level
 * (LevelProp); flora_draw (game/flora_draw.c) turns them into triangles each
 * frame, swaying with the wind by 'time'.
 *
 * A prop's SEED decides everything about its shape: a tree's species, its
 * lean, its branches. The same seed always gives the same tree, so the rules
 * (the trunk's brush) and the drawing agree without sharing any state.
 *
 * Ownership: the props live in the Level's fixed array; nothing to free.
 * ============================================================================= */
#pragma once

#include <SDL3/SDL_stdinc.h>
#include "game/level.h"

/* The kinds of alien tree; a tree's seed picks one (flora_tree_species). */
typedef enum TreeSpecies {
    TREE_FROND,    /* a tall twisted trunk under a crown of drooping fronds */
    TREE_FUNGUS,   /* a bulbous stalk under a wide cap, glowing pods hanging from it */
    TREE_CORAL,    /* a spiky crystal coral: branches splitting into glowing tips */
    TREE_SPECIES_COUNT
} TreeSpecies;

/* The kinds of small plant; a plant's seed picks one. */
typedef enum PlantSpecies {
    PLANT_BULBS,   /* thin stems with glowing bulbs */
    PLANT_FERN,    /* a cluster of fern fronds */
    PLANT_GRASS,   /* a tuft of tall blades */
    PLANT_SPECIES_COUNT
} PlantSpecies;

/* A tree of 'height' metres standing at 'base' (its foot, on the ground),
 * shaped by 'seed' (the same seed is always the same tree). Adds a prop and
 * a solid trunk brush. */
void flora_tree(Level *l, Vec3 base, float height, Uint32 seed);

/* A small plant or bush (no collision). */
void flora_plant(Level *l, Vec3 base, float size, Uint32 seed);

/* A rock (a solid brush, drawn as a prop). */
void flora_rock(Level *l, Vec3 base, float size, Uint32 seed);

/* What a seed makes. Pure: the drawing and the builders both ask. */
TreeSpecies  flora_tree_species(Uint32 seed);
PlantSpecies flora_plant_species(Uint32 seed);
/* A tree's trunk radius at its foot, metres (its brush's and its drawing's). */
float flora_trunk_radius(Uint32 seed, float height);
/* A repeatable number 0..1 from a seed and a counter 'k' (an integer hash). */
float flora_hash01(Uint32 seed, Uint32 k);

/* How far (metres, sideways) the point (x, z) is from the level's demo
 * route: the walk from the spawn to its first leg, every leg, and the last
 * back to the first. A very large number when the level has no route. */
float flora_route_distance(const Level *l, float x, float z);

/* A circle (seen from above) a scatter leaves empty: a clearing, a pool. */
typedef struct FloraKeep {
    float x, z, radius;
} FloraKeep;

/* SCATTERS trees, plants and rocks over the ground from 'lo' to 'hi' (x and
 * z; lo.y is the ground's height): one try in each square of 'spacing'
 * metres, jittered, its kind and size from 'seed'. A try is dropped where it
 * would stand within 'clear' metres of the demo route or of a thing, inside
 * one of the 'keep' circles, inside a brush, over no ground, or near lava;
 * plants may stand closer (they block nothing). It stops when the props or
 * the brushes are nearly full (never counted as dropped). Call it once the
 * level's brushes, things and route are placed. Returns the props placed. */
int flora_scatter(Level *l, Vec3 lo, Vec3 hi, float spacing, float clear, const FloraKeep *keep, int keep_count,
                  Uint32 seed);

/* ---- Drawing (game/flora_draw.c) ---------------------------------------------- */

struct Depth3;

/* Every prop of the level into the 3D pass, seen from 'eye' looking along
 * 'yaw' and 'pitch', posed by the wind at 'time' (seconds). Far props get
 * fewer faces; props beyond tune.flora_draw_distance or behind the eye none. */
void flora_draw(struct Depth3 *d, const Level *l, Vec3 eye, float yaw, float pitch, float time);
