/* =============================================================================
 * game/arms_draw.c: the player's rockets and plasma bolts in flight, and the
 * weapon and ammo pickups (see arms_draw.h)
 *
 * A ROCKET is drawn along its velocity: a frame whose z axis is its way
 * (render3d/shape3d.h's Frame3), a grey body with a red nose and four fins, and
 * a flickering flame out of its tail. A PLASMA BOLT is light only: a short
 * blue-violet streak along its way with a white-hot core facing the eye;
 * its high glow is what the bloom spreads into a halo.
 *
 * THE PICKUPS turn on their spots (actor_draw.c's frame): each its own
 * shape and colour, so they are told apart from afar: the rocket launcher
 * (an olive tube with an orange band), the plasma rifle (a white body round
 * violet coils), shells (a red box of brass-ended shells), rockets (a
 * crate with red noses) and cells (a violet power pack).
 * ============================================================================= */
#include "game/arms_draw.h"

#include <SDL3/SDL.h>
#include "core/config.h"   /* GAME_TICK_DT */
#include "core/tuning.h"

static const Color ROCKET_BODY = { 0.55f, 0.57f, 0.60f, 1 };
static const Color ROCKET_NOSE = { 0.80f, 0.15f, 0.10f, 1 };
static const Color FLAME       = { 1.00f, 0.62f, 0.20f, 1 };
static const Color VIOLET      = { 0.55f, 0.40f, 1.00f, 1 };
static const Color TUBE        = { 0.30f, 0.34f, 0.24f, 1 };
static const Color ORANGE      = { 1.00f, 0.50f, 0.12f, 1 };
static const Color CERAMIC     = { 0.80f, 0.82f, 0.86f, 1 };
static const Color DARK        = { 0.10f, 0.10f, 0.12f, 1 };
static const Color SHELL_RED   = { 0.62f, 0.12f, 0.08f, 1 };
static const Color BRASS       = { 0.90f, 0.70f, 0.30f, 1 };
static const Color CRATE       = { 0.34f, 0.36f, 0.30f, 1 };

/* A frame at 'pos' whose z axis points along 'dir' (any length but zero). */
static Frame3 frame_along(Vec3 pos, Vec3 dir)
{
    const Vec3 z = vec3_normalise(dir, vec3(0, 0, 1));
    const Vec3 helper = SDL_fabsf(z.y) > 0.9f ? vec3(1, 0, 0) : vec3(0, 1, 0);   /* not along z, so the cross has a length */
    const Vec3 x = vec3_normalise(vec3_cross(helper, z), vec3(1, 0, 0));
    return frame3_axes(pos, x, vec3_cross(z, x), z);
}

static void draw_rocket(Depth3 *d, const PlayerShot *s, Vec3 pos, float t)
{
    const Frame3 f = frame_along(pos, s->vel);
    shape_prism_in(d, &f, vec3(0, 0, 0), 0.045f, 0.16f, 8, (Paint){ ROCKET_BODY, 0.1f });
    shape_spike_in(d, &f, vec3(0, 0, 0.16f), 0.032f, 0.09f, (Paint){ ROCKET_NOSE, 0.4f });
    for (int i = 0; i < 4; i++) {
        const Frame3 fin = frame3_turn(f, 0, 0, (float)i * SDL_PI_F * 0.5f);
        shape_box_in(d, &fin, vec3(0.06f, 0, -0.12f), vec3(0.025f, 0.004f, 0.04f), (Paint){ DARK, 0 });
    }
    /* The flame: a spike out of the tail, flickering in length. */
    const float flicker = 0.8f + 0.2f * SDL_sinf(t * 70.0f) + 0.1f * SDL_sinf(t * 113.0f);
    const Frame3 back = frame3_turn(f, 0, SDL_PI_F, 0);
    shape_spike_in(d, &back, vec3(0, 0, 0.16f), 0.035f, 0.28f * flicker, (Paint){ FLAME, 6.0f });
    shape_spike_in(d, &back, vec3(0, 0, 0.16f), 0.018f, 0.16f * flicker, (Paint){ { 1, 0.95f, 0.8f, 1 }, 9.0f });
}

