/* =============================================================================
 * game/drone_draw.c: the drone, a hovering machine, in solid lit shapes
 *
 * THE LOOK: about 0.8 m across: a flat eight-sided hull with a dome on top
 * and a sensor pod under it, four arms out to four rotors, a red lamp for an
 * eye at the front and two short gun barrels under it. It hangs at the
 * middle of its box (MonsterView.centre), tilting into its motion as a
 * rotor craft does. Winding up a shot (MONSTER_SHOOT) the eye burns
 * brighter. Killed, it drops spinning, the rotors slowing, the eye
 * flickering out, trailing sparks and smoke (game/gore.c), and breaks apart
 * on the floor.
 *
 * It starts from a MonsterView (game/actor_parts.h); the tilt is read from
 * its body's velocity.
 * ============================================================================= */
#include "game/actor_parts.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"

static const Color DR_HULL  = { 0.42f, 0.45f, 0.50f, 1 };
static const Color DR_DARK  = { 0.12f, 0.13f, 0.15f, 1 };
static const Color DR_TRIM  = { 0.85f, 0.62f, 0.12f, 1 };
static const Color DR_EYE   = { 1.00f, 0.12f, 0.08f, 1 };
static const Color DR_BLADE = { 0.62f, 0.64f, 0.68f, 1 };

/* How far it leans (radians): nose down going forward, a bank going sideways. */
static void drone_tilt(const MonsterView *v, const Monster *m, float *pitch, float *roll)
{
    const Vec3 vel = m->body.vel;
    const float ahead = vec3_dot(vel, v->root.z), side = vec3_dot(vel, v->root.x);
    *pitch = SDL_clamp(ahead * tune.drone_tilt, -0.4f, 0.4f);
    *roll = SDL_clamp(side * tune.drone_tilt, -0.4f, 0.4f);
}

/* One arm out to a rotor: a strut, a hub, two blades turning at 'spin'. */
static void drone_rotor(const MonsterView *v, const Frame3 *hull, float angle, float spin, float alive)
{
    const Frame3 arm = frame3_turn(*hull, 0, angle, 0);
    shape_box_in(v->d, &arm, vec3(0, 0.02f, 0.3f), vec3(0.025f, 0.02f, 0.14f), monster_paint(v, DR_DARK, 0));
    const Frame3 hub = frame3_move(arm, vec3(0, 0.04f, 0.43f));
    shape_box_in(v->d, &hub, vec3(0, 0, 0), vec3(0.04f, 0.04f, 0.04f), monster_paint(v, DR_HULL, 0.05f));
    shape_box_in(v->d, &hub, vec3(0, 0.045f, 0), vec3(0.012f, 0.008f, 0.012f), monster_paint(v, DR_TRIM, 2.0f * alive));
    const Frame3 blades = frame3_turn(frame3_move(hub, vec3(0, 0.055f, 0)), 0, spin, 0);
    shape_box_in(v->d, &blades, vec3(0, 0, 0), vec3(0.17f, 0.004f, 0.022f), monster_paint(v, DR_BLADE, 0.2f * alive));
    shape_box_in(v->d, &blades, vec3(0, 0, 0), vec3(0.022f, 0.004f, 0.17f), monster_paint(v, DR_BLADE, 0.2f * alive));
}

void drone_draw(const MonsterView *v, const Monster *m)
{
    /* Killed, it falls (its body does: game/monster_drone.c) spinning ever faster, tipped over,
     * the rotors slowing and its eye flickering out; on the floor it breaks apart (game/gore.c). */
    const bool living = monster_alive(m);
    const float alive = living ? 1.0f : SDL_max(0.0f, 1.0f - v->t * 1.5f);
    const float flicker = living ? 1.0f : (SDL_sinf(v->t * 47.0f) > 0.2f ? alive : 0.0f);
    float pitch, roll;
    drone_tilt(v, m, &pitch, &roll);
    Frame3 hull = v->root;
    hull.o = v->centre;
    const float down = living ? 0.0f : 1.0f;
    hull = frame3_turn(hull, 0, v->spin, 0);
    hull = frame3_turn(hull, pitch * alive - 0.35f * v->pain + 0.5f * down + v->flinch_pitch, 0,
                       roll * alive + 0.35f * down + 0.25f * v->pain + v->flinch_roll);
    const Frame3 flat = frame3_turn(hull, SDL_PI_F * 0.5f, 0, 0);   /* its z axis straight down, for the prisms */
    shape_prism_in(v->d, &flat, vec3(0, 0, 0), 0.3f, 0.07f, 8, monster_paint(v, DR_HULL, 0.08f));
    shape_prism_in(v->d, &flat, vec3(0, 0, 0), 0.31f, 0.012f, 8, monster_paint(v, DR_TRIM, 1.2f * alive));   /* a lit band */
    shape_prism_in(v->d, &flat, vec3(0, 0, -0.1f), 0.17f, 0.04f, 8, monster_paint(v, DR_DARK, 0.05f));       /* the dome */
    shape_prism_in(v->d, &flat, vec3(0, 0, 0.1f), 0.11f, 0.04f, 6, monster_paint(v, DR_DARK, 0.05f));        /* the pod */
    const float spin = (v->ph * 3.0f + v->t * 45.0f) * alive;
    for (int i = 0; i < 4; i++) {
        const float a = SDL_PI_F * 0.25f + (float)i * SDL_PI_F * 0.5f;
        drone_rotor(v, &hull, a, spin * (i % 2 ? 1.0f : -1.0f), alive);
    }
    /* The eye: a red lamp in a dark housing, burning brighter while it aims. */
    float eye = 3.0f;
    if (m->state == MONSTER_SHOOT && !m->struck) eye += 5.0f * draw_smooth(v->t / SDL_max(tune.drone_glow_time, 0.01f));
    shape_box_in(v->d, &hull, vec3(0, 0, 0.29f), vec3(0.08f, 0.06f, 0.04f), monster_paint(v, DR_DARK, 0));
    shape_box_in(v->d, &hull, vec3(0, 0, 0.33f), vec3(0.05f, 0.035f, 0.01f), monster_paint(v, DR_EYE, eye * flicker));
    for (int s = -1; s <= 1; s += 2) {
        shape_box_in(v->d, &hull, vec3((float)s * 0.07f, -0.08f, 0.3f), vec3(0.015f, 0.015f, 0.07f), monster_paint(v, DR_DARK, 0));
    }
}
