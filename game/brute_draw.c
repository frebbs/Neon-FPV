/* =============================================================================
 * game/brute_draw.c: the brute, a huge armoured alien, in solid lit shapes
 *
 * THE LOOK: about 2.4 m tall and broad as a doorway, dark red-brown hide
 * under grey armour plates (a chest plate split by a glowing orange seam,
 * great shoulder plates with a spike each, plated shins and fists), and a
 * small head sunk between the shoulders behind a slit of orange light. The
 * arms hang to its knees. It stomps; in MONSTER_CHARGE it drops its head
 * and leans far forward, the arms swept back, running hard; its attack
 * brings both fists down together.
 *
 * HOW, as the zombie (game/zombie_draw.c): a pose of angles for the
 * state, mixed between states, and a tree of frames from the feet. It
 * starts from a MonsterView (game/actor_parts.h).
 * ============================================================================= */
#include "game/actor_parts.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"

/* Angles, radians. The arms' are pitches in the WORLD (0: hanging, negative: forward). */
typedef enum BrutePart {
    B_HUNCH, B_HIP_L, B_HIP_R, B_KNEE_L, B_KNEE_R, B_ARM_L, B_ARM_R, B_ELBOW_L, B_ELBOW_R,
    B_SPLAY, B_HEAD, B_SWAY, B_BOB, B_COUNT
} BrutePart;

typedef struct BrutePose {
    float v[B_COUNT];
} BrutePose;

static const Color BR_HIDE   = { 0.42f, 0.24f, 0.20f, 1 };
static const Color BR_PLATE  = { 0.33f, 0.35f, 0.39f, 1 };
static const Color BR_DARK   = { 0.13f, 0.13f, 0.15f, 1 };
static const Color BR_SEAM   = { 1.00f, 0.52f, 0.15f, 1 };

static const float BRUTE_GLOW = 0.06f;

static BrutePose brute_mix(const BrutePose *a, const BrutePose *b, float t)
{
    BrutePose out;
    for (int i = 0; i < B_COUNT; i++) out.v[i] = a->v[i] + (b->v[i] - a->v[i]) * t;
    return out;
}

/* A heavy stomp: short strides, the body rolling side to side. */
static BrutePose brute_walk(float ph)
{
    const float s = SDL_sinf(ph), c = SDL_cosf(ph);
    BrutePose p = { { 0 } };
    p.v[B_HUNCH] = 0.25f;
    p.v[B_HIP_L] = -0.38f * s;
    p.v[B_HIP_R] = 0.38f * s;
    p.v[B_KNEE_L] = 0.15f + 0.45f * SDL_max(0.0f, c);
    p.v[B_KNEE_R] = 0.15f + 0.45f * SDL_max(0.0f, -c);
    p.v[B_ARM_L] = -0.1f + 0.25f * s;
    p.v[B_ARM_R] = -0.1f - 0.25f * s;
    p.v[B_ELBOW_L] = p.v[B_ELBOW_R] = -0.35f;
    p.v[B_SPLAY] = 0.2f;
    p.v[B_SWAY] = 0.06f * s;
    p.v[B_BOB] = -0.05f * SDL_fabsf(c);
    return p;
}

/* Running head down, leaning far over, the arms swept back. */
static BrutePose brute_charge(float ph)
{
    const float s = SDL_sinf(ph), c = SDL_cosf(ph);
    BrutePose p = brute_walk(ph);
    p.v[B_HUNCH] = 0.8f;
    p.v[B_HIP_L] = -0.35f - 0.7f * s;
    p.v[B_HIP_R] = -0.35f + 0.7f * s;
    p.v[B_KNEE_L] = 0.35f + 0.9f * SDL_max(0.0f, c);
    p.v[B_KNEE_R] = 0.35f + 0.9f * SDL_max(0.0f, -c);
    p.v[B_ARM_L] = 0.55f + 0.2f * s;
    p.v[B_ARM_R] = 0.55f - 0.2f * s;
    p.v[B_ELBOW_L] = p.v[B_ELBOW_R] = -0.9f;
    p.v[B_SPLAY] = 0.3f;
    p.v[B_HEAD] = 0.35f;
    p.v[B_BOB] = -0.12f - 0.06f * SDL_fabsf(c);
    return p;
}

static BrutePose brute_dead(void)
{
    BrutePose p = { { 0 } };
    p.v[B_HIP_L] = -0.2f;
    p.v[B_HIP_R] = -0.5f;
    p.v[B_KNEE_R] = 0.7f;
    p.v[B_ARM_L] = -2.4f;
    p.v[B_ARM_R] = -0.4f;
    p.v[B_ELBOW_L] = p.v[B_ELBOW_R] = -0.5f;
    p.v[B_SPLAY] = 0.6f;
    p.v[B_HEAD] = -0.4f;
    return p;
}

