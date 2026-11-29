/* =============================================================================
 * game/gore_draw.c: the splats on floors and walls, and the flying parts
 *
 * A SPLAT (game/decals.h) is a ragged blot lying a hair above its surface:
 * a fan of triangles round its middle, each edge point at its own distance
 * (from the splat's 'shape' seed, so it keeps its outline frame to frame),
 * and a few small drops round it. Fresh blood is bright and wet and
 * darkens as it dries; acid glows, then dims; oil stays black. It shrinks
 * away at the end of its life (the 3D pass has no see-through).
 * Splats lie a little apart in height (by their place in the ring), so two
 * on the same spot never fight for the depth.
 *
 * A PART (game/gibs.h) is drawn with its kind's own colours and shapes: a
 * zombie's head with its sockets and eyes, a limb with a sleeve and a raw,
 * bony end, a torso with bare ribs; a drone's dome, rotor arms and hull
 * plates with glowing broken edges cooling. It tumbles as it flies
 * (between two ticks its turn is blended) and shrinks away at the end.
 * Like all drawing, this only READS the World.
 * ============================================================================= */
#include "game/actor_parts.h"

#include <SDL3/SDL.h>
#include "core/config.h"   /* GAME_TICK_DT */
#include "core/tuning.h"

enum { SPLAT_POINTS = 10, SPLAT_DROPS = 3 };

static const float SPLAT_LIFT = 0.006f;     /* metres above its surface */
static const float SPLAT_LAYER = 0.0008f;   /* and this much more for each place in the ring (of 8) */
static const float SHRINK_TIME = 1.0f;      /* a part shrinks away over its last second */

typedef struct GoreLook {
    Color fresh, dry;    /* a splat's colour new, and dried */
    float glow, dry_glow;
} GoreLook;

static const GoreLook LOOKS[SPLAT_KIND_COUNT] = {
    [SPLAT_BLOOD] = { { 0.40f, 0.025f, 0.02f, 1 }, { 0.16f, 0.02f, 0.015f, 1 }, 0.06f, 0.0f },
    [SPLAT_ACID]  = { { 0.40f, 1.00f, 0.20f, 1 }, { 0.18f, 0.40f, 0.08f, 1 }, 0.80f, 0.15f },
    [SPLAT_OIL]   = { { 0.04f, 0.04f, 0.05f, 1 }, { 0.03f, 0.03f, 0.035f, 1 }, 0.0f, 0.0f },
};

/* A number 0..1 from a seed and an index: the same every frame. */
static float hash01(Uint32 seed, Uint32 i)
{
    Uint32 h = seed ^ (i * 0x9E3779B9u);
    h ^= h >> 16;
    h *= 0x7FEB352Du;
    h ^= h >> 15;
    h *= 0x846CA68Bu;
    h ^= h >> 16;
    return (float)(h & 0xFFFFu) / 65535.0f;
}

/* Two directions across a surface facing 'n' (length 1, at right angles). */
static void across(Vec3 n, float angle, Vec3 *t, Vec3 *b)
{
    const Vec3 ref = SDL_fabsf(n.y) < 0.9f ? vec3(0, 1, 0) : vec3(1, 0, 0);
    const Vec3 t0 = vec3_normalise(vec3_cross(n, ref), vec3(1, 0, 0));
    const Vec3 b0 = vec3_cross(n, t0);
    const float c = SDL_cosf(angle), s = SDL_sinf(angle);
    *t = vec3_add(vec3_scale(t0, c), vec3_scale(b0, s));
    *b = vec3_sub(vec3_scale(b0, c), vec3_scale(t0, s));
}

