"""General street props."""
import math

from .common import M, finish, run


def lamp_post():
    m = M(4, 10, 54)
    m.box(0, 0, 0, 3, 3, 4, "dsteel")
    m.box(1, 1, 5, 2, 2, 47, "steel")
    m.box(0, 0, 5, 3, 3, 5, "dsteel")
    m.box(1, 1, 48, 2, 3, 49, "steel")
    m.box(1, 2, 50, 2, 5, 51, "steel")
    m.box(1, 3, 52, 2, 9, 53, "steel")
    m.box(0, 6, 50, 3, 9, 51, "lsteel")
    m.box(1, 7, 49, 2, 8, 49, "lwhite")
    return finish(m, "lamp_post", "prop", 150, 1800, "8 m street lamp, arm and head toward +Y")


def traffic_light():
    m = M(6, 6, 25)
    m.box(0, 1, 0, 3, 4, 1, "dsteel")
    m.box(1, 2, 2, 2, 3, 24, "steel")
    m.box(3, 1, 13, 4, 4, 23, "black")
    m.box(5, 1, 13, 5, 4, 23, "white")
    m.box(5, 2, 14, 5, 3, 22, "black")
    m.box(5, 2, 15, 5, 3, 16, "lred")
    m.box(5, 2, 18, 5, 3, 19, "amber")
    m.box(5, 2, 21, 5, 3, 22, "lgreen")
    m.box(3, 1, 24, 4, 4, 24, "black")
    return finish(m, "traffic_light", "prop", 60, 1200, "UK style signal head facing +X")


