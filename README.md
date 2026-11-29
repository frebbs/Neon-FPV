<h1 align="center">N E O N &nbsp; F P V</h1>

<p align="center"><b>A first-person game to come.</b><br>
A new game on Neon Kit, in its groundwork: the repository, the build and the documents are in place; the design is
not decided yet. "Neon FPV" is a working name.</p>

<p align="center"><sub>C17 &middot; SDL3 &middot; SDL_GPU on Vulkan &middot; Linux &middot; built on Neon Kit</sub></p>

---

Neon FPV (a working name) is a new game on Neon Kit whose design is still to be decided. Until it is, the code is the
engine's sample template, renamed: a ship at the bottom of the screen, waves of pods above it, with the engine's menus,
settings, high scores and achievements round it.

There are no pictures or clips yet: they come with the first milestone of the real game (`docs/media/shots.cfg`).

## ▸ Download and play

Nothing has been released yet. Once there is a release, ready-made Linux builds will be on the
[Releases page](../../releases) as `neon-fpv-<version>-linux-x86_64.tar.gz`: unpack it and start `./neon-fpv` in its
folder; nothing is built or installed. It will need a 64-bit (x86_64) PC, a Vulkan driver and a distribution from 2022
or newer (glibc 2.35: Ubuntu 22.04, Debian 12, Fedora 36 and later). `./neon-fpv --check` tests the computer without
playing (exit code 0: it runs here).

## ▸ Controls

**Controls:** the arrows or WASD move, Ctrl fires, Esc pauses. A gamepad works too.

| Action | Keyboard and mouse | Gamepad |
|---|---|---|
| Move | arrows or W / A / S / D | left stick or D-pad |
| Fire | left Ctrl | X |
| Pause, back | Esc | Start |
| Menus | arrows, Enter, Esc | D-pad, A, B |

These are the template's controls (the engine's default list, which also has JUMP on Space, DASH on left Shift and USE on E; the template uses none of them). Every control can be rebound (Settings > Controls), and
HOW TO PLAY explains the rest in the game.

## ▸ What's new

**0.0.1** (2026-11-29, unreleased): the groundwork: the repository in the layout of the games on Neon Kit, the
engine's sample template renamed, the release workflow and the documents. See [CHANGELOG.md](CHANGELOG.md).

## ▸ Build from source

It needs **Neon Kit 0.25.1 or later**, in a folder `neon-kit` beside this one (or named with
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
- **Debug keys:** F1 lists them (speed, clear the wave, skip a wave, immortal, reload the tuning file).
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
