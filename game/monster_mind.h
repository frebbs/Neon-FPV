/* =============================================================================
 * game/monster_mind.h: what the monsters' minds share (inside the rules only)
 *
 * game/monster.c holds the zombie's mind (walking the nav, the blow) and the
 * pieces every kind uses; game/monster_kinds.c (the stalker, the spitter,
 * the brute) and game/monster_drone.c build on them. Nothing outside those
 * three files includes this header: the rest of the game sees monster.h.
 * Every function here changes only the Monster it is given (and the shared
 * Nav3d's flow search); none keeps a pointer.
 * ============================================================================= */
#pragma once

#include "game/monster.h"

/* Enters state 's' (its clock starts again; a brute's stun ends). */
void mind_set_state(Monster *m, MonsterState s);

/* The distance between two points seen from above (y ignored). */
float mind_flat_distance(Vec3 a, Vec3 b);

/* The yaw that looks from 'from' to 'to' (0 north, a quarter turn east). */
float mind_yaw_to(Vec3 from, Vec3 to);

/* A clear line from its eyes to the player's chest ('target': the feet). */
bool mind_sees(const Monster *m, const Level *l, Vec3 target);

/* Turns the body towards yaw 'want', at most its kind's turn rate. */
void mind_turn_towards(Monster *m, float want, float dt);

/* Walks towards 'aim' at its kind's pace (fills 'cmd'). */
void mind_walk_to(Monster *m, Vec3 aim, float dt, MoveCmd *cmd);

/* Its node and the player's on the nav, and its goal (a few times a second). */
void mind_find_way(Monster *m, Nav3d *nav, Vec3 target, float dt);

/* The zombie's CHASE: find the way, walk it; in reach and seeing: begin a
 * blow (state ATTACK, out->swung). Sets m->sees. */
void mind_chase(Monster *m, const Level *l, Nav3d *nav, Vec3 target, Rng *rng, float dt, MoveCmd *cmd,
                MonsterTick *out);

/* The kinds' own minds (game/monster_kinds.c): CHASE with their own move,
 * and the states of those moves. */
void stalker_chase(Monster *m, const Level *l, Nav3d *nav, Vec3 target, Rng *rng, float dt, MoveCmd *cmd,
                   MonsterTick *out);
void stalker_leap(Monster *m, Vec3 target, bool target_alive, float dt, MonsterTick *out);
void spitter_chase(Monster *m, const Level *l, Nav3d *nav, Vec3 target, Rng *rng, float dt, MoveCmd *cmd,
                   MonsterTick *out);
void brute_chase(Monster *m, const Level *l, Nav3d *nav, Vec3 target, Rng *rng, float dt, MoveCmd *cmd,
                 MonsterTick *out);
void brute_charge(Monster *m, Nav3d *nav, Vec3 target, bool target_alive, float dt, MoveCmd *cmd, MonsterTick *out);

/* SHOOT, for the spitter and the drone: face the player, the wind-up, the
 * shot (out->fired), the pause, back to CHASE. */
void mind_shoot(Monster *m, const Level *l, Vec3 target, bool target_alive, float dt, MonsterTick *out);

/* The drone (game/monster_drone.c): its CHASE (keeping its range and
 * choosing to shoot), and its body's own movement (flying, or falling once
 * it dies), in place of pmove_tick. */
void drone_chase(Monster *m, const Level *l, Vec3 target, float dt, MonsterTick *out);
void drone_move(Monster *m, const Level *l, Vec3 target, bool target_alive, Rng *rng, float dt);
