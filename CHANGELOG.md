# Changelog

What each version of Neon FPV (a working name) changes, for a player and for a developer. The versions are the game's
own (`project(... VERSION ...)` in `CMakeLists.txt`); the engine it needs is `NEON_GAME_NEEDS_KIT` in `game.cmake`.
Nothing has been released yet.

## Unreleased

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