static void draw_splat(Depth3 *d, const Decal *s, int index)
{
    const GoreLook *look = &LOOKS[s->kind];
    const float u = SDL_clamp(s->age / SDL_max(s->life, 0.01f), 0.0f, 1.0f);
    const float dry = draw_smooth(u / 0.4f);
    const Color c = color_mix(look->fresh, look->dry, dry);
    const float glow = look->glow + (look->dry_glow - look->glow) * dry;
    const float size = s->size * (1.0f - draw_smooth((u - 0.85f) / 0.15f)) * (0.6f + 0.4f * draw_smooth(s->age / 0.15f));
    if (size <= 0.001f) return;
    Vec3 t, b;
    across(s->normal, s->angle, &t, &b);
    const Vec3 mid = vec3_add(s->pos, vec3_scale(s->normal, SPLAT_LIFT + SPLAT_LAYER * (float)(index % 8)));
    Vec3 edge[SPLAT_POINTS];
    for (int i = 0; i < SPLAT_POINTS; i++) {
        const float a = (float)i * 2.0f * SDL_PI_F / (float)SPLAT_POINTS;
        const float r = size * (0.6f + 0.4f * hash01(s->shape, (Uint32)i));
        edge[i] = vec3_add(mid, vec3_add(vec3_scale(t, SDL_cosf(a) * r), vec3_scale(b, SDL_sinf(a) * r)));
    }
    for (int i = 0; i < SPLAT_POINTS; i++) {   /* the blot: a fan round its middle (its edge is not convex) */
        const Vec3 tri[3] = { mid, edge[i], edge[(i + 1) % SPLAT_POINTS] };
        depth3_polygon(d, tri, 3, s->normal, c, glow, DEPTH3_PATTERN_PLAIN);
    }
    for (int k = 0; k < SPLAT_DROPS; k++) {    /* the drops round it: small six-sided blots */
        const Uint32 j = (Uint32)(SPLAT_POINTS + 3 * k);
        const float a = hash01(s->shape, j) * 2.0f * SDL_PI_F, dist = size * (1.05f + 0.5f * hash01(s->shape, j + 1));
        const float r = size * (0.1f + 0.14f * hash01(s->shape, j + 2));
        const Vec3 at = vec3_add(mid, vec3_add(vec3_scale(t, SDL_cosf(a) * dist), vec3_scale(b, SDL_sinf(a) * dist)));
        Vec3 hex[6];
        for (int i = 0; i < 6; i++) {
            const float h = (float)i * SDL_PI_F / 3.0f;
            hex[i] = vec3_add(at, vec3_add(vec3_scale(t, SDL_cosf(h) * r), vec3_scale(b, SDL_sinf(h) * r)));
        }
        depth3_polygon(d, hex, 6, s->normal, c, glow, DEPTH3_PATTERN_PLAIN);
    }
}

/* ---- The parts ------------------------------------------------------------------ */

/* A kind's colours for its parts: the skin (or plating), the cloth (or a
 * second colour), the eyes, and the raw inside. */
typedef struct PartLook {
    Color skin, cloth, eye, raw;
    float raw_glow;
} PartLook;

static const Color BONE = { 0.74f, 0.70f, 0.58f, 1 };

static PartLook part_look(MonsterKind kind)
{
    switch (kind) {
    case MONSTER_STALKER:
        return (PartLook){ { 0.80f, 0.78f, 0.84f, 1 }, { 0.34f, 0.20f, 0.42f, 1 }, { 0.45f, 0.95f, 1.00f, 1 }, LOOKS[SPLAT_ACID].fresh, 1.2f };
    case MONSTER_SPITTER:
        return (PartLook){ { 0.38f, 0.30f, 0.42f, 1 }, { 0.55f, 0.48f, 0.42f, 1 }, { 0.95f, 0.95f, 0.30f, 1 }, LOOKS[SPLAT_ACID].fresh, 1.2f };
    case MONSTER_BRUTE:
        return (PartLook){ { 0.42f, 0.24f, 0.20f, 1 }, { 0.33f, 0.35f, 0.39f, 1 }, { 1.00f, 0.52f, 0.15f, 1 }, LOOKS[SPLAT_BLOOD].fresh, 0.1f };
    case MONSTER_DRONE:
        return (PartLook){ { 0.42f, 0.45f, 0.50f, 1 }, { 0.12f, 0.13f, 0.15f, 1 }, { 1.00f, 0.12f, 0.08f, 1 }, { 1.0f, 0.45f, 0.12f, 1 }, 3.0f };
    case MONSTER_ZOMBIE:
    case MONSTER_KIND_COUNT:
    default:
        return (PartLook){ { 0.44f, 0.54f, 0.42f, 1 }, { 0.17f, 0.17f, 0.19f, 1 }, { 1.00f, 0.82f, 0.35f, 1 }, LOOKS[SPLAT_BLOOD].fresh, 0.1f };
    }
}

