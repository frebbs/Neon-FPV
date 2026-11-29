/* =============================================================================
 * game/alien_draw.c: the two aliens, the stalker and the spitter, in solid
 * lit shapes (render3d/shape3d.h)
 *
 * THE STALKER: thin, pale and quick. It runs bent almost flat, on long
 * jointed legs, its long arms ending in black claws, its narrow skull
 * reaching ahead with four glowing cyan eyes and a row of dark spines down
 * its back. About 1.4 m tall as it runs. When it LEAPS it stretches out:
 * the arms thrown forward, claws first, the legs tucked under it.
 *
 * THE SPITTER: squat and bloated, low on four stubby legs, mottled purple,
 * a row of glowing green blisters on its back, and under its small wide
 * head a sac of acid that glows. Winding up a shot (MONSTER_SHOOT) it rears
 * back and the sac swells and brightens; once the shot has left, the mouth
 * gapes and the sac hangs slack.
 *
 * HOW, as the zombie (game/zombie_draw.c): a POSE is a list of angles for
 * the state, two poses can be mixed, and the body is a tree of frames from
 * the root at the feet. Both start from a MonsterView (game/actor_parts.h).
 * ============================================================================= */
#include "game/actor_parts.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"

/* ---- The stalker ---------------------------------------------------------------- */

/* Angles, radians. The arms' are pitches in the WORLD (0: hanging straight
 * down, negative: forward); the drawing takes the torso's lean off them. */
typedef enum StalkerPart {
    S_HUNCH, S_HIP_L, S_HIP_R, S_KNEE_L, S_KNEE_R, S_ARM_L, S_ARM_R, S_ELBOW_L, S_ELBOW_R,
    S_SPLAY, S_HEAD, S_JAW, S_BOB, S_COUNT
} StalkerPart;

typedef struct StalkerPose {
    float v[S_COUNT];
} StalkerPose;

static const Color ST_SKIN = { 0.80f, 0.78f, 0.84f, 1 };
static const Color ST_DARK = { 0.34f, 0.20f, 0.42f, 1 };
static const Color ST_CLAW = { 0.08f, 0.07f, 0.09f, 1 };
static const Color ST_EYE  = { 0.45f, 0.95f, 1.00f, 1 };
static const Color ST_GUM  = { 0.35f, 0.06f, 0.12f, 1 };

static const float STALKER_GLOW = 0.15f;   /* pale things show in the dark */

static StalkerPose stalker_mix(const StalkerPose *a, const StalkerPose *b, float t)
{
    StalkerPose out;
    for (int i = 0; i < S_COUNT; i++) out.v[i] = a->v[i] + (b->v[i] - a->v[i]) * t;
    return out;
}

/* Running bent over: long strides, the arms swinging against the legs. */
static StalkerPose stalker_run(float ph)
{
    const float s = SDL_sinf(ph), c = SDL_cosf(ph);
    StalkerPose p = { { 0 } };
    p.v[S_HUNCH] = 0.8f;
    p.v[S_HIP_L] = -0.55f + 0.6f * s;
    p.v[S_HIP_R] = -0.55f - 0.6f * s;
    p.v[S_KNEE_L] = 1.25f + 0.5f * SDL_max(0.0f, c);
    p.v[S_KNEE_R] = 1.25f + 0.5f * SDL_max(0.0f, -c);
    p.v[S_ARM_L] = -0.35f - 0.55f * s;
    p.v[S_ARM_R] = -0.35f + 0.55f * s;
    p.v[S_ELBOW_L] = p.v[S_ELBOW_R] = -0.55f;
    p.v[S_SPLAY] = 0.15f;
    p.v[S_HEAD] = 0.05f * s;
    p.v[S_JAW] = 0.15f;
    p.v[S_BOB] = -0.04f * SDL_fabsf(c);
    return p;
}

/* Lying on its back, limbs folded up like a dead insect's. */
static StalkerPose stalker_dead(void)
{
    StalkerPose p = { { 0 } };
    p.v[S_HUNCH] = 0.2f;
    p.v[S_HIP_L] = -1.1f;
    p.v[S_HIP_R] = -0.5f;
    p.v[S_KNEE_L] = 1.8f;
    p.v[S_KNEE_R] = 1.0f;
    p.v[S_ARM_L] = -2.3f;
    p.v[S_ARM_R] = -0.9f;
    p.v[S_ELBOW_L] = p.v[S_ELBOW_R] = -1.2f;
    p.v[S_SPLAY] = 0.5f;
    p.v[S_HEAD] = -0.5f;
    p.v[S_JAW] = 0.6f;
    return p;
}

