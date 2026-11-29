/* =============================================================================
 * game/door_draw.c: the doors and keycards in the 3D pass, and on the HUD
 * (see door_draw.h)
 *
 * A DOOR is the engine's slab (render3d/props3d.h's props3_door): the
 * material's colour lifted towards steel (tune.door_body_lift), lit as a
 * solid, with a faint light of its own (tune.door_body_glow), so it never
 * reads as a black hole in a dark room, and light strips on both faces: a
 * band across and one up each side, in its key's colour (teal for a plain
 * door), a small glowing plate in the middle of a locked one, a thin TRIM
 * round each face glowing softly in the same colour (tune.door_trim_glow)
 * and dark seams splitting the face into panels. A locked door the player
 * cannot open pulses; once the key is held, it glows steady. A KEYCARD is
 * the engine's too (props3_keycard): a flat glowing card in its colour with
 * a dark stripe and a chip, hovering and turning over its spot. The colours
 * are art direction (here); the speeds are tuned.
 * ============================================================================= */
#include "game/door_draw.h"

#include <stdio.h>   /* snprintf */
#include <SDL3/SDL.h>
#include "core/config.h"   /* GAME_TICK_DT, GAME_WIDTH, GAME_HEIGHT */
#include "core/tuning.h"
#include "game/door.h"
#include "render3d/props3d.h"   /* the door slab and the keycard */
#include "render3d/shape3d.h"
#include "render/font.h"

/* Deep, saturated colours: the glow (bloom) pales them towards white. */
static const Color KEY_COLORS[KEY_COUNT] = {
    { 0.30f, 0.90f, 0.95f, 1 },   /* a plain door: teal */
    { 1.00f, 0.06f, 0.04f, 1 },   /* red */
    { 0.06f, 0.22f, 1.00f, 1 },   /* blue */
    { 1.00f, 0.72f, 0.04f, 1 },   /* yellow */
};
static const Color STRIPE = { 0.06f, 0.06f, 0.08f, 1 };
static const Color STEEL  = { 0.62f, 0.65f, 0.70f, 1 };   /* a light cool grey: what a door's material is lifted towards */
static const Color CHIP   = { 0.95f, 0.80f, 0.45f, 1 };

Color door_key_color(int key)
{
    return KEY_COLORS[SDL_clamp(key, 0, KEY_COUNT - 1)];
}

/* A door: the engine's slab (render3d/props3d.h's props3_door: light strips
 * in its key's colour on both faces, a glowing trim, dark seams, a plate on
 * a locked one), in this game's colours: its body is the material lifted
 * towards a light steel grey (tune.door_body_lift) with a faint light of its
 * own (tune.door_body_glow), its trim glowing at tune.door_trim_glow. */
static void draw_door(Depth3 *d, const World *w, int k, float alpha, float time)
{
    const Doors3 *ds = &w->level.doors;
    const Door3 *door = &ds->doors[k];
    const float open = doors3_open_between(ds, k, alpha);
    Vec3 h;
    const Frame3 f = props3_door_frame(door->mover.shape.mins, door->mover.shape.maxs, mover3_slide_offset(door->slide, open), &h);
    const bool locked = door->key != KEY_NONE;
    Props3Door look = props3_door_default(door_key_color(door->key), locked);
    look.body = (Paint){ color_mix(material_def(door->material)->albedo, STEEL, tune.door_body_lift), tune.door_body_glow };
    look.strip_glow = props3_door_strip_glow(locked, doors_may_pass(w, k), time);   /* a locked door it cannot open pulses */
    look.trim_glow = tune.door_trim_glow;
    look.seam = STRIPE;
    props3_door(d, &f, h, &look);
}

void doors_draw(Depth3 *d, const World *w, float alpha)
{
    const float time = w->time + alpha * GAME_TICK_DT;
    for (int k = 0; k < w->level.doors.count; k++) draw_door(d, w, k, alpha, time);
    Props3Keycard card = props3_keycard_default();   /* hovering 0.8 m up, bobbing, tilted; this game's spin */
    card.spin_rate = tune.keycard_spin_rate;
    card.stripe = (Paint){ STRIPE, 0.0f };
    card.chip = (Paint){ CHIP, 0.6f };
    for (int i = 0; i < w->level.thing_count && i < LEVEL_MAX_THINGS; i++) {
        const KeyColor key = door_key_of_thing(w->level.things[i].type);
        if (key != KEY_NONE && !w->doors.taken[i]) props3_keycard(d, w->level.things[i].pos, door_key_color((int)key), time, &card);
    }
}

