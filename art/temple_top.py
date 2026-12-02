"""The temple's top floor (owner, 2026-11-27, with a marked screenshot): made
on the player's own machine from their installed Creatures 2
(bring-your-own-data: only this recipe is part of the project, never the
game's pixels). additions/temple-top.cos places the pictures.

The stone temple east of the long rope bridge has a long slab across its
front (its top at y 396, x 4183-4894), above the ground floor where the
cage lift (3 2 2, cage x 4172-4275) stops. The lift now goes up one more
floor, onto the slab, and:

- ztcl: the twisted column at the slab's west end (x 4078-4144, y 407-606),
  copied so it is drawn in front of creatures walking past it below.
- ztpc: behind everything, the lift's painted mechanism (a cog, a pale
  wheel, its belts and a coiled green cable, on the wall under the slab at
  x 4212-4280, y 476-560) painted out with the stone around it, and the
  lift's two cables carried on up to the new pulley's wheel (its middle at
  y 196; the pulley on its swan-neck bracket is our own drawing,
  art/temple_pulley.py, owner 2026-11-27, variant A weathered by the desert).
- ztbc and ztbl: the great bell (x 4577-4747, y 113-278), which swings. ztbc
  paints the bell out of the background (the sky either side carried
  across, the stones either side of its skirt carried inward); ztbl is the
  bell turned about the top of its dome (4662, 118): frame 0 still, 1-3 swung east
  by 0.9, 1.8 and 2.6 degrees, 4-6 west by the same.

    python3 temple_top.py C2_DIR USER_DATA_DIR [MOCKUP.png]

writes USER_DATA_DIR/Images/ztcl.png, ztpc.png, ztbc.png and ztbl.png (top-left corners in TOPLEFT below), and with a third argument a
mock-up of the temple with every piece in place (the bell at frame 3).
"""
import sys
import os
import math
import numpy as np
from PIL import Image, PngImagePlugin
from background import region

FLOOR = 396                      # the slab's top: the new floor
# the column
CL_X0, CL_Y0, CL_X1, CL_Y1 = 4074, 407, 4148, 607
# the painted mechanism under the slab
MX0, MY0, MX1, MY1 = 4210, 474, 4282, 562
WHEEL = (4257.5, 505.5, 9.5)     # the pale wheel: centre and radius
CABLES = (4221, 4263)            # the painted cables under the mechanism (for its mask)
CABLE_COLS = (4221, 4261)        # the cables drawn: their first black column, as at y 562
GRAIN_X0 = 4306                  # plain stones east of the mechanism, for grain
PC_Y0 = 196                      # the cables from the new wheel's middle down (art/temple_pulley.py)
# the bell
BX0, BY0, BX1, BY1 = 4548, 106, 4776, 288
PIVOT = (4662.0, 118.0)          # where the hanger rods meet the dome
BELL_TOP, BELL_BOTTOM = 113, 276   # the whole bell, its crown loop and dome too
COVER_TOP = 113
ANGLES = [0.0, 0.9, 1.8, 2.6, -0.9, -1.8, -2.6]   # gentle: a great bell, and its rods stay joined

TOPLEFT = {
    'ztcl': (CL_X0, CL_Y0),
    'ztpc': (MX0, PC_Y0),
    'ztbc': (BX0, BY0),
    'ztbl': (BX0, BY0),
}


def rgb(c2, x0, y0, x1, y1):
    im = region(c2, x0, y0, x1, y1)
    a = np.asarray(im if hasattr(im, 'size') and not isinstance(im, np.ndarray) else im)
    return np.asarray(a)[..., :3].astype(np.float32)


def rgba_of(rgbf, alpha):
    out = np.zeros(rgbf.shape[:2] + (4,), np.uint8)
    out[..., :3] = np.clip(rgbf + 0.5, 0, 255).astype(np.uint8)
    out[..., 3] = np.clip(alpha * 255 + 0.5, 0, 255).astype(np.uint8)
    return out