static StalkerPose stalker_pose(const MonsterView *v, const Monster *m)
{
    const StalkerPose run = stalker_run(v->ph);
    StalkerPose p = run;
    switch (m->state) {
    case MONSTER_LEAP:   /* stretched out flat, claws first, the legs tucked */
        p.v[S_HUNCH] = 1.35f;
        p.v[S_HIP_L] = p.v[S_HIP_R] = -1.45f;
        p.v[S_KNEE_L] = p.v[S_KNEE_R] = 2.2f;
        p.v[S_ARM_L] = p.v[S_ARM_R] = -1.75f;
        p.v[S_ELBOW_L] = p.v[S_ELBOW_R] = -0.05f;
        p.v[S_SPLAY] = 0.3f;
        p.v[S_HEAD] = -0.25f;
        p.v[S_JAW] = 0.75f;
        return stalker_mix(&run, &p, draw_smooth(v->t / 0.12f));
    case MONSTER_ATTACK: {   /* both claws up, then slashing down */
        const float windup = monster_stats(m->kind).windup;
        p.v[S_ARM_L] = p.v[S_ARM_R] = v->t < windup ? -2.6f : -0.3f;
        p.v[S_ELBOW_L] = p.v[S_ELBOW_R] = v->t < windup ? -0.8f : -0.1f;
        p.v[S_HUNCH] = v->t < windup ? 0.7f : 1.2f;
        p.v[S_JAW] = 0.8f;
        const float k = v->t < windup ? draw_smooth(v->t / windup) : 1.0f - draw_smooth((v->t - windup) / 0.4f);
        return stalker_mix(&run, &p, v->t < windup ? k : SDL_max(k, 0.5f));
    }
    case MONSTER_PAIN:
        p.v[S_HUNCH] = 0.4f;
        p.v[S_HEAD] = -0.6f;
        p.v[S_ARM_L] = 0.4f;
        p.v[S_ARM_R] = 0.2f;
        p.v[S_SPLAY] = 0.7f;
        p.v[S_JAW] = 0.9f;
        return stalker_mix(&run, &p, v->pain);
    case MONSTER_DYING:
    case MONSTER_DEAD: {
        const StalkerPose dead = stalker_dead();
        if (v->curl > 0.0f) {   /* killed mid-leap: curled up tight as it flies on, tumbling */
            p.v[S_HUNCH] = 1.2f;
            p.v[S_HIP_L] = p.v[S_HIP_R] = -1.9f;
            p.v[S_KNEE_L] = p.v[S_KNEE_R] = 2.4f;
            p.v[S_ARM_L] = p.v[S_ARM_R] = -1.0f;
            p.v[S_ELBOW_L] = p.v[S_ELBOW_R] = -1.6f;
            p.v[S_HEAD] = 0.4f;
            p.v[S_JAW] = 0.9f;
            return stalker_mix(&run, &p, draw_smooth(v->t / 0.15f));
        }
        StalkerPose out = stalker_mix(&run, &dead, v->fall);
        out.v[S_ARM_L] += 0.4f * v->flop;   /* the long limbs twitch after it lands */
        out.v[S_KNEE_R] += 0.4f * v->flop;
        return out;
    }
    default:
        return run;
    }
}

/* One leg from the hip: a long thigh forward, a long shin back, a clawed foot kept level. */
static void stalker_leg(const MonsterView *v, const Frame3 *pelvis, float side, float hip, float knee)
{
    const Frame3 thigh = frame3_turn(frame3_move(*pelvis, vec3(side * 0.1f, 0, 0)), hip, 0, side * -0.06f);
    shape_box_in(v->d, &thigh, vec3(0, -0.22f, 0), vec3(0.045f, 0.23f, 0.05f), monster_paint(v, ST_SKIN, STALKER_GLOW));
    const Frame3 shin = frame3_turn(frame3_move(thigh, vec3(0, -0.45f, 0)), knee, 0, 0);
    shape_box_in(v->d, &shin, vec3(0, -0.22f, 0), vec3(0.03f, 0.23f, 0.035f), monster_paint(v, ST_SKIN, STALKER_GLOW));
    shape_box_in(v->d, &shin, vec3(0, -0.05f, -0.04f), vec3(0.02f, 0.06f, 0.02f), monster_paint(v, ST_DARK, 0));
    const Frame3 foot = frame3_turn(frame3_move(shin, vec3(0, -0.45f, 0)), -(hip + knee), 0, 0);
    shape_box_in(v->d, &foot, vec3(0, -0.02f, 0.06f), vec3(0.035f, 0.02f, 0.09f), monster_paint(v, ST_DARK, 0));
    for (int i = -1; i <= 1; i++) {
        shape_spike_in(v->d, &foot, vec3((float)i * 0.022f, -0.02f, 0.15f), 0.01f, 0.08f, monster_paint(v, ST_CLAW, 0));
    }
}