def belisha_beacon():
    m = M(4, 4, 18)
    m.box(0, 0, 0, 3, 3, 0, "dsteel")
    for z in range(1, 14):
        m.box(1, 1, z, 2, 2, z, "iron" if ((z - 1) // 2) % 2 == 0 else "white")
    m.sph(2, 2, 15.2, 2.2, "amber")
    return finish(m, "belisha_beacon", "prop", 25, 250, "Striped pole with amber globe")


def bus_shelter():
    m = M(8, 28, 18)
    m.box(0, 0, 0, 7, 27, 0, "dconc")
    m.box(0, 1, 2, 0, 26, 14, "glass")
    m.box(1, 0, 2, 6, 0, 14, "glass")
    m.box(1, 27, 2, 6, 27, 14, "glass")
    for (x, y) in ((0, 0), (0, 27), (7, 0), (7, 27), (0, 9), (0, 18)):
        m.box(x, y, 1, x, y, 15, "dsteel")
    m.box(0, 0, 16, 7, 27, 17, "red")
    m.box(0, 0, 15, 7, 0, 15, "dsteel")
    m.box(0, 27, 15, 7, 27, 15, "dsteel")
    # bench against the back glass
    m.box(1, 3, 4, 3, 18, 4, "wood")
    m.box(1, 3, 5, 1, 18, 7, "wood")
    for y in (3, 18):
        m.box(1, y, 1, 1, y, 3, "iron")
        m.box(3, y, 1, 3, y, 3, "iron")
    # timetable
    m.box(1, 21, 6, 1, 25, 12, "white")
    m.box(1, 21, 11, 1, 25, 12, "blue")
    m.box(1, 22, 8, 1, 24, 8, "black")
    m.box(1, 22, 6, 1, 24, 6, "black")
    return finish(m, "bus_shelter", "prop", 400, 3500, "4 m shelter, open to +X")


def bus_stop_sign():
    m = M(3, 8, 18)
    m.box(0, 0, 0, 2, 2, 0, "dconc")
    m.box(1, 1, 1, 1, 1, 16, "steel")
    m.box(1, 1, 11, 1, 6, 16, "red")
    m.box(1, 2, 13, 1, 5, 14, "white")
    return finish(m, "bus_stop_sign", "prop", 20, 350, "Flag sign, face toward +X")


def phone_box():
    m = M(7, 7, 17)
    m.box(0, 0, 0, 6, 6, 13, "red")
    m.box(1, 1, 1, 5, 5, 12, 0)
    for z0 in (4, 7, 10):
        for a in (1, 4):
            m.box(0, a, z0, 0, a + 1, z0 + 1, "glass")
            m.box(6, a, z0, 6, a + 1, z0 + 1, "glass")
            m.box(a, 0, z0, a + 1, 0, z0 + 1, "glass")
            m.box(a, 6, z0, a + 1, 6, z0 + 1, "glass")
    for (x0, y0, x1, y1) in ((0, 0, 0, 6), (6, 0, 6, 6), (0, 0, 6, 0), (0, 6, 6, 6)):
        m.box(x0, y0, 12, x1, y1, 12, "cream")
    m.box(0, 0, 14, 6, 6, 14, "red")
    m.box(1, 1, 15, 5, 5, 15, "red")
    m.box(2, 2, 16, 4, 4, 16, "red")
    m.set(6, 5, 6, "amber")
    return finish(m, "phone_box", "prop", 700, 6000, "Classic red kiosk, door on +X")


def post_box():
    m = M(6, 6, 11)
    m.cyl("z", 3, 3, 3.0, 0, 1, "dred")
    m.cyl("z", 3, 3, 2.95, 2, 8, "red")
    m.cyl("z", 3, 3, 2.4, 9, 9, "red")
    m.cyl("z", 3, 3, 1.5, 10, 10, "red")
    m.box(4, 1, 6, 5, 4, 6, "black")
    m.box(5, 2, 4, 5, 3, 4, "yellow")
    m.cyl("z", 3, 3, 3.0, 8, 8, "dred", mode="solid")
    return finish(m, "post_box", "prop", 400, 1500, "Red pillar box, slot on +X")


def litter_bin():
    m = M(4, 4, 8)
    m.cyl("z", 2, 2, 2.1, 0, 0, "iron")
    m.cyl("z", 2, 2, 2.1, 1, 6, "dgreen")
    m.cyl("z", 2, 2, 2.1, 7, 7, "iron")
    m.box(3, 1, 4, 3, 2, 5, "black")
    m.box(3, 1, 2, 3, 2, 2, "yellow")
    return finish(m, "litter_bin", "prop", 15, 80, "Street litter bin, opening on +X")


def wheelie_bin():
    m = M(6, 4, 8)
    m.box(0, 0, 1, 4, 3, 5, "tint")
    m.box(1, 0, 6, 5, 3, 6, "tint2")
    m.box(0, 0, 6, 0, 3, 6, "black")
    m.box(0, 0, 0, 0, 0, 0, "rubber")
    m.box(0, 3, 0, 0, 3, 0, "rubber")
    m.box(4, 0, 0, 4, 0, 0, "tint3")
    m.box(4, 3, 0, 4, 3, 0, "tint3")
    m.box(4, 1, 3, 4, 2, 4, "tint2")
    m.box(0, 0, 7, 0, 3, 7, "black")
    return finish(m, "wheelie_bin", "prop", 15, 40, "Wheelie bin, tint = body colour", default_tint=(40, 130, 60))


def bench():
    m = M(4, 12, 8)
    for y in (0, 11):
        m.box(0, y, 0, 0, y, 7, "iron")
        m.box(3, y, 0, 3, y, 4, "iron")
        m.box(0, y, 3, 3, y, 3, "iron")
        m.box(1, y, 4, 3, y, 4, "iron")
    m.box(1, 1, 3, 3, 10, 3, "wood")
    m.box(2, 1, 3, 2, 10, 3, "lwood")
    m.box(0, 1, 4, 0, 10, 5, "wood")
    m.box(0, 1, 7, 0, 10, 7, "wood")
    return finish(m, "bench", "prop", 40, 250, "Wooden slat bench, back at -X, seat faces +X")


def bollard():
    m = M(3, 3, 7)
    m.box(0, 0, 0, 2, 2, 6, "iron")
    m.box(0, 0, 4, 2, 2, 5, "white")
    return finish(m, "bollard", "prop", 40, 120, "Black bollard with white band")

def planter_tree():
    m = M(12, 12, 31)
    m.box(2, 2, 0, 9, 9, 2, "stone")
    m.box(3, 3, 2, 8, 8, 2, "soil")
    m.box(5, 5, 3, 6, 6, 15, "dwood")
    m.sell(6, 6, 22.5, 6, 6, 7.6, "foliage", n=2.6)
    m.sph(4, 8, 25.5, 2.3, "lfol", mode="solid")
    m.sph(8.5, 5, 27.5, 2.2, "lfol", mode="solid")
    m.sph(4, 4, 19, 2, "dfol", mode="solid")
    return finish(m, "planter_tree", "prop", 600, 700, "Square planter with small round tree")


def street_tree():
    m = M(15, 15, 47)
    m.box(5, 5, 0, 9, 9, 1, "dwood")
    m.box(6, 6, 2, 8, 8, 24, "dwood")
    m.sell(7.5, 7.5, 33, 7.4, 7.4, 9.6, "dfol", n=3.2)
    m.sell(7.5, 7.5, 41, 5, 5, 5.6, "foliage", n=3.2)
    m.sph(4, 10.5, 36, 2.6, "lfol", mode="solid")
    m.sph(11, 4.5, 40, 2.4, "lfol", mode="solid")
    m.sph(10.5, 10.5, 30, 2.4, "foliage", mode="solid")
    return finish(m, "street_tree", "prop", 800, 900, "Street tree with blocky canopy")


def _pole_base(m, x, y, h):
    m.box(x - 1, y - 1, 0, x + 1, y + 1, 0, "dconc")
    m.box(x, y, 1, x, y, h, "steel")


def road_sign_giveway():
    m = M(3, 9, 18)
    _pole_base(m, 1, 4, 14)
    widths = [9, 7, 7, 5, 5, 3, 3, 1]
    for r, w in enumerate(widths):
        z = 16 - r
        y0 = 4 - (w - 1) // 2
        for k in range(w):
            edge = (k == 0 or k == w - 1 or r == 0 or r == 7 or r == 6)
            m.set(2, y0 + k, z, "red" if edge else "white")
    return finish(m, "road_sign_giveway", "prop", 20, 250, "Inverted triangle on pole, face +X")


def road_sign_roundabout():
    m = M(3, 11, 19)
    _pole_base(m, 1, 5, 12)
    for y in range(11):
        for z in range(7, 18):
            dy, dz = y + 0.5 - 5.5, z + 0.5 - 12.5
            r = math.hypot(dy, dz)
            if r > 5.5:
                continue
            col = "blue"
            if r >= 4.7:
                col = "white"
            else:
                f = ((math.atan2(dz, dy) % (2 * math.pi)) * 3 / (2 * math.pi)) % 1.0
                if 2.0 <= r <= 3.5 and f < 0.6:
                    col = "white"
            m.set(2, y, z, col)
    return finish(m, "road_sign_roundabout", "prop", 20, 250, "Blue roundabout sign with three arrows")


_D3 = ["XXX", "..X", "XXX", "..X", "XXX"]
_D0 = ["XXX", "X.X", "X.X", "X.X", "XXX"]


def road_sign_speed():
    m = M(3, 11, 19)
    _pole_base(m, 1, 5, 12)
    for y in range(11):
        for z in range(7, 18):
            dy, dz = y + 0.5 - 5.5, z + 0.5 - 12.5
            r = math.hypot(dy, dz)
            if r > 5.5:
                continue
            m.set(2, y, z, "red" if r >= 4.4 else "white")
    for k, rows in enumerate((_D3, _D0)):
        for i, row in enumerate(rows):
            for j, ch in enumerate(row):
                if ch == "X":
                    m.set(2, 2 + k * 4 + j, 15 - i, "black")
    return finish(m, "road_sign_speed", "prop", 20, 250, "Red ring speed limit sign, 30")


def cone():
    m = M(6, 6, 6)
    m.box(0, 0, 0, 5, 5, 0, "black")
    m.box(1, 1, 1, 4, 4, 1, "orange")
    m.box(1, 1, 2, 4, 4, 2, "white")
    m.box(2, 2, 3, 3, 3, 3, "white")
    m.box(2, 2, 4, 3, 3, 5, "orange")
    return finish(m, "cone", "prop", 3, 15, "Traffic cone")

def barrier_roadworks():
    m = M(5, 13, 7)
    for y0 in (0, 11):
        m.box(0, y0, 0, 4, y0 + 1, 0, "white")
    for y in (0, 12):
        m.box(2, y, 1, 2, y, 6, "white")
    for y in range(13):
        c = "red" if (y // 2) % 2 == 0 else "white"
        m.box(2, y, 2, 2, y, 3, c)
        m.box(2, y, 5, 2, y, 6, c)
    return finish(m, "barrier_roadworks", "prop", 8, 40, "2 m plastic barrier")


def skip():
    m = M(16, 10, 9)
    for z in range(8):
        ix = 1 if z < 3 else 0
        iy = 2 if z < 2 else (1 if z < 5 else 0)
        m.box(ix, iy, z, 15 - ix, 9 - iy, z, "yellow")
        if z >= 2:
            m.box(ix + 1, iy + 1, z, 14 - ix, 8 - iy, z, 0)
    m.box(1, 2, 0, 14, 7, 1, "yellow")
    m.box(2, 3, 2, 13, 6, 4, "rubble")
    m.box(2, 3, 5, 13, 6, 5, "rubble")
    m.box(2, 3, 5, 7, 6, 5, "rubble2")
    m.box(9, 3, 5, 13, 5, 5, "rubble3")
    m.box(4, 3, 6, 11, 6, 6, "rubble")
    m.box(4, 3, 6, 6, 6, 6, "rubble2")
    m.box(6, 4, 7, 9, 5, 7, "rubble3")
    m.box(2, 3, 2, 3, 6, 4, "rubble2")
    for (x, y) in ((0, 4), (15, 5)):
        m.box(x, y, 8, x, y, 8, "dsteel")
    m.box(0, 4, 5, 0, 5, 6, "red")
    m.box(15, 4, 5, 15, 5, 6, "red")
    return finish(m, "skip", "prop", 900, 400, "Yellow skip with rubble")


def market_stall():
    m = M(13, 22, 17)
    ztop = lambda x: 16 if x <= 2 else 15 if x <= 5 else 14 if x <= 8 else 13
    for x in range(13):
        for y in range(22):
            c = "red" if (y // 2) % 2 == 0 else "white"
            zt = ztop(x)
            m.box(x, y, zt - 1, x, y, zt, c)
    for y in range(22):
        c = "red" if (y // 2) % 2 == 0 else "white"
        m.box(12, y, 11, 12, y, 11, c)
    for y in (0, 21):
        m.box(0, y, 0, 0, y, 14, "dwood")
        m.box(11, y, 0, 11, y, 11, "dwood")
    m.box(1, 0, 5, 9, 21, 5, "wood")
    for y in (3, 18):
        for x in (2, 9):
            m.box(x, y, 0, x, y, 4, "dwood")
    for i, fr in enumerate(("fr_red", "fr_orange", "fr_green")):
        y0 = 2 + i * 6
        m.box(3, y0, 6, 7, y0 + 5, 7, "lwood")
        m.box(4, y0 + 1, 7, 6, y0 + 4, 8, fr)
    return finish(m, "market_stall", "prop", 150, 800, "Striped canopy fruit stall, front +X")


def newspaper_stand():
    m = M(4, 6, 9)
    m.box(0, 0, 0, 3, 5, 5, "red")
    m.box(3, 1, 2, 3, 4, 4, "cream")
    m.box(3, 1, 3, 3, 4, 3, "black")
    m.box(3, 1, 4, 3, 2, 4, "dblue")
    m.box(0, 0, 6, 3, 5, 8, "yellow")
    m.box(3, 1, 7, 3, 4, 7, "iron")
    return finish(m, "newspaper_stand", "prop", 40, 250, "Newspaper vending box")


def bike_rack():
    m = M(14, 11, 8)
    frames = ("red", "blue", "yellow")
    for i, ycol in enumerate((1, 5, 9)):
        fc = frames[i]
        for cx in (2.5, 10.5):
            for x in range(int(cx - 2.5), int(cx + 2.5)):
                for z in range(5):
                    r = math.hypot(x + 0.5 - cx, z + 0.5 - 2.5)
                    if 1.3 <= r <= 2.6:
                        m.set(x, ycol, z, "rubber")
        for cxx in (2, 10):
            m.box(cxx, ycol, 1, cxx, ycol, 3, "steel")
        for a, b in (((2, 2), (6, 2)), ((6, 2), (5, 6)), ((5, 6), (9, 6)), ((6, 2), (9, 5)),
                     ((2, 2), (5, 6)), ((9, 6), (10, 2))):
            m.line((a[0], ycol, a[1]), (b[0], ycol, b[1]), fc)
        m.box(4, ycol, 7, 5, ycol, 7, "black")
        m.box(9, ycol, 7, 10, ycol, 7, "black")
        m.set(9, ycol, 6, "black")
    m.box(13, 0, 2, 13, 10, 3, "steel")
    for y in (0, 5, 10):
        m.box(13, y, 0, 13, y, 1, "dsteel")
    return finish(m, "bike_rack", "prop", 90, 700, "Rack with three parked bikes")


def cafe_table_set():
    m = M(15, 15, 19)
    cx = cy = 7.5
    m.cyl("z", cx, cy, 2.6, 0, 0, "dsteel")
    m.box(7, 7, 1, 7, 7, 17, "dsteel")
    m.cyl("z", cx, cy, 3.3, 5, 5, "cream")
    for side in (1, -1):
        if side == 1:
            y_seat0, y_seat1, y_back, y_leg0, y_leg1 = 10, 12, 13, 10, 12
        else:
            y_seat0, y_seat1, y_back, y_leg0, y_leg1 = 2, 4, 1, 2, 4
        m.box(6, y_seat0, 3, 8, y_seat1, 3, "wood")
        m.box(6, y_back, 3, 8, y_back, 7, "wood")
        for x in (6, 8):
            for y in (y_leg0, y_leg1):
                m.box(x, y, 0, x, y, 2, "dsteel")
    for z, r in ((14, 7.4), (15, 6.4), (16, 4.8), (17, 3.0), (18, 1.4)):
        for x in range(15):
            for y in range(15):
                dx, dy = x + 0.5 - cx, y + 0.5 - cy
                if math.hypot(dx, dy) <= r:
                    sec = int((math.atan2(dy, dx) % (2 * math.pi)) / (2 * math.pi) * 8)
                    m.set(x, y, z, "tint" if sec % 2 == 0 else "white")
    return finish(m, "cafe_table_set", "prop", 25, 200, "Round table, two chairs, tinted parasol",
                  default_tint=(230, 40, 60))


def street_cabinet():
    m = M(3, 8, 9)
    m.box(0, 0, 0, 2, 7, 0, "dsteel")
    m.box(0, 0, 1, 2, 7, 8, "green")
    m.box(0, 0, 8, 2, 7, 8, "dgreen")
    m.box(2, 3, 2, 2, 4, 7, "dgreen")
    m.box(2, 1, 5, 2, 2, 6, "yellow")
    m.box(2, 5, 5, 2, 6, 6, "white")
    m.set(2, 2, 3, "lsteel")
    m.set(2, 5, 3, "lsteel")
    return finish(m, "street_cabinet", "prop", 120, 800, "Green utility cabinet")

def parking_meter():
    m = M(4, 4, 12)
    m.box(1, 1, 0, 2, 2, 6, "dsteel")
    m.box(0, 0, 7, 3, 3, 10, "dblue")
    m.box(3, 1, 9, 3, 2, 10, "glass")
    m.box(3, 1, 8, 3, 2, 8, "steel")
    m.set(3, 1, 7, "lgreen")
    m.set(3, 2, 7, "lred")
    m.box(0, 0, 11, 3, 3, 11, "iron")
    return finish(m, "parking_meter", "prop", 45, 1200, "Pay and display meter")


def scaffold_tower():
    m = M(13, 13, 40)
    for (x, y) in ((0, 0), (12, 0), (0, 12), (12, 12)):
        m.set(x, y, 0, "rubber")
        m.box(x, y, 1, x, y, 39, "steel")
    for z in (7, 14, 21, 28, 35, 37, 39):
        m.box(0, 0, z, 12, 0, z, "lsteel")
        m.box(0, 12, z, 12, 12, z, "lsteel")
        m.box(0, 0, z, 0, 12, z, "lsteel")
        m.box(12, 0, z, 12, 12, z, "lsteel")
    for z in (21, 35):
        m.box(1, 1, z, 11, 11, z, "wood")
        for k in (3, 6, 9):
            m.box(k, 1, z, k, 11, z, "lwood")
    m.box(5, 5, 21, 7, 7, 21, 0)
    m.box(0, 0, 36, 12, 12, 36, "wood")
    m.box(1, 1, 36, 11, 11, 36, 0)
    m.line((0, 0, 7), (12, 0, 21), "dsteel")
    m.line((12, 12, 7), (0, 12, 21), "dsteel")
    m.line((0, 12, 7), (0, 0, 21), "dsteel")
    m.line((12, 0, 7), (12, 12, 21), "dsteel")
    m.line((0, 0, 21), (12, 0, 35), "dsteel")
    m.line((12, 12, 21), (0, 12, 35), "dsteel")
    return finish(m, "scaffold_tower", "prop", 350, 1500, "Mobile scaffold tower 2x2x6 m")


def _crate(m, x0, y0, z0, s=4, h=4):
    m.box(x0, y0, z0, x0 + s - 1, y0 + s - 1, z0 + h - 1, "lwood")
    for x in (x0, x0 + s - 1):
        for y in (y0, y0 + s - 1):
            m.box(x, y, z0, x, y, z0 + h - 1, "dwood")


def crate_stack():
    m = M(8, 8, 10)
    for y in (0, 3, 7):
        m.box(0, y, 0, 7, y if y != 3 else 4, 0, "dwood")
    for x0 in (0, 3, 6):
        m.box(x0, 0, 1, x0 + 1, 7, 1, "wood")
    _crate(m, 0, 0, 2)
    _crate(m, 4, 0, 2)
    _crate(m, 0, 4, 2)
    _crate(m, 2, 0, 6)
    _crate(m, 0, 4, 6, s=3, h=3)
    return finish(m, "crate_stack", "prop", 200, 150, "Wooden crates on a pallet")


def gas_bottles():
    m = M(9, 9, 12)
    m.box(0, 0, 0, 8, 8, 0, "dsteel")
    for (cx, cy) in ((2, 2), (6, 2), (2, 6), (6, 6)):
        m.box(cx - 1, cy - 1, 1, cx + 1, cy + 1, 8, "orange")
        for (dx, dy) in ((-1, -1), (1, -1), (-1, 1), (1, 1)):
            m.box(cx + dx, cy + dy, 1, cx + dx, cy + dy, 8, 0)
        m.box(cx - 1, cy, 6, cx + 1, cy, 6, "white", mode="solid")
        m.box(cx, cy - 1, 6, cx, cy + 1, 6, "white", mode="solid")
        m.box(cx, cy, 2, cx, cy, 7, "fuel")
        m.box(cx, cy, 9, cx, cy, 10, "steel")
    for (x, y) in ((0, 0), (8, 0), (0, 8), (8, 8)):
        m.box(x, y, 1, x, y, 11, "dsteel")
    for z in (5, 11):
        m.box(0, 0, z, 8, 0, z, "steel")
        m.box(0, 8, z, 8, 8, z, "steel")
        m.box(0, 0, z, 0, 8, z, "steel")
        m.box(8, 0, z, 8, 8, z, "steel")
    m.box(4, 0, 5, 4, 8, 5, "steel")
    m.box(0, 4, 5, 8, 4, 5, "steel")
    return finish(m, "gas_bottles", "prop", 160, 400, "Cage with four gas bottles, fuel sealed inside")

def fuel_pump():
    m = M(4, 8, 12)
    m.box(0, 0, 0, 3, 7, 0, "dconc")
    m.box(0, 1, 1, 3, 5, 8, "red")
    m.box(1, 2, 2, 2, 4, 7, "fuel")
    m.box(3, 1, 5, 3, 5, 5, "white")
    m.box(3, 2, 6, 3, 4, 7, "glass")
    m.box(3, 2, 7, 3, 2, 7, "lgreen")
    m.box(0, 1, 9, 3, 5, 10, "white")
    m.box(1, 2, 11, 2, 4, 11, "amber")
    m.box(1, 6, 5, 2, 6, 6, "steel")
    m.box(1, 6, 2, 1, 6, 4, "black")
    m.box(2, 7, 4, 2, 7, 6, "black")
    m.box(2, 6, 7, 2, 6, 7, "black")
    return finish(m, "fuel_pump", "prop", 300, 5000, "Single petrol pump, fuel sealed in body")


def advert_board():
    H = 9
    m = M(6, 5, H)
    for z in range(H):
        fa = 5 - (z * 3) // (H - 1)
        fb = 5 - ((z + 1) * 3) // (H - 1) if z < H - 1 else fa
        for x in {fa, fb}:
            for y in range(5):
                edge = y in (0, 4) or z in (0, H - 1)
                m.set(x, y, z, "wood" if edge else "dgreen")
        ba = (z * 2) // (H - 1)
        bb = ((z + 1) * 2) // (H - 1) if z < H - 1 else ba
        for x in {ba, bb}:
            for y in (0, 4):
                m.set(x, y, z, "wood")
    for (z, ys, c) in ((6, (1, 2, 3), "white"), (4, (1, 2), "white"), (3, (2, 3), "pink")):
        for x in range(6):
            for y in ys:
                if m.g.get(x, y, z) == m.c("dgreen"):
                    m.set(x, y, z, c)
    return finish(m, "advert_board", "prop", 8, 40, "Pavement A-frame chalkboard, board faces +X")

def build():
    fns = [lamp_post, traffic_light, belisha_beacon, bus_shelter, bus_stop_sign, phone_box, post_box,
           litter_bin, wheelie_bin, bench, bollard, planter_tree, street_tree, road_sign_giveway,
           road_sign_roundabout, road_sign_speed, cone, barrier_roadworks, skip, market_stall,
           newspaper_stand, bike_rack, cafe_table_set, street_cabinet, parking_meter, scaffold_tower,
           crate_stack, gas_bottles, fuel_pump, advert_board]
    return run(fns)
