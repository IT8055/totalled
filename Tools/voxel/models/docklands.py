"""Docklands vehicles: the freight train (locomotive, container wagon, tank wagon, steel rail wheel), the container
trailer for articulated lorries, and the port machines (reach stacker, forklift).

Train units are category "train": the game couples them in a line ("freight_loco+container_wagon+...") and runs them
along a rail lane. Every unit has its buffers at x = 0 and x = L - 1, so the game can couple them end to end.
Wheels sit on a 1.5 m gauge (wheel centres at y = 4 and y = W - 4) under an 18 voxel (2.7 m) wide body.
"""
import numpy as np
from voxlib import Grid, Palette, save_model
from .buses import heavy_palette
from .trucks import sbox, wheel_list, cab_front
from .trailers import underframe

# 3x5 pixel font for lettering on the sides.
_F = {
    "A": ".#.|#.#|###|#.#|#.#", "B": "##.|#.#|##.|#.#|##.", "C": ".##|#..|#..|#..|.##",
    "D": "##.|#.#|#.#|#.#|##.", "E": "###|#..|##.|#..|###", "F": "###|#..|##.|#..|#..",
    "G": ".##|#..|#.#|#.#|.##", "H": "#.#|#.#|###|#.#|#.#", "I": "###|.#.|.#.|.#.|###",
    "K": "#.#|#.#|##.|#.#|#.#", "L": "#..|#..|#..|#..|###", "M": "#.#|###|###|#.#|#.#",
    "N": "###|#.#|#.#|#.#|#.#", "O": ".#.|#.#|#.#|#.#|.#.", "P": "##.|#.#|##.|#..|#..",
    "R": "##.|#.#|##.|#.#|#.#", "S": ".##|#..|.#.|..#|##.", "T": "###|.#.|.#.|.#.|.#.",
    "U": "#.#|#.#|#.#|#.#|###", "W": "#.#|#.#|###|###|#.#", "Y": "#.#|#.#|.#.|.#.|.#.",
    "0": "###|#.#|#.#|#.#|###", "1": ".#.|##.|.#.|.#.|###", "2": "##.|..#|.#.|#..|###",
    "3": "##.|..#|.#.|..#|##.", "4": "#.#|#.#|###|..#|..#", "5": "###|#..|##.|..#|##.",
    "6": ".##|#..|###|#.#|###", "7": "###|..#|.#.|.#.|.#.", "8": "###|#.#|###|#.#|###",
    "9": "###|#.#|###|..#|##.",
}


def text_len(s):
    return sum(2 if ch == " " else 4 for ch in s) - 1


def side_text(g, s, x0, z0, y_list, c, reverse_on=None):
    """Letters 5 tall with the bottom row at z0, reading from x0 towards +x on the y = 0 side. On the far side
    (reverse_on) the text runs the other way so it reads correctly from outside."""
    L = g.a.shape[0]
    tw = text_len(s)
    for y in y_list:
        far = (y == reverse_on)
        cx = x0
        for ch in s:
            if ch == " ":
                cx += 2
                continue
            rows = _F[ch].split("|")
            for r, row in enumerate(rows):
                for q, px in enumerate(row):
                    if px == "#":
                        x = cx + q
                        if far:
                            x = x0 + tw - 1 - (x - x0)
                        g.set(x, y, z0 + 4 - r, c, "solid")
            cx += 4


def rail_wheels(W, axles):
    out = []
    for cx in axles:
        for y in (4.0, W - 4.0):
            out.append(dict(pos=(cx, y, 2.5), model="wheel_rail"))
    return out


def train_palette():
    pal, P = heavy_palette()
    P["frame"] = pal.add("rail_frame", (46, 48, 54), "metal")
    P["bogie"] = pal.add("rail_bogie", (58, 52, 50), "metal")
    P["spring"] = pal.add("rail_spring", (140, 146, 156), "metal")
    P["warn"] = pal.add("warning_yellow", (250, 206, 20), "paint")
    P["black"] = pal.add("black_paint", (26, 26, 30), "paint")
    P["roof"] = pal.add("roof_grey", (96, 100, 108), "metal")
    P["grille"] = pal.add("grille", (16, 16, 18), "plastic")
    P["white"] = pal.add("letter_white", (246, 246, 240), "paint")
    P["rust"] = pal.add("rust", (128, 70, 44), "metal")
    return pal, P


