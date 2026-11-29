/* =============================================================================
 * game/monster.h: the monsters (stage 4: the shambling zombie)
 *
 * STAGE 4 (DESIGN.md): slow, it walks to the player round the walls and
 * attacks up close. It finds its way with the level's walking map (systems/nav3d.h): when
 * a straight walk to the player is safe it takes it; otherwise it follows
 * the nav's flow field (round walls and crates, up stairs and ramps, over a
 * bridge, never into lava), cutting the corners off the grid's zigzag. It
 * always knows where the player is (it hunts by scent); seeing the player
 * (a line of sight through the brushes) is what a blow needs. Its body is the player's (a Player moved by pmove_tick:
 * the same box, Quake's walking, stepping and falling), driven by a small
 * mind: CHASE (turn towards the player, or round what is in the way, and
 * walk), ATTACK (a wind-up, one blow if the player is still in reach, a
 * pause), PAIN (a stagger when hurt), DYING (it falls) and then lies DEAD
 * until it is cleared away.
 *
 * THE KINDS (decided 2026-11-29, DESIGN.md): the same body and mind, each
 * with its own numbers (monster_stats) and one move of its own:
 *   - the STALKER runs in fast and LEAPS at the player from mid range (a
 *     jump aimed to land on it, hurting once on touching it), then crouches;
 *   - the SPITTER keeps its distance (backs off, comes closer) and SHOOTS
 *     acid in an arc that lands where the player stands;
 *   - the BRUTE is slow and tough, and CHARGES straight along a locked line,
 *     throwing the player (MonsterTick.push) or ending stunned on a wall;
 *   - the DRONE flies (its own movement, not pmove: a small box traced
 *     through the brushes), hovers above the player's eye, keeps its range,
 *     slides sideways round it and SHOOTS bolts; dying, it falls.
 * The minds of the kinds are in game/monster_kinds.c and game/monster_drone.c;
 * game/monster_mind.h is what those files share with this one.
 *
 * Ownership: a Monster is plain data in the World's pool (an 'active' flag,
 * no malloc). Pure: no drawing, no clock; the randomness comes from the
 * caller's Rng.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include "core/rng.h"
#include "render3d/math3d.h"
#include "game/level.h"
#include "game/pmove.h"
#include "game/nav_world.h"

/* What a monster is (decided 2026-11-29: four kinds beside the zombie).
 * Each kind's numbers are its own rows in the tuning; drawing poses each
 * from the same fields (state, state_time, walk). */
typedef enum MonsterKind {
    MONSTER_ZOMBIE,    /* slow, shambles to the player, one heavy blow */
    MONSTER_STALKER,   /* a quick, thin alien: runs in and LEAPS at the player */
    MONSTER_SPITTER,   /* keeps its distance and SHOOTS acid globs (an arc) */
    MONSTER_BRUTE,     /* slow and very tough: CHARGES in a straight line, hits hard */
    MONSTER_DRONE,     /* flies: hovers at eye height, strafes and SHOOTS bolts */
    MONSTER_KIND_COUNT
} MonsterKind;

typedef enum MonsterState {
    MONSTER_CHASE,
    MONSTER_ATTACK,
    MONSTER_LEAP,      /* the stalker in the air, claws out */
    MONSTER_CHARGE,    /* the brute's run: straight on until it hits something */
    MONSTER_SHOOT,     /* the spitter's and the drone's wind-up and shot (struck: the shot left) */
    MONSTER_PAIN,
    MONSTER_DYING,
    MONSTER_DEAD,
} MonsterState;

