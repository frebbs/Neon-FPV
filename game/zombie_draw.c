/* =============================================================================
 * game/zombie_draw.c: the zombie, a dead man walking, in solid lit shapes
 *
 * THE LOOK: rotting grey-green skin, a torn dark shirt over an open belly
 * and bare ribs, dark trousers torn at one shin; hunched, its head lolling
 * to one side with the jaw hanging open, two dim yellow eyes deep in their
 * sockets, the arms held out ahead with clawed hands. It fits its body's
 * box (0.8 x 1.8 m, feet at body.pos) except for the reaching arms.
 *
 * HOW. A POSE is a short list of angles (the hunch, each hip, knee,
 * shoulder and elbow, the head's tilt, the jaw, the fall...). The monster's
 * state gives one: walking swings the legs with the walk cycle (m->walk),
 * an attack raises the arms through the wind-up then brings them down, a
 * hurt one is thrown back, a dying one's knees buckle and it goes over (on
 * its back, or its face when struck from behind, twisting with a push from
 * the side: game/monster_draw.c's MonsterView), bounces once and lies there.
 * Two poses can be mixed (pose_mix), so one state flows into the next.
 * Then the body is built as a tree of frames (render3d/shape3d.h): the root at
 * the feet facing body.yaw, the hips and the torso from it, the shoulders
 * and the neck from the torso, each limb from its joint.
 * ============================================================================= */
#include "game/actor_parts.h"

#include <SDL3/SDL.h>
#include "core/config.h"   /* GAME_TICK_DT */
#include "core/tuning.h"
#include "render3d/shape3d.h"

/* The angles of a pose, radians (pitch: positive tips a limb's end BACK;
 * forward is negative), and two lengths. */
typedef enum PosePart {
    P_HUNCH,       /* the torso bent forward at the waist */
    P_FALL,        /* the whole body tipped back about the feet (pi/2: lying) */
    P_LEG_L, P_LEG_R, P_KNEE_L, P_KNEE_R,
    P_ARM_L, P_ARM_R, P_ELBOW_L, P_ELBOW_R,
    P_SPLAY,       /* the arms turned out to the sides */
    P_HEAD_ROLL, P_HEAD_PITCH, P_JAW,
    P_SWAY,        /* the body's lean from side to side */
    P_BOB,         /* metres up or down */
    P_COUNT
} PosePart;

typedef struct Pose {
    float v[P_COUNT];
} Pose;

static const Color SKIN     = { 0.44f, 0.54f, 0.42f, 1 };
static const Color SKIN_PALE = { 0.55f, 0.62f, 0.52f, 1 };
static const Color BRUISE   = { 0.30f, 0.30f, 0.34f, 1 };
static const Color SHIRT    = { 0.17f, 0.17f, 0.19f, 1 };
static const Color TROUSERS = { 0.11f, 0.12f, 0.15f, 1 };
static const Color SHOES    = { 0.09f, 0.07f, 0.05f, 1 };
static const Color GORE     = { 0.30f, 0.03f, 0.03f, 1 };
static const Color BONE     = { 0.72f, 0.68f, 0.55f, 1 };
static const Color SOCKET   = { 0.04f, 0.03f, 0.03f, 1 };
static const Color MOUTH    = { 0.12f, 0.02f, 0.02f, 1 };
static const Color EYE      = { 1.00f, 0.82f, 0.35f, 1 };

/* What every part of one zombie is drawn with. */
typedef struct Body {
    Depth3 *d;
    float   flash;   /* its hurt_flash: every colour goes towards red */
} Body;

/* A faint glow of its own on every part, so a zombie in a dark corner still
 * shows its shape (a touch of the uncanny, too). */
static const float BODY_GLOW = 0.12f;

static Paint paint(const Body *b, Color c, float glow)
{
    return hurt_paint(b->flash, c, glow + BODY_GLOW);   /* white-hot for a moment when hit, then red (game/monster_draw.c) */
}

