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
#include "game/actor_draw.h"
#include "game/objective_draw.h"
#include "game/door_draw.h"
#include "game/effects_draw.h"
#include "game/flora.h"
#include "game/arms_draw.h"   /* hud_weapons_draw */
#include "render/font.h"
#include "ui/hud.h"   /* hud_size: bigger with Settings > Accessibility > HUD SIZE */

static const Color HUD_COLOR      = { 0.85f, 0.92f, 1.00f, 0.90f };
static const Color HUD_DIM        = { 0.60f, 0.70f, 0.80f, 0.70f };
static const Color HUD_LOW        = { 1.00f, 0.30f, 0.22f, 0.95f };
static const Color HUD_BAR_BACK   = { 0.05f, 0.07f, 0.09f, 0.55f };
/* The armour's colour on the HUD, by its type (green, yellow, red), as the pickups are. */
static const Color ARMOUR_HUD[ARMOUR_TYPE_COUNT] = {
    { 0.30f, 0.90f, 0.40f, 0.95f }, { 1.00f, 0.80f, 0.20f, 0.95f }, { 1.00f, 0.30f, 0.25f, 0.95f },
};

/* What draw_extra needs: the World and how far between ticks. */
typedef struct ExtraCtx {
    const World *w;
    float        alpha;
} ExtraCtx;

/* Called by scene3d_draw after the level, in the same pass. */
static void draw_extra(Depth3 *d, const void *ctx)
{
    const ExtraCtx *x = ctx;   /* the void pointer back to what draw_scene gave */
    flora_draw(d, &x->w->level, world_eye(x->w, x->alpha), world_yaw(x->w, x->alpha), world_pitch(x->w, x->alpha), x->w->time);
    actors_draw(d, x->w, x->alpha);
    objective_draw(d, x->w, x->alpha);   /* terminals, the locked exit's field, the beacon */
    doors_draw(d, x->w, x->alpha);       /* the doors and the keycards (game/door_draw.h) */
    effects_draw(d, x->w, x->alpha);
    depth3_end_casters(d);   /* the gun in hand casts no shadow on the world */
    if (!x->w->dead) viewmodel_draw(d, x->w, x->alpha);
}