static void add_light(Depth3Scene *scene, Vec3 pos, float radius, Color c)
{
    if (radius <= 0.0f || scene->light_count >= DEPTH3_MAX_LIGHTS) return;   /* full: the level's own lights come first */
    scene->lights[scene->light_count++] = (Depth3Light){ pos, radius, c };
}

void doors_add_lights(Depth3Scene *scene, const World *w)
{
    for (int i = 0; i < w->level.thing_count && i < LEVEL_MAX_THINGS; i++) {
        const LevelThing *t = &w->level.things[i];
        const KeyColor key = door_key_of_thing(t->type);
        if (key == KEY_NONE || w->doors.taken[i]) continue;
        add_light(scene, vec3_add(t->pos, vec3(0, 0.8f, 0)), tune.keycard_light_radius,
                  color_scale(door_key_color((int)key), tune.keycard_light_strength));
    }
    const Doors3 *ds = &w->level.doors;
    for (int k = 0; k < ds->count; k++) {
        const Door3 *d = &ds->doors[k];
        if (d->key == KEY_NONE || d->open >= 1.0f) continue;
        Vec3 h;
        const Frame3 f = props3_door_frame(d->mover.shape.mins, d->mover.shape.maxs, doors3_offset(ds, k), &h);
        /* In front of the face the player is on (a light inside the slab would light neither). */
        const Vec3 mid = frame3_point(&f, vec3(0, h.y, 0));
        const float side = vec3_dot(vec3_sub(w->player.pos, mid), f.z) >= 0.0f ? 1.0f : -1.0f;
        add_light(scene, vec3_add(mid, vec3_scale(f.z, side * (h.z + 0.8f))), tune.door_light_radius,
                  color_scale(door_key_color(d->key), tune.door_light_strength));
    }
}

/* 'c' with its opacity times 'k'. */
static Color faded(Color c, float k)
{
    c.a *= SDL_clamp(k, 0.0f, 1.0f);
    return c;
}

void doors_hud_draw(const World *w, Renderer *r, float size)
{
    const Doors *s = &w->doors;
    /* The keys held: a small card each, above the health meter. */
    const float m = tune.hud_margin, y = (float)GAME_HEIGHT - m - size * 7.4f;
    float x = m + size * 1.1f;
    for (int k = KEY_RED; k < KEY_COUNT; k++) {
        if (!s->keys[k]) continue;
        renderer_rect(r, vec2(x, y), size * 2.2f, size * 1.4f, faded(door_key_color(k), 0.95f));
        renderer_rect(r, vec2(x, y - size * 0.35f), size * 2.2f, size * 0.24f, (Color){ 0.05f, 0.05f, 0.07f, 0.9f });
        renderer_rect(r, vec2(x - size * 0.6f, y + size * 0.2f), size * 0.5f, size * 0.4f, (Color){ 0.95f, 0.80f, 0.45f, 0.95f });
        x += size * 2.8f;
    }
    const float left = tune.door_message_time - s->message_age;
    if (s->message == DOOR_MSG_NONE || left <= 0.0f) return;
    char text[48];   /* snprintf never writes past 'sizeof text' bytes */
    if (s->message == DOOR_MSG_NEED_KEY) {
        snprintf(text, sizeof text, "YOU NEED THE %s KEY", door_key_name((KeyColor)s->message_key));
    } else {
        snprintf(text, sizeof text, "%s KEY", door_key_name((KeyColor)s->message_key));
    }
    Color c = door_key_color(s->message_key);
    c = color_mix(c, (Color){ 1, 1, 1, 1 }, 0.25f);
    font_draw_text(r, text, vec2((float)GAME_WIDTH * 0.5f, (float)GAME_HEIGHT * 0.58f), size * 1.25f, FONT_ALIGN_CENTER,
                   faded(c, left / 0.6f));
}
