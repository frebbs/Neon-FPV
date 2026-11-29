# Engine candidates

Neon FPV is a test of the Neon Kit engine, as every game on it is: it finds what the engine is missing. What the game
builds that another game could use is meant to move into Neon Kit. This file lists that code, and the gaps found in
the engine. Moving anything follows the engine's own rules: a branch in `../neon-kit`, tests, docs, a CHANGELOG
entry, and the example games and the games on the engine still passing (its `tools/check_games.sh`).

Such code is written as an ENGINE CANDIDATE: in its own folder under `game/`, named as it would be in the engine,
with no game includes, caller-owned fixed-size state, engine-style comments and its own tests, so it can be moved
without rewriting.

## Moved to the engine
| What | Engine version | In the engine |
|---|---|---|
| A list for a game's own shaders | 0.26 | `NEON_GAME_SHADERS` in `game.cmake` (this game's `game/shaders/depth3d.*`). |
| A hook to release a game's GPU objects at shutdown | 0.26 | `GAME_GPU_SHUTDOWN(gpu)` (this game's `fpv_gpu_shutdown`, `game/world_draw.c`). |
| The recipe for a game's own GPU pass | 0.26 | docs/MAKING_A_GAME.md, "A GPU pass of your own", with `game/depth3d/` as the worked example. |
| The monsters' walking map (was `game/nav.c`) | 0.28 | `systems/nav3d.h`: built through callbacks and a config, so it knows no `Level` or tuning; this game answers from its brushes, lava and locked doors in `game/nav_world.c`, and the bot's own search (`game/bot_way.c`) uses its public link and cost helpers. Recipe: the engine's docs/guide/3d-walkers-nav.md. |

## Next candidates (game code now, generic in idea)
| Code | Would be in the engine | What it is | Status |
|---|---|---|---|
| `game/depth3d/` (`depth3d.h`, `depth3d.c`, `depth3d_shadow.c`, `game/shaders/depth3d.*`, `shadow3d.*`) | `render3d/depth3d.h`, `assets/shaders/depth3d.*` | A depth-buffered, lit 3D pass beside the 2D batch: its own GPU render pass on the frame's command buffer (reversed infinite depth, 4x MSAA, per-pixel sun, ambient and 16 point lights, fog, surface patterns), drawn into the scene as one HDR picture so bloom and tone mapping still apply. SUN SHADOWS (2026-11-29): a depth-only pass from the sun before it, two orthographic cascades side by side in one depth texture, snapped to whole texels (no shimmer), slope and normal biases, a compare sampler with 3 x 3 PCF; the glowing and the sky's triangles cast none, and a caller can end the casters (`depth3_end_casters`: a first-person gun). VEILS (2026-11-29): a see-through stored as `DEPTH3_VEIL` + 0..1 marks a soft effect whose corners differ (`shape_veil` in `game/shape3d.c`: thick in the middle, gone at the rim and near the eye); it never casts a shadow. The sky and air: drifting procedural clouds with their shadows, height fog, the sun's glow in the fog. SURFACE DETAIL (2026-11-29, `depth3d_detail.c`): greyscale pictures in an array texture, evened out and given their slopes and mipmaps on loading, projected triplanar from the world position (no UVs), their number and strength packed into the vertex's pattern float (`depth3_material_code`: no vertex growth); a missing picture leaves its surfaces flat. A collecting mode and pure camera and sun maths (`depth3_shadow_matrix`) for headless tests. Generic as it stands; the PATTERN numbers and the sky's planet are this game's look and would become a game's choice in the engine. | Stage 1, shadows 2026-11-29, in the game |
| `game/brush3d/` | `physics/brush3d.h` | Convex solids made of planes: boxes, cuts (ramps), prisms; faces by clipping; point inside; box traces (`brush3_trace_*`, `Trace3`) by Quake's clip-brush method (planes pushed out by the box's size, the box's planes as bevels, stopping 1/256 m short). The base for drawing and colliding with Quake-style level geometry. No edge bevels yet (TD-006). | Stages 1 and 3, in the game |
| `game/shape3d.c` | `render3d/shape3d.h` | Posed solid shapes for the depth pass: frames of a point, three axes and a scale, with limbs hanging off a parent; boxes, tapers, prisms, pyramids, quads facing the eye, streaks. | Stage 4, in the game |
| `game/pmove.c` | `physics/pmove.h` | Quake's player movement for a box: friction, ground and air acceleration (strafe-jumping), gravity, jumps, the slide move, steps up and down, a ground check by slope, crouching, the eye's easing. Not yet generic: it traces through a `Level` (`level_trace`) and reads the game's tuning. A candidate once it takes a trace callback and its numbers in a struct. | Stage 3, in the game |
| `game/door.c`, the doors in `level_trace` | `physics/brush3d.h` movers, `systems/doors.h` | MOVERS: solids that move by an offset, traced by shifting the move back by it (the same fraction), with a hit number of their own; doors that open for whoever is near and may pass, wait, never close on a body; keys by colour. Generic in idea; tied for now to `Level`, the World's monsters and the game's tuning. | Doors and keycards (2026-11-29), in the game |

