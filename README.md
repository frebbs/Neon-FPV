> [!NOTE]
> **Deprecated and archived.** Neon FPV was built on Neon Kit, which now continues as the
> [PerDia Arcade Engine](https://github.com/frebbs/PerDia-Arcade-Engine) (and the lit 3D
> [PerDia Engine](https://github.com/frebbs/PerDia-Engine)). This game is no longer developed; the code and any
> releases stay here for reference. Its 3D work became part of the PerDia Engine.

<h1 align="center">N E O N &nbsp; F P V</h1>

<p align="center"><b>Three worlds, five monsters, three guns, and everything in them built from code.</b><br>
A first-person shooter in the line of the 1990s classics, with Quake's movement and a modern lit 3D renderer.
"Neon FPV" is a working name.</p>

<p align="center">
  <img src="https://raw.githubusercontent.com/frebbs/Neon-FPV/media/fpv-gameplay.webp" alt="Rockets burst among monsters in the desert outpost, throwing debris and dust under a ringed planet" width="800"><br>
  <sub>The outpost with the rocket launcher: blasts that throw debris, burn and leave smoke, under a ringed gas giant.</sub>
</p>

<p align="center"><sub>C17 &middot; SDL3 &middot; SDL_GPU on Vulkan &middot; Linux &middot; built on Neon Kit</sub></p>

---

Neon FPV (a working name) is a first-person shooter in the line of the 1990s games of the genre, with modern
controls and Quake-style movement, drawn as solid, lit 3D geometry from code. Its campaign crosses three worlds (a
desert outpost under a ringed planet, an orbital station, an alien forest), against five kinds of monster, with a
shotgun, a rocket launcher and a plasma rifle, explosions, fire and sun shadows. It is an early alpha.

No models made in an editor: every wall, monster, gun, palm and fungus is geometry written in C, lit per pixel with sun
shadows, bloom, clouds and height fog, and the levels are built from convex brushes as Quake's were. A few greyscale
detail textures (grime, grain, bark) lay faint wear over the clean colours; without them the game draws the same
world flat.

## ▸ Download and play

Ready-made Linux builds are on the [Releases page](../../releases) as `neon-fpv-<version>-linux-x86_64.tar.gz`:
unpack it and start `./neon-fpv` in its folder; nothing is built or installed. It needs a 64-bit (x86_64) PC, a Vulkan
driver and a distribution from 2022 or newer (glibc 2.35: Ubuntu 22.04, Debian 12, Fedora 36 and later).
`./neon-fpv --check` tests the computer without playing (exit code 0: it runs here), and the README in the folder says
what each distribution needs. **The releases so far are alphas:** 0.2.0 is the campaign shown here.

## ▸ Controls

**Controls:** the mouse looks, W A S D move, Space jumps (hold it to hop on landing), Ctrl crouches, the left mouse
button fires, 1 2 3 or the wheel change weapon, E uses a terminal, Esc pauses. Hopping while strafing and turning
with the mouse gains speed, as in Quake (strafe-jumping). A gamepad works too.

| Action | Keyboard and mouse | Gamepad |
|---|---|---|
| Look | the mouse, or the arrow keys | right stick |
| Move, strafe | W / A / S / D | left stick |
| Jump (hold to hop) | Space, right mouse button | A |
| Crouch | left Ctrl, C | left stick click |
| Fire | left mouse button, right Ctrl | right trigger |
| Shotgun, rockets, plasma | 1, 2, 3 | |
| Next, last weapon | mouse wheel, ] and [ | right and left shoulder |
| Use (a terminal) | E | X |
| Pause, back | Esc | Start, B |

Every control can be rebound (Settings > Controls), and HOW TO PLAY explains the rest in the game.

## ▸ The game

### The story

Relay Seven has been dark for nine days. You are its last technician, and the colonists are not the colonists any
more. Each level opens with a briefing and has an **objective**: switch on its terminals with E and its exit unlocks;
until then a red force field holds it shut. Step on the glowing exit pad for a level bonus and the next world. Lives,
health and armour follow Quake's rules, and health packs and armour lie about.

### Level 1: the outpost

<table>
  <tr>
    <td width="50%"><img src="docs/media/fpv-outpost.jpg" alt="A desert outpost hall under a ringed gas giant, a zombie in its doorway, glowing bulbs in the sand"><br><sub><b>The outpost:</b> halls, a tower, a landing pad and a lava fissure, on the surface of an alien planet.</sub></td>
    <td width="50%"><img src="docs/media/fpv-briefing.jpg" alt="The level's briefing over the outpost: restore the three power relays and light the beacon"><br><sub><b>The briefing:</b> restore the three power relays and light the beacon.</sub></td>
  </tr>
</table>

### Level 2: the orbital station

<p align="center">
  <img src="https://raw.githubusercontent.com/frebbs/Neon-FPV/media/fpv-station.webp" alt="Plasma bolts fly across the station's reactor room at monsters beside a lava pit" width="800"><br>
  <sub>The reactor room: catwalks round a lava pit, the plasma rifle against a brute, a spitter and a drone.</sub>
</p>

<table>
  <tr>
    <td width="50%"><img src="docs/media/fpv-monsters.jpg" alt="The reactor room with a brute, a spitter and a drone beyond the lava"><br><sub><b>Monsters:</b> a brute, a spitter and a drone round the reactor.</sub></td>
    <td width="50%"><img src="docs/media/fpv-reactor.jpg" alt="A plasma bolt strikes a stalker by the reactor's lava"><br><sub><b>Plasma:</b> a stalker caught by a bolt, smoke rising off the lava.</sub></td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/media/fpv-keycard.jpg" alt="A glowing blue keycard on the floor of the station's east catwalk"><br><sub><b>The blue keycard</b> lies on the east catwalk.</sub></td>
    <td width="50%"><img src="docs/media/fpv-doors.jpg" alt="The cargo bay's doors beyond the reactor room, the middle one marked blue, the key shown in the HUD"><br><sub><b>Doors:</b> the cargo bay's middle door opens only for the blue key; the monsters never pass it.</sub></td>
  </tr>
</table>

### Level 3: the forest

<p align="center">
  <img src="https://raw.githubusercontent.com/frebbs/Neon-FPV/media/fpv-forest.webp" alt="An alien forest of pink trees and glowing fungi round ruins, under a ringed moon" width="800"><br>
  <sub>The forest: fronds, giant glowing fungi and crystal coral round ancient ruins, swaying in the wind.</sub>
</p>

<table>
  <tr>
    <td width="50%"><img src="docs/media/fpv-moon.jpg" alt="A great ringed moon over the forest's pink trees"><br><sub><b>The moon:</b> the campaign's last world, its three spore vents to close.</sub></td>
    <td width="50%"><img src="docs/media/fpv-ruins.jpg" alt="Glowing fungi and ruined walls in the forest, a health pack in the grass"><br><sub><b>The ruins:</b> an altar beacon waits at their heart.</sub></td>
  </tr>
</table>

### The arsenal

| Weapon | Key | What it does |
|---|---|---|
| **Shotgun** | 1 | A spread of pellets; every pellet that hits adds up, as in Quake. |
| **Rocket launcher** | 2 | Blasts that throw, burn and chain barrels; walls shelter from them, and a rocket under the feet jumps high. |
| **Plasma rifle** | 3 | Rapid glowing bolts. |

Shells, rockets and cells lie about the levels. Red barrels go off in chains, and braziers and lava burn with flames
and smoke.

### Loadouts
The launch screen chooses the kit a run starts with, and starts again with after every death:

| Loadout | In hand | Health, armour, speed | Opened by |
|---|---|---|---|
| **Trooper** | shotgun | full health, no armour, plain speed | always open |
| **Demolition** | rocket launcher, a few rockets | full health, yellow armour, slower | finishing level 1 |
| **Scout** | plasma rifle, a pack of cells | three quarters of the health, no armour, faster | finishing level 2 |

<table>
  <tr>
    <td width="50%"><img src="docs/media/fpv-rockets.jpg" alt="Debris from a rocket blast flies round a brute in the outpost"><br><sub><b>Rockets:</b> a blast's debris thrown round a brute.</sub></td>
    <td width="50%"><img src="docs/media/fpv-gibs.jpg" alt="A brute burst apart by a heavy blow, its pieces flying over the sand"><br><sub><b>A heavy blow:</b> a big enough hit bursts a monster apart and leaves splats.</sub></td>
  </tr>
</table>

### The monsters

| Monster | How it fights |
|---|---|
| **Zombie** | Shambles after the player, finding its way round walls, up stairs and over bridges; strikes up close. |
| **Stalker** | Pale and quick; leaps at the player. |
| **Spitter** | Squat; keeps its distance and spits acid in an arc. |
| **Brute** | Huge and armoured; charges and throws the player back. |
| **Drone** | Flies, strafes and fires bolts. |

Every shot a monster fires can be seen coming and dodged. Monsters flinch and flash when hit, and fall by how they were
struck: the brute topples, the drone spins down and breaks up.

<p align="center">
  <img src="docs/media/fpv-brute.jpg" alt="A brute charging the player outside the outpost's hall, flashing as plasma bolts hit it" width="800"><br>
  <sub><b>A brute</b> charges into the plasma rifle outside the outpost's hall.</sub>
</p>

## ▸ Features

| | |
|---|---|
| **Play** | A campaign of three hand-built levels with a story, objectives, locked exits, doors and keycards, and a bonus per level; lives, health and armour as in Quake. |
| **Movement** | Quake's: ground friction and acceleration, air control, stairs, sliding along walls, crouching, bunny-hopping and strafe-jumping. |
| **Monsters** | Five kinds, each with its own way of fighting, finding their way through the levels on a walking map. |
| **Graphics** | Solid lit 3D from code: per-pixel lights, sun shadows in two cascades, bloom, clouds, height fog that glows towards the sun, 4x MSAA. |
| **Effects** | Explosions, fire, see-through smoke, debris, sparks, death falls, gibs and splats. |
| **Sound** | Every weapon, monster and shot has its own synthesised sound. |
| **Settings** | Every control rebound for keyboard, mouse and gamepad, and the engine's video, sound and mouse settings. |

## ▸ Screens

<table>
  <tr>
    <td width="33%"><img src="docs/media/fpv-title.jpg" alt="The title screen: the logo and menu over the space-station hangar"><br><sub><b>Title:</b> the menus over the hangar, drawn live.</sub></td>
    <td width="33%"><img src="docs/media/fpv-howto.jpg" alt="A HOW TO PLAY page listing the keys and what they do"><br><sub><b>How to play:</b> pages in the game.</sub></td>
    <td width="33%"><img src="docs/media/fpv-controls.jpg" alt="The controls screen listing every action and its keys"><br><sub><b>Controls:</b> every action can be rebound.</sub></td>
  </tr>
</table>

## ▸ What's new

**Unreleased:** built on Neon Kit 0.28: the engine now carries the game's lit 3D pass, its brushes, movement and
walking map, and the world kit's props, doors, pickups and barrels. The same play, to the tick; a few props (the
barrels, the box of shells, the jungle's plants) take the engine's shapes.

**0.2.0** (2026-11-29, alpha): the campaign: three levels with a story and objectives, five kinds of monster, a
shotgun, a rocket launcher and a plasma rifle, Quake's movement, explosions, fire, gore, sun shadows and alien flora.

**0.1.0** (2026-11-29, alpha): the first Linux release: the depth-buffered, lit 3D renderer and a test hangar to fly
through. See [CHANGELOG.md](CHANGELOG.md).

## ▸ Build from source

It needs **Neon Kit 0.28 or later**, in a folder `neon-kit` beside this one (or named with
`-DNEON_KIT_DIR=/path/to/neon-kit`). Requirements: Linux, CMake 3.25+, a C17 compiler (GCC or Clang), SDL3, Python 3,
`glslc` or `glslangValidator`, Ninja.

```sh
git clone https://github.com/frebbs/Neon-Kit.git neon-kit
git clone https://github.com/frebbs/Neon-FPV.git 3dFpvShooter
cd 3dFpvShooter
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/kit/neon_fpv/neon_fpv
```
The program lands in `build/kit/neon_fpv/`. Debug builds have ASan and UBSan (`-DNEON_SANITIZE=OFF` turns them off).
CLion opens the folder directly.

## ▸ For developers

- **What is the game's and what is the engine's:** this repository holds the rules (`game/world.c` and the files it
  calls), the three levels, the monsters and their drawing, the weapons, the effects and gore, the bot, the story and
  objectives, the HUD and the tuning. Neon Kit (0.28 or later) holds the window, menus, sound, saves and test runner,
  and now the lit 3D pass and its shapes (`render3d/depth3d.h`, `shape3d.h`), the convex brushes, movers and
  Quake-style movement (`physics/brush3d.h`, `mover3d.h`, `pmove3d.h`), the walking map (`systems/nav3d.h`), and
  the world kit: the trees, plants and rocks (`render3d/props3d.h`), the doors and keys (`systems/doors3d.h`), the
  pickups (`pickups3d.h`) and the barrels (`hazards3d.h`). The game drives them through its own files
  (`game/door.c`, `game/pickup.c`, `game/explosion.c`, `game/nav_world.c`, `game/flora_draw.c`).
- **Tests:** `ctest --test-dir build --output-on-failure` (the engine's tests for this game and its own: movement,
  combat, monsters, campaign, objectives, weapons, effects, gore, flora, drawing); `cmake --build build --target tidy`
  must print no warnings.
- **Tuning:** every number is in `data/tuning.cfg` (names and ranges in `game/tuning_list.h`), baked into the build;
  in a Debug build F7 re-reads it while playing.
- **Debug keys:** F1 lists them (speed, immortal, reload the tuning file); F2 is NOCLIP, the free flight through
  walls (it marks the run as cheated).
- **Profiling:** `neon_neon_fpv_tick_profile [seconds]` times the rules' tick on every level, headless;
  `NEON_BENCH=1` gives the engine's frame, update and draw times.
- **Scene variables** (Debug builds, or Release with `-DNEON_MEDIA=ON`):

| Variable | What it does |
|---|---|
| `NEON_SCENE=bot\|play\|launch\|achievements\|howto\|scores` | start straight into a scene (the engine's) |
| `NEON_SNAP=<path>`, `NEON_SNAP_AT=<seconds,...>` | save frames (the engine's) |
| `NEON_FPV_LEVEL=1..3` | start on that level: the outpost, the station, the forest |
| `NEON_FPV_LOADOUT=1..3` | play with that loadout: the trooper, demolition, the scout |
| `NEON_FPV_WEAPON=1..3` | every weapon full, that one in hand |
| `NEON_OBJECTIVE=done` | the level's objective done, the exit open |
| `NEON_FPV_KEYS=1` | every keycard held: the locked doors open |
| `NEON_SPOT=x,y,z,yaw,pitch` | the player put there, looking that way |
| `NEON_FPV_KILLCAM=at,damage[,kind]` | a monster struck down in front of the player |
| `NEON_FPV_FX=1\|lava` | a row of barrels blown up every few seconds |

- **Media:** `../neon-kit/tools/capture_media.py docs/media/shots.cfg build-media/kit/neon_fpv/neon_fpv` (the
  engine's `docs/README_STANDARD.md`).
- **Releases:** `../neon-kit/tools/release/package.sh .` and `smoke.sh`; on GitHub, `.github/workflows/release.yml`.

| Document | What it holds |
|---|---|
| [DESIGN.md](DESIGN.md) | what the game is, its decisions with their dates |
| [CHANGELOG.md](CHANGELOG.md) | what each version changes |
| [TECH_DEBT.md](TECH_DEBT.md) | shortcuts taken knowingly |
| [ENGINE_CANDIDATES.md](ENGINE_CANDIDATES.md) | what should move into the engine, and its gaps |
| [CLAUDE.md](CLAUDE.md) | the working rules |

## ▸ How it is made

Made by a human director and an AI coding agent, in code: no editor, no scripting language. Every shape is geometry
written in C and every sound a synth design; no music yet. The only pictures are five faint surface-detail tiles,
generated with the local ComfyUI (Z-Image-Turbo) and made seamless by `tools/make_textures.py`; every prompt, seed and
model is in [assets/SOURCES.md](assets/SOURCES.md), and the models' licences in [assets/licenses/](assets/licenses/).

## ▸ Licence and credits

Code: MIT ([LICENSE](LICENSE)). Art: CC BY-NC 4.0 ([assets/LICENSE](assets/LICENSE)), with every prompt, seed and model
in [assets/SOURCES.md](assets/SOURCES.md). Built on [Neon Kit](https://github.com/frebbs/Neon-Kit).
