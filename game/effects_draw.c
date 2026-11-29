/* =============================================================================
 * game/effects_draw.c: the blasts, fires and barrels, and their light (see
 * effects_draw.h)
 *
 * The 3D pass has no blending, but it has SCREEN-DOOR see-through
 * (depth3_set_see_through: a dithered share of the pixels left out), so a
 * fading effect THINS away. A fireball is two discs facing the eye (a hot
 * core in front of a cooler shell), very bright (emissive well over 1, so
 * the engine's bloom makes it glow), thinning out at its end; smoke is a
 * grey-brown veil (tune.smoke_opacity at first) that grows as it rises and
 * thins to nothing, and casts no shadow once it is thin; a flame is a tongue (a streak wide at
 * its foot, pointed at its tip) that flickers; debris is a small tumbling
 * box, glowing hot at first; the shock ring is a flat band on the floor.
 * Colours and shapes are art direction and live here; lifetimes, speeds
 * and sizes are tuned (tune.effect_*).
 * ============================================================================= */
#include "game/effects_draw.h"

#include <SDL3/SDL.h>
#include "core/config.h"   /* GAME_TICK_DT */
#include "core/tuning.h"
#include "game/shape3d.h"

static const Color FIRE_WHITE = { 1.00f, 0.95f, 0.80f, 1 };
static const Color FIRE_GOLD  = { 1.00f, 0.72f, 0.25f, 1 };
static const Color FIRE_RED   = { 0.95f, 0.30f, 0.06f, 1 };
static const Color EMBER_DARK = { 0.35f, 0.08f, 0.03f, 1 };
static const Color SMOKE_WARM = { 0.46f, 0.40f, 0.34f, 1 };
static const Color SMOKE_DARK = { 0.36f, 0.34f, 0.32f, 1 };
static const Color DEBRIS     = { 0.16f, 0.15f, 0.14f, 1 };
static const Color BARREL_RED = { 0.62f, 0.07f, 0.05f, 1 };
static const Color BARREL_RIM = { 0.20f, 0.05f, 0.04f, 1 };
static const Color HAZARD     = { 0.95f, 0.72f, 0.10f, 1 };
static const Color IRON       = { 0.14f, 0.13f, 0.13f, 1 };
static const Color COALS      = { 1.00f, 0.45f, 0.10f, 1 };
static const Color FLASH_LIGHT = { 1.00f, 0.68f, 0.35f, 1 };
static const Color FIRE_LIGHT  = { 1.00f, 0.52f, 0.18f, 1 };

/* What every effect's drawing needs: the pass, the eye and the camera's axes. */
typedef struct View {
    Depth3 *d;
    Vec3    eye, right, up;
} View;

/* A disc of 'sides' corners facing the eye, turned by 'turn' radians. */
static void disc(const View *v, Vec3 c, float radius, int sides, float turn, Paint p)
{
    Vec3 pts[12];   /* at most 12 corners: a small array on the stack */
    sides = SDL_clamp(sides, 3, 12);
    for (int i = 0; i < sides; i++) {
        const float a = turn + 2.0f * SDL_PI_F * (float)i / (float)sides;
        pts[i] = vec3_add(c, vec3_add(vec3_scale(v->right, radius * SDL_cosf(a)), vec3_scale(v->up, radius * SDL_sinf(a))));
    }
    depth3_polygon(v->d, pts, sides, vec3_normalise(vec3_sub(v->eye, c), vec3(0, 0, -1)), p.color, p.glow, DEPTH3_PATTERN_PLAIN);
}

static void draw_fireball(const View *v, const Effect *e, Vec3 pos, float t)
{
    const float grow = 1.0f - (1.0f - SDL_min(1.0f, t * 3.0f)) * (1.0f - SDL_min(1.0f, t * 3.0f));   /* fast, then slow */
    const float fade = t > 0.6f ? 1.0f - (t - 0.6f) * 1.6f : 1.0f;
    const float s = e->size * (0.3f + 0.7f * grow) * (0.6f + 0.4f * fade);   /* shrinks a little ... */
    depth3_set_see_through(v->d, t > 0.55f ? (t - 0.55f) / 0.45f : 0.0f);   /* ... and thins away at its end */
    const Color c = t < 0.3f ? color_mix(FIRE_WHITE, FIRE_GOLD, t / 0.3f) : color_mix(FIRE_RED, EMBER_DARK, (t - 0.3f) / 0.7f);
    const float glow = 10.0f * (1.0f - t) * (1.0f - t) + 0.4f;
    disc(v, pos, s, 10, e->spin, (Paint){ c, glow });
    /* The core: hotter, smaller, a little nearer the eye so it shows in front. */
    const Vec3 front = vec3_add(pos, vec3_scale(vec3_normalise(vec3_sub(v->eye, pos), vec3(0, 0, -1)), s * 0.3f));
    disc(v, front, s * 0.55f, 8, e->spin + 0.4f, (Paint){ color_mix(FIRE_WHITE, FIRE_RED, t), glow * 1.4f });
    depth3_set_see_through(v->d, 0.0f);
}

