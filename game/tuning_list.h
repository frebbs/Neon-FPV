/* =============================================================================
 * game/tuning_list.h: the NAME, RANGE and MEANING of every gameplay number
 *
 * Part of the GAME MANIFEST (the lists a game supplies to the kit): the
 * game's OWN numbers. (The engine's numbers, the layout of its menus and
 * screens, are in core/tuning_kit_list.h with defaults; a game changes one
 * by giving it a value in data/tuning.cfg, without listing it here.)
 * The VALUES live in data/tuning.cfg: that file
 * is the one place to change them, for every build. At build time
 * tools/bake_tuning.py reads it and writes <build>/generated/tuning_values.h,
 * which is compiled into the game, so a Release build plays exactly what
 * the file says (and players can't change it afterwards). Debug builds can
 * also re-read the file while playing: F7.
 * The kit reads it as core/tuning.h.
 *
 * Each line here is one number:
 *     TF(name, min, max, "what it means")   a float (a decimal number)
 *     TI(name, min, max, "what it means")   an int  (a whole number)
 *     TFA(name, count, min, max, "what it means", "names of the columns")
 *     TIA(...)                               the same, ONE VALUE PER TYPE:
 *         a row of 'count' numbers, e.g. one per difficulty. In the file:
 *         difficulty_lives = 5 3 3 2   (the columns are named in the comment)
 *         The code reads tune.difficulty_lives[DIFFICULTY_HARD].
 * The code reads it as tune.name. Distances are in game units (the screen
 * is 1920 x 1080), times in seconds, speeds in units per second.
 * min and max are guard rails against typos in the file (the build stops
 * with a message), not design limits.
 *
 * Adding a number: a line here AND a "name = value" line in data/tuning.cfg
 * (the build tells you if one is missing).
 *
 * HOW IT WORKS (an "X-macro"): this file has no #pragma once on purpose. It
 * is #included several times, each time with TF and TI defined differently:
 * tuning.h turns every line into a struct field, tuning.c into a row of the
 * name/range table. One list, several uses.
 * ============================================================================= */

#ifndef TSECTION
#define TSECTION(title)
#endif
#ifndef TFA
#define TFA(name, count, lo, hi, doc, cols)
#endif
#ifndef TIA
#define TIA(name, count, lo, hi, doc, cols)
#endif

TSECTION("The camera and looking")
TF(fov_degrees, 60.0f, 130.0f,
   "the horizontal field of view, degrees")
TF(eye_near, 0.01f, 1.0f,
   "nothing nearer the eye than this is drawn, metres")
TF(mouse_sensitivity, 0.0001f, 0.02f,
   "radians the view turns per pixel the mouse moves")
TF(look_turn_rate, 0.1f, 10.0f,
   "how fast the arrow keys and the right stick turn the view, radians per second")
TF(pitch_limit, 0.5f, 1.57f,
   "the furthest the view looks up or down from level, radians")

TSECTION("The player's body")
TF(player_half_width, 0.1f, 2.0f,
   "half the width of the player's box, metres (the box is square seen from above)")
TF(player_height, 0.5f, 4.0f,
   "the player's box standing, metres")
TF(crouch_height, 0.3f, 4.0f,
   "the player's box crouched, metres")
TF(eye_height, 0.2f, 4.0f,
   "the eye above the feet standing, metres")
TF(crouch_eye_height, 0.1f, 4.0f,
   "the eye above the feet crouched, metres")
TF(eye_ease_speed, 0.1f, 50.0f,
   "how fast the eye moves to its height after a step or a crouch, metres per second")

TSECTION("Moving (Quake's movement)")
TF(move_speed, 0.5f, 40.0f,
   "running speed on the ground, metres per second")
TF(crouch_speed, 0.1f, 40.0f,
   "speed crouched, metres per second")
TF(ground_accelerate, 0.1f, 100.0f,
   "how hard the keys push on the ground (x the speed asked for, per second)")
TF(friction, 0.0f, 50.0f,
   "ground friction: the share of the speed lost per second")
TF(stop_speed, 0.0f, 20.0f,
   "below this speed friction acts as if at this speed, so a slow player stops soon, metres per second")
TF(air_accelerate, 0.0f, 100.0f,
   "how hard the keys push in the air (x the speed asked for, per second)")
TF(air_speed_cap, 0.0f, 40.0f,
   "in the air the keys only add speed until the share along the way asked for reaches this, metres per second (small: strafe-jumping)")
TF(gravity, 0.0f, 100.0f,
   "metres per second per second")
TF(jump_speed, 0.0f, 40.0f,
   "upward speed of a jump, metres per second (height = speed squared / 2 gravity)")
TI(jump_hold_repeats, 0, 1,
   "1: holding JUMP jumps again on landing (easy bunny-hopping); 0: every jump needs a new press")
TF(step_height, 0.0f, 2.0f,
   "the highest step walked up without jumping, metres")
TF(max_slope_degrees, 0.0f, 89.0f,
   "the steepest floor that can be stood on, degrees from level")
TF(fall_reset_depth, 1.0f, 1000.0f,
   "falling this far below the start puts the player back at the start, metres")

TSECTION("Free flight (the Debug NOCLIP cheat)")
TF(fly_speed, 0.5f, 60.0f,
   "top speed of the flying eye, metres per second")