static BrutePose brute_pose(const MonsterView *v, const Monster *m)
{
    const BrutePose walk = brute_walk(v->ph);
    switch (m->state) {
    case MONSTER_CHARGE: {
        const BrutePose run = brute_charge(v->ph);
        return brute_mix(&walk, &run, draw_smooth(v->t / 0.25f));
    }
    case MONSTER_ATTACK: {   /* both fists raised high, then brought down together */
        BrutePose up = walk, down = walk;
        up.v[B_ARM_L] = up.v[B_ARM_R] = -2.9f;
        up.v[B_ELBOW_L] = up.v[B_ELBOW_R] = -0.6f;
        up.v[B_HUNCH] = -0.1f;
        up.v[B_SPLAY] = 0.1f;
        down.v[B_ARM_L] = down.v[B_ARM_R] = -0.9f;
        down.v[B_ELBOW_L] = down.v[B_ELBOW_R] = -0.1f;
        down.v[B_HUNCH] = 0.65f;
        down.v[B_SPLAY] = 0.05f;
        const float windup = monster_stats(m->kind).windup, strike = 0.12f;
        if (v->t < windup) return brute_mix(&walk, &up, draw_smooth(v->t / windup));
        if (v->t < windup + strike) return brute_mix(&up, &down, draw_smooth((v->t - windup) / strike));
        return brute_mix(&down, &walk, draw_smooth((v->t - windup - strike) / monster_stats(m->kind).recover));
    }
    case MONSTER_PAIN: {
        BrutePose hit = walk;
        hit.v[B_HUNCH] = -0.1f;
        hit.v[B_HEAD] = -0.4f;
        hit.v[B_SPLAY] = 0.45f;
        return brute_mix(&walk, &hit, v->pain * 0.7f);   /* it barely flinches */
    }
    case MONSTER_DYING:
    case MONSTER_DEAD: {
        const BrutePose dead = brute_dead();
        BrutePose out = brute_mix(&walk, &dead, v->fall);   /* v->fall: slow at first, then all at once */
        out.v[B_ARM_L] += 0.25f * v->flop;
        out.v[B_HEAD] += 0.2f * v->flop;
        return out;
    }
    default:
        return walk;
    }
}

static void brute_leg(const MonsterView *v, const Frame3 *pelvis, float side, float hip, float knee)
{
    const Frame3 thigh = frame3_turn(frame3_move(*pelvis, vec3(side * 0.24f, -0.04f, 0)), hip, 0, side * -0.05f);
    shape_box_in(v->d, &thigh, vec3(0, -0.27f, 0), vec3(0.14f, 0.28f, 0.15f), monster_paint(v, BR_HIDE, BRUTE_GLOW));
    const Frame3 shin = frame3_turn(frame3_move(thigh, vec3(0, -0.55f, 0)), knee, 0, 0);
    shape_box_in(v->d, &shin, vec3(0, -0.24f, 0), vec3(0.12f, 0.25f, 0.13f), monster_paint(v, BR_HIDE, BRUTE_GLOW));
    shape_box_in(v->d, &shin, vec3(0, -0.2f, 0.13f), vec3(0.13f, 0.22f, 0.03f), monster_paint(v, BR_PLATE, BRUTE_GLOW));
    shape_box_in(v->d, &shin, vec3(0, 0.0f, 0.14f), vec3(0.1f, 0.07f, 0.05f), monster_paint(v, BR_PLATE, BRUTE_GLOW));   /* the knee */
    const Frame3 foot = frame3_turn(frame3_move(shin, vec3(0, -0.5f, 0)), -(hip + knee), 0, 0);
    shape_box_in(v->d, &foot, vec3(0, -0.04f, 0.07f), vec3(0.14f, 0.05f, 0.21f), monster_paint(v, BR_DARK, 0));
}

static void brute_arm(const MonsterView *v, const Frame3 *chest, float side, float lean, float arm, float elbow,
                      float splay)
{
    const Frame3 upper = frame3_turn(frame3_move(*chest, vec3(side * 0.62f, 0.42f, 0)), arm - lean, 0, -side * splay);
    shape_box_in(v->d, &upper, vec3(0, -0.25f, 0), vec3(0.14f, 0.27f, 0.15f), monster_paint(v, BR_HIDE, BRUTE_GLOW));
    const Frame3 fore = frame3_turn(frame3_move(upper, vec3(0, -0.52f, 0)), elbow, 0, 0);
    shape_box_in(v->d, &fore, vec3(0, -0.24f, 0), vec3(0.15f, 0.26f, 0.16f), monster_paint(v, BR_HIDE, BRUTE_GLOW));
    shape_box_in(v->d, &fore, vec3(0, -0.3f, 0), vec3(0.165f, 0.16f, 0.175f), monster_paint(v, BR_PLATE, BRUTE_GLOW));   /* the gauntlet */
    const Frame3 fist = frame3_move(fore, vec3(0, -0.62f, 0));
    shape_box_in(v->d, &fist, vec3(0, 0, 0), vec3(0.18f, 0.14f, 0.18f), monster_paint(v, BR_DARK, 0.02f));
    const Frame3 knuckles = frame3_turn(fist, SDL_PI_F * 0.5f, 0, 0);   /* its z: on down the arm */
    for (int i = -1; i <= 1; i++) {
        shape_spike_in(v->d, &knuckles, vec3((float)i * 0.1f, 0.05f, 0.13f), 0.035f, 0.1f, monster_paint(v, BR_PLATE, 0));
    }
}

