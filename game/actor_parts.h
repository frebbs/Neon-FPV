/* =============================================================================
 * game/actor_parts.h: the pieces of actor_draw.h's drawing, shared between
 * its files (game/actor_draw.c, game/monster_draw.c and each kind's drawing
 * file, game/viewmodel.c)
 *
 * Not for the rest of the game: world_draw.c uses actor_draw.h only.
 * Like all drawing, these only READ what they are given.
 * ============================================================================= */
#pragma once

#include "render3d/depth3d.h"
#include "game/monster.h"
#include "render3d/shape3d.h"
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
    float   fall;    /* 0 standing .. 1 lying (DYING runs it up, reaching 1 as it lands; DEAD is 1) */
    float   pain;    /* 0..1..0 through a PAIN stagger */
    /* How it dies, from the killing blow (Monster.death_dir), and how a hit rocks it: */
    float   fall_sign;     /* +1 it falls on its back, -1 on its face (struck from behind) */
    float   twist;         /* radians: turned towards a push from the side as it goes down */
    float   roll;          /* radians: leaning over to that side */
    float   bounce;        /* metres: its one bounce off the floor */
    float   flop;          /* -1..1, fading: the limbs still flopping after the landing */
    float   flinch_pitch;  /* radians: rocked by a hit, away from the shot (fades with the flash) */
    float   flinch_roll;
    float   curl;          /* 0..1: a stalker killed mid-leap, curled up as it flies on */
    float   tumble;        /* radians: ... and turning over */
    float   spin;          /* radians: a dying drone spinning as it falls */
} MonsterView;

MonsterView monster_view(Depth3 *d, const Monster *m, float alpha);
/* A colour as this monster shows it: white-hot for a moment when hit, then
 * towards red as the flash fades, with 'glow' (emissive) added. */
Paint monster_paint(const MonsterView *v, Color c, float glow);
/* The same for any 'flash' 0..1 (the zombie's own drawing uses it). */
Paint hurt_paint(float flash, Color c, float glow);
/* 0..1 eased at both ends (t outside 0..1 is clamped). */
float draw_smooth(float t);
/* The root tipped back about the heels by 'angle' radians (forward, on its
 * face, when fall_sign is -1), lifted by 'lift' metres times the sine of it
 * (the thickness of the back as it goes down); turned by the twist, leaning
 * by the roll, lifted by the bounce, rocked by a hit's flinch, turned over
 * by the tumble. */
Frame3 monster_tipped(const MonsterView *v, float angle, float lift);

/* Each kind's shape (game/alien_draw.c: the stalker and the spitter;
 * game/brute_draw.c; game/drone_draw.c). */
void stalker_draw(const MonsterView *v, const Monster *m);
void spitter_draw(const MonsterView *v, const Monster *m);
void brute_draw(const MonsterView *v, const Monster *m);
void drone_draw(const MonsterView *v, const Monster *m);

/* The splats and the flying parts (game/gore_draw.c); 'right' and 'up' are
 * the camera's (drops face the eye). */
void gore_draw(Depth3 *d, const World *w, float alpha, Vec3 right, Vec3 up);

/* Where the shotgun's muzzle is in the world this frame (the tracers start
 * there and the muzzle flash lights from there). */
Vec3 viewmodel_muzzle(const World *w, float alpha);
