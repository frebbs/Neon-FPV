/* =============================================================================
 * game/weapons.h: the player's weapons, their ammunition, and the player's
 * own shots in flight (rockets and plasma bolts)
 *
 * THREE WEAPONS (decided 2026-11-29, DESIGN.md), each with its own ammo:
 *   1 SHOTGUN          shells:  a volley of pellets, traced at once (game/shotgun.h)
 *   2 ROCKET LAUNCHER  rockets: a slow rocket that flies, trails smoke and
 *                      sets off a blast (game/explosion.h) where it strikes
 *   3 PLASMA RIFLE     cells:   rapid fire, fast glowing bolts, small damage
 * A game starts with the shotgun and the loadout's kit (game/loadout.h:
 * its shells, and the rocket launcher or the plasma rifle with some ammo).
 * The others are picked up in the levels (game/pickup.h), as is more ammo.
 *
 * SWITCHING: the number keys (WEAPON_1..3) or the mouse wheel (NEXT_WEAPON,
 * PREV_WEAPON) ask for a weapon; the one in hand goes DOWN out of view
 * (tune.weapon_lower_time), the new one comes UP (tune.weapon_raise_time);
 * no weapon fires while it moves. Firing with no ammo clicks
 * (EVT_WEAPON_EMPTY) and switches to the best weapon that has some.
 *
 * The timers of the weapon in hand (cooldown, kick, flash) stay in the
 * World's 'gun' (a Shotgun, game/shotgun.h), shared by all three: the gun in
 * view and its flash's light read them whatever is held.
 *
 * Ownership: an Arsenal is plain data inside the World (a fixed pool of
 * shots with 'active' flags, no malloc). The rules here are pure: no
 * drawing, no clock; they emit events through the World.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include "render3d/math3d.h"

struct World;
struct Input;

typedef enum WeaponId {
    WEAPON_SHOTGUN,
    WEAPON_ROCKETS,
    WEAPON_PLASMA,
    WEAPON_COUNT
} WeaponId;

/* One of the player's shots in flight: a rocket or a plasma bolt. */
typedef struct PlayerShot {
    bool     active;
    WeaponId weapon;            /* WEAPON_ROCKETS or WEAPON_PLASMA */
    Vec3     pos, prev_pos;     /* this tick and the last (drawing goes between) */
    Vec3     vel;               /* m/s, straight: neither falls */
    float    age;               /* seconds in flight */
} PlayerShot;

enum { PLAYER_SHOT_MAX = 48 };

typedef struct Arsenal {
    WeaponId   current;              /* the weapon in hand (or going down) */
    WeaponId   wanted;               /* the weapon asked for: comes up once 'current' is down */
    bool       owned[WEAPON_COUNT];
    int        ammo[WEAPON_COUNT];   /* shells, rockets, cells */
    float      swap, prev_swap;      /* 0: in hand .. 1: out of view (this tick and the last) */
    bool       lowering;             /* going down (true) or coming up */
    float      trail_clock;          /* seconds until the rockets' next puff of smoke */
    int        fired[WEAPON_COUNT];  /* shots fired this game (turns each muzzle flash) */
    int        blasts;               /* rockets that have gone off (the tests read it) */
    Vec3       last_blast;           /* where the last one went off */
    PlayerShot shots[PLAYER_SHOT_MAX];
} Arsenal;

/* The weapon's name for the HUD (upper case). Static: never freed. */
const char *weapon_name(WeaponId id);

/* The start of a game (and of a life): the shotgun in hand, tune.shells_start
 * shells, nothing else, no shots in flight. The loadout is put on after it
 * (loadout_apply, game/loadout.h). */
void weapons_reset(Arsenal *a);

/* A new level: the weapons and ammo carry over; the shots in flight are gone. */
void weapons_level_start(Arsenal *a);

/* True if 'id' is owned and has ammo. */
bool weapons_usable(const Arsenal *a, WeaponId id);

/* Asks for weapon 'id': false (nothing happens) if it is not usable or is
 * already in hand or on its way. */
bool weapons_select(Arsenal *a, WeaponId id);

/* Gives 'amount' of 'id''s ammo, up to tune.ammo_max: true if any was taken. */
bool weapons_give_ammo(Arsenal *a, WeaponId id, int amount);

/* Gives weapon 'id' (and tune.weapon_ammo of its ammo): true if it was new
 * or the ammo was taken. A new weapon better than the one in hand is
 * switched to, as in Quake. */
bool weapons_give(Arsenal *a, WeaponId id);

/* One tick of the weapons (from combat_tick, before the shotgun's shot):
 * the switching keys and the wheel, the lowering and raising, the rocket
 * launcher and the plasma rifle firing, the empty click, the shots in
 * flight. */
void weapons_tick(struct World *w, const struct Input *in, float dt);

/* The shotgun's trigger (combat.c's shot asks it before firing): true if
 * the shotgun is in hand, up, and has a shell, which it takes (a demo's bot
 * never runs out). */
bool weapons_shotgun_trigger(struct World *w);
