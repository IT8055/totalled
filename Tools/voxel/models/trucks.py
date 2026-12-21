"""truck_rigid (box lorry) and truck_cab (articulated tractor unit)."""
import numpy as np
from voxlib import Grid, save_model
from .buses import heavy_palette, seat_rows


def sbox(g, W, x0, y0, z0, x1, y1, z1, c, mode="set"):
    """Box plus its mirror image across the Y centre plane."""
    g.box(x0, y0, z0, x1, y1, z1, c, mode)
    g.box(x0, W - 1 - y1, z0, x1, W - 1 - y0, z1, c, mode)


def saddle_tank(g, W, x0, x1, y0, y1, z0, z1, shell, core=None, core_x=None):
    g.box(x0, y0, z0, x1, y1, z1, shell)
    g.set(x0, y0, z0, 0); g.set(x1, y0, z0, 0)       # round the bottom outer edges
    g.set(x0, y1, z0, 0); g.set(x1, y1, z0, 0)
    if core is not None:
        g.box(core_x[0], y0 + 1, z0 + 1, core_x[1], y1 - 1, z1 - 1, core)


def wheel_list(W, axles):
    """axles: list of (cx, [y offsets from the outer face], steer, drive)."""
    out = []
    for cx, offs, steer, drive in axles:
        for o in offs:
            for y in (1.0 + o, W - 1.0 - o):
                out.append(dict(pos=(cx, y, 2.5), model="wheel_truck", steer=steer, drive=drive))
    return out