def dilate(m, n=1):
    for _ in range(n):
        d = m.copy()
        d[1:] |= m[:-1]
        d[:-1] |= m[1:]
        d[:, 1:] |= m[:, :-1]
        d[:, :-1] |= m[:, 1:]
        m = d
    return m


def inpaint(img, hole, rounds=400):
    """Fill the hole from its edges inward (each pass, every hole pixel with
    a known neighbour takes their mean), then a few smoothing passes over the
    filled part."""
    img = img.copy()
    known = ~hole
    h, w = hole.shape
    for _ in range(rounds):
        if known.all():
            break
        acc = np.zeros_like(img)
        cnt = np.zeros((h, w), np.float32)
        for dy, dx in ((-1, 0), (1, 0), (0, -1), (0, 1), (-1, -1), (-1, 1), (1, -1), (1, 1)):
            src = np.roll(np.roll(img, dy, 0), dx, 1)
            k = np.roll(np.roll(known, dy, 0), dx, 1)
            if dy == -1: k[-1, :] = False
            if dy == 1: k[0, :] = False
            if dx == -1: k[:, -1] = False
            if dx == 1: k[:, 0] = False
            acc += src * k[..., None]
            cnt += k
        grow = (~known) & (cnt > 0)
        img[grow] = acc[grow] / cnt[grow][:, None]
        known = known | grow
    return img


# ---- the column ---------------------------------------------------------

def column(c2):
    a = rgb(c2, CL_X0, CL_Y0, CL_X1, CL_Y1)
    r, g, b = a[..., 0], a[..., 1], a[..., 2]
    warm = (r > b + 10)              # stone, not the blue mountain and sky
    h, w = warm.shape
    ys, xs = np.mgrid[0:h, 0:w]
    wx, wy = xs + CL_X0, ys + CL_Y0
    # the column's own width (its capital and base a little wider), so the
    # warm stones and dirt beside it are left out
    inside = (wx >= 4078) & (wx <= 4143)
    inside &= ~((wy > 432) & (wy < 576) & ((wx < 4082) | (wx > 4140)))
    m = warm & inside
    # keep the one big piece (the column), drop specks
    m = dilate(~dilate(~m, 1), 1)
    alpha = m.astype(np.float32)
    return rgba_of(a, alpha)


# ---- the mechanism and its old place -------------------------------------

def components(m):
    """Connected pieces of a mask (4-neighbour), as (size, mask) pairs."""
    h, w = m.shape
    seen = np.zeros_like(m)
    out = []
    for y0 in range(h):
        for x0 in range(w):
            if not m[y0, x0] or seen[y0, x0]:
                continue
            stack = [(y0, x0)]
            seen[y0, x0] = True
            piece = []
            while stack:
                y, x = stack.pop()
                piece.append((y, x))
                for yy, xx in ((y - 1, x), (y + 1, x), (y, x - 1), (y, x + 1)):
                    if 0 <= yy < h and 0 <= xx < w and m[yy, xx] and not seen[yy, xx]:
                        seen[yy, xx] = True
                        stack.append((yy, xx))
            pm = np.zeros_like(m)
            ys, xs = zip(*piece)
            pm[list(ys), list(xs)] = True
            out.append((len(piece), pm))
    return out


def mechanism_mask(a):
    """The mechanism's pixels: iron black and the cable's olive and yellow
    are short of blue (blue under half the green), the sandstone and its
    shadowed joints are not; plus the pale wheel. Only pieces of some size
    that touch the mechanism's middle are kept (no specks)."""
    r, g, b = a[..., 0], a[..., 1], a[..., 2]
    h, w = r.shape
    ys, xs = np.mgrid[0:h, 0:w]
    wx, wy = xs + MX0, ys + MY0
    lum = 0.3 * r + 0.59 * g + 0.11 * b
    metal = (b < 0.5 * g) | (lum < 26)
    wheel = (wx - WHEEL[0]) ** 2 + (wy - WHEEL[1]) ** 2 <= WHEEL[2] ** 2
    m = metal | wheel
    keep = np.zeros_like(m)
    for size, pm in components(m):
        if size >= 25:
            keep |= pm
    # the cables below the wheel are the lift's, not the mechanism's
    cable = np.zeros_like(keep)
    for cx in CABLES:
        cable |= (wx >= cx - 1) & (wx <= cx + 2) & (wy > 516)
    return keep, cable


