# CLAUDE.md: Neon FPV

Guidance for Claude (and anyone else) working in this repository.
**Read HANDOVER.md (private, not in this repo) first** in every new session. It says where the work stands.

## Project
A new game built on **Neon Kit**, an engine for arcade games written in code (C17 + SDL3 / SDL_GPU on Vulkan, CMake).
**Neon FPV** is a working name: a first-person game whose design is NOT decided yet. [DESIGN.md](DESIGN.md) is a
skeleton to fill once it is. The code is still the engine's sample template (`../neon-kit/sample`: a fixed shooter),
renamed, so the repository builds, tests, packs and runs; it is replaced once the design is agreed.

This repository holds the GAME only: `game/` (its code and lists), `data/` (tuning, achievements), `tests/`, later
`assets/` and `tools/`. The engine (window, renderer, sound, menus, save files, the test runner) is its own repository,
expected beside this folder as `../neon-kit` (or named with `-DNEON_KIT_DIR=`). The IDE is CLion: it opens this
folder's `CMakeLists.txt` directly.

## Hardware
The one development and test machine is described in the engine's
[docs/HARDWARE.md](../neon-kit/docs/HARDWARE.md) (Ryzen 9 9950X, 64 GB, Radeon RX 7900 XT, three 4K screens, Arch
Linux, KDE on Wayland; a local ComfyUI shares the GPU). Wayland gives no way to inject keyboard input: use the
Debug build's `NEON_SCENE` and snapshot variables to look at the game.

## The engine: read before writing
- `../neon-kit/docs/MAKING_A_GAME.md`: **the guide.** The files a game has, and a recipe for every engine feature.
- `../neon-kit/ARCHITECTURE.md`: the layers, and the contract (what the engine calls in a game; the optional lists
  and hooks).
- `../neon-kit/CHANGELOG.md`: what each engine version changed for a game. This game says which it needs in
  `game.cmake` (`NEON_GAME_NEEDS_KIT`).
- Worked examples: `../neon-kit/orbit` (3D, a fighter with yaw, pitch and roll, a cockpit view, mouse-look) and
  `../lander` (Neon Skimmer: a full 3D game on the engine, in its own repository).

## Working rules
- **The game's code stays in this repository; the engine is not edited from here.** Anything another game could use
  goes into the engine: it is logged in `ENGINE_CANDIDATES.md` first, then added IN `../neon-kit`, on a branch
  there, under that repository's own rules (its CLAUDE.md: a test, the docs, a CHANGELOG entry, the example games and
  the games on it still passing). Then this game raises `NEON_GAME_NEEDS_KIT`. Ask before starting engine work.
- **The game always builds and its tests pass.** Rules live in the World (`game/world.c`), a pure function of seed and
  input: no drawing, no sound, no clock in it, so the tests run it headless. Events go out; the engine turns them into
  sounds, stats and achievements through the lists in `game/`.
- **No number a designer would tune in the code:** it goes in `game/tuning_list.h` and `data/tuning.cfg`, read as
  `tune.name`.
- **No malloc in the game loop**; fixed pools with `active` flags.
- **Everything drawn has a vector shape first;** a picture is an optional line in `game/art.def`.
- **Comment for a learner:** every file starts with a block saying its job; explain ownership, lifetimes, `const`,
  `sizeof`, arrays vs pointers.
- Size limits (a test enforces them): a `.c` or `.h` file at most 800 lines, a test file 1200, a function 80.
- A change is **done** only when: zero warnings (GCC, and Clang if non-trivial), the tests pass, clang-tidy is clean,
  it runs under ASan (with the bot playing, and the frames looked at), the docs are updated.
- The save folder is named in `game/game_info.h` (`neonfpv/neon-fpv`). Never change it once anyone has saves worth
  keeping.

