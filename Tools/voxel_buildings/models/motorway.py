"""Motorway furniture: overpass, sign gantry, petrol station, billboard."""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from bld import B, distribute

STOCK = ["stock_red", "stock_blue", "stock_yellow", "stock_green", "stock_pink", "stock_orange", "stock_purple"]


def overpass_span():
    b = B("overpass_span", 66, 226, 52)
    c = b.c
    con, dk, lt = c("concrete"), c("concrete_dk"), c("concrete_lt")
    Z0, Z1 = 37, 44                 # deck slab z range (8 thick), clear height 37 below
    # piers (solid, full x depth, 10 thick in y)
    for y0 in (15, 201):
        b.box(0, y0, 0, 65, y0 + 9, Z0 - 1, con)
        b.box(0, y0 - 1, 0, 65, y0 + 10, 1, dk)                    # footing
        b.box(0, y0 - 1, Z0 - 3, 65, y0 + 10, Z0 - 1, dk)          # pier cap beam
    # approach embankments (stepped wedge, solid) from each pier down to ground at the ends
    for y in range(0, 15):
        h = int(round(Z0 * y / 15.0))
        if h > 0:
            b.box(0, y, 0, 65, y, h - 1, c("concrete_floor"))
            b.box(0, 225 - y, 0, 65, 225 - y, h - 1, c("concrete_floor"))
    # deck
    b.box(0, 0, Z0, 65, 225, Z1, con)
    b.box(0, 0, Z0, 2, 225, Z1, dk)                                # darker edge beams
    b.box(63, 0, Z0, 65, 225, Z1, dk)
    b.box(0, 0, Z0 - 1, 65, 225, Z0 - 1, dk) if False else None
    # road surface and markings
    b.box(3, 0, Z1, 62, 225, Z1, c("tarmac"))
    b.box(5, 0, Z1, 5, 225, Z1, c("white"))
    b.box(60, 0, Z1, 60, 225, Z1, c("white"))
    for y in range(4, 224, 10):
        b.box(32, y, Z1, 33, y + 5, Z1, c("white"))
    # parapets
    b.box(0, 0, Z1 + 1, 2, 225, Z1 + 6, lt)
    b.box(63, 0, Z1 + 1, 65, 225, Z1 + 6, lt)
    b.box(0, 0, Z1 + 7, 2, 225, Z1 + 7, dk)
    b.box(63, 0, Z1 + 7, 65, 225, Z1 + 7, dk)
    for y in range(0, 226, 24):                                     # posts stand slightly proud
        b.box(0, y, Z1 + 1, 2, min(225, y + 1), Z1 + 7, dk)
        b.box(63, y, Z1 + 1, 65, min(225, y + 1), Z1 + 7, dk)
    return b.save("building", 0, 2500000, notes="Solid concrete road bridge. Carriageway passes underneath along X (clear height 37). Piers at y 15-24 and 201-210.")


def gantry_sign():
    # Tall enough for a double-decker (29 voxels) to pass under the signs with room to spare: 38 voxels clear, as the bridge.
    b = B("gantry_sign", 10, 106, 62)
    c = b.c
    steel, st_lt, dk = c("steel"), c("steel_lt"), c("dark_metal")
    for y0 in (1, 99):
        b.box(0, y0 - 1, 0, 9, y0 + 6, 1, c("concrete"))          # base plate
        b.box(2, y0, 2, 7, y0 + 5, 61, steel)                      # leg (hollow)
        b.box(4, y0 + 2, 2, 5, y0 + 3, 59, 0)
    # truss: two planes (x 2..3 and 6..7)
    zb, zt = 48, 59
    for x0 in (2, 6):
        b.box(x0, 6, zb, x0 + 1, 99, zb + 1, st_lt)
        b.box(x0, 6, zt, x0 + 1, 99, zt + 1, st_lt)
        n = 0
        y = 6
        while y < 99:
            y2 = min(99, y + 11)
            for k in range(y2 - y + 1):
                z = zb + 2 + int(round((zt - zb - 2) * (k / 11.0))) if n % 2 == 0 else zt - int(round((zt - zb - 2) * (k / 11.0)))
                b.box(x0, y + k, z, x0 + 1, y + k, min(zt, z + 1), steel)
            y = y2
            n += 1
        for y in range(6, 100, 11):
            b.box(x0, y, zb, x0 + 1, y + 1, zt + 1, steel)
    for y in range(7, 99, 11):
        b.box(2, y, zb, 7, y + 1, zb + 1, steel)
        b.box(2, y, zt, 7, y + 1, zt + 1, steel)
    # signs on the front (+X) face, hung from the lower chord and truss
    f = b.face("+x", 0)
    blue, wh, glow = c("motorway_blue"), c("white"), c("sign_white")
    ws = distribute(8, 97, 28, 3)
    texts = [("M4", "BATH"), ("M25", "LONDON"), ("A406", "TOWN")]
    for i, u in enumerate(ws):
        f.box(u, 38, u + 27, 57, 0, 1, blue)
        f.box(u, 38, u + 27, 38, 0, 0, wh); f.box(u, 57, u + 27, 57, 0, 0, wh)
        f.box(u, 38, u, 57, 0, 0, wh); f.box(u + 27, 38, u + 27, 57, 0, 0, wh)
        t1, t2 = texts[i]
        f.centred_text(t1, u + 2, u + 25, 50, glow, 1, 0, 0)
        f.centred_text(t2, u + 2, u + 25, 43, glow, 1, 0, 0)
        # arrow: left, up, right
        cx = u + 14
        z = 40
        if i == 1:
            f.box(cx, z, cx, z + 1, 0, 0, glow)
        elif i == 0:
            f.box(cx - 4, z, cx + 4, z, 0, 0, glow); f.at(cx - 3, z + 1, 0, glow); f.at(cx - 3, z - 1, 0, glow) if False else None
        else:
            f.box(cx - 4, z, cx + 4, z, 0, 0, glow); f.at(cx + 3, z + 1, 0, glow)
    # sign supports: brackets joining sign tops to the lower chord
    return b.save("building", 0, 350000, notes="Overhead sign gantry with three motorway signs facing +X. Legs at y ends.")