def cable_layer(h, w, x0, y0, y_from):
    """The two cables, as the painted ones are where they meet them (y 562):
    two black columns with a soft one on their west side (left cable x
    4220-4222, right cable x 4260-4262; the painted right one drifts west
    as it goes down), from y_from down."""
    col = np.zeros((h, w, 3), np.float32)
    al = np.zeros((h, w), np.float32)
    for cx in CABLE_COLS:
        for dx, k in ((-1, 0.65), (0, 1.0), (1, 1.0)):
            x = cx + dx - x0
            if 0 <= x < w:
                y = max(0, y_from - y0)
                al[y:, x] = np.maximum(al[y:, x], k)
                col[y:, x] = (14, 12, 10)
    return col, al


def old_place(c2):
    """ztpc: the old place painted out, and the cables from under the arm."""
    a = rgb(c2, MX0, MY0, MX1, MY1)
    m, cable = mechanism_mask(a)
    hole = dilate(m | cable, 2)
    filled = inpaint(a, hole)
    # stone grain over the filled part, from plain stones of the same
    # courses further east (x 4306-4378)
    shifted = rgb(c2, GRAIN_X0, MY0, GRAIN_X0 + (MX1 - MX0), MY1)
    grain = shifted - (np.roll(shifted, 1, 0) + np.roll(shifted, -1, 0) + np.roll(shifted, 1, 1) + np.roll(shifted, -1, 1)) / 4
    filled[hole] += 0.6 * grain[hole]
    h = MY1 - PC_Y0
    w = MX1 - MX0
    col = np.zeros((h, w, 3), np.float32)
    al = np.zeros((h, w), np.float32)
    off = MY0 - PC_Y0
    col[off:] = filled
    al[off:] = hole.astype(np.float32)
    cc, ca = cable_layer(h, w, MX0, PC_Y0, PC_Y0)
    col = col * (1 - ca[..., None]) + cc * ca[..., None]
    al = np.maximum(al, ca)
    return rgba_of(col, al)


# ---- the bell -------------------------------------------------------------

