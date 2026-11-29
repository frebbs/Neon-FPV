/* =============================================================================
 * game/viewmodel.c: the weapon held in view, and the lights of its muzzle
 * flash and of the shots in flight (see actor_draw.h)
 *
 * THE GUN: an original design, a heavy double-barrelled scattergun of the
 * far future: two short barrels side by side under a slotted shroud that
 * glows cyan, a squat receiver with a glowing power cell on its side, a
 * slanted grip, flared muzzle brakes, and the player's gloved hands on the
 * grip and the fore-end.
 *
 * WHERE. It is built in EYE SPACE: a frame at the eye with the camera's
 * axes (depth3_camera_axes: right, up, ahead), moved to the lower right,
 * and every part is placed in that frame, so it turns with the view. It is
 * small and near (the muzzle about 0.35 m from the eye), inside the
 * player's own box, so it never pokes into a wall and needs no depth trick.
 * It bobs while walking (with pmove_ground_speed), jumps back and tips up
 * with the gun's kick (prev_kick..kick between ticks), and shows a flash at
 * the muzzle while gun.flash lasts. While weapons are changed
 * (Arsenal.swap, game/weapons.h) it drops out of view and tips down, and the
 * next one comes up the same way. The rocket launcher and the plasma rifle
 * are built in the same frame by game/viewmodel_arms.c.
 *
 * THE LIGHTS (actors_add_lights): the muzzle flash's, each monster's shot
 * in flight (green acid, an orange bolt), the player's rockets (a hot
 * flame) and plasma bolts (blue-violet), and each exit pad's, added to the
 * level's lights picked for this frame.
 * ============================================================================= */
#include "game/actor_draw.h"

#include <SDL3/SDL.h>
#include "core/config.h"   /* GAME_TICK_DT */
#include "core/tuning.h"
#include "game/actor_parts.h"
#include "render3d/shape3d.h"
#include "game/arms_draw.h"

static const Color GUNMETAL = { 0.36f, 0.39f, 0.44f, 1 };
static const Color GUN_DARK = { 0.13f, 0.14f, 0.16f, 1 };
static const Color GUN_TRIM = { 0.55f, 0.36f, 0.16f, 1 };
static const Color GUN_GLOW = { 0.20f, 0.85f, 1.00f, 1 };
static const Color GLOVE    = { 0.12f, 0.11f, 0.10f, 1 };
static const Color SLEEVE   = { 0.20f, 0.24f, 0.22f, 1 };

/* The gun is modelled at about its natural size and shown this much
 * smaller, so the whole of it stays near the eye. */
static const float GUN_SCALE = 0.36f;


/* The gun's frame this frame: at the eye, the camera's axes, moved down
 * and right, bobbing and kicking. */
static Frame3 gun_frame(const World *w, float alpha)
{
    Vec3 fwd, right, up;
    depth3_camera_axes(world_yaw(w, alpha), world_pitch(w, alpha), &fwd, &right, &up);
    const Player *p = &w->player;
    float speed = SDL_clamp(pmove_ground_speed(p) / SDL_max(tune.move_speed, 0.1f), 0.0f, 1.0f);
    if (!p->on_ground) speed *= 0.3f;   /* in the air it hardly bobs */
    const float ph = (w->time + alpha * GAME_TICK_DT) * tune.viewmodel_bob_rate;
    const float bob = tune.viewmodel_bob * speed;
    const float kick = w->gun.prev_kick + (w->gun.kick - w->gun.prev_kick) * alpha;
    /* Changing weapons: down out of view and tipped forward, eased at both ends. */
    const float swap = draw_smooth(w->arms.prev_swap + (w->arms.swap - w->arms.prev_swap) * alpha);
    const Vec3 at = vec3(0.058f + SDL_sinf(ph) * bob,
                         -0.05f - 0.5f * (1.0f - SDL_cosf(2.0f * ph)) * bob + kick * 0.008f - swap * tune.weapon_swap_drop,
                         0.16f - kick * tune.viewmodel_kick_back);
    const Frame3 eye = frame3_axes(world_eye(w, alpha), right, up, fwd);
    /* Turned a little in towards the middle of the view, and up with the kick. */
    const Frame3 g = frame3_turn(frame3_move(eye, at), -kick * tune.viewmodel_kick_pitch + swap * 0.9f, -0.06f, 0.0f);
    return frame3_scaled(g, GUN_SCALE);
}

Vec3 viewmodel_muzzle(const World *w, float alpha)
{
    const Frame3 g = gun_frame(w, alpha);
    return frame3_point(&g, viewmodel_arm_muzzle(w->arms.current));
}

