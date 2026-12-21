"""bus_single, bus_double, coach (and shared heavy-vehicle helpers)."""
import numpy as np
from voxlib import Palette, Grid, save_model, wheel_arch
from .carbuilder import interp_top

TRUCK_WHEEL = 3.5  # wheel_truck radius


def heavy_palette():
    pal = Palette()
    P = {}
    P["body"] = pal.paint("body", 1.0)
    P["seam"] = pal.paint("seam", 0.72)
    P["stripe"] = pal.paint("stripe", 0.55)
    P["glass"] = pal.add("glass", (38, 52, 74), "glass")
    P["bumper"] = pal.add("bumper", (38, 38, 44), "plastic")
    P["under"] = pal.add("underbody", (28, 28, 32), "plastic")
    P["filler"] = pal.add("filler", (70, 72, 82), "plastic")
    P["liner"] = pal.add("arch_liner", (30, 30, 34), "plastic")
    P["engine"] = pal.add("engine", (120, 126, 140), "metal")
    P["chrome"] = pal.add("chrome", (225, 232, 240), "chrome")
    P["head"] = pal.add("headlight", (255, 248, 200), "light_head")
    P["tail"] = pal.add("taillight", (235, 20, 25), "light_tail")
    P["amber"] = pal.add("indicator", (255, 160, 20), "light_amber")
    P["plate_w"] = pal.add("plate_front", (245, 245, 240), "plastic")
    P["plate_y"] = pal.add("plate_rear", (255, 205, 20), "plastic")
    P["seat"] = pal.add("seat", (40, 74, 160), "interior")
    P["seat2"] = pal.add("seat_alt", (190, 50, 70), "interior")
    P["carpet"] = pal.add("carpet", (62, 62, 72), "interior")
    P["dash"] = pal.add("dash", (44, 44, 52), "plastic")
    P["wheel"] = pal.add("steering_wheel", (18, 18, 20), "plastic")
    P["grille"] = pal.add("grille", (16, 16, 18), "plastic")
    P["sign"] = pal.add("destination", (255, 170, 30), "light_sign")
    P["cream"] = pal.add("trim_cream", (240, 236, 220), "plastic")
    P["pod"] = pal.add("roof_pod", (205, 210, 220), "plastic")
    P["fuel"] = pal.add("fuel", (255, 150, 30), "fuel")
    return pal, P


def window_x_list(x0, x1, gl, doors=(), skip=()):
    """x cells that hold glass: runs of gl cells separated by 1-cell pillars."""
    out = []
    for x in range(x0, x1 + 1):
        if (x - x0) % (gl + 1) == gl:
            continue
        if any(a <= x <= b for a, b in doors) or any(a <= x <= b for a, b in skip):
            continue
        out.append(x)
    return out