TF(fly_response, 0.5f, 60.0f,
   "how quickly the flying eye reaches the speed the keys ask for, per second")

TSECTION("The player's health and armour (Quake's rules)")
TI(player_health, 1, 1000,
   "health at the start and after a respawn")
TI(health_max, 1, 1000,
   "a health pickup heals up to this")
TFA(armour_absorb, 3, 0.0f, 1.0f, "the share of damage each armour takes", "green yellow red")
TIA(armour_amount, 3, 0, 1000, "armour points of each armour pickup", "green yellow red")
TI(lava_damage, 0, 1000,
   "damage the lava does each time it hurts")
TF(lava_interval, 0.01f, 10.0f,
   "seconds between two hurts of the lava")
TF(hurt_flash_fade, 0.1f, 20.0f,
   "how fast the red flash after damage fades, per second")
TF(pickup_flash_fade, 0.1f, 20.0f,
   "how fast the flash after a pickup fades, per second")
TF(dead_eye_height, 0.05f, 2.0f,
   "the eye above the feet of a player who is down, metres")
TF(death_time, 0.1f, 20.0f,
   "seconds after dying before the player comes back (or the game ends)")
TF(respawn_protection, 0.0f, 20.0f,
   "seconds a player who has just come back takes no damage")

TSECTION("The shotgun")
TI(shotgun_pellets, 1, 32,
   "pellets in one shot")
TF(shotgun_spread, 0.0f, 0.5f,
   "how far a pellet may stray from the aim, radians")
TI(shotgun_pellet_damage, 0, 1000,
   "damage of one pellet")
TF(shotgun_range, 1.0f, 1000.0f,
   "pellets go no further, metres")
TF(shotgun_refire, 0.05f, 5.0f,
   "seconds between two shots")
TF(shotgun_kick_fade, 0.1f, 50.0f,
   "how fast the gun's recoil settles, per second")
TF(shotgun_flash_time, 0.0f, 1.0f,
   "seconds the muzzle flash shows")

TSECTION("Pickups")
TI(pickup_health, 1, 1000,
   "health one health pickup gives")
TF(pickup_respawn, 0.0f, 600.0f,
   "seconds before a taken pickup comes back (0: never)")
TF(pickup_radius, 0.05f, 5.0f,
   "the player takes a pickup this near its middle (sideways), metres")
TF(pickup_height, 0.05f, 5.0f,
   "how tall a pickup stands for touching, metres")

TSECTION("The zombie")
TI(zombie_health, 1, 10000,
   "health of a zombie")
TF(zombie_speed, 0.1f, 20.0f,
   "how fast a zombie walks, metres per second")
TF(zombie_turn_rate, 0.1f, 30.0f,
   "how fast a zombie turns, radians per second")
TF(zombie_reach, 0.1f, 10.0f,
   "a zombie attacks a player this near (between the boxes' middles, sideways), metres")
TF(zombie_windup, 0.05f, 5.0f,
   "seconds from the start of a swing to the blow")
TF(zombie_recover, 0.05f, 5.0f,
   "seconds after the blow before it walks on")
TI(zombie_damage, 0, 1000,
   "damage of one blow")
TF(zombie_attack_cooldown, 0.0f, 10.0f,
   "seconds from one attack to the next at the earliest")
TF(zombie_pain_time, 0.0f, 5.0f,
   "seconds a hit zombie staggers")
TF(zombie_pain_chance, 0.0f, 1.0f,
   "the chance a hit makes it stagger")
TF(zombie_knockback, 0.0f, 50.0f,
   "push of a hit, metres per second per point of damage")
TF(zombie_dying_time, 0.1f, 10.0f,
   "seconds a zombie takes to fall")
TF(zombie_corpse_time, 0.0f, 60.0f,
   "seconds a body lies before it is cleared away")
TF(zombie_return_time, 0.0f, 120.0f,
   "seconds after a zombie's body is cleared away before another rises")
TF(zombie_spawn_distance, 0.0f, 200.0f,
   "a zombie rises no nearer the player than this, metres")
TI(zombie_points, 0, 100000,
   "points for a zombie")


TSECTION("The zombie's way and walk")
TF(zombie_max_drop, 0.0f, 50.0f,
   "a zombie walks off a ledge this high at most, metres (no higher: it goes round)")
TF(zombie_edge_cost, 0.0f, 20.0f,
   "a zombie counts each metre along an edge (a wall's foot, a pit's rim, a bridge's side) as 1 + this, so it keeps to the middle")
TF(zombie_repath, 0.02f, 5.0f,
   "seconds between two looks for the way to the player")
TF(zombie_goal_slack, 0.0f, 1.0f,
   "a monster heads for where the player was until the player has moved more than this share of the distance between them (0: every move; far monsters then ask for fewer new searches of the walking map)")
TF(zombie_stuck_time, 0.1f, 10.0f,
   "a zombie that has hardly moved for this many seconds veers aside")
TF(zombie_veer, 0.0f, 3.0f,
   "how far it veers from its way when stuck, radians")
TF(zombie_veer_time, 0.0f, 10.0f,
   "seconds it veers")
TF(zombie_lurch, 0.0f, 1.0f,
   "how much its pace swells and drops with its stride (0: a steady walk)")
