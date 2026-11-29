# Changelog

What each version of Neon FPV (a working name) changes, for a player and for a developer. The versions are the game's
own (`project(... VERSION ...)` in `CMakeLists.txt`); the engine it needs is `NEON_GAME_NEEDS_KIT` in `game.cmake`.
Releases so far are alphas.

## Unreleased: stage 3, Quake movement
**For a player:** the view walks now. W A S D run with Quake's ground acceleration and friction, Space jumps and Ctrl
crouches (a shorter body, standing up only where there is room). The player steps up stairs, slides along walls and
slopes, and keeps control in the air: hopping while strafing and turning with the mouse gains speed (strafe-jumping).
Holding JUMP hops again on landing. The hangar's great window has an invisible pane, so no one walks out into space;
falling 60 m below the start puts the player back at the start. The HUD reads STAGE 3: MOVEMENT, shows the horizontal
speed and LAVA while touching it (no damage yet: stage 4). HOW TO PLAY explains jumping, hopping and strafe-jumping.

**For a developer:**
- `game/brush3d/` (an engine candidate): box traces through brushes (`brush3_trace_begin`, `_clip`, `_finish`,
  `_may_touch`; `Trace3` with fraction, end, normal, hit, start_solid, all_solid). Quake's clip-brush method: each
  plane pushed out by dot(|normal|, half size), the box's own six planes always tested as bevels, stopping
  `BRUSH3_TRACE_EPSILON` (1/256 m) short. No edge bevels yet (TECH_DEBT.md).
- `game/level.c`: `level_trace` (every brush, a bounding-box test first), `level_box_fits`,
  `level_box_touches_lava`; a material `MAT_CLIP` (invisible and solid; `MaterialDef.invisible`) for the window's
  pane. `Level.spawn` is now the feet.
- `game/pmove.c` (new, with the `Player`): Quake's movement: friction with a stop speed, ground and QuakeWorld-style
  air acceleration (a 0.94 m/s cap), gravity, jumps (no friction on the tick a jump goes off), Quake III's slide move
  (4 bumps, 5 planes), step-up keeping the move that went further, pressing back down after a step down, a ground
  check up to `max_slope_degrees`, crouching, the eye height easing after steps and crouches, touching lava.
- New tuning: "The player's body" (`player_half_width`, `player_height`, `crouch_height`, `eye_height`,
  `crouch_eye_height`, `eye_ease_speed`) and "Moving (Quake's movement)" (`move_speed` to `fall_reset_depth`):
  Quake's numbers at 32 of its units to the metre.
- The free flight is a Debug-only NOCLIP cheat on F2 (`GAME_DEV_KEYS`, `GAME_DEV_HELP`, `world_cheat_set_noclip`);
  it marks the run as cheated.
- The demo bot walks a tour on foot: the bridge over the lava pit, the stairs to the gallery, the ramp to the deck and
  off the deck's edge, turning with the mouse and hopping on some legs.
- New tests, `tests/test_move.c` (`neon_fpv.move`): the traces, and the movement (friction, walls and sliding, jump
  height, the hangar's stairs and ramp, crouching, strafe-jumping gaining over 30% past running speed while plain
  hopping does not, lava, falling out, NOCLIP, the bot's tour). 19 tests in all.

## 0.1.0 (2026-11-29, alpha): the first Linux release
**For a player:** the stage 1 hangar as a ready-made Linux build (`neon-fpv-0.1.0-linux-x86_64.tar.gz`): fly through it
with the mouse and W A S D. No shooting, enemies or walking yet.

The title screens show the hangar itself, drawn live behind the menus by a camera gliding down the hall towards the
window, with steel-blue dust and lava embers in the air. (The logo and menus keep the engine's magenta and cyan for now:
ENGINE_CANDIDATES.md.)

**For a developer:** `game/scene3d.c` owns the one 3D pass and the scene's light (the game and the title backdrop
share it); `game/backdrop.c` draws the title's hangar (new tuning: `title_cam_period`, `title_cam_sway`,
`title_scene_dim`). The README has its first clips and stills (`docs/media/shots.cfg`: the bot's tour of the
hangar, the title and controls screens); `build-*/` folders are ignored by git. Published by the release workflow for
the tag `v0.1.0-alpha`.

## Earlier versions (not released)

### 0.0.2 (2026-11-29): stage 1, the depth renderer
**For a player:** the template is gone. A first-person view flies through a test level, a hangar on a space station
(stairs to a gallery, a ramp, a lava pit with a bridge, columns, crates, a great window on space and a planet), drawn
as solid lit faces: the mouse looks round, W A S D move, Space and Ctrl fly up and down.

**For a developer:**
- `game/depth3d/` (an engine candidate): a depth-buffered 3D pass recorded on the frame's command buffer and drawn
  into the engine's HDR scene; reversed infinite depth, 4x MSAA, per-pixel lighting, fog and surface patterns
  (`game/shaders/depth3d.vert`, `.frag`, compiled by `game.cmake`).
- `game/brush3d/` (an engine candidate): convex brushes of planes, their faces by clipping.
- `game/level*.c`: materials, level-building helpers (box, ramp, stairs, prism, light) and the hangar.
- Needs Neon Kit 0.26: the game's shaders are listed in `NEON_GAME_SHADERS`, and the 3D pass's GPU objects are
  released at shutdown through `GAME_GPU_SHUTDOWN` (`fpv_gpu_shutdown`), so an ASan run exits clean.
- The game's own controls (`game/actions.def`) with mouse-look (`GAME_MOUSE_LOOK`); new tuning numbers for the
  camera, flight, fog and crosshair; the template's pods, shots and waves removed; new tests.

### 0.0.1 (2026-11-29): the groundwork
**For a player:** nothing to play yet beyond the engine's template: a ship at the bottom of the screen and waves of
pods, with the engine's menus, settings, high scores and achievements.

**For a developer:**
- A repository in the layout of the games on Neon Kit: `CMakeLists.txt` (finds the engine at `../neon-kit` or
  `-DNEON_KIT_DIR=`), `game.cmake` (id `neon_fpv`, needs Neon Kit 0.25.1), `game/`, `data/`, `tests/`,
  `docs/media/shots.cfg` with a made-up profile, the release workflow, the licence and the documents.
- The code is a copy of the engine's `sample/` folder, renamed (save folder `neonfpv/neon-fpv`, test `neon_fpv.fpv`).
  It is replaced once the design is agreed.
