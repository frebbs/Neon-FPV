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
        game/level.c
        game/level_hangar.c
        game/level_draw.c
        game/depth3d/depth3d.c
        game/brush3d/brush3d.c
)

# The game's own GPU shaders (game/shaders/), compiled to SPIR-V into the
# engine's shader folder of the build, which is copied beside the program
# with the engine's own (render/shader.h loads them by name from there).
# The engine has no list for a game's shaders yet (ENGINE_CANDIDATES.md):
# this does what its own shader rule does, and hangs the result on the
# engine's shader target so the copy step comes after it.
set(neon_fpv_shader_outputs "")
foreach(shader game/shaders/depth3d.vert game/shaders/depth3d.frag)
    get_filename_component(shader_name ${shader} NAME)
    set(spv ${CMAKE_CURRENT_BINARY_DIR}/shaders/${shader_name}.spv)
    add_custom_command(
            OUTPUT ${spv}
            COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_CURRENT_BINARY_DIR}/shaders
            COMMAND ${NEON_SHADER_COMPILER} ${NEON_GAME_DIR}/${shader} -o ${spv}
            DEPENDS ${NEON_GAME_DIR}/${shader}
            COMMENT "Compiling the game's shader ${shader_name}")
    list(APPEND neon_fpv_shader_outputs ${spv})
endforeach()
add_custom_target(neon_fpv_shaders DEPENDS ${neon_fpv_shader_outputs})
add_dependencies(neon_shaders neon_fpv_shaders)

# The game's own tests (tests/test_<name>.c in this folder).
set(NEON_GAME_TESTS fpv)
