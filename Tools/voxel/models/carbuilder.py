"""Generic road-vehicle builder: side profile + hollow cabin + solid engine bay, left/right symmetric.
Used by cars.py and vans.py. All sizes in voxels (15 cm)."""
import numpy as np
from voxlib import Palette, Grid, save_model, wheel_arch

WHEELS = {  # model: (size, centre z when ground is z=-1)
    "wheel_car": (4, 1.0),
    "wheel_van": (5, 1.5),
}


def interp_top(prof, L):
    xs = [p[0] for p in prof]
    ys = [p[1] for p in prof]
    return [int(np.floor(np.interp(x, xs, ys) + 0.5)) for x in range(L)]


def make_palette():
    pal = Palette()
    P = {}
    P["body"] = pal.paint("body", 1.0)
    P["seam"] = pal.paint("seam", 0.78)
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
    P["seat"] = pal.add("seat", (150, 74, 62), "interior")
    P["carpet"] = pal.add("carpet", (62, 62, 72), "interior")
    P["dash"] = pal.add("dash", (44, 44, 52), "plastic")
    P["wheel"] = pal.add("steering_wheel", (18, 18, 20), "plastic")
    P["grille"] = pal.add("grille", (16, 16, 18), "plastic")
    P["mirror"] = pal.add("mirror", (30, 30, 34), "plastic")
    P["fuel"] = pal.add("fuel", (255, 150, 30), "fuel")
    return pal, P


class Ctx:
    pass