TF(zombie_turn_slow, 0.0f, 1.0f,
   "how much slower it walks while facing away from where it goes (1: it stops to turn)")
TF(zombie_stride, 0.1f, 20.0f,
   "its walk cycle, radians per metre walked (the legs swing with it)")
TF(zombie_flash_fade, 0.1f, 50.0f,
   "how fast a hit zombie's flash and recoil fade, per second")

TSECTION("The monster kinds (the zombie's numbers are above)")
TIA(kind_health, 4, 1, 100000, "health of each kind", "stalker spitter brute drone")
TFA(kind_speed, 4, 0.1f, 10.0f, "how fast each kind walks (the drone: flies), metres per second (at most the player's move_speed)", "stalker spitter brute drone")
TFA(kind_turn_rate, 4, 0.1f, 30.0f, "how fast each kind turns, radians per second", "stalker spitter brute drone")
TFA(kind_reach, 4, 0.0f, 10.0f, "each kind strikes a player this near, metres (0: it never strikes up close)", "stalker spitter brute drone")
TIA(kind_damage, 4, 0, 1000, "damage of each kind's blow up close", "stalker spitter brute drone")
TFA(kind_windup, 4, 0.05f, 5.0f, "seconds from the start of each kind's attack (a blow or a shot) until it lands or leaves", "stalker spitter brute drone")
TFA(kind_recover, 4, 0.05f, 5.0f, "seconds each kind stands after its blow or shot", "stalker spitter brute drone")
TFA(kind_cooldown, 4, 0.0f, 10.0f, "seconds from one attack of each kind to the next (a shot or a blow)", "stalker spitter brute drone")
TFA(kind_pain_time, 4, 0.0f, 5.0f, "seconds a hit monster of each kind staggers", "stalker spitter brute drone")
TFA(kind_pain_chance, 4, 0.0f, 1.0f, "the chance a hit staggers each kind", "stalker spitter brute drone")
TIA(kind_points, 4, 0, 100000, "points for each kind", "stalker spitter brute drone")
TFA(kind_box_half_width, 4, 0.05f, 2.0f, "half the width of each kind's box (what pellets hit), metres", "stalker spitter brute drone")
TFA(kind_box_height, 4, 0.1f, 4.0f, "how tall each kind's box is, metres", "stalker spitter brute drone")
TF(stalker_leap_min, 0.0f, 30.0f,
   "a stalker leaps at a player at least this far away, metres")
TF(stalker_leap_max, 0.0f, 30.0f,
   "and at most this far")
TF(stalker_leap_speed, 1.0f, 40.0f,
   "how fast a stalker's leap goes sideways, metres per second")
TF(stalker_leap_up_max, 0.0f, 30.0f,
   "a stalker's leap rises at most this fast, metres per second")
TI(stalker_leap_damage, 0, 1000,
   "damage when a leaping stalker lands on the player (once a leap)")
TF(stalker_leap_cooldown, 0.0f, 20.0f,
   "seconds after a leap before a stalker leaps again")
TF(stalker_land_time, 0.0f, 5.0f,
   "seconds a stalker crouches after it lands")
TF(spitter_near, 0.0f, 50.0f,
   "a spitter backs off from a player nearer than this, metres")
TF(spitter_far, 0.0f, 80.0f,
   "a spitter comes closer to a player further than this (and shoots within it), metres")
TF(brute_charge_min, 0.0f, 50.0f,
   "a brute charges a player at least this far away, metres")
TF(brute_charge_max, 0.0f, 80.0f,
   "and at most this far")
TF(brute_charge_speed, 1.0f, 10.0f,
   "how fast a brute charges, metres per second (at most the player's move_speed)")
TF(brute_charge_time, 0.1f, 10.0f,
   "a brute's charge lasts at most this many seconds")
TI(brute_charge_damage, 0, 1000,
   "damage when a charging brute hits the player")
TF(brute_charge_push, 0.0f, 50.0f,
   "how hard a charging brute throws the player along its run, metres per second")
TF(brute_charge_lift, 0.0f, 50.0f,
   "and upwards, metres per second")
TF(brute_charge_cooldown, 0.0f, 30.0f,
   "seconds after a charge before a brute charges again")
TF(brute_stun_time, 0.0f, 10.0f,
   "seconds a brute stands stunned after charging into a wall")
TF(drone_height, -5.0f, 20.0f,
   "a drone hovers this far above the player's eye, metres")
TF(drone_bob, 0.0f, 5.0f,
   "how far a drone bobs up and down, metres")
TF(drone_bob_rate, 0.0f, 20.0f,
   "how fast it bobs, radians per second")
TF(drone_near, 0.0f, 50.0f,
   "a drone keeps at least this far from the player (sideways), metres")
TF(drone_far, 0.0f, 80.0f,
   "and at most this far (and shoots within it, and a half again)")
TF(drone_strafe, 0.0f, 20.0f,
   "how fast a drone slides sideways round the player, metres per second")
TF(drone_strafe_time, 0.1f, 20.0f,
   "every this many seconds a drone may turn its slide the other way")
TF(drone_follow, 0.0f, 20.0f,
   "how hard a drone steers back to its place, per second (metres per second for each metre off)")
