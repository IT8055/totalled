"""Docklands buildings: container stacks, warehouses, the crossing signal box, fuel tanks, a quay crane and the
port office. Containers are hollow one voxel shells to keep the voxel count down. All liveries are invented."""
import sys
import os

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from bld import B, COL, distribute  # noqa: E402

EXTRA = {
    "box_red": ((150, 44, 36), "paint"), "box_blue": ((30, 84, 150), "paint"),
    "box_green": ((42, 118, 70), "paint"), "box_orange": ((214, 112, 30), "paint"),
    "box_grey": ((132, 136, 142), "paint"), "box_teal": ((22, 124, 132), "paint"),
    "box_yellow": ((196, 160, 40), "paint"), "box_purple": ((96, 60, 120), "paint"),
    "box_white": ((222, 222, 214), "paint"), "box_brown": ((120, 72, 44), "paint"),
    "clad": ((176, 184, 190), "metal"), "clad_blue": ((70, 112, 152), "metal"),
    "clad_green": ((64, 120, 96), "metal"),
    "crane_red": ((198, 52, 40), "metal"), "crane_white": ((232, 232, 226), "metal"),
    "tank_white": ((232, 234, 228), "metal"), "tank_band": ((26, 112, 92), "paint"),
    "box_maroon": ((110, 30, 34), "paint"),
}
for _k, (_rgb, _kind) in list(EXTRA.items()):
    COL.setdefault(_k, (_rgb, _kind))
    if _k != "box_maroon":
        COL.setdefault(_k + "_dk", (tuple(int(v * 0.8) for v in _rgb), _kind))

CW, CH = 16, 17           # container width and height in voxels (2.4 x 2.55 m)
C40, C20 = 81, 41         # 40 ft and 20 ft container lengths


def container(b, x0, y0, z0, col, length=C40, text=None, doors_hi=False):
    """Hollow container lying along Y with its corner at (x0, y0, z0)."""
    x1, y1, z1 = x0 + CW - 1, y0 + length - 1, z0 + CH - 1
    c, cd, iron = b.c(col), b.c(col + "_dk"), b.c("iron")
    b.box(x0, y0, z0, x1, y1, z1, c)
    b.box(x0 + 1, y0 + 1, z0 + 1, x1 - 1, y1 - 1, z1 - 1, 0)
    # Corrugated sides and roof ribs.
    for y in range(y0 + 1, y1, 2):
        b.box(x0, y, z0 + 1, x0, y, z1 - 1, cd)
        b.box(x1, y, z0 + 1, x1, y, z1 - 1, cd)
    for y in range(y0 + 2, y1, 6):
        b.box(x0 + 1, y, z1, x1 - 1, y, z1, cd)
    # Corner posts, bottom and top rails.
    for x in (x0, x1):
        for y in (y0, y1):
            b.box(x, y, z0, x, y, z1, iron)
        b.box(x, y0, z0, x, y1, z0, iron)
        b.box(x, y0, z1, x, y1, z1, iron)
    # Doors and locking bars at one end.
    yd = y1 if doors_hi else y0
    for x in (x0 + 3, x0 + 6, x0 + 9, x0 + 12):
        b.box(x, yd, z0 + 2, x, yd, z1 - 2, b.c("dark_metal"))
    b.box(x0 + 7, yd, z0 + 1, x0 + 8, yd, z1 - 1, cd)
    if text:
        white = b.c("white")
        for side in ("+x", "-x"):
            off = (b.sx - 1 - x1) if side == "+x" else x0
            f = b.face(side, off)
            if side == "+x":
                u0, u1 = y0, y1
            else:
                u0, u1 = b.sy - 1 - y1, b.sy - 1 - y0
            f.centred_text(text, u0 + 2, u1 - 2, z0 + 6, white)


