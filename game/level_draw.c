/* =============================================================================
 * game/level_draw.c: a level into the 3D pass (see level_draw.h)
 * ============================================================================= */
#include "game/level_draw.h"

#include <SDL3/SDL.h>

void level_draw(Depth3 *d, const Level *l)
{
    Vec3 face[BRUSH3_MAX_FACE_POINTS];   /* one face at a time: on the stack, reused */
    for (int i = 0; i < l->brush_count; i++) {
        const Brush3 *b = &l->brushes[i];
        const MaterialDef *m = material_def(b->material);
        if (m->invisible) continue;
        for (int p = 0; p < b->plane_count; p++) {
            const int n = brush3_face(b, p, face);
            if (n >= 3) depth3_polygon(d, face, n, b->planes[p].normal, m->albedo, m->emissive, (Depth3Pattern)m->pattern);
        }
    }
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