TF(drone_accel, 0.0f, 50.0f,
   "how quickly a drone's speed follows what it wants, per second")
TF(drone_fall_drag, 0.0f, 20.0f,
   "the share of its sideways speed a falling (dead) drone loses per second")

TSECTION("The monsters' shots")
TFA(projectile_speed, 2, 0.5f, 100.0f, "how fast each shot flies (the acid: sideways, it arcs to land on the player), metres per second", "acid bolt")
TFA(projectile_gravity, 2, 0.0f, 100.0f, "how hard each shot falls, metres per second per second", "acid bolt")
TIA(projectile_damage, 2, 0, 1000, "damage of each shot that hits the player", "acid bolt")
TF(projectile_life, 0.1f, 30.0f,
   "a shot that has hit nothing in this many seconds is gone")

TSECTION("What is seen of the fight (effects, the gun in view, pickups, the HUD)")
TFA(effect_life, 10, 0.01f, 10.0f, "seconds each kind of effect lasts (at most; some go sooner)", "spark puff blood ember fireball smoke flame debris shockwave glint")
TFA(effect_speed, 10, 0.0f, 50.0f, "how fast each kind is thrown out, metres per second (at most)", "spark puff blood ember fireball smoke flame debris shockwave glint")
TFA(effect_size, 10, 0.001f, 20.0f, "how big each kind is, metres", "spark puff blood ember fireball smoke flame debris shockwave glint")
TFA(effect_gravity, 10, -50.0f, 100.0f, "how hard each kind falls, metres per second per second (below 0: it rises)", "spark puff blood ember fireball smoke flame debris shockwave glint")
TFA(effect_drag, 10, 0.0f, 50.0f, "the share of its speed each kind loses per second in the air", "spark puff blood ember fireball smoke flame debris shockwave glint")
TF(smoke_opacity, 0.0f, 1.0f, "how solid a blast's smoke is when new, 0..1 (it thins to nothing as it rises)")
TF(dust_opacity, 0.0f, 1.0f, "how solid a strike's puff of dust is when new, 0..1 (it thins to nothing)")
TF(tracer_time, 0.0f, 1.0f,
   "seconds the pellets' tracers show after a shot")
TF(tracer_width, 0.0001f, 0.05f,
   "half the width of a pellet's tracer as seen, radians (the same near and far)")
TF(viewmodel_bob, 0.0f, 0.1f,
   "how far the gun in view bobs at full running speed, metres")
TF(viewmodel_bob_rate, 0.0f, 40.0f,
   "how fast the gun in view bobs while walking, radians per second")
TF(viewmodel_kick_back, 0.0f, 0.2f,
   "how far the gun in view jumps back at a shot, metres")
TF(viewmodel_kick_pitch, 0.0f, 1.5f,
   "how far the gun in view tips up at a shot, radians")
TF(muzzle_light_radius, 0.0f, 50.0f,
   "how far the muzzle flash lights, metres")
TF(muzzle_light_strength, 0.0f, 20.0f,
   "how bright the muzzle flash's light is (1: as a lamp)")
TF(pickup_spin, 0.0f, 20.0f,
   "how fast a pickup turns, radians per second")
TF(pickup_bob, 0.0f, 1.0f,
   "how far a pickup bobs up and down, metres")
TF(pickup_bob_rate, 0.0f, 20.0f,
   "how fast a pickup bobs, radians per second")
TF(exit_pulse_rate, 0.0f, 30.0f,
   "how fast an exit pad's glow pulses, radians per second")
TF(exit_rise_rate, 0.0f, 5.0f,
   "how many times a second each ring of light rises up an exit's column")
TF(exit_column_height, 0.1f, 10.0f,
   "how high the rings of light rise above an exit pad, metres")
TF(exit_light_radius, 0.0f, 50.0f,
   "how far an exit pad lights, metres (0: no light)")
TF(exit_light_strength, 0.0f, 20.0f,
   "how bright an exit pad's light is (1: as a lamp)")
TF(projectile_light_radius, 0.0f, 50.0f,
   "how far a monster's shot in flight lights, metres (0: no light)")
TF(projectile_light_strength, 0.0f, 20.0f,
   "how bright a monster's shot's light is (1: as a lamp)")
TF(spitter_swell_time, 0.01f, 5.0f,
   "seconds the spitter's acid sac takes to swell to full as it winds up a shot (drawing only)")
TF(drone_glow_time, 0.01f, 5.0f,
   "seconds the drone's eye takes to burn to full as it winds up a shot (drawing only)")
TF(drone_tilt, 0.0f, 1.0f,
   "how far a drone tilts into its motion, radians per metre per second")
TF(hurt_vignette, 0.0f, 1.0f,
   "how strong the red at the screen's edges is after damage (0..1)")

TSECTION("The scene")
TF(fog_density, 0.0f, 1.0f,
   "how thick the fog is, per metre (0 = none)")

TSECTION("HUD")
TF(crosshair_gap, 0.0f, 100.0f,
   "the gap in the middle of the crosshair, units from its centre")
TF(crosshair_length, 1.0f, 200.0f,
   "length of each of the crosshair's four strokes, units")
TF(crosshair_width, 0.5f, 20.0f,
   "width of the crosshair's strokes, units")

