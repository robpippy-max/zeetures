"""The desert bloom's sprites (weather stage 2; owner, 2026-11-27): our own
drawing, no game pixels, from the approved mock-up recipes (bloom_lib.py).
Each plant at six stages of its growth, frames stacked top to bottom
(openc2e-frames), for additions/bloom.cos and Weather's bloom:

- zbwf: spring wildflower clumps, 6 clumps x 6 stages (64 x 52)
- zbms: autumn mushroom clusters, 4 good then 2 toxic x 6 stages (44 x 40)
- zbcf: summer barrel cacti, 4 x 6 pictures (60 x 80): growing (3), grown
  without fruit, grown with its fruit, and again without (eaten)

Each picture stands its plant on its bottom row but two (the plant's
foot): the scripts set it on the ground a couple of px low, as the owner
asked for the mushrooms ("as if coming from a bit below the earth"). No
shadow is drawn on the ground under them.

    python3 bloom.py OUT_DIR
"""
import os
import sys
import numpy as np
from PIL import Image, PngImagePlugin
import bloom_lib as B

STAGES = [0.12, 0.28, 0.46, 0.64, 0.82, 1.0]

# no shadows on the ground under the plants (owner, 2026-11-27: "lose the
# plant shadows"): the recipes' cast and contact shadows are left out; the
# plants' own shading (darker at their feet) stays
B.Canvas.shadow = lambda self, *a, **k: None
B.Canvas.cast = lambda self, *a, **k: None


def save(path, frames):
    w, h = frames[0].size
    sheet = Image.new('RGBA', (w, h * len(frames)))
    for i, f in enumerate(frames):
        sheet.paste(f, (0, i * h))
    info = PngImagePlugin.PngInfo()
    info.add_text('openc2e-frames', str(len(frames)))
    sheet.save(path, pnginfo=info)
    print('wrote', path, len(frames), 'frames', w, 'x', h)


def hard(im):
    """hard-edged, as the game's sprites: what is see-through in part (the
    soft shadow on the ground, the edges) is checkered (ordered dither)
    rather than cut off, so the shadow lies on the sand as the game's other
    shadows do"""
    a = np.asarray(im).copy()
    h, w = a.shape[:2]
    bayer = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16.0
    ys, xs = np.mgrid[0:h, 0:w]
    keep = a[..., 3] / 255.0 > bayer[ys % 4, xs % 4] * 0.94 + 0.03
    a[..., 3] = np.where(keep, 255, 0).astype(np.uint8)
    return Image.fromarray(a, 'RGBA')


def flowers():
    return [hard(B.flowers_at(seed, t)) for seed in range(1, 7) for t in STAGES]


def mushrooms():
    out = []
    for seed, toxic in [(1, False), (2, False), (3, False), (4, False), (1, True), (2, True)]:
        for t in STAGES:
            out.append(hard(B.mushroom_cluster_at(seed, t, toxic=toxic)))
    return out


def cactus_grown(seed, scale, fruit):
    full = B.barrel_var(seed, fruit=fruit)
    if scale >= 1:
        return full
    w, h = full.size
    small = full.resize((max(1, int(w * scale)), max(1, int(h * scale))), Image.LANCZOS)
    out = Image.new('RGBA', (w, h))
    out.paste(small, ((w - small.width) // 2, h - small.height), small)
    return out


def cacti():
    out = []
    for seed in range(1, 5):
        for scale in (0.35, 0.6, 0.82):
            out.append(hard(cactus_grown(seed, scale, False)))
        out += [hard(cactus_grown(seed, 1, False)), hard(cactus_grown(seed, 1, True)), hard(cactus_grown(seed, 1, False))]
    return out


def main():
    d = sys.argv[1]
    os.makedirs(d, exist_ok=True)
    save(os.path.join(d, 'zbwf.png'), flowers())
    save(os.path.join(d, 'zbms.png'), mushrooms())
    save(os.path.join(d, 'zbcf.png'), cacti())


if __name__ == '__main__':
    main()