static void draw_smoke(const View *v, const Effect *e, Vec3 pos, float t)
{
    const float s = e->size * (0.3f + 1.7f * SDL_sqrtf(t));   /* it keeps growing ... */
    const float glow = t < 0.2f ? 0.8f * (1.0f - t * 5.0f) : 0.0f;   /* lit from inside at first */
    const float opacity = tune.smoke_opacity * (1.0f - t) * (1.0f - t * 0.5f);   /* ... and thins to nothing */
    depth3_set_see_through(v->d, 1.0f - opacity);
    disc(v, pos, s, 8, e->spin, (Paint){ color_mix(SMOKE_WARM, SMOKE_DARK, SDL_min(1.0f, t * 2.0f)), glow + 0.02f });
    depth3_set_see_through(v->d, 0.0f);
}

static void draw_flame(const View *v, const Effect *e, Vec3 pos, float t, float time)
{
    const float flicker = 0.75f + 0.25f * SDL_sinf(time * 37.0f + e->spin * 5.0f);
    const float s = e->size * (1.0f - t * 0.8f) * flicker;
    const Vec3 tip = vec3_add(pos, vec3(0, s * 2.4f, 0));
    const Color c = t < 0.25f ? color_mix(FIRE_GOLD, FIRE_RED, t / 0.25f) : color_mix(FIRE_RED, EMBER_DARK, (t - 0.25f) / 0.75f);
    shape_streak(v->d, pos, tip, s * 0.55f, s * 0.04f, v->eye, (Paint){ c, 3.5f * (1.0f - t) + 0.8f });
}

static void draw_debris(const View *v, const Effect *e, Vec3 pos, float t)
{
    const float a = e->age * e->spin;
    const Frame3 f = frame3_scaled(frame3_turn(frame3_yaw(pos, e->spin * 0.3f), a, 0.0f, a * 0.7f),
                                   t > 0.7f ? (1.0f - t) / 0.3f : 1.0f);   /* shrinks away at the end */
    const float hot = SDL_clamp(1.0f - t * 2.5f, 0.0f, 1.0f);
    const Paint p = { color_mix(DEBRIS, FIRE_RED, hot), 3.0f * hot };
    shape_box_in(v->d, &f, vec3(0, 0, 0), vec3(e->size, e->size * 0.55f, e->size * 0.8f), p);
}

/* The shock ring: a flat band on the floor, racing out and thinning. */
static void draw_ring(const View *v, const Effect *e, Vec3 pos, float t)
{
    enum { SEGMENTS = 32 };
    const float r = e->size * (1.0f - (1.0f - t) * (1.0f - t));
    const float band = r * 0.08f * (1.0f - t) + 0.03f;
    const Paint p = { color_mix(FIRE_GOLD, FIRE_RED, t), 3.0f * (1.0f - t) * (1.0f - t) + 0.2f };
    for (int i = 0; i < SEGMENTS; i++) {
        const float a0 = 2.0f * SDL_PI_F * (float)i / (float)SEGMENTS, a1 = 2.0f * SDL_PI_F * (float)(i + 1) / (float)SEGMENTS;
        const float c0 = SDL_cosf(a0), s0 = SDL_sinf(a0), c1 = SDL_cosf(a1), s1 = SDL_sinf(a1);
        const float ri = SDL_max(0.0f, r - band);
        const Vec3 pts[4] = { vec3(pos.x + c0 * ri, pos.y, pos.z + s0 * ri), vec3(pos.x + c0 * r, pos.y, pos.z + s0 * r),
                              vec3(pos.x + c1 * r, pos.y, pos.z + s1 * r), vec3(pos.x + c1 * ri, pos.y, pos.z + s1 * ri) };
        depth3_polygon(v->d, pts, 4, vec3(0, 1, 0), p.color, p.glow, DEPTH3_PATTERN_PLAIN);
    }
}

