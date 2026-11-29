/* =============================================================================
 * game/door_draw.c: the doors and keycards in the 3D pass, and on the HUD
 * (see door_draw.h)
 *
 * A DOOR is its slab (the material's colour, lit as a solid, with a faint
 * light of its own, tune.door_body_glow, so it never reads as a black hole
 * in a dark room) with light strips on both faces: one band across it and
 * one up each side, in its key's colour (teal for a plain door), and a
 * small glowing plate in the middle of a locked one. Round each face's edge
 * runs a thin TRIM glowing softly in the same colour (tune.door_trim_glow),
 * and dark seams split the face into panels, so its shape reads even where
 * no lamp reaches it. A locked door the player cannot open pulses; once
 * the key is held, it glows steady. A KEYCARD is a flat glowing card in its
 * colour with a dark stripe and a chip, hovering and turning over its spot.
 * Sizes and colours are art direction; the speeds are tuned.
 * ============================================================================= */
#include "game/door_draw.h"

#include <stdio.h>   /* snprintf */
#include <SDL3/SDL.h>
#include "core/config.h"   /* GAME_TICK_DT, GAME_WIDTH, GAME_HEIGHT */
#include "core/tuning.h"
#include "game/door.h"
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

/* A frame at the middle of the slab's bottom: x across the doorway, y up,
 * z through the slab (its thin side); 'h' its half sizes in that frame. */
static Frame3 door_frame(const LevelDoor *d, Vec3 offset, Vec3 *h)
{
    const Vec3 lo = vec3_add(d->slab.mins, offset), hi = vec3_add(d->slab.maxs, offset);
    const Vec3 size = vec3_sub(hi, lo);
    const Vec3 base = vec3((lo.x + hi.x) * 0.5f, lo.y, (lo.z + hi.z) * 0.5f);
    const bool thin_x = size.x < size.z;   /* the slab faces east and west */
    *h = thin_x ? vec3(size.z * 0.5f, size.y * 0.5f, size.x * 0.5f) : vec3(size.x * 0.5f, size.y * 0.5f, size.z * 0.5f);
    return thin_x ? frame3_axes(base, vec3(0, 0, 1), vec3(0, 1, 0), vec3(1, 0, 0))
                  : frame3_axes(base, vec3(1, 0, 0), vec3(0, 1, 0), vec3(0, 0, 1));
}

/* One face's trim and panel seams ('z' the face's offset in the frame, 'h'
 * the slab's half sizes, 'inner' how far either side of the middle the
 * seams reach: inside the side strips): a thin glowing frame just inside
 * the edge, and dark seams, one up the middle below the band and one across
 * near the top, so the face reads as panels. */
static void draw_panels(Depth3 *d, const Frame3 *f, Vec3 h, float inner, float z, Paint trim)
{
    const float w = 0.016f, in = 0.04f, t = 0.012f;   /* the trim's half width, its inset from the edge, its half depth */
    shape_box_in(d, f, vec3(0, h.y * 2.0f - in, z), vec3(h.x - in, w, t), trim);       /* along the top */
    shape_box_in(d, f, vec3(0, in, z), vec3(h.x - in, w, t), trim);                    /* along the foot */
    shape_box_in(d, f, vec3(-h.x + in, h.y, z), vec3(w, h.y - in, t), trim);           /* up each side */
    shape_box_in(d, f, vec3(h.x - in, h.y, z), vec3(w, h.y - in, t), trim);
    const Paint seam = { STRIPE, 0.0f };
    shape_box_in(d, f, vec3(0, h.y * 0.55f, z), vec3(0.012f, h.y * 0.55f - in * 2.0f, t), seam);   /* up the middle */
    shape_box_in(d, f, vec3(0, h.y * 1.7f, z), vec3(SDL_max(inner, 0.05f), 0.012f, t), seam);   /* across, near the top */
}

