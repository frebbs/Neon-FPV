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
    SDL_GPUDevice *gpu = renderer_gpu(r);   /* NULL for a collecting renderer (the drawing tests) */
    if (gpu == NULL) return NULL;
    if (!g_depth_tried) {
        g_depth_tried = true;
        if (depth3_init(&g_depth, gpu)) depth3_load_details(&g_depth, DETAIL_FILES, SURFACE_COUNT - 1);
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

void scene3d_look(Depth3Look *k)
{
    depth3_look_default(k);   /* anything not named here: the engine's */
    /* The patterns: wall panels 2 x 1 m with ribs every half metre across and
     * 4 m up, floor plates of 1 m with a grating of 1/8 m, hull plates 3 x
     * 1.5 m with an orange band a metre up, hazard stripes, glass frames. */
    k->panel_width = 2.0f;
    k->panel_height = 1.0f;
    k->rib_width = 0.5f;
    k->rib_height = 4.0f;
    k->plate_size = 1.0f;
    k->grating_size = 0.125f;
    k->hull_width = 3.0f;
    k->hull_height = 1.5f;
    k->hull_band_low = 0.85f;
    k->hull_band_high = 1.2f;
    k->hull_band = (Color){ 0.85f, 0.38f, 0.10f, 1.0f };
    k->stripe_repeat = 1.25f;
    k->stripe_dark = (Color){ 0.06f, 0.06f, 0.07f, 1.0f };
    k->glass_frame = 1.0f;
    /* The sky: deep blue-black space, a faint violet band, a ringed planet;
     * clouds 600 m up drifting east-north-east. */
    k->space = (Color){ 0.004f, 0.006f, 0.014f, 1.0f };
    k->nebula = (Color){ 0.05f, 0.02f, 0.08f, 1.0f };
    k->ring_axis = vec3(0.28f, 1.0f, -0.22f);
    k->ring_inner = 1.35f;
    k->ring_outer = 2.35f;
    k->ring_gap = 1.85f;
    k->cloud_height = 600.0f;
    k->wind_x = 1.0f;
    k->wind_z = 0.35f;
    /* The soft veils (smoke, dust, fire): tuned (data/tuning.cfg). */
    k->veil_soft_edge = tune.veil_soft_edge;
    k->veil_near_fade = tune.veil_near_fade;
    k->veil_near = tune.eye_near;
}

void scene3d_draw(Renderer *r, const Level *level, const Depth3Scene *scene, Scene3Extra extra, const void *ctx)
{
    Depth3 *d = scene3d_depth(r);
    if (d == NULL) return;
    Depth3Look look;
    scene3d_look(&look);   /* every frame: the tuned veils may change (F7 in a Debug build) */
    depth3_set_look(d, &look);
    if (!depth3_begin(d, r)) return;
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
