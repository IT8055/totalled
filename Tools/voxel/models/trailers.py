"""trailer_box and trailer_tanker. Deck plate is z=6 (surface at 7 voxels above the road since ground_z=-1)."""
import numpy as np
from voxlib import Grid, save_model
from .buses import heavy_palette
from .trucks import sbox, wheel_list


def underframe(g, P, W, chassis, x0, x1, kp_x, leg_x):
    """Deck plate, chassis beams, landing legs, kingpin and rear underrun bar."""
    g.box(x0, 0, 6, x1, W - 1, 6, P["body"])
    sbox(g, W, x0 + 2, 6, 3, x1 - 8, 7, 5, chassis)
    for x in range(x0 + 4, x1 - 6, 10):
        g.box(x, 8, 3, x, W - 9, 5, chassis)
    # kingpin plate and pin
    g.box(kp_x - 3, 5, 5, kp_x + 3, W - 6, 5, chassis)
    g.set(kp_x, W // 2, 4, P["chrome"])
    # landing legs
    for y in (3, W - 4):
        g.box(leg_x, y, 0, leg_x + 1, y, 5, chassis)
        g.box(leg_x - 1, y, 0, leg_x + 2, y, 0, P["bumper"])
    g.box(leg_x, 3, 3, leg_x, W - 4, 3, chassis)
    # rear underrun bar
    g.box(x0, 2, 3, x0, W - 3, 4, P["bumper"])
    g.box(x0, 2, 5, x0, 2, 5, chassis)
    g.box(x0, W - 3, 5, x0, W - 3, 5, chassis)
    g.box(x0 + 1, 3, 4, x0 + 1, 3, 5, chassis)
    g.box(x0 + 1, W - 4, 4, x0 + 1, W - 4, 5, chassis)
    sbox(g, W, x0, 1, 5, x0, 2, 5, P["tail"])
    g.box(x0, W // 2 - 2, 4, x0, W // 2 + 1, 4, P["plate_y"])
    # reflective side strip on the deck edge
    for x in range(x0 + 2, x1 - 1, 4):
        for y in (0, W - 1):
            g.set(x, y, 6, P["amber"], "solid")


# ------------------------------------------------------------------ box trailer
def build_box():
    L, W, H = 91, 17, 27
    pal, P = heavy_palette()
    chassis = pal.add("chassis", (60, 62, 70), "metal")
    wood = pal.add("deck_wood", (150, 112, 70), "wood")
    g = Grid(L, W, H)
    rng = np.random.default_rng(23)
    kp = 84
    underframe(g, P, W, chassis, 0, L - 1, kp, 66)
    g.hollow_box(0, 0, 7, L - 1, W - 1, 26, P["body"])
    g.box(1, 1, 7, L - 2, W - 2, 7, wood, "solid")
    # roof edge rounding
    for x in range(L):
        for y in (0, W - 1):
            g.set(x, y, 26, 0)
    # ribs and livery bands
    for x in range(8, L - 3, 7):
        for y in (0, W - 1):
            for z in range(8, 26):
                g.set(x, y, z, P["seam"], "solid")
    for x in range(L):
        for y in (0, W - 1):
            for z in (17, 18, 19):
                g.set(x, y, z, P["stripe"], "solid")
    # rear doors
    for z in range(8, 26):
        g.set(0, W // 2, z, P["seam"], "solid")
        g.set(0, W // 2 - 1, z, P["seam"], "solid")
        g.set(0, W // 2 + 1, z, P["seam"], "solid")
    for z in (11, 17, 23):
        for y in (W // 2 - 3, W // 2 + 3):
            g.set(0, y, z, P["chrome"], "solid")
    sbox(g, W, 0, 1, 8, 0, 2, 10, P["tail"], "solid")
    sbox(g, W, 0, 3, 8, 0, 3, 8, P["amber"], "solid")
    # front wall detail: refrigeration-style unit
    g.box(L - 1, 5, 20, L - 1, W - 6, 24, P["pod"], "solid")
    # side marker lights near the roof
    for x in range(4, L - 2, 12):
        for y in (0, W - 1):
            g.set(x, y, 25, P["amber"], "solid")
    # cargo: pallets of cartons
    cols = [pal.add("crate_a", (196, 140, 76), "cargo"), pal.add("crate_b", (50, 110, 205), "cargo"),
            pal.add("crate_c", (215, 70, 55), "cargo"), pal.add("crate_d", (235, 200, 60), "cargo"),
            pal.add("crate_e", (80, 170, 90), "cargo")]
    x = 3
    while x < L - 20:
        w = int(rng.integers(4, 8))
        for (ya, yb) in ((2, 7), (9, 14)):
            if rng.random() < 0.8:
                h = int(rng.integers(3, 12))
                g.box(x, ya, 8, x + w - 1, yb, 7 + h, cols[int(rng.integers(0, 5))])
        x += w + int(rng.integers(1, 5))
    axles = [(9.5, [0.0, 2.0], False, False), (18.5, [0.0, 2.0], False, False), (27.5, [0.0, 2.0], False, False)]
    wheels = wheel_list(W, axles)
    return save_model(g, pal, "trailer_box", "trailer", -1.0, wheels, 9000, 45000, hitch=(float(kp), 8.5, 6.0),
                      default_tint=(235, 235, 240),
                      notes="Box semi-trailer, deck underside z=6, kingpin at hitch_vox. Hollow box with cartons inside.")


# ------------------------------------------------------------------ tanker
def build_tanker():
    L, W, H = 77, 17, 18
    pal, P = heavy_palette()
    chassis = pal.add("chassis", (60, 62, 70), "metal")
    g = Grid(L, W, H)
    kp = 70
    underframe(g, P, W, chassis, 0, L - 1, kp, 58)
    # tank: elliptical cross-section with domed ends
    x0, x1 = 3, 73
    cy, cz, ry, rz = W / 2.0, 12.0, 7.4, 5.4
    tank = np.zeros(g.a.shape, bool)
    Y, Z = np.ogrid[0:W, 0:H]
    for x in range(x0, x1 + 1):
        d = min(x - x0, x1 - x) + 0.5
        f = 1.0 if d >= 3 else np.sqrt(max(1 - ((3 - d) / 3.0) ** 2, 0.0))
        f = max(f, 0.3)
        m = ((Y + 0.5 - cy) / (ry * f)) ** 2 + ((Z + 0.5 - cz) / (rz * f)) ** 2 <= 1.0
        tank[x] = m
    tank[:, :, :7] = False
    f = tank
    p = np.pad(f, 1, constant_values=False)
    inner = (p[2:, 1:-1, 1:-1] & p[:-2, 1:-1, 1:-1] & p[1:-1, 2:, 1:-1] & p[1:-1, :-2, 1:-1]
             & p[1:-1, 1:-1, 2:] & p[1:-1, 1:-1, :-2])
    shell = f & ~inner
    g.a[shell] = P["chrome"]
    g.a[inner] = P["fuel"]
    # painted bands
    for (a, b) in ((14, 18), (36, 40), (58, 62)):
        for x in range(a, b + 1):
            idx = np.argwhere(shell[x])
            for y, z in idx:
                g.a[x, y, z] = P["body"]
    # tank cradle supports
    for x in (10, 36, 62):
        g.box(x, 4, 6, x + 1, W - 5, 6, chassis)
    # top walkway, manhole caps, ladder
    for x in range(6, 71):
        g.set(x, W // 2, 16, P["engine"], "solid") if g.get(x, W // 2, 16) else None
    zt = int(np.argwhere(tank[40, W // 2])[:, 0].max()) if tank[40, W // 2].any() else 16
    for x in (18, 38, 58):
        g.box(x - 1, W // 2 - 1, zt + 1, x + 1, W // 2 + 1, zt + 1, P["engine"])
        g.set(x, W // 2, zt + 1, P["chrome"])
    for y in (5, W - 6):
        g.box(1, y, 7, 1, y, 15, P["chrome"])
    for z in range(8, 16, 2):
        g.box(1, 6, z, 1, W - 7, z, P["chrome"])
    # tail lights on the deck edge, valves at the rear
    g.box(2, 7, 7, 2, W - 8, 8, P["engine"], "empty")
    g.box(2, 8, 7, 2, 8, 8, P["chrome"])
    # side hazard diamonds (amber) on tank
    for x in (28, 50):
        for y in range(W):
            idx = np.argwhere(shell[x, y])
            if len(idx) and y in (3, W - 4):
                g.set(x, y, int(idx[:, 0].min()) + 2, P["amber"], "solid")
    axles = [(7.5, [0.0, 2.0], False, False), (16.5, [0.0, 2.0], False, False), (25.5, [0.0, 2.0], False, False)]
    wheels = wheel_list(W, axles)
    return save_model(g, pal, "trailer_tanker", "trailer", -1.0, wheels, 30000, 180000, hitch=(float(kp), 8.5, 6.0),
                      default_tint=(225, 230, 240),
                      notes="Tanker semi-trailer. Fuel is fully enclosed by the chrome tank shell; painted bands use the tint index.")


def build():
    return [build_box(), build_tanker()]