def stack(name, rows, value, notes):
    """rows: list of columns across X, each a list of (colour, length, y offset, text) from the ground up."""
    sx = CW * len(rows)
    sy = max(off + ln for col in rows for (_, ln, off, _) in col)
    sz = CH * max(len(col) for col in rows)
    b = B(name, sx, sy, sz)
    for i, col in enumerate(rows):
        for k, (colour, ln, off, text) in enumerate(col):
            container(b, i * CW, off, k * CH, colour, ln, text, doors_hi=(i + k) % 2 == 1)
    return b.save("building", 0, value, notes=notes)


def dock_stack_a():
    rows = [
        [("box_blue", C40, 0, "TIDEMARK"), ("box_red", C40, 0, None)],
        [("box_green", C40, 0, None), ("box_grey", C40, 0, "BRINEWAY")],
        [("box_orange", C40, 0, "TIDEMARK"), ("box_teal", C40, 0, None)],
    ]
    return stack("dock_stack_a", rows, 260000, "Container stack, three 40 ft rows two high, long side along Y.")


def dock_stack_b():
    rows = [
        [("box_red", C40, 0, None), ("box_yellow", C40, 0, None), ("box_blue", C40, 0, "TIDEMARK")],
        [("box_grey", C40, 0, "BRINEWAY"), ("box_purple", C40, 0, None)],
    ]
    return stack("dock_stack_b", rows, 230000, "Container stack, two 40 ft rows, three high at the front (+X).")


def dock_stack_c():
    rows = [
        [("box_teal", C20, 0, None), ("box_white", C20, 0, None)],
        [("box_brown", C20, 0, None), ("box_orange", C20, 0, None)],
    ]
    rows2 = [
        [("box_green", C20, C20 + 1, None), ("box_red", C20, C20 + 1, None)],
        [("box_blue", C20, C20 + 1, None)],
    ]
    sx, sy, sz = CW * 2, 2 * C20 + 1, CH * 2
    b = B("dock_stack_c", sx, sy, sz)
    for group in (rows, rows2):
        for i, col in enumerate(group):
            for k, (colour, ln, off, text) in enumerate(col):
                container(b, i * CW, off, k * CH, colour, ln, text, doors_hi=(i + k) % 2 == 0)
    return b.save("building", 0, 150000, notes="Stack of 20 ft containers, two rows, two high.")


