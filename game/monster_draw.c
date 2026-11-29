/* =============================================================================
 * game/monster_draw.c: each kind of monster, the monsters' shots, the exits
 *
 * monster_draw makes one MonsterView (game/actor_parts.h: where it stands
 * between two ticks, how far into its state, how hurt, how far fallen) and
 * hands it to its kind's drawing: the zombie (game/zombie_draw.c), the
 * stalker and the spitter (game/alien_draw.c), the brute
 * (game/brute_draw.c), the drone (game/drone_draw.c).
 *
 * The shots in flight: the spitter's acid is a glowing green glob with a
 * trail of drops; the drone's bolt a red-orange streak with a white core.
 * The exits: a teleporter pad on the floor, its ring glowing, rings of
 * light rising from it in a pulsing column. The lights they cast are added
 * by actors_add_lights (game/viewmodel.c). Like all drawing, this only
 * READS the World.
 * ============================================================================= */
#include "game/actor_parts.h"

#include <SDL3/SDL.h>
#include "core/config.h"   /* GAME_TICK_DT */
#include "core/tuning.h"

static const Color HURT_RED = { 1.00f, 0.22f, 0.15f, 1 };
static const Color HURT_WHITE = { 1.00f, 0.96f, 0.90f, 1 };
static const float WHITE_FROM = 0.7f;      /* a flash above this burns white (its first moments) */
static const float TUMBLE_MIDDLE = 0.5f;   /* a tumbling body turns about this far above its feet, metres */