static void draw_scene(const World *w, Renderer *r, float alpha)
{
    Depth3Scene scene;
    scene3d_fill(&scene, &w->level, world_eye(w, alpha), world_yaw(w, alpha), world_pitch(w, alpha), w->time);
    actors_add_lights(&scene, w);
    objective_add_lights(&scene, w);
    doors_add_lights(&scene, w);
    effects_add_lights(&scene, w);
    const ExtraCtx ctx = { w, alpha };
    scene3d_draw(r, &w->level, &scene, draw_extra, &ctx);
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

/* A label and its number, and a bar under them filled to value / full. */
static void draw_meter(Renderer *r, const char *label, int value, int full, Vec2 at, float size, Color c)
{
    char text[32];
    snprintf(text, sizeof text, "%s %d", label, value);
    font_draw_text(r, text, at, size, FONT_ALIGN_LEFT, c);
    const float w = size * 9.0f, h = size * 0.28f, y = at.y + size * 1.45f;
    const float share = full > 0 ? SDL_clamp((float)value / (float)full, 0.0f, 1.0f) : 0.0f;
    renderer_rect(r, vec2(at.x + w * 0.5f, y), w, h, HUD_BAR_BACK);
    if (share > 0.0f) renderer_rect(r, vec2(at.x + w * share * 0.5f, y), w * share, h, c);
}

/* Health and armour at the lower left; "YOU DIED" in the middle while down. */
static void draw_vitals(const World *w, Renderer *r, float size)
{
    const float m = tune.hud_margin;
    const Vitals *v = &w->vitals;
    const float y = (float)GAME_HEIGHT - m - size * 5.6f;
    const Color health_c = v->health <= 25 ? HUD_LOW : HUD_COLOR;
    draw_meter(r, "HEALTH", SDL_max(v->health, 0), tune.health_max, vec2(m, y), size, health_c);
    if (v->armour > 0 && v->armour_type > ARMOUR_NONE && v->armour_type < ARMOUR_TYPE_COUNT) {
        draw_meter(r, "ARMOUR", v->armour, tune.armour_amount[ARMOUR_RED], vec2(m + size * 11.0f, y), size,
                   ARMOUR_HUD[v->armour_type]);
    }
    if (w->dead) {
        font_draw_text(r, "YOU DIED", vec2((float)GAME_WIDTH * 0.5f, (float)GAME_HEIGHT * 0.42f), size * 2.6f,
                       FONT_ALIGN_CENTER, HUD_LOW);
    }
}

/* The flashes over the whole view: red at the edges after damage, a soft
 * gold after a pickup. */
static void draw_flashes(const World *w, Renderer *r)
{
    const Vec2 full = vec2((float)GAME_WIDTH, (float)GAME_HEIGHT);
    const float pick = SDL_clamp(w->vitals.pickup_flash, 0.0f, 1.0f);
    if (pick > 0.0f) renderer_rect(r, vec2(full.x * 0.5f, full.y * 0.5f), full.x, full.y, (Color){ 1.0f, 0.85f, 0.45f, 0.16f * pick });
    const float hurt = SDL_clamp(w->vitals.hurt_flash, 0.0f, 1.0f) * tune.hurt_vignette;
    if (hurt <= 0.0f) return;
    const Color red = { 0.85f, 0.04f, 0.02f, hurt }, none = { 0.85f, 0.04f, 0.02f, 0.0f };
    const float band = 300.0f;   /* how far in from each edge the red reaches, units */
    renderer_rect(r, vec2(full.x * 0.5f, full.y * 0.5f), full.x, full.y, (Color){ 0.85f, 0.04f, 0.02f, hurt * 0.25f });
    /* Corners in the order top-left, top-right, bottom-right, bottom-left. */
    renderer_rect_gradient(r, vec2(0, 0), vec2(band, full.y), (const Color[4]){ red, none, none, red });
    renderer_rect_gradient(r, vec2(full.x - band, 0), full, (const Color[4]){ none, red, red, none });
    renderer_rect_gradient(r, vec2(0, 0), vec2(full.x, band), (const Color[4]){ red, red, none, none });
    renderer_rect_gradient(r, vec2(0, full.y - band), full, (const Color[4]){ none, none, red, red });
}

/* The campaign: the monsters left at the upper right; the level's number
 * and name in the middle at its start (after "LEVEL COMPLETE" when one was
 * just finished); "CAMPAIGN COMPLETE" once the last exit is reached. */
static void draw_campaign(const World *w, Renderer *r, float size)
{
    const Campaign *c = &w->campaign;
    const float m = tune.hud_margin, cx = (float)GAME_WIDTH * 0.5f;
    char text[64];
    if (c->level_monsters > 0) {
        const int left = world_monsters_alive(w);
        if (left > 0) {
            snprintf(text, sizeof text, "MONSTERS %d / %d", left, c->level_monsters);
        } else {
            snprintf(text, sizeof text, "ALL CLEAR: FIND THE EXIT");
        }
        font_draw_text(r, text, vec2((float)GAME_WIDTH - m, tune.hud_text_y + size * 1.7f), size * 0.8f,
                       FONT_ALIGN_RIGHT, left > 0 ? HUD_COLOR : ARMOUR_HUD[ARMOUR_GREEN]);
    }
    if (c->won) {
        font_draw_text(r, "CAMPAIGN COMPLETE", vec2(cx, (float)GAME_HEIGHT * 0.30f), size * 2.6f, FONT_ALIGN_CENTER,
                       ARMOUR_HUD[ARMOUR_YELLOW]);
        return;
    }
    if (c->level_time >= tune.level_banner_time) return;
    /* Fades out over the banner's last second. */
    const float fade = SDL_clamp(tune.level_banner_time - c->level_time, 0.0f, 1.0f);
    Color col = HUD_COLOR;
    col.a *= fade;
    if (c->level > 0 && c->level_time < tune.level_banner_time * 0.5f) {
        Color done = ARMOUR_HUD[ARMOUR_GREEN];
        done.a *= fade;
        font_draw_text(r, "LEVEL COMPLETE", vec2(cx, (float)GAME_HEIGHT * 0.24f), size * 2.2f, FONT_ALIGN_CENTER, done);
    }
    snprintf(text, sizeof text, "LEVEL %d", c->level + 1);
    font_draw_text(r, text, vec2(cx, (float)GAME_HEIGHT * 0.32f), size * 1.4f, FONT_ALIGN_CENTER, col);
    font_draw_text(r, campaign_level_name(c->level), vec2(cx, (float)GAME_HEIGHT * 0.32f + size * 2.2f), size * 2.4f,
                   FONT_ALIGN_CENTER, col);
}

static void draw_hud(const World *w, Renderer *r)
{
    const float m = tune.hud_margin, y = tune.hud_text_y;
    const float size = hud_size(r, tune.hud_text_size, tune.hud_large_scale) * 0.8f;
    char text[96];   /* snprintf never writes past 'sizeof text' bytes */
    const Player *pl = &w->player;
    const Campaign *c = &w->campaign;
    snprintf(text, sizeof text, "LEVEL %d  %s", c->level + 1, campaign_level_name(c->level));
    font_draw_text(r, pl->noclip ? "NOCLIP" : text, vec2(m, y), size, FONT_ALIGN_LEFT, HUD_COLOR);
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
    font_draw_text(r, "MOUSE LOOK   WASD MOVE   CLICK FIRE   1 2 3 WHEEL WEAPON   E USE   SPACE JUMP   CTRL CROUCH   ESC MENU",
                   vec2((float)GAME_WIDTH * 0.5f, (float)GAME_HEIGHT - m - size), size * 0.7f, FONT_ALIGN_CENTER, HUD_DIM);
    draw_vitals(w, r, size);
    hud_weapons_draw(w, r, size);
    draw_campaign(w, r, size);
    objective_hud_draw(w, r, size);   /* the objective's count, prompt, messages, briefing, ending */
    doors_hud_draw(w, r, size);       /* the keys held, "YOU NEED THE BLUE KEY" */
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
    draw_flashes(w, r);
    if (!w->dead) draw_crosshair(r);
    draw_hud(w, r);
}