def bell_mask(a):
    """The bell within (BX0, BY0)-(BX1, BY1): bronze against the sky row by
    row down to its flange, then its skirt's known edges."""
    h, w = a.shape[:2]
    r, b = a[..., 0], a[..., 2]
    sky = b > r + 12
    m = np.zeros((h, w), bool)
    cx = int(PIVOT[0]) - BX0
    for y in range(BELL_TOP - BY0, BELL_BOTTOM - BY0 + 1):
        wy = y + BY0
        if wy < 214:
            x0 = cx
            while x0 > 0 and not sky[y, x0 - 1]:
                x0 -= 1
            x1 = cx
            while x1 < w - 1 and not sky[y, x1 + 1]:
                x1 += 1
            if wy < 133:
                x0, x1 = max(x0, 4606 - BX0), min(x1, 4720 - BX0)   # the dome's top, not the rods
            else:
                x0, x1 = max(x0, 4575 - BX0), min(x1, 4749 - BX0)
        elif wy < 224:
            x0, x1 = 4576 - BX0, 4748 - BX0   # the flange
        elif wy < 270:
            x0, x1 = 4579 - BX0, 4746 - BX0   # the skirt
        else:
            x0, x1 = 4576 - BX0, 4748 - BX0   # the lip
        # (owner, 2026-11-27: slivers of the stones beside the skirt and of
        # the sky swung with it) from the dome's lower shoulder down, the
        # bell's own edges, measured from the background pixel by pixel (the
        # stone blocks beside it touch it, and in shadow are nearly its
        # colour); above, its edge against the sky as found
        if wy >= 194:
            edges = ((199, None, 4732), (210, 4587, 4732), (212, 4587, 4734), (213, 4582, 4734),
                     (217, 4582, 4738), (224, 4577, 4746), (265, 4587, 4736), (268, 4580, 4745),
                     (BELL_BOTTOM + 1, 4577, 4745))
            for upto, l, r in edges:
                if wy < upto:
                    if l is not None:
                        x0 = l - BX0
                    x1 = min(x1, r - BX0) if l is None else r - BX0
                    break
            # (and any sky at the row's ends)
            while x0 < cx and a[y, x0, 2] > a[y, x0, 0] + 12:
                x0 += 1
            while x1 > cx and a[y, x1, 2] > a[y, x1, 0] + 12:
                x1 -= 1
            # (owner, 2026-11-28: a small dark piece of the skirt's west
            # flare, just above the lip, stayed in the backdrop) from y 250
            # to the lip, the west edge goes on out over the bronze, the dark
            # brown that the pale stones beside it are not, to x 4575 at most
            if wy >= 250:
                while x0 > 4575 - BX0 and a[y, x0 - 1, 2] < 0.55 * a[y, x0 - 1, 0] and a[y, x0 - 1, 0] < 190:
                    x0 -= 1
        m[y, x0:x1 + 1] = True
    # (owner, 2026-11-27: "the area at the bottom of the bell ... has some
    # artifacts") its lip: each column ends where the bronze does, not in
    # the row of stones and sky just under it
    r_, b_ = a[..., 0], a[..., 2]
    for x in range(w):
        y = 266 - BY0
        while y <= BELL_BOTTOM - BY0 and m[y, x] and b_[y, x] < 0.55 * r_[y, x]:
            y += 1
        m[y:BELL_BOTTOM - BY0 + 1, x] = False
    return m


def bell_cover(c2):
    a = rgb(c2, BX0, BY0, BX1, BY1)
    m = bell_mask(a)
    hole = dilate(m, 1)
    hole[:COVER_TOP - BY0] = False      # the crown stays; the turned bell covers its join
    out = a.copy()
    h, w = hole.shape
    for y in range(h):
        wy = y + BY0
        xs = np.where(hole[y])[0]
        if not len(xs):
            continue
        x0, x1 = xs[0], xs[-1]
        if wy < 214:
            # the sky carried across: left and right samples just outside
            L = a[y, max(0, x0 - 6):x0].mean(axis=0)
            R = a[y, x1 + 1:min(w, x1 + 7)].mean(axis=0)
            t = (np.arange(x0, x1 + 1) - x0) / max(1, x1 - x0)
            out[y, x0:x1 + 1] = L[None] * (1 - t[:, None]) + R[None] * t[:, None]
        else:
            # the stones either side carried inward (only the bell's edges
            # are ever uncovered as it swings), mirrored so the courses meet
            mid = (x0 + x1) // 2
            for x in range(x0, x1 + 1):
                if x <= mid:
                    sx = x0 - 1 - ((x - x0) % 18)
                else:
                    sx = x1 + 1 + ((x1 - x) % 18)
                out[y, x] = a[y, int(np.clip(sx, 0, w - 1))]
    al = hole.astype(np.float32)
    return rgba_of(out, al)