/* A flesh part: a head, a limb, a torso or a chunk, size 'h' (half its box). */
static void flesh_part(Depth3 *d, const Frame3 *f, GibPart part, const PartLook *k, float h)
{
    const Paint skin = { k->skin, 0.1f }, cloth = { k->cloth, 0.05f }, raw = { k->raw, k->raw_glow };
    switch (part) {
    case GIB_HEAD:
        shape_box_in(d, f, vec3(0, 0, 0), vec3(h, h * 1.05f, h), skin);
        for (int s = -1; s <= 1; s += 2) {
            shape_box_in(d, f, vec3((float)s * h * 0.45f, h * 0.2f, h), vec3(h * 0.25f, h * 0.18f, h * 0.06f), (Paint){ { 0.04f, 0.03f, 0.03f, 1 }, 0 });
            shape_box_in(d, f, vec3((float)s * h * 0.45f, h * 0.2f, h * 1.05f), vec3(h * 0.1f, h * 0.08f, h * 0.04f), (Paint){ k->eye, 1.5f });
        }
        shape_box_in(d, f, vec3(0, -h * 1.05f, 0), vec3(h * 0.5f, h * 0.15f, h * 0.5f), raw);   /* the torn neck */
        break;
    case GIB_LIMB:
        shape_box_in(d, f, vec3(0, 0, 0), vec3(h * 0.75f, h * 2.6f, h * 0.8f), skin);
        shape_box_in(d, f, vec3(0, -h * 1.4f, 0), vec3(h * 0.85f, h * 1.2f, h * 0.9f), cloth);   /* a sleeve, a trouser leg */
        shape_box_in(d, f, vec3(0, h * 2.65f, 0), vec3(h * 0.7f, h * 0.15f, h * 0.75f), raw);    /* the torn end */
        shape_box_in(d, f, vec3(0, h * 2.95f, 0), vec3(h * 0.22f, h * 0.35f, h * 0.22f), (Paint){ BONE, 0.05f });
        break;
    case GIB_TORSO:
        shape_taper_in(d, f, vec3(0, 0, 0), h * 1.3f, h * 1.4f, h * 0.85f, h * 1.05f, h * 0.7f, cloth);
        for (int i = 0; i < 3; i++) {
            shape_box_in(d, f, vec3(-h * 0.4f, h * (-0.3f + 0.4f * (float)i), h * 0.82f), vec3(h * 0.5f, h * 0.07f, h * 0.06f), (Paint){ BONE, 0.05f });
        }
        shape_box_in(d, f, vec3(0, h * 1.32f, 0), vec3(h * 1.2f, h * 0.12f, h * 0.7f), raw);
        break;
    case GIB_CHUNK:
    case GIB_DROP:
    case GIB_PART_COUNT:
    default:
        shape_box_in(d, f, vec3(0, 0, 0), vec3(h, h * 0.8f, h * 0.9f), raw);
        shape_box_in(d, f, vec3(0, h * 0.85f, 0), vec3(h * 0.9f, h * 0.12f, h * 0.8f), skin);
        break;
    }
}

/* A drone part: the dome, a rotor arm, a hull plate or a hot scrap; 'heat'
 * 1..0 as the broken edges cool. */
