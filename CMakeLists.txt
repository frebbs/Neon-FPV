# =============================================================================
# CMakeLists.txt: builds this game ON the Neon Kit engine
#
# This repository is a GAME FOLDER: its own code (game/), data (data/), art
# (assets/), tests (tests/) and tools (tools/). Everything else (the window,
# the renderer, sound, menus, save files, the test runner) is the engine,
# Neon Kit, which lives in its own repository. This file only finds the
# engine and hands it this folder; game.cmake says what the game adds.
#
#     cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
#     cmake --build build
#     ./build/kit/neon_fpv/neon_fpv
#     ctest --test-dir build --output-on-failure
#
# The engine is looked for beside this folder (../neon-kit). Anywhere else:
#     cmake -S . -B build -DNEON_KIT_DIR=/path/to/neon-kit
# CLion reads this file directly, so the targets appear in its run
# configurations as before.
# =============================================================================

cmake_minimum_required(VERSION 3.25)

project(NeonFPV
        VERSION 0.0.1
        DESCRIPTION "Neon FPV (a working name): a game on Neon Kit, its design to be decided"
        LANGUAGES C)

# Default to a Debug build when none is chosen (CLion normally picks one for us).
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)   # compile_commands.json, for clangd and other tools

set(NEON_KIT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../neon-kit" CACHE PATH "The folder of the Neon Kit engine")
if(NOT EXISTS "${NEON_KIT_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "The Neon Kit engine was not found at ${NEON_KIT_DIR}. Put it beside this folder, or pass -DNEON_KIT_DIR=/path/to/neon-kit.")
endif()

# The engine builds every folder named in NEON_GAMES: here, only this one.
# (FORCE: this build is always of this game, whatever a cache remembers.)
set(NEON_GAMES "${CMAKE_CURRENT_SOURCE_DIR}" CACHE STRING "The game folders the engine builds" FORCE)

enable_testing()                                    # so that ctest, run in this build folder, finds the engine's tests
add_subdirectory("${NEON_KIT_DIR}" kit)             # the engine's CMakeLists.txt, built into <build>/kit/

# NEON_KIT_DIR is a CACHE entry: once a build folder is configured it keeps the
# first path it was given, even if the engine moves later. Printing the path
# and the engine's version at every configure shows which copy is in use.
# (PROJECT_VERSION is the engine's own variable, read from its folder's scope.)
get_directory_property(neon_kit_version DIRECTORY "${NEON_KIT_DIR}" DEFINITION PROJECT_VERSION)
message(STATUS "Neon Kit ${neon_kit_version} at ${NEON_KIT_DIR}")
