"""Cars: player_coupe, hatchback, saloon, estate, suv, pickup, black_cab."""
from .carbuilder import build_car, finish


def build_one(spec, extras=None):
    g, pal, P, c = build_car(spec, extras)
    return finish(g, pal, spec)


# ------------------------------------------------------------------ coupe
def coupe_extras(g, c):
    P, top, L, W = c.P, c.top, c.s["L"], c.s["W"]
    stripe = c.pal.paint("stripe", 0.55)
    for x in range(L):
        for y in (W // 2 - 1, W // 2):
            if g.get(x, y, top[x]) == P["body"]:
                g.set(x, y, top[x], stripe)
    for y in (1, W - 2):
        g.box(1, y, 6, 1, y, 6, stripe)
    g.box(0, 1, 7, 2, W - 2, 7, stripe)
    # side intake notch
    for sx in (0, W - 1):
        g.set(13, sx, 3, P["bumper"], "solid")
        g.set(14, sx, 3, P["bumper"], "solid")


COUPE = dict(name="player_coupe", L=29, W=12, H=8, belt=4, floor=4,
             prof=[(0, 5), (1, 5), (6, 7), (14, 7), (21, 4), (24, 4), (28, 3)],
             cav=(1, 19), windows=[(12, 19), (6, 10)], seams=[11], wheel_x=[6.0, 23.0],
             seats=[(10, "split"), (5, "bench")], mirror_x=18, fuel=(5, 6, 5, 6, 2),
             head_z=2, head_h=1, tail=(3, 4), exhaust=[3], dual_exhaust=True, mass=1250, value=38000,
             notes="Low sporty coupe, bonnet stripe uses the second paint shade (index 'stripe').")

HATCH = dict(name="hatchback", L=27, W=12, H=10, belt=5, floor=4,
             prof=[(0, 6), (1, 7), (4, 9), (15, 9), (21, 5), (24, 5), (26, 4)],
             cav=(1, 20), windows=[(13, 20), (6, 11), (2, 4)], seams=[12, 5], rw_min=1,
             wheel_x=[6.0, 21.0], seats=[(11, "split"), (6, "bench")], mirror_x=19,
             fuel=(7, 8, 5, 6, 2), mass=1150, value=12000)

SALOON = dict(name="saloon", L=31, W=12, H=9, belt=5, floor=4,
              prof=[(0, 5), (7, 5), (12, 8), (20, 8), (26, 5), (29, 5), (30, 4)],
              cav=(8, 25), windows=[(15, 24), (9, 13)], seams=[14, 9, 24],
              wheel_x=[6.0, 25.0], seats=[(15, "split"), (10, "bench")], mirror_x=23,
              fuel=(11, 12, 5, 6, 2), mass=1450, value=26000)


def rails(g, c):
    top, L, W = c.top, c.s["L"], c.s["W"]
    z = max(top) + 1
    for y in (2, W - 3):
        for x in range(c.s["rail"][0], c.s["rail"][1] + 1):
            g.set(x, y, z, c.P["chrome"])


ESTATE = dict(name="estate", L=32, W=12, H=11, belt=5, floor=4, rear="vertical",
              prof=[(0, 9), (18, 9), (24, 5), (28, 5), (31, 4)],
              cav=(1, 23), windows=[(15, 23), (9, 13), (2, 7)], seams=[14, 8],
              wheel_x=[6.0, 26.0], seats=[(14, "split"), (9, "bench")], mirror_x=22,
              rear_glass=(6, 8), tail=(3, 6), tail_w=2, rail=(2, 16),
              fuel=(10, 11, 5, 6, 2), mass=1500, value=24000)

SUV = dict(name="suv", L=31, W=13, H=12, belt=6, floor=5, rear="vertical", wheel="wheel_van",
           prof=[(0, 10), (18, 10), (23, 6), (26, 6), (30, 5)],
           cav=(1, 22), windows=[(15, 22), (9, 13), (2, 7)], seams=[14, 8, 22],
           wheel_x=[6.5, 24.5], seats=[(14, "split"), (9, "bench")], mirror_x=21,
           rear_glass=(7, 9), tail=(4, 7), tail_w=2, rear_bumper=(1, 3), front_bumper=(1, 2),
           rail=(2, 16), grille_chrome=True, awd=True,
           fuel=(10, 11, 5, 6, 3), mass=2100, value=42000)


def suv_extras(g, c):
    rails(g, c)


def estate_extras(g, c):
    rails(g, c)


def pickup_extras(g, c):
    P, W = c.P, c.s["W"]
    box1 = c.pal.add("crate_a", (196, 140, 76), "cargo")
    box2 = c.pal.add("crate_b", (50, 110, 205), "cargo")
    g.box(2, 2, 5, 5, 6, 7, box1)
    g.box(2, 7, 5, 4, W - 3, 6, box2)
    g.box(6, 3, 5, 8, 5, 6, box2)
    # roll bar / rear window frame
    for y in range(3, W - 3):
        for z in range(8, 11):
            g.set(14, y, z, P["glass"], "solid")
    # tailgate seam
    for y in range(1, W - 1):
        g.set(0, y, 4, P["seam"], "solid")


PICKUP = dict(name="pickup", L=35, W=13, H=12, belt=7, floor=5, wheel="wheel_van",
              prof=[(0, 7), (13, 7), (14, 11), (22, 11), (27, 7), (34, 6)],
              cav=(15, 26), windows=[(21, 26), (16, 19)], seams=[20, 14], rw=False, rear="vertical",
              wheel_x=[6.5, 27.5], seats=[(19, "split"), (15, "bench")], mirror_x=25,
              bed=(1, 13, 5), tail=(4, 5), tail_w=2, rear_bumper=(1, 3), front_bumper=(1, 3),
              head_z=4, grille_chrome=True, awd=True,
              fuel=(16, 17, 5, 6, 3), mass=2000, value=34000)


def cab_extras(g, c):
    P, W = c.P, c.s["W"]
    sign = c.pal.add("taxi_sign", (255, 190, 60), "light_sign")
    g.box(14, 3, 11, 16, W - 4, 11, sign)
    # chrome grille bars
    for y in range(4, W - 4):
        g.set(30, y, 3, P["chrome"], "solid")


CAB = dict(name="black_cab", category="taxi", L=31, W=12, H=12, belt=5, floor=4, rear="vertical", rw=False,
           prof=[(0, 8), (1, 10), (21, 10), (25, 5), (28, 5), (30, 4)],
           cav=(1, 24), windows=[(18, 23), (9, 15), (3, 7)], seams=[17, 8],
           wheel_x=[6.0, 25.0], seats=[(18, "split"), (9, "bench")], mirror_x=22,
           rear_glass=(7, 8), tail=(3, 4), fuel=(10, 11, 5, 6, 2), mass=1850, value=55000,
           default_tint=(26, 26, 30),
           notes="Traditional London-style taxi. Default livery black via default_tint.")


def build():
    out = []
    out.append(build_one(COUPE, coupe_extras))
    out.append(build_one(HATCH))
    out.append(build_one(SALOON))
    out.append(build_one(ESTATE, estate_extras))
    out.append(build_one(SUV, suv_extras))
    out.append(build_one(PICKUP, pickup_extras))
    out.append(build_one(CAB, cab_extras))
    return out