def bogies(g, P, W, centres, axles_each, pitch=8):
    """Bogie side frames outside the wheels, with springs and a bolster under the body."""
    for c in centres:
        half = (axles_each - 1) * pitch // 2 + 5
        x0, x1 = int(c - half), int(c + half)
        for y0, y1 in ((1, 2), (W - 3, W - 2)):
            g.box(x0 + 1, y0, 0, x1 - 1, y1, 1, P["bogie"])
            g.box(x0, y0, 2, x1, y1, 4, P["bogie"])
            g.box(x0 + 2, y0, 5, x1 - 2, y1, 5, P["bogie"])
        for k in range(axles_each):
            ax = int(c - (axles_each - 1) * pitch / 2 + k * pitch)
            for y in (1, W - 2):
                g.box(ax - 1, y, 3, ax, y, 3, P["spring"])          # axle box
        g.box(x0 + 3, 1, 6, x1 - 3, W - 2, 6, P["frame"])          # bolster


def buffers_and_beam(g, P, W, x_end, outward):
    """Buffer beam with hazard stripes, two buffers and a coupling hook at x_end (outward = +1 front, -1 rear)."""
    xb = x_end - outward          # beam face just inside the buffers
    for y in range(1, W - 1):
        for z in range(6, 11):
            g.set(xb, y, z, P["warn"] if ((y + z) // 2) % 2 == 0 else P["black"])
    for yc in (3, W - 4):
        g.box(x_end, yc - 1, 7, x_end, yc + 1, 9, P["chrome"])
        g.box(xb, yc, 8, xb, yc, 8, P["chrome"])
    g.box(x_end, W // 2 - 1, 7, x_end, W // 2, 8, P["frame"])


# ------------------------------------------------------------------ steel wheel
def build_wheel_rail():
    pal = Palette()
    steel = pal.add("wheel_steel", (110, 112, 118), "metal")
    rim = pal.add("wheel_tread", (176, 180, 188), "chrome")
    hub = pal.add("wheel_hub", (60, 58, 56), "metal")
    n = 7
    g = Grid(n, 2, n)
    off = np.arange(n) - (n - 1) / 2.0
    for xi, dx in enumerate(off):
        for zi, dz in enumerate(off):
            d = float(np.hypot(dx, dz))
            if d > n / 2.0:
                continue
            c = rim if d > 2.5 else (hub if d <= 1.0 else steel)
            for y in range(2):
                g.set(xi, y, zi, c)
    return save_model(g, pal, "wheel_rail", "wheel", 0.0, [], 60, 400,
                      notes="Steel rail wheel, axle along Y, symmetric. Same size as wheel_truck.")


# ------------------------------------------------------------------ locomotive
def build_loco():
    L, W, H = 128, 18, 27
    pal, P = train_palette()
    body, band = P["body"], P["stripe"]
    g = Grid(L, W, H)
    # Underframe (solebar) and body shell.
    g.box(2, 0, 7, L - 3, W - 1, 8, P["frame"])
    g.hollow_box(3, 0, 9, L - 4, W - 1, 24, body)
    g.box(4, 1, 9, L - 5, W - 2, 9, P["carpet"], "solid")
    # Roof: grey, rounded at the eaves, with exhaust stacks and a radiator fan group.
    g.box(3, 1, 25, L - 4, W - 2, 25, P["roof"])
    g.box(3, 0, 24, L - 4, W - 1, 24, P["roof"], "solid")
    for x in (3, L - 4):
        for z in (24, 25):
            for y in (0, W - 1):
                g.set(x, y, z, 0)
    g.box(3, 0, 25, L - 4, 0, 25, 0)
    g.box(3, W - 1, 25, L - 4, W - 1, 25, 0)
    for x in (58, 62):
        g.box(x, 8, 26, x + 1, 9, 26, P["black"])
    for xc in (34, 44):
        g.box(xc - 3, 5, 26, xc + 3, W - 6, 26, P["grille"])
        g.box(xc - 1, 7, 26, xc + 1, W - 8, 26, P["spring"])
    # Engine and generator inside, so a breach shows machinery.
    g.box(22, 5, 10, 100, W - 6, 19, P["engine"])
    g.box(30, 6, 20, 90, W - 7, 22, P["spring"])
    # Livery: lower band, lettering, side grilles and doors.
    for x in range(3, L - 3):
        for y in (0, W - 1):
            for z in (10, 11):
                g.set(x, y, z, band, "solid")
    for x0 in (30, 52, 74):
        for y in (0, W - 1):
            g.box(x0, y, 18, x0 + 15, y, 22, P["grille"], "solid")
            for x in range(x0, x0 + 16, 2):
                g.box(x, y, 18, x, y, 22, P["spring"], "solid")
    side_text(g, "BRACKMOUTH FREIGHT", 29, 12, (0, W - 1), P["white"], reverse_on=W - 1)
    # Cabs at both ends: yellow warning ends, windscreens, side windows, lights.
    for front in (True, False):
        xf = L - 4 if front else 3
        sgn = 1 if front else -1
        xs = range(xf - 11, xf + 1) if front else range(xf, xf + 12)
        for x in xs:
            for y in range(W):
                for z in range(9, 25):
                    if g.get(x, y, z) == body:
                        if (front and x >= xf - 1) or (not front and x <= xf + 1):
                            g.set(x, y, z, P["warn"])
        # Windscreens on the end face.
        for y in list(range(2, 8)) + list(range(10, 16)):
            for z in range(16, 22):
                g.set(xf, y, z, P["glass"])
        # End face below the windows is yellow, with head and tail lights.
        for y in (2, 3, W - 4, W - 3):
            g.set(xf, y, 12, P["head"])
        for y in (5, W - 6):
            g.set(xf, y, 12, P["tail"])
        g.set(xf, W // 2, 23, P["head"]); g.set(xf, W // 2 - 1, 23, P["head"])
        # Cab side windows and doors.
        xa = xf - 9 if front else xf + 3
        for y in (0, W - 1):
            g.box(xa, y, 16, xa + 6, y, 21, P["glass"], "solid")
            g.box(xa - 2 * sgn if front else xa + 8, y, 10, (xa - 2 * sgn if front else xa + 8), y, 22, P["seam"], "solid")
        # Driver's desk and seat.
        xd = xf - 2 if front else xf + 2
        g.box(xd, 2, 10, xd, W - 3, 13, P["dash"])
        g.box(xd - 3 * sgn, 3, 10, xd - 3 * sgn, 6, 12, P["seat"])
        buffers_and_beam(g, P, W, L - 1 if front else 0, sgn)
    # Bogies (three axles each) and the big fuel tank slung between them.
    bogies(g, P, W, (21, 106), 3)
    tank_x0, tank_x1 = 40, 86
    g.box(tank_x0, 2, 1, tank_x1, W - 3, 6, P["frame"])
    g.box(tank_x0 + 1, 3, 2, tank_x1 - 1, W - 4, 5, P["fuel"])
    for x in (tank_x0 + 8, tank_x1 - 8):
        g.box(x, 2, 1, x, W - 3, 6, P["spring"])
    # Air tanks and battery boxes.
    g.box(32, 1, 4, 37, 3, 6, P["chrome"])
    g.box(89, W - 4, 4, 94, W - 2, 6, P["chrome"])
    wheels = rail_wheels(W, [13, 21, 29, 98, 106, 114])
    return save_model(g, pal, "freight_loco", "train", -1.0, wheels, 60000, 900000,
                      default_tint=(18, 112, 104),
                      notes="Diesel freight locomotive, 19.2 m. Cabs both ends, buffers at x=0 and x=L-1. "
                            "Fuel tank between the bogies (enclosed). Body uses the tint index (jackpot gold works).")


# ------------------------------------------------------------------ container wagon
def build_container_wagon():
    L, W, H = 100, 18, 26
    pal, P = train_palette()
    g = Grid(L, W, H)
    # Flat deck on a deep centre sill.
    g.box(2, 0, 7, L - 3, W - 1, 8, P["frame"])
    g.box(14, 5, 4, L - 15, W - 6, 6, P["frame"])
    for x in range(8, L - 8, 10):
        g.box(x, 0, 6, x, W - 1, 6, P["frame"])
    buffers_and_beam(g, P, W, 0, -1)
    buffers_and_beam(g, P, W, L - 1, 1)
    bogies(g, P, W, (14, L - 15), 2)
    # A 40 ft box container on the deck: corrugated sides, doors at the rear end, cargo inside.
    cx0, cx1 = 9, 90
    body, rib = P["body"], P["seam"]
    g.hollow_box(cx0, 1, 9, cx1, W - 2, 25, body)
    for x in range(cx0, cx1 + 1):
        if (x - cx0) % 3 == 1:
            for y in (1, W - 2):
                g.box(x, y, 10, x, y, 24, rib, "solid")
    for z in (9, 25):
        g.box(cx0, 1, z, cx1, W - 2, z, P["stripe"], "solid")
    for x in (cx0, cx1):
        for y in (1, W - 2):
            for z in (9, 25):
                g.set(x, y, z, P["frame"])
    # Doors: locking bars on the rear end face.
    for y in (4, 7, 10, 13):
        g.box(cx0, y, 10, cx0, y, 24, P["spring"], "solid")
    g.box(cx0, 8, 10, cx0, 9, 24, rib, "solid")
    side_text(g, "TIDEMARK", 34, 18, (1, W - 2), P["white"], reverse_on=W - 2)
    # Cargo: pallets of crates.
    rng = np.random.default_rng(31)
    cols = [pal.add("crate_a", (196, 140, 76), "cargo"), pal.add("crate_b", (60, 120, 200), "cargo"),
            pal.add("crate_c", (210, 80, 60), "cargo"), pal.add("crate_d", (230, 205, 70), "cargo")]
    x = cx0 + 2
    while x < cx1 - 6:
        w = int(rng.integers(4, 8))
        for (ya, yb) in ((3, 7), (10, 14)):
            if rng.random() < 0.85:
                h = int(rng.integers(4, 12))
                g.box(x, ya, 10, x + w - 1, yb, 9 + h, cols[int(rng.integers(0, 4))])
        x += w + int(rng.integers(1, 4))
    wheels = rail_wheels(W, [10, 18, L - 19, L - 11])
    return save_model(g, pal, "container_wagon", "train", -1.0, wheels, 30000, 140000,
                      default_tint=(150, 44, 36),
                      notes="Container flat wagon, 15 m, one 40 ft container (tint index) with cargo inside.")


# ------------------------------------------------------------------ tank wagon
def build_tank_wagon():
    L, W, H = 92, 18, 26
    pal, P = train_palette()
    g = Grid(L, W, H)
    g.box(2, 0, 7, L - 3, W - 1, 8, P["frame"])
    buffers_and_beam(g, P, W, 0, -1)
    buffers_and_beam(g, P, W, L - 1, 1)
    bogies(g, P, W, (13, L - 14), 2)
    # Tank barrel: round section along X, domed ends, fuel fully enclosed by the shell.
    x0, x1 = 5, L - 6
    cy, cz, r = W / 2.0, 16.5, 8.4
    tank = np.zeros(g.a.shape, bool)
    Y, Z = np.ogrid[0:W, 0:H]
    for x in range(x0, x1 + 1):
        d = min(x - x0, x1 - x) + 0.5
        f = 1.0 if d >= 3 else max(np.sqrt(max(1 - ((3 - d) / 3.0) ** 2, 0.0)), 0.35)
        tank[x] = ((Y + 0.5 - cy) ** 2 + (Z + 0.5 - cz) ** 2) <= (r * f) ** 2
    tank[:, :, :9] = False
    p = np.pad(tank, 1, constant_values=False)
    inner = (p[2:, 1:-1, 1:-1] & p[:-2, 1:-1, 1:-1] & p[1:-1, 2:, 1:-1] & p[1:-1, :-2, 1:-1]
             & p[1:-1, 1:-1, 2:] & p[1:-1, 1:-1, :-2])
    shell = tank & ~inner
    g.a[shell] = P["body"]
    g.a[inner] = P["fuel"]
    # Cradles from the frame up to the barrel.
    for x in (12, 30, 46, 62, L - 13):
        g.box(x, 4, 9, x + 1, W - 5, 10, P["frame"])
    # Orange hazard band, a walkway, a filler dome and end ladders.
    P["band"] = pal.add("hazard_band", (238, 118, 30), "paint")
    for x in range(40, 52):
        for yy, zz in np.argwhere(shell[x]):
            if zz < 21:
                g.a[x, yy, zz] = P["white"] if x in (40, 51) else P["band"]
    top = int(cz + r)
    g.box(36, 7, top, 55, 10, top, P["spring"])
    g.box(43, 6, top + 1, 48, 11, top + 1, P["black"])
    for xe in (x0 + 1, x1 - 1):
        g.box(xe, 8, 9, xe, 9, top - 2, P["chrome"], "empty")
    wheels = rail_wheels(W, [9, 17, L - 18, L - 10])
    return save_model(g, pal, "tank_wagon", "train", -1.0, wheels, 42000, 260000,
                      default_tint=(52, 54, 60),
                      notes="Fuel tank wagon, 13.8 m. Barrel shell uses the tint index; fuel enclosed. Burns and blows up.")


# ------------------------------------------------------------------ container trailer (articulated lorries)
def build_trailer_container():
    L, W, H = 91, 17, 25
    pal, P = heavy_palette()
    chassis = pal.add("chassis", (60, 62, 70), "metal")
    g = Grid(L, W, H)
    kp = 84
    underframe(g, P, W, chassis, 0, L - 1, kp, 66)
    # A 40 ft container sits on the skeletal frame (twist locks at the corners).
    cx0, cx1 = 2, 83
    body, rib = P["body"], P["seam"]
    g.hollow_box(cx0, 0, 7, cx1, W - 1, 24, body)
    for x in range(cx0, cx1 + 1):
        if (x - cx0) % 3 == 1:
            for y in (0, W - 1):
                g.box(x, y, 8, x, y, 23, rib, "solid")
    for z in (7, 24):
        g.box(cx0, 0, z, cx1, W - 1, z, P["stripe"], "solid")
    for x in (cx0, cx1):
        for y in (0, W - 1):
            for z in (7, 24):
                g.set(x, y, z, chassis)
    for y in (3, 6, 10, 13):
        g.box(cx0, y, 8, cx0, y, 23, P["engine"], "solid")
    g.box(cx0, 8, 8, cx0, 8, 23, rib, "solid")
    side_text(g, "BRINEWAY", 28, 15, (0, W - 1), pal.add("letter_white", (246, 246, 240), "paint"), reverse_on=W - 1)
    rng = np.random.default_rng(41)
    cols = [pal.add("crate_a", (196, 140, 76), "cargo"), pal.add("crate_b", (50, 110, 205), "cargo"),
            pal.add("crate_c", (215, 70, 55), "cargo")]
    x = cx0 + 3
    while x < cx1 - 8:
        w = int(rng.integers(4, 8))
        for (ya, yb) in ((2, 7), (9, 14)):
            if rng.random() < 0.8:
                h = int(rng.integers(3, 11))
                g.box(x, ya, 8, x + w - 1, yb, 7 + h, cols[int(rng.integers(0, 3))])
        x += w + int(rng.integers(1, 4))
    axles = [(9.5, [0.0, 2.0], False, False), (18.5, [0.0, 2.0], False, False), (27.5, [0.0, 2.0], False, False)]
    wheels = wheel_list(W, axles)
    return save_model(g, pal, "container_trailer", "trailer", -1.0, wheels, 22000, 95000, hitch=(float(kp), 8.5, 6.0),
                      default_tint=(36, 96, 150),
                      notes="Skeletal semi-trailer carrying a 40 ft container (tint index). Kingpin at hitch_vox.")


# ------------------------------------------------------------------ reach stacker
def build_reach_stacker():
    L, W, H = 66, 26, 32
    pal, P = heavy_palette()
    body = P["body"]
    dark = pal.add("machine_dark", (40, 42, 48), "metal")
    steel = pal.add("boom_steel", (130, 134, 140), "metal")
    g = Grid(L, W, H)
    # Chassis: wide box with a counterweight at the rear.
    g.box(2, 2, 3, L - 12, W - 3, 9, body)
    g.box(0, 1, 3, 9, W - 2, 12, dark)
    g.box(10, 1, 9, 26, W - 2, 12, body)
    g.box(30, 2, 9, 54, W - 3, 10, body)
    # Engine housing with grilles.
    g.box(10, 4, 13, 24, W - 5, 15, body)
    for x in range(11, 24, 2):
        g.box(x, 4, 15, x, W - 5, 15, dark, "solid")
    # Cab on the left side, middle.
    g.hollow_box(28, 14, 11, 40, W - 3, 23, body)
    g.box(29, 15, 11, 39, W - 4, 11, P["carpet"], "solid")
    for z in range(15, 22):
        g.box(40, 15, z, 40, W - 4, z, P["glass"], "solid")
        g.box(29, W - 3, z, 39, W - 3, z, P["glass"], "solid")
        g.box(29, 14, z, 39, 14, z, P["glass"], "solid")
    g.box(28, 14, 23, 40, W - 3, 23, dark)
    g.box(36, 16, 12, 39, W - 5, 13, P["dash"])
    g.box(32, 18, 12, 33, 21, 14, P["seat"])
    # Boom: a long beam from the rear pivot rising towards the front, with the spreader hanging off the end.
    for i in range(0, 46):
        x = 16 + i
        z = 14 + int(i * 0.30)
        g.box(x, 4, z, x, 9, z + 4, steel if i % 8 else dark)
    g.box(14, 4, 12, 18, 9, 16, dark)
    g.box(44, 4, 11, 46, 9, 26, dark)                     # lift ram
    xs = 61
    zt = 14 + int(45 * 0.30)
    g.box(xs, 3, zt - 6, xs + 2, 10, zt + 4, dark)         # head
    g.box(xs - 2, 0, zt - 9, xs + 4, W - 1, zt - 7, P["amber"])  # spreader beam (amber body)
    g.box(xs, 0, zt - 9, xs + 2, W - 1, zt - 9, dark, "solid")
    g.box(xs - 2, 0, zt - 11, xs - 2, 1, zt - 9, dark)
    g.box(xs - 2, W - 2, zt - 11, xs - 2, W - 1, zt - 9, dark)
    # Hazard stripes on the counterweight and lights.
    for y in range(1, W - 1):
        for z in range(4, 12):
            if ((y + z) // 2) % 2 == 0:
                g.set(0, y, z, P["bumper"], "solid")
    for y in (2, W - 3):
        g.set(0, y, 10, P["tail"], "solid")
        g.set(L - 12 + 6, y, 8, P["head"], "solid")
    g.box(30, 14, 24, 31, 15, 24, P["amber"])
    # Front axle (big drive wheels, doubled) and rear steer axle.
    for cx in (54, 12):
        g.box(cx, 4, 0, cx + 1, W - 5, 2, dark)
    wheels = []
    for cx, steer, drive in ((54.5, False, True), (12.5, True, False)):
        for y in ((1.0, 3.0, W - 3.0, W - 1.0) if drive else (1.0, W - 1.0)):
            wheels.append(dict(pos=(cx, y, 2.5), model="wheel_truck", steer=steer, drive=drive))
    return save_model(g, pal, "reach_stacker", "truck", -1.0, wheels, 45000, 420000,
                      default_tint=(246, 190, 24),
                      notes="Container reach stacker: counterweight at the rear, boom with spreader over the front.")


# ------------------------------------------------------------------ forklift
def build_forklift():
    L, W, H = 22, 10, 17
    pal, P = heavy_palette()
    body = P["body"]
    dark = pal.add("machine_dark", (40, 42, 48), "metal")
    steel = pal.add("fork_steel", (150, 154, 160), "metal")
    g = Grid(L, W, H)
    g.box(1, 3, 0, 15, W - 4, 2, dark)                     # chassis between the wheels
    g.box(0, 0, 3, 15, W - 1, 6, body)                     # body and counterweight
    g.box(0, 0, 3, 3, W - 1, 8, dark)
    g.box(4, 2, 7, 10, W - 3, 7, P["carpet"])
    g.box(5, 3, 8, 6, 6, 10, P["seat"])
    for (x, y) in ((4, 0), (4, W - 1), (13, 0), (13, W - 1)):
        g.box(x, y, 7, x, y, 14, dark)                     # overhead guard posts
    g.box(4, 0, 15, 13, W - 1, 15, dark)
    g.box(12, 2, 7, 12, W - 3, 10, P["dash"])
    g.box(16, 1, 0, 16, W - 2, 15, dark)                   # mast
    g.box(17, 2, 1, 17, W - 3, 6, steel)                   # carriage
    for y in (2, W - 3):
        g.box(17, y, 0, L - 1, y, 0, steel)                # forks
    g.box(0, 3, 6, 0, W - 4, 6, P["tail"], "solid")
    g.box(15, 1, 6, 15, 1, 6, P["head"], "solid")
    g.box(15, W - 2, 6, 15, W - 2, 6, P["head"], "solid")
    g.box(8, 4, 16, 9, 5, 16, P["amber"])
    wheels = [dict(pos=(13.5, y, 1.0), model="wheel_car", steer=False, drive=True) for y in (1.0, W - 1.0)]
    wheels += [dict(pos=(3.5, y, 1.0), model="wheel_car", steer=True, drive=False) for y in (1.0, W - 1.0)]
    return save_model(g, pal, "dock_forklift", "van", -1.0, wheels, 3800, 32000,
                      default_tint=(236, 110, 24),
                      notes="Counterbalance forklift with overhead guard and forks at the front.")


def build():
    return [build_wheel_rail(), build_loco(), build_container_wagon(), build_tank_wagon(), build_trailer_container(),
            build_reach_stacker(), build_forklift()]