/* One long arm from the shoulder, three long black claws on down from it. */
static void stalker_arm(const MonsterView *v, const Frame3 *chest, float side, float lean, float arm, float elbow,
                        float splay)
{
    const Frame3 upper = frame3_turn(frame3_move(*chest, vec3(side * 0.17f, 0.2f, 0)), arm - lean, 0, -side * splay);
    shape_box_in(v->d, &upper, vec3(0, -0.2f, 0), vec3(0.032f, 0.21f, 0.035f), monster_paint(v, ST_SKIN, STALKER_GLOW));
    const Frame3 fore = frame3_turn(frame3_move(upper, vec3(0, -0.42f, 0)), elbow, 0, 0);
    shape_box_in(v->d, &fore, vec3(0, -0.21f, 0), vec3(0.025f, 0.22f, 0.03f), monster_paint(v, ST_SKIN, STALKER_GLOW));
    shape_box_in(v->d, &fore, vec3(0, -0.12f, -0.03f), vec3(0.012f, 0.1f, 0.012f), monster_paint(v, ST_DARK, 0));
    const Frame3 hand = frame3_move(fore, vec3(0, -0.44f, 0));
    shape_box_in(v->d, &hand, vec3(0, -0.03f, 0), vec3(0.035f, 0.04f, 0.02f), monster_paint(v, ST_DARK, 0));
    const Frame3 claws = frame3_turn(frame3_move(hand, vec3(0, -0.06f, 0)), SDL_PI_F * 0.5f - 0.25f, 0, 0);
    for (int i = -1; i <= 1; i++) {
        shape_spike_in(v->d, &claws, vec3((float)i * 0.025f, 0, 0), 0.011f, 0.17f, monster_paint(v, ST_CLAW, 0));
    }
}

/* The long skull reaching ahead: four glowing eyes, a gaping jaw of teeth. */
static void stalker_head(const MonsterView *v, const Frame3 *chest, float lean, const StalkerPose *p)
{
    const Frame3 neck = frame3_turn(frame3_move(*chest, vec3(0, 0.26f, 0.02f)), -lean * 0.85f + p->v[S_HEAD], 0, 0);
    shape_box_in(v->d, &neck, vec3(0, 0.04f, 0.02f), vec3(0.035f, 0.06f, 0.04f), monster_paint(v, ST_SKIN, STALKER_GLOW));
    const Frame3 head = frame3_move(neck, vec3(0, 0.08f, 0.04f));
    shape_taper_in(v->d, &head, vec3(0, 0.05f, 0.1f), 0.05f, 0.06f, 0.15f, 0.075f, 0.15f, monster_paint(v, ST_SKIN, STALKER_GLOW));
    const Frame3 back = frame3_turn(head, -0.4f, SDL_PI_F, 0);   /* the crest, sweeping back */
    shape_spike_in(v->d, &back, vec3(0, 0.08f, 0.02f), 0.04f, 0.2f, monster_paint(v, ST_DARK, 0));
    for (int s = -1; s <= 1; s += 2) {
        const float x = (float)s;
        shape_box_in(v->d, &head, vec3(x * 0.04f, 0.07f, 0.25f), vec3(0.018f, 0.013f, 0.012f), monster_paint(v, ST_EYE, 5.0f));
        shape_box_in(v->d, &head, vec3(x * 0.077f, 0.06f, 0.17f), vec3(0.008f, 0.012f, 0.02f), monster_paint(v, ST_EYE, 4.0f));
    }
    const Frame3 jaw = frame3_turn(frame3_move(head, vec3(0, 0.0f, 0.0f)), p->v[S_JAW], 0, 0);
    shape_box_in(v->d, &jaw, vec3(0, -0.015f, 0.12f), vec3(0.05f, 0.015f, 0.12f), monster_paint(v, ST_SKIN, STALKER_GLOW));
    shape_box_in(v->d, &jaw, vec3(0, 0.003f, 0.12f), vec3(0.04f, 0.006f, 0.1f), monster_paint(v, ST_GUM, 0.2f));
}