TSECTION("The template's leftovers, the menus' backdrop, feel (the loadouts: at the end)")
TI(combo_max, 1, 99,
   "highest combo multiplier (pod and head points are multiplied by it)")
TF(player_tilt_angle, 0.0f, 1.5f,
   "how far it leans at full sideways speed, radians")
TF(trauma_decay, 0.0f, 10.0f,
   "how fast screen shake (trauma) fades, per second")
TF(shake_max, 0.0f, 100.0f,
   "the furthest full shake moves the screen, units")
TF(hud_large_scale, 0.0f, 5.0f,
   "HUD text scale with the LARGE HUD setting")
TF(backdrop_mote_speed, 0.0f, 200.0f,
   "how fast the backdrop motes rise, units per second (x 0.4..1.4)")
TF(backdrop_mote_sway, 0.0f, 200.0f,
   "how far the motes sway sideways, units")
TF(backdrop_mote_size, 0.0f, 100.0f,
   "mote size, units (x 0.5..1.5)")
TF(backdrop_mote_alpha, 0.0f, 2.0f,
   "mote brightness")
TF(backdrop_mote_margin, 0.0f, 400.0f,
   "motes start and end this far outside the screen, units")
TF(backdrop_field_strength, 0.0f, 1.0f,
   "the backdrop behind the play field, x the menus' (1 = the same)")
TF(firefly_size, 0.0f, 100.0f,
   "a backdrop firefly's glow size, units")
TF(firefly_alpha, 0.0f, 3.0f,
   "a firefly's brightness at the peak of its blink")
TF(firefly_wander, 0.0f, 400.0f,
   "how far a firefly wanders from its home spot, units")
TF(firefly_wander_speed, 0.0f, 5.0f,
   "how fast fireflies wander (radians per second of their wander loops)")
TF(firefly_blink_rate, 0.0f, 5.0f,
   "firefly blinks per second, on average")
TF(spore_fall_speed, 0.0f, 300.0f,
   "how fast the streams of falling spores come down, units per second")
TF(spore_stream_width, 0.0f, 400.0f,
   "how wide a stream of falling spores is, units")
TF(spore_size, 0.0f, 100.0f,
   "a falling spore's size, units")
TF(spore_alpha, 0.0f, 2.0f,
   "a falling spore's brightness")
TF(title_cam_period, 1.0f, 600.0f,
   "the title backdrop: seconds the camera takes to glide down the hangar and back")
TF(title_cam_sway, 0.0f, 1.5f,
   "the title backdrop: how far the camera turns either way as it glides, radians")
TF(title_scene_dim, 0.0f, 1.0f,
   "the title backdrop: how much the hangar is darkened under the menus (0 = not at all)")
TF(vector_line_width, 0.5f, 20.0f,
   "line width of the vector shapes (GRAPHICS = VECTORS), units")

/* ---- The campaign (game/campaign.c, the HUD's banners) ---------------------- */
TF(exit_radius, 0.2f, 10.0f,
   "how near a level's exit pad the player's feet must come to leave the level, metres")
TI(level_bonus, 0, 100000,
   "points for finishing a level (x the difficulty's multiplier)")
TF(level_banner_time, 0.0f, 30.0f,
   "seconds the level's number and name stay on the HUD at its start")

/* ---- The objective (game/objective.c, game/objective_draw.c, game/hud_objective.c) ---- */
TF(terminal_use_range, 0.5f, 6.0f,
   "how near the eye must be to a terminal's screen for USE to work, metres")
TF(terminal_use_angle, 0.05f, 1.5f,
   "how far off the middle of the view a terminal's screen may be for USE to work, radians")
TF(objective_message_time, 0.5f, 20.0f,
   "seconds a message of the objective (RELAY ONLINE, EXIT LOCKED) stays on the HUD")
TF(exit_field_height, 0.5f, 10.0f,
   "how tall the force field over a locked exit is, metres")
TF(terminal_light_radius, 0.0f, 20.0f,
   "how far a terminal's screen lights round it, metres (0: no light)")
TF(terminal_light_strength, 0.0f, 10.0f,
   "how bright a terminal's light is")
TF(beacon_light_radius, 0.0f, 120.0f,
   "how far the lit beacon lights round it, metres")
TF(beacon_light_strength, 0.0f, 20.0f,
   "how bright the lit beacon's light is")
TF(beacon_sweep_rate, 0.0f, 10.0f,
   "how fast the lit beacon's beams sweep round, radians per second")
TF(beacon_beam_length, 0.0f, 60.0f,
   "how long the lit beacon's beams are, metres")
/* ---- Rendering: sun shadows and the air (render3d/depth3d.h, game/scene3d.c) ---- */
TI(shadow_map_size, 0, 8192,
   "the sun's shadow map, texels a side (0 = no shadows; 4096 is sharp, 2048 cheaper)")
TF(shadow_range, 5.0f, 500.0f,
   "how far round the eye the sun's shadows reach, metres (the map is twice this wide)")
TF(shadow_far_range, 5.0f, 1000.0f,
   "how far round the eye the softer far shadows reach, metres (beyond: no shadow)")
TF(shadow_depth, 5.0f, 2000.0f,
   "how far the shadow map reaches towards and away from the sun from its middle, metres")