static void draw_bolt(Depth3 *d, const PlayerShot *s, Vec3 pos, Vec3 eye, Vec3 right, Vec3 up)
{
    /* Not drawn in its first metre (it is still in the gun), then smaller
     * while near the eye, so a bolt just fired never fills the view. */
    const float dist = vec3_length(vec3_sub(pos, eye));
    if (dist < 1.0f) return;
    const float near = SDL_clamp(dist / 3.0f, 0.3f, 1.0f);
    const float size = tune.plasma_bolt_size * near;
    const Vec3 dir = vec3_normalise(s->vel, vec3(0, 0, 1));
    /* The tail is no longer than the way it has come (not back through the gun). */
    const float tail = SDL_min(size * 5.0f, vec3_length(s->vel) * s->age);
    shape_streak(d, vec3_sub(pos, vec3_scale(dir, tail)), pos, size * 0.15f, size * 0.55f, eye, (Paint){ VIOLET, 5.0f });
    /* The core a little nearer the eye than the halo, so it is never hidden by it. */
    const Vec3 to_eye = vec3_normalise(vec3_sub(eye, pos), vec3(0, 1, 0));
    /* The halo a square turned on its corner, the core a square: an eight-pointed star of light. */
    const float k = 0.70710678f;   /* 1 / sqrt 2: the diagonals at length 1 */
    const Vec3 dr = vec3_scale(vec3_add(right, up), k), du = vec3_scale(vec3_sub(up, right), k);
    shape_quad_facing(d, pos, dr, du, size * 0.8f, (Paint){ VIOLET, 4.0f });
    shape_quad_facing(d, vec3_add(pos, vec3_scale(to_eye, size * 0.3f)), right, up, size * 0.35f,
                      (Paint){ { 0.85f, 0.8f, 1.0f, 1 }, 6.0f });
}

void player_shots_draw(Depth3 *d, const World *w, float alpha)
{
    const Vec3 eye = world_eye(w, alpha);
    Vec3 right, up;
    depth3_camera_axes(world_yaw(w, alpha), world_pitch(w, alpha), NULL, &right, &up);
    const float t = w->time + alpha * GAME_TICK_DT;
    for (int i = 0; i < PLAYER_SHOT_MAX; i++) {
        const PlayerShot *s = &w->arms.shots[i];
        if (!s->active) continue;
        const Vec3 pos = vec3_lerp(s->prev_pos, s->pos, alpha);
        if (s->weapon == WEAPON_ROCKETS) {
            if (vec3_length(vec3_sub(pos, eye)) < 0.6f) continue;   /* still in the tube */
            draw_rocket(d, s, pos, t + (float)i);
        } else {
            draw_bolt(d, s, pos, eye, right, up);
        }
    }
}

/* ---- The pickups ---------------------------------------------------------------- */

/* The frame turned so its z axis points up (shapes round z stand upright). */
static Frame3 upright(const Frame3 *f, Vec3 at)
{
    return frame3_turn(frame3_move(*f, at), -SDL_PI_F * 0.5f, 0, 0);
}

static void launcher_pickup(Depth3 *d, const Frame3 *f)
{
    const Vec3 c = vec3(0, 0.2f, 0);
    shape_prism_in(d, f, c, 0.09f, 0.38f, 10, (Paint){ TUBE, 0.1f });
    shape_prism_in(d, f, vec3(0, c.y, 0.38f), 0.11f, 0.04f, 10, (Paint){ { 0.4f, 0.42f, 0.46f, 1 }, 0.1f });
    shape_prism_in(d, f, vec3(0, c.y, 0.06f), 0.095f, 0.03f, 10, (Paint){ ORANGE, 2.2f });   /* the band */
    shape_box_in(d, f, vec3(0, c.y - 0.12f, -0.05f), vec3(0.025f, 0.06f, 0.035f), (Paint){ DARK, 0 });   /* the grip */
    shape_box_in(d, f, vec3(-0.11f, c.y + 0.04f, 0.0f), vec3(0.025f, 0.03f, 0.07f), (Paint){ DARK, 0 });  /* the sight */
}