/* A pellet's strike: a white four-pointed star, there for an instant. */
static void draw_glint(const View *v, const Effect *e, Vec3 pos, float t)
{
    const float s = e->size * (1.0f - t);
    const Paint p = { FIRE_WHITE, 12.0f };
    const Vec3 r = vec3_scale(v->right, s), u = vec3_scale(v->up, s);
    shape_streak(v->d, vec3_sub(pos, r), vec3_add(pos, r), s * 0.12f, s * 0.12f, v->eye, p);
    shape_streak(v->d, vec3_sub(pos, u), vec3_add(pos, u), s * 0.12f, s * 0.12f, v->eye, p);
}

static void draw_effect(const View *v, const Effect *e, float alpha, float time)
{
    if (!e->active || e->kind < EFFECT_FIREBALL) return;   /* the older kinds: game/actor_draw.c */
    const Vec3 pos = vec3_lerp(e->prev_pos, e->pos, alpha);
    const float t = SDL_clamp(e->age / SDL_max(e->life, 0.001f), 0.0f, 1.0f);   /* 0 new .. 1 gone */
    switch (e->kind) {
    case EFFECT_FIREBALL: draw_fireball(v, e, pos, t); break;
    case EFFECT_SMOKE: draw_smoke(v, e, pos, t); break;
    case EFFECT_FLAME: draw_flame(v, e, pos, t, time); break;
    case EFFECT_DEBRIS: draw_debris(v, e, pos, t); break;
    case EFFECT_SHOCKWAVE: draw_ring(v, e, pos, t); break;
    case EFFECT_GLINT: draw_glint(v, e, pos, t); break;
    default: break;
    }
}

/* ---- Barrels and braziers ------------------------------------------------------ */

/* A round column (a frustum when r0 != r1) on 'base', from height y0 (radius
 * r0) to y1 (radius r1), 'sides' faces round, with a flat top when 'top'. */
static void drum(Depth3 *d, Vec3 base, float r0, float r1, float y0, float y1, bool top, Paint p, Depth3Pattern pattern)
{
    enum { SIDES = 14 };
    const float slope = (r0 - r1) / SDL_max(y1 - y0, 0.001f);   /* the sides lean in by this much per metre up */
    Vec3 cap[SIDES];
    for (int i = 0; i < SIDES; i++) {
        const float a0 = 2.0f * SDL_PI_F * (float)i / (float)SIDES, a1 = 2.0f * SDL_PI_F * (float)(i + 1) / (float)SIDES;
        const float am = (a0 + a1) * 0.5f;
        const Vec3 pts[4] = {
            vec3(base.x + SDL_cosf(a0) * r0, base.y + y0, base.z + SDL_sinf(a0) * r0),
            vec3(base.x + SDL_cosf(a1) * r0, base.y + y0, base.z + SDL_sinf(a1) * r0),
            vec3(base.x + SDL_cosf(a1) * r1, base.y + y1, base.z + SDL_sinf(a1) * r1),
            vec3(base.x + SDL_cosf(a0) * r1, base.y + y1, base.z + SDL_sinf(a0) * r1),
        };
        depth3_polygon(d, pts, 4, vec3_normalise(vec3(SDL_cosf(am), slope, SDL_sinf(am)), vec3(1, 0, 0)), p.color, p.glow, pattern);
        cap[i] = pts[3];
    }
    if (top) depth3_polygon(d, cap, SIDES, vec3(0, 1, 0), p.color, p.glow, pattern);
}

static void draw_barrel(Depth3 *d, const Barrel *b, float time)
{
    const float r = tune.barrel_half_width * 0.95f, h = tune.barrel_height;
    /* A lit fuse: the body glows and throbs; a hit: a quick flash. */
    const float lit = b->fuse > 0.0f ? 1.2f + SDL_sinf(time * 40.0f) : 0.0f;
    const Paint body = { color_mix(BARREL_RED, FIRE_GOLD, b->hurt_flash * 0.5f), 0.08f + lit + b->hurt_flash };
    const Paint rim = { BARREL_RIM, 0.02f + lit * 0.5f };
    drum(d, b->pos, r, r, 0.0f, h, false, body, DEPTH3_PATTERN_PLAIN);
    drum(d, b->pos, r * 1.04f, r * 1.04f, h * 0.36f, h * 0.64f, false, (Paint){ HAZARD, 0.25f + lit }, DEPTH3_PATTERN_STRIPES);
    drum(d, b->pos, r * 1.06f, r * 1.06f, 0.0f, 0.05f, false, rim, DEPTH3_PATTERN_PLAIN);
    drum(d, b->pos, r * 1.06f, r * 1.06f, h - 0.05f, h, true, rim, DEPTH3_PATTERN_PLAIN);
    drum(d, b->pos, r * 0.16f, r * 0.16f, h, h + 0.04f, true, (Paint){ HAZARD, 0.4f }, DEPTH3_PATTERN_PLAIN);   /* the cap */
}