def build_car(s, extras=None):
    """s: spec dict. Returns (grid, palette, P, ctx)."""
    L, W, H = s["L"], s["W"], s["H"]
    belt = s["belt"]
    floor = s["floor"]
    wheel = s.get("wheel", "wheel_car")
    wsize, wcz = WHEELS[wheel]
    pal, P = make_palette()
    for k, v in s.get("palette", {}).items():
        P[k] = v(pal) if callable(v) else v
    g = Grid(L, W, H)
    top = interp_top(s["prof"], L)
    c = Ctx()
    c.top, c.P, c.pal, c.s = top, P, pal, s
    body = P["body"]
    sym = lambda x, y, z, col, mode="set": (g.set(x, y, z, col, mode), g.set(x, W - 1 - y, z, col, mode))

    # 1. silhouette
    for x in range(L):
        t = top[x]
        g.box(x, 0, 0, x, W - 1, min(t, belt), body)
        if t > belt:
            g.box(x, 1, belt + 1, x, W - 2, t, body)
    # underbody row
    g.box(0, 0, 0, L - 1, W - 1, 0, P["under"], "solid")
    # plan-view corner rounding
    for z in range(1, H):
        for x in (0, L - 1):
            g.set(x, 0, z, 0)
            g.set(x, W - 1, z, 0)
    # optional extra carving hook before cabin (e.g. truck bed)
    roofmax = max(top)
    xs_roof = [x for x in range(L) if top[x] == roofmax]
    rx0, rx1 = min(xs_roof), max(xs_roof)

    # 2. glass on sloped screens
    ws = s.get("ws")
    if ws is None:
        ws = [x for x in range(rx1 + 1, L) if belt < top[x] < roofmax]
        ws = (min(ws), max(ws)) if ws else None
    rw = s.get("rw")
    if rw is None and s.get("rear", "slope") == "slope":
        cols = [x for x in range(0, rx0) if belt < top[x] < roofmax and x >= s.get("rw_min", 0)]
        rw = (min(cols), max(cols)) if cols else None

    # 3. cabin cavity
    xa, xb = s["cav"]
    for x in range(xa, xb + 1):
        zt = top[x] - 1
        if zt < floor:
            continue
        g.box(x, 1, floor, x, W - 2, min(zt, belt), 0)
        if zt > belt:
            g.box(x, 2, belt + 1, x, W - 3, zt, 0)
    # sloped screens: staircase of glass, risers included so it reads as one pane
    if ws:
        for x in range(ws[0], ws[1] + 1):
            zlow = top[x + 1] + 1 if x + 1 < L else top[x]
            g.box(x, 2, max(zlow, belt + 1), x, W - 3, top[x], P["glass"])
    if rw:
        for x in range(rw[0], rw[1] + 1):
            zlow = top[x - 1] + 1 if x - 1 >= 0 else top[x]
            g.box(x, 2, max(min(zlow, top[x]), belt + 1), x, W - 3, top[x], P["glass"])
    # carpet
    g.box(xa, 1, floor - 1, xb, W - 2, floor - 1, P["carpet"], "solid")
    # rear / extra glass faces
    if s.get("rear_glass"):
        z0, z1 = s["rear_glass"]
        g.box(0, 2, z0, 0, W - 3, z1, P["glass"], "solid")
    # side windows
    for w in s["windows"]:
        wa, wb = w[0], w[1]
        zmax = w[2] if len(w) > 2 else 999
        for x in range(wa, wb + 1):
            for z in range(belt + 1, min(top[x], zmax + 1)):
                sym(x, 1, z, P["glass"])
    if s.get("bed"):
        bx0, bx1, bz = s["bed"]
        g.box(bx0, 1, bz, bx1, W - 2, H, 0)
        g.box(bx0, 1, bz - 1, bx1, W - 2, bz - 1, P["carpet"], "solid")
    # 4. trim: bumpers, lights, plates, grille, seams
    fb = s.get("front_bumper", (1, 1))
    rb = s.get("rear_bumper", (1, 2))
    g.box(L - 1, 1, fb[0], L - 1, W - 2, fb[1], P["bumper"], "solid")
    g.box(0, 1, rb[0], 0, W - 2, rb[1], P["bumper"], "solid")
    ym = W // 2
    pw = 4 if W % 2 == 0 else 3
    py0 = ym - pw // 2 if W % 2 == 0 else ym - 1
    py0 = (W - pw) // 2
    g.box(L - 1, py0, s.get("plate_f_z", 1), L - 1, py0 + pw - 1, s.get("plate_f_z", 1), P["plate_w"], "solid")
    g.box(0, py0, s.get("plate_r_z", rb[1]), 0, py0 + pw - 1, s.get("plate_r_z", rb[1]), P["plate_y"], "solid")
    hz = s.get("head_z", top[L - 1] - 2)
    hh = s.get("head_h", 2)
    for y in (1, 2):
        for z in range(hz, hz + hh):
            sym(L - 1, y, z, P["head"], "solid")
    for z in range(hz, hz + hh):
        for y in range(4, W - 4):
            g.set(L - 1, y, z, P["grille"], "solid")
    if s.get("grille_chrome"):
        for y in range(4, W - 4):
            g.set(L - 1, y, hz + hh, P["chrome"], "solid")
    sym(L - 1, 3, hz, P["amber"], "solid")
    tz0, tz1 = s.get("tail", (3, 4))
    ty1 = s.get("tail_w", 3)
    for z in range(tz0, tz1 + 1):
        for y in range(1, ty1 + 1):
            sym(0, y, z, P["tail"], "solid")
    sym(0, ty1, tz0, P["amber"], "solid")
    for ey in s.get("exhaust", [W - 4]):
        g.set(0, ey, rb[0], P["chrome"], "solid")
        g.set(0, W - 1 - ey if s.get("dual_exhaust") else ey, rb[0], P["chrome"], "solid")
    # sill trim
    for x in range(L):
        g.set(x, 0, 1, P["bumper"], "solid")
        g.set(x, W - 1, 1, P["bumper"], "solid")
    for sx in s.get("seams", []):
        for z in range(3, belt + 1):
            sym(sx, 0, z, P["seam"], "solid")
    # 5. filler: buried cells are plastic filler
    ex = g.exposed()
    buried = (g.a != 0) & ~ex
    g.a[buried] = P["filler"]
    # 6. wheel arches + liner
    wl = []
    ch = wsize / 2.0
    for wx in s["wheel_x"]:
        wl.append(wx)
    r = ch
    void = np.zeros(g.a.shape, bool)
    for wx in wl:
        before = g.a != 0
        for ys in ((0, 1), (W - 2, W - 1)):
            wheel_arch(g, wx, wcz, r, ys)
        void |= before & (g.a == 0)
    dil = np.zeros_like(void)
    dil[1:] |= void[:-1]; dil[:-1] |= void[1:]
    dil[:, 1:] |= void[:, :-1]; dil[:, :-1] |= void[:, 1:]
    dil[:, :, 1:] |= void[:, :, :-1]; dil[:, :, :-1] |= void[:, :, 1:]
    g.a[dil & (g.a != 0) & (g.a != P["glass"])] = P["liner"]
    # 7. interior
    dz = floor
    for (sx, kind) in s.get("seats", []):
        zt = lambda x: min(floor + 2, top[x] - 1)
        ranges = [(2, 4), (W - 5, W - 3)] if kind == "split" else [(2, W - 3)]
        for (ya, yb) in ranges:
            g.box(sx + 1, ya, floor, sx + 2, yb, floor, P["seat"])
            g.box(sx, ya, floor, sx, yb, zt(sx), P["seat"])
    if s.get("dash", True):
        for x in (xb - 1, xb):
            g.box(x, 2, floor, x, W - 3, min(floor + 1, top[x] - 1), P["dash"])
        sy = 3
        zbar = min(floor + 2, top[xb - 2] - 1)
        g.set(xb - 2, sy, zbar - 1, P["wheel"])
        g.box(xb - 2, sy - 1, zbar, xb - 2, sy + 1, zbar, P["wheel"])
    # 8. engine + fuel
    ex0, ex1 = s.get("engine", (xb + 2, L - 3))
    for x in range(ex0, ex1 + 1):
        for y in range(3, W - 3):
            for z in range(1, top[x] - 1):
                if g.a[x, y, z] == P["filler"]:
                    g.a[x, y, z] = P["engine"]
    fx0, fx1, fy0, fy1, fz = s["fuel"]
    g.box(fx0, fy0, fz, fx1, fy1, fz, P["fuel"])
    # 9. mirrors
    mx = s.get("mirror_x")
    if mx is not None:
        for k in range(s.get("mirror_h", 1)):
            sym(mx, 0, belt + 1 + k, P["mirror"])
    # roof/aerials etc.
    c.g = g
    c.sym = sym
    c.top = top
    c.belt = belt
    if extras:
        extras(g, c)
    return g, pal, P, c


def finish(g, pal, s, wheel_pos_ext=None, **kw):
    L, W = s["L"], s["W"]
    wheel = s.get("wheel", "wheel_car")
    wsize, wcz = WHEELS[wheel]
    wheels = []
    fx = max(s["wheel_x"])
    for wx in s["wheel_x"]:
        for y in (1.0, W - 1.0):
            wheels.append(dict(pos=(wx, y, wcz), model=wheel, steer=(wx == fx), drive=(wx != fx)
                               if not s.get("awd") else True))
    return save_model(g, pal, s["name"], s.get("category", "car"), -1.0, wheels, s["mass"], s["value"],
                      notes=s.get("notes", ""), default_tint=s.get("default_tint"), **kw)
