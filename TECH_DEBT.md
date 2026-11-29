# Technical debt

Shortcuts taken knowingly, with the reason and what paying each one back needs. Each gets a number (TD-001, ...) and
stays listed once paid, marked "(paid)" with the date.

| Id | Shortcut | Why | Paying it back |
|---|---|---|---|
| TD-001 (paid 2026-11-29) | The 3D pass's GPU objects were never released; under ASan the exit reported small leaks from the Vulkan driver. | The engine had no hook to release a game's GPU objects. | Paid: the engine's `GAME_GPU_SHUTDOWN` (0.26) calls `fpv_gpu_shutdown`, which runs `depth3_shutdown`; the ASan run exits clean. |
| TD-002 | `game/depth3d/` reads `Renderer` fields directly (`gpu`, `cmd`, `scene_width`, `collecting`). | No documented way for a game to add its own GPU passes. | Moving `depth3d` into the engine, or an engine function that hands a game the frame's command buffer and scene size. |
| TD-003 | Every level face is sent to the GPU every frame (no static vertex buffer, no culling of faces hidden between brushes). | Simple, and far inside the budget for the test level (a few thousand triangles of 87,000). | A static buffer for the level's faces built once, and culling faces covered by touching brushes, when levels grow. |
| TD-004 | The mouse turns the view once per 60 Hz tick, interpolated for drawing: a small delay on fast screens. | The rules own the view so the bot and the tests can drive it. | Apply the mouse's motion since the last tick to the drawn view too (drawing only), if it is felt. |
| TD-005 | `level_trace` tests the box against every brush of the level (a bounding-box test first), with no spatial tree. | Simple, and quick for the hangar's ~70 brushes; several traces a tick cost little. | A spatial tree (a BSP, a grid or a bounding-volume tree) over the brushes when levels grow to hundreds of them. |
| TD-007 | The zombie's walking map (`game/nav.c`) is built at every game start (about 0.2 s in a Debug build for the hangar). | Simple: the map always matches the level built. | Build it once per level and keep it, or bake it, if starts feel slow. |
| TD-008 | The stage 4 events play the engine's arcade synth sounds (`game/sounds.def`). | Sound and music are an open design question. | The game's own sounds once that is decided. |
| TD-006 | The box traces have no edge bevels where two slanted faces of a brush meet (Quake adds them), only the box's own six planes: a box can stop a hair short near such an edge. | The hangar's brushes are boxes, ramps and prisms, where it barely shows. | Add the bevel planes of the edges between slanted faces when building a brush, if it is ever felt. |
| TD-009 | The drone's bolts aim where the player is, with no lead on a moving player. | Simple; a strafing player dodges them, which plays well. | Lead the shot by the player's velocity and the bolt's flight time, if they feel too easy. |
| TD-010 | The demo bot walks each level's route and fights but never heads for the exit: the attract mode never finishes a level. | The route was enough to show the levels. | A last leg to the exit once the level is clear, or a nav path to it. |
| TD-011 | The kinds' dying time is the zombie's (`zombie_dying_time`) for all of them. | Their falls looked right with it. | A `kind_dying_time` row if a kind needs its own. |