def cab_front(g, P, W, xf, hz=9):
    """Flat cab-over front: headlights, indicators, grille, bumper, plate."""
    for y in (1, 2, 3):
        for z in (hz, hz + 1):
            g.set(xf, y, z, P["head"], "solid")
            g.set(xf, W - 1 - y, z, P["head"], "solid")
        g.set(xf, y, hz - 1, P["amber"], "solid")
        g.set(xf, W - 1 - y, hz - 1, P["amber"], "solid")
    for y in range(4, W - 4):
        for z in range(hz - 1, hz + 4):
            g.set(xf, y, z, P["grille"], "solid")
        g.set(xf, y, hz + 1, P["chrome"], "solid")
    g.box(xf, (W - 4) // 2, 5, xf, (W - 4) // 2 + 3, 5, P["plate_w"], "solid")


# ---------------------------------------------------------------------- rigid
def build_rigid():
    L, W, H = 50, 16, 23
    pal, P = heavy_palette()
    chassis = pal.add("chassis", (60, 62, 70), "metal")
    wood = pal.add("deck_wood", (150, 112, 70), "wood")
    mud = pal.add("mudguard", (30, 30, 34), "plastic")
    g = Grid(L, W, H)
    rng = np.random.default_rng(11)
    # chassis rails and cross members
    sbox(g, W, 1, 4, 3, 49, 5, 5, chassis)
    for x in (4, 12, 20, 28, 36, 40):
        g.box(x, 6, 3, x, W - 7, 4, chassis)
    # box body
    g.hollow_box(0, 0, 7, 35, W - 1, 22, P["body"])
    g.box(1, 1, 7, 34, W - 2, 7, wood, "solid")
    # horizontal livery band and ribs
    for x in range(0, 36):
        for y in (0, W - 1):
            for z in (14, 15):
                g.set(x, y, z, P["stripe"], "solid")
    for x in range(6, 35, 6):
        for y in (0, W - 1):
            for z in range(8, 22):
                g.set(x, y, z, P["seam"], "solid")
    # rear doors
    for z in range(8, 22):
        g.set(0, 7, z, P["seam"], "solid"); g.set(0, 8, z, P["seam"], "solid")
    for z in (11, 15, 19):
        g.set(0, 6, z, P["chrome"], "solid"); g.set(0, 9, z, P["chrome"], "solid")
    sbox(g, W, 0, 1, 8, 0, 2, 9, P["tail"], "solid")
    sbox(g, W, 0, 3, 8, 0, 3, 8, P["amber"], "solid")
    g.box(0, 2, 3, 0, W - 3, 4, P["bumper"])
    g.box(0, 6, 4, 0, 9, 4, P["plate_y"])
    # mudguards
    sbox(g, W, 10, 0, 6, 18, 4, 6, mud)
    sbox(g, W, 40, 0, 6, 48, 1, 6, mud)
    # cab
    g.hollow_box(38, 1, 7, 49, W - 2, 20, P["body"])
    g.box(39, 2, 7, 48, W - 3, 7, P["carpet"], "solid")
    g.box(38, 2, 3, 49, W - 3, 6, P["filler"])
    g.box(48, 1, 3, 49, W - 2, 6, P["bumper"])
    g.box(41, 4, 3, 46, W - 5, 6, P["engine"])
    for x in range(41, 48):
        for z in range(14, 19):
            sbox(g, W, x, 1, z, x, 1, z, P["glass"])
    sbox(g, W, 40, 1, 8, 40, 1, 19, P["seam"], "solid")
    sbox(g, W, 48, 1, 8, 48, 1, 12, P["seam"], "solid")
    sbox(g, W, 47, 1, 11, 47, 1, 11, P["chrome"], "solid")
    g.box(49, 2, 14, 49, W - 3, 19, P["glass"], "solid")
    cab_front(g, P, W, 49, 9)
    g.ramp(38, 45, 2, W - 3, 21, 2, 0, P["body"])
    sbox(g, W, 48, 0, 15, 48, 0, 17, P["bumper"])
    for x in range(38, 50):
        g.set(x, 1, 13, P["stripe"], "solid"); g.set(x, W - 2, 13, P["stripe"], "solid")
    # cab interior
    top = [20] * L
    seat_rows(g, P, [40], 8, [(2, 5), (W - 6, W - 3)], top, "seat2")
    g.box(47, 2, 8, 48, W - 3, 9, P["dash"])
    g.set(46, 4, 9, P["wheel"])
    g.box(46, 3, 10, 46, 5, 10, P["wheel"])
    # saddle tank (fuel core fully enclosed)
    saddle_tank(g, W, 22, 30, 12, 15, 0, 3, P["chrome"], P["fuel"], (25, 26))
    # cargo inside the box
    cols = [pal.add("crate_a", (196, 140, 76), "cargo"), pal.add("crate_b", (50, 110, 205), "cargo"),
            pal.add("crate_c", (215, 70, 55), "cargo"), pal.add("crate_d", (235, 200, 60), "cargo")]
    x = 3
    while x < 31:
        w = int(rng.integers(3, 6))
        for (ya, yb) in ((2, 6), (9, 13)):
            h = int(rng.integers(3, 8))
            g.box(x, ya, 8, min(x + w - 1, 33), yb, 7 + h, cols[int(rng.integers(0, 4))])
        x += w + int(rng.integers(0, 2))
    wheels = wheel_list(W, [(44.5, [0.0], True, False), (14.5, [0.0, 2.0], False, True)])
    return save_model(g, pal, "truck_rigid", "truck", -1.0, wheels, 9000, 70000,
                      default_tint=(40, 140, 225), notes="Box lorry with a hollow cargo box (crates inside), dual rear wheels.")


# ---------------------------------------------------------------------- tractor unit
def build_cab():
    L, W, H = 40, 17, 25
    pal, P = heavy_palette()
    chassis = pal.add("chassis", (60, 62, 70), "metal")
    mud = pal.add("mudguard", (30, 30, 34), "plastic")
    plate5 = pal.add("fifth_wheel", (90, 96, 108), "metal")
    g = Grid(L, W, H)
    # chassis
    sbox(g, W, 1, 4, 3, 30, 5, 4, chassis)
    for x in (2, 8, 14, 20, 26):
        g.box(x, 6, 3, x, W - 7, 4, chassis)
    g.box(3, 4, 5, 12, W - 5, 5, plate5)
    g.box(3, 8, 5, 6, 8, 5, 0)   # fifth wheel slot
    g.box(0, 4, 3, 0, W - 5, 4, P["bumper"])   # rear crossmember
    # cab
    g.hollow_box(26, 1, 7, 39, W - 2, 22, P["body"])
    g.box(27, 2, 7, 38, W - 3, 7, P["carpet"], "solid")
    g.box(26, 2, 3, 39, W - 3, 6, P["filler"])
    g.box(38, 1, 3, 39, W - 2, 6, P["bumper"])
    g.box(30, 4, 3, 37, W - 5, 6, P["engine"])
    for x in range(32, 39):
        for z in range(14, 21):
            sbox(g, W, x, 1, z, x, 1, z, P["glass"])
    for x in range(28, 31):
        for z in range(15, 20):
            sbox(g, W, x, 1, z, x, 1, z, P["glass"])
    g.box(39, 2, 14, 39, W - 3, 20, P["glass"], "solid")
    sbox(g, W, 31, 1, 8, 31, 1, 21, P["seam"], "solid")
    sbox(g, W, 38, 1, 8, 38, 1, 13, P["seam"], "solid")
    for x in range(26, 40):
        sbox(g, W, x, 1, 12, x, 1, 12, P["stripe"], "solid")
    cab_front(g, P, W, 39, 9)
    g.ramp(26, 36, 2, W - 3, 23, 2, 0, P["body"])
    sbox(g, W, 37, 0, 15, 38, 0, 17, P["bumper"])
    sbox(g, W, 30, 0, 6, 38, 1, 6, mud)
    # sleeper bunk and seats
    g.box(28, 2, 8, 30, W - 3, 9, P["seat2"])
    top = [21] * L
    seat_rows(g, P, [32], 8, [(2, 6), (W - 7, W - 3)], top, "seat")
    g.box(37, 2, 8, 38, W - 3, 9, P["dash"])
    g.set(36, 4, 9, P["wheel"])
    g.box(36, 3, 10, 36, 5, 10, P["wheel"])
    # exhaust stack and tanks
    g.box(25, W - 2, 8, 25, W - 2, 21, P["chrome"])
    g.set(25, W - 2, 22, P["engine"])
    saddle_tank(g, W, 14, 24, 13, 16, 0, 3, P["chrome"], P["fuel"], (18, 19))
    saddle_tank(g, W, 14, 22, 0, 3, 0, 3, P["engine"])
    wheels = wheel_list(W, [(34.5, [0.0], True, False), (9.5, [0.0, 2.0], False, True)])
    return save_model(g, pal, "truck_cab", "truck", -1.0, wheels, 8000, 90000, hitch=(8.0, 8.5, 6.0),
                      default_tint=(225, 45, 40),
                      notes="Cab-over tractor unit. hitch_vox = fifth wheel coupling point (trailer deck underside is z=6).")


def build():
    return [build_rigid(), build_cab()]