/* The barrels, the shroud over them, the brakes at their ends. */
static void draw_barrels(Depth3 *d, const Frame3 *g)
{
    const Paint metal = { GUNMETAL, 0.04f }, dark = { GUN_DARK, 0 };
    for (int s = -1; s <= 1; s += 2) {
        const float x = (float)s * 0.0125f;
        shape_prism_in(d, g, vec3(x, 0.01f, 0.1f), 0.0115f, 0.095f, 8, dark);
        shape_prism_in(d, g, vec3(x, 0.01f, 0.19f), 0.0145f, 0.012f, 8, metal);     /* the brake */
        shape_prism_in(d, g, vec3(x, 0.01f, 0.2025f), 0.0075f, 0.001f, 8, (Paint){ { 0, 0, 0, 1 }, 0 });   /* the bore */
    }
    shape_box_in(d, g, vec3(0, 0.024f, 0.075f), vec3(0.03f, 0.013f, 0.07f), metal);
    for (int i = 0; i < 3; i++) {   /* glowing vents on the shroud */
        shape_box_in(d, g, vec3(0, 0.0375f, 0.035f + 0.035f * (float)i), vec3(0.018f, 0.0012f, 0.008f),
                     (Paint){ GUN_GLOW, 2.2f });
    }
    shape_box_in(d, g, vec3(0, -0.012f, 0.085f), vec3(0.022f, 0.012f, 0.045f), (Paint){ GUN_TRIM, 0.03f });   /* fore-end */
}

/* The receiver, its sight, the power cell, the grip and the hands. */
static void draw_body(Depth3 *d, const Frame3 *g)
{
    const Paint metal = { GUNMETAL, 0.04f }, dark = { GUN_DARK, 0 }, glove = { GLOVE, 0.02f }, sleeve = { SLEEVE, 0.02f };
    shape_taper_in(d, g, vec3(0, 0.0f, -0.025f), 0.032f, 0.027f, 0.055f, 0.024f, 0.05f, metal);
    shape_box_in(d, g, vec3(0, 0.038f, -0.05f), vec3(0.006f, 0.008f, 0.012f), dark);                 /* the rear sight */
    shape_prism_in(d, g, vec3(0.03f, 0.0f, -0.03f), 0.009f, 0.028f, 6, (Paint){ GUN_GLOW, 1.8f });   /* the power cell */
    shape_box_in(d, g, vec3(0.031f, 0.0f, -0.03f), vec3(0.004f, 0.012f, 0.032f), dark);              /* its clamp */
    shape_box_in(d, g, vec3(0, -0.035f, -0.01f), vec3(0.004f, 0.01f, 0.018f), dark);                 /* trigger guard */
    const Frame3 grip = frame3_turn(frame3_move(*g, vec3(0, -0.028f, -0.055f)), 0.4f, 0, 0);
    shape_box_in(d, &grip, vec3(0, -0.045f, 0), vec3(0.016f, 0.05f, 0.021f), dark);
    shape_box_in(d, &grip, vec3(0, -0.04f, 0.004f), vec3(0.025f, 0.03f, 0.03f), glove);              /* the right hand */
    const Frame3 right_arm = frame3_turn(frame3_move(grip, vec3(0.005f, -0.07f, -0.01f)), 1.1f, 0.25f, -0.2f);
    shape_box_in(d, &right_arm, vec3(0, -0.09f, 0), vec3(0.034f, 0.1f, 0.034f), sleeve);
    shape_box_in(d, g, vec3(0, -0.03f, 0.09f), vec3(0.03f, 0.017f, 0.034f), glove);                  /* the left hand */
    const Frame3 left_arm = frame3_turn(frame3_move(*g, vec3(-0.01f, -0.045f, 0.085f)), 0.7f, 0.0f, 0.75f);
    shape_box_in(d, &left_arm, vec3(0, -0.1f, 0), vec3(0.032f, 0.11f, 0.032f), sleeve);
}

/* A star of bright spikes at the muzzle, turned differently every shot, in
 * the colour of the weapon in hand. */