## Build and run
`CMakePresets.json` has two profiles (CLion shows them): `debug` (`build/`) and `release` (`build-release/`, as
shipped: play and measure there).
```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j 30
./build/kit/neon_fpv/neon_fpv                 # Esc quits; Debug builds use ASan + UBSan
ctest --test-dir build -j 30 --output-on-failure   # the engine's tests with this game, and the game's own
cmake --build build --target tidy             # clang-tidy, must print no warnings
cd build/kit/neon_fpv && NEON_SCENE=bot NEON_SNAP=/tmp/shot NEON_SNAP_AT=4,12 ./neon_fpv   # Debug: the bot plays, two frames saved
NEON_NO_DIALOG=1 ./build/kit/neon_fpv/neon_fpv --check 60    # tests the computer: exit code 0, it runs
cmake --build build --target neon_neon_fpv_tick_profile && build/kit/neon_fpv/neon_neon_fpv_tick_profile 60   # the rules' tick times per level
cd build/kit/neon_fpv && NEON_BENCH=1 NEON_BENCH_WINDOW=1 ./neon_fpv   # the engine's benchmark: frame, update and draw times
../neon-kit/tools/release/package.sh . --out /tmp/fpv-release   # builds, tests and packs a Linux release
../neon-kit/tools/release/smoke.sh /tmp/fpv-release/<tarball>   # unpacks it in a fresh folder and runs --check
```
A Debug build compiles the heavy method files at -O2 (`NEON_FPV_FAST_DEBUG`, game.cmake), so it plays smoothly with the
sanitizers on; for a profile use a Release build. A build folder made before the game had `game/sfx.def` needs a clean
build (an engine gap: ENGINE_CANDIDATES.md). A snapshot run reads no input and writes no player files; a frame is raw BGRA 1920 x 1080
(`magick -size 1920x1080 -depth 8 bgra:shot_4.raw shot_4.png`). Scenes: `play`, `bot`, `launch`, `achievements`,
`howto`, `scores` (the engine's `core/snap.h`, `core/app_dev.c`).

## Assets and sound
Not started. Art is generated with the local ComfyUI; every prompt, seed and model licence is recorded with the asset.
Files go in `assets/sprites`, `assets/backgrounds`, `assets/music` and are listed in `game/art.def`, `game/sfx.def`,
`game/music.def`. A missing file is never an error: the vector shape is drawn.

## What goes in the repository
Everything tracked is written to be read by the public: code, comments and documents are **impersonal**. No records
of conversations between people or with an AI agent, no "who asked for what", no private circumstances. State
decisions and their reasons as facts ("Decided 2026-11-29: ..."). Session memory that cannot be public goes in
`NOTES.local.md` (gitignored, kept only on the development machine): read it at the start of a session, add to it at
the end.

## The maintainer's review (important)
Everything that is merged was viewed, played, heard or read by the maintainer and approved; a short "yes", "merge"
or "go ahead" means exactly that. In any document, never describe approved work as untried, unfinished or waiting
for a look. Write "reviewed and approved by the maintainer". Work not yet shown is described as awaiting review in
chat only.

## Git workflow
- **Never work on `main` directly** (after the first commit). Each feature gets its own branch (`feature/...`).
- Commit when the maintainer approves; merging to `main` needs a go-ahead. After a merge, delete the branch.
- Commit messages end with the Co-Authored-By attribution line.
- **Remotes:** `origin` is a private GitLab. The public GitHub copy (`frebbs/Neon-FPV`) is made from a filtered clone
  by a publish script outside this repository (the author's address rewritten, HANDOVER.md left out, the clips on a
  `media` branch): never add a GitHub remote here. Don't push anywhere unless asked.

## Documentation
Keep current as part of each change: `HANDOVER.md` (end of every session: state, branch, next steps, open questions),
`README.md` (what a player or builder needs, to the engine's `docs/README_STANDARD.md`), `ABOUT.md` (the pitch and
controls the README and the release start with), `CHANGELOG.md`, `DESIGN.md` (what the game is), `TECH_DEBT.md`
(shortcuts taken knowingly) and `ENGINE_CANDIDATES.md` (what should move into the engine, and its gaps).
