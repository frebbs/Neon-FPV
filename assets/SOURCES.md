# Sources of the game's assets

Every file in `textures/` (the surface detail pictures, the engine's `render3d/depth3d_detail.c`) was generated on 2026-11-29
with **Z-Image-Turbo** (text to image, 1024 x 1024, 8 steps, cfg 1, sampler `res_multistep`, scheduler `simple`,
16-bit) through the local ComfyUI, art project `neon_fpv_textures` (base seed 4127; each key's seed below; the artkit
CLI derives a key's seed from the project's, so a key always remakes its picture), then made into a seamless
greyscale tile by `tools/make_textures.py`. Two or three candidates were made for each and the one named here was
chosen by eye (the first metal and concrete prompts came out nearly blank; the prompts below are the second or third
wording). Licences: [licenses/README.md](licenses/README.md) (the models); the pictures themselves are CC BY-NC 4.0 ([LICENSE](LICENSE)).

## Processing (tools/make_textures.py)

1. The picture's grey (luminance) is taken and a margin cropped off each edge (40 pixels; the concrete more, below).
2. Its slow changes in brightness (wider than a 90-pixel blur) are evened out, so the repeat does not show as a grid
   of lighter and darker squares.
3. It is made seamless across, then down, by cross-fading its two ends over 200 pixels (the tile is that much
   shorter than the picture; the cross-faded band keeps its contrast). Every feature appears once per tile.
4. It is scaled to 1024 x 1024 wrapping round its edges, evened out again (periodic), spread to a fixed contrast round
   the middle grey (standard deviation 0.14) and saved as an 8-bit grey PNG.

`--check` writes each tile 3 x 3 beside it for looking at the seams. The game evens each picture out again when it
loads it, so one tuned strength means the same on all.

| File | Used for | Key | Seed | Crop | Prompt |
|---|---|---|---|---|---|
| `textures/grime.png` | decks, walls, hull plating (`SURFACE_GRIME`) | `grime3_a` | 751125505878114200 | 40 px each side | close-up photograph of an old worn steel deck plate seen straight on, dense fine scratches in every direction, scuff marks, dark oil smudges and grime streaks, dull grey metal, even flat lighting, no shadows, no objects, no text, no frame, fills the whole frame edge to edge, high detail |
| `textures/plating.png` | trim and crates (`SURFACE_PLATING`) | `plating_a` | 8866478229686524128 | 40 px each side | flat seamless tileable texture swatch, viewed straight on, orthographic, even soft flat lighting, no shadows, no horizon, no frame, no border, no objects, no text, fills the whole frame edge to edge, high detail, small evenly spread detail at one uniform scale, no large features, sci-fi grey metal hull plating, a grid of many small rectangular panels with thin recessed seams, a few rivets, faint scuffs and wear on the panel edges, mid grey tones |
| `textures/concrete.png` | the forest's ruins (`SURFACE_CONCRETE`) | `concrete3_a` | 5696306072505262087 | 40 px each side, plus 220 px more off the top (its drips would repeat as a band) and 60 off the bottom | close-up photograph of a rough old grey concrete wall seen straight on, many small air holes and pits, dark water stains and drips, fine hairline cracks, even flat lighting, no shadows, no objects, no text, no frame, fills the whole frame edge to edge, high detail |
| `textures/rock.png` | rock, sand, the forest's moss, stones round boulders (`SURFACE_ROCK`) | `rock2_a` | 2341306120967059144 | 40 px each side | flat seamless tileable texture swatch, viewed straight on, orthographic, even soft flat lighting, no shadows, no horizon, no frame, no border, no objects, no text, fills the whole frame edge to edge, high detail, small evenly spread detail at one uniform scale, no large features, rough grey sandstone rock surface with fine grain, small pits, thin cracks and grains of sand, mid grey tones |
| `textures/organic.png` | alien bark, fungus caps and stalks (`SURFACE_ORGANIC`) | `organic_a` | 2296719388963322850 | 40 px each side | flat tileable texture swatch of alien tree bark seen straight on, long fibrous ridges and grooves, small scales and pores, even soft flat lighting, no shadows, no perspective, no objects, no text, uniform mid grey tone, fills the whole frame |
