/* =============================================================================
 * game/viewmodel_arms.c: the rocket launcher and the plasma rifle held in
 * view (see arms_draw.h; the shotgun and the frame they are all built in:
 * game/viewmodel.c)
 *
 * Both are original designs, modelled at about their natural size in the
 * gun's frame (x right, y up, z ahead along the barrel; render3d/shape3d.h), the
 * muzzle about 0.2 m ahead of the frame's origin, as the shotgun's:
 *
 * THE ROCKET LAUNCHER: a fat tube in olive hull paint over the right
 * forearm, a flared muzzle with the next rocket's hot tip glowing in the
 * bore, a vented breech, a boxy sight on its left, a fore-grip and the
 * player's gloved hands.
 *
 * THE PLASMA RIFLE: a slim white ceramic body, an open frame of three
 * rails ahead of it round a column of glowing coils (blue-violet, pulsing
 * with 'time'), an emitter at the muzzle, a glowing cell in its stock.
 *
 * Colours and shapes are art direction and live here.
 * ============================================================================= */
#include "game/arms_draw.h"

#include <SDL3/SDL.h>

static const Color TUBE      = { 0.30f, 0.34f, 0.24f, 1 };
static const Color TUBE_DARK = { 0.12f, 0.13f, 0.11f, 1 };
static const Color STEEL     = { 0.40f, 0.42f, 0.46f, 1 };
static const Color HOT       = { 1.00f, 0.55f, 0.15f, 1 };
static const Color CERAMIC   = { 0.80f, 0.82f, 0.86f, 1 };
static const Color DARK      = { 0.10f, 0.10f, 0.13f, 1 };
static const Color PLASMA    = { 0.42f, 0.22f, 1.00f, 1 };
static const Color GLOVE     = { 0.12f, 0.11f, 0.10f, 1 };
static const Color SLEEVE    = { 0.20f, 0.24f, 0.22f, 1 };

static const Color FLASH_COLOR[WEAPON_COUNT] = {
    { 1.00f, 0.72f, 0.35f, 1 },   /* the shotgun: orange */
    { 1.00f, 0.60f, 0.22f, 1 },   /* the rocket: a deeper flame */
    { 0.50f, 0.42f, 1.00f, 1 },   /* the plasma: blue-violet */
};

static const Vec3 MUZZLE[WEAPON_COUNT] = {
    { 0.0f, 0.01f, 0.205f },   /* the shotgun's (viewmodel.c's barrels) */
    { 0.0f, 0.02f, 0.235f },
    { 0.0f, 0.012f, 0.225f },
};

Vec3 viewmodel_arm_muzzle(WeaponId id)
{
    return (id >= 0 && id < WEAPON_COUNT) ? MUZZLE[id] : MUZZLE[0];
}

Color viewmodel_arm_flash_color(WeaponId id)
{
    return (id >= 0 && id < WEAPON_COUNT) ? FLASH_COLOR[id] : FLASH_COLOR[0];
}

/* A gloved hand round a grip at 'at' and its sleeved forearm going back and
 * down; 'turn' leans the arm in (the left arm reaches across). */
static void hand(Depth3 *d, const Frame3 *g, Vec3 at, float turn)
{
    const Paint glove = { GLOVE, 0.02f }, sleeve = { SLEEVE, 0.02f };
    shape_box_in(d, g, at, vec3(0.026f, 0.022f, 0.03f), glove);
    const Frame3 arm = frame3_turn(frame3_move(*g, vec3_add(at, vec3(0, -0.02f, -0.01f))), 0.9f, 0.0f, turn);
    shape_box_in(d, &arm, vec3(0, -0.1f, 0), vec3(0.033f, 0.1f, 0.033f), sleeve);
}