static void draw_flash(Depth3 *d, const World *w, const Frame3 *g)
{
    const float s = SDL_clamp(w->gun.flash / SDL_max(tune.shotgun_flash_time, 0.001f), 0.0f, 1.0f);
    if (s <= 0.0f) return;
    const WeaponId id = w->arms.current;
    const Frame3 m = frame3_turn(frame3_move(*g, viewmodel_arm_muzzle(id)), 0, 0, (float)w->arms.fired[id] * 1.3f);
    const Color c = viewmodel_arm_flash_color(id);
    const Paint hot = { c, 4.0f }, core = { color_mix(c, (Color){ 1, 1, 1, 1 }, 0.75f), 6.0f };
    shape_spike_in(d, &m, vec3(0, 0, 0), 0.012f * s, 0.075f * s, core);
    for (int i = 0; i < 5; i++) {
        const float a = (float)i * 2.0f * SDL_PI_F / 5.0f;
        const Frame3 ray = frame3_turn(m, SDL_sinf(a) * 0.9f, SDL_cosf(a) * 0.9f, 0);
        shape_spike_in(d, &ray, vec3(0, 0, 0), 0.006f * s, 0.04f * s, hot);
    }
}

void viewmodel_draw(Depth3 *d, const World *w, float alpha)
{
    const Frame3 g = gun_frame(w, alpha);
    if (w->arms.current == WEAPON_SHOTGUN) {
        draw_barrels(d, &g);
        draw_body(d, &g);
    } else {
        viewmodel_arm_draw(d, &g, w->arms.current, w->time + alpha * GAME_TICK_DT);
    }
    draw_flash(d, w, &g);
}

/* Adds 'l' to the frame's lights; when they are full it takes the place of
 * the weakest (reach x brightness), if it is stronger. */
static void push_light(Depth3Scene *scene, Depth3Light l)
{
    if (scene->light_count < DEPTH3_MAX_LIGHTS) {
        scene->lights[scene->light_count++] = l;
        return;
    }
    int weakest = 0;
    float least = 0.0f;
    for (int i = 0; i < scene->light_count; i++) {
        const Depth3Light *s = &scene->lights[i];
        const float strength = s->radius * (s->color.r + s->color.g + s->color.b);
        if (i == 0 || strength < least) {
            weakest = i;
            least = strength;
        }
    }
    if (l.radius * (l.color.r + l.color.g + l.color.b) > least) scene->lights[weakest] = l;
}

static Depth3Light light_of(Vec3 pos, float radius, Color c, float k)
{
    return (Depth3Light){ pos, radius, { c.r * k, c.g * k, c.b * k, 1 } };
}

static const Color ACID_LIGHT = { 0.4f, 1.0f, 0.2f, 1 };
static const Color BOLT_LIGHT = { 1.0f, 0.4f, 0.12f, 1 };
static const Color EXIT_LIGHT = { 0.35f, 1.0f, 0.85f, 1 };

void actors_add_lights(Depth3Scene *scene, const World *w)
{
    if (tune.exit_light_radius > 0.0f) {
        const float pulse = 0.8f + 0.2f * SDL_sinf(w->time * tune.exit_pulse_rate);
        for (int i = 0; i < w->level.thing_count; i++) {
            const LevelThing *t = &w->level.things[i];
            if (t->type != THING_EXIT) continue;
            push_light(scene, light_of(vec3_add(t->pos, vec3(0, 1.0f, 0)), tune.exit_light_radius, EXIT_LIGHT,
                                       tune.exit_light_strength * pulse));
        }
    }
    if (tune.projectile_light_radius > 0.0f) {
        for (int i = 0; i < PROJECTILE_MAX; i++) {
            const Projectile *p = &w->projectiles[i];
            if (!p->active) continue;
            const Color c = p->kind == PROJECTILE_BOLT ? BOLT_LIGHT : ACID_LIGHT;
            push_light(scene, light_of(p->pos, tune.projectile_light_radius, c, tune.projectile_light_strength));
        }
    }
    for (int i = 0; i < PLAYER_SHOT_MAX; i++) {
        const PlayerShot *s = &w->arms.shots[i];
        if (!s->active) continue;
        const bool rocket = s->weapon == WEAPON_ROCKETS;
        const float radius = rocket ? tune.rocket_light_radius : tune.plasma_light_radius;
        if (radius <= 0.0f) continue;
        push_light(scene, light_of(s->pos, radius, viewmodel_arm_flash_color(s->weapon),
                                   rocket ? tune.rocket_light_strength : tune.plasma_light_strength));
    }
    if (w->dead || w->gun.flash <= 0.0f || tune.muzzle_light_radius <= 0.0f) return;
    const float s = SDL_clamp(w->gun.flash / SDL_max(tune.shotgun_flash_time, 0.001f), 0.0f, 1.0f);
    push_light(scene, light_of(viewmodel_muzzle(w, 1.0f), tune.muzzle_light_radius, viewmodel_arm_flash_color(w->arms.current),
                               tune.muzzle_light_strength * s));
}