static void draw_door(Depth3 *d, const World *w, const LevelDoor *door, float alpha, float time)
{
    const float open = SDL_clamp(door_open_between(door, alpha), 0.0f, 1.0f);
    Vec3 h;
    const Frame3 f = door_frame(door, vec3_scale(door->slide, open), &h);
    const MaterialDef *m = material_def(door->slab.material);
    shape_box_in(d, &f, vec3(0, h.y, 0), h, (Paint){ color_mix(m->albedo, STEEL, tune.door_body_lift), tune.door_body_glow });
    const bool locked = door->key != KEY_NONE;
    const bool may = doors_may_pass(w, door);
    const float pulse = 0.5f + 0.5f * SDL_sinf(time * 4.0f);
    const float glow = !locked ? 1.4f : may ? 1.8f : 0.7f + 1.3f * pulse;
    const Paint strip = { door_key_color(door->key), glow };
    const float edge = SDL_min(0.12f, h.x * 0.1f), t = 0.03f;   /* a strip's half width, and how far it stands off the face */
    for (int side = -1; side <= 1; side += 2) {
        const float z = (float)side * (h.z + t * 0.5f);
        shape_box_in(d, &f, vec3(0, h.y * 1.1f, z), vec3(h.x - edge, 0.05f, t * 0.5f), strip);            /* the band across */
        shape_box_in(d, &f, vec3(-h.x + edge * 2.0f, h.y, z), vec3(0.04f, h.y - edge, t * 0.5f), strip);   /* up each side */
        shape_box_in(d, &f, vec3(h.x - edge * 2.0f, h.y, z), vec3(0.04f, h.y - edge, t * 0.5f), strip);
        shape_box_in(d, &f, vec3(0, h.y * 0.55f, z), vec3(h.x - edge * 3.0f, 0.015f, t * 0.4f), (Paint){ STRIPE, 0.0f });
        draw_panels(d, &f, h, h.x - edge * 2.5f, z, (Paint){ strip.color, tune.door_trim_glow * (glow / 1.4f) });
        if (locked) shape_box_in(d, &f, vec3(0, h.y * 1.1f, z * 1.02f), vec3(0.16f, 0.16f, t * 0.6f), (Paint){ strip.color, glow * 1.4f });
    }
}

static void draw_keycard(Depth3 *d, const LevelThing *t, KeyColor key, float time)
{
    const float bob = 0.08f * SDL_sinf(time * 2.0f + t->pos.x);
    const Frame3 base = frame3_yaw(vec3_add(t->pos, vec3(0, 0.8f + bob, 0)), time * tune.keycard_spin_rate);
    const Frame3 f = frame3_turn(base, 0.0f, 0.0f, 0.25f);   /* tilted a little, so it catches the light */
    const Color c = door_key_color((int)key);
    shape_box_in(d, &f, vec3(0, 0, 0), vec3(0.26f, 0.17f, 0.016f), (Paint){ c, 1.6f });
    shape_box_in(d, &f, vec3(0, 0.1f, 0), vec3(0.261f, 0.03f, 0.018f), (Paint){ STRIPE, 0.0f });
    shape_box_in(d, &f, vec3(-0.14f, -0.045f, 0), vec3(0.045f, 0.036f, 0.02f), (Paint){ CHIP, 0.6f });
}

void doors_draw(Depth3 *d, const World *w, float alpha)
{
    const float time = w->time + alpha * GAME_TICK_DT;
    for (int k = 0; k < w->level.door_count && k < LEVEL_MAX_DOORS; k++) draw_door(d, w, &w->level.doors[k], alpha, time);
    for (int i = 0; i < w->level.thing_count && i < LEVEL_MAX_THINGS; i++) {
        const KeyColor key = door_key_of_thing(w->level.things[i].type);
        if (key != KEY_NONE && !w->doors.taken[i]) draw_keycard(d, &w->level.things[i], key, time);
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
    for (int k = 0; k < w->level.door_count && k < LEVEL_MAX_DOORS; k++) {
        const LevelDoor *d = &w->level.doors[k];
        if (d->key == KEY_NONE || d->open >= 1.0f) continue;
        Vec3 h;
        const Frame3 f = door_frame(d, level_door_offset(d), &h);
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
