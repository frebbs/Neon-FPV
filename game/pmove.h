/* =============================================================================
 * game/pmove.h: the player's body and how it moves (Quake's movement)
 *
 * STAGE 3 (DESIGN.md): the player is an upright box (tune.player_half_width
 * wide, tune.player_height tall, shorter when crouched) that walks, runs,
 * jumps and falls through the level's brushes, the way the 1990s games
 * moved:
 *   - on the GROUND, friction slows it and the keys accelerate it towards
 *     the wanted speed; velocity follows the slope of the floor;
 *   - in the AIR, gravity pulls it down and the keys can only add a little
 *     speed ACROSS the way it goes (tune.air_speed_cap). That cap is
 *     measured along the wanted direction, not along the velocity, so
 *     steering the view while strafing keeps adding speed: STRAFE-JUMPING;
 *     and the tick it lands, a held jump goes off again before friction
 *     acts: BUNNY-HOPPING;
 *   - a SLIDE MOVE clips the velocity against what it touches (up to four
 *     surfaces in a tick), so it slides along walls and into corners;
 *   - a STEP: blocked on the ground, it tries the same move raised by
 *     tune.step_height, and keeps it if it went further (stairs);
 *     walking off a step down, it is pressed back onto the ground.
 * The traces are brush3d.h's (level_trace).
 *
 * Pure: the same Player, Level and MoveCmd always give the same result. No
 * drawing, no clock, no allocation.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include "render3d/math3d.h"
#include "game/level.h"

/* The player. 'prev_' values are the last tick's, so drawing can go
 * smoothly between ticks. */
typedef struct Player {
    Vec3  pos, prev_pos;        /* the FEET (the middle of the bottom of the box), metres */
    Vec3  vel;                  /* metres per second */
    float yaw, prev_yaw;        /* radians: 0 looks north (+z), a quarter turn east (+x) */
    float pitch, prev_pitch;    /* radians DOWN from level, within +-tune.pitch_limit */
    float eye, prev_eye;        /* the eye's height above the feet: eases on crouching and on steps */
    bool  on_ground;            /* standing on walkable ground (found at the end of the last tick) */
    Vec3  ground_normal;        /* that ground's slope (up when not on ground) */
    int   ground_material;      /* what it is made of (a Material), -1 when in the air */
    bool  crouched;             /* the short box */
    bool  jump_held;            /* JUMP was down last tick (a jump needs a new press, unless tune.jump_hold_repeats) */
    bool  in_lava;              /* touching lava (it will hurt: stage 4) */
    bool  noclip;               /* the Debug cheat: flies through everything */
    bool  noclip_ending;        /* switched off inside a wall: it ends once the box is clear */
    float speed_scale;          /* x the walking speed (the loadout's, game/loadout.h); pmove_spawn keeps it, 0 there gives 1 */
} Player;

/* What the player asks for this tick. */
typedef struct MoveCmd {
    float forward;   /* -1..1: ahead (+) or back (-) along the view's yaw */
    float side;      /* -1..1: right (+) or left (-) */
    bool  jump;      /* held */
    bool  crouch;    /* held */
} MoveCmd;

/* Puts the player standing at 'feet', looking along 'yaw', at rest. The
 * noclip cheat and the speed scale outlive it (a fresh Player's 0 scale
 * becomes 1). */
void pmove_spawn(Player *p, Vec3 feet, float yaw);

/* One tick of walking, jumping and falling through the level. */
void pmove_tick(Player *p, const Level *l, const MoveCmd *cmd, float dt);

/* One tick of free flight through everything (the NOCLIP cheat): along the
 * view, JUMP up, CROUCH down. */
void pmove_fly(Player *p, const MoveCmd *cmd, float dt);

/* The box's half size, and its centre for feet at 'feet', standing or crouched. */
Vec3 pmove_half(bool crouched);
Vec3 pmove_centre(Vec3 feet, bool crouched);

/* The horizontal speed, metres per second (what strafe-jumping raises). */
float pmove_ground_speed(const Player *p);
