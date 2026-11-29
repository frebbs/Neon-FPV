# Technical debt

Shortcuts taken knowingly, with the reason and what paying each one back needs. Each gets a number (TD-001, ...) and
stays listed once paid, marked "(paid)" with the date.

| Id | Shortcut | Why | Paying it back |
|---|---|---|---|
| TD-001 | The 3D pass's GPU objects (`game/world_draw.c`, a static `Depth3`) are made on the first frame and never released; under ASan the exit reports small leaks from the Vulkan driver. | The engine has no hook for a game to release GPU objects before it destroys the device. | The engine hook `GAME_GPU_SHUTDOWN` (ENGINE_CANDIDATES.md), then `depth3_shutdown` in it. |
| TD-002 | `game/depth3d/` reads `Renderer` fields directly (`gpu`, `cmd`, `scene_width`, `collecting`). | No documented way for a game to add its own GPU passes. | Moving `depth3d` into the engine, or an engine function that hands a game the frame's command buffer and scene size. |
| TD-003 | Every level face is sent to the GPU every frame (no static vertex buffer, no culling of faces hidden between brushes). | Simple, and far inside the budget for the test level (a few thousand triangles of 87,000). | A static buffer for the level's faces built once, and culling faces covered by touching brushes, when levels grow. |
| TD-004 | The mouse turns the view once per 60 Hz tick, interpolated for drawing: a small delay on fast screens. | The rules own the view so the bot and the tests can drive it. | Apply the mouse's motion since the last tick to the drawn view too (drawing only), if it is felt. |