static void machine_part(Depth3 *d, const Frame3 *f, GibPart part, const PartLook *k, float h, float heat)
{
    const Paint hull = { k->skin, 0.05f }, dark = { k->cloth, 0.02f }, hot = { k->raw, k->raw_glow * heat };
    const Frame3 flat = frame3_turn(*f, SDL_PI_F * 0.5f, 0, 0);
    switch (part) {
    case GIB_HEAD:
        shape_prism_in(d, &flat, vec3(0, 0, 0), h * 1.4f, h * 0.5f, 8, dark);
        shape_box_in(d, f, vec3(0, 0, h * 1.3f), vec3(h * 0.4f, h * 0.3f, h * 0.15f), (Paint){ k->eye, 3.0f * heat });
        break;
    case GIB_LIMB:
        shape_box_in(d, f, vec3(0, 0, 0), vec3(h * 0.35f, h * 0.3f, h * 2.2f), dark);
        shape_box_in(d, f, vec3(0, h * 0.4f, h * 2.2f), vec3(h * 2.4f, h * 0.06f, h * 0.3f), hull);   /* a blade */
        shape_box_in(d, f, vec3(0, 0, -h * 2.25f), vec3(h * 0.4f, h * 0.35f, h * 0.1f), hot);
        break;
    case GIB_TORSO:
        shape_prism_in(d, &flat, vec3(0, 0, 0), h * 1.8f, h * 0.45f, 8, hull);
        shape_prism_in(d, &flat, vec3(0, 0, 0), h * 1.85f, h * 0.1f, 8, (Paint){ { 0.85f, 0.62f, 0.12f, 1 }, 0.5f * heat });
        shape_box_in(d, f, vec3(h * 1.2f, 0, 0), vec3(h * 0.5f, h * 0.5f, h * 0.9f), hot);   /* the broken side */
        break;
    case GIB_CHUNK:
    case GIB_DROP:
    case GIB_PART_COUNT:
    default:
        shape_box_in(d, f, vec3(0, 0, 0), vec3(h, h * 0.5f, h * 0.8f), dark);
        shape_box_in(d, f, vec3(0, h * 0.5f, 0), vec3(h * 0.5f, h * 0.1f, h * 0.4f), hot);
        break;
    }
}

static void draw_part(Depth3 *d, const Gib *p, float alpha, Vec3 right, Vec3 up)
{
    const Vec3 pos = vec3_lerp(p->prev_pos, p->pos, alpha);
    const float age = p->age + alpha * GAME_TICK_DT;
    const float keep = 1.0f - draw_smooth((age - (p->life - SHRINK_TIME)) / SHRINK_TIME);
    if (keep <= 0.01f) return;
    const PartLook k = part_look(p->kind);
    if (p->part == GIB_DROP) {
        shape_quad_facing(d, pos, right, up, p->size * keep, (Paint){ k.raw, k.raw_glow + 0.2f });
        return;
    }
    const Vec3 a = vec3_lerp(p->prev_angle, p->angle, alpha);
    const Frame3 f = frame3_scaled(frame3_turn(frame3_yaw(pos, a.y), a.x, 0, a.z), keep);
    if (p->kind == MONSTER_DRONE) {
        machine_part(d, &f, p->part, &k, p->size, 1.0f - draw_smooth(age / 3.0f));
    } else {
        flesh_part(d, &f, p->part, &k, p->size);
    }
}

void gore_draw(Depth3 *d, const World *w, float alpha, Vec3 right, Vec3 up)
{
    for (int i = 0; i < DECAL_MAX; i++) {
        if (w->decals.items[i].active) draw_splat(d, &w->decals.items[i], i);
    }
    for (int i = 0; i < GIB_MAX; i++) {
        if (w->gibs.items[i].active) draw_part(d, &w->gibs.items[i], alpha, right, up);
    }
}
