/* =============================================================================
 * game/ship.c: the loadout table, how each is earned, and how each is drawn
 * on the launch screen (see ship.h)
 *
 * The icon of a loadout is its weapon seen from the side, muzzle to the
 * right: a neon outline (one closed polygon) with a few strokes and glows
 * for the details. The points are in units of HALF the icon's height, round
 * (0, 0), y down (the screen's way).
 * ============================================================================= */

#include "game/ship.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"
#include "render/neon.h"
#include "game/campaign.h"   /* campaign_level_name: the unlock text names the level */

/* Names, texts, pictures and colours: design, so they stay in code. Not
 * 'const': SHIPS_row() writes the tuned numbers into the row it hands out. */
static ShipDef SHIPS[SHIP_COUNT] = {
    [SHIP_TROOPER] = {
        .name = "TROOPER", .about = "SHOTGUN. THE BALANCED START", .unlock_text = "",
        .art = ART_SHIP_A, .color = { 0.3f, 0.95f, 1.0f, 1.0f },
    },
    [SHIP_DEMOLITION] = {
        .name = "DEMOLITION", .about = "ROCKET LAUNCHER. HEAVY ARMOUR. SLOWER ON FOOT",
        .art = ART_SHIP_B, .color = { 1.0f, 0.55f, 0.2f, 1.0f },
    },
    [SHIP_SCOUT] = {
        .name = "SCOUT", .about = "PLASMA RIFLE. QUICK BUT LESS HEALTH",
        .art = ART_SHIP_C, .color = { 0.55f, 1.0f, 0.45f, 1.0f },
    },
};

/* The unlock texts are made from the tuned level, so they never disagree
 * with it: one buffer per row, owned by this file, rewritten on each read. */
static char UNLOCK_TEXT[SHIP_COUNT][48];

/* The weapon a tuned number names (out of range: the shotgun). A look-up,
 * not a cast, so a bad number in the file can never make a bad WeaponId. */
static WeaponId weapon_of(int n)
{
    static const WeaponId BY_NUMBER[WEAPON_COUNT] = { WEAPON_SHOTGUN, WEAPON_ROCKETS, WEAPON_PLASMA };
    return (n >= 0 && n < WEAPON_COUNT) ? BY_NUMBER[n] : WEAPON_SHOTGUN;
}

static ArmourType armour_of(int n)
{
    static const ArmourType BY_NUMBER[ARMOUR_TYPE_COUNT] = { ARMOUR_GREEN, ARMOUR_YELLOW, ARMOUR_RED };
    return (n >= 0 && n < ARMOUR_TYPE_COUNT) ? BY_NUMBER[n] : ARMOUR_NONE;
}

/* A row of SHIPS with its numbers filled in from the tuning file, so the
 * code never reads a stale copy (F7 reloads the file while playing). Every
 * use of the table goes through here. */
static const ShipDef *SHIPS_row(int i)
{
    ShipDef *p = &SHIPS[i];
    p->weapon       = weapon_of(tune.loadout_weapon[i]);
    p->weapon_ammo  = tune.loadout_weapon_ammo[i];
    p->shells       = tune.loadout_shells[i];
    p->health       = tune.loadout_health[i];
    p->armour       = tune.loadout_armour[i];
    p->armour_type  = p->armour > 0 ? armour_of(tune.loadout_armour_type[i]) : ARMOUR_NONE;
    p->speed        = tune.loadout_speed[i];
    p->unlock_level = tune.loadout_unlock_level[i];
    if (i != SHIP_TROOPER) {
        const int level = p->unlock_level;
        if (level <= 0) {
            SDL_snprintf(UNLOCK_TEXT[i], sizeof UNLOCK_TEXT[i], "START A GAME TO UNLOCK");
        } else if (level <= campaign_level_count()) {
            SDL_snprintf(UNLOCK_TEXT[i], sizeof UNLOCK_TEXT[i], "FINISH %s TO UNLOCK", campaign_level_name(level - 1));
        } else {
            SDL_snprintf(UNLOCK_TEXT[i], sizeof UNLOCK_TEXT[i], "FINISH LEVEL %d TO UNLOCK", level);
        }
        p->unlock_text = UNLOCK_TEXT[i];   /* an array's name turns into a pointer to its first char */
    }
    return p;
}

const ShipDef *ship_def(ShipType type)
{
    return SHIPS_row((type >= 0 && type < SHIP_COUNT) ? (int)type : (int)SHIP_TROOPER);
}

bool ship_unlocked_by(ShipType type, const GameEvent *e)
{
    if (e->cheated || type <= SHIP_TROOPER || type >= SHIP_COUNT) return false;
    const int level = ship_def(type)->unlock_level;
    if (level <= 0) return e->type == EVT_GAME_STARTED;
    return e->type == EVT_LEVEL_EXIT && e->value >= level;   /* the value is the level's number, from 1 */
}

void fpv_loadout_stats(const ShipDef *def, char *text, size_t size)
{
    static const char *const AMMO[WEAPON_COUNT] = { "SHELLS", "ROCKETS", "CELLS" };
    const bool shotgun = def->weapon == WEAPON_SHOTGUN;
    SDL_snprintf(text, size, "HEALTH %d  ARMOUR %d  SPEED %d%%  %s %d",
                 (int)((float)tune.player_health * def->health + 0.5f), def->armour, (int)(def->speed * 100.0f + 0.5f),
                 AMMO[def->weapon], shotgun ? def->shells : def->weapon_ammo);
}

/* ---- The icons ------------------------------------------------------------ */