TF(shadow_normal_bias, 0.0f, 1.0f,
   "metres a point is moved out along its face before the shadow test (more: no speckles, less: no gaps)")
TF(shadow_slope_bias, 0.0f, 20.0f,
   "the shadow pass's depth bias, scaled by a face's slope to the sun")
TF(shadow_strength, 0.0f, 1.0f,
   "how much of the sun's light a shadow takes away (1 = all of it)")
TF(cloud_speed, 0.0f, 200.0f,
   "how fast the clouds of a planet's sky drift, metres a second")
TF(cloud_cover, 0.0f, 1.0f,
   "how much of a planet's sky the clouds cover (0 = none)")
TF(fog_falloff, 0.0f, 1.0f,
   "how fast the fog thins with height, per metre (0 = as thick at every height)")
TF(sun_scatter, 0.0f, 4.0f,
   "how much the fog glows with the sun's colour, looking towards the sun")
/* ---- Blasts, barrels and fires (game/explosion.c, game/barrel.c, game/effects_draw.c) ---- */
TF(blast_self_share, 0.0f, 1.0f,
   "the share of the damage the player takes from their own blast")
TF(blast_push, 0.0f, 60.0f,
   "how hard a blast throws the player at its heart, metres per second")
TF(blast_shake, 0.0f, 1.0f,
   "the screen shake of a blast at the player's feet (0..1)")
TF(blast_shake_range, 0.1f, 200.0f,
   "how far away a blast still shakes the screen, metres")
TI(blast_fireballs, 0, 64,
   "fireballs a blast throws out (besides the big one at its heart)")
TI(blast_smoke, 0, 64,
   "puffs of smoke a blast leaves")
TI(blast_debris, 0, 64,
   "hot chunks a blast throws out")
TI(blast_sparks, 0, 128,
   "sparks a blast throws out (half as many embers)")
TF(blast_ring_reach, 0.0f, 4.0f,
   "how far the shock ring runs along the floor, times the blast's radius")
TF(blast_light_radius, 0.0f, 60.0f,
   "how far a blast's flash lights, times its radius / 6")
TF(blast_light_strength, 0.0f, 50.0f,
   "how bright a blast's flash is at its start")
TF(blast_light_time, 0.01f, 5.0f,
   "seconds a blast's flash takes to fade")
TI(barrel_health, 1, 1000,
   "the damage a barrel takes before it goes off")
TF(barrel_half_width, 0.05f, 2.0f,
   "a barrel's half width, metres")
TF(barrel_height, 0.1f, 4.0f,
   "a barrel's height, metres")
TF(barrel_shot_fuse, 0.0f, 5.0f,
   "seconds from a barrel's last hit to its blast")
TF(barrel_chain_delay, 0.0f, 5.0f,
   "seconds from a blast to a barrel beside it going off (more the farther it was)")
TF(barrel_blast_radius, 0.1f, 30.0f,
   "how far a barrel's blast reaches, metres")
TF(barrel_blast_damage, 0.0f, 500.0f,
   "a barrel's blast's damage at its heart")
TF(brazier_height, 0.0f, 3.0f,
   "how high a brazier's flames start above the floor, metres")
TI(lava_vents, 0, 8,
   "fires burning along each lava brush (where there is open air above it)")
TF(fire_flame_interval, 0.005f, 2.0f,
   "seconds between a fire's flames")
TF(fire_smoke_interval, 0.01f, 5.0f,
   "seconds between a fire's puffs of smoke")
TF(fire_active_range, 1.0f, 500.0f,
   "fires farther than this from the player make no flames, metres")
TF(fire_light_radius, 0.0f, 40.0f,
   "how far a fire's flickering light reaches, metres")
TF(fire_light_strength, 0.0f, 20.0f,
   "how bright a fire's light is")
/* ---- Alien flora (game/flora_draw.c) ----------------------------------------- */
TF(flora_draw_distance, 5.0f, 1000.0f,
   "trees farther than this from the eye are not drawn, metres (the fog hides them)")
TF(flora_detail_distance, 0.0f, 1000.0f,
   "trees and plants nearer than this get full detail, metres; farther ones fewer faces")
TF(flora_plant_distance, 0.0f, 1000.0f,
   "plants and the stones round rocks farther than this are not drawn, metres")
TF(flora_sway, 0.0f, 10.0f,
   "how far the wind sways trees and plants (1 = a gentle breeze)")
TF(flora_flutter, 0.0f, 10.0f,
   "how much leaves bob up and down in the wind (1 = gently)")