static void plasma_pickup(Depth3 *d, const Frame3 *f, float time)
{
    const float y = 0.22f, pulse = 0.75f + 0.25f * SDL_sinf(time * 6.0f);
    shape_taper_in(d, f, vec3(0, y, -0.18f), 0.07f, 0.07f, 0.16f, 0.05f, 0.14f, (Paint){ CERAMIC, 0.1f });
    for (int i = 0; i < 5; i++) {
        shape_prism_in(d, f, vec3(0, y, 0.0f + 0.075f * (float)i), 0.045f, 0.012f, 8, (Paint){ VIOLET, 3.0f * pulse });
    }
    shape_prism_in(d, f, vec3(0, y, 0.16f), 0.016f, 0.2f, 6, (Paint){ { 0.9f, 0.85f, 1.0f, 1 }, 4.0f * pulse });
    shape_prism_in(d, f, vec3(0, y, 0.37f), 0.05f, 0.02f, 8, (Paint){ CERAMIC, 0.2f });
    shape_box_in(d, f, vec3(0, y - 0.1f, -0.2f), vec3(0.025f, 0.06f, 0.035f), (Paint){ DARK, 0 });
}

static void shells_pickup(Depth3 *d, const Frame3 *f)
{
    shape_box_in(d, f, vec3(0, 0.08f, 0), vec3(0.17f, 0.08f, 0.11f), (Paint){ SHELL_RED, 0.15f });
    for (int i = 0; i < 6; i++) {   /* the shells' brass ends showing through the open top */
        const Vec3 at = vec3(-0.11f + 0.11f * (float)(i % 3), 0.17f, i < 3 ? -0.05f : 0.05f);
        const Frame3 u = upright(f, at);
        shape_prism_in(d, &u, vec3(0, 0, 0), 0.03f, 0.015f, 8, (Paint){ BRASS, 0.5f });
    }
}

static void rockets_pickup(Depth3 *d, const Frame3 *f)
{
    shape_box_in(d, f, vec3(0, 0.1f, 0), vec3(0.2f, 0.1f, 0.14f), (Paint){ CRATE, 0.08f });
    shape_box_in(d, f, vec3(0, 0.1f, 0.142f), vec3(0.16f, 0.025f, 0.002f), (Paint){ ORANGE, 1.8f });   /* a stripe */
    for (int i = 0; i < 3; i++) {
        const Frame3 u = upright(f, vec3(-0.11f + 0.11f * (float)i, 0.2f, 0));
        shape_prism_in(d, &u, vec3(0, 0, 0.03f), 0.04f, 0.03f, 8, (Paint){ ROCKET_BODY, 0.1f });
        shape_spike_in(d, &u, vec3(0, 0, 0.06f), 0.03f, 0.09f, (Paint){ ROCKET_NOSE, 0.6f });
    }
}

static void cells_pickup(Depth3 *d, const Frame3 *f, float time)
{
    const float pulse = 0.7f + 0.3f * SDL_sinf(time * 5.0f);
    shape_box_in(d, f, vec3(0, 0.12f, 0), vec3(0.13f, 0.12f, 0.09f), (Paint){ CERAMIC, 0.1f });
    shape_box_in(d, f, vec3(0, 0.12f, 0), vec3(0.135f, 0.03f, 0.095f), (Paint){ VIOLET, 3.0f * pulse });   /* the band */
    for (int s = -1; s <= 1; s += 2) {
        const Frame3 u = upright(f, vec3((float)s * 0.06f, 0.26f, 0));
        shape_prism_in(d, &u, vec3(0, 0, 0), 0.025f, 0.02f, 8, (Paint){ DARK, 0 });   /* the terminals */
    }
}

bool pickup_arms_draw(Depth3 *d, const Frame3 *f, PickupType type, float time)
{
    switch (type) {
    case PICKUP_WEAPON_ROCKETS: launcher_pickup(d, f); return true;
    case PICKUP_WEAPON_PLASMA:  plasma_pickup(d, f, time); return true;
    case PICKUP_SHELLS:         shells_pickup(d, f); return true;
    case PICKUP_ROCKETS:        rockets_pickup(d, f); return true;
    case PICKUP_CELLS:          cells_pickup(d, f, time); return true;
    case PICKUP_HEALTH:
    case PICKUP_ARMOUR_GREEN:
    case PICKUP_ARMOUR_YELLOW:
    case PICKUP_TYPE_COUNT:     break;
    }
    return false;
}
