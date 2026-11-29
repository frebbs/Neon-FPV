/* =============================================================================
 * game/scene3d.c: the one 3D pass, and the light and air of a scene (see scene3d.h)
 * ============================================================================= */
#include "game/scene3d.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"
#include "game/game_info.h"   /* fpv_gpu_shutdown: the GAME_GPU_SHUTDOWN hook */
#include "game/level_draw.h"

/* The scene's light and air: art direction, so it stays in code. */
static const Color FOG_COLOR = { 0.012f, 0.015f, 0.024f, 1 };
static const Color AMBIENT   = { 0.050f, 0.055f, 0.070f, 1 };
static const Color SKY_UP    = { 0.030f, 0.035f, 0.050f, 1 };
static const Color SUN       = { 0.120f, 0.110f, 0.100f, 1 };
static const Color PLANET    = { 0.380f, 0.520f, 0.700f, 1 };

/* The GPU side of the 3D pass: one for the whole run (see scene3d.h). */
static Depth3 g_depth;
static bool   g_depth_tried;   /* depth3_init was called (once: a GPU without what it needs stays without) */

Depth3 *scene3d_depth(Renderer *r)
{
    if (r->gpu == NULL || r->collecting) return NULL;
    if (!g_depth_tried) {
        g_depth_tried = true;
        depth3_init(&g_depth, r->gpu);
    }
    return &g_depth;
}

void scene3d_fill(Depth3Scene *s, const Level *level, Vec3 eye, float yaw, float pitch, float time)
{
    SDL_memset(s, 0, sizeof *s);   /* sizeof *s: the size of the struct s points to, not of the pointer */
    s->eye = eye;
    s->yaw = yaw;
    s->pitch = pitch;
    s->fov_x = tune.fov_degrees * SDL_PI_F / 180.0f;
    s->near = tune.eye_near;
    s->time = time;
    s->fog = FOG_COLOR;
    s->fog_density = tune.fog_density;
    s->sun_dir = vec3(-0.75f, 0.45f, -0.10f);   /* from the west, lighting the planet from its side */
    s->sun = SUN;
    s->ambient = AMBIENT;
    s->sky_up = SKY_UP;
    s->planet_dir = vec3(0.30f, 0.16f, 1.0f);
    s->planet_radius = 0.30f;
    s->planet_color = PLANET;
    s->light_count = level_pick_lights(level, eye, s->lights, DEPTH3_MAX_LIGHTS);
}

void scene3d_draw(Renderer *r, const Level *level, const Depth3Scene *scene)
{
    Depth3 *d = scene3d_depth(r);
    if (d == NULL || !depth3_begin(d, r)) return;
    level_draw_sky(d, scene->eye);
    level_draw(d, level);
    depth3_end(d, r, scene);
}

void fpv_gpu_shutdown(struct SDL_GPUDevice *gpu)
{
    (void)gpu;   /* the Depth3 remembers the device it was made on */
    depth3_shutdown(&g_depth);
    g_depth_tried = false;   /* a later frame (none, after shutdown) would make them again */
}
