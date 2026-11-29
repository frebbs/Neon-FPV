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
# Stage 1 of the design (DESIGN.md): the depth-buffered 3D pass, brushes, the
# test level and a free-flying camera.
# =============================================================================

# A short id (letters, digits, _): the game's folder in the build tree
# (<build>/kit/neon_fpv/) and the prefix of its test names (neon_fpv.systems...).
set(NEON_GAME_ID neon_fpv)

# The executable's name.
set(NEON_GAME_EXE neon_fpv)

# The oldest engine version this game builds with. The build stops with a
# clear message on an older engine; the engine's CHANGELOG.md says what each
# version changed for a game.
# The lit 3D pass and its shapes (render3d/depth3d.h, render3d/shape3d.h) are
# the engine's next version's (0.28): raised to 0.28 when the engine's branch
# that adds them merges and takes that number (its PLAN.md: only a merge to
# main gives out a version).
set(NEON_GAME_NEEDS_KIT 0.27)   # GAME_GPU_SHUTDOWN (0.26); GAME_FRAME_INPUT (0.27); render3d/depth3d.h, systems/nav3d.h, physics/brush3d.h, mover3d.h, pmove3d.h, the world kit: render3d/props3d.h, systems/doors3d.h, pickups3d.h, hazards3d.h (0.28)

# The game's own files in its release folder (the engine's
# tools/release/package.sh), each at its path in this repository.
set(NEON_GAME_RELEASE_FILES LICENSE assets/LICENSE assets/SOURCES.md assets/licenses)

# The game's own code, relative to this folder. New .c files go in this list.
set(NEON_GAME_SOURCES
        game/world.c
        game/world_draw.c
        game/scene3d.c
        game/pmove.c
        game/vitals.c
        game/shotgun.c
        game/weapons.c
        game/viewmodel_arms.c
        game/arms_draw.c
        game/hud_weapons.c
        game/dev_scene.c
        game/pickup.c
        game/monster.c
        game/monster_kinds.c
        game/monster_drone.c
        game/nav_world.c
        game/effects.c
        game/gibs.c
        game/decals.c
        game/gore.c
        game/gore_draw.c
        game/explosion.c
        game/barrel.c
        game/effects_draw.c
        game/fx_dev.c
        game/flora.c
        game/flora_draw.c
        game/combat.c
        game/campaign.c
        game/objective.c
        game/objective_draw.c
        game/hud_objective.c
        game/story.c
        game/dev_scene.c
        game/projectile.c
        game/monster_draw.c
        game/actor_draw.c
        game/zombie_draw.c
        game/alien_draw.c
        game/brute_draw.c
        game/drone_draw.c
        game/sound_pick.c
        game/viewmodel.c
        game/demo_bot.c
        game/bot_way.c
        game/backdrop.c
        game/ship.c
        game/loadout.c
        game/howto_pages.c
        game/level.c
        game/level_hangar.c
        game/level_outpost.c
        game/level_station.c
        game/level_forest.c
        game/level_draw.c
        game/door.c
        game/door_draw.c
)

# The game's own asset folders besides the engine's (sprites, backgrounds,
# music, sfx), copied beside the program: the surface detail pictures.
set(NEON_GAME_ASSET_FOLDERS textures)

# A Debug build optimises the game's few heavy METHOD files (the level's
# traces, the walking map, the trees; the engine does the same for its 3D
# pass and shapes, NEON_KIT_FAST_DEBUG):
# without it a Debug build plays at a fraction of the speed (the sanitizers
# and -O0 together), and a played Debug build stutters. The sanitizers stay
# on; the game's rules (world, combat, monsters, pmove) stay at -O0, to step
# through. -DNEON_FPV_FAST_DEBUG=OFF puts these back to -O0 too.
option(NEON_FPV_FAST_DEBUG "Optimise the game's heavy method files in a Debug build" ON)
if(NEON_FPV_FAST_DEBUG)
    set_source_files_properties(
            ${NEON_GAME_DIR}/game/level.c
            ${NEON_GAME_DIR}/game/level_draw.c
            ${NEON_GAME_DIR}/game/nav_world.c
            ${CMAKE_CURRENT_SOURCE_DIR}/src/systems/nav3d.c        # the engine's walking map (its folder: this file is included from there)
            ${CMAKE_CURRENT_SOURCE_DIR}/src/systems/nav3d_flow.c
            ${NEON_GAME_DIR}/game/bot_way.c
            ${NEON_GAME_DIR}/game/flora_draw.c
            PROPERTIES COMPILE_OPTIONS "$<$<CONFIG:Debug>:-O2>")
    # The engine's brush traces and brush grid (physics/, since Neon Kit
    # 0.28) are as hot: this file is read in the engine's CMakeLists.txt, so
    # CMAKE_CURRENT_SOURCE_DIR is the engine's folder.
    set_source_files_properties(
            ${CMAKE_CURRENT_SOURCE_DIR}/src/physics/brush3d.c
            ${CMAKE_CURRENT_SOURCE_DIR}/src/physics/brushgrid3d.c
            PROPERTIES COMPILE_OPTIONS "$<$<CONFIG:Debug>:-O2>")
endif()

# The game's own GPU shaders (NEON_GAME_SHADERS): none. The 3D pass's are the
# engine's (kit_depth3d.*, kit_shadow3d.*).

# The game's own command-line tools (tools/<name>.c), built on request as
# neon_<id>_<name>: tick_profile times the rules on every level.
set(NEON_GAME_TOOLS tick_profile)

# The game's own tests (tests/test_<name>.c in this folder).
set(NEON_GAME_TESTS fpv move combat monster level campaign kinds draw objective render fx flora gore weapons loadout door)
