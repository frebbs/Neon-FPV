/* =============================================================================
 * game/world_draw.c: drawing Neon FPV: the 3D scene, then the HUD
 *
 * Drawing only READS the World ('const World *'): nothing here can change
 * the game, so a frame may be drawn any number of times between two ticks.
 * 'alpha' (0..1) says how far we are between the last tick and the next.
 *
 * The 3D scene goes through the game's depth-buffered pass (game/depth3d/):
 * it needs GPU objects, made the first time a real frame is drawn and kept
 * for the whole run; the engine's shutdown hands them back through
 * GAME_GPU_SHUTDOWN (fpv_gpu_shutdown, below) before it destroys the device.
 * A collecting renderer (the engine's drawing tests) has no GPU: then only
 * the HUD draws.
 * ============================================================================= */
#include "game/world.h"

#include <stdio.h>   /* snprintf */
#include <SDL3/SDL.h>
#include "core/config.h"
#include "core/tuning.h"
#include "game/depth3d/depth3d.h"
#include "game/game_info.h"   /* fpv_gpu_shutdown: the GAME_GPU_SHUTDOWN hook */
#include "game/level_draw.h"
#include "render/font.h"
#include "ui/hud.h"   /* hud_size: bigger with Settings > Accessibility > HUD SIZE */

/* The scene's light and air: art direction, so it stays in code. */
static const Color FOG_COLOR      = { 0.012f, 0.015f, 0.024f, 1 };
static const Color AMBIENT        = { 0.050f, 0.055f, 0.070f, 1 };
static const Color SKY_UP         = { 0.030f, 0.035f, 0.050f, 1 };
static const Color SUN            = { 0.120f, 0.110f, 0.100f, 1 };
static const Color PLANET         = { 0.380f, 0.520f, 0.700f, 1 };

static const Color HUD_COLOR      = { 0.85f, 0.92f, 1.00f, 0.90f };
static const Color HUD_DIM        = { 0.60f, 0.70f, 0.80f, 0.70f };

/* The GPU side of the 3D pass: one for the whole run (see the top). */
static Depth3 g_depth;
static bool   g_depth_tried;   /* depth3_init was called (once: a GPU without what it needs stays without) */

static void fill_scene(const World *w, float alpha, Depth3Scene *s)
{
    SDL_memset(s, 0, sizeof *s);
    s->eye = world_eye(w, alpha);
    s->yaw = world_yaw(w, alpha);
    s->pitch = world_pitch(w, alpha);
    s->fov_x = tune.fov_degrees * SDL_PI_F / 180.0f;
    s->near = tune.eye_near;
    s->time = w->time;
    s->fog = FOG_COLOR;
    s->fog_density = tune.fog_density;
    s->sun_dir = vec3(-0.75f, 0.45f, -0.10f);   /* from the west, lighting the planet from its side */
    s->sun = SUN;
    s->ambient = AMBIENT;
    s->sky_up = SKY_UP;
    s->planet_dir = vec3(0.30f, 0.16f, 1.0f);
    s->planet_radius = 0.30f;
    s->planet_color = PLANET;
    s->light_count = level_pick_lights(&w->level, s->eye, s->lights, DEPTH3_MAX_LIGHTS);
}

static void draw_scene(const World *w, Renderer *r, float alpha)
{
    if (!g_depth_tried && r->gpu != NULL && !r->collecting) {
        g_depth_tried = true;
        depth3_init(&g_depth, r->gpu);
    }
    if (!depth3_begin(&g_depth, r)) return;
    Depth3Scene scene;
    fill_scene(w, alpha, &scene);
    level_draw_sky(&g_depth, scene.eye);
    level_draw(&g_depth, &w->level);
    depth3_end(&g_depth, r, &scene);
}

/* A thin cross in the middle of the screen, with a gap at its centre. */
static void draw_crosshair(Renderer *r)
{
    const Vec2 c = vec2((float)GAME_WIDTH * 0.5f, (float)GAME_HEIGHT * 0.5f);
    const float gap = tune.crosshair_gap, len = tune.crosshair_length, wid = tune.crosshair_width;
    renderer_line(r, vec2(c.x - gap - len, c.y), vec2(c.x - gap, c.y), wid, HUD_COLOR);
    renderer_line(r, vec2(c.x + gap, c.y), vec2(c.x + gap + len, c.y), wid, HUD_COLOR);
    renderer_line(r, vec2(c.x, c.y - gap - len), vec2(c.x, c.y - gap), wid, HUD_COLOR);
    renderer_line(r, vec2(c.x, c.y + gap), vec2(c.x, c.y + gap + len), wid, HUD_COLOR);
}

static void draw_hud(const World *w, Renderer *r)
{
    const float m = tune.hud_margin, y = tune.hud_text_y;
    const float size = hud_size(r, tune.hud_text_size, tune.hud_large_scale) * 0.8f;
    char text[96];   /* snprintf never writes past 'sizeof text' bytes */
    font_draw_text(r, "STAGE 1: FREE FLIGHT", vec2(m, y), size, FONT_ALIGN_LEFT, HUD_COLOR);
    const Vec3 p = w->player.pos;
    snprintf(text, sizeof text, "X %.1f  Y %.1f  Z %.1f", (double)p.x, (double)p.y, (double)p.z);
    font_draw_text(r, text, vec2(m, y + size * 1.7f), size * 0.8f, FONT_ALIGN_LEFT, HUD_DIM);
    if (g_depth.dropped > 0) {
        snprintf(text, sizeof text, "3D DROPPED %u", (unsigned)g_depth.dropped);
        font_draw_text(r, text, vec2(m, y + size * 3.2f), size * 0.8f, FONT_ALIGN_LEFT, (Color){ 1, 0.3f, 0.2f, 1 });
    }
    font_draw_text(r, "MOUSE LOOK   WASD MOVE   SPACE UP   CTRL DOWN   ESC MENU",
                   vec2((float)GAME_WIDTH * 0.5f, (float)GAME_HEIGHT - m - size), size * 0.7f, FONT_ALIGN_CENTER, HUD_DIM);
    if (w->cheated && !w->demo) {
        font_draw_text(r, "DEV", vec2((float)GAME_WIDTH - m, y), size * 0.7f, FONT_ALIGN_RIGHT, (Color){ 1.0f, 0.55f, 0.1f, 1.0f });
    }
}

void world_draw(const World *w, Renderer *r, const Art *art, Uint64 ui_tick, float alpha)
{
    (void)art;
    (void)ui_tick;
    renderer_set_offset(r, shake_offset(&w->shake, tune.shake_max, w->shake_strength, w->time));
    draw_scene(w, r, alpha);
    renderer_set_offset(r, vec2(0.0f, 0.0f));   /* the HUD never shakes */
    draw_crosshair(r);
    draw_hud(w, r);
}

void fpv_gpu_shutdown(struct SDL_GPUDevice *gpu)
{
    (void)gpu;   /* the Depth3 remembers the device it was made on */
    depth3_shutdown(&g_depth);
    g_depth_tried = false;   /* a later frame (none, after shutdown) would make them again */
}
