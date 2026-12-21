"""van (panel van) and ice_cream_van."""
from .carbuilder import build_car, finish


def van_extras(g, c):
    P, W, top = c.P, c.s["W"], c.top
    c1 = c.pal.add("crate_a", (196, 140, 76), "cargo")
    c2 = c.pal.add("crate_b", (50, 110, 205), "cargo")
    c3 = c.pal.add("crate_c", (215, 70, 55), "cargo")
    # bulkhead between cab and load area
    g.box(20, 2, 5, 20, W - 3, 13, P["dash"])
    for y in (4, W - 5):
        for z in range(8, 11):
            g.set(20, y, z, P["glass"])
    g.box(2, 2, 5, 6, 6, 8, c1)
    g.box(2, 7, 5, 5, W - 3, 7, c2)
    g.box(8, 2, 5, 10, 5, 7, c3)
    g.box(8, 8, 5, 12, W - 3, 6, c1)
    g.box(2, 2, 9, 4, 5, 10, c2)
    # rear door seam
    for z in range(4, 15):
        g.set(0, W // 2, z, P["seam"], "solid")
    for z in range(8, 14):
        g.set(0, 3, z, P["bumper"], "solid")
        g.set(0, W - 4, z, P["bumper"], "solid")
    # roof vent
    g.box(14, 5, 16, 17, 7, 16, P["bumper"]) if g.a.shape[2] > 16 else None


VAN = dict(name="van", category="van", L=36, W=13, H=16, belt=7, floor=5, wheel="wheel_van", rear="vertical",
           prof=[(0, 15), (23, 15), (28, 7), (32, 7), (35, 5)],
           cav=(1, 27), windows=[(21, 27, 12)], seams=[20], wheel_x=[7.5, 28.5],
           seats=[(22, "split")], mirror_x=26, mirror_h=2, tail=(4, 9), tail_w=2,
           rear_bumper=(1, 3), front_bumper=(1, 2), grille_chrome=True,
           fuel=(22, 23, 5, 6, 3), mass=2200, value=28000)


def ice_extras(g, c):
    P, W, top = c.P, c.s["W"], c.top
    L = c.s["L"]
    pink = c.pal.add("cone_scoop", (255, 140, 185), "plastic")
    wafer = c.pal.add("cone_wafer", (226, 172, 92), "plastic")
    awn_a = c.pal.add("awning_pink", (255, 110, 160), "cloth")
    awn_b = c.pal.add("awning_white", (255, 250, 250), "cloth")
    band = c.pal.add("band_white", (245, 245, 250), "plastic")
    sign = c.pal.add("menu_board", (255, 235, 120), "light_sign")
    metal = c.pal.add("counter", (205, 210, 220), "metal")
    tub = c.pal.add("tub", (120, 200, 255), "cargo")
    tub2 = c.pal.add("tub2", (255, 255, 255), "cargo")
    yl, yr = W - 2, W - 1
    # serving hatch on the left (kerb) side
    g.box(10, yl, 9, 15, yl, 10, 0)
    g.box(10, W - 4, 5, 15, W - 2, 8, metal)
    g.box(10, yr, 8, 15, yr, 8, metal)
    g.box(17, yl, 9, 20, yl, 10, sign, "solid")
    for x in range(9, 17):
        g.set(x, yr, 11, awn_a if x % 2 == 0 else awn_b)
    # white livery band
    for x in range(1, 31):
        for y in (0, W - 1):
            g.set(x, y, 6, band, "solid")
    # freezers inside
    g.box(2, 2, 5, 6, 5, 7, tub)
    g.box(2, 8, 5, 6, W - 3, 7, tub2)
    g.box(19, 2, 5, 22, W - 3, 7, metal) if False else None
    g.box(20, 2, 5, 20, W - 3, 11, P["dash"])
    # roof cone
    g.box(13, 6, 13, 14, 7, 13, wafer)
    for x in range(12, 16):
        for y in range(5, 9):
            if (x in (12, 15)) and (y in (5, 8)):
                continue
            g.set(x, y, 14, wafer)
    g.sphere(14.0, W / 2.0, 16.6, 2.2, pink, "empty")


ICE = dict(name="ice_cream_van", category="van", L=37, W=14, H=19, belt=7, floor=5, wheel="wheel_van",
           rear="vertical", prof=[(0, 12), (24, 12), (29, 7), (33, 7), (36, 5)],
           cav=(1, 28), windows=[(22, 28, 10)], seams=[21], wheel_x=[7.5, 29.5],
           seats=[(23, "split")], mirror_x=27, mirror_h=2, tail=(4, 8), tail_w=2,
           rear_bumper=(1, 3), front_bumper=(1, 2), fuel=(23, 24, 5, 6, 3),
           mass=2600, value=35000, default_tint=(255, 150, 190),
           notes="Pastel ice cream van: serving hatch on the left side, cone on the roof.")


def build():
    out = []
    for spec, ex in ((VAN, van_extras), (ICE, ice_extras)):
        g, pal, P, c = build_car(spec, ex)
        out.append(finish(g, pal, spec))
    return out