static Pose pose_mix(const Pose *a, const Pose *b, float t)
{
    Pose out;
    for (int i = 0; i < P_COUNT; i++) out.v[i] = a->v[i] + (b->v[i] - a->v[i]) * t;
    return out;
}

static float smooth(float t)
{
    t = SDL_clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

/* Shambling along: one leg (the right) drags, the arms reach and sway. */
static Pose pose_walk(float ph)
{
    const float s = SDL_sinf(ph), c = SDL_cosf(ph);
    Pose p = { { 0 } };
    p.v[P_HUNCH] = 0.42f;
    p.v[P_LEG_L] = -0.42f * s;
    p.v[P_LEG_R] = 0.30f * s;
    p.v[P_KNEE_L] = 0.12f + 0.55f * SDL_max(0.0f, c);
    p.v[P_KNEE_R] = 0.10f + 0.25f * SDL_max(0.0f, -c);
    p.v[P_ARM_L] = -1.65f + 0.12f * s;
    p.v[P_ARM_R] = -1.40f - 0.10f * s;
    p.v[P_ELBOW_L] = -0.15f;
    p.v[P_ELBOW_R] = -0.35f;
    p.v[P_SPLAY] = 0.10f;
    p.v[P_HEAD_ROLL] = 0.38f + 0.08f * SDL_sinf(ph * 0.5f);
    p.v[P_HEAD_PITCH] = 0.30f;
    p.v[P_JAW] = 0.32f + 0.10f * SDL_sinf(ph * 1.3f);
    p.v[P_SWAY] = 0.07f * s;
    p.v[P_BOB] = -0.03f * SDL_fabsf(c);
    return p;
}

/* Lying on its back, one arm flung over its head, the head turned aside. */
static Pose pose_dead(void)
{
    Pose p = { { 0 } };
    p.v[P_FALL] = SDL_PI_F * 0.5f;
    p.v[P_LEG_L] = -0.05f;
    p.v[P_LEG_R] = -0.35f;
    p.v[P_KNEE_R] = 0.55f;
    p.v[P_ARM_L] = -2.6f;
    p.v[P_ARM_R] = -0.25f;
    p.v[P_ELBOW_L] = -0.4f;
    p.v[P_ELBOW_R] = -0.6f;
    p.v[P_SPLAY] = 0.45f;
    p.v[P_HEAD_ROLL] = 0.95f;
    p.v[P_HEAD_PITCH] = -0.2f;
    p.v[P_JAW] = 0.6f;
    return p;
}

/* Going down (v->fall 0..1): the knees buckle first and it sinks, the
 * arms dropping, then it goes over (on its back or its face: the root,
 * monster_tipped) into the dead pose; after it lands the limbs flop. */
static Pose pose_dying(const Pose *walk, const MonsterView *v)
{
    const Pose dead = pose_dead();
    Pose crumple = pose_mix(walk, &dead, 0.25f);
    crumple.v[P_KNEE_L] = 1.15f;
    crumple.v[P_KNEE_R] = 0.9f;
    crumple.v[P_LEG_L] = -0.65f;
    crumple.v[P_LEG_R] = -0.4f;
    crumple.v[P_BOB] = -0.3f;
    crumple.v[P_HUNCH] = 0.75f;
    crumple.v[P_ARM_L] = -0.35f;
    crumple.v[P_ARM_R] = 0.15f;
    crumple.v[P_HEAD_PITCH] = 0.6f;
    crumple.v[P_FALL] = 0.2f;
    const float k = v->fall, buckle = 0.35f;
    Pose p = k < buckle ? pose_mix(walk, &crumple, smooth(k / buckle)) : pose_mix(&crumple, &dead, smooth((k - buckle) / (1.0f - buckle)));
    p.v[P_ARM_L] += 0.4f * v->flop;
    p.v[P_ARM_R] -= 0.3f * v->flop;
    p.v[P_KNEE_R] += 0.25f * v->flop;
    p.v[P_HEAD_ROLL] += 0.3f * v->flop;
    return p;
}

/* The pose of its state, 't' seconds into it. */
static Pose pose_for(const Monster *m, const MonsterView *v)
{
    const float t = v->t;
    const Pose walk = pose_walk(v->ph);
    switch (m->state) {
    case MONSTER_ATTACK: {
        Pose up = walk, down = walk;   /* arms raised high, then brought down hard */
        up.v[P_ARM_L] = up.v[P_ARM_R] = -2.75f;
        up.v[P_ELBOW_L] = up.v[P_ELBOW_R] = -0.5f;
        up.v[P_HUNCH] = 0.15f;
        up.v[P_JAW] = 0.7f;
        up.v[P_HEAD_PITCH] = -0.1f;
        down.v[P_ARM_L] = down.v[P_ARM_R] = -0.55f;
        down.v[P_ELBOW_L] = down.v[P_ELBOW_R] = -0.1f;
        down.v[P_HUNCH] = 0.8f;
        down.v[P_JAW] = 0.5f;
        const float windup = tune.zombie_windup, strike = 0.12f;
        if (t < windup) return pose_mix(&walk, &up, smooth(t / windup));
        if (t < windup + strike) return pose_mix(&up, &down, smooth((t - windup) / strike));
        return pose_mix(&down, &walk, smooth((t - windup - strike) / tune.zombie_recover));
    }
    case MONSTER_PAIN: {
        Pose hit = walk;   /* thrown back: the torso up, the head back, the arms flung */
        hit.v[P_HUNCH] = -0.15f;
        hit.v[P_HEAD_PITCH] = -0.5f;
        hit.v[P_ARM_L] = -0.5f;
        hit.v[P_ARM_R] = -0.3f;
        hit.v[P_SPLAY] = 0.5f;
        hit.v[P_JAW] = 0.75f;
        const float k = SDL_sinf(SDL_PI_F * SDL_clamp(t / SDL_max(tune.zombie_pain_time, 0.01f), 0.0f, 1.0f));
        return pose_mix(&walk, &hit, k);
    }
    case MONSTER_DYING:
    case MONSTER_DEAD:
        return pose_dying(&walk, v);
    case MONSTER_CHASE:
    default:
        return walk;
    }
}

/* One leg from the hip: thigh, knee, shin, foot. 'side' -1 left, +1 right. */
static void draw_leg(const Body *b, const Frame3 *pelvis, float side, float hip, float knee)
{
    const Frame3 thigh = frame3_turn(frame3_move(*pelvis, vec3(side * 0.11f, -0.03f, 0)), hip, 0, side * -0.04f);
    shape_box_in(b->d, &thigh, vec3(0, -0.21f, 0), vec3(0.078f, 0.22f, 0.085f), paint(b, TROUSERS, 0));
    const Frame3 shin = frame3_turn(frame3_move(thigh, vec3(0, -0.43f, 0)), knee, 0, 0);
    if (side > 0.0f) {
        /* The right trouser leg is torn off below the knee: grey skin, a wound. */
        shape_box_in(b->d, &shin, vec3(0, -0.04f, 0), vec3(0.075f, 0.05f, 0.08f), paint(b, TROUSERS, 0));
        shape_box_in(b->d, &shin, vec3(0, -0.24f, 0), vec3(0.055f, 0.18f, 0.06f), paint(b, SKIN, 0));
        shape_box_in(b->d, &shin, vec3(0.01f, -0.2f, 0.055f), vec3(0.03f, 0.05f, 0.012f), paint(b, GORE, 0.05f));
    } else {
        shape_box_in(b->d, &shin, vec3(0, -0.21f, 0), vec3(0.065f, 0.215f, 0.07f), paint(b, TROUSERS, 0));
    }
    const Frame3 foot = frame3_move(shin, vec3(0, -0.43f, 0));
    shape_box_in(b->d, &foot, vec3(0, -0.04f, 0.05f), vec3(0.06f, 0.04f, 0.12f), paint(b, SHOES, 0));
}

/* One arm from the shoulder: upper arm, elbow, forearm, a hand with claws. */
static void draw_arm(const Body *b, const Frame3 *chest, float side, float shoulder, float elbow, float splay)
{
    const Frame3 upper = frame3_turn(frame3_move(*chest, vec3(side * 0.25f, 0.20f, 0)), shoulder, 0, -side * splay);
    /* The left sleeve is whole; the right is ripped away at the shoulder. */
    shape_box_in(b->d, &upper, vec3(0, -0.15f, 0), vec3(0.058f, 0.16f, 0.06f), paint(b, side < 0.0f ? SHIRT : SKIN, 0));
    if (side > 0.0f) shape_box_in(b->d, &upper, vec3(0, -0.02f, 0), vec3(0.068f, 0.05f, 0.068f), paint(b, SHIRT, 0));
    const Frame3 fore = frame3_turn(frame3_move(upper, vec3(0, -0.31f, 0)), elbow, 0, 0);
    shape_box_in(b->d, &fore, vec3(0, -0.14f, 0), vec3(0.045f, 0.15f, 0.048f), paint(b, SKIN, 0));
    shape_box_in(b->d, &fore, vec3(side * 0.035f, -0.1f, 0.0f), vec3(0.014f, 0.05f, 0.03f), paint(b, BRUISE, 0));
    const Frame3 hand = frame3_move(fore, vec3(0, -0.30f, 0));
    shape_box_in(b->d, &hand, vec3(0, -0.05f, 0), vec3(0.05f, 0.06f, 0.024f), paint(b, SKIN_PALE, 0));
    /* Three crooked fingers, as pyramids pointing on down the arm. */
    const Frame3 claws = frame3_turn(frame3_move(hand, vec3(0, -0.10f, 0)), SDL_PI_F * 0.5f - 0.35f, 0, 0);
    for (int i = -1; i <= 1; i++) {
        shape_spike_in(b->d, &claws, vec3((float)i * 0.03f, 0, 0), 0.012f, 0.07f, paint(b, SKIN_PALE, 0));
    }
}

/* The head on its neck: lolling, the jaw hanging, the eyes deep and dim. */
static void draw_head(const Body *b, const Frame3 *chest, const Pose *p)
{
    const Frame3 neck = frame3_turn(frame3_move(*chest, vec3(0, 0.27f, 0.03f)), p->v[P_HEAD_PITCH] * 0.5f, 0,
                                    p->v[P_HEAD_ROLL] * 0.4f);
    shape_box_in(b->d, &neck, vec3(0, 0.05f, 0), vec3(0.05f, 0.07f, 0.05f), paint(b, SKIN, 0));
    const Frame3 head = frame3_turn(frame3_move(neck, vec3(0, 0.11f, 0.01f)), p->v[P_HEAD_PITCH] * 0.5f, 0.12f,
                                    p->v[P_HEAD_ROLL] * 0.6f);
    shape_box_in(b->d, &head, vec3(0, 0.12f, -0.01f), vec3(0.10f, 0.115f, 0.11f), paint(b, SKIN_PALE, 0));
    shape_box_in(b->d, &head, vec3(0, 0.18f, 0.095f), vec3(0.095f, 0.022f, 0.025f), paint(b, BRUISE, 0));   /* the brow */
    shape_box_in(b->d, &head, vec3(-0.03f, 0.235f, -0.06f), vec3(0.06f, 0.01f, 0.05f), paint(b, SOCKET, 0)); /* what hair is left */
    for (int s = -1; s <= 1; s += 2) {
        const float x = (float)s * 0.045f;
        shape_box_in(b->d, &head, vec3(x, 0.14f, 0.1f), vec3(0.03f, 0.022f, 0.012f), paint(b, SOCKET, 0));
        shape_box_in(b->d, &head, vec3(x, 0.14f, 0.108f), vec3(0.011f, 0.009f, 0.006f), paint(b, EYE, 2.5f));
    }
    shape_box_in(b->d, &head, vec3(0, 0.07f, 0.1f), vec3(0.05f, 0.022f, 0.012f), paint(b, MOUTH, 0));       /* the open mouth */
    const Frame3 jaw = frame3_turn(frame3_move(head, vec3(0, 0.05f, -0.02f)), p->v[P_JAW], 0, 0);
    shape_box_in(b->d, &jaw, vec3(0, -0.02f, 0.07f), vec3(0.08f, 0.022f, 0.06f), paint(b, SKIN, 0));
    shape_box_in(b->d, &jaw, vec3(0, 0.006f, 0.115f), vec3(0.06f, 0.008f, 0.01f), paint(b, BONE, 0));        /* teeth */
}

/* The hips, the torso bent over them, the shoulders, the head. */
static void draw_trunk(const Body *b, const Frame3 *root, const Pose *p)
{
    const Frame3 pelvis = frame3_move(*root, vec3(0, 0.95f + p->v[P_BOB], 0));
    shape_box_in(b->d, &pelvis, vec3(0, 0.03f, 0), vec3(0.17f, 0.09f, 0.11f), paint(b, TROUSERS, 0));
    draw_leg(b, &pelvis, -1.0f, p->v[P_LEG_L], p->v[P_KNEE_L]);
    draw_leg(b, &pelvis, 1.0f, p->v[P_LEG_R], p->v[P_KNEE_R]);
    const Frame3 waist = frame3_turn(frame3_move(pelvis, vec3(0, 0.1f, 0)), p->v[P_HUNCH] * 0.5f, 0, p->v[P_SWAY]);
    /* The belly: bare where the shirt is torn, with an open wound. */
    shape_taper_in(b->d, &waist, vec3(0, 0.13f, 0), 0.13f, 0.18f, 0.11f, 0.16f, 0.10f, paint(b, SKIN, 0));
    shape_box_in(b->d, &waist, vec3(0.05f, 0.1f, 0.1f), vec3(0.045f, 0.035f, 0.012f), paint(b, GORE, 0.05f));
    shape_box_in(b->d, &waist, vec3(-0.13f, 0.16f, 0.0f), vec3(0.05f, 0.12f, 0.115f), paint(b, SHIRT, 0));   /* a hanging flap */
    const Frame3 chest = frame3_turn(frame3_move(waist, vec3(0, 0.26f, 0)), p->v[P_HUNCH] * 0.5f, 0, 0);
    shape_taper_in(b->d, &chest, vec3(0, 0.12f, 0), 0.13f, 0.24f, 0.125f, 0.19f, 0.11f, paint(b, SHIRT, 0));
    /* The shirt ripped open on the left of the chest: grey skin and three bare ribs. */
    shape_box_in(b->d, &chest, vec3(-0.09f, 0.11f, 0.118f), vec3(0.08f, 0.09f, 0.012f), paint(b, BRUISE, 0));
    for (int i = 0; i < 3; i++) {
        shape_box_in(b->d, &chest, vec3(-0.09f, 0.05f + 0.055f * (float)i, 0.132f), vec3(0.07f, 0.011f, 0.008f),
                     paint(b, BONE, 0));
    }
    shape_box_in(b->d, &chest, vec3(0.12f, 0.04f, 0.12f), vec3(0.025f, 0.02f, 0.008f), paint(b, GORE, 0.05f));
    draw_arm(b, &chest, -1.0f, p->v[P_ARM_L], p->v[P_ELBOW_L], p->v[P_SPLAY]);
    draw_arm(b, &chest, 1.0f, p->v[P_ARM_R], p->v[P_ELBOW_R], p->v[P_SPLAY]);
    draw_head(b, &chest, p);
}

void zombie_draw(Depth3 *d, const Monster *m, float alpha)
{
    if (!m->active || m->gibbed) return;
    const MonsterView v = monster_view(d, m, alpha);   /* where, how far into its state, how it falls */
    const Pose p = pose_for(m, &v);
    /* Falling about the heels (back, or on its face), lifted by the thickness of the back as it goes down. */
    const Frame3 root = monster_tipped(&v, p.v[P_FALL], 0.12f);
    const Body b = { d, v.flash };
    draw_trunk(&b, &root, &p);
}
