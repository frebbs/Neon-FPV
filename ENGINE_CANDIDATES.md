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

| The depth-buffered, lit 3D pass (`game/depth3d/`, `game/shaders/`) | 0.28 (on the engine's branch until it merges) | `render3d/depth3d.h` (with `depth3d_shadow.c`, `depth3d_detail.c`), shaders `kit_depth3d.*`, `kit_shadow3d.*`; the game's look is a `Depth3Look` (`scene3d_look`, `game/scene3d.c`). |
| Posed solid shapes (`game/shape3d.c`) | 0.28 (as above) | `render3d/shape3d.h`; `color_mix` in `render/color.h`. |
| Functions for a game's own GPU pass (TD-002) | 0.28 (as above) | `renderer_gpu`, `renderer_frame_commands`, `renderer_scene_width`, `renderer_is_collecting` (`render/renderer.h`). |
| Array textures from picture files | 0.28 (as above) | `render/texture_array.h`: `texture_array_load` (mipmaps on the CPU, a flat layer for a missing file). |

| Brush solids and their traces (`game/brush3d/`) | 0.28 | `physics/brush3d.h`, unchanged (`Brush3`, `Trace3`, `brush3_*`). |
| The level's grid for the traces (`game/level_grid.c`) | 0.28 | `physics/brushgrid3d.h` (`BrushGrid3`; `level_index`, `level_gather` and `level_trace` call it; `LevelGrid` is its name here). |
| The doors' solids in `level_trace` (a slab moved by an offset, traced by shifting the move back) | 0.28 | `physics/mover3d.h` (`mover3_clip`, `mover3_contains`, `mover3_slide_offset`); the doors' rules stay in `game/door.c`. |
| Alien flora's shapes (`game/flora_draw.c`'s trees, plants, stones, its wind and hash) | 0.28 (the engine's `feature/world3d`) | `render3d/props3d.h` (`props3_tree` palm and dead, `props3_mushroom`, `props3_bush`, `props3_grass`, `props3_rock`, `props3_hash01`); `game/flora_draw.c` keeps the look (params) and its own glowing gems. |
| Doors and keycards' rules (`game/door.c`) and their drawing (`game/door_draw.c`) | 0.28 (as above) | `systems/doors3d.h` (the Level's `Doors3`), `props3_door`, `props3_door_frame`, `props3_door_strip_glow`, `props3_keycard`; `game/door.c` keeps the keycards, the keys held, the messages and the sounds. |
| The pickups' pool and touch (`game/pickup.c`), the medkit and the shells' box | 0.28 (as above) | `systems/pickups3d.h` (`Pickups3`, its want callback is `game/pickup.c`'s), `props3_health`, `props3_ammo`, `pickups3_bob`, `pickups3_spin`. |
| Explosive barrels: health, fuses, chains, blast falloff and shelter (`game/barrel.c`, `game/explosion.c`) | 0.28 (as above) | `systems/hazards3d.h` (`Hazards3`, callbacks for the shelter and the damage), `props3_barrel`; the game keeps the push out, the fires, the effects, the shake and the sound. |
| Quake's player movement (`game/pmove.c`) | 0.28 | `physics/pmove3d.h` (`pmove3_tick`, `pmove3_fly`, a trace callback, the numbers in a `PmoveTuning`). `game/pmove.c` is now the game's side: the tuning from `tune.*`, the trace callback over the `Level`, the Material underfoot, lava, the noclip cheat. Every tick of the bot's play on the three levels, the player's and every monster's, was compared before and after: the same to the bit. |

## Next candidates (game code now, generic in idea)
| Code | Would be in the engine | What it is | Status |
|---|---|---|---|
| The monsters (`game/monster.c`, `monster_kinds.c`, `monster_drone.c`) | `systems/walker3d.h` | Possible later. A walker's state machine is the engine's now, but moving onto it would change the World's shared random stream (`w->rng`) and so the tuned difficulty of every level. | Decided 2026-11-29: kept in the game |
| The zombie's drawing (`game/zombie_draw.c`) | `render3d/props3d.h`'s humanoid rig | Possible later. The rig gives no access to its joints' frames (the engine's TD-025), so the zombie's torn details cannot hang on its limbs. | Decided 2026-11-29: kept in the game |