typedef struct Monster {
    bool         active;        /* in use (the pool's flag); a body stays active until cleared away */
    MonsterKind  kind;
    Player       body;          /* where it is and how it moves (pmove.h); body.yaw is where it faces */
    MonsterState state;
    float        state_time;    /* seconds in this state */
    int          health;
    float        attack_clock;  /* seconds until it may start another attack */
    bool         struck;        /* this attack's blow was dealt (one per swing) */
    float        walk, prev_walk;   /* the walk cycle, radians (drawing swings the legs with it) */
    float        hurt_flash;    /* 0..1 after a hit, fading */
    Vec3         knock;         /* the push of the last hit, m/s, fading */
    float        steer;         /* radians added to the way to the player while going round something */
    float        steer_time;    /* seconds left of that */
    int          node;          /* the nav node it last stood on, -1 none */
    int          player_node;   /* the nav node the player was last found on, -1 none */
    int          goal;          /* the node it is finding its way to (the player's, or the nearest it can reach) */
    int          goal_for;      /* the player's node that goal was chosen for (-1: choose again) */
    float        path_clock;    /* seconds until it asks the nav for the way again */
    Vec3         aim;           /* where it walks to now: the player, or a place on the way (feet) */
    bool         sees;          /* it saw the player this tick */
    float        stuck_clock;   /* seconds since it last checked it was getting anywhere */
    Vec3         stuck_from;    /* where it was then (the drone: unused) */
    /* The kinds' own (game/monster_kinds.c, game/monster_drone.c): */
    float        special_clock; /* seconds until its own move (a leap, a charge, a shot) may start again */
    Vec3         lock_dir;      /* the way a leap or a charge goes, flat, length 1 */
    bool         landed;        /* LEAP: back on the ground (state_time counts the crouch from then) */
    bool         stunned;       /* PAIN: a brute's charge ended on a wall (lasts tune.brute_stun_time) */
    float        strafe;        /* the drone: +1 slides round the player to its right, -1 to its left */
    /* How it was hurt and how it died (set by monster_hurt; read by game/gore.c and the drawing): */
    Vec3         hit_dir;       /* the push of the last hit, flat, length 1 */
    int          hit_damage;    /* that hit's damage */
    bool         hit_new;       /* hit since game/gore.c last looked (it throws the blood) */
    int          death_damage;  /* the killing blow's damage (0: alive) */
    Vec3         death_dir;     /* its push, flat, length 1: the way the body falls or the parts fly */
    MonsterState death_from;    /* the state the blow found it in (a stalker killed mid-leap crumples) */
    bool         gibbed;        /* the blow was over tune.gib_damage: it bursts apart, no body is drawn */
    bool         gore_done;     /* game/gore.c has made this death's splat or burst */
} Monster;

/* One kind's numbers, gathered from the tuning (the zombie's own names, or
 * the kind_* rows): what the minds and the drawing read. */
typedef struct MonsterStats {
    int   health;
    float speed, turn_rate, reach;
    int   damage;
    float windup, recover, cooldown;   /* its attack: a blow, or the shot of a spitter or a drone */
    float pain_time, pain_chance;
    int   points;
    float half_width, height;          /* its box (pellets hit it); the drone's is in the air */
    float eye;                         /* its eyes above its feet (the drone: its middle) */
} MonsterStats;

MonsterStats monster_stats(MonsterKind kind);

enum { MONSTER_MAX = 32 };

/* What one tick of a monster did that the World must know. */
typedef struct MonsterTick {
    int  damage;      /* to deal to the player now (0: none) */
    bool swung;       /* an attack started this tick (a sound) */
    bool leapt;       /* a stalker left the ground at the player (a sound) */
    bool charged;     /* a brute began a charge (a sound) */
    bool fired;       /* a projectile leaves now: the World launches it (game/projectile.h) */
    int  shot_kind;   /* its ProjectileKind */
    Vec3 shot_from;   /* where it starts */
    Vec3 shot_vel;    /* its velocity, m/s */
    Vec3 push;        /* with damage: added to the player's velocity (a brute's charge throws it), m/s */
} MonsterTick;

/* Puts a fresh monster of 'kind' standing at 'feet', facing 'yaw' (a drone
 * rises from there to its hover height). */
void monster_spawn(Monster *m, MonsterKind kind, Vec3 feet, float yaw);

/* One tick: its mind, then its body. 'nav' is the level's (nav_build); it
 * may be NULL (then it walks straight at the player). It is not const: the
 * tick may run the nav's flow search again. 'target' is the player's feet;
 * 'target_alive' false: it stops hunting. Fills 'out'. */
void monster_tick(Monster *m, const Level *l, Nav3d *nav, Vec3 target, bool target_alive, Rng *rng, float dt,
                  MonsterTick *out);

/* A hit from the player: 'amount' damage pushing it along 'dir' (length 1).
 * True if this hit killed it (only once). Hits on a dying or dead one do
 * nothing. Records the hit (hit_dir, hit_damage, hit_new) and the killing
 * blow (death_damage, death_dir, death_from; gibbed when 'amount' reaches
 * the kind's tune.gib_damage). */
bool monster_hurt(Monster *m, int amount, Vec3 dir, Rng *rng);

/* Alive (not dying or dead). */
bool monster_alive(const Monster *m);

/* Done with: a dead body that has lain tune.zombie_corpse_time (the World
 * then frees its place). */
bool monster_gone(const Monster *m);

/* Its box, for the shotgun's pellets. */
void monster_box(const Monster *m, Vec3 *mins, Vec3 *maxs);

/* Keeps living monsters and the player out of each other: pushes
 * overlapping boxes apart sideways, never into a wall. 'player' may be NULL
 * (the player is down: only the monsters). */
void monsters_separate(Monster *monsters, int count, Player *player, const Level *l);
