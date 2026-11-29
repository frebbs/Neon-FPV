# Engine candidates

Neon FPV is a test of the Neon Kit engine, as every game on it is: it finds what the engine is missing. What the game
builds that another game could use is meant to move into Neon Kit. This file lists that code, and the gaps found in
the engine. Moving anything follows the engine's own rules: a branch in `../neon-kit`, tests, docs, a CHANGELOG
entry, and the example games and the games on the engine still passing (its `tools/check_games.sh`).

Such code is written as an ENGINE CANDIDATE: in its own folder under `game/`, named as it would be in the engine,
with no game includes, caller-owned fixed-size state, engine-style comments and its own tests, so it can be moved
without rewriting.

## Moved to the engine
None yet.

## Next candidates (game code now, generic in idea)
| Code | Would be in the engine | What it is | Status |
|---|---|---|---|
| `game/depth3d/` (`depth3d.h`, `depth3d.c`, `game/shaders/depth3d.*`) | `render3d/depth3d.h`, `assets/shaders/depth3d.*` | A depth-buffered, lit 3D pass beside the 2D batch: its own GPU render pass on the frame's command buffer (reversed infinite depth, 4x MSAA, per-pixel sun, ambient and 16 point lights, fog, surface patterns), drawn into the scene as one HDR picture so bloom and tone mapping still apply. A collecting mode and pure camera maths for headless tests. | Stage 1, in the game |
| `game/brush3d/` | `physics/brush3d.h` | Convex solids made of planes: boxes, cuts (ramps), prisms; faces by clipping; point inside. The base for drawing and (stage 3) colliding with Quake-style level geometry. | Stage 1, in the game |

## Gaps found in the engine
| Gap | Found by | Workaround in the game |
|---|---|---|
| No depth buffer: the renderer draws 2D triangles in order; a 3D scene is sorted far to near (`painter3d.h`), which fails for rooms seen from inside. | Neon FPV, stage 1 | `game/depth3d/` records its own pass on `Renderer.cmd` between begin and end frame and hands its picture to the batch with `renderer_sprite`. |
| No contract for a game's own GPU work: the game reaches into `Renderer` fields (`gpu`, `cmd`, `scene_width`, `collecting`), which are not documented as part of the contract. | Neon FPV, stage 1 | Reads them directly (TD-002). |
| No hook to release a game's GPU objects before the device is destroyed (`app_shutdown`). Under ASan the Vulkan driver's small allocations for the game's render targets show as leaks at exit. | Neon FPV, stage 1 | None yet (TD-001): proposed `GAME_GPU_SHUTDOWN(gpu)`, called after `SDL_WaitForGPUIdle` and before `renderer_shutdown`. |
| No list for a game's own shaders (`NEON_SHADERS` is the engine's). | Neon FPV, stage 1 | `game.cmake` compiles `game/shaders/*` into the engine's build shader folder and adds its target as a dependency of `neon_shaders`. Proposed: `NEON_GAME_SHADERS`. |
