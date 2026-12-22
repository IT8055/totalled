"""farm_tractor and farm_trailer (straw bales). +X is the front, ground_z -1, tow hitch at z 3.0 (0.6 m above the road).

Both hitches sit at the same height: the tractor's drawbar pin is at the rear (x 3), the trailer's drawbar eye
is at the front tip (x 38). They are joined in levels as "farm_tractor+farm_trailer"."""
import numpy as np
from voxlib import Grid, save_model
from .buses import heavy_palette
from .trucks import sbox

HITCH_Z = 3.0


# ------------------------------------------------------------------ tractor
def build_tractor():
    L, W, H = 28, 16, 19
    pal, P = heavy_palette()
    chassis = pal.add("chassis", (60, 62, 70), "metal")
    iron = pal.add("exhaust", (38, 38, 42), "metal")
    g = Grid(L, W, H)
    # chassis, gearbox, axles and drawbar
    g.box(5, 5, 3, 25, 10, 6, chassis)
    g.box(5, 3, 4, 13, 12, 6, P["filler"])
    g.box(6, 2, 2, 7, 13, 3, P["engine"])        # rear axle housing (hub at x 6.5)
    g.box(22, 3, 1, 23, 12, 2, P["engine"])      # front axle (hub at x 22.5)
    g.box(0, 6, 2, 5, 9, 3, chassis)             # drawbar plate
    g.box(2, 7, 2, 3, 8, 5, P["chrome"])         # drawbar pin: hitch point
    for y in (5, 10):
        g.box(0, y, 4, 4, y, 4, iron)            # lower links of the three point linkage
    # cab: floor, pillars, lower panels, glass, roof
    g.box(2, 2, 7, 13, 13, 7, P["carpet"])
    for x in (2, 13):
        for y in (2, 13):
            g.box(x, y, 8, x, y, 16, P["body"])
    for y in (2, 13):
        g.box(2, y, 7, 13, y, 10, P["body"])
        g.box(3, y, 11, 12, y, 16, P["glass"])
        g.box(7, y, 8, 7, y, 16, P["seam"])
        g.box(5, y, 9, 5, y, 9, P["chrome"])
    g.box(2, 3, 8, 2, 12, 10, P["body"])
    g.box(2, 3, 11, 2, 12, 16, P["glass"])
    g.box(13, 3, 8, 13, 12, 10, P["body"])
    g.box(13, 3, 11, 13, 12, 16, P["glass"])
    g.box(1, 1, 17, 14, 14, 18, P["seam"])
    for (x, y) in ((1, 1), (1, 14), (14, 1), (14, 14)):
        g.set(x, y, 18, 0)
    g.set(14, 1, 17, P["amber"]); g.set(14, 14, 17, P["amber"])
    g.set(1, 1, 17, P["tail"]); g.set(1, 14, 17, P["tail"])
    # cab interior: seat, dash, steering wheel
    g.box(5, 6, 8, 7, 9, 8, P["seat2"])
    g.box(4, 6, 8, 4, 9, 12, P["seat2"])
    g.box(11, 3, 8, 12, 12, 10, P["dash"])
    g.box(11, 7, 11, 11, 8, 11, P["wheel"])
    g.box(10, 6, 11, 10, 9, 12, P["wheel"])
    # mudguards over the big rear tyres and small ones at the front
    sbox(g, W, 2, 0, 7, 11, 2, 8, P["seam"])
    sbox(g, W, 2, 0, 7, 2, 1, 8, P["tail"])
    sbox(g, W, 20, 1, 5, 25, 4, 5, P["seam"])
    sbox(g, W, 25, 1, 5, 25, 2, 5, P["head"])
    # bonnet with grille, headlights, exhaust and a fuel tank buried in the engine
    g.box(14, 5, 6, 26, 10, 12, P["body"])
    for y in (5, 10):
        for x in range(14, 27):
            g.set(x, y, 12, 0)
    g.box(14, 5, 9, 26, 5, 9, P["stripe"])
    g.box(14, 10, 9, 26, 10, 9, P["stripe"])
    g.box(26, 6, 7, 26, 9, 11, P["grille"])
    for z in (8, 10):
        g.box(26, 6, z, 26, 9, z, P["chrome"])
    for y in (5, 10):
        g.box(26, y, 10, 26, y, 11, P["head"])
    g.box(16, 6, 8, 19, 9, 9, P["fuel"])
    g.box(16, 9, 13, 16, 9, 17, iron)
    g.set(16, 9, 17, P["chrome"])
    # front weights
    g.box(26, 5, 0, 27, 10, 5, P["engine"])
    g.box(26, 5, 3, 27, 10, 3, P["stripe"])
    g.box(27, 7, 4, 27, 8, 4, P["plate_w"])
    wheels = [dict(pos=(6.5, 1.0, 2.5), model="wheel_truck", steer=False, drive=True),
              dict(pos=(6.5, 15.0, 2.5), model="wheel_truck", steer=False, drive=True),
              dict(pos=(22.5, 2.0, 1.5), model="wheel_van", steer=True, drive=False),
              dict(pos=(22.5, 14.0, 1.5), model="wheel_van", steer=True, drive=False)]
    return save_model(g, pal, "farm_tractor", "truck", -1.0, wheels, 5000, 60000, hitch=(3.0, 8.0, HITCH_Z),
                      default_tint=(205, 40, 36),
                      notes="Farm tractor, front +X. hitch_vox = drawbar pin at the rear, 0.6 m above the road (z 3.0). "
                            "Rear drive wheel_truck, front steer wheel_van.")