/* The small head sunk between the shoulders: a plated brow, a slit of light. */
static void brute_head(const MonsterView *v, const Frame3 *chest, float lean, float nod)
{
    const Frame3 head = frame3_turn(frame3_move(*chest, vec3(0, 0.58f, 0.14f)), -lean * 0.8f + nod, 0, 0);
    shape_box_in(v->d, &head, vec3(0, 0.1f, 0.04f), vec3(0.13f, 0.12f, 0.14f), monster_paint(v, BR_HIDE, BRUTE_GLOW));
    shape_box_in(v->d, &head, vec3(0, 0.19f, 0.06f), vec3(0.145f, 0.05f, 0.15f), monster_paint(v, BR_PLATE, BRUTE_GLOW));
    shape_box_in(v->d, &head, vec3(0, 0.11f, 0.185f), vec3(0.09f, 0.016f, 0.01f), monster_paint(v, BR_SEAM, 3.5f * (1.0f - v->fall)));
    const Frame3 tusks = frame3_turn(head, -0.6f, 0, 0);
    for (int s = -1; s <= 1; s += 2) {
        shape_spike_in(v->d, &tusks, vec3((float)s * 0.08f, 0.0f, 0.17f), 0.02f, 0.09f, monster_paint(v, BR_PLATE, 0.05f));
    }
}

void brute_draw(const MonsterView *v, const Monster *m)
{
    const BrutePose p = brute_pose(v, m);
    const Frame3 root = monster_tipped(v, v->fall * SDL_PI_F * 0.5f, 0.3f);
    const Frame3 pelvis = frame3_move(root, vec3(0, 1.12f + p.v[B_BOB], 0));
    brute_leg(v, &pelvis, -1.0f, p.v[B_HIP_L], p.v[B_KNEE_L]);
    brute_leg(v, &pelvis, 1.0f, p.v[B_HIP_R], p.v[B_KNEE_R]);
    shape_box_in(v->d, &pelvis, vec3(0, 0.04f, 0), vec3(0.32f, 0.12f, 0.19f), monster_paint(v, BR_PLATE, BRUTE_GLOW));
    const float lean = p.v[B_HUNCH];
    const Frame3 waist = frame3_turn(frame3_move(pelvis, vec3(0, 0.12f, 0)), lean * 0.4f, 0, p.v[B_SWAY]);
    shape_taper_in(v->d, &waist, vec3(0, 0.2f, 0), 0.2f, 0.42f, 0.27f, 0.32f, 0.22f, monster_paint(v, BR_HIDE, BRUTE_GLOW));
    const Frame3 chest = frame3_turn(frame3_move(waist, vec3(0, 0.38f, 0)), lean * 0.6f, 0, 0);
    shape_taper_in(v->d, &chest, vec3(0, 0.28f, 0), 0.3f, 0.62f, 0.36f, 0.44f, 0.29f, monster_paint(v, BR_HIDE, BRUTE_GLOW));
    for (int s = -1; s <= 1; s += 2) {   /* the chest plates, a glowing seam between, the shoulder plates */
        const float x = (float)s;
        shape_box_in(v->d, &chest, vec3(x * 0.22f, 0.3f, 0.33f), vec3(0.19f, 0.22f, 0.04f), monster_paint(v, BR_PLATE, BRUTE_GLOW));
        shape_box_in(v->d, &chest, vec3(x * 0.64f, 0.56f, 0), vec3(0.2f, 0.13f, 0.25f), monster_paint(v, BR_PLATE, BRUTE_GLOW));
        const Frame3 up = frame3_turn(chest, -SDL_PI_F * 0.5f, 0, 0);   /* its z: straight up */
        shape_spike_in(v->d, &up, vec3(x * 0.64f, 0.0f, 0.69f), 0.06f, 0.2f, monster_paint(v, BR_DARK, 0));
    }
    shape_box_in(v->d, &chest, vec3(0, 0.3f, 0.36f), vec3(0.025f, 0.2f, 0.012f), monster_paint(v, BR_SEAM, 3.0f * (1.0f - v->fall)));
    shape_box_in(v->d, &chest, vec3(0, 0.36f, -0.3f), vec3(0.4f, 0.26f, 0.05f), monster_paint(v, BR_PLATE, BRUTE_GLOW));   /* the back plate */
    brute_arm(v, &chest, -1.0f, lean, p.v[B_ARM_L], p.v[B_ELBOW_L], p.v[B_SPLAY]);
    brute_arm(v, &chest, 1.0f, lean, p.v[B_ARM_R], p.v[B_ELBOW_R], p.v[B_SPLAY]);
    brute_head(v, &chest, lean, p.v[B_HEAD]);
}
