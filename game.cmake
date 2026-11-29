# =============================================================================
# game.cmake: what Neon FPV adds to the engine's build
#
# The game is built ON Neon Kit (the engine, its own repository): the engine's
# CMakeLists.txt includes this file because this folder is named in
# NEON_GAMES (CMakeLists.txt here does that). This file says what the game is
# called and which source files it has; the engine does the rest.
# What else may be set here (generated files, more asset folders, tools,
# definitions): the engine's docs/MAKING_A_GAME.md.
#
# The code is still the engine's sample template (sample/), renamed; it is
# replaced once the design is agreed (HANDOVER.md).
# =============================================================================

# A short id (letters, digits, _): the game's folder in the build tree
# (<build>/kit/neon_fpv/) and the prefix of its test names (neon_fpv.systems...).
set(NEON_GAME_ID neon_fpv)

# The executable's name.
set(NEON_GAME_EXE neon_fpv)

# The oldest engine version this game builds with. The build stops with a
# clear message on an older engine; the engine's CHANGELOG.md says what each
# version changed for a game.
set(NEON_GAME_NEEDS_KIT 0.25.1)

# The game's own files in its release folder (the engine's
# tools/release/package.sh), each at its path in this repository.
set(NEON_GAME_RELEASE_FILES LICENSE)

# The game's own code, relative to this folder. New .c files go in this list.
set(NEON_GAME_SOURCES
        game/world.c
        game/world_draw.c
        game/demo_bot.c
        game/backdrop.c
        game/ship.c
        game/howto_pages.c
)

# The game's own tests (tests/test_<name>.c in this folder).
set(NEON_GAME_TESTS fpv)
