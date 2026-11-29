/* =============================================================================
 * game/hud_weapons.c: the weapons' part of the HUD (see arms_draw.h)
 *
 * At the lower right: the ammo of the weapon in hand, large (red when it
 * runs low, a blinking NO AMMO at none), the weapon's name over it, and
 * under them a row of the three weapons by their keys (1 2 3): the one in
 * hand bright, the others held dim, those not yet found only a dash.
 * Drawing only: it READS the World through a const pointer.
 * ============================================================================= */
#include "game/arms_draw.h"

#include <stdio.h>   /* snprintf */
#include <SDL3/SDL.h>
#include "core/config.h"
#include "core/tuning.h"
#include "render/font.h"

static const Color TEXT  = { 0.85f, 0.92f, 1.00f, 0.90f };
static const Color DIM   = { 0.60f, 0.70f, 0.80f, 0.55f };
static const Color LOW   = { 1.00f, 0.30f, 0.22f, 0.95f };
/* Each weapon's colour on the HUD, as its glow in the world. */
static const Color TINT[WEAPON_COUNT] = {
    { 0.35f, 0.90f, 1.00f, 0.95f }, { 1.00f, 0.60f, 0.25f, 0.95f }, { 0.70f, 0.55f, 1.00f, 0.95f },
};
static const char *const SHORT[WEAPON_COUNT] = { "SHOTGUN", "ROCKETS", "PLASMA" };

void hud_weapons_draw(const World *w, Renderer *r, float size)
{
    if (w->dead) return;
    const Arsenal *a = &w->arms;
    const float m = tune.hud_margin, right = (float)GAME_WIDTH - m;
    const float y = (float)GAME_HEIGHT - m - size * 5.6f;
    char text[48];   /* snprintf never writes past 'sizeof text' bytes */
    const WeaponId id = a->wanted;
    const int ammo = a->ammo[id];
    const bool low = ammo * 5 <= tune.ammo_max[id];   /* a fifth or less */
    font_draw_text(r, weapon_name(id), vec2(right, y), size * 0.8f, FONT_ALIGN_RIGHT, TINT[id]);
    if (ammo > 0 || w->demo) {
        snprintf(text, sizeof text, "%d", ammo);
        font_draw_text(r, w->demo ? "INF" : text, vec2(right, y + size * 1.2f), size * 2.0f, FONT_ALIGN_RIGHT,
                       low && !w->demo ? LOW : TEXT);
    } else if ((int)(w->time * 3.0f) % 2 == 0) {
        font_draw_text(r, "NO AMMO", vec2(right, y + size * 1.4f), size * 1.2f, FONT_ALIGN_RIGHT, LOW);
    }
    /* The row of three, from the right: 3 PLASMA 60, 2 ROCKETS 8, 1 SHOTGUN 25. */
    float x = right;
    const float row = y - size * 1.4f;
    for (int i = WEAPON_COUNT - 1; i >= 0; i--) {
        if (a->owned[i]) {
            snprintf(text, sizeof text, "%d %s %d", i + 1, SHORT[i], a->ammo[i]);
        } else {
            snprintf(text, sizeof text, "%d -", i + 1);
        }
        const Color c = (WeaponId)i == id ? TINT[i] : DIM;
        font_draw_text(r, text, vec2(x, row), size * 0.62f, FONT_ALIGN_RIGHT, c);
        x -= font_text_width(text, size * 0.62f) + size * 1.2f;
    }
}