def seat_rows(g, P, xs, z0, y_pairs, top, kind="seat", backh=3, skip=()):
    for x in xs:
        if any(not (x + 2 < a or x > b) for a, b in skip):
            continue
        for (ya, yb) in y_pairs:
            col = P[kind] if ((x // 4) % 2 == 0) else P[kind]
            zt = min(z0 + backh - 1, top[min(x, len(top) - 1)] - 1)
            g.box(x + 1, ya, z0, x + 2, yb, z0, col)
            g.box(x, ya, z0, x, yb, zt, col)


def wheel_hump(g, P, cx, z0, W):
    """Plastic wheel-arch cover inside the saloon so the floor stays closed above the wheel."""
    g.box(int(cx - 4), 1, z0, int(cx + 3), 3, z0 + 1, P["liner"], "empty")
    g.box(int(cx - 4), W - 4, z0, int(cx + 3), W - 2, z0 + 1, P["liner"], "empty")


def build_bus(s, extras=None):
    L, W, H = s["L"], s["W"], s["H"]
    floor = s["floor"]
    pal, P = heavy_palette()
    g = Grid(L, W, H)
    top = interp_top(s["prof"], L)
    roof = max(top)
    # silhouette + roof-edge rounding
    for x in range(L):
        g.box(x, 0, 0, x, W - 1, top[x], P["body"])
        if s.get("rake_from") is None or x < s["rake_from"]:
            g.set(x, 0, top[x], 0)
            g.set(x, W - 1, top[x], 0)
    g.box(0, 0, 0, L - 1, W - 1, 0, P["under"], "solid")
    for z in range(1, H):
        for x in (0, L - 1):
            g.set(x, 0, z, 0)
            g.set(x, W - 1, z, 0)
    # decks
    decks = s["decks"]  # list of (z0, z1_or_None)
    for (z0, z1) in decks:
        for x in range(1, L - 1):
            zt = top[x] - 1 if z1 is None else min(z1, top[x] - 1)
            if zt >= z0:
                ya = 2 if (s.get("rake_from") is not None and x >= s["rake_from"]) else 1
                g.box(x, ya, z0, x, W - 1 - ya, zt, 0)
        g.box(1, 1, z0 - 1, L - 2, W - 2, z0 - 1, P["carpet"], "solid")
    # front screens, rear screen, side windows
    sx0 = s.get("rake_from")
    if sx0 is not None:
        for x in range(sx0, L):
            zlow = top[x + 1] + 1 if x + 1 < L else top[x]
            g.box(x, 2, zlow, x, W - 3, top[x], P["glass"])
    for (z0, z1) in s["front_glass"]:
        g.box(L - 1, 2, z0, L - 1, W - 3, z1, P["glass"], "solid")
    for (z0, z1) in s["rear_glass"]:
        g.box(0, 3, z0, 0, W - 4, z1, P["glass"], "solid")
    doors = s.get("doors", [])
    for (z0, z1) in s["win_rows"]:
        xs = window_x_list(s["win_x"][0], s["win_x"][1], s["gl"], doors=doors if z0 < s.get("door_top", 99) else ())
        for x in xs:
            for z in range(z0, z1 + 1):
                g.set(x, 0, z, P["glass"], "solid")
                g.set(x, W - 1, z, P["glass"], "solid")
        # right side (y=0) has no doors: fill door gaps with glass again
        for (da, db) in (doors if z0 < s.get("door_top", 99) else ()):
            for x in range(da, db + 1):
                for z in range(z0, z1 + 1):
                    g.set(x, 0, z, P["glass"] if (x - da) % 3 != 2 else P["body"], "solid")
    for (da, db) in doors:
        zb, zt = s["door_z"]
        for x in range(da, db + 1):
            seam = (x == (da + db) // 2) or (x == (da + db + 1) // 2 and (db - da) % 2 == 1)
            for z in range(zb, zt + 1):
                g.set(x, W - 1, z, P["seam"] if seam else P["glass"], "solid")
            g.set(x, W - 1, zb - 1, P["bumper"], "solid")
    # trim
    fb = s.get("front_bumper", (1, 2))
    g.box(L - 1, 1, fb[0], L - 1, W - 2, fb[1], P["bumper"], "solid")
    g.box(0, 1, 1, 0, W - 2, 2, P["bumper"], "solid")
    hz = s.get("head_z", 3)
    for y in (1, 2, 3):
        for z in range(hz, hz + 2):
            g.set(L - 1, y, z, P["head"], "solid")
            g.set(L - 1, W - 1 - y, z, P["head"], "solid")
    g.set(L - 1, 4, hz, P["amber"], "solid")
    g.set(L - 1, W - 5, hz, P["amber"], "solid")
    for y in range(6, W - 6):
        for z in range(hz, hz + 2):
            g.set(L - 1, y, z, P["grille"], "solid")
    g.box(L - 1, (W - 4) // 2, 2, L - 1, (W - 4) // 2 + 3, 2, P["plate_w"], "solid")
    tz0, tz1 = s.get("tail", (4, 8))
    for z in range(tz0, tz1 + 1):
        for y in (1, 2):
            g.set(0, y, z, P["tail"], "solid")
            g.set(0, W - 1 - y, z, P["tail"], "solid")
    g.set(0, 3, tz0, P["amber"], "solid")
    g.set(0, W - 4, tz0, P["amber"], "solid")
    g.box(0, (W - 4) // 2, 3, 0, (W - 4) // 2 + 3, 3, P["plate_y"], "solid")
    g.set(0, W - 5, 1, P["chrome"], "solid")
    for sx in s.get("seams", []):
        for z in range(2, s["belt"] + 1):
            g.set(sx, 0, z, P["seam"], "solid")
            g.set(sx, W - 1, z, P["seam"], "solid")
    for x in range(L):
        g.set(x, 0, 1, P["bumper"], "solid")
        g.set(x, W - 1, 1, P["bumper"], "solid")
    # coloured bands
    for (z0, z1, x0, x1, key) in s.get("bands", []):
        for y in (0, W - 1):
            g.box(x0, y, z0, x1, y, z1, P[key], "solid")
    # destination / signs
    for (z0, z1, ya, yb) in s.get("front_signs", []):
        g.box(L - 1, ya, z0, L - 1, yb, z1, P["sign"], "solid")
    for (x0, x1, z0, z1) in s.get("side_signs", []):
        for y in (0, W - 1):
            g.box(x0, y, z0, x1, y, z1, P["sign"], "solid")
    # coach luggage hold (enclosed)
    if s.get("hold"):
        hx0, hx1, hz0, hz1 = s["hold"]
        g.box(hx0, 2, hz0, hx1, W - 3, hz1, 0)
    # buried cells become filler
    keep = g.a != 0
    ex = g.exposed()
    g.a[keep & ~ex] = P["filler"]
    # wheels, arches, housings
    wx = s["wheel_x"]
    void = np.zeros(g.a.shape, bool)
    for cx in wx:
        before = g.a != 0
        for ys in ((0, 1), (W - 2, W - 1)):
            wheel_arch(g, cx, 2.5, TRUCK_WHEEL, ys)
        void |= before & (g.a == 0)
    dil = np.zeros_like(void)
    dil[1:] |= void[:-1]; dil[:-1] |= void[1:]
    dil[:, 1:] |= void[:, :-1]; dil[:, :-1] |= void[:, 1:]
    dil[:, :, 1:] |= void[:, :, :-1]; dil[:, :, :-1] |= void[:, :, 1:]
    g.a[dil & (g.a != 0) & (g.a != P["glass"])] = P["liner"]
    if s.get("humps", True):
        for cx in wx:
            wheel_hump(g, P, cx, floor, W)
    # engine and fuel
    ex0, ex1, ez1 = s["engine"]
    for x in range(ex0, ex1 + 1):
        for y in range(3, W - 3):
            for z in range(1, ez1 + 1):
                if g.a[x, y, z] == P["filler"]:
                    g.a[x, y, z] = P["engine"]
    fx, fy, fz = s["fuel"]
    g.box(fx, fy, fz, fx + 1, fy + 2, fz, P["fuel"])
    if hasattr(g, "a") and s.get("hold"):
        pass
    c = type("C", (), {})()
    c.g, c.P, c.pal, c.s, c.top = g, P, pal, s, top
    if extras:
        extras(g, c)
    return g, pal, P, c


def wheels_for(s):
    W = s["W"]
    out = []
    fx = max(s["wheel_x"])
    dual = s.get("dual_x", [])
    for cx in s["wheel_x"]:
        for y in (1.0, W - 1.0):
            out.append(dict(pos=(cx, y, 2.5), model="wheel_truck", steer=(cx == fx), drive=(cx != fx)))
    return out


def finish_bus(g, pal, s, **kw):
    return save_model(g, pal, s["name"], "bus", -1.0, wheels_for(s), s["mass"], s["value"],
                      notes=s.get("notes", ""), default_tint=s.get("default_tint"), **kw)


# ---------------------------------------------------------------- single decker
def single_extras(g, c):
    P, W, top, s = c.P, c.s["W"], c.top, c.s
    L = s["L"]
    # roof pod
    g.box(14, 5, 19, 36, W - 6, 19, P["pod"])
    g.box(44, 6, 19, 50, W - 7, 19, P["pod"])
    # seats
    left, right = (W - 6, W - 2), (1, 5)
    xs = [3, 7, 21, 25, 39, 43]
    seat_rows(g, P, xs, 6, [(1, 5), (W - 6, W - 2)], top, "seat", skip=[(11, 19), (47, 56)])
    g.box(1, 1, 6, 1, W - 2, 8, P["seat2"])
    g.box(2, 1, 6, 3, W - 2, 6, P["seat2"])
    # driver cab: dash, wheel, seat
    g.box(L - 3, 2, 6, L - 2, W - 3, 7, P["dash"])
    g.set(L - 4, 4, 7, P["wheel"])
    g.box(L - 4, 3, 8, L - 4, 5, 8, P["wheel"])
    g.box(L - 8, 2, 6, L - 7, 5, 6, P["seat2"])
    g.box(L - 9, 2, 6, L - 9, 5, 9, P["seat2"])
    # poles
    for x, y in ((33, 7), (33, 10), (L - 12, 8), (60, 11)):
        g.box(x, y, 6, x, y, 17, P["chrome"])


SINGLE = dict(name="bus_single", L=73, W=17, H=20, floor=6, belt=9,
              prof=[(0, 18), (72, 18)], decks=[(6, None)],
              front_glass=[(10, 16)], rear_glass=[(12, 16)],
              win_rows=[(10, 16)], win_x=(5, 70), gl=5, doors=[(60, 65), (31, 36)],
              door_z=(8, 16), door_top=17, wheel_x=[15.5, 52.5], seams=[],
              front_signs=[(17, 17, 3, 13)], side_signs=[(48, 56, 17, 17)],
              bands=[(9, 9, 1, 71, "cream")], engine=(2, 10, 4), fuel=(30, 7, 3),
              tail=(4, 8), mass=11000, value=180000, default_tint=(205, 22, 28),
              notes="Single-deck bus, doors on the left (kerb) side.")


# ---------------------------------------------------------------- double decker
def double_extras(g, c):
    P, W, top, s = c.P, c.s["W"], c.top, c.s
    L = s["L"]
    # stairs on the left side, rising towards the front
    for k in range(10):
        g.box(36 + k, W - 5, 6, 36 + k, W - 2, 6 + k, P["carpet"])
    g.box(42, W - 5, 16, 48, W - 2, 16, 0)   # opening in the upper floor
    g.box(36, W - 6, 6, 45, W - 6, 6, P["liner"])
    for k in range(9):
        g.box(36 + k, W - 6, 6, 36 + k, W - 6, 7 + k, P["chrome"])
    # lower deck seats
    xs = [3, 7, 21, 25, 49, 53]
    seat_rows(g, P, xs, 6, [(1, 5), (W - 6, W - 2)], top, "seat", skip=[(10, 18), (46, 54), (29, 36)])
    seat_rows(g, P, [38, 42], 6, [(1, 5)], top, "seat")
    g.box(1, 1, 6, 1, W - 2, 8, P["seat2"])
    g.box(2, 1, 6, 3, W - 2, 6, P["seat2"])
    # driver cab
    g.box(L - 3, 2, 6, L - 2, W - 3, 7, P["dash"])
    g.set(L - 4, 4, 7, P["wheel"])
    g.box(L - 4, 3, 8, L - 4, 5, 8, P["wheel"])
    g.box(L - 8, 2, 6, L - 7, 5, 6, P["seat2"])
    g.box(L - 9, 2, 6, L - 9, 5, 9, P["seat2"])
    # upper deck seats
    xs2 = list(range(4, 62, 4))
    seat_rows(g, P, xs2, 17, [(1, 5), (W - 6, W - 2)], top, "seat2", skip=[(41, 49)])
    seat_rows(g, P, [41, 45], 17, [(1, 5)], top, "seat2")
    g.box(L - 6, 1, 17, L - 5, W - 2, 17, P["seat"])   # front row seats
    g.box(L - 7, 1, 17, L - 7, W - 2, 19, P["seat"])
    g.box(1, 1, 17, 1, W - 2, 19, P["seat"])
    # poles
    for x, y in ((33, 7), (60, 8), (28, 9)):
        g.box(x, y, 6, x, y, 15, P["chrome"])
    for x, y in ((20, 8), (52, 8)):
        g.box(x, y, 17, x, y, 27, P["chrome"])


DOUBLE = dict(name="bus_double", L=70, W=17, H=29, floor=6, belt=8,
              prof=[(0, 28), (69, 28)], decks=[(6, 15), (17, None)],
              front_glass=[(9, 14), (20, 26)], rear_glass=[(9, 14), (20, 26)],
              win_rows=[(9, 14), (20, 26)], win_x=(4, 67), gl=5, doors=[(57, 62), (29, 34)],
              door_z=(8, 14), door_top=16, wheel_x=[14.5, 50.5], seams=[],
              front_signs=[(15, 16, 3, 13)], side_signs=[(44, 52, 15, 16)],
              bands=[(15, 19, 1, 68, "cream")], engine=(2, 9, 4), fuel=(30, 7, 3),
              tail=(4, 8), mass=12000, value=250000, default_tint=(205, 22, 28),
              notes="Red double-decker; stairs on the left behind the mid door, opening in the upper floor.")


# ---------------------------------------------------------------- coach
def coach_extras(g, c):
    P, W, top, s = c.P, c.s["W"], c.top, c.s
    L = s["L"]
    cases = [c.pal.add("case_a", (200, 60, 50), "cargo"), c.pal.add("case_b", (60, 100, 200), "cargo"),
             c.pal.add("case_c", (220, 190, 80), "cargo")]
    for i, x in enumerate(range(26, 50, 5)):
        g.box(x, 3, 2, x + 3, 6, 4 + (i % 2), cases[i % 3])
        g.box(x + 1, 9, 2, x + 4, 12, 3 + (i % 3 == 0), cases[(i + 1) % 3])
    # a few hold doors as seams
    for x in (25, 37, 51):
        for z in range(2, 8):
            for y in (0, W - 1):
                g.set(x, y, z, P["seam"], "solid")
    # seats
    xs = list(range(3, 60, 4))
    seat_rows(g, P, xs, 10, [(1, 5), (W - 6, W - 2)], top, "seat", backh=4)
    g.box(L - 6, 2, 10, L - 5, 5, 10, P["seat2"])
    g.box(L - 7, 2, 10, L - 7, 5, 13, P["seat2"])
    z0 = 10
    for x in range(L - 7, L - 5):
        pass
    # dash and steering
    d = L - 10
    g.box(d, 2, 10, d + 1, W - 3, 11, P["dash"])
    g.set(d - 1, 4, 11, P["wheel"])
    g.box(d - 1, 3, 12, d - 1, 5, 12, P["wheel"])
    # roof vents
    g.box(20, 6, 23, 24, W - 7, 23, P["pod"]) if H_ok(g, 23) else None


def H_ok(g, z):
    return g.a.shape[2] > z


COACH = dict(name="coach", L=80, W=17, H=24, floor=10, belt=14,
             prof=[(0, 22), (74, 22), (79, 16)], decks=[(10, None)], rake_from=75,
             front_glass=[], rear_glass=[(15, 20)],
             win_rows=[(15, 20)], win_x=(4, 74), gl=7, doors=[(65, 70)],
             door_z=(11, 20), door_top=21, wheel_x=[9.5, 17.5, 61.5], seams=[], humps=False,
             front_signs=[(14, 15, 3, 13)], side_signs=[],
             bands=[(11, 13, 1, 78, "stripe")], hold=(24, 52, 2, 7),
             engine=(2, 14, 8), fuel=(56, 7, 4), tail=(5, 8), head_z=5, front_bumper=(1, 3),
             mass=14000, value=300000, default_tint=(70, 70, 215),
             notes="Tri-axle coach; enclosed luggage hold with suitcases between the axles.")


def build():
    out = []
    for spec, ex in ((SINGLE, single_extras), (DOUBLE, double_extras), (COACH, coach_extras)):
        g, pal, P, c = build_bus(spec, ex)
        out.append(finish_bus(g, pal, spec))
    return out