def warehouse(name, sy, clad, trim, fascia, sign, sign_scale, value):
    sx, sz = 82, 68
    wall_top = 52
    b = B(name, sx, sy, sz)
    c = b.c
    b.shell(0, 0, sx - 3, sy - 1, 0, wall_top, c(clad), roofc=None, floorc=c("concrete_floor"))
    # Vertical cladding ribs on every wall.
    for y in range(0, sy, 3):
        b.box(sx - 3, y, 2, sx - 3, y, wall_top, c(clad + "_dk"), "solid")
        b.box(0, y, 2, 0, y, wall_top, c(clad + "_dk"), "solid")
    for x in range(0, sx - 2, 3):
        b.box(x, 0, 2, x, 0, wall_top, c(clad + "_dk"), "solid")
        b.box(x, sy - 1, 2, x, sy - 1, wall_top, c(clad + "_dk"), "solid")
    # Low concrete plinth.
    b.box(0, 0, 0, sx - 3, sy - 1, 5, c("concrete_dk"), "solid")
    b.box(2, 2, 2, sx - 5, sy - 3, 5, 0)
    # Shallow pitched roof, ridge along Y, and its gable ends.
    b.gable(0, 0, sx - 3, sy - 1, wall_top + 1, c(trim), rise=1, run=3, ridge="y", t=2)
    b.gable_ends(0, 0, sx - 3, sy - 1, wall_top + 1, c(clad), rise=1, run=3, ridge="y", t=2)
    f = b.face("+x", 2)
    L = f.length
    # Roller shutter doors with striped posts, and a personnel door.
    n_doors = max(2, L // 60)
    for u in distribute(6, L - 30, 30, n_doors):
        f.carve(u, 2, u + 29, 37, 0, 1)
        f.box(u, 2, u + 29, 37, 1, 1, c("steel"))
        for z in range(3, 37, 2):
            f.box(u, z, u + 29, z, 1, 1, c("steel_lt"))
        f.box(u - 2, 2, u - 1, 38, -1, 0, c(trim))
        f.box(u + 30, 2, u + 31, 38, -1, 0, c(trim))
        for z in range(2, 14, 4):
            f.box(u - 2, z, u - 1, z + 1, -2, -2, c("yellow"))
            f.box(u + 30, z, u + 31, z + 1, -2, -2, c("yellow"))
    f.door(L - 16, 2, 7, 15, c("blue_dk"), c("glass"), c(trim))
    # Strip windows high on the front.
    for u in range(4, L - 6, 12):
        if f.get(u, 44, 0):
            f.window(u, 42, 8, 4, c("glass"), c(trim))
    # Fascia sign.
    tw_scale = sign_scale
    f.box(8, 44 - 2 * tw_scale, L - 9, 44 + 4 * tw_scale + 1, -1, -1, c(fascia))
    f.centred_text(sign, 8, L - 9, 44 - tw_scale, c("white"), tw_scale, -2, -2)
    return b.save("building", 0, value, notes="Clad dock warehouse with roller doors on +X and a fascia sign.")


def dock_warehouse_a():
    return warehouse("dock_warehouse_a", 160, "clad", "box_grey", "navy", "TIDEMARK LOGISTICS", 1, 900000)


def dock_warehouse_b():
    return warehouse("dock_warehouse_b", 120, "clad_blue", "box_white", "box_maroon", "BRINEWAY", 2, 750000)


def dock_signal_box():
    """Crossing signal box: brick base, glazed operating floor, slate roof. Front (+X) faces the railway."""
    sx, sy, sz = 34, 48, 64
    b = B("dock_signal_box", sx, sy, sz)
    c = b.c
    floor_z, top_z = 24, 44
    b.shell(2, 2, sx - 3, sy - 3, 0, top_z, c("brick_red"), slabs=[floor_z], floorc=c("wood_floor"),
            roofc=c("wood_dk"), skin=c("plaster"))
    # Brick courses and a stone band at the operating floor.
    for side in ("+x", "-x", "+y", "-y"):
        f = b.face(side, 2)
        f.courses(4, floor_z - 1, 4, c("brick_red_dk"))
        f.box(0, floor_z - 1, f.length - 1, floor_z, -1, 0, c("stone_pale"))
    # Locking room windows below, a wall of glass above.
    for side in ("+x", "-x"):
        f = b.face(side, 2)
        for u in distribute(3, f.length - 4, 5, 4):
            f.window(u, 8, 5, 9, c("glass"), c("white"), sill=c("stone_pale"))
        f.box(2, floor_z + 2, f.length - 3, top_z - 3, 0, 1, c("glass_lt"))
        for u in range(2, f.length - 2, 5):
            f.box(u, floor_z + 2, u, top_z - 3, 0, 0, c("white"))
        f.box(2, floor_z + 9, f.length - 3, floor_z + 9, 0, 0, c("white"))
    for side in ("+y", "-y"):
        f = b.face(side, 2)
        f.box(2, floor_z + 2, f.length - 3, top_z - 3, 0, 1, c("glass_lt"))
        for u in range(2, f.length - 2, 5):
            f.box(u, floor_z + 2, u, top_z - 3, 0, 0, c("white"))
    # Nameboard on the front, under the windows.
    f = b.face("+x", 2)
    f.box(4, 16, f.length - 5, 22, -1, -1, c("box_maroon"))
    f.centred_text("DOCK ROAD", 4, f.length - 5, 17, c("cream"), 1, -2, -2)
    # Lever frame inside, seen through the glass.
    for y in range(8, sy - 8, 2):
        b.box(sx - 10, y, floor_z + 2, sx - 8, y, floor_z + 7, c("red" if y % 6 else "yellow"))
    b.box(sx - 12, 6, floor_z + 2, sx - 10, sy - 7, floor_z + 2, c("dark_metal"))
    # Gable roof with deep eaves, ridge along Y.
    b.gable(2, 2, sx - 3, sy - 3, top_z + 1, c("slate"), rise=2, run=3, ridge="y", t=2, eave=2)
    b.gable_ends(2, 2, sx - 3, sy - 3, top_z + 1, c("wood"), rise=2, run=3, ridge="y", t=1)
    return b.save("building", 0, 420000, notes="Level crossing signal box, front +X toward the railway, nameboard DOCK ROAD.")


def dock_fuel_tank():
    """Bulk fuel storage tank: steel drum with a coned roof, a green band and a ladder."""
    r, h = 30.0, 54
    d = int(2 * r) + 2
    b = B("dock_fuel_tank", d, d, h + 8)
    c = b.c
    cx = cy = d / 2.0
    b.disc(cx, cy, 0, r + 1, c("concrete_dk"), z1=1)
    b.disc(cx, cy, 2, r, c("tank_white"), r_in=r - 2, z1=h)
    b.disc(cx, cy, 2, r - 2, c("tank_white"), z1=3)
    for z in range(30, 36):
        b.disc(cx, cy, z, r, c("tank_band"), r_in=r - 2, mode="solid")
    # Coned roof.
    for k in range(8):
        b.disc(cx, cy, h + 1 + k, r - k * 3.5, c("tank_white_dk" if k % 2 else "tank_white"), r_in=max(0.0, r - k * 3.5 - 4.5))
    # Vertical ladder with a cage on the +X side.
    x0 = int(cx + r)
    for z in range(2, h + 2):
        b.box(x0, int(cy) - 2, z, x0, int(cy) + 2, z, c("steel") if z % 3 else c("iron"))
    return b.save("building", 0, 600000, notes="9 m bulk fuel tank, ladder on +X.")


def _beam(b, p0, p1, col, t=3):
    """Face-connected steel member of t x t x t cubes between two points."""
    a = np.array(p0, dtype=float)
    e = np.array(p1, dtype=float)
    d = np.abs(e - a)
    s = np.sign(e - a).astype(int)
    pos = a.astype(int).copy()
    cnt = np.zeros(3)
    steps = int(d.sum())

    def put(p):
        b.box(p[0], p[1], p[2], p[0] + t - 1, p[1] + t - 1, p[2] + t - 1, col)
    put(pos)
    for _ in range(steps):
        best, bi = None, -1
        for i in range(3):
            if cnt[i] < d[i]:
                v = (cnt[i] + 0.5) / d[i]
                if best is None or v < best:
                    best, bi = v, i
        cnt[bi] += 1
        pos[bi] += s[bi]
        put(pos)


def dock_crane():
    """Quayside container crane. Legs straddle the quay, the boom runs along +X out over the water."""
    sx, sy, sz = 250, 100, 232
    b = B("dock_crane", sx, sy, sz)
    c = b.c
    red, white, iron = c("crane_red"), c("crane_white"), c("iron")
    legs_x = (70, 140)
    legs_y = (0, 95)
    top = 150
    for x in legs_x:
        for y in legs_y:
            b.box(x, y, 4, x + 4, y + 4, top, red)
    # Bogies and sill beams on the rails.
    for y in legs_y:
        b.box(legs_x[0] - 6, y, 0, legs_x[1] + 10, y + 4, 3, iron)
        for x in range(legs_x[0] - 4, legs_x[1] + 10, 6):
            b.box(x, y - 0 if y else y, 0, x + 3, y + 4, 4, c("dark_metal"))
    # Portal beam and the upper frame.
    for x in legs_x:
        b.box(x, 0, 104, x + 4, sy - 1, 111, red)
        b.box(x, 0, top - 7, x + 4, sy - 1, top, red)
    for y in legs_y:
        b.box(legs_x[0], y, top - 7, legs_x[1] + 4, y + 4, top, red)
        _beam(b, (legs_x[0] + 1, y + 1, 105), (legs_x[1] + 1, y + 1, top - 8), red, 3)
    # Boom girders along X.
    for y in (36, 60):
        b.box(0, y, top - 7, sx - 1, y + 4, top + 1, white)
    for x in range(0, sx, 12):
        b.box(x, 36, top - 7, x + 1, 64, top - 6, white)
    # A-frame and stays.
    apex = (100, 48, sz - 4)
    for y in (38, 62):
        _beam(b, (legs_x[0] + 2, y, top + 1), (apex[0], y, apex[2]), red, 3)
        _beam(b, (legs_x[1] + 2, y, top + 1), (apex[0], y, apex[2]), red, 3)
        _beam(b, (apex[0], y, apex[2]), (sx - 6, y, top + 1), white, 2)
        _beam(b, (apex[0], y, apex[2]), (4, y, top + 1), white, 2)
    b.box(apex[0], 38, apex[2], apex[0] + 2, 64, apex[2] + 2, red)
    # Machinery house at the back of the boom and the trolley over the water.
    b.box(14, 32, top + 2, 56, 68, top + 26, white)
    b.box(16, 34, top + 4, 54, 66, top + 24, 0)
    b.box(14, 32, top + 2, 56, 68, top + 3, white)
    f = b.face("-y", off=32, lo=14, hi=56)
    f.centred_text("BRINEWAY", 14, 56, top + 12, c("navy"), 1, -1, -1)
    b.box(196, 34, top - 13, 214, 66, top - 8, c("crane_red"))
    b.box(198, 40, top - 30, 212, 60, top - 14, c("dark_metal"))
    # Operator cab under the trolley.
    b.box(200, 42, top - 36, 210, 58, top - 31, c("glass"))
    # Sign board on the -Y side of the upper frame.
    f = b.face("-y", off=0, lo=70, hi=144)
    f.box(70, top + 1, 144, top + 13, 0, 0, white)
    f.centred_text("BRACKMOUTH", 70, 144, top + 3, red, 1, -1, -1)
    return b.save("building", 0, 3500000, notes="Quay crane, legs at x 70-74 and 140-144, boom along +X at 22 m.")


def dock_port_office():
    sx, sy, sz = 52, 92, 64
    b = B("dock_port_office", sx, sy, sz)
    c = b.c
    slabs = [20, 40]
    b.shell(1, 1, sx - 2, sy - 2, 0, 61, c("brick_yellow"), slabs=slabs, floorc=c("carpet_grey"),
            roofc=c("concrete_dk"), skin=c("plaster"))
    b.box(1, 1, 62, sx - 2, sy - 2, 63, c("stone_pale"))
    b.box(3, 3, 62, sx - 4, sy - 4, 63, 0)
    for side in ("+x", "-x", "+y", "-y"):
        f = b.face(side, 1)
        L = f.length
        n = max(2, (L - 6) // 11)
        for zb in (6, 25, 45):
            for u in distribute(3, L - 4, 7, n):
                if side == "+x" and zb == 6 and abs(u - L // 2) < 10:
                    continue
                f.window(u, zb, 7, 10, c("glass"), c("white"), sill=c("stone_pale"))
        f.courses(19, 19, 1, c("stone_pale"))
        f.courses(39, 39, 1, c("stone_pale"))
    f = b.face("+x", 1)
    L = f.length
    f.door(L // 2 - 4, 2, 8, 16, c("blue_dk"), c("glass"), c("stone_pale"))
    f.box(L // 2 - 22, 55, L // 2 + 21, 60, 0, 0, c("navy"))
    f.centred_text("PORT OFFICE", L // 2 - 22, L // 2 + 21, 55, c("white"), 1, -1, -1)
    return b.save("building", 0, 1400000, notes="Three storey brick port office, entrance on +X.")


def build():
    out = []
    for fn in (dock_stack_a, dock_stack_b, dock_stack_c, dock_warehouse_a, dock_warehouse_b, dock_signal_box,
               dock_fuel_tank, dock_crane, dock_port_office):
        out.append(fn())
    return out
