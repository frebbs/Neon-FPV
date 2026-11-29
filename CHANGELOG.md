# Changelog

What each version of Neon FPV (a working name) changes, for a player and for a developer. The versions are the game's
own (`project(... VERSION ...)` in `CMakeLists.txt`); the engine it needs is `NEON_GAME_NEEDS_KIT` in `game.cmake`.
Nothing has been released yet.

## Unreleased

### 0.0.1 (2026-11-29): the groundwork
**For a player:** nothing to play yet beyond the engine's template: a ship at the bottom of the screen and waves of
pods, with the engine's menus, settings, high scores and achievements.

**For a developer:**
- A repository in the layout of the games on Neon Kit: `CMakeLists.txt` (finds the engine at `../neon-kit` or
  `-DNEON_KIT_DIR=`), `game.cmake` (id `neon_fpv`, needs Neon Kit 0.25.1), `game/`, `data/`, `tests/`,
  `docs/media/shots.cfg` with a made-up profile, the release workflow, the licence and the documents.
- The code is a copy of the engine's `sample/` folder, renamed (save folder `neonfpv/neon-fpv`, test `neon_fpv.fpv`).
  It is replaced once the design is agreed.
