/* =============================================================================
 * game/actor_draw.c: what moves in the 3D pass (see actor_draw.h): the
 * monsters, the pickups, the effects and the pellets' tracers
 *
 * The zombie is game/zombie_draw.c, the gun in view game/viewmodel.c; the
 * shapes they are all made of, render3d/shape3d.h. Every piece only READS the
 * World. Colours and shapes are the art direction and live here; how fast
 * things turn, bob and fade are tuned numbers (tune.pickup_spin...). The
 * medkit and the shells' box are the engine's shapes (render3d/props3d.h).
 * ============================================================================= */
#include "game/actor_draw.h"

#include <SDL3/SDL.h>
#include "core/config.h"   /* GAME_TICK_DT */
#include "core/tuning.h"
#include "game/actor_parts.h"
#include "render3d/props3d.h"   /* the medkit and the ammo box */
#include "render3d/shape3d.h"
#include "game/arms_draw.h"   /* the weapon and ammo pickups, the player's rockets and bolts */

/* ---- Pickups ------------------------------------------------------------------ */

static const Color SHELL_RED    = { 0.62f, 0.12f, 0.08f, 1 };
static const Color SHELL_BRASS  = { 0.90f, 0.70f, 0.30f, 1 };
static const Color VEST_GREEN   = { 0.20f, 0.72f, 0.30f, 1 };
static const Color VEST_YELLOW  = { 0.95f, 0.75f, 0.15f, 1 };
static const Color STRAP        = { 0.10f, 0.11f, 0.12f, 1 };

/* A box of shotgun shells (the engine's ammo box, render3d/props3d.h): red,
 * its brass ends showing through the open top, its lid thrown back. */
static void draw_shells(Depth3 *d, const Frame3 *f)
{
    Props3Ammo box = props3_ammo_default();
    box.half = vec3(0.17f, 0.08f, 0.11f);
    box.body = (Paint){ SHELL_RED, 0.15f };
    box.band = (Paint){ color_scale(SHELL_RED, 0.6f), 0.1f };
    box.rounds_paint = (Paint){ SHELL_BRASS, 0.5f };
    box.lid = (Paint){ color_scale(SHELL_RED, 0.8f), 0.1f };
    props3_ammo(d, f, &box);
}

/* An armoured vest standing up: the body, two shoulder straps round the
 * neck's gap, a raised collar at the back, two chest plates, a glowing band. */
static void draw_armour(Depth3 *d, const Frame3 *f, Color c)
{
    const Paint plate = { c, 0.3f }, light = { color_scale(c, 1.15f), 0.35f }, dark = { STRAP, 0.02f };
    shape_taper_in(d, f, vec3(0, 0.25f, 0), 0.17f, 0.22f, 0.09f, 0.19f, 0.08f, plate);
    for (int s = -1; s <= 1; s += 2) {
        shape_box_in(d, f, vec3((float)s * 0.14f, 0.50f, 0), vec3(0.05f, 0.085f, 0.08f), plate);         /* a strap */
        shape_box_in(d, f, vec3((float)s * 0.085f, 0.30f, 0.095f), vec3(0.07f, 0.1f, 0.012f), light);     /* a chest plate */
    }
    shape_box_in(d, f, vec3(0, 0.47f, -0.06f), vec3(0.09f, 0.05f, 0.022f), plate);                        /* the collar */
    shape_box_in(d, f, vec3(0, 0.14f, 0), vec3(0.205f, 0.02f, 0.085f), (Paint){ color_scale(c, 1.2f), 1.6f });   /* the band */
    shape_box_in(d, f, vec3(0, 0.095f, 0), vec3(0.195f, 0.018f, 0.08f), dark);                            /* the belt */
}

static void draw_pickup(Depth3 *d, const Pickups3 *ps, int i, float time)
{
    if (!pickups3_present(ps, i)) return;
    const Pickup3 *p = &ps->items[i];
    /* Bobbing and turning, each a little out of step with the others (the engine's pool: pickups3_bob, _spin). */
    const Frame3 f = props3_pickup_frame(p->pos, pickups3_bob(ps, i, time), pickups3_spin(ps, i, time));
    switch ((PickupType)p->kind) {
    case PICKUP_HEALTH: {
        const Props3Health medkit = props3_health_default();   /* a white case, a red cross on its top and sides, a handle */
        props3_health(d, &f, &medkit);
        break;
    }
    case PICKUP_SHELLS: draw_shells(d, &f); break;
    case PICKUP_ARMOUR_GREEN: draw_armour(d, &f, VEST_GREEN); break;
    case PICKUP_ARMOUR_YELLOW: draw_armour(d, &f, VEST_YELLOW); break;
    case PICKUP_TYPE_COUNT:
    default: pickup_arms_draw(d, &f, (PickupType)p->kind, time); break;   /* the weapons and ammo */
    }
}

