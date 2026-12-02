"""The cage lift over the potion room goes on down to its floor (owner,
2026-11-28: the elevator "to extend down to where the magenta line is ...
and the pulley bottom ... moved down to under where the elevator will rest
at the bottom, and the pulley lines attached to it to extend down to there,
as well"; the approved mock-up), made on the player's own machine from
their installed Creatures 2 (bring-your-own-data: only this recipe is part
of the project, never the game's pixels).

One picture, drawn behind everything (additions/potion-lift.cos, at 340,
1844, plane -40): the pulley's weight painted out of the floor of the room
above with the rock beside it; the lift's two cables on down from there to
the potion room's floor, each in one colour, its own averaged over the run
above and a little darker ("average out the rope/cable sprite, and darken
it slightly"); and the weight again under where the cage stands.

    python3 potion_lift.py C2_DIR USER_DATA_DIR

writes USER_DATA_DIR/Images/zplc.png (the C++ port: src/openc2e/madeart/
potion_lift.cpp, the same numbers).
"""
import sys
import os
import numpy as np
from PIL import Image, PngImagePlugin
from background import region

X0, X1, Y0, Y1 = 340, 376, 1844, 2352   # the picture
OLD_TOP, OLD_BOTTOM = 1844, 1872        # the weight's place now (with its rim)
ROCK_DX = -40                           # the rock painted over it, from beside it
NEW_TOP = 2325                          # the weight's top under the cage (its foot at 2329)
RUN_Y0, RUN_Y1 = 1790, 1838             # the cables' run above, for their colour
CABLES = (351, 352, 363, 364)
DARKER = 0.82


def main():
    c2, user = sys.argv[1], sys.argv[2]
    bg = np.asarray(region(c2, X0 + ROCK_DX, RUN_Y0, X1, OLD_BOTTOM).convert('RGB')).astype(float)

    def px(x, y):
        return bg[y - RUN_Y0, x - (X0 + ROCK_DX)]

    im = np.zeros((Y1 - Y0, X1 - X0, 4))

    def put(x, y, c, a):
        if not (X0 <= x < X1 and Y0 <= y < Y1):
            return
        q = im[y - Y0, x - X0]
        da = q[3] / 255.0
        oa = a + da * (1 - a)
        if oa <= 0:
            return
        q[:3] = (c * a + q[:3] * da * (1 - a)) / oa
        q[3] = oa * 255

    for y in range(OLD_TOP, OLD_BOTTOM):       # the weight painted out
        for x in range(X0, X1):
            put(x, y, px(x + ROCK_DX, y), 1.0)
    for x in CABLES:                           # the cables
        run = np.array([px(x, y) for y in range(RUN_Y0, RUN_Y1)])
        on = run.mean(axis=1) > 50
        if not on.any():
            continue
        c, a = run[on].mean(axis=0) * DARKER, on.mean()
        for y in range(OLD_TOP, NEW_TOP + 3):
            put(x, y, c, a)
    for y in range(OLD_TOP + 2, OLD_BOTTOM - 1):   # the weight under the cage
        for x in range(X0 + 1, X1 - 3):
            if px(x, y).mean() > 22:
                put(x, NEW_TOP + (y - OLD_TOP - 2), px(x, y), 1.0)

    out = os.path.join(user, 'Images')
    os.makedirs(out, exist_ok=True)
    info = PngImagePlugin.PngInfo()
    info.add_text('openc2e-frames', '1')
    Image.fromarray(np.round(im).clip(0, 255).astype(np.uint8), 'RGBA').save(os.path.join(out, 'zplc.png'), pnginfo=info)
    print('wrote', os.path.join(out, 'zplc.png'), im.shape[1], 'x', im.shape[0])


if __name__ == '__main__':
    main()