float draw_smooth(float t)
{
    t = SDL_clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

/* How it falls (see MonsterView): the fall runs up to 1 at
 * tune.death_land_share of the dying time (a brute slowly at first, then
 * all at once), then one bounce and the limbs flopping. Which way: on its
 * face if the blow came from behind, else on its back; a push from the side
 * twists it round and over. A stalker killed in the air curls up and
 * tumbles until it lands; a drone spins faster and faster as it falls.
 * Alive, a hit rocks it away from the shot as long as its flash lasts. */
static void view_death(MonsterView *v, const Monster *m)
{
    v->fall = v->bounce = v->flop = v->twist = v->roll = 0.0f;
    v->flinch_pitch = v->flinch_roll = v->curl = v->tumble = v->spin = 0.0f;
    v->fall_sign = 1.0f;
    if (monster_alive(m)) {
        const float k = v->flash * v->flash * tune.flinch_angle;
        v->flinch_pitch = k * vec3_dot(m->hit_dir, v->root.z);
        v->flinch_roll = k * vec3_dot(m->hit_dir, v->root.x);
        return;
    }
    const float u = m->state == MONSTER_DEAD ? 1.0f : SDL_clamp(v->t / SDL_max(tune.zombie_dying_time, 0.01f), 0.0f, 1.0f);
    const float land = SDL_clamp(tune.death_land_share, 0.1f, 1.0f);
    const float k = SDL_clamp(u / land, 0.0f, 1.0f);
    const bool heavy = m->kind == MONSTER_BRUTE;
    v->fall = heavy ? k * k : draw_smooth(k);
    if (u > land && land < 1.0f) {
        const float b = (u - land) / (1.0f - land);   /* 0 at the landing .. 1 settled */
        v->bounce = tune.death_bounce * SDL_sinf(SDL_PI_F * SDL_min(1.0f, 2.0f * b)) * (heavy ? 0.4f : 1.0f);
        v->flop = SDL_sinf(3.0f * SDL_PI_F * b) * (1.0f - b);
    }
    const float ahead = vec3_dot(m->death_dir, v->root.z), side = vec3_dot(m->death_dir, v->root.x);
    v->fall_sign = ahead > 0.35f ? -1.0f : 1.0f;
    v->twist = SDL_clamp(side, -1.0f, 1.0f) * tune.death_twist * v->fall;
    v->roll = side * 0.2f * v->fall;
    if (m->kind == MONSTER_STALKER && m->death_from == MONSTER_LEAP && m->state == MONSTER_DYING && !m->body.on_ground) {
        v->curl = 1.0f;
        v->tumble = -v->t * 9.0f;
        v->fall = v->bounce = v->flop = 0.0f;
    }
    if (m->kind == MONSTER_DRONE && m->state == MONSTER_DYING) v->spin = tune.drone_spin_rate * v->t * (0.4f + v->t);
}

MonsterView monster_view(Depth3 *d, const Monster *m, float alpha)
{
    const Player *body = &m->body;
    const Vec3 feet = vec3_lerp(body->prev_pos, body->pos, alpha);
    const float yaw = body->prev_yaw + angle_delta(body->prev_yaw, body->yaw) * alpha;
    MonsterView v;
    v.d = d;
    v.root = frame3_yaw(feet, yaw);
    Vec3 mins, maxs;
    monster_box(m, &mins, &maxs);   /* this tick's box: its middle, moved to where the feet are now */
    v.centre = vec3_add(feet, vec3_sub(vec3_scale(vec3_add(mins, maxs), 0.5f), body->pos));
    v.ph = m->prev_walk + (m->walk - m->prev_walk) * alpha;
    /* state_time between ticks too, unless the state has just changed (it was reset to 0). */
    v.t = m->state_time + alpha * GAME_TICK_DT;
    v.flash = SDL_clamp(m->hurt_flash, 0.0f, 1.0f);
    v.pain = 0.0f;
    view_death(&v, m);
    if (m->state == MONSTER_PAIN) {
        v.pain = SDL_sinf(SDL_PI_F * SDL_clamp(v.t / SDL_max(m->stunned ? tune.brute_stun_time : monster_stats(m->kind).pain_time, 0.01f), 0.0f, 1.0f));
    }
    return v;
}

Paint hurt_paint(float flash, Color c, float glow)
{
    /* The first moment of a hit (the flash above WHITE_FROM) burns white, then it fades through red. */
    const float white = SDL_max(0.0f, flash - WHITE_FROM) / (1.0f - WHITE_FROM);
    const Color k = color_mix(color_mix(c, HURT_RED, flash * 0.75f), HURT_WHITE, white * 0.8f);
    return (Paint){ k, glow + flash * 0.6f + white * 1.5f };
}

Paint monster_paint(const MonsterView *v, Color c, float glow)
{
    return hurt_paint(v->flash, c, glow);
}

Frame3 monster_tipped(const MonsterView *v, float angle, float lift)
{
    Frame3 f = frame3_turn(v->root, 0, v->twist, 0);
    f = frame3_move(f, vec3(0, lift * SDL_fabsf(SDL_sinf(angle)) + v->bounce, 0));
    if (v->tumble != 0.0f) {   /* turned over about its middle, not its feet */
        f = frame3_turn(frame3_move(f, vec3(0, TUMBLE_MIDDLE, 0)), v->tumble, 0, 0);
        f = frame3_move(f, vec3(0, -TUMBLE_MIDDLE, 0));
    }
    return frame3_turn(f, -angle * v->fall_sign + v->flinch_pitch, 0, v->roll + v->flinch_roll);
}

void monster_draw(Depth3 *d, const Monster *m, float alpha)
{
    if (!m->active || m->gibbed) return;   /* burst apart: its parts are drawn instead (game/gore_draw.c) */
    if (m->kind == MONSTER_ZOMBIE) {
        zombie_draw(d, m, alpha);
        return;
    }
    const MonsterView v = monster_view(d, m, alpha);
    switch (m->kind) {
    case MONSTER_STALKER: stalker_draw(&v, m); break;
    case MONSTER_SPITTER: spitter_draw(&v, m); break;
    case MONSTER_BRUTE: brute_draw(&v, m); break;
    case MONSTER_DRONE: drone_draw(&v, m); break;
    case MONSTER_ZOMBIE:
    case MONSTER_KIND_COUNT:
    default: zombie_draw(d, m, alpha); break;
    }
}

/* ---- The shots in flight ---------------------------------------------------- */

static const Color ACID      = { 0.45f, 1.00f, 0.25f, 1 };
static const Color ACID_DARK = { 0.20f, 0.55f, 0.08f, 1 };
static const Color BOLT      = { 1.00f, 0.38f, 0.12f, 1 };
static const Color BOLT_CORE = { 1.00f, 0.92f, 0.80f, 1 };

/* A glob: a bright blob, a darker skin round it, three drops trailing back
 * along where it came from (smaller and darker the further back). */
static void draw_acid(Depth3 *d, Vec3 pos, Vec3 vel, Vec3 right, Vec3 up, float age)
{
    const float wobble = 1.0f + 0.12f * SDL_sinf(age * 31.0f);
    const Frame3 f = frame3_turn(frame3_yaw(pos, age * 9.0f), age * 7.0f, 0, 0);
    shape_prism_in(d, &f, vec3(0, 0, 0), 0.09f * wobble, 0.07f, 6, (Paint){ ACID, 3.5f });
    shape_box_in(d, &f, vec3(0, 0, 0), vec3(0.055f, 0.055f, 0.085f / wobble), (Paint){ ACID_DARK, 1.5f });
    for (int i = 1; i <= 3; i++) {
        const Vec3 at = vec3_sub(pos, vec3_scale(vel, 0.028f * (float)i));
        const float k = 1.0f - 0.25f * (float)i;
        shape_quad_facing(d, at, right, up, 0.06f * k, (Paint){ color_mix(ACID, ACID_DARK, 1.0f - k), 2.5f * k });
    }
}

/* A bolt: a streak along its way, red-orange, with a thin white-hot core. */
static void draw_bolt(Depth3 *d, Vec3 pos, Vec3 vel, Vec3 eye)
{
    const float speed = vec3_length(vel);
    const Vec3 dir = speed > 0.001f ? vec3_scale(vel, 1.0f / speed) : vec3(0, 0, 1);
    const Vec3 tail = vec3_sub(pos, vec3_scale(dir, 0.55f));
    shape_streak(d, tail, pos, 0.015f, 0.06f, eye, (Paint){ BOLT, 5.0f });
    shape_streak(d, vec3_lerp(tail, pos, 0.4f), pos, 0.006f, 0.022f, eye, (Paint){ BOLT_CORE, 7.0f });
}

void projectiles_draw(Depth3 *d, const World *w, float alpha)
{
    const Vec3 eye = world_eye(w, alpha);
    Vec3 right, up;
    depth3_camera_axes(world_yaw(w, alpha), world_pitch(w, alpha), NULL, &right, &up);
    for (int i = 0; i < PROJECTILE_MAX; i++) {
        const Projectile *p = &w->projectiles[i];
        if (!p->active) continue;
        const Vec3 pos = vec3_lerp(p->prev_pos, p->pos, alpha);
        if (p->kind == PROJECTILE_BOLT) {
            draw_bolt(d, pos, p->vel, eye);
        } else {
            draw_acid(d, pos, p->vel, right, up, p->age + alpha * GAME_TICK_DT);
        }
    }
}

/* ---- The exits ---------------------------------------------------------------- */

static const Color PAD_METAL = { 0.20f, 0.23f, 0.27f, 1 };
static const Color PAD_DARK  = { 0.08f, 0.09f, 0.11f, 1 };
static const Color EXIT_GLOW = { 0.35f, 1.00f, 0.85f, 1 };

enum { EXIT_RINGS = 5 };

/* A ring of light: 'sides' thin glowing boxes round a circle of 'radius'. */
static void draw_ring(Depth3 *d, const Frame3 *f, float y, float radius, float half, Paint p)
{
    const int sides = 12;
    const float edge = radius * SDL_tanf(SDL_PI_F / (float)sides);   /* half a side's length */
    for (int i = 0; i < sides; i++) {
        const Frame3 s = frame3_turn(*f, 0, (float)i * 2.0f * SDL_PI_F / (float)sides, 0);
        shape_box_in(d, &s, vec3(0, y, radius), vec3(edge, half, half), p);
    }
}

/* One pad: a raised disc with a glowing rim and a bright centre, four
 * posts with lamps, and rings of light rising from it, fading as they go. */
static void draw_exit(Depth3 *d, Vec3 pos, float yaw, float time)
{
    const Frame3 f = frame3_yaw(pos, yaw);
    const Frame3 flat = frame3_turn(f, SDL_PI_F * 0.5f, 0, 0);   /* its z axis straight up, for the prisms */
    const float pulse = 0.5f + 0.5f * SDL_sinf(time * tune.exit_pulse_rate);
    shape_prism_in(d, &flat, vec3(0, 0, -0.06f), 1.05f, 0.06f, 12, (Paint){ PAD_METAL, 0.1f });
    shape_prism_in(d, &flat, vec3(0, 0, -0.125f), 0.9f, 0.01f, 12, (Paint){ EXIT_GLOW, 1.5f + 2.0f * pulse });
    shape_prism_in(d, &flat, vec3(0, 0, -0.14f), 0.55f, 0.01f, 12, (Paint){ PAD_DARK, 0.2f });
    shape_prism_in(d, &flat, vec3(0, 0, -0.16f), 0.32f, 0.01f, 12, (Paint){ EXIT_GLOW, 3.0f + 2.0f * pulse });
    for (int i = 0; i < 4; i++) {
        const Frame3 s = frame3_turn(f, 0, SDL_PI_F * 0.25f + (float)i * SDL_PI_F * 0.5f, 0);
        shape_box_in(d, &s, vec3(0, 0.45f, 0.98f), vec3(0.05f, 0.45f, 0.05f), (Paint){ PAD_METAL, 0.1f });
        shape_box_in(d, &s, vec3(0, 0.93f, 0.98f), vec3(0.065f, 0.04f, 0.065f), (Paint){ EXIT_GLOW, 4.0f });
    }
    for (int i = 0; i < EXIT_RINGS; i++) {
        float u = time * tune.exit_rise_rate + (float)i / (float)EXIT_RINGS;
        u -= SDL_floorf(u);   /* 0 at the pad .. 1 at the top, then round again */
        const float glow = 4.0f * (1.0f - u) * (0.6f + 0.4f * pulse);
        draw_ring(d, &f, 0.15f + u * tune.exit_column_height, 0.75f - 0.25f * u, 0.018f, (Paint){ EXIT_GLOW, glow });
    }
}

void exits_draw(Depth3 *d, const World *w, float alpha)
{
    const float time = w->time + alpha * GAME_TICK_DT;
    for (int i = 0; i < w->level.thing_count; i++) {
        const LevelThing *t = &w->level.things[i];
        if (t->type == THING_EXIT) draw_exit(d, t->pos, t->yaw, time);
    }
}
