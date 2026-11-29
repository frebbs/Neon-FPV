/* =============================================================================
 * game/level_draw.c: a level into the 3D pass (see level_draw.h)
 *
 * A level's faces are made by cutting each brush's planes against each
 * other (brush3_face): slow work, and the same every frame, since a level
 * never changes while it is played. So they are made ONCE into a cache of
 * triangles, and each frame copies the cache into the frame in one go
 * (depth3_vertices). The cache knows which level it holds by a FINGERPRINT
 * of the level's brushes (their boxes, planes and materials, mixed into one
 * number): a new level, or the title's hangar after the game's outpost,
 * makes it again. Drawing owns the cache (static, never freed: the rules
 * never see it).
 * ============================================================================= */
#include "game/level_draw.h"

#include <SDL3/SDL.h>

/* Vertices the cache holds at most (44 bytes each: 4.4 MB). A bigger level
 * is drawn face by face every frame, as before. */
enum { CACHE_VERTICES = 98304 };

static Depth3Vertex g_cache[CACHE_VERTICES];
static Uint32 g_cache_count;
static Uint64 g_cache_print;   /* the fingerprint of the level it holds; 0: none */

/* Mixes 'bytes' into the running fingerprint 'h' (FNV-1a: each byte is
 * XORed in, then the whole multiplied by a large prime, so any change to
 * any byte changes the result). */
static Uint64 mix(Uint64 h, const void *bytes, size_t size)
{
    const Uint8 *p = bytes;
    for (size_t i = 0; i < size; i++) h = (h ^ p[i]) * 0x100000001B3ull;
    return h;
}

/* The level's fingerprint: its brushes' boxes, plane counts, first plane
 * and material. Quick (a few numbers per brush) and never 0. */
static Uint64 fingerprint(const Level *l)
{
    Uint64 h = mix(0xCBF29CE484222325ull, &l->brush_count, sizeof l->brush_count);
    for (int i = 0; i < l->brush_count; i++) {
        const Brush3 *b = &l->brushes[i];
        h = mix(h, &b->mins, sizeof b->mins);
        h = mix(h, &b->maxs, sizeof b->maxs);
        h = mix(h, &b->plane_count, sizeof b->plane_count);
        h = mix(h, &b->material, sizeof b->material);
        if (b->plane_count > 0) h = mix(h, &b->planes[b->plane_count - 1], sizeof b->planes[0]);
    }
    return h != 0 ? h : 1;
}

/* Every visible face of every brush, cut from its planes, into 'd'. */
static void draw_faces(Depth3 *d, const Level *l)
{
    Vec3 face[BRUSH3_MAX_FACE_POINTS];   /* one face at a time: on the stack, reused */
    for (int i = 0; i < l->brush_count; i++) {
        const Brush3 *b = &l->brushes[i];
        const MaterialDef *m = material_def(b->material);
        if (m->invisible) continue;
        const MaterialDetail *k = material_detail(b->material);
        depth3_set_detail(d, (int)k->detail, k->strength);
        for (int p = 0; p < b->plane_count; p++) {
            const int n = brush3_face(b, p, face);
            if (n >= 3) depth3_polygon(d, face, n, b->planes[p].normal, m->albedo, m->emissive, (Depth3Pattern)m->pattern);
        }
    }
    depth3_set_detail(d, 0, 0.0f);   /* what is drawn after the level has none unless it asks */
}

void level_draw(Depth3 *d, const Level *l)
{
    const Uint64 print = fingerprint(l);
    if (print != g_cache_print) {
        /* Make the cache: the faces collected into it instead of a frame. */
        static Depth3 collector;   /* static: a Depth3 is big; it only points at g_cache */
        depth3_begin_collect(&collector, g_cache, CACHE_VERTICES);
        depth3_begin(&collector, NULL);
        draw_faces(&collector, l);
        const bool whole = collector.dropped == 0;
        g_cache_count = whole ? collector.count : 0;
        g_cache_print = whole ? print : 0;
        if (!whole) {   /* too big to keep: drawn face by face, every frame */
            draw_faces(d, l);
            return;
        }
    }
    depth3_vertices(d, g_cache, g_cache_count);
}

void level_draw_sky(Depth3 *d, Vec3 eye)
{
    /* Far enough to be behind everything in a level, near enough that the
     * depth keeps plenty of precision. Normals point inwards (to the eye);
     * the sky pattern ignores them anyway. */
    const float s = 2000.0f;
    const Color none = { 0, 0, 0, 1 };
    static const float SIGN[2] = { -1.0f, 1.0f };
    for (int axis = 0; axis < 3; axis++) {
        for (int k = 0; k < 2; k++) {
            /* The face on side SIGN[k] of 'axis': its four corners. */
            Vec3 pts[4];
            for (int c = 0; c < 4; c++) {
                const float u = (c == 1 || c == 2) ? s : -s;
                const float v = (c >= 2) ? s : -s;
                const float w = SIGN[k] * s;
                const Vec3 local = axis == 0 ? vec3(w, u, v) : axis == 1 ? vec3(u, w, v) : vec3(u, v, w);
                pts[c] = vec3_add(eye, local);
            }
            const Vec3 normal = axis == 0 ? vec3(-SIGN[k], 0, 0) : axis == 1 ? vec3(0, -SIGN[k], 0) : vec3(0, 0, -SIGN[k]);
            depth3_polygon(d, pts, 4, normal, none, 0.0f, DEPTH3_PATTERN_SKY);
        }
    }
}

int level_pick_lights(const Level *l, Vec3 eye, Depth3Light *out, int max)
{
    /* A light's "nearness": how far the eye is from the edge of its reach
     * (negative inside it). Chosen by repeated picking of the nearest left:
     * a level has few dozen lights, so this simple way is quick enough. */
    bool taken[LEVEL_MAX_LIGHTS] = { false };
    int count = 0;
    while (count < max) {
        int best = -1;
        float best_d = 0.0f;
        for (int i = 0; i < l->light_count; i++) {
            if (taken[i]) continue;
            const LevelLight *li = &l->lights[i];
            const float dist = vec3_length(vec3_sub(li->pos, eye)) - li->radius;
            if (best < 0 || dist < best_d) {
                best = i;
                best_d = dist;
            }
        }
        if (best < 0) break;
        taken[best] = true;
        const LevelLight *li = &l->lights[best];
        out[count++] = (Depth3Light){ .pos = li->pos, .radius = li->radius, .color = li->color };
    }
    return count;
}