## Gaps found in the engine
| Gap | Found by | Workaround in the game |
|---|---|---|
| No depth buffer: the renderer draws 2D triangles in order; a 3D scene is sorted far to near (`painter3d.h`), which fails for rooms seen from inside. | Neon FPV, stage 1 | `game/depth3d/` records its own pass on `Renderer.cmd` between begin and end frame and hands its picture to the batch with `renderer_sprite`. |
| No contract for a game's own GPU work beyond the recipe: the game reaches into `Renderer` fields (`gpu`, `cmd`, `scene_width`, `collecting`), which the recipe names but no function wraps. | Neon FPV, stage 1 | Reads them directly (TD-002); paid when `depth3d` moves into the engine. |
| No array textures or loaded pictures for a game's own pass: `render/texture.h` makes single 2D textures and makes their mipmaps on the GPU (`SDL_GenerateMipmapsForGPUTexture`, which needs a colour-target texture). | Neon FPV, surface detail (2026-11-29) | `depth3d_detail.c` decodes with `texture_decode`, makes the mipmaps on the CPU and uploads every layer and level itself. An engine `texture_array_load` (paths -> one array texture, a flat layer where a file is missing) would serve any 3D game. |
| The colours of the menus and screens round a game (the title logo, headings, menu items, the selected item, hints, the achievement toast) are fixed in the engine (`states/*.c`, `ui/menu.c`, `ui/toast.c`): magenta and cyan, whatever the game's look. | Neon FPV, the title screen (2026-11-29) | None yet: the logo and menus stay magenta and cyan over the hangar. The fix found: one theme by role (`ui/theme.h`, defaults as now) and a hook `GAME_UI_THEME` for a game's own colours. Decided 2026-11-29: held for a later engine version. |

## Gap: a game's default controls changing under an old save (found 2026-11-29)
A save file keeps every action's keys, pad buttons and mouse button. When a game changes its defaults
(`game/actions.def`), a save written before keeps the old ones: here a save from the template's days kept FIRE on
Left Ctrl and Z with no mouse button, so the left button did nothing and Left Ctrl both crouched and fired. The engine
could keep a version of the game's controls (a number in `actions.def`, saved with the bindings) and put back the
defaults of any action whose default changed, or offer "reset controls" when the version moves. Until then, deleting
the `key_`, `pad_` and `mouse_` lines of `save.cfg` (the loader fills in the defaults) puts them back.

## Gap: adding an optional list to a game does not rebuild what includes it (found 2026-11-29)
The optional lists (`game/sfx.def`, `game/music.def`) are found by the include path, with `src/defaults/` after the
game's folder. A build made before the game had its own `game/sfx.def` recorded the default file as the dependency,
so adding the game's file rebuilds nothing: `SFX_COUNT` grows where `sfx.h` is compiled again but `SFX_DEFS` in
`sfx.c` keeps the old size, and ASan reports a global buffer overflow in `sfx_generate`. A clean build fixes it. The
engine could name each optional list it finds in CMake (`if(EXISTS ...)`) and add it as a configure dependency, so a
new list re-runs CMake and rebuilds its includers.

Stale game shaders in the engine's shader folder. Before Neon Kit 0.26 put a game's own shaders in
`<build>/kit/<id>/shaders/`, this game's `depth3d.*.spv` were compiled into the engine's `<build>/kit/shaders/`. No
rule makes them there any more, so neither a build nor `--clean-first` removes them, and the engine's copy of its
shader folder into the game's runs AFTER the game's shaders are compiled: the old files overwrite the new ones. A build
folder from before 0.26 then draws with the stage 1 shaders (flat magenta faces, a black sky) once the 3D vertex or
its uniforms change (2026-11-29, the detail textures). Removing `<build>/kit/shaders/depth3d.*.spv` fixes it. Wanted
in the engine: copy the engine's own shaders by name (not the whole folder), or compile the game's after the copy.

## In progress: the input between ticks (engine branch `feature/frame-input`, not merged)
The hook `GAME_FRAME_INPUT(world, input)`: the game sees the mouse's motion since the last tick each drawn frame, so a
first-person view turns with the mouse instead of a tick behind it. Neon FPV uses it (`fpv_frame_input`); on an engine
without it the game builds and plays as before.

## Gap: the template's craft names in the engine's contract (found 2026-11-29)
The engine's save file (`systems/save.c`) names the second and third craft by the sample's `SHIP_FAST` and
`SHIP_HEAVY` (keys `ship_fast_unlocked`, `ship_heavy_unlocked`), so a game must define those two names although
the contract table in ARCHITECTURE.md lists only `ShipType`, `ship_def`, `ship_unlocked_by` and `ship_draw`; and
the kit reads a craft's `speed`, `shot_speed` and `extra_shots` for the launch screen's line unless the game has
`GAME_SHIP_STATS`. Neon FPV's loadouts define `SHIP_FAST` and `SHIP_HEAVY` as aliases of the second and third
(`game/ship.h`) and use `GAME_SHIP_STATS`. The engine could name the keys by position (`ship_2_unlocked`, reading
the old keys too) and list what `ShipDef` must hold.

## Gap: a snapshot run of NEON_SCENE=play pauses at once (found 2026-11-29)
A snapshot run's window never takes the focus (core/snap.h), and the engine pauses a game in play when its window
loses the focus (`app.c`, `SDL_EVENT_WINDOW_FOCUS_LOST`): `NEON_SCENE=play` with `NEON_SNAP` shows only the pause
menu. Neon FPV looks at its deaths with `NEON_SCENE=bot` instead (`NEON_FPV_KILLCAM`, `game/gore.h`, holds the view on
the dying monster). The engine could skip that pause while a snapshot run is going (`app->unattended`).

## Gap: the save test's buffer and a game with many actions (found 2026-11-29)
The engine's `test_systems` (save round trip) formats the whole settings file into a 2048-byte buffer. Every action
adds five lines (two keys, two pad buttons, a mouse button), about 70 to 110 bytes: with the weapon keys (1 2 3, next,
last) this game's file passed 2048 bytes and the engine's test failed for it, though the game itself saves fine. The
weapon actions have short save names (`w1`, `wnext`...) to fit; the file is now about 1930 bytes, so the next few
actions will not. The test could size its buffer from `ACTION_COUNT` (or format into a larger one), and the engine
could say in MAKING_A_GAME how long a save file may grow.