def bell_frames(c2):
    a = rgb(c2, BX0, BY0, BX1, BY1)
    m = bell_mask(a).astype(np.float32)
    # soften the edge by half a pixel
    soft = (m + np.roll(m, 1, 0) + np.roll(m, -1, 0) + np.roll(m, 1, 1) + np.roll(m, -1, 1)) / 5
    m = np.where(m > 0, np.maximum(m * 0.85, soft), soft * 0.5)
    h, w = m.shape
    px, py = PIVOT[0] - BX0, PIVOT[1] - BY0
    frames = []
    ys, xs = np.mgrid[0:h, 0:w].astype(np.float32)
    for deg in ANGLES:
        t = math.radians(deg)
        # inverse map: a point of the frame comes from the bell turned back
        dx, dy = xs - px, ys - py
        sx = px + dx * math.cos(t) + dy * math.sin(t)
        sy = py - dx * math.sin(t) + dy * math.cos(t)
        x0 = np.floor(sx).astype(int)
        y0 = np.floor(sy).astype(int)
        fx, fy = sx - x0, sy - y0
        def at(arr, yy, xx):
            ok = (xx >= 0) & (xx < w) & (yy >= 0) & (yy < h)
            yy2, xx2 = np.clip(yy, 0, h - 1), np.clip(xx, 0, w - 1)
            v = arr[yy2, xx2]
            return np.where(ok[..., None] if v.ndim == 3 else ok, v, 0)
        prem = a * m[..., None]
        c = (at(prem, y0, x0) * ((1 - fx) * (1 - fy))[..., None] + at(prem, y0, x0 + 1) * (fx * (1 - fy))[..., None] +
             at(prem, y0 + 1, x0) * ((1 - fx) * fy)[..., None] + at(prem, y0 + 1, x0 + 1) * (fx * fy)[..., None])
        al = (at(m, y0, x0) * (1 - fx) * (1 - fy) + at(m, y0, x0 + 1) * fx * (1 - fy) +
              at(m, y0 + 1, x0) * (1 - fx) * fy + at(m, y0 + 1, x0 + 1) * fx * fy)
        col = np.where(al[..., None] > 0, c / np.maximum(al, 1e-6)[..., None], 0)
        # binary-ish edge: C2's other sprites have hard edges
        al = np.clip((al - 0.25) / 0.5, 0, 1)
        frames.append(rgba_of(col, al))
    return frames


def save(path, frames):
    frames = frames if isinstance(frames, list) else [frames]
    info = PngImagePlugin.PngInfo()
    info.add_text('openc2e-frames', str(len(frames)))
    h = frames[0].shape[0]
    strip = np.concatenate(frames, axis=1) if len(frames) > 1 else frames[0]
    Image.fromarray(strip, 'RGBA').save(path, pnginfo=info)


def main():
    c2, user = sys.argv[1], sys.argv[2]
    out = os.path.join(user, 'Images')
    os.makedirs(out, exist_ok=True)
    made = {
        'ztcl': column(c2),
        'ztpc': old_place(c2),
        'ztbc': bell_cover(c2),
        'ztbl': bell_frames(c2),
    }
    for name, fr in made.items():
        save(os.path.join(out, name + '.png'), fr)
        f0 = fr[0] if isinstance(fr, list) else fr
        print('wrote', name, f0.shape[1], 'x', f0.shape[0], len(fr) if isinstance(fr, list) else 1, 'frame(s)')
    if len(sys.argv) > 3:
        X0, Y0, X1, Y1 = 3980, 60, 4950, 700
        bg = Image.fromarray(np.asarray(region(c2, X0, Y0, X1, Y1))[..., :3].astype(np.uint8)).convert('RGBA')
        for name, frame in (('ztpc', made['ztpc']), ('ztbc', made['ztbc']),
                            ('ztbl', made['ztbl'][3]), ('ztcl', made['ztcl'])):
            x, y = TOPLEFT[name]
            layer = Image.new('RGBA', bg.size)
            layer.paste(Image.fromarray(frame, 'RGBA'), (x - X0, y - Y0))
            bg = Image.alpha_composite(bg, layer)
        bg.save(sys.argv[3])
        print('mock-up', sys.argv[3])


if __name__ == '__main__':
    main()