def petrol_station():
    b = B("petrol_station", 100, 94, 40)
    c = b.c
    teal, yel = c("pump_body"), c("yellow")
    corp, corp2 = c("teal"), c("yellow")
    wh = c("render_white")
    # forecourt slab
    b.box(0, 0, 0, 99, 93, 0, c("concrete_floor"))
    # shop at the back
    sx0, sx1, sy0, sy1, sh = 0, 25, 10, 83, 18
    b.shell(sx0, sy0, sx1, sy1, 0, sh, wh, slabs=[], floorc=c("concrete_floor"), roofc=corp, skin=c("plaster"))
    b.box(sx0, sy0, sh - 3, sx1 + 1, sy1, sh - 1, corp) if False else None
    f = b.face("+x", 74)           # shop front face at x=25
    f.carve(4, 2, 68, 12, 0, 1)
    f.box(4, 2, 68, 12, 0, 1, c("glass"))
    f.box(4, 2, 68, 4, 0, 1, corp)
    for u in range(4, 70, 13):
        f.box(u, 2, u + 1, 12, 0, 1, corp)
    f.carve(31, 2, 38, 14, 0, 1)
    f.box(31, 2, 38, 14, 0, 1, c("glass")); f.box(30, 2, 30, 15, 0, 1, corp); f.box(39, 2, 39, 15, 0, 1, corp)
    f.box(30, 15, 39, 15, 0, 1, corp)
    f.box(0, 13, 72, 17, 0, 1, corp)
    f.box(4, 15, 68, 16, -1, -1, yel)
    f.centred_text("SHOP", 4, 68, 13, c("sign_white"), 1, -1, -1)
    # shop interior
    b.counter(8, 14, 11, 40, 2, c("wood_dk"), c("counter_top"), h=6)
    sk = [c(k) for k in STOCK]
    b.shelf(2, 14, 4, 76, 2, 14, c("steel_lt"), sk, axis="y")
    b.shelf(14, 50, 22, 52, 2, 10, c("steel_lt"), sk, axis="x")
    b.shelf(14, 62, 22, 64, 2, 10, c("steel_lt"), sk, axis="x")
    b.box(2, 80, 2, 8, 82, 14, c("sign_blue"))
    # canopy
    cx0, cx1, cy0, cy1 = 34, 97, 6, 87
    zc = 30
    b.box(cx0, cy0, zc, cx1, cy1, zc + 2, c("concrete_lt"))                   # slab
    b.box(cx0, cy0, zc, cx1, cy1, zc + 8, corp)                                 # fascia ring (solid then hollow)
    b.box(cx0 + 2, cy0 + 2, zc + 3, cx1 - 2, cy1 - 2, zc + 8, 0)
    b.box(cx0 + 2, cy0 + 2, zc, cx1 - 2, cy1 - 2, zc + 2, c("concrete_lt"))
    b.box(cx0, cy0, zc, cx1, cy1, zc + 1, yel, "solid")                         # yellow stripe
    b.box(cx0, cy0, zc + 8, cx1, cy1, zc + 8, c("white"), "solid")
    b.box(cx0 + 2, cy0 + 2, zc + 3, cx1 - 2, cy1 - 2, zc + 7, 0)
    b.box(cx0 + 2, cy0 + 2, zc + 3, cx1 - 2, cy1 - 2, zc + 3, c("concrete_lt"))  # roof deck
    for y in (cy0, cy1 - 1):
        pass
    # underside lighting strips
    for yy in (22, 44, 66):
        b.box(cx0 + 4, yy, zc - 1, cx1 - 4, yy + 1, zc - 1, c("sign_white"))
    # lettering on fascia
    ff = b.face("+x", 100 - 1 - cx1, cy0, cy1)
    ff.centred_text("ZIP", cy0 + 2, cy1 - 2, zc + 3, c("sign_white"), 1, -1, -1)
    # columns
    for (x, y) in ((40, 20), (40, 72), (86, 20), (86, 72)):
        b.box(x, y, 1, x + 3, y + 3, zc - 1, c("concrete"))
        b.box(x - 1, y - 1, 1, x + 4, y + 4, 3, yel)
        b.box(x, y, 6, x + 3, y + 3, 7, corp)
    # pump islands
    for y0 in (26, 58):
        b.box(46, y0, 1, 80, y0 + 7, 2, c("concrete_lt"))
        for xp in (52, 72):
            yy = y0 + 2
            b.box(xp, yy, 3, xp + 4, yy + 3, 17, c("pump_orange"))
            b.box(xp + 1, yy + 1, 5, xp + 3, yy + 2, 12, c("fuel"))
            b.box(xp + 4, yy, 12, xp + 4, yy + 3, 16, c("glass_dk")) if False else None
            b.box(xp + 4, yy + 1, 12, xp + 4, yy + 2, 15, c("glass_dk"))       # display
            b.box(xp - 1, yy, 9, xp - 1, yy, 13, c("black"))                   # hose
        for xb in (48, 78):
            b.box(xb, y0 - 1, 2, xb + 1, y0 - 1, 5, yel)                       # bollards
            b.box(xb, y0 + 8, 2, xb + 1, y0 + 8, 5, yel)
    # price pylon on the left
    b.box(95, 1, 1, 96, 2, 25, c("steel"))
    b.box(90, 0, 26, 98, 12, 39, corp) if False else None
    b.box(92, 0, 26, 99, 13, 39, corp)
    b.box(94, 1, 28, 99, 12, 37, c("white")) if False else None
    pf = b.face("+x", 0)
    pf.box(1, 27, 12, 38, 0, 1, corp)
    pf.box(2, 28, 11, 29, 0, 0, yel)
    pf.centred_text("ZIP", 2, 11, 31, c("sign_white"), 1, 0, 0) if False else None
    pf.box(2, 30, 11, 37, 0, 0, c("black"))
    pf.centred_text("ZIP", 2, 11, 32, c("sign_yellow"), 1, 0, 0)
    pf.centred_text("139", 2, 11, 38 - 6 + 1, c("sign_white"), 1, 0, 0) if False else None
    return b.save("building", 0, 1200000, notes="Petrol station: canopy at z30 on four columns, 2 pump islands with enclosed fuel, shop at the back, price pylon. Front +X.")


