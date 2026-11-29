<h1 align="center">N E O N &nbsp; F P V</h1>

<p align="center"><b>A first-person shooter on a space station, drawn as solid lit geometry from code.</b><br>
A new game on Neon Kit, at its first stage: the depth-buffered renderer and a test level. "Neon FPV" is a working
name.</p>

<p align="center">
  <img src="https://raw.githubusercontent.com/frebbs/Neon-FPV/media/fpv-gameplay.webp" alt="The view flies over the lava pit and down the hangar's hall to a great window on a blue planet" width="800"><br>
  <sub>Stage 1: over the lava pit and down the hangar to the window, lit per pixel with bloom and fog.</sub>
</p>

<p align="center"><sub>C17 &middot; SDL3 &middot; SDL_GPU on Vulkan &middot; Linux &middot; built on Neon Kit</sub></p>

---

Neon FPV (a working name) is a first-person shooter in the line of the 1990s games of the genre, with modern
controls and Quake-style movement, set on space stations and alien worlds, drawn as solid lit geometry from code. It
is an early alpha, at its first stage: a camera that flies through a test level, a hangar on a space station.

This is an early alpha: there is no shooting, no enemies and no walking yet. Quake movement and collision come next,
then the shotgun and the first enemy.

## ▸ Download and play

Ready-made Linux builds are on the [Releases page](../../releases) as `neon-fpv-<version>-linux-x86_64.tar.gz`:
unpack it and start `./neon-fpv` in its folder; nothing is built or installed. It needs a 64-bit (x86_64) PC, a Vulkan
driver and a distribution from 2022 or newer (glibc 2.35: Ubuntu 22.04, Debian 12, Fedora 36 and later).
`./neon-fpv --check` tests the computer without playing (exit code 0: it runs here), and the README in the folder says
what each distribution needs. **The releases so far are alphas:** a level to fly through, not yet a game.

## ▸ Controls

**Controls:** the mouse looks, W A S D move, Space and Ctrl fly up and down (later: jump and crouch), Esc pauses.

| Action | Keyboard and mouse | Gamepad |
|---|---|---|
| Look | the mouse, or the arrow keys | right stick |
| Move, strafe | W / A / S / D | left stick |
| Up (later: jump) | Space, right mouse button | A |
| Down (later: crouch) | left Ctrl, C | left stick click |
| Fire (nothing to fire yet) | left mouse button, right Ctrl | right trigger |
| Use | E | X |
| Pause, back | Esc | Start, B |

Every control can be rebound (Settings > Controls), and HOW TO PLAY explains the rest in the game.

## ▸ The game

### The hangar

<p align="center">
  <img src="https://raw.githubusercontent.com/frebbs/Neon-FPV/media/fpv-hangar.webp" alt="The view turns across the hangar deck past two columns with glowing rings and a crate" width="800"><br>
  <sub>The hangar deck: columns with light rings, strip lights, crates and the window on space.</sub>
</p>

The first level is a test hangar on a space station, built in code from convex brushes: stairs to a gallery, a ramp, a
lava pit with a bridge, columns, crates, and a great window on space and a planet. For now the view flies freely (no
collision yet).

<table>
  <tr>
    <td width="33%"><img src="docs/media/fpv-lava-pit.jpg" alt="A lava pit with hazard stripes and a bridge, columns and the far window"><br><sub><b>Lava pit:</b> the glowing pit and its bridge, the hall beyond.</sub></td>
    <td width="33%"><img src="docs/media/fpv-window.jpg" alt="A large window frame with stars and a blue planet behind it"><br><sub><b>The window:</b> the sky with its stars and a planet.</sub></td>
    <td width="33%"><img src="docs/media/fpv-deck.jpg" alt="The hangar deck with two columns, strip lights and a crate"><br><sub><b>The deck:</b> per-pixel lights, bloom and fog.</sub></td>
  </tr>
</table>

## ▸ Screens

<table>
  <tr>
    <td width="50%"><img src="docs/media/fpv-title.jpg" alt="The title screen: the logo and menu over a dim view down the hangar"><br><sub><b>Title:</b> the menus over the hangar, drawn live.</sub></td>
    <td width="50%"><img src="docs/media/fpv-controls.jpg" alt="The controls screen listing every action and its keys"><br><sub><b>Controls:</b> every action can be rebound.</sub></td>
  </tr>
</table>

## ▸ What's new

**0.1.0** (2026-11-29, alpha): the first Linux release: the depth-buffered, lit 3D renderer and a test hangar to fly
through. See [CHANGELOG.md](CHANGELOG.md).

## ▸ Build from source

It needs **Neon Kit 0.26 or later**, in a folder `neon-kit` beside this one (or named with
`-DNEON_KIT_DIR=/path/to/neon-kit`). Requirements: Linux, CMake 3.25+, a C17 compiler (GCC or Clang), SDL3, Python 3,
`glslc` or `glslangValidator`, Ninja.

```sh
git clone <neon-kit repository> neon-kit
git clone <this repository> 3dFpvShooter
cd 3dFpvShooter
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/kit/neon_fpv/neon_fpv
```
The program lands in `build/kit/neon_fpv/`. Debug builds have ASan and UBSan (`-DNEON_SANITIZE=OFF` turns them off).
CLion opens the folder directly.

## ▸ For developers

- **Tests:** `ctest --test-dir build --output-on-failure` (the engine's tests for this game and its own,
  `neon_fpv.fpv`); `cmake --build build --target tidy` must print no warnings.
- **Tuning:** every number is in `data/tuning.cfg` (names and ranges in `game/tuning_list.h`), baked into the build;
  in a Debug build F7 re-reads it while playing.
- **Debug keys:** F1 lists them (speed, immortal, reload the tuning file).
- **Scene variables** (Debug builds): `NEON_SCENE=bot|play|launch|achievements|howto|scores`, `NEON_SNAP=<path>` with
  `NEON_SNAP_AT=<seconds,...>` (frames saved), `NEON_WAVE=<n>`.
- **Media:** `../neon-kit/tools/capture_media.py docs/media/shots.cfg <media build>/kit/neon_fpv/neon_fpv` (the
  engine's `docs/README_STANDARD.md`).
- **Releases:** `../neon-kit/tools/release/package.sh .` and `smoke.sh`; on GitHub, `.github/workflows/release.yml`.

| Document | What it holds |
|---|---|
| HANDOVER.md (private, not in this repo) | where the work stands, what to read, the questions to settle first |
| [DESIGN.md](DESIGN.md) | the design, once agreed |
| [CHANGELOG.md](CHANGELOG.md) | what each version changes |
| [TECH_DEBT.md](TECH_DEBT.md) | shortcuts taken knowingly |
| [ENGINE_CANDIDATES.md](ENGINE_CANDIDATES.md) | what should move into the engine, and its gaps |
| [CLAUDE.md](CLAUDE.md) | the working rules |

## ▸ How it is made

Made by a human director and an AI coding agent, in code: no editor, no scripting language. No art or music yet.

## ▸ Licence and credits

Code: MIT ([LICENSE](LICENSE)). Built on [Neon Kit](https://github.com/frebbs/Neon-Kit).
