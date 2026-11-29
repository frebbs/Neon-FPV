/* =============================================================================
 * game/backdrop.c: the hangar behind the title, dust in the air (see backdrop.h)
 *
 * The title screens show the game's own world: the test hangar, drawn live
 * through the 3D pass (game/scene3d.h) by a camera that glides down the hall
 * towards the great window and back, turning slowly, then darkened so the
 * menus read over it. Its Level is built once, the first time it is drawn,
 * into a static (no malloc: it lives for the whole run, like the 3D pass).
 *
 * Over it, and behind every other menu, the engine's drifting lights
 * (render/backdrop_lights.h), pure functions of the clock, in the hangar's
 * colours: steel-blue and white dust, orange embers from the lava, a few
 * red warning sparks. The numbers come from the tuning file (tune.backdrop_*,
 * firefly_*, spore_*, title_*), read every frame so a Debug build's F7
 * retunes them.
 * ============================================================================= */

#include "game/backdrop.h"

#include <SDL3/SDL.h>
#include "core/config.h"
#include "core/tuning.h"
#include "game/level.h"
#include "game/scene3d.h"
#include "render/backdrop_lights.h"

/* The dust's colours: art direction, so they stay in code. */
static const Color DUST_STEEL  = { 0.55f, 0.70f, 1.00f, 1.0f };
static const Color DUST_WHITE  = { 0.90f, 0.95f, 1.00f, 1.0f };
static const Color EMBER       = { 1.00f, 0.50f, 0.12f, 1.0f };
static const Color WARNING_RED = { 1.00f, 0.16f, 0.06f, 1.0f };

/* The glide down the hangar (level_hangar.c), eye positions in metres:
 * from just past the lava pit to the middle of the hall, looking at the window. */
static const Vec3 GLIDE_FROM = { 0.0f, 3.6f, -11.0f };
static const Vec3 GLIDE_TO   = { -1.5f, 4.4f, 9.0f };
static const float GLIDE_PITCH = -0.06f;   /* radians: a little upwards, so the window fills the middle */

/* The style for this frame: a small struct returned BY VALUE (a copy), so
 * there is nothing to keep or free. */
static BackdropLights lights_style(void)
{
    BackdropLights s = backdrop_lights_defaults();
    s.mote_speed           = tune.backdrop_mote_speed;
    s.mote_sway            = tune.backdrop_mote_sway;
    s.mote_size            = tune.backdrop_mote_size;
    s.mote_alpha           = tune.backdrop_mote_alpha;
    s.margin               = tune.backdrop_mote_margin;
    s.firefly_size         = tune.firefly_size;
    s.firefly_alpha        = tune.firefly_alpha;
    s.firefly_wander       = tune.firefly_wander;
    s.firefly_wander_speed = tune.firefly_wander_speed;
    s.firefly_blink_rate   = tune.firefly_blink_rate;
    s.spore_fall_speed     = tune.spore_fall_speed;
    s.spore_stream_width   = tune.spore_stream_width;
    s.spore_size           = tune.spore_size;
    s.spore_alpha          = tune.spore_alpha;
    s.mote_colors[0] = DUST_STEEL;
    s.mote_colors[1] = DUST_WHITE;
    s.mote_colors[2] = EMBER;
    s.mote_color_count = 3;
    s.firefly_colors[0] = EMBER;
    s.firefly_colors[1] = WARNING_RED;
    s.firefly_color_count = 2;
    s.spore_color = DUST_STEEL;
    return s;
}

/* The hangar for the title: built the first time it is drawn, then kept. */
static Level g_title_level;
static bool  g_title_level_built;

void backdrop_draw_title(Renderer *r, const Art *art, Uint64 tick, float alpha)
{
    (void)art;
    if (!g_title_level_built) {
        level_build_hangar(&g_title_level);
        g_title_level_built = true;
    }
    const float t = backdrop_lights_time(tick, alpha);   /* seconds of menu time */
    /* There and back once a period, easing at both ends: 0 at GLIDE_FROM, 1 at GLIDE_TO. */
    const float k = 0.5f - 0.5f * SDL_cosf(t * 2.0f * SDL_PI_F / tune.title_cam_period);
    const Vec3 eye = vec3_add(GLIDE_FROM, vec3_scale(vec3_sub(GLIDE_TO, GLIDE_FROM), k));
    const float yaw = tune.title_cam_sway * SDL_sinf(t * 2.0f * SDL_PI_F / (tune.title_cam_period * 0.7f));
    Depth3Scene scene;
    scene3d_fill(&scene, &g_title_level, eye, yaw, GLIDE_PITCH, t);
    scene3d_draw(r, &g_title_level, &scene, NULL, NULL);
    /* Darkened, so the logo and the menu read over it. */
    renderer_rect(r, vec2((float)GAME_WIDTH * 0.5f, (float)GAME_HEIGHT * 0.5f), (float)GAME_WIDTH, (float)GAME_HEIGHT,
                  (Color){ 0.0f, 0.0f, 0.0f, tune.title_scene_dim });
}

void backdrop_draw(Renderer *r, const Art *art, Uint64 tick, float alpha, float strength, const Color *lights)
{
    const BackdropLights style = lights_style();
    backdrop_lights_draw(r, art, tick, alpha, strength, lights, &style);
}
