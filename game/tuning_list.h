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

TSECTION("The launch screen's three craft, the menus' backdrop, feel")
TI(combo_max, 1, 99,
   "highest combo multiplier (pod and head points are multiplied by it)")
TF(player_tilt_angle, 0.0f, 1.5f,
   "how far it leans at full sideways speed, radians")
TFA(ship_speed, 3, 0.1f, 4.0f, "x the ship's speed, per craft", "arrow dart wedge")
TFA(ship_shot_speed, 3, 0.1f, 4.0f, "x the shot's speed, per craft (below 1: each shot is in flight longer, so it fires less often)", "arrow dart wedge")
TIA(ship_extra_shots, 3, 0, 8, "extra shots that may be in flight at once, per craft", "arrow dart wedge")
TFA(ship_hit_radius, 3, 0.1f, 4.0f, "x how near an enemy must come to destroy the ship, per craft (its size)", "arrow dart wedge")
TFA(ship_draw_scale, 3, 0.1f, 4.0f, "x the drawn size, per craft", "arrow dart wedge")
TI(ship_unlock_wave, 1, 999, "the wave whose start unlocks the Dart (its unlock text in game/ship.c names it too)")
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