## Gaps found in the engine
| Gap | Found by | Workaround in the game |
|---|---|---|
| No depth buffer: the renderer draws 2D triangles in order; a 3D scene is sorted far to near (`painter3d.h`), which fails for rooms seen from inside. | Neon FPV, stage 1 | Closed: the lit pass moved into the engine (`render3d/depth3d.h`, 0.28). |
| No contract for a game's own GPU work beyond the recipe: the game reached into `Renderer` fields (`gpu`, `cmd`, `scene_width`, `collecting`). | Neon FPV, stage 1 | Closed: the renderer's functions for a game's own pass (0.28); TD-002 paid. |
| No array textures or loaded pictures for a game's own pass: `render/texture.h` makes single 2D textures and makes their mipmaps on the GPU. | Neon FPV, surface detail (2026-11-29) | Closed: `render/texture_array.h` (0.28), used by the engine's detail pictures. |
| The colours of the menus and screens round a game (the title logo, headings, menu items, the selected item, hints, the achievement toast) are fixed in the engine (`states/*.c`, `ui/menu.c`, `ui/toast.c`): magenta and cyan, whatever the game's look. | Neon FPV, the title screen (2026-11-29) | None yet: the logo and menus stay magenta and cyan over the hangar. The fix found: one theme by role (`ui/theme.h`, defaults as now) and a hook `GAME_UI_THEME` for a game's own colours. Decided 2026-11-29: held for a later engine version. |

## Gaps found moving onto the world kit (2026-11-29)
| Gap | Workaround in the game |
|---|---|
| No public way to bend a point as a prop's wind bends it (`props3i_ctx`, `props3i_bend`, `props3i_gem` are the engine's own, `render3d/props3d_parts.h`), nor to learn where a shape puts its crown, rim or twigs: a game adding parts to a prop must copy the wind and the walk of the trunk and branches. | `game/flora_draw.c` follows `render3d/props3d.c` (its `Sway`, `bend`, the palm's trunk walk, the bare tree's branch walk) to put its bud, pods and crystals: they stay on while the engine's shapes keep those formulas. |
| Each prop kind takes the view's wind times a share of its own (a tree 1, a mushroom 0.5, a bush 2.5, grass 4), fixed in the engine: a game cannot sway its plants by its own amount. | One wind for all; the plants sway a little differently from before (the grass about as much, the ferns less). |
| `props3_mushroom` draws its stalk and cap in the plain pattern, with no pattern or detail parameter, and its stalk a fixed quarter of the cap's radius. | The fungus trees lost their bark's rock pattern and detail picture (a smooth stalk); their caps are a little narrower so the stalks stay slender. |
| `systems/doors3d.h` has no call to stand a door at an opening (shut at a level's start, open for a test or a picture). | `door_set_open` (`game/door.c`) sets the `Door3`'s fields and its mover itself. |
| `systems/doors3d.h` says CLOSED when a slab is shut; this game's closing sound starts as it leaves the open place. | `doors_tick` compares each door's `prev_open` and `open`. |
| `systems/hazards3d.h` makes the barrels solid in traces (`hazards3_trace_box`) but has no push out of a body standing in one (this game's barrels are not in its movement's traces). | `game/barrel.c` keeps its own push out. |
| `systems/pickups3d.h`'s respawn time 0 means gone for good; the engine pool takes the time when a pickup is placed. | `pickup_respawn` 0 now means never back (described in the tuning); a change of it takes at the next level. |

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

Stale game shaders in the engine's shader folder (closed in the engine's 0.28: its shaders are copied by name, and
the 3D pass's are the engine's own, `kit_depth3d.*` and `kit_shadow3d.*`). Before Neon Kit 0.26 put a game's own shaders in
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