def billboard_big():
    b = B("billboard_big", 8, 60, 66)
    c = b.c
    steel, iron = c("steel"), c("iron")
    f = b.face("+x", 0)
    b.box(0, 0, 0, 7, 59, 0, c("concrete"))                    # foundation strip
    # posts
    for y0 in (12, 43):
        b.box(2, y0, 0, 5, y0 + 4, 45, steel)
        b.box(1, y0 - 1, 0, 6, y0 + 5, 1, c("concrete"))
    # board: frame + back + painted front
    f.box(3, 30, 56, 59, 0, 2, iron)
    f.box(5, 32, 54, 57, 0, 0, c("orange"))
    # advert: target discs, diagonal stripes, zigzag
    f.disc(19, 45, 11, 0, 0, c("white"))
    f.disc(19, 45, 8.5, 0, 0, c("blue"))
    f.disc(19, 45, 6, 0, 0, c("yellow"))
    f.disc(19, 45, 3, 0, 0, c("red"))
    for u in range(5, 55):
        for z in range(32, 58):
            k = (u + z) % 12
            if u > 34 and k < 3:
                f.at(u, z, 0, c("yellow"))
            elif u > 34 and 5 < k < 8:
                f.at(u, z, 0, c("blue"))
    f.box(34, 32, 36, 57, 0, 0, c("navy"))
    f.box(5, 32, 54, 34, 0, 0, c("red"))                      # lower bar
    for i in range(0, 48, 6):
        f.box(6 + i, 33, 9 + i, 33, 0, 0, c("yellow")); f.box(9 + i, 34, 11 + i, 34, 0, 0, c("yellow"))
    f.box(5, 56, 54, 57, 0, 0, c("white"), "solid")
    # lamps on arms
    for u in (14, 30, 45):
        b.box(5, u, 60, 6, u, 62, steel)
        b.box(2, u - 2, 63, 7, u + 2, 65, steel) if False else None
        b.box(2, u - 2, 63, 6, u + 2, 64, steel)
        b.box(6, u - 2, 63, 7, u + 2, 65, c("sign_white"))
    return b.save("building", 0, 180000, notes="Roadside billboard on two steel posts; board 54x30 starts at z30. Abstract advert on +X.")


def build():
    out = []
    for fn in (overpass_span, gantry_sign, petrol_station, billboard_big):
        r = fn()
        print("built", r["name"], r["size"], r["voxels"])
        out.append(r)
    return out