# ------------------------------------------------------------------ trailer
def build_trailer():
    L, W, H = 40, 16, 19
    pal, P = heavy_palette()
    chassis = pal.add("chassis", (60, 62, 70), "metal")
    red = pal.add("farm_red", (186, 36, 30), "paint")
    wood = pal.add("deck_wood", (150, 112, 70), "wood")
    mud = pal.add("mudguard", (30, 30, 34), "plastic")
    straw = [pal.add("straw", (226, 192, 92), "cargo"), pal.add("straw2", (206, 166, 68), "cargo"),
             pal.add("straw3", (240, 214, 120), "cargo")]
    twine = pal.add("twine", (120, 88, 44), "cargo")
    g = Grid(L, W, H)
    rng = np.random.default_rng(31)
    # deck, chassis beams, cross members, axles
    g.box(0, 0, 7, 31, W - 1, 8, wood)
    g.box(0, 0, 8, 31, 0, 8, red)
    g.box(0, W - 1, 8, 31, W - 1, 8, red)
    for y in (5, 9):
        g.box(0, y, 5, 31, y + 1, 6, red)
    for x in range(2, 30, 6):
        g.box(x, 7, 5, x, 8, 6, red)
    for cx in (11, 19):
        g.box(cx - 1, 2, 2, cx, 13, 3, P["engine"])
        for y in (5, 9):
            g.box(cx - 3, y, 4, cx + 2, y + 1, 4, chassis)
    # rear lights, plate, mudguards on top of the deck edge
    sbox(g, W, 0, 1, 7, 0, 2, 8, P["tail"])
    sbox(g, W, 0, 3, 7, 0, 3, 8, P["amber"])
    g.box(0, 6, 7, 0, 9, 7, P["plate_y"])
    sbox(g, W, 8, 0, 9, 22, 1, 9, mud)
    # posts at the deck edge
    for x in (1, 16, 30):
        for y in (0, W - 1):
            g.box(x, y, 9, x, y, 15, red)
    # drawbar: A frame narrowing down to the eye, with a drop stand under it
    for y in (5, 9):
        g.box(32, y, 5, 33, y + 1, 6, red)
    sbox(g, W, 33, 6, 4, 33, 7, 6, red)
    g.box(34, 7, 3, 35, 8, 5, red)
    g.box(36, 6, 2, 39, 9, 3, red)
    g.box(37, 7, 2, 38, 8, 3, 0)               # eye hole: drawbar pin of the tractor goes here
    g.box(34, 7, 0, 35, 8, 2, chassis)         # drop stand
    # straw bales: 3 high, 5 rows of 6, brick bonded, four across, then a loose ridge on top
    def bale(x0, y0, z0, lx, ly, lz, axis_x=True):
        for x in range(x0, x0 + lx):
            for y in range(y0, y0 + ly):
                for z in range(z0, z0 + lz):
                    g.set(x, y, z, straw[int(rng.choice(3, p=[0.55, 0.3, 0.15]))])
        for t in (lx // 3, (2 * lx) // 3):
            for y in range(y0, y0 + ly):
                for z in range(z0, z0 + lz):
                    if y in (y0, y0 + ly - 1) or z in (z0, z0 + lz - 1):
                        g.set(x0 + t, y, z, twine)
    for layer in range(3):
        z0 = 9 + layer * 3
        starts = [2, 8, 14, 20, 26] if layer % 2 == 0 else [2, 5, 11, 17, 23, 29]
        for k, xs in enumerate(starts):
            lx = 6
            if layer % 2 == 1:
                if k == 0:
                    lx = 3
                elif k == len(starts) - 1:
                    lx = 3
            for y0 in (2, 5, 8, 11):
                bale(xs, y0, z0, lx, 3, 3)
    for x in range(4, 30):
        for y in range(5, 11):
            g.set(x, y, 18, straw[int(rng.choice(3, p=[0.55, 0.3, 0.15]))])
    wheels = []
    for cx in (11.0, 19.0):
        for y in (1.0, 15.0):
            wheels.append(dict(pos=(cx, y, 2.5), model="wheel_truck", steer=False, drive=False))
    return save_model(g, pal, "farm_trailer", "trailer", -1.0, wheels, 3500, 18000, hitch=(38.0, 8.0, HITCH_Z),
                      notes="Two-axle farm trailer with a bale load, drawbar toward +X. hitch_vox = drawbar eye at the "
                            "front tip, z 3.0 like the tractor's pin. Tandem axles mid-length with a drop stand.")


def build():
    return [build_tractor(), build_trailer()]
