# Licences of the tools that made the assets

The licence text here is the copy pinned for the other games on Neon Kit (retrieved 2026-11-26 from the source named
at the top of the file); the same model file made this game's assets. What it made, with prompts and seeds, is in
[../SOURCES.md](../SOURCES.md).

| Assets | Model / tool | Licence | File |
|---|---|---|---|
| Every picture in `textures/` (generated 2026-11-29) | Z-Image-Turbo (Tongyi-MAI), weights from the ComfyUI repackage `Comfy-Org/Z-Image-Turbo` (tagged apache-2.0), with its text encoder `qwen_3_4b` and VAE `ae` as ComfyUI packages them | Apache 2.0 | [z-image-turbo_LICENSE.txt](z-image-turbo_LICENSE.txt) |
| The tiling and evening out of those pictures | `tools/make_textures.py` (this repository, NumPy, Pillow, SciPy) | the game's code licence (`LICENSE`) | |