void stalker_draw(const MonsterView *v, const Monster *m)
{
    const StalkerPose p = stalker_pose(v, m);
    const Frame3 root = monster_tipped(v, v->fall * SDL_PI_F * 0.5f, 0.15f);
    const Frame3 pelvis = frame3_move(root, vec3(0, 0.78f + p.v[S_BOB], 0));
    shape_box_in(v->d, &pelvis, vec3(0, 0, 0), vec3(0.11f, 0.06f, 0.07f), monster_paint(v, ST_DARK, 0));
    stalker_leg(v, &pelvis, -1.0f, p.v[S_HIP_L], p.v[S_KNEE_L]);
    stalker_leg(v, &pelvis, 1.0f, p.v[S_HIP_R], p.v[S_KNEE_R]);
    const float lean = p.v[S_HUNCH];
    const Frame3 waist = frame3_turn(frame3_move(pelvis, vec3(0, 0.04f, 0)), lean, 0, 0);
    shape_taper_in(v->d, &waist, vec3(0, 0.16f, 0), 0.16f, 0.12f, 0.09f, 0.07f, 0.065f, monster_paint(v, ST_SKIN, STALKER_GLOW));
    const Frame3 chest = frame3_move(waist, vec3(0, 0.32f, 0));
    shape_taper_in(v->d, &chest, vec3(0, 0.12f, 0), 0.13f, 0.17f, 0.11f, 0.12f, 0.09f, monster_paint(v, ST_SKIN, STALKER_GLOW));
    for (int i = 0; i < 3; i++) {   /* dark bands across the ribs */
        shape_box_in(v->d, &chest, vec3(0, 0.06f + 0.06f * (float)i, 0.1f), vec3(0.13f, 0.012f, 0.012f), monster_paint(v, ST_DARK, 0));
    }
    const Frame3 spine = frame3_turn(waist, -0.5f, SDL_PI_F, 0);   /* spines along the back, raking back */
    for (int i = 0; i < 5; i++) {
        shape_spike_in(v->d, &spine, vec3(0, 0.08f + 0.12f * (float)i, 0.03f + 0.03f * (float)i), 0.022f, 0.11f,
                       monster_paint(v, ST_DARK, 0));
    }
    stalker_arm(v, &chest, -1.0f, lean, p.v[S_ARM_L], p.v[S_ELBOW_L], p.v[S_SPLAY]);
    stalker_arm(v, &chest, 1.0f, lean, p.v[S_ARM_R], p.v[S_ELBOW_R], p.v[S_SPLAY]);
    stalker_head(v, &chest, lean, &p);
}

/* ---- The spitter ---------------------------------------------------------------- */

static const Color SP_SKIN    = { 0.38f, 0.30f, 0.42f, 1 };
static const Color SP_BELLY   = { 0.55f, 0.48f, 0.42f, 1 };
static const Color SP_SPOT    = { 0.20f, 0.15f, 0.24f, 1 };
static const Color SP_SAC     = { 0.40f, 1.00f, 0.22f, 1 };
static const Color SP_BLISTER = { 0.55f, 0.95f, 0.25f, 1 };
static const Color SP_MOUTH   = { 0.10f, 0.20f, 0.04f, 1 };
static const Color SP_EYE     = { 0.95f, 0.95f, 0.30f, 1 };

/* How full the sac is (0 slack .. 1 about to burst) and how far the mouth gapes. */
static void spitter_sac(const MonsterView *v, const Monster *m, float *swell, float *gape)
{
    *swell = 0.15f;
    *gape = 0.1f;
    if (m->state != MONSTER_SHOOT) return;
    if (!m->struck) {
        *swell = 0.15f + 0.85f * draw_smooth(v->t / SDL_max(tune.spitter_swell_time, 0.01f));
        *gape = 0.1f + 0.2f * *swell;
    } else {
        *swell = 0.0f;
        *gape = 0.8f;
    }
}

/* One stubby leg at 'at' (in the body's frame), stepping with 'swing'. */
static void spitter_leg(const MonsterView *v, const Frame3 *f, Vec3 at, float side, float swing)
{
    const Frame3 thigh = frame3_turn(frame3_move(*f, at), swing, 0, -side * 0.4f);
    shape_box_in(v->d, &thigh, vec3(0, -0.13f, 0), vec3(0.08f, 0.15f, 0.09f), monster_paint(v, SP_SKIN, 0.08f));
    const Frame3 foot = frame3_turn(frame3_move(thigh, vec3(0, -0.27f, 0)), -swing, 0, side * 0.4f);
    shape_box_in(v->d, &foot, vec3(0, -0.05f, 0.03f), vec3(0.08f, 0.06f, 0.1f), monster_paint(v, SP_SPOT, 0.05f));
}