static void draw_launcher(Depth3 *d, const Frame3 *g)
{
    const Paint tube = { TUBE, 0.03f }, dark = { TUBE_DARK, 0 }, steel = { STEEL, 0.05f };
    const float y = 0.012f;
    shape_prism_in(d, g, vec3(0, y, 0.09f), 0.024f, 0.12f, 10, tube);              /* the tube */
    shape_prism_in(d, g, vec3(0, y, 0.215f), 0.03f, 0.016f, 10, steel);            /* the flared muzzle */
    shape_prism_in(d, g, vec3(0, y, 0.232f), 0.02f, 0.002f, 10, (Paint){ DARK, 0 });    /* the bore */
    shape_spike_in(d, g, vec3(0, y, 0.21f), 0.012f, 0.024f, (Paint){ HOT, 2.5f }); /* the next rocket's tip */
    shape_prism_in(d, g, vec3(0, y, -0.035f), 0.028f, 0.012f, 10, steel);          /* the breech */
    for (int i = 0; i < 3; i++) {   /* glowing vents along the top */
        shape_box_in(d, g, vec3(0, y + 0.025f, 0.0f + 0.03f * (float)i), vec3(0.01f, 0.002f, 0.007f), (Paint){ HOT, 1.6f });
    }
    shape_box_in(d, g, vec3(0, y - 0.026f, 0.08f), vec3(0.009f, 0.005f, 0.1f), dark);    /* the rail below */
    shape_box_in(d, g, vec3(-0.032f, y + 0.014f, 0.05f), vec3(0.008f, 0.011f, 0.025f), dark);   /* the sight */
    shape_box_in(d, g, vec3(-0.0405f, y + 0.014f, 0.05f), vec3(0.0015f, 0.006f, 0.016f), (Paint){ { 1, 0.2f, 0.1f, 1 }, 2.5f });
    const Frame3 grip = frame3_turn(frame3_move(*g, vec3(0, y - 0.035f, -0.01f)), 0.35f, 0, 0);
    shape_box_in(d, &grip, vec3(0, -0.03f, 0), vec3(0.013f, 0.04f, 0.017f), dark);
    hand(d, &grip, vec3(0, -0.03f, 0.004f), -0.2f);
    hand(d, g, vec3(0, y - 0.04f, 0.12f), 0.75f);
}

static void draw_plasma(Depth3 *d, const Frame3 *g, float time)
{
    const Paint body = { CERAMIC, 0.04f }, dark = { DARK, 0 };
    const float pulse = 0.75f + 0.25f * SDL_sinf(time * 9.0f);
    shape_taper_in(d, g, vec3(0, 0.0f, -0.03f), 0.026f, 0.026f, 0.06f, 0.02f, 0.05f, body);   /* the receiver */
    shape_box_in(d, g, vec3(0, 0.03f, -0.04f), vec3(0.02f, 0.006f, 0.04f), dark);              /* the top strip */
    for (int s = 0; s < 3; s++) {   /* three rails round the coils */
        const float a = (float)s * 2.0f * SDL_PI_F / 3.0f + SDL_PI_F * 0.5f;
        shape_box_in(d, g, vec3(SDL_cosf(a) * 0.022f, 0.012f + SDL_sinf(a) * 0.022f, 0.12f), vec3(0.004f, 0.004f, 0.09f), body);
    }
    for (int i = 0; i < 5; i++) {   /* the coils, each pulsing a little after the one behind it */
        const float k = 0.75f + 0.25f * SDL_sinf(time * 9.0f - (float)i * 0.9f);
        shape_prism_in(d, g, vec3(0, 0.012f, 0.05f + 0.032f * (float)i), 0.014f, 0.005f, 8, (Paint){ PLASMA, 1.6f * k });
    }
    shape_prism_in(d, g, vec3(0, 0.012f, 0.12f), 0.006f, 0.09f, 6, (Paint){ color_mix(PLASMA, (Color){ 1, 1, 1, 1 }, 0.25f), 1.8f * pulse });
    shape_prism_in(d, g, vec3(0, 0.012f, 0.215f), 0.02f, 0.008f, 8, (Paint){ CERAMIC, 0.3f });   /* the emitter */
    shape_prism_in(d, g, vec3(0.03f, -0.005f, -0.04f), 0.008f, 0.026f, 6, (Paint){ PLASMA, 1.4f * pulse });   /* the cell */
    const Frame3 grip = frame3_turn(frame3_move(*g, vec3(0, -0.03f, -0.05f)), 0.4f, 0, 0);
    shape_box_in(d, &grip, vec3(0, -0.035f, 0), vec3(0.014f, 0.042f, 0.019f), dark);
    hand(d, &grip, vec3(0, -0.03f, 0.004f), -0.2f);
    hand(d, g, vec3(0, -0.02f, 0.06f), 0.75f);
}

void viewmodel_arm_draw(Depth3 *d, const Frame3 *g, WeaponId id, float time)
{
    if (id == WEAPON_ROCKETS) draw_launcher(d, g);
    if (id == WEAPON_PLASMA) draw_plasma(d, g, time);
}
