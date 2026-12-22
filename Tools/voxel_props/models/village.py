"""Village props (hay, oak, gate, stalls, pub sign, fingerpost, duck) and the farm low-loader jump ramp.

The low-loader follows the same ramp profile as ramps.py (see its docstring): +X runs up the ramp, the toe is at
x = 0 and the model is centred across Y. Keep L, H and T in step with the ramp in the level file.
"""
import math
import random

import numpy as np

from .common import M, finish, run
from .ramps import tops, VOX


def _straw(m):
    m.define("straw", (226, 192, 92), "cargo")
    m.define("straw2", (206, 166, 68), "cargo")
    m.define("straw3", (240, 214, 120), "cargo")
    m.define("twine", (120, 88, 44), "cargo")


def _bale(m, x0, y0, z0, lx, ly, lz, rng, axis="x"):
    """Rectangular straw bale with two twine strands round the long axis."""
    for x in range(x0, x0 + lx):
        for y in range(y0, y0 + ly):
            for z in range(z0, z0 + lz):
                r = rng.random()
                m.set(x, y, z, "straw" if r < 0.55 else ("straw2" if r < 0.85 else "straw3"))
    if axis == "x":
        for xt in (x0 + lx // 3, x0 + (2 * lx) // 3):
            for y in range(y0, y0 + ly):
                for z in range(z0, z0 + lz):
                    if y in (y0, y0 + ly - 1) or z in (z0, z0 + lz - 1):
                        m.set(xt, y, z, "twine")
    else:
        for yt in (y0 + ly // 3, y0 + (2 * ly) // 3):
            for x in range(x0, x0 + lx):
                for z in range(z0, z0 + lz):
                    if x in (x0, x0 + lx - 1) or z in (z0, z0 + lz - 1):
                        m.set(x, yt, z, "twine")


# ------------------------------------------------------------------ props
def village_hay_bale():
    """Round bale on its side, axis along Y: 10 x 8 x 10 voxels (1.5 x 1.2 x 1.5 m)."""
    _straw(m := M(10, 8, 10))
    rng = random.Random(3)
    c = 5.0
    for x in range(10):
        for z in range(10):
            d = math.hypot(x + 0.5 - c, z + 0.5 - c)
            if d > 5.0:
                continue
            for y in range(8):
                ring = int(d * 0.9) % 2
                col = "straw" if ring == 0 else "straw2"
                if rng.random() < 0.12:
                    col = "straw3"
                if y in (0, 7):
                    # Spiral end face.
                    ang = math.atan2(z + 0.5 - c, x + 0.5 - c)
                    col = "straw3" if int((d * 1.2 + ang * 0.9) % 2.0) == 0 else "straw2"
                elif d > 3.6 and y in (2, 5):
                    col = "twine"
                m.set(x, y, z, col)
    return finish(m, "village_hay_bale", "prop", 300, 150, "Round straw bale on its side, axis along Y, 1.5 m x 1.2 m")


def village_straw_stack():
    """Rectangular bales stacked three high: 16 x 8 x 9 (2.4 x 1.2 x 1.35 m)."""
    _straw(m := M(16, 8, 9))
    rng = random.Random(5)
    for x0 in (0, 8):
        for y0 in (0, 4):
            _bale(m, x0, y0, 0, 8, 4, 3, rng, "x")
    for x0 in (0, 4, 8, 12):
        _bale(m, x0, 0, 3, 4, 8, 3, rng, "y")
    _bale(m, 0, 0, 6, 8, 4, 3, rng, "x")
    _bale(m, 8, 4, 6, 8, 4, 3, rng, "x")
    return finish(m, "village_straw_stack", "prop", 220, 220, "Stack of rectangular straw bales, 2.4 x 1.2 x 1.4 m")


def village_oak():
    """Village green oak: 40 x 40 x 50 voxels (6 m crown, 7.5 m tall, 0.9 m trunk). Crown is a hollow shell."""
    m = M(40, 40, 50)
    rng = random.Random(11)
    cx = cy = 20.0
    crown = np.zeros((40, 40, 50), bool)
    X, Y, Z = np.ogrid[0:40, 0:40, 0:50]
    blobs = [(0, 0, 37, 15, 15, 11)]
    for k in range(20):
        a = rng.random() * 2 * math.pi
        rr = rng.uniform(8.0, 13.5)
        zz = rng.uniform(29, 41)
        r = rng.uniform(6.5, 9.0)
        blobs.append((math.cos(a) * rr, math.sin(a) * rr, zz, r, r, r * 0.8))
    for k in range(5):
        a = rng.random() * 2 * math.pi
        rr = rng.uniform(2.0, 5.0)
        blobs.append((math.cos(a) * rr, math.sin(a) * rr, rng.uniform(42, 44), 7.0, 7.0, 6.0))
    for bx, by, bz, rx, ry, rz in blobs:
        crown |= (((X + 0.5 - cx - bx) / rx) ** 2 + ((Y + 0.5 - cy - by) / ry) ** 2 + ((Z + 0.5 - bz) / rz) ** 2) <= 1.0
    crown[:, :, :25] = False
    crown[:, :, 50:] = False
    # Hollow: keep a 2 voxel shell.
    inner = crown.copy()
    for _ in range(2):
        p = np.pad(inner, 1, constant_values=False)
        inner = (p[2:, 1:-1, 1:-1] & p[:-2, 1:-1, 1:-1] & p[1:-1, 2:, 1:-1] & p[1:-1, :-2, 1:-1]
                 & p[1:-1, 1:-1, 2:] & p[1:-1, 1:-1, :-2] & inner)
    shell = crown & ~inner
    greens = ("dfol", "foliage", "foliage", "lfol")
    for x, y, z in np.argwhere(shell):
        t = (z - 24) / 26.0
        i = int(t * 2.6 + rng.random() * 1.7)
        m.set(int(x), int(y), int(z), greens[min(3, max(0, i))])
    # Trunk with a flared root, then two limbs up into the crown.
    m.cyl("z", cx, cy, 4.0, 0, 1, "dwood")
    m.cyl("z", cx, cy, 3.0, 2, 26, "dwood")
    for z in range(4, 24, 5):
        m.set(int(cx) + 2, int(cy) - 1, z, "wood")
        m.set(int(cx) - 3, int(cy), z + 2, "wood")
    m.line((19, 19, 22), (14, 17, 30), "dwood", 2)
    m.line((21, 20, 22), (26, 23, 30), "dwood", 2)
    return finish(m, "village_oak", "prop", 2500, 900, "Big village-green oak, about 6 m crown and 7.5 m tall")


def village_field_gate():
    """Five-bar gate between two posts: 2 x 24 x 9 voxels (0.3 deep x 3.6 wide x 1.3 high), faces +X/-X."""
    m = M(2, 24, 9)
    for y0 in (0, 22):
        m.box(0, y0, 0, 1, y0 + 1, 8, "dwood")
        m.box(0, y0, 8, 1, y0 + 1, 8, "wood")
    for z in (0, 2, 4, 6, 8):
        m.box(0, 2, z, 0, 21, z, "white")
    for y in (2, 21):
        m.box(0, y, 0, 0, y, 8, "white")
    m.line((3, 1, 1), (19, 1, 7), "white")
    m.set(0, 21, 4, "iron")
    for z in (2, 6):
        m.set(1, 2, z, "iron")
    return finish(m, "village_field_gate", "prop", 45, 300, "Five-bar field gate between posts, 3.6 m wide")


def village_milk_churns():
    """Three milk churns on a low timber stand: 8 x 6 x 8 voxels."""
    m = M(8, 6, 8)
    for (x, y) in ((0, 0), (7, 0), (0, 5), (7, 5)):
        m.set(x, y, 0, "dwood")
    m.box(0, 0, 1, 7, 5, 1, "wood")
    for (x0, y0) in ((0, 0), (5, 0), (2, 3)):
        m.box(x0, y0, 2, x0 + 2, y0 + 2, 5, "lsteel")
        m.box(x0, y0, 3, x0 + 2, y0 + 2, 3, "blue")
        for (xx, yy) in ((x0, y0), (x0 + 2, y0), (x0, y0 + 2), (x0 + 2, y0 + 2)):
            m.set(xx, yy, 5, "steel")
        m.box(x0 + 1, y0, 6, x0 + 1, y0 + 2, 6, "steel")
        m.box(x0, y0 + 1, 6, x0 + 2, y0 + 1, 6, "steel")
        m.box(x0, y0, 7, x0 + 2, y0 + 2, 7, "lsteel")
        m.set(x0 + 1, y0 + 1, 7, "dsteel")
    return finish(m, "village_milk_churns", "prop", 60, 250, "Three milk churns on a wooden stand")


def village_pub_sign():
    """Tall pub sign post with a hanging board (a cheerful turnip): 4 x 12 x 24 voxels (3.6 m tall)."""
    m = M(4, 12, 24)
    m.box(0, 0, 0, 3, 3, 0, "dconc")
    m.box(1, 1, 1, 2, 2, 23, "black")
    m.box(1, 1, 1, 2, 2, 2, "iron")
    m.box(1, 1, 22, 2, 2, 23, "iron")
    m.box(2, 3, 22, 2, 11, 22, "iron")
    m.line((2, 3, 17), (2, 7, 21), "iron")
    for yy in (4, 9):
        m.box(2, yy, 21, 2, yy, 21, "steel")
    # Board: y 3..10, z 13..20, with the turnip painted on.
    for y in range(3, 11):
        for z in range(13, 21):
            frame = y in (3, 10) or z in (13, 20)
            m.set(2, y, z, "dred" if frame else "cream")
    art = [
        ". G . . G .",
        ". G G G G .",
        ". P P P P .",
        ". b P P b .",
        ". W b b W .",
        ". . W W . .",
    ]
    col = {"G": "foliage", "P": "purple", "W": "white", "b": "black", ".": None}
    for r, row in enumerate(art):
        for k, ch in enumerate(row.split()):
            c = col[ch]
            if c:
                m.set(2, 4 + k, 19 - r, c)
    return finish(m, "village_pub_sign", "prop", 80, 400, "Pub sign post, THE TIPSY TURNIP board hangs on a bracket (+Y)")


def _stall_frame(m, c1, c2):
    ztop = lambda x: 16 if x <= 2 else 15 if x <= 5 else 14 if x <= 8 else 13
    for x in range(13):
        for y in range(20):
            c = c1 if (y // 2) % 2 == 0 else c2
            zt = ztop(x)
            m.box(x, y, zt - 1, x, y, zt, c)
    for y in range(20):
        c = c1 if (y // 2) % 2 == 0 else c2
        m.box(12, y, 11, 12, y, 11, c)
        if (y // 2) % 2 == 1:
            m.set(12, y, 10, c)
    for y in (0, 19):
        m.box(0, y, 0, 0, y, 14, "dwood")
        m.box(11, y, 0, 11, y, 11, "dwood")
    # Trestle table.
    m.box(3, 0, 5, 11, 19, 5, "wood")
    for y in (2, 17):
        for x in (3, 8):
            m.box(x, y, 0, x, y, 4, "dwood")
    m.box(4, 2, 2, 7, 2, 2, "dwood")
    m.box(4, 17, 2, 7, 17, 2, "dwood")
    m.box(3, 1, 4, 8, 1, 4, "dwood")
    m.box(3, 18, 4, 8, 18, 4, "dwood")


def village_stall_veg():
    m = M(13, 20, 17)
    _stall_frame(m, "cloth_green", "cloth_white")
    rng = random.Random(21)
    crates = ((2, "carrot"), (7, "cabbage"), (12, "potato"))
    for y0, kind in crates:
        m.box(4, y0, 6, 7, y0 + 4, 7, "lwood")
        m.box(5, y0 + 1, 7, 6, y0 + 3, 7, "soil")
        for x in range(5, 7):
            for y in range(y0 + 1, y0 + 4):
                if kind == "carrot":
                    m.set(x, y, 7, "orange")
                    if rng.random() < 0.7:
                        m.set(x, y, 8, "fl_orange" if rng.random() < 0.6 else "lfol")
                elif kind == "cabbage":
                    m.set(x, y, 7, "lfol" if (x + y) % 2 else "foliage")
                    if (x + y) % 2 == 0:
                        m.set(x, y, 8, "foliage")
                else:
                    m.set(x, y, 7, "dtan" if rng.random() < 0.6 else "tan")
                    if rng.random() < 0.4:
                        m.set(x, y, 8, "dtan")
    # Chalkboard price sign on the front of the table.
    m.box(8, 1, 4, 8, 18, 4, "dwood")
    m.box(8, 6, 1, 8, 13, 3, "black")
    m.box(8, 6, 3, 8, 13, 3, "white")
    for y in range(7, 13, 2):
        m.set(8, y, 2, "white")
    # Sack of potatoes on the ground at one end.
    m.box(4, 3, 0, 6, 5, 2, "tan")
    return finish(m, "village_stall_veg", "prop", 160, 700, "Veg stall, green and white awning, front +X, 3.0 m wide")


def village_stall_cake():
    m = M(13, 20, 17)
    _stall_frame(m, "cloth_blue", "cloth_white")
    # Cakes with icing and cherries on a tiered stand, jam jars along the table.
    m.cyl("z", 5.5, 5.5, 1.0, 6, 6, "lsteel")
    m.box(5, 5, 6, 5, 5, 6, "lsteel")
    # (centre cake stand) built on the table: cakes
    for (cy, icing) in ((4.5, "cream"), (9.5, "pink")):
        m.cyl("z", 5.5, cy, 2.0, 6, 7, "tan")
        m.cyl("z", 5.5, cy, 2.0, 8, 8, icing)
        m.set(5, int(cy), 9, "red")
    m.cyl("z", 5.5, 15.0, 2.0, 6, 8, "dtan")
    m.cyl("z", 5.5, 15.0, 2.0, 9, 9, "cream")
    m.set(5, 14, 10, "red")
    # Jam jars at the front edge.
    for k, y in enumerate(range(3, 17, 2)):
        jar = ("dred", "purple", "orange", "dred", "purple", "fl_red", "orange")[k % 7]
        m.box(8, y, 6, 8, y, 7, jar)
        m.set(8, y, 8, "yellow")
    # Bunting along the awning front edge.
    flags = ("cloth_red", "cloth_yellow", "cloth_pink", "cloth_green", "cloth_white")
    for k, y0 in enumerate(range(1, 19, 3)):
        c = flags[k % 5]
        m.box(12, y0, 9, 12, min(19, y0 + 1), 9, c)
        m.set(12, y0, 10, c)
        m.set(12, min(19, y0 + 1), 10, c)
    return finish(m, "village_stall_cake", "prop", 140, 750, "Cake and jam stall, blue and white awning with bunting, front +X")


def village_signpost():
    """Black and white fingerpost, three arms: 14 x 24 x 19 voxels (2.8 m tall)."""
    m = M(14, 24, 19)
    m.box(2, 11, 0, 3, 12, 2, "black")
    m.box(2, 11, 3, 3, 12, 17, "white")
    m.box(2, 11, 18, 3, 12, 18, "black")
    m.box(1, 10, 0, 4, 13, 0, "black")

    def arm(axis, x, y, z, ln, sign):
        # Flat board 3 high; the tip is one voxel high so it reads as pointing.
        for i in range(ln):
            for dz in range(3):
                tip = i >= ln - 2 and dz != 1
                if tip:
                    continue
                txt = dz == 1 and 1 <= i < ln - 2 and i % 3 != 2
                c = "black" if txt else "white"
                if axis == "y":
                    m.set(x, y + sign * i, z + dz, c)
                else:
                    m.set(x + i, y, z + dz, c)
        if axis == "y":
            for i in range(ln - 2):
                m.set(x, y + sign * i, z, "black")
                m.set(x, y + sign * i, z + 2, "black")
    arm("y", 2, 13, 14, 11, 1)
    arm("y", 3, 10, 10, 11, -1)
    arm("x", 4, 11, 6, 10, 1)
    return finish(m, "village_signpost", "prop", 70, 350, "Black and white fingerpost with three arms")


def village_duck():
    """Mallard drake, 3 x 3 x 4 voxels, for the duck pond."""
    m = M(3, 3, 4)
    m.define("mallard_brown", (112, 84, 62), "skin")
    m.define("mallard_grey", (176, 176, 172), "skin")
    m.define("mallard_green", (30, 120, 70), "skin")
    m.box(0, 0, 0, 1, 2, 0, "mallard_grey")
    m.box(0, 0, 1, 1, 2, 1, "mallard_brown")
    m.set(0, 1, 2, "black")
    m.set(1, 1, 2, "white")
    m.set(1, 1, 3, "mallard_green")
    m.set(2, 1, 3, "yellow")
    return finish(m, "village_duck", "prop", 1, 20, "Mallard duck, beak toward +X")


# ------------------------------------------------------------------ farm low-loader ramp
def village_ramp_lowloader():
    """Unhitched farm low-loader trailer with its loading ramps down, used as a jump ramp.

    L 12.0 m, H 1.1 m, toe 3.0 m, sheer drop at the lip, driving deck 3.0 m (20 voxels) + 1 voxel rails each side."""
    L, H, T = 12.0, 1.1, 3.0
    top = tops(L, H, T)
    n = len(top)
    deck_w, side = 20, 1
    W = deck_w + 2 * side
    m = M(n, W, max(top) + 4)
    m.define("farmgreen", (56, 132, 62), "paint")
    m.define("farmgreen_d", (36, 94, 46), "paint")
    y0, y1 = side, side + deck_w - 1
    hinge = 30
    for i, t in enumerate(top):
        zb = max(0, t - 2)
        for y in range(y0, y1 + 1):
            m.box(i, y, zb, i, y, t - 1, "farmgreen_d")
            on_ramp = i < hinge and (2 <= y <= 9 or 12 <= y <= 19)
            if on_ramp:
                edge = y in (2, 9, 12, 19)
                c = "yellow" if edge else ("lsteel" if (i + y) % 2 == 0 else "steel")
            else:
                c = "farmgreen" if (i + y) % 2 == 0 else "farmgreen_d"
                if i == hinge:
                    c = "iron"
            m.set(i, y, t - 1, c)
        # Side rails, outside the driving width.
        for y in (0, W - 1):
            if i < hinge:
                m.box(i, y, zb, i, y, t - 1, "yellow")
            else:
                m.box(i, y, zb, i, y, t + 1, "farmgreen")
                m.set(i, y, t + 1, "yellow" if i % 6 < 3 else "farmgreen_d")
        # Chassis beams.
        if i >= hinge and zb >= 3:
            for y in (y0 + 4, y1 - 4):
                m.box(i, y, max(0, zb - 2), i, y, zb - 1, "farmgreen_d")
    # Yellow cross edge at the toe and a hazard band across the lip face.
    for y in range(y0, y1 + 1):
        m.set(0, y, top[0] - 1, "yellow")
    for z in range(max(0, top[-1] - 2), top[-1]):
        for y in range(y0, y1 + 1):
            m.set(n - 1, y, z, "yellow" if ((y + z) // 2) % 2 == 0 else "black")
    # Tandem axles with big farm tyres under the front half.
    for ax in (56, 66):
        for (ya, yb) in ((0, 2), (W - 3, W - 1)):
            m.cyl("y", ax + 0.5, 2.5, 2.4, ya, yb, "rubber")
            m.cyl("y", ax + 0.5, 2.5, 1.0, ya, yb, "yellow")
        m.box(ax, y0 + 2, 2, ax + 1, y1 - 2, 2, "iron")
        for y in (y0 + 4, y1 - 4):
            m.box(ax, y, 2, ax + 1, y, max(2, top[ax] - 3), "iron")
        for (ya, yb) in ((0, 2), (W - 3, W - 1)):
            m.box(ax - 4, ya, 5, ax + 5, yb, 5, "black") if top[ax - 4] > 6 else None
    # Jockey wheel and tow eye under the front end.
    jx = n - 8
    m.box(jx, 10, 1, jx, 11, top[jx] - 3, "steel")
    m.cyl("y", jx + 0.5, 1.5, 1.5, 10, 11, "rubber")
    m.box(n - 5, 9, top[n - 5] - 4, n - 1, 12, top[n - 5] - 3, "farmgreen_d")
    m.box(n - 4, 10, top[n - 5] - 4, n - 3, 11, top[n - 5] - 3, 0)
    # Lights: red and amber on the rails at the hinge, amber markers along the sides.
    for y in (0, W - 1):
        m.set(hinge + 1, y, top[hinge + 1] + 1, "lred")
        m.set(hinge + 2, y, top[hinge + 2] + 1, "lred")
        for i in (40, 52, 64):
            m.set(i, y, top[i] + 1, "amber")
        m.set(n - 2, y, top[n - 2] + 1, "amber")
    return finish(m, "village_ramp_lowloader", "ramp", 4000, 4000,
                  "Farm low-loader jump ramp (L 12.0 m, H 1.1 m, toe 3.0 m, sheer drop at the lip, deck 3.0 m / 20 voxels, "
                  "plus one voxel rails each side)")


def build():
    return run([village_hay_bale, village_straw_stack, village_oak, village_field_gate, village_milk_churns,
                village_pub_sign, village_stall_veg, village_stall_cake, village_signpost, village_duck,
                village_ramp_lowloader])