void spitter_draw(const MonsterView *v, const Monster *m)
{
    float swell, gape;
    spitter_sac(v, m, &swell, &gape);
    const float s = SDL_sinf(v->ph);
    const float rear = m->state == MONSTER_SHOOT ? (m->struck ? 0.15f : -0.25f * swell) : 0.0f;
    /* Killed, it slumps: the legs give, the body sinks to the floor and rolls a little onto its back. */
    const Frame3 root = monster_tipped(v, v->fall * 0.35f, 0.0f);
    const Frame3 f = frame3_turn(frame3_move(root, vec3(0, 0.08f * SDL_fabsf(s) * (1.0f - v->fall) - 0.28f * v->fall, 0)),
                                 rear - 0.3f * v->pain, 0, 0.08f * s);
    const float legs = (1.0f - v->fall) * 0.45f;   /* dead: the legs fold */
    for (int i = 0; i < 4; i++) {
        const float side = i % 2 ? 1.0f : -1.0f, z = i < 2 ? 0.28f : -0.3f;
        spitter_leg(v, &f, vec3(side * 0.42f, 0.38f, z), side, (i == 0 || i == 3 ? s : -s) * legs);
    }
    /* The bloated body: a wide belly, a broad middle, a humped back. */
    shape_taper_in(v->d, &f, vec3(0, 0.38f, 0), 0.14f, 0.55f, 0.5f, 0.38f, 0.36f, monster_paint(v, SP_BELLY, 0.06f));
    shape_box_in(v->d, &f, vec3(0, 0.66f, 0), vec3(0.6f, 0.14f, 0.52f), monster_paint(v, SP_SKIN, 0.06f));
    shape_taper_in(v->d, &f, vec3(0, 0.93f, -0.05f), 0.13f, 0.38f, 0.34f, 0.58f, 0.5f, monster_paint(v, SP_SKIN, 0.06f));
    for (int i = 0; i < 6; i++) {   /* dark mottling on the flanks */
        const float x = i % 2 ? 0.605f : -0.605f;
        shape_box_in(v->d, &f, vec3(x, 0.62f + 0.06f * (float)(i % 3), -0.3f + 0.22f * (float)(i >> 1)), vec3(0.01f, 0.05f, 0.07f),
                     monster_paint(v, SP_SPOT, 0));
    }
    const float blister = 1.2f * (1.0f - v->fall) + 0.6f * swell;
    for (int i = 0; i < 4; i++) {   /* blisters of acid along the back */
        const float x = (i % 2 ? 0.14f : -0.14f), z = -0.32f + 0.16f * (float)i;
        shape_box_in(v->d, &f, vec3(x, 1.07f, z), vec3(0.06f, 0.04f, 0.06f), monster_paint(v, SP_BLISTER, blister));
    }
    /* The sac of acid under the head, swelling for a shot. */
    const float r = 0.17f + 0.13f * swell;
    /* Two eight-sided prisms crossed (one along the body, one across it): round from every side. */
    const Frame3 sac = frame3_move(f, vec3(0, 0.62f, 0.5f + r * 0.5f));
    const Frame3 across = frame3_turn(sac, 0, SDL_PI_F * 0.5f, 0);
    const Paint acid = monster_paint(v, SP_SAC, (1.0f + 4.0f * swell) * (1.0f - v->fall));
    shape_prism_in(v->d, &sac, vec3(0, 0, 0), r, r * 0.7f, 8, acid);
    shape_prism_in(v->d, &across, vec3(0, 0, 0), r * 0.92f, r * 0.8f, 8, acid);
    /* The small wide head with three eyes and a lipless mouth. */
    const Frame3 head = frame3_turn(frame3_move(f, vec3(0, 0.95f, 0.48f)), 0.1f, 0, 0);
    shape_box_in(v->d, &head, vec3(0, 0.05f, 0), vec3(0.2f, 0.08f, 0.13f), monster_paint(v, SP_SKIN, 0.06f));
    for (int i = -1; i <= 1; i++) {
        shape_box_in(v->d, &head, vec3((float)i * 0.07f, 0.12f, 0.1f), vec3(0.022f, 0.018f, 0.02f), monster_paint(v, SP_EYE, 2.5f * (1.0f - v->fall)));
    }
    const Frame3 jaw = frame3_turn(frame3_move(head, vec3(0, -0.02f, -0.1f)), gape, 0, 0);
    shape_box_in(v->d, &head, vec3(0, -0.01f, 0.12f), vec3(0.16f, 0.025f, 0.02f), monster_paint(v, SP_MOUTH, 1.0f));
    shape_box_in(v->d, &jaw, vec3(0, -0.04f, 0.11f), vec3(0.18f, 0.03f, 0.12f), monster_paint(v, SP_BELLY, 0.06f));
}
