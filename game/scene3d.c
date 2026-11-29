/* =============================================================================
 * game/scene3d.c: the one 3D pass, and the light and air of a scene (see scene3d.h)
 * ============================================================================= */
#include "game/scene3d.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"
#include "game/game_info.h"   /* fpv_gpu_shutdown: the GAME_GPU_SHUTDOWN hook */
#include "game/level_draw.h"

/* The surface detail pictures (level.h's SurfaceDetail, in order from
 * SURFACE_GRIME: detail 1, 2...), relative to the executable. Each is
 * optional: a missing one leaves its surfaces flat. assets/SOURCES.md says
 * how each was made. */
static const char *const DETAIL_FILES[SURFACE_COUNT - 1] = {
    "assets/textures/grime.png",
    "assets/textures/plating.png",
    "assets/textures/concrete.png",
    "assets/textures/rock.png",
    "assets/textures/organic.png",
};
SDL_COMPILE_TIME_ASSERT(detail_files_fit, SURFACE_COUNT - 1 <= DEPTH3_MAX_DETAILS);
SDL_COMPILE_TIME_ASSERT(detail_tiles_fit, sizeof tune.texture_tile / sizeof tune.texture_tile[0] == SURFACE_COUNT - 1);

/* The GPU side of the 3D pass: one for the whole run (see scene3d.h). */
static Depth3 g_depth;
static bool   g_depth_tried;   /* depth3_init was called (once: a GPU without what it needs stays without) */

Depth3 *scene3d_depth(Renderer *r)
{
    if (r->gpu == NULL || r->collecting) return NULL;
    if (!g_depth_tried) {
        g_depth_tried = true;
        if (depth3_init(&g_depth, r->gpu)) depth3_load_details(&g_depth, DETAIL_FILES, SURFACE_COUNT - 1);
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
    const LevelLook *k = &level->look;   /* the level's light and air (level.h) */
    s->fog = k->fog;
    s->fog_density = k->fog_density > 0.0f ? k->fog_density : tune.fog_density;
    s->sun_dir = k->sun_dir;
    s->sun = k->sun;
    s->ambient = k->ambient;
    s->sky_up = k->sky_up;
    s->planet_dir = k->planet_dir;
    s->planet_radius = k->planet_radius;
    s->planet_color = k->planet_color;
    s->sky = k->sky;   /* LevelSky and Depth3Sky share their numbers */
    s->sky_zenith = k->zenith;
    s->light_count = level_pick_lights(level, eye, s->lights, DEPTH3_MAX_LIGHTS);
    /* The sun's shadows and the air: tuned (data/tuning.cfg), the same on every level. */
    s->shadow_map_size = tune.shadow_map_size;
    s->shadow_range = tune.shadow_range;
    s->shadow_far_range = tune.shadow_far_range;
    s->shadow_depth = tune.shadow_depth;
    s->shadow_normal_bias = tune.shadow_normal_bias;
    s->shadow_slope_bias = tune.shadow_slope_bias;
    s->shadow_strength = tune.shadow_strength;
    s->cloud_speed = tune.cloud_speed;
    s->cloud_cover = tune.cloud_cover;
    s->fog_falloff = tune.fog_falloff;
    s->sun_scatter = tune.sun_scatter;
    /* The surface detail pictures: how strong, and the metres each repeats over. */
    s->detail_strength = tune.texture_detail_strength;
    s->detail_bump = tune.texture_detail_bump;
    for (int i = 0; i < SURFACE_COUNT - 1; i++) s->detail_tile[i] = tune.texture_tile[i];
}

void scene3d_draw(Renderer *r, const Level *level, const Depth3Scene *scene, Scene3Extra extra, const void *ctx)
{
    Depth3 *d = scene3d_depth(r);
    if (d == NULL || !depth3_begin(d, r)) return;
    level_draw_sky(d, scene->eye);
    level_draw(d, level);
    if (extra != NULL) extra(d, ctx);
    depth3_end(d, r, scene);
}

void fpv_gpu_shutdown(struct SDL_GPUDevice *gpu)
{
    (void)gpu;   /* the Depth3 remembers the device it was made on */
    depth3_shutdown(&g_depth);
    g_depth_tried = false;   /* a later frame (none, after shutdown) would make them again */
}