/* ---- Effects and tracers ------------------------------------------------------- */

static void draw_effect(Depth3 *d, const Effect *e, float alpha, Vec3 eye, Vec3 right, Vec3 up)
{
    if (!e->active) return;
    const Vec3 pos = vec3_lerp(e->prev_pos, e->pos, alpha);
    const float t = SDL_clamp(e->age / SDL_max(e->life, 0.001f), 0.0f, 1.0f);   /* 0 new .. 1 gone */
    switch (e->kind) {
    case EFFECT_SPARK: {
        /* A hot streak along its way, yellow-white cooling to orange. */
        const Vec3 tail = vec3_sub(pos, vec3_scale(e->vel, 0.025f));
        const Color c = color_mix((Color){ 1.0f, 0.95f, 0.7f, 1 }, (Color){ 1.0f, 0.45f, 0.1f, 1 }, t);
        const float half = e->size * 0.35f * (1.0f - t * 0.5f);
        shape_streak(d, tail, pos, half, half, eye, (Paint){ c, 5.0f });
        break;
    }
    case EFFECT_PUFF: {
        /* Grey dust growing and thinning away: a soft veil (shape_veil), its
         * corners as far out as the square's it replaces (1.2 x its half size). */
        const float s = e->size * (0.5f + 1.5f * t);
        shape_veil(d, pos, eye, right, up, s * 1.2f, 8, e->spin, 1.0f - tune.dust_opacity * (1.0f - t),
                   (Paint){ { 0.48f, 0.46f, 0.44f, 1 }, 0.05f });
        break;
    }
    case EFFECT_BLOOD:
        shape_quad_facing(d, pos, right, up, e->size * (1.0f - 0.6f * t), (Paint){ { 0.42f, 0.03f, 0.02f, 1 }, 0.15f });
        break;
    case EFFECT_EMBER:
        shape_quad_facing(d, pos, right, up, e->size * (1.0f - t), (Paint){ { 1.0f, 0.42f, 0.08f, 1 }, 4.0f });
        break;
    case EFFECT_KIND_COUNT:
    default: break;
    }
}

/* The last shot's pellets as thin bright streaks flying from the muzzle to
 * where each one stopped: the head runs out ahead, the tail follows it in
 * as the tracer time runs out. */
static void draw_tracers(Depth3 *d, const World *w, float alpha, Vec3 eye)
{
    const float age = w->volley_age + alpha * GAME_TICK_DT;
    if (w->dead || w->last_volley.count <= 0 || age >= tune.tracer_time || w->gun.shots <= 0) return;
    const float t = SDL_clamp(age / SDL_max(tune.tracer_time, 0.001f), 0.0f, 1.0f);
    const Vec3 muzzle = viewmodel_muzzle(w, alpha);
    const Paint hot = { { 1.0f, 0.85f, 0.55f, 1 }, 2.5f * (1.0f - t) + 0.8f };
    for (int i = 0; i < w->last_volley.count && i < SHOTGUN_MAX_PELLETS; i++) {
        const Pellet *p = &w->last_volley.pellets[i];
        const float head = SDL_min(1.0f, 0.3f + 2.0f * t);
        const float tail = SDL_clamp(head - 0.5f, 0.03f, 0.97f);
        const Vec3 a = vec3_lerp(muzzle, p->end, tail), b = vec3_lerp(muzzle, p->end, head);
        /* As wide on the screen near as far: the width grows with the distance from the eye. */
        const float wa = tune.tracer_width * vec3_length(vec3_sub(a, eye)), wb = tune.tracer_width * vec3_length(vec3_sub(b, eye));
        shape_streak(d, a, b, wa, wb, eye, hot);
    }
}

void actors_draw(Depth3 *d, const World *w, float alpha)
{
    for (int i = 0; i < MONSTER_MAX; i++) monster_draw(d, &w->monsters[i], alpha);
    projectiles_draw(d, w, alpha);
    player_shots_draw(d, w, alpha);
    exits_draw(d, w, alpha);
    const float time = w->time + alpha * GAME_TICK_DT;
    for (int i = 0; i < w->pickups.count; i++) draw_pickup(d, &w->pickups, i, time);
    const Vec3 eye = world_eye(w, alpha);
    Vec3 right, up;
    depth3_camera_axes(world_yaw(w, alpha), world_pitch(w, alpha), NULL, &right, &up);
    gore_draw(d, w, alpha, right, up);
    for (int i = 0; i < EFFECT_MAX; i++) draw_effect(d, &w->effects.items[i], alpha, eye, right, up);
    draw_tracers(d, w, alpha, eye);
}
