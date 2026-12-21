"""Seaside part 1: beach hut, arcade, chip shop, hotel, ice cream kiosk."""
import sys, os, math
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from bld import B, distribute
from models.common import shopfront, terrace

STOCK = ["stock_red", "stock_blue", "stock_yellow", "stock_green", "stock_pink", "stock_orange", "stock_purple"]


def stock(b, keys=STOCK):
    return [b.c(k) for k in keys]


def beach_hut():
    b = B("beach_hut", 20, 16, 20)
    c = b.c
    wall = b.tint("hut_wall", 1.0)
    door = b.tint("hut_door", 0.72)
    wh = c("white")
    b.shell(0, 0, 19, 15, 0, 10, wall, slabs=[], floorc=c("wood_lt"), roofc=None, skin=None)
    b.box(0, 0, 10, 19, 15, 10, wall)
    b.box(2, 2, 10, 17, 13, 10, 0)
    # vertical stripes on walls and front gable
    g = b.g
    for z in range(2, 11):
        for x in range(0, 20):
            for y in range(0, 16):
                if g.a[x, y, z] == wall:
                    u = y if (x >= 18 or x <= 1) else x
                    if (u // 2) % 2 == 1:
                        g.a[x, y, z] = wh
    b.gable_ends(0, 0, 19, 15, 11, wall, rise=1, run=1, ridge="x")
    for z in range(11, 19):
        for x in (0, 1, 18, 19):
            for y in range(0, 16):
                if g.a[x, y, z] == wall and (y // 2) % 2 == 1:
                    g.a[x, y, z] = wh
    b.gable(0, 0, 19, 15, 11, c("cream"), rise=1, run=1, ridge="x")
    b.box(0, 7, 18, 19, 8, 19, c("sky"))                                  # ridge board
    # double doors on the front (+X), frame, porthole window
    f = b.face("+x", 0)
    f.carve(3, 2, 12, 10, 0, 1)
    f.box(3, 2, 12, 10, 0, 1, wh)
    f.box(4, 2, 7, 9, 0, 1, door)
    f.box(8, 2, 11, 9, 0, 1, door)
    f.box(5, 6, 6, 7, 0, 1, c("glass_lt"))
    f.box(9, 6, 10, 7, 0, 1, c("glass_lt"))
    f.box(7, 3, 7, 3, 0, 0, c("brass")); f.box(8, 3, 8, 3, 0, 0, c("brass"))
    # interior: bench, deckchairs, bucket, kettle shelf
    b.box(2, 2, 2, 4, 13, 3, c("wood"))
    b.box(2, 2, 4, 2, 13, 7, c("wood"))
    b.box(8, 3, 2, 9, 6, 3, c("cloth_red")); b.box(8, 3, 4, 8, 6, 5, c("cloth_white"))
    b.box(8, 9, 2, 9, 12, 3, c("cloth_blue")); b.box(8, 9, 4, 8, 12, 5, c("cloth_yellow"))
    b.box(14, 3, 2, 15, 4, 4, c("stock_red"))
    return b.save("building", 0, 25000, default_tint=(150, 215, 235),
                  notes="Beach hut with gable facing +X. Paint index of the tinted walls (hut_wall 1.0, hut_door 0.72) is recoloured per instance; stripes are white.")


def arcade():
    b = B("arcade", 80, 106, 60)
    c = b.c
    fo = 1
    x1 = 79 - fo
    navy = c("navy")
    b.shell(0, 0, x1, 105, 0, 31, c("purple"), slabs=[], floorc=c("carpet_blue"), roofc=c("concrete"), skin=navy)
    b.box(1, 1, 0, x1 - 1, 104, 1, c("carpet_blue"))
    f = b.face("+x", fo)
    # open front: pillars + header
    f.carve(6, 2, 99, 27, 0, 1)
    for u0 in (0, 33, 70, 100):
        f.box(u0, 2, u0 + (5 if u0 in (0, 100) else 2), 27, 0, 1, c("pink"))
    f.box(0, 28, 105, 31, 0, 1, c("pink"))
    f.box(0, 28, 105, 28, -1, -1, c("sign_yellow"))
    # false front board z 32..59
    f.box(0, 32, 105, 59, 0, 1, c("purple"))
    f.box(0, 32, 105, 35, 0, 1, c("sign_pink"))
    f.box(2, 37, 103, 51, 0, 0, navy)
    f.centred_text("ARCADE", 2, 103, 38, c("sign_yellow"), 3, -1, -1)
    for u in range(0, 106, 2):
        f.box(u, 36, u, 36, -1, -1, c("bulb")); f.box(u, 52, u, 52, -1, -1, c("bulb"))
        f.box(u + 1, 36, u + 1, 36, -1, -1, c("yellow")); f.box(u + 1, 52, u + 1, 52, -1, -1, c("yellow"))
    for z in range(37, 52, 2):
        f.box(0, z, 1, z, -1, -1, c("bulb")); f.box(104, z, 105, z, -1, -1, c("bulb"))
    f.box(0, 53, 105, 55, 0, 0, c("teal"))
    for u in range(0, 106):
        h = abs(((u + 4) % 16) - 8) // 2            # zigzag crest
        f.box(u, 56, u, 56 + min(3, h), 0, 0, c("orange") if (u // 8) % 2 == 0 else c("sign_green"))
    f.box(0, 56, 105, 56, 0, 0, c("orange"))
    for u in (4, 100):
        f.box(u, 40, u + 1, 50, -1, -1, c("sign_cyan"))
    # buttress ribs behind the board
    for u in range(10, 100, 26):
        for k in range(8):
            f.box(u, 32, u + 1, 32 + (7 - k) * 3 + 1, 2 + k, 2 + k, c("concrete"))
    # interior: ceiling light strips, cabinets
    for xx in (14, 34, 54):
        b.box(xx, 6, 29, xx + 1, 99, 29, c("sign_white"))
    cols = ["red", "blue", "yellow", "green", "pink", "orange", "purple", "teal"]

    def cab(x, y, col, face):
        body = c(cols[col % 8])
        b.box(x, y, 2, x + 4, y + 5, 13, body)
        b.box(x, y, 14, x + 4, y + 5, 14, c("sign_pink") if col % 2 else c("sign_cyan"))
        if face > 0:
            b.box(x + 4, y + 1, 8, x + 4, y + 4, 11, c("sign_cyan") if col % 3 else c("sign_green"))
            b.box(x + 4, y, 6, x + 4, y + 5, 7, c("black"))
            b.box(x + 4, y + 2, 8, x + 4, y + 2, 8, c("red")) if False else None
        else:
            b.box(x, y + 1, 8, x, y + 4, 11, c("sign_cyan") if col % 3 else c("sign_green"))
            b.box(x, y, 6, x, y + 5, 7, c("black"))
    rows = [(10, 1), (15, -1), (28, 1), (33, -1), (46, 1), (51, -1)]
    for ri, (rx, fc) in enumerate(rows):
        for k, y in enumerate(range(8, 98, 8)):
            if 38 <= y <= 56 and rx < 30:
                continue
            cab(rx, y, ri + k, fc)
    # claw machines near the front, prize counter
    for i, y in enumerate((10, 30, 50, 70)):
        b.box(62, y, 2, 69, y + 8, 4, c(cols[i * 2 % 8]))
        b.box(62, y, 5, 69, y + 8, 15, c("glass_lt"))
        b.box(63, y + 1, 5, 68, y + 7, 14, 0)
        b.box(63, y + 1, 5, 68, y + 7, 6, c("stock_pink"))
        b.box(62, y, 16, 69, y + 8, 17, c("sign_pink"))
        b.box(65, y + 3, 14, 65, y + 4, 15, c("steel"))
    b.counter(60, 88, 70, 95, 2, c("pink"), c("counter_top"), h=7)
    for k, y in enumerate(range(89, 95, 2)):
        b.box(64, y, 9, 66, y + 1, 11, c(STOCK[k % 7]))
    return b.save("building", 0, 1500000, notes="Amusement arcade, open front under a lit ARCADE board (z32-59). Cabinets inside. Front +X; sign relief protrudes 3 voxels.")


def chip_shop_seaside():
    b = B("chip_shop_seaside", 54, 54, 46)
    c = b.c
    slabs, ph, f, x1 = terrace(b, dict(fo=5, gh=22, n_up=1, R=40, par=4, wall="render_white", trim="blue",
                                       glass="glass", frame="blue_dk", sill="blue", win_w=6, win_h=11, win_n=2,
                                       mull=0, chim="render_white", upper="blue", wins={0: [5, 43]},
                                       roofc="blue_dk", lintel=False))
    shopfront(b, f, 22, 3, c("blue"), c("blue"), c("blue_dk"), c("glass"), 33, 8, c("blue"),
              mull=12, text="FISH & CHIPS", text_col=c("sign_white"))
    f.awning(3, f.length - 4, 15, 5, 2, [c("blue"), c("white")], stripe=3)
    # glowing fish sign on the first floor between the windows
    fc = c("sign_orange")
    u0, z0 = 27, 31
    for u in range(u0 - 13, u0 + 13):
        for z in range(z0 - 7, z0 + 8):
            body = ((u + 0.5 - (u0 - 2)) / 10.0) ** 2 + ((z + 0.5 - z0) / 5.5) ** 2 <= 1.0
            tail = (u >= u0 + 6) and abs(z + 0.5 - z0) <= (u - (u0 + 6)) * 0.8 + 0.5 and u <= u0 + 12
            if body or tail:
                f.box(u, z, u, z, -1, -1, fc)
    f.at(u0 - 8, z0 + 1, -1, c("white")); f.at(u0 - 8, z0 + 2, -1, c("black"))
    for z in range(z0 - 3, z0 + 3):
        f.at(u0 - 2 + (z % 2), z, -1, c("sign_yellow"))
    # interior
    b.partition("x", 14, 2, 51, 2, 21, c("plaster"), door=(22, 30))
    b.counter(36, 6, 39, 46, 2, c("blue"), c("steel_lt"), h=6)
    b.box(37, 8, 8, 38, 14, 11, c("amber"))
    b.box(37, 30, 8, 38, 36, 10, c("stock_yellow"))
    b.box(22, 6, 2, 28, 40, 8, c("steel"))
    b.box(23, 8, 9, 27, 38, 9, c("stock_orange"))
    b.box(15, 10, 12, 15, 40, 17, c("sign_yellow")); b.box(15, 12, 14, 15, 38, 14, c("black"))
    b.table(44, 6, 2, 5, 5, c("white"), c("blue"), h=5)
    b.table(44, 20, 2, 5, 5, c("white"), c("blue"), h=5)
    b.box(4, 4, 2, 11, 12, 6, c("counter_top"))
    z0 = slabs[0] + 2
    b.partition("x", 26, 2, 51, z0, z0 + 17, c("plaster"), door=(22, 30))
    b.bed(4, 4, z0, 12, 8, c("wood_dk"), c("bed_blue")); b.bed(4, 40, z0, 12, 8, c("wood_dk"), c("bed_pink"))
    b.sofa(30, 6, z0, 14, 6, c("sofa")); b.table(38, 26, z0, 8, 6, c("wood_lt"), c("wood_dk"), h=4)
    return b.save("building", 0, 350000, notes="Seaside chip shop, blue and white, glowing fish sign on the first floor, awning protrudes 5.")


def seafront_hotel():
    b = B("seafront_hotel", 80, 160, 114)
    c = b.c
    fo = 5
    x1 = 79 - fo
    gh, n_up, ph = 26, 3, 20
    R = gh + n_up * ph             # 86
    slabs = [gh + i * ph for i in range(n_up)]
    cream, trim = c("render_cream"), c("render_white")
    b.shell(0, 0, x1, 159, 0, R + 1, cream, slabs=slabs, floorc=c("wood_floor"), roofc=c("concrete"), skin=c("plaster_yellow"))
    b.box(1, 1, 0, x1 - 1, 158, 1, c("concrete_floor"))
    f = b.face("+x", fo)
    L = 160
    g, wh = c("glass"), c("white")
    # eaves cornice and string courses
    f.box(0, R, L - 1, R + 1, -2, -1, trim)
    for zs in slabs:
        f.box(0, zs, L - 1, zs + 1, -1, -1, trim)
    f.courses(4, gh - 4, 6, c("render_white"), 0, L - 1) if False else None
    bays = [(14, 37), (68, 91), (122, 145)]
    # ground floor windows
    for u in distribute(4, 155, 10, 9):
        if any(b0 - 2 <= u <= b1 + 1 for b0, b1 in bays):
            continue
        f.window(u, 5, 10, 16, g, wh, mull=1, sill=trim, lintel=trim)
    # upper windows between bays
    for zs in slabs:
        for u in distribute(4, 155, 8, 14):
            if any(b0 - 3 <= u <= b1 + 1 for b0, b1 in bays):
                continue
            f.window(u, zs + 5, 8, 12, g, wh, transom=6, sill=trim, lintel=trim)
    # bays: full height ground to roof
    for (u0, u1) in bays:
        if u0 == 68:
            zlist = [(slabs[i], slabs[i] + ph + 1) for i in range(n_up)]
        else:
            zlist = [(0, gh + 1)] + [(slabs[i], slabs[i] + ph + 1) for i in range(n_up)]
        for (za, zb) in zlist:
            top = zb == R + 1 or zb > R
            f.bay(u0, u1, za, zb if zb <= R + 1 else R + 1, 5, wh, g, c("slate") if zb >= R + 1 else cream, floor=cream)
    # central entrance with canopy and sign
    f.carve(76, 2, 83, 17, 0, 1)
    f.box(76, 2, 83, 17, 0, 1, c("brass"))
    f.box(77, 3, 79, 15, 0, 1, g); f.box(80, 3, 82, 15, 0, 1, g)
    f.box(75, 2, 75, 19, 0, 1, c("stone_dark")); f.box(84, 2, 84, 19, 0, 1, c("stone_dark")); f.box(75, 18, 84, 19, 0, 1, c("stone_dark"))
    f.box(70, 18, 89, 19, -3, -1, c("red"))
    f.box(70, 18, 89, 18, -3, -3, c("white"))
    f.box(68, 20, 91, 25, 0, 0, c("navy"))
    f.centred_text("HOTEL", 68, 91, 21, c("sign_yellow"), 1, -1, -1)
    f.box(72, 26, 87, 26, -1, -1, c("navy")) if False else None
    # iron balconies on floors 1 and 2 between the bays
    iron = c("iron")
    for zi in (0, 1):
        zs = slabs[zi]
        for (u0, u1) in ((40, 65), (94, 119), (2, 12), (147, 157)):
            f.box(u0, zs, u1, zs, -4, -1, iron)
            for u in range(u0, u1 + 1, 2):
                f.box(u, zs + 1, u, zs + 5, -4, -4, iron)
            f.box(u0, zs + 6, u1, zs + 6, -4, -4, iron)
            for d in (-1, -2, -3):
                if d != -4:
                    pass
            for u in (u0, u1):
                for d in (-1, -2, -3, -4):
                    f.box(u, zs + 1, u, zs + 6, d, d, iron) if (d % 2 == 0) else None
                f.box(u, zs + 1, u, zs + 6, -4, -1, iron) if False else None
            f.box(u0, zs + 6, u0, zs + 6, -4, -1, iron); f.box(u1, zs + 6, u1, zs + 6, -4, -1, iron)
    # slate roof with gables at the ends, chimneys and dormers
    zbase = R + 2
    rise, run = 2, 3
    b.gable(0, 0, x1, 159, zbase, c("slate"), rise=rise, run=run, ridge="y")
    b.gable_ends(0, 0, x1, 159, zbase, c("render_cream"), rise=rise, run=run, ridge="y")
    for yy in (4, 40, 78, 116, 150):
        pass
    for cy in (10, 74, 140):
        for cx in (20, 50):
            h = int(min(cx, x1 - cx) * rise / run)
            b.chimney(cx, cy, zbase + h - 1, zbase + h + 5, 4, c("brick_red"), cap=trim, pot=c("terracotta"))
    # dormers on the front slope
    for u in distribute(6, 153, 9, 8):
        dd = 6
        hz = zbase + int(dd * rise / run)
        xd = x1 - dd
        b.box(xd - 6, u, hz, xd, u + 8, hz + 9, cream)
        b.box(xd - 5, u + 2, hz + 2, xd - 2, u + 6, hz + 8, 0)
        for k in range(5):
            b.box(xd - 6, u + k, hz + 10 + k // 1 if False else hz + 10, xd, u + 8 - k, hz + 10, c("slate"))
        b.box(xd - 6, u, hz + 10, xd, u + 8, hz + 10, c("slate_dk"))
        b.box(xd - 6, u + 1, hz + 11, xd, u + 7, hz + 11, c("slate_dk"))
        b.box(xd - 6, u + 2, hz + 12, xd, u + 6, hz + 12, c("slate_dk"))
        b.box(xd, u + 2, hz + 3, xd, u + 6, hz + 7, g)
        b.box(xd + 1, u + 1, hz + 2, xd + 1, u + 7, hz + 2, wh)
        b.box(xd + 1, u + 1, hz + 8, xd + 1, u + 7, hz + 8, wh)
        b.box(xd + 1, u + 1, hz + 2, xd + 1, u + 1, hz + 8, wh)
        b.box(xd + 1, u + 7, hz + 2, xd + 1, u + 7, hz + 8, wh)
    # interior: lobby ground floor, rooms upstairs
    b.counter(54, 60, 58, 100, 2, c("wood_dk"), c("wood_lt"), h=7)
    b.box(55, 62, 9, 56, 70, 12, c("sign_blue"))
    b.sofa(20, 10, 2, 16, 6, c("sofa"), along="y")
    b.sofa(20, 140, 2, 16, 6, c("sofa"), along="y")
    for (tx, ty) in ((30, 20), (30, 40), (30, 110), (30, 130)):
        b.table(tx, ty, 2, 8, 8, c("white"), c("wood_dk"), h=5)
        b.chair(tx - 3, ty + 3, 2, c("red"), "x-"); b.chair(tx + 9, ty + 3, 2, c("red"), "x+")
    b.partition("x", 18, 2, 157, 2, gh - 1, c("plaster"), door=(75, 85))
    b.partition("y", 80, 20, x1 - 2, 2, gh - 1, c("plaster"), door=(30, 38))
    b.partition("y", 78, 20, x1 - 2, 2, gh - 1, c("plaster"), door=(30, 38)) if False else None
    for zs in slabs:
        z0 = zs + 2
        b.partition("x", 34, 2, 157, z0, z0 + 17, c("plaster"), door=(78, 82))     # corridor back wall
        b.partition("x", 42, 2, 157, z0, z0 + 17, c("plaster"))
        for y in range(2, 158, 20):
            if y > 2:
                b.partition("y", y, 3, 33, z0, z0 + 17, c("plaster"))
                b.partition("y", y, 43, x1 - 2, z0, z0 + 17, c("plaster"))
            b.box(34, y + 8, z0, 34, y + 10, z0 + 11, 0) if False else None
        for y in range(2, 150, 20):
            b.box(34, y + 8, z0, 34, y + 12, z0 + 11, 0)
            b.box(42, y + 8, z0, 42, y + 12, z0 + 11, 0)
            b.bed(46, y + 3, z0, 12, 8, c("wood_dk"), c("bed_blue" if (y // 20) % 2 else "bed_pink"))
            b.box(62, y + 3, z0, 65, y + 9, z0 + 7, c("wood"))
            b.bed(6, y + 3, z0, 12, 8, c("wood_dk"), c("bed_pink" if (y // 20) % 2 else "bed_blue"))
            b.box(24, y + 5, z0, 27, y + 8, z0 + 4, c("desk"))
    return b.save("building", 0, 8000000, notes="Victorian seafront hotel: 3 bay windows full height, iron balconies, slate roof with dormers. Bays protrude 5.")


def ice_cream_kiosk():
    b = B("ice_cream_kiosk", 26, 26, 36)
    c = b.c
    cx = cy = 13.0
    # base plinth
    b.disc(cx, cy, 0, 13, c("concrete_lt"), z1=1)
    # striped body: wall r 9..11, sectors of 30 degrees
    X, Y = np.ogrid[0:26, 0:26]
    ang = np.arctan2(Y + 0.5 - cy, X + 0.5 - cx)
    d2 = (X + 0.5 - cx) ** 2 + (Y + 0.5 - cy) ** 2
    sector = ((ang + math.pi) / (2 * math.pi) * 12).astype(int)
    pinkm = (sector % 2 == 0)
    ring = (d2 <= 11.5 ** 2) & (d2 > 9.5 ** 2)
    wh, pk = c("white"), c("ice_pink")
    for z in range(2, 14):
        sub = b.g.a[:, :, z]
        sub[ring & pinkm] = pk
        sub[ring & ~pinkm] = wh
    # serving window on +X
    b.box(21, 8, 6, 24, 17, 11, 0)
    b.box(21, 8, 5, 25, 17, 5, c("wood_lt"))           # counter sill
    b.box(21, 8, 12, 24, 17, 12, c("sky"))
    b.box(21, 7, 6, 24, 7, 12, c("sky")); b.box(21, 18, 6, 24, 18, 12, c("sky"))
    # roof disc with striped overhang
    b.disc(cx, cy, 14, 13, c("red"), z1=15)
    ring2 = (d2 <= 13 ** 2) & (d2 > 10.5 ** 2)
    for z in (14, 15):
        sub = b.g.a[:, :, z]
        sub[ring2 & pinkm] = c("red")
        sub[ring2 & ~pinkm] = wh
    b.disc(cx, cy, 14, 10.5, c("concrete"), z1=15, mode="set") if False else None
    # hollow inside: clear interior, floor
    b.disc(cx, cy, 2, 9.5, 0, z1=13)
    # interior: freezer, tubs, counter
    b.box(8, 6, 2, 12, 20, 6, c("steel_lt"))
    for i, y in enumerate(range(7, 20, 3)):
        b.box(9, y, 7, 11, y + 1, 7, c(["stock_pink", "stock_white", "stock_brown", "stock_green", "stock_yellow"][i % 5]))
    b.box(17, 9, 2, 18, 16, 3, c("sign_blue"))
    # giant cone on the roof: tip at z 16, widening to r 6 at z 27
    for z in range(16, 28):
        r = 1.5 + (z - 16) * 4.5 / 11.0
        b.disc(cx, cy, z, r, c("cone"))
        if z > 17 and (z % 3 == 0):
            b.disc(cx, cy, z, r, c("wood_lt"), r_in=r - 1.0, mode="solid")
    # scoops
    b.disc(cx, cy, 28, 6.5, c("ice_pink"), z1=29)
    b.g.sphere(cx, cy, 30.5, 6.4, c("ice_cream"))
    b.g.sphere(cx, cy, 33.0, 4.0, c("ice_pink"))
    b.g.box(13, 13, 35, 13, 13, 35, c("cherry"))
    b.g.sphere(cx, cy, 34.0, 2.2, c("ice_choc")) if False else None
    b.g.box(12, 12, 35, 13, 13, 35, c("cherry"))
    return b.save("building", 0, 90000, notes="Round striped ice cream kiosk, serving window on +X, giant cone and scoops on the roof.")


def build():
    out = []
    for fn in (beach_hut, arcade, chip_shop_seaside, seafront_hotel, ice_cream_kiosk):
        r = fn()
        print("built", r["name"], r["size"], r["voxels"])
        out.append(r)
    return out