/* ---- Deaths, gibs and gore (game/gore.c, game/gibs.c, game/decals.c, the monsters' drawing) ---- */
TIA(gib_damage, 5, 1, 100000, "a killing blow of at least this much damage bursts the body apart, per kind", "zombie stalker spitter brute drone")
TI(gib_chunks, 0, 32, "small chunks in a burst, beside the head, torso and limbs")
TI(gib_drops, 0, 64, "drops of blood thrown out by a burst")
TF(gib_speed, 0.0f, 50.0f, "how fast a burst throws its parts out every way, metres per second (at most)")
TF(gib_push, 0.0f, 50.0f, "how fast the blow carries the parts on along its way, metres per second")
TF(gib_up, 0.0f, 50.0f, "how fast the parts are thrown up, metres per second")
TF(gib_spin, 0.0f, 100.0f, "how fast the parts tumble, radians per second (at most)")
TF(gib_bounce, 0.0f, 1.0f, "the share of its speed into a surface a part bounces back with")
TF(gib_friction, 0.0f, 1.0f, "the share of its speed a part keeps after each strike")
TF(gib_rest_speed, 0.0f, 10.0f, "slower than this on a floor, a part comes to rest, metres per second")
TF(gib_life, 0.1f, 120.0f, "seconds a part lies before it is gone (it shrinks away at the end)")
TF(gib_drop_life, 0.1f, 30.0f, "seconds a drop of blood may fly before it is gone")
TF(gib_trace_half, 0.001f, 1.0f, "a part's box against the walls is at most this half size, metres")
TF(gib_shake, 0.0f, 2.0f, "screen shake (trauma) of a body bursting")
TI(gore_drops_max, 0, 64, "drops of blood a hit throws out, at most")
TI(gore_damage_per_drop, 1, 1000, "a hit throws one drop, and one more for each this much damage")
TF(gore_drop_speed, 0.0f, 50.0f, "how fast a hit throws its drops, metres per second (at most)")
TF(gore_wall_reach, 0.0f, 20.0f, "a wall this near behind a hit monster, along the shot, gets a splat, metres")
TF(decal_life, 0.1f, 600.0f, "seconds a splat stays on a floor or a wall")
TF(decal_size, 0.01f, 5.0f, "how big the splat under a fallen body is, metres from its middle")
TF(decal_hit_size, 0.01f, 5.0f, "how big a splat on the wall behind a hit is, metres (more for a bigger hit)")
TF(decal_drop_size, 0.01f, 1.0f, "how big the splat of one drop is, metres")
TF(death_land_share, 0.1f, 1.0f, "the share of the dying time at which a falling body strikes the floor (then it bounces and settles)")
TF(death_bounce, 0.0f, 1.0f, "how high a fallen body bounces once, metres")
TF(death_twist, 0.0f, 3.0f, "how far a body turns towards a push from the side as it falls, radians")
TF(flinch_angle, 0.0f, 1.5f, "how far a hit rocks a monster back, radians (every hit, fading with its flash)")
TF(brute_thud_shake, 0.0f, 2.0f, "screen shake (trauma) of a brute's body striking the floor")
TF(drone_spin_rate, 0.0f, 100.0f, "how fast a dying drone spins as it falls, radians per second")
TF(drone_trail_chance, 0.0f, 1.0f, "the chance each tick a falling drone sheds a spark (and a puff of smoke)")
/* ---- The weapons and their ammo (game/weapons.c, game/pickup.c) ------------- */
TSECTION("Weapons and ammo")
TI(shells_start, 0, 1000,
   "shells the shotgun holds after a reset, before the loadout's own (loadout_shells) is put on")
TIA(ammo_max, 3, 0, 10000, "the most ammo the player can carry", "shells rockets cells")
TIA(ammo_pickup, 3, 0, 10000, "ammo one ammo pickup gives", "shells rockets cells")
TIA(weapon_ammo, 3, 0, 10000, "ammo that comes with a weapon picked up", "shotgun rockets plasma")
TF(rocket_speed, 1.0f, 200.0f,
   "how fast a rocket flies, metres per second")
TF(rocket_refire, 0.05f, 5.0f,
   "seconds between two rockets")
TF(rocket_life, 0.1f, 60.0f,
   "seconds a rocket flies before it is gone (it met nothing)")
TF(rocket_radius, 0.1f, 50.0f,
   "how far a rocket's blast reaches, metres")
TI(rocket_damage, 0, 10000,
   "a rocket's blast damage at its heart")
TI(rocket_hit_damage, 0, 10000,
   "extra damage to a monster a rocket strikes directly")
TF(rocket_blast_back, 0.0f, 2.0f,
   "the blast goes off this far back along the rocket's way from what it struck, metres")
TF(rocket_trail_interval, 0.005f, 1.0f,
   "seconds between two puffs of a rocket's smoke trail")
TF(rocket_trail_delay, 0.0f, 2.0f,
   "seconds a rocket flies before its smoke starts (none in the player's face)")
TF(plasma_speed, 1.0f, 400.0f,
   "how fast a plasma bolt flies, metres per second")
TF(plasma_refire, 0.02f, 5.0f,
   "seconds between two plasma bolts")
TF(plasma_life, 0.1f, 60.0f,
   "seconds a plasma bolt flies before it is gone")
TI(plasma_damage, 0, 10000,
   "a plasma bolt's damage")
TF(shot_start_drop, 0.0f, 1.0f,
   "how far below the eye rockets and bolts start, metres")
TF(weapon_lower_time, 0.0f, 3.0f,
   "seconds the weapon in hand takes to go down when another is chosen")
TF(weapon_raise_time, 0.0f, 3.0f,
   "seconds the chosen weapon takes to come up")
TF(empty_click_delay, 0.0f, 5.0f,
   "seconds between two clicks of a weapon with no ammo")
