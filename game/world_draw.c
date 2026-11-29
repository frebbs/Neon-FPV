/* =============================================================================
 * game/world_draw.c: drawing Neon FPV: the 3D scene, then the HUD
 *
 * Drawing only READS the World ('const World *'): nothing here can change
 * the game, so a frame may be drawn any number of times between two ticks.
 * 'alpha' (0..1) says how far we are between the last tick and the next.
 *
 * The 3D scene goes through the game's one depth-buffered pass
 * (game/scene3d.h, which owns its GPU objects). A collecting renderer (the
 * engine's drawing tests) has no GPU: then only the HUD draws.
 * ============================================================================= */
#include "game/world.h"

#include <stdio.h>   /* snprintf */
#include <SDL3/SDL.h>
#include "core/config.h"
#include "core/tuning.h"
#include "game/scene3d.h"
#include "render/font.h"
#include "ui/hud.h"   /* hud_size: bigger with Settings > Accessibility > HUD SIZE */

static const Color HUD_COLOR      = { 0.85f, 0.92f, 1.00f, 0.90f };
static const Color HUD_DIM        = { 0.60f, 0.70f, 0.80f, 0.70f };

static void draw_scene(const World *w, Renderer *r, float alpha)
{
    Depth3Scene scene;
    scene3d_fill(&scene, &w->level, world_eye(w, alpha), world_yaw(w, alpha), world_pitch(w, alpha), w->time);
    scene3d_draw(r, &w->level, &scene);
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
    const Player *pl = &w->player;
    font_draw_text(r, pl->noclip ? "NOCLIP" : "STAGE 3: MOVEMENT", vec2(m, y), size, FONT_ALIGN_LEFT, HUD_COLOR);
    const Vec3 p = pl->pos;
    /* The horizontal speed is what strafe-jumping raises: worth seeing while trying it. */
    snprintf(text, sizeof text, "SPEED %.1f   X %.1f  Y %.1f  Z %.1f%s", (double)pmove_ground_speed(pl), (double)p.x,
             (double)p.y, (double)p.z, pl->in_lava ? "   LAVA" : "");
    font_draw_text(r, text, vec2(m, y + size * 1.7f), size * 0.8f, FONT_ALIGN_LEFT, HUD_DIM);
    const Depth3 *d = scene3d_depth(r);
    if (d != NULL && d->dropped > 0) {
        snprintf(text, sizeof text, "3D DROPPED %u", (unsigned)d->dropped);
        font_draw_text(r, text, vec2(m, y + size * 3.2f), size * 0.8f, FONT_ALIGN_LEFT, (Color){ 1, 0.3f, 0.2f, 1 });
    }
    font_draw_text(r, "MOUSE LOOK   WASD MOVE   SPACE JUMP   CTRL CROUCH   ESC MENU",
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