static void draw_brazier(Depth3 *d, const FireSpot *f)
{
    const Vec3 foot = vec3_sub(f->pos, vec3(0, tune.brazier_height, 0));
    const float bowl = tune.brazier_height * 0.6f;
    for (int i = 0; i < 3; i++) {
        const float a = 2.0f * SDL_PI_F * (float)i / 3.0f;
        const Vec3 c = vec3_add(foot, vec3(SDL_cosf(a) * 0.22f, bowl * 0.5f, SDL_sinf(a) * 0.22f));
        shape_box(d, c, vec3(1, 0, 0), vec3(0, 1, 0), vec3(0, 0, 1), vec3(0.03f, bowl * 0.5f, 0.03f), (Paint){ IRON, 0.0f });
    }
    drum(d, foot, 0.2f, 0.46f, bowl, tune.brazier_height, false, (Paint){ IRON, 0.05f }, DEPTH3_PATTERN_PLAIN);
    drum(d, foot, 0.42f, 0.42f, tune.brazier_height - 0.12f, tune.brazier_height - 0.06f, true, (Paint){ COALS, 3.0f },
         DEPTH3_PATTERN_LAVA);
}

void effects_draw(Depth3 *d, const World *w, float alpha)
{
    View v = { .d = d, .eye = world_eye(w, alpha) };
    depth3_camera_axes(world_yaw(w, alpha), world_pitch(w, alpha), NULL, &v.right, &v.up);
    const float time = w->time + alpha * GAME_TICK_DT;
    for (int i = 0; i < EFFECT_MAX; i++) draw_effect(&v, &w->effects.items[i], alpha, time);
    for (int i = 0; i < BARREL_MAX; i++) {
        if (w->hazards.barrels[i].active) draw_barrel(d, &w->hazards.barrels[i], time);
    }
    for (int i = 0; i < FIRE_MAX; i++) {
        const FireSpot *f = &w->hazards.fires[i];
        if (f->active && f->kind == FIRE_BRAZIER) draw_brazier(d, f);
    }
}

/* The square of a length (no square root: enough to compare distances). */
static float dist_sq(Vec3 v)
{
    return vec3_dot(v, v);
}

/* ---- Lights ------------------------------------------------------------------------ */

static void push_near(Depth3Scene *s, Depth3Light l)
{
    if (s->light_count < DEPTH3_MAX_LIGHTS) {
        s->lights[s->light_count++] = l;
        return;
    }
    int far = 0;
    float far_d = -1.0f;
    for (int i = 0; i < s->light_count; i++) {
        const float dist = dist_sq(vec3_sub(s->lights[i].pos, s->eye));
        if (dist > far_d) {
            far_d = dist;
            far = i;
        }
    }
    if (dist_sq(vec3_sub(l.pos, s->eye)) < far_d) s->lights[far] = l;
}

void effects_add_lights(Depth3Scene *scene, const World *w)
{
    const Hazards *h = &w->hazards;
    for (int i = 0; i < FLASH_MAX; i++) {
        const BlastFlash *f = &h->flashes[i];
        if (!f->active) continue;
        const float k = 1.0f - SDL_clamp(f->age / SDL_max(tune.blast_light_time, 0.001f), 0.0f, 1.0f);
        push_near(scene, (Depth3Light){ .pos = f->pos, .radius = tune.blast_light_radius * f->radius / 6.0f,
                                        .color = color_scale(FLASH_LIGHT, tune.blast_light_strength * k * k) });
    }
    if (tune.fire_light_radius <= 0.0f) return;
    const float reach2 = (tune.fire_light_radius * 3.0f) * (tune.fire_light_radius * 3.0f);
    for (int i = 0; i < FIRE_MAX; i++) {
        const FireSpot *f = &h->fires[i];
        if (!f->active || dist_sq(vec3_sub(f->pos, scene->eye)) > reach2) continue;
        /* Two waves out of step: a flicker that never quite repeats. */
        const float flicker = 0.75f + 0.15f * SDL_sinf(w->time * 13.0f + (float)i) + 0.1f * SDL_sinf(w->time * 29.0f + (float)i * 2.3f);
        push_near(scene, (Depth3Light){ .pos = vec3_add(f->pos, vec3(0, 0.6f, 0)), .radius = tune.fire_light_radius,
                                        .color = color_scale(FIRE_LIGHT, tune.fire_light_strength * flicker) });
    }
}