/* 'n' points of 'shape' scaled by 'a' and drawn as one closed neon outline round 'pos'. */
static void outline(Renderer *r, const Vec2 *shape, int n, Vec2 pos, float a, Color c)
{
    enum { MAX_POINTS = 16 };
    Vec2 pts[MAX_POINTS];
    n = SDL_min(n, (int)MAX_POINTS);
    for (int i = 0; i < n; i++) pts[i] = vec2(shape[i].x * a, shape[i].y * a);
    neon_poly(r, pts, n, pos, tune.vector_line_width, c);
}

/* One stroke from (x0, y0) to (x1, y1), in the icon's units. */
static void stroke(Renderer *r, Vec2 pos, float a, float x0, float y0, float x1, float y1, Color c)
{
    renderer_line(r, vec2(pos.x + x0 * a, pos.y + y0 * a), vec2(pos.x + x1 * a, pos.y + y1 * a), tune.vector_line_width, c);
}

/* The pump shotgun: two barrels over a pump, the receiver, the grip and the stock. */
static void draw_shotgun(Renderer *r, Vec2 pos, float a, Color c)
{
    static const Vec2 BODY[11] = {
        { 1.7f, -0.42f }, { 1.7f, -0.14f }, { -0.25f, -0.14f }, { -0.38f, 0.3f }, { -0.62f, 0.3f }, { -0.58f, 0.02f },
        { -1.6f, 0.32f }, { -1.72f, 0.3f }, { -1.72f, -0.22f }, { -0.7f, -0.42f }, { 0.0f, -0.42f },
    };
    static const Vec2 PUMP[4] = { { 0.3f, -0.14f }, { 1.05f, -0.14f }, { 1.05f, 0.06f }, { 0.3f, 0.06f } };
    outline(r, BODY, 11, pos, a, c);
    outline(r, PUMP, 4, pos, a, c);
    stroke(r, pos, a, -0.25f, -0.28f, 1.7f, -0.28f, c);   /* between the two barrels */
    renderer_glow(r, vec2(pos.x + 1.7f * a, pos.y - 0.28f * a), a * 0.25f, c);
}

/* The rocket launcher: a broad tube flared at the muzzle, a sight on top, a grip, a rocket's tip in the mouth. */
static void draw_rockets(Renderer *r, Vec2 pos, float a, Color c)
{
    static const Vec2 TUBE[14] = {
        { -1.6f, -0.36f }, { -0.5f, -0.36f }, { -0.42f, -0.58f }, { -0.08f, -0.58f }, { -0.02f, -0.36f }, { 1.32f, -0.36f },
        { 1.62f, -0.52f }, { 1.62f, 0.3f }, { 1.32f, 0.16f }, { 0.18f, 0.16f }, { 0.22f, 0.66f }, { -0.06f, 0.66f },
        { -0.14f, 0.16f }, { -1.6f, 0.16f },
    };
    static const Vec2 TIP[3] = { { 1.62f, -0.24f }, { 1.92f, -0.1f }, { 1.62f, 0.04f } };
    outline(r, TUBE, 14, pos, a, c);
    outline(r, TIP, 3, pos, a, c);
    stroke(r, pos, a, -1.6f, -0.1f, -1.25f, -0.1f, c);   /* the back of the tube's rim */
    renderer_glow(r, vec2(pos.x + 1.75f * a, pos.y - 0.1f * a), a * 0.3f, c);
}

/* The plasma rifle: a long angular body, a slim emitter, three glowing coils. */
static void draw_plasma(Renderer *r, Vec2 pos, float a, Color c)
{
    static const Vec2 BODY[14] = {
        { -1.55f, -0.12f }, { -0.85f, -0.42f }, { 0.6f, -0.42f }, { 0.92f, -0.24f }, { 1.72f, -0.2f }, { 1.72f, 0.0f },
        { 0.92f, 0.04f }, { 0.6f, 0.2f }, { 0.12f, 0.2f }, { 0.18f, 0.66f }, { -0.08f, 0.66f }, { -0.2f, 0.2f },
        { -0.9f, 0.2f }, { -1.55f, 0.42f },
    };
    outline(r, BODY, 14, pos, a, c);
    for (int i = 0; i < 3; i++) {   /* the coils along the top */
        const float x = -0.45f + 0.38f * (float)i;
        stroke(r, pos, a, x, -0.42f, x + 0.12f, -0.1f, c);
        renderer_glow(r, vec2(pos.x + (x + 0.06f) * a, pos.y - 0.26f * a), a * 0.22f, c);
    }
    renderer_glow(r, vec2(pos.x + 1.72f * a, pos.y - 0.1f * a), a * 0.3f, c);
}

void ship_draw(Renderer *r, const Art *art, ShipType type, Vec2 pos, float height, float tilt, float lit)
{
    const ShipDef *def = ship_def(type);
    const Texture *tex = art_get(art, def->art);
    if (tex != NULL) {
        const Color white = { 1.0f, 1.0f, 1.0f, 1.0f };
        renderer_sprite(r, tex, pos, height * (float)tex->width / (float)tex->height, height, tilt * tune.player_tilt_angle,
                        color_scale(white, lit));
        return;
    }
    const float a = height * 0.6f;   /* the guns are long and low: a little more than half the height fills the room */
    const Color c = color_scale(def->color, lit);
    switch (def->weapon) {
    case WEAPON_ROCKETS: draw_rockets(r, pos, a, c); break;
    case WEAPON_PLASMA:  draw_plasma(r, pos, a, c); break;
    case WEAPON_SHOTGUN:
    case WEAPON_COUNT:
    default:             draw_shotgun(r, pos, a, c); break;
    }
}
