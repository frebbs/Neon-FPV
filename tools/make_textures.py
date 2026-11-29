#!/usr/bin/env python3
"""tools/make_textures.py: generated pictures -> the game's surface detail textures

The surface detail pictures in assets/textures/ (see render3d/depth3d_detail.c
and assets/SOURCES.md) start as images generated with the local ComfyUI
(Z-Image-Turbo, through the artkit CLI). A generated image is a photo-like
swatch: it does not repeat without a seam, and it often has a slow change in
brightness across it (a vignette, a gradient). This tool makes each one a
seamless greyscale tile:

  1. Read it and take its grey (luminance), 0..1.
  2. Crop a margin round the edge (models sometimes draw a frame or a card).
  3. Even out its SLOW changes in brightness: subtract a wide blur of it, so
     the repeat does not show as a grid of lighter and darker squares.
  4. Make it REPEAT with no seam, first across, then down (a cross-fade of
     its two ends): the tile is OVERLAP pixels shorter than the image, and
     its first OVERLAP pixels fade from the image's last ones into its own,
     out(x) = mix(img(x + n - OVERLAP), img(x), t(x)) with t 0 -> 1. Its
     first pixel is then img(n - OVERLAP), which follows its last one,
     img(n - OVERLAP - 1): the right edge runs on into the left. Everything
     else is the picture as it was, each feature once. Mixing two unrelated
     patches would fade the contrast in the band, so the mix is divided by
     sqrt(t^2 + (1 - t)^2): the same spread everywhere.
  5. Scale it to SIZE square, wrapping round its edges (so it still repeats),
     even out its slow changes once more (a periodic blur by the FFT), and
     spread it to a fixed contrast round the middle grey.
  6. Save it as an 8-bit grey PNG. With --check, also a 3 x 3 tiling of it
     beside the file (name_check.png) to look at the seams by eye.

Run it with the Python that has numpy, Pillow and SciPy (ComfyUI's venv here):
    ~/ai/ComfyUI/.venv/bin/python tools/make_textures.py --check
It reads the art project's images (ART below), writes assets/textures/.
"""

import argparse
import glob
import os
import sys

import numpy as np
from PIL import Image
from scipy import ndimage

# The art project's output folder (artkit: ~/projects/<project>/out/).
ART = os.path.expanduser("~/projects/neon_fpv_textures/out")
SIZE = 1024          # the textures' size (DEPTH3_DETAIL_SIZE in the engine's render3d/depth3d.h)
MARGIN = 40          # pixels cropped off each edge first
SLOW_SIGMA = 90.0    # pixels: changes slower than this blur are evened out
SPREAD = 0.14        # the result's standard deviation round 0.5
OVERLAP = 200        # pixels the two ends of a tile are cross-faded over

# texture name -> (the artkit key chosen, extra pixels cropped off its top
# and bottom: the concrete's drips along the top would repeat as a band)
TEXTURES = {
    "grime":    ("grime3_a", 0, 0),
    "plating":  ("plating_a", 0, 0),
    "concrete": ("concrete3_a", 220, 60),
    "rock":     ("rock2_a", 0, 0),
    "organic":  ("organic_a", 0, 0),
}


def source_for(key):
    """The generated PNG for an artkit key (key_<seed>.png)."""
    found = sorted(glob.glob(os.path.join(ART, key + "_*.png")))
    found = [f for f in found if os.path.basename(f)[len(key) + 1:-4].isdigit()]
    if not found:
        sys.exit("no generated image for key %s in %s" % (key, ART))
    return found[0]


def grey(path):
    rgb = np.asarray(Image.open(path).convert("RGB"), dtype=np.float64) / 255.0
    return rgb[..., 0] * 0.299 + rgb[..., 1] * 0.587 + rgb[..., 2] * 0.114


def even_out(img, sigma, wrap):
    """Subtracts the slow changes (a wide Gaussian blur), keeping the average."""
    slow = ndimage.gaussian_filter(img, sigma, mode="wrap" if wrap else "reflect")
    return img - slow + img.mean()


def seamless_axis(img, axis):
    """Step 4 along one axis (0: down, 1: across)."""
    img = np.moveaxis(img, axis, 0)   # work down the first axis
    n = img.shape[0]
    mean = img.mean()
    t = 0.5 - 0.5 * np.cos(np.pi * (np.arange(OVERLAP) + 0.5) / OVERLAP)   # 0 -> 1, smooth
    t = t[:, None]
    head = img[:OVERLAP] - mean           # the picture's own start
    tail = img[n - OVERLAP:] - mean       # its end, laid over the start
    band = mean + (t * head + (1.0 - t) * tail) / np.sqrt(t * t + (1.0 - t) * (1.0 - t))
    out = np.concatenate([band, img[OVERLAP:n - OVERLAP]], axis=0)
    return np.moveaxis(out, 0, axis)


def scale_wrapped(img, size):
    """Scales to size x size keeping it seamless: a 3 x 3 tiling is scaled,
    and its middle tile taken."""
    h, w = img.shape
    big = np.tile(img, (3, 3))
    pic = Image.fromarray(big.astype(np.float32), mode="F").resize((size * 3, size * 3), Image.LANCZOS)
    out = np.asarray(pic, dtype=np.float64)
    return out[size:2 * size, size:2 * size]


def make(name, key, top, bottom, out_dir, check):
    src = source_for(key)
    img = grey(src)[MARGIN + top:-(MARGIN + bottom), MARGIN:-MARGIN]
    img = even_out(img, SLOW_SIGMA, wrap=False)
    img = seamless_axis(img, 1)
    img = seamless_axis(img, 0)
    img = scale_wrapped(img, SIZE)
    img = even_out(img, SLOW_SIGMA * SIZE / 1024.0, wrap=True)
    img = 0.5 + (img - img.mean()) / max(img.std(), 1e-6) * SPREAD
    byte = (np.clip(img, 0.0, 1.0) * 255.0 + 0.5).astype(np.uint8)
    path = os.path.join(out_dir, name + ".png")
    Image.fromarray(byte, mode="L").save(path, optimize=True)
    print("%-9s <- %s" % (name, os.path.basename(src)))
    if check:
        Image.fromarray(np.tile(byte, (3, 3)), mode="L").resize((1536, 1536)).save(
            os.path.join(out_dir, name + "_check.png"))


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    here = os.path.dirname(os.path.abspath(__file__))
    parser.add_argument("--out", default=os.path.join(here, "..", "assets", "textures"))
    parser.add_argument("--check", action="store_true", help="also write a 3 x 3 tiling of each, name_check.png")
    args = parser.parse_args()
    os.makedirs(args.out, exist_ok=True)
    for name, (key, top, bottom) in TEXTURES.items():
        make(name, key, top, bottom, args.out, args.check)


if __name__ == "__main__":
    main()
