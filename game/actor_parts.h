/* =============================================================================
 * game/actor_parts.h: the pieces of actor_draw.h's drawing, shared between
 * its files (game/actor_draw.c, game/monster_draw.c and each kind's drawing
 * file, game/viewmodel.c)
 *
 * Not for the rest of the game: world_draw.c uses actor_draw.h only.
 * Like all drawing, these only READ what they are given.
 * ============================================================================= */
#pragma once

#include "game/depth3d/depth3d.h"
#include "game/monster.h"
#include "game/shape3d.h"
#include "game/world.h"

/* One zombie, posed by its state, between its last tick and this ('alpha'). */
void zombie_draw(Depth3 *d, const Monster *m, float alpha);

/* Any monster: the drawing of its kind (game/monster_draw.c). */
void monster_draw(Depth3 *d, const Monster *m, float alpha);

/* The monsters' shots in flight, and the level's exits (game/monster_draw.c). */
void projectiles_draw(Depth3 *d, const World *w, float alpha);
void exits_draw(Depth3 *d, const World *w, float alpha);

/* What every kind's drawing starts from, made once per monster per frame
 * by monster_view (game/monster_draw.c): where it stands between two ticks,
 * how far into its state it is, how red its hurt makes it, and how far it
 * has fallen. */
typedef struct MonsterView {
    Depth3 *d;
    Frame3  root;    /* at its feet, facing its yaw, upright (not yet tipped by the fall) */
    Vec3    centre;  /* the middle of its box this frame (a drone's body hangs there) */
    float   ph;      /* the walk cycle, radians */
    float   t;       /* seconds into its state */
    float   flash;   /* 0..1: every colour goes towards red */
    float   fall;    /* 0 standing .. 1 lying (DYING runs it up, DEAD is 1) */
    float   pain;    /* 0..1..0 through a PAIN stagger */
} MonsterView;

MonsterView monster_view(Depth3 *d, const Monster *m, float alpha);
/* A colour as this monster shows it: towards red when hurt, with 'glow'
 * (emissive) and 'base_glow' (the kind's own faint glow) added. */
Paint monster_paint(const MonsterView *v, Color c, float glow);
/* 0..1 eased at both ends (t outside 0..1 is clamped). */
float draw_smooth(float t);
/* The root tipped back about the heels by 'angle' radians, lifted by 'lift'
 * metres times the sine of it (the thickness of the back as it goes down). */
Frame3 monster_tipped(const MonsterView *v, float angle, float lift);

/* Each kind's shape (game/alien_draw.c: the stalker and the spitter;
 * game/brute_draw.c; game/drone_draw.c). */
void stalker_draw(const MonsterView *v, const Monster *m);
void spitter_draw(const MonsterView *v, const Monster *m);
void brute_draw(const MonsterView *v, const Monster *m);
void drone_draw(const MonsterView *v, const Monster *m);

/* Where the shotgun's muzzle is in the world this frame (the tracers start
 * there and the muzzle flash lights from there). */
Vec3 viewmodel_muzzle(const World *w, float alpha);