TFA(weapon_kick, 3, 0.0f, 2.0f, "how hard each weapon kicks the gun in view (1: the shotgun)", "shotgun rockets plasma")
TFA(weapon_shake, 3, 0.0f, 2.0f, "the screen shake of each weapon's shot", "shotgun rockets plasma")
TF(weapon_swap_drop, 0.0f, 1.0f,
   "how far the gun in view goes down while weapons are changed, metres")
TF(rocket_light_radius, 0.0f, 50.0f,
   "how far a rocket's flame lights, metres")
TF(rocket_light_strength, 0.0f, 20.0f,
   "how bright a rocket's flame is (1: as a lamp)")
TF(plasma_light_radius, 0.0f, 50.0f,
   "how far a plasma bolt lights, metres")
TF(plasma_light_strength, 0.0f, 20.0f,
   "how bright a plasma bolt's light is (1: as a lamp)")
TF(plasma_bolt_size, 0.01f, 1.0f,
   "a plasma bolt's size as drawn, metres")
/* ---- The loadouts of the launch screen (game/ship.c, game/loadout.c) ------------- */
TSECTION("Loadouts")
TIA(loadout_weapon, 3, 0, 2, "the weapon in hand at the start of a run and of a life, per loadout (0 the shotgun, 1 the rocket launcher, 2 the plasma rifle; the shotgun is always held too)", "trooper demolition scout")
TIA(loadout_weapon_ammo, 3, 0, 10000, "that weapon's ammo at the start (up to its ammo_max; unused for the shotgun, which has loadout_shells)", "trooper demolition scout")
TIA(loadout_shells, 3, 0, 10000, "the shotgun's shells at the start (up to its ammo_max)", "trooper demolition scout")
TFA(loadout_health, 3, 0.1f, 4.0f, "x player_health at the start, and x health_max, the most a health pickup heals to", "trooper demolition scout")
TIA(loadout_armour, 3, 0, 1000, "armour points worn at the start (0: none)", "trooper demolition scout")
TIA(loadout_armour_type, 3, 0, 2, "the kind of that armour (0 green, 1 yellow, 2 red: armour_absorb)", "trooper demolition scout")
TFA(loadout_speed, 3, 0.3f, 3.0f, "x the walking and running speed (move_speed, crouch_speed)", "trooper demolition scout")
TIA(loadout_unlock_level, 3, 0, 99, "the campaign level (from 1) whose exit opens the loadout (0: the first game started; the trooper is always open)", "trooper demolition scout")


/* ---- Doors and keycards (game/door.c, game/door_draw.c) ---- */
TSECTION("Doors and keycards")
TF(door_trigger_range, 0.2f, 20.0f,
   "how near a door's slab someone who may pass it must come for it to open, metres")
TF(door_lock_range, 0.1f, 10.0f,
   "how near a locked door the player must come, without its key, to be told which key it needs, metres")
TF(door_speed, 0.1f, 50.0f,
   "how fast a door slides open or shut, metres per second")
TF(door_hold_time, 0.0f, 60.0f,
   "seconds a door stays open after the last one near it has gone")
TF(door_message_time, 0.5f, 20.0f,
   "seconds a door's message (YOU NEED THE BLUE KEY, BLUE KEY) stays on the HUD")
TF(keycard_spin_rate, 0.0f, 20.0f,
   "how fast a keycard lying in the level turns, radians per second")
TF(keycard_light_radius, 0.0f, 20.0f,
   "how far a keycard's glow lights round it, metres (0: no light)")
TF(keycard_light_strength, 0.0f, 10.0f,
   "how bright a keycard's light is")
TF(door_light_radius, 0.0f, 20.0f,
   "how far a locked door's coloured strips light round it, metres (0: no light)")
TF(door_light_strength, 0.0f, 10.0f,
   "how bright a locked door's light is")


/* ---- Surface detail pictures (render3d/depth3d_detail.c, scene3d.c) ---- */
TSECTION("Surface detail pictures")
TF(texture_detail_strength, 0.0f, 2.0f,
   "how strongly the detail pictures (grime, grain) shade surfaces: 0 flat, 1 as designed")
TF(texture_detail_bump, 0.0f, 8.0f,
   "how much the detail pictures tilt the light on surfaces (a faint relief): 0 none")
TFA(texture_tile, 5, 0.25f, 64.0f, "metres one repeat of each detail picture covers", "grime plating concrete rock organic")


/* ---- The look: soft veils, doors in the dark (render3d/shape3d.c, game/door_draw.c) ---- */
TSECTION("The look: soft veils, doors in the dark")
TF(veil_near_fade, 0.0f, 20.0f,
   "metres from the eye within which a see-through effect (smoke, dust, a fireball) thins away, gone at the near plane (0: no fade)")
TF(veil_soft_edge, 0.0f, 1.0f,
   "the share of a puff's radius over which it thins to nothing at its rim (0: a hard edge)")
TF(door_body_lift, 0.0f, 1.0f,
   "how far a door's slab is lightened from its material's colour towards a light steel grey, 0..1 (0: the material as it is)")
TF(door_body_glow, 0.0f, 2.0f,
   "a door slab's own faint light, so it reads in a dark room (0: lit by the lamps only)")
TF(door_trim_glow, 0.0f, 5.0f,
   "how brightly the thin trim round a door's edge glows in its key's colour (teal for a plain door)")
