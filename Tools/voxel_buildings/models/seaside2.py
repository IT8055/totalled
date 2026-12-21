"""Seaside part 2: clock tower, pier entrance, helter skelter, souvenir shop, lighthouse."""
import sys, os, math
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from bld import B, distribute
from models.common import shopfront

STOCK = ["stock_red", "stock_blue", "stock_yellow", "stock_green", "stock_pink", "stock_orange", "stock_purple"]


def stock(b, keys=STOCK):
    return [b.c(k) for k in keys]


def dial(f, u, z, r, c_face, c_ring, c_hand):
    f.disc(u, z, r + 1.0, -1, -1, c_ring)
    f.disc(u, z, r, -2, -2, c_face)
    iu, iz = int(u), int(z)
    for (du, dz) in ((0, int(r) - 1), (0, -int(r)), (int(r) - 1, 0), (-int(r), 0)):
        f.at(iu + du, iz + dz, -2, c_ring)
    for k in range(0, int(r) - 2):
        f.at(iu, iz + 1 + k, -3, c_hand)
    for k in range(0, int(r) - 3):
        f.at(iu + 1 + k, iz, -3, c_hand)
    f.at(iu, iz, -3, c_hand)


def clock_tower():
    b = B("clock_tower", 24, 24, 94)
    c = b.c
    stone, sdark, smid = c("stone_pale"), c("stone_dark"), c("stone_mid")
    brick = c("brick_red")
    # plinth and base
    b.box(0, 0, 0, 23, 23, 3, sdark)
    b.shell(3, 3, 20, 20, 0, 17, stone, slabs=[], floorc=c("concrete_floor"), roofc=smid, skin=c("plaster"))
    b.box(1, 1, 0, 22, 22, 1, sdark)
    for (px, py) in ((0, 0), (21, 0), (0, 21), (21, 21)):          # planters on the plinth corners
        b.box(px, py, 4, px + 2, py + 2, 5, sdark)
        b.box(px, py, 6, px + 2, py + 2, 6, c("foliage"))
        b.box(px + 1, py + 1, 7, px + 1, py + 1, 7, c("flower_red") if px == py else c("flower_yellow"))
    f1 = b.face("+x", 3, 3, 20)
    f1.carve(8, 2, 15, 9, 0, 1)
    f1.carve(9, 10, 14, 11, 0, 1)
    f1.box(7, 2, 7, 12, 0, 1, c("brass")); f1.box(16, 2, 16, 12, 0, 1, c("brass"))
    f1.box(7, 12, 16, 12, 0, 1, c("brass"))
    f1.box(9, 2, 14, 9, -1, -1, 0)
    b.box(21, 9, 0, 21, 14, 0, sdark)                               # step
    b.box(21, 8, 3, 22, 15, 3, 0) if False else None
    # shaft
    b.shell(6, 6, 17, 17, 18, 49, brick, slabs=[28, 38], floorc=c("wood_floor"), roofc=None, skin=c("plaster"))
    b.box(8, 8, 18, 15, 15, 49, 0)
    b.box(8, 8, 28, 15, 15, 29, c("wood_floor")); b.box(8, 8, 38, 15, 15, 39, c("wood_floor"))
    b.box(6, 6, 18, 17, 17, 19, smid)
    b.box(8, 8, 18, 15, 15, 19, c("concrete_floor")) if False else None
    for zc in (18, 28, 38, 48):
        for (x0, y0, x1, y1) in ((5, 5, 18, 5), (5, 18, 18, 18), (5, 5, 5, 18), (18, 5, 18, 18)):
            b.box(x0, y0, zc, x1, y1, zc, smid)
    for side in ("+x", "+y", "-x", "-y"):
        f = b.face(side, 6, 6, 17)
        f.carve(10, 21, 11, 26, 0, 1); f.box(10, 21, 11, 26, 0, 1, c("glass"))
        f.carve(10, 31, 11, 36, 0, 1); f.box(10, 31, 11, 36, 0, 1, c("glass"))
        f.box(9, 20, 12, 20, -1, -1, smid); f.box(9, 27, 12, 27, -1, -1, smid)
        f.box(9, 30, 12, 30, -1, -1, smid); f.box(9, 37, 12, 37, -1, -1, smid)
        f.box(8, 44, 15, 46, -1, -1, c("brick_red_dk"))
    # interior details
    b.box(11, 11, 40, 12, 12, 49, c("brass")) if False else None
    # clock stage
    b.shell(3, 3, 20, 20, 50, 69, stone, slabs=[], floorc=c("wood_floor"), roofc=smid, skin=c("plaster"))
    b.box(2, 2, 66, 21, 21, 69, smid)
    b.box(4, 4, 66, 19, 19, 69, 0) if False else None
    b.box(4, 4, 52, 19, 19, 65, 0)
    b.box(4, 4, 66, 19, 19, 67, 0)
    b.box(2, 2, 68, 21, 21, 69, smid)
    b.box(3, 3, 68, 20, 20, 69, smid)
    b.box(2, 2, 66, 21, 21, 67, stone)
    b.box(4, 4, 66, 19, 19, 67, 0)
    b.box(4, 4, 66, 19, 19, 66, c("wood_floor")) if False else None
    for side in ("+x", "+y", "-x", "-y"):
        f = b.face(side, 3, 3, 20)
        f.carve(8, 54, 15, 63, 0, 1)
        f.box(8, 54, 15, 63, 0, 1, stone)
        dial(f, 11.5, 59, 5.5, c("white"), c("black"), c("black"))
    # pendulum and clockwork
    b.box(11, 11, 40, 12, 12, 49, c("brass"))
    b.box(10, 10, 38, 13, 13, 40, c("brass")) if False else None
    b.box(10, 10, 41, 13, 13, 42, c("brass"))
    b.box(8, 8, 52, 15, 15, 53, c("dark_metal"))
    # belfry
    b.box(2, 2, 70, 21, 21, 70, smid)
    for (px, py) in ((3, 3), (17, 3), (3, 17), (17, 17)):
        b.box(px, py, 70, px + 3, py + 3, 79, smid)
    for z in (70, 71):
        b.box(3, 3, z, 20, 3, z, smid); b.box(3, 20, z, 20, 20, z, smid)
        b.box(3, 3, z, 3, 20, z, smid); b.box(20, 3, z, 20, 20, z, smid)
    b.box(3, 10, 77, 20, 13, 78, c("wood_dk"))
    b.box(9, 9, 72, 14, 14, 76, c("brass")) if False else None
    for z, r in ((71, 3.2), (72, 3.2), (73, 3.0), (74, 2.6), (75, 2.2), (76, 1.8)):
        b.disc(11.5, 11.5, z, r, c("brass"))
    b.box(11, 11, 77, 12, 12, 77, c("brass"))
    # cap and pyramid
    b.box(2, 2, 80, 21, 21, 81, c("copper_green"))
    b.hip(2, 2, 21, 21, 82, c("copper_green"), 1, 1)
    b.box(11, 11, 92, 12, 12, 93, c("brass"))
    return b.save("building", 0, 600000, notes="Roundabout clock tower: stone base with door on +X, brick shaft, clock dials on all four faces, copper-green hip roof.")


def onion(b, cx, cy, z0, radii, col, ring_col=None, ring_every=0):
    for k, r in enumerate(radii):
        cc = ring_col if (ring_col is not None and ring_every and k % ring_every == 0) else col
        if r > 2.4:
            b.disc(cx, cy, z0 + k, r, cc, r_in=r - 2)
        else:
            b.disc(cx, cy, z0 + k, r, cc)


def pier_entrance():
    b = B("pier_entrance", 40, 134, 74)
    c = b.c
    cream, trim, teal = c("render_cream"), c("stone_pale"), c("teal")
    # central mass with arch passage
    b.box(0, 30, 0, 38, 103, 40, cream)
    for y0, y1 in ((32, 49), (84, 101)):
        b.box(2, y0, 2, 36, y1, 38, 0)
        b.box(2, y0, 20, 36, y1, 21, c("wood_floor"))
        b.box(30, y0 + 2, 22, 34, y0 + 6, 25, c("desk"))
    for y in range(52, 82):
        h = 20 + math.sqrt(max(0.0, 15.0 ** 2 - (y + 0.5 - 67.0) ** 2))
        b.box(0, y, 0, 38, y, int(h), 0)
    b.box(0, 30, 0, 38, 30, 1, c("stone_dark")) if False else None
    # sign room above the arch
    b.shell(0, 30, 38, 103, 41, 58, cream, slabs=[], floorc=c("wood_floor"), roofc=c("concrete"), skin=c("plaster_pink"))
    b.box(0, 30, 41, 38, 103, 42, c("wood_floor"))
    b.box(4, 36, 43, 10, 40, 47, c("desk")); b.box(4, 90, 43, 10, 94, 47, c("desk"))
    f = b.face("+x", 1)
    f.box(30, 59, 103, 60, -1, -1, trim) if False else None
    f.box(30, 43, 103, 56, 0, 1, c("purple"))
    f.box(32, 45, 101, 54, 0, 0, c("navy"))
    f.centred_text("PIER", 32, 101, 46, c("sign_yellow"), 2, -1, -1)
    for u in range(30, 104, 2):
        f.box(u, 43, u, 43, -1, -1, c("bulb")); f.box(u, 56, u, 56, -1, -1, c("bulb"))
        f.box(u + 1, 43, u + 1, 43, -1, -1, c("sign_pink")); f.box(u + 1, 56, u + 1, 56, -1, -1, c("sign_pink"))
    for z in range(45, 56, 2):
        f.box(31, z, 31, z, -1, -1, c("bulb")); f.box(102, z, 102, z, -1, -1, c("bulb"))
    f.box(30, 41, 103, 42, -1, -1, trim)
    f.box(30, 57, 103, 58, -1, -1, trim)
    # arch dressing: keystone ring on the front face
    for y in range(52, 82):
        h = 20 + math.sqrt(max(0.0, 15.0 ** 2 - (y + 0.5 - 67.0) ** 2))
        f.box(y, int(h) + 1, y, int(h) + 2, -1, -1, c("stone_mid")) if False else None
    f.box(50, 0, 51, 22, -1, -1, c("stone_mid")); f.box(82, 0, 83, 22, -1, -1, c("stone_mid"))
    # crest above the sign room
    for k in range(9):
        b.box(34, 38 + k * 3, 59 + k, 37, 95 - k * 3, 59 + k, cream)
    b.box(34, 62, 68, 37, 71, 70, trim)
    b.box(35, 66, 71, 36, 67, 72, c("brass"))
    # turrets
    wh = trim
    for (y0, y1, cy) in ((0, 29, 15.0), (104, 133, 119.0)):
        b.shell(2, y0, 36, y1, 0, 46, cream, slabs=[20, 34], floorc=c("wood_floor"), roofc=c("concrete"), skin=c("plaster_pink"))
        b.box(1, y0, 44, 37, y1, 46, trim)
        b.box(3, y0 + 2, 44, 35, y1 - 2, 44, 0) if False else None
        b.box(2, y0 + 2, 47, 36, y1 - 2, 47, 0) if False else None
        ff = b.face("+x", 3, y0, y1)
        ff.box(y0, 2, y0 + 1, 43, -1, -1, c("stone_mid")); ff.box(y1 - 1, 2, y1, 43, -1, -1, c("stone_mid"))
        for zs in (2, 22, 36):
            if zs == 2:
                ff.box(y0, 2, y1, 3, -1, -1, c("stone_dark"))
            for u in distribute(y0 + 3, y1 - 3, 6, 2):
                zz = 6 if zs == 2 else zs + 5
                ff.window(u, zz, 6, 10, c("glass"), c("white"), mull=1, sill=wh, lintel=wh)
        ff.box(y0, 20, y1, 21, -1, -1, trim); ff.box(y0, 34, y1, 35, -1, -1, trim)
        # turret ticket office furniture
        b.counter(26, y0 + 5, 29, y1 - 5, 2, c("wood_dk"), c("counter_top"), h=6)
        b.box(8, y0 + 4, 2, 11, y0 + 8, 8, c("stock_red"))
        # onion dome
        cx = 19.0
        b.disc(cx, cy, 47, 11, cream, r_in=9, z1=52)
        for z in (47, 48):
            b.disc(cx, cy, z, 11, trim, r_in=None, mode="solid") if False else None
        radii = [9.5, 10.4, 11, 11, 10.7, 10.2, 9.4, 8.5, 7.5, 6.4, 5.4, 4.4, 3.4, 2.6, 1.8, 1.2]
        onion(b, cx, cy, 53, radii, teal, c("yellow"), 5)
        b.box(int(cx), int(cy), 69, int(cx), int(cy), 71, c("brass"))
        b.box(int(cx) - 1, int(cy) - 1, 72, int(cx), int(cy), 73, c("brass"))
    return b.save("building", 0, 1800000, notes="Pier entrance: twin onion-domed turrets and an arch. The passage runs through in X (y 52-81, z 0-35).")


def helter_skelter():
    b = B("helter_skelter", 44, 44, 94)
    c = b.c
    cx = cy = 22.0
    red, wh = c("red"), c("white")
    H0, H1 = 2, 80

    def rt(z):
        return 14.0 - (z - H0) * 8.0 / (H1 - H0)          # outer radius of the tower wall

    b.disc(cx, cy, 0, 21.9, c("concrete_lt"), z1=1)
    for z in range(H0, H1 + 1):
        r = rt(z)
        col = red if ((z - H0) // 6) % 2 == 0 else wh
        b.disc(cx, cy, z, r, col, r_in=r - 2)
    # floors
    for zf in (20, 40, 60):
        b.disc(cx, cy, zf, rt(zf) - 1.5, c("wood_floor"), z1=zf + 1)
    # entrance on +X
    b.box(30, 19, 2, 40, 24, 11, 0, ) if False else None
    for x in range(30, 40):
        for y in range(19, 25):
            for z in range(2, 12):
                if abs(y - 21.5) < 2.9 and (z <= 8 or abs(y - 21.5) < 2.0 or z <= 9):
                    if b.g.a[x, y, z] in (red, wh):
                        b.g.a[x, y, z] = 0
    # slide: helical ribbon wrapped around the tower
    X, Y = np.ogrid[0:44, 0:44]
    dx, dy = X + 0.5 - cx, Y + 0.5 - cy
    rad = np.sqrt(dx * dx + dy * dy)
    phi = np.arctan2(dy, dx)
    turns = 3.0
    zs0, zs1 = 3, 76
    total = 2 * math.pi * turns
    th = lambda z: math.pi / 2 + total * (z - zs0) / (zs1 - zs0)
    yellow, rail = c("yellow"), c("red")
    for z in range(zs0, zs1 + 1):
        t0 = th(z)
        dth = total / (zs1 - zs0)
        ph = (phi - t0) % (2 * math.pi)
        arc = (ph <= dth + 0.12)
        r_in = rt(z) - 0.5
        ring = (rad >= r_in) & (rad <= r_in + 5.5)
        m = arc & ring
        sub = b.g.a[:, :, z]
        sub[m & (sub == 0)] = yellow
        sub2 = b.g.a[:, :, z + 1]
        sub2[m & (sub2 == 0)] = yellow
        outer = arc & (rad > r_in + 4.5) & (rad <= r_in + 5.5)
        for zz in (z + 2, z + 3):
            s3 = b.g.a[:, :, zz]
            s3[outer & (s3 == 0)] = rail if (z // 4) % 2 == 0 else wh
    # exit mat
    # top gallery
    ztop = H1 + 1
    b.disc(cx, cy, ztop, 9.5, c("red"), z1=ztop + 1, mode="empty")
    b.disc(cx, cy, ztop, 9.5, c("white"), r_in=8.5, z1=ztop + 3, mode="empty")
    # roof cone
    for k in range(0, 9):
        r = 7.0 - k * 0.8
        z = H1 + 3 + k
        b.disc(cx, cy, z, max(r, 1.0), red if k % 2 == 0 else wh, r_in=(r - 2) if r > 3 else None)
    b.box(21, 21, H1 + 12, 22, 22, 91, c("steel_lt"))
    b.box(23, 21, 90, 27, 21, 93, c("cloth_red"))
    b.box(23, 21, 91, 27, 21, 91, c("cloth_white"))
    # interior details: bundles of mats, ticket booth
    b.box(15, 15, 2, 17, 18, 5, c("stock_red"))
    b.box(26, 26, 2, 29, 29, 4, c("cloth_red"))
    b.box(20, 20, 22, 23, 23, 23, c("stock_blue")) if False else None
    b.box(24, 18, 22, 25, 22, 24, c("stock_red"))
    b.box(20, 24, 42, 21, 25, 44, c("stock_yellow"))
    return b.save("building", 0, 450000, notes="Helter skelter: red/white banded tapering tower, three-turn yellow spiral slide, flag on top. Door on +X.")


def souvenir_shop():
    b = B("souvenir_shop", 46, 54, 40)
    c = b.c
    fo = 7
    x1 = 45 - fo
    gh = 26
    b.shell(0, 0, x1, 53, 0, 27, c("render_blue"), slabs=[], floorc=c("wood_floor"), roofc=c("blue_dk"), skin=c("plaster_yellow"))
    b.box(1, 1, 0, x1 - 1, 52, 1, c("concrete_floor"))
    f = b.face("+x", fo)
    L = 54
    shopfront(b, f, gh, 3, c("yellow"), c("yellow"), c("teal"), c("glass"), 23, 8, c("yellow"),
              mull=12, text="SOUVENIRS", text_col=c("sign_white"), fascia_h=7)
    f.box(0, gh, L - 1, gh + 1, -1, -1, c("white"))
    # parapet
    b.box(0, 0, 28, x1, 53, 30, c("render_blue"))
    b.box(2, 2, 28, x1 - 2, 51, 30, 0)
    b.box(0, 0, 30, x1, 53, 30, c("yellow"))
    b.box(2, 2, 30, x1 - 2, 51, 30, 0)
    f.awning(3, L - 4, 17, 7, 2, [c("red"), c("white")], stripe=3)
    # racks of stock out front (attached to the wall, standing on the ground)
    plastics = [c(k) for k in ("plastic_red", "plastic_blue", "plastic_yellow", "plastic_white")]
    st = [c(k) for k in ("stock_red", "stock_blue", "stock_yellow", "stock_green", "stock_pink", "stock_orange", "stock_teal")]
    for (u0, u1) in ((2, 15), (38, 51)):
        f.box(u0, 0, u1, 14, -1, -1, c("wood"))
        for z in (0, 5, 10):
            f.box(u0, z, u1, z, -4, -1, c("wood"))
        for u in (u0, u1):
            f.box(u, 0, u, 14, -4, -4, c("wood"))
            f.box(u, 0, u, 14, -2, -2, c("wood")) if False else None
        for z in (1, 6, 11):
            for k, u in enumerate(range(u0 + 1, u1, 3)):
                col = st[(k + z) % 7]
                f.box(u, z + 1, u + 1, z + 3, -3, -2, col)
                f.box(u, z + 4, u, z + 4, -3, -3, col) if z < 11 else None
        for u in range(u0 + 2, u1, 4):
            f.box(u, 12, u, 14, -3, -3, c("stock_yellow"))
    # interior
    sk = stock(b)
    b.shelf(2, 3, 4, 50, 2, 16, c("wood"), sk, axis="y")
    b.shelf(14, 4, 20, 6, 2, 10, c("wood"), sk, axis="x")
    b.shelf(14, 40, 20, 42, 2, 10, c("wood"), sk, axis="x")
    b.counter(26, 6, 29, 26, 2, c("teal"), c("counter_top"), h=6)
    b.box(10, 28, 2, 10, 28, 12, c("steel"))
    for k, z in enumerate(range(5, 12, 2)):
        b.box(9, 27, z, 11, 29, z, st[k % 7])
    b.box(8, 28, 2, 12, 30, 2, c("wood_dk"))
    # giant bucket and spade on the roof
    for z in range(28, 40):
        r = 4.5 + (z - 28) * 2.0 / 11.0
        b.disc(28, 14, z, r, c("red") if z < 37 else c("yellow"), r_in=r - 2)
    b.disc(28, 14, 28, 4.5, c("red"), z1=29)
    b.box(29, 36, 28, 33, 41, 33, c("yellow"))                  # spade blade (stands on the roof)
    b.box(29, 38, 34, 30, 39, 37, c("wood_lt"))                 # shaft
    b.box(29, 36, 38, 30, 41, 39, c("wood_dk"))                 # D-grip
    return b.save("building", 0, 280000, notes="Seaside souvenir shop, striped awning, racks out front (attached), giant bucket and spade on the roof. Awning and racks protrude 7.")


def lighthouse():
    b = B("lighthouse", 34, 34, 134)
    c = b.c
    cx = cy = 17.0
    red, wh = c("red"), c("white")
    b.disc(cx, cy, 0, 17, c("concrete_lt"), z1=1)
    b.disc(cx, cy, 2, 15.5, c("stone_dark"), z1=3, r_in=None)
    Z0, Z1 = 4, 105

    def rt(z):
        return 13.5 - (z - Z0) * 5.5 / (Z1 - Z0)
    for z in range(Z0, Z1 + 1):
        r = rt(z)
        col = red if ((z - Z0) // 12) % 2 == 0 else wh
        if z < Z0 + 3:
            col = c("stone_dark")
        b.disc(cx, cy, z, r, col, r_in=r - 2)
    for zf in (4, 26, 48, 70, 92):
        b.disc(cx, cy, zf, rt(zf) - 1.5, c("wood_floor"), z1=zf + 1)
    # door on +X
    for x in range(26, 34):
        for y in range(14, 21):
            for z in range(4, 17):
                if abs(y - 17.5) < 3.0 and (z <= 13 or abs(y - 17.5) < 2.0):
                    if b.g.a[x, y, z] in (red, wh, c("stone_dark")):
                        b.g.a[x, y, z] = 0
    b.box(29, 14, 4, 31, 14, 16, c("brass")) if False else None
    for z in range(4, 17):
        for y in (14, 20):
            if z <= 14 or y == 14 or y == 20:
                pass
    f = b.face("+x", 3, 12, 22)
    # inner ladder column
    b.box(16, 16, 6, 17, 17, 100, c("steel")) if False else None
    for z in range(6, 100, 2):
        b.box(12, 16, z, 12, 18, z, c("steel"))
    b.box(12, 16, 6, 12, 16, 100, c("steel")); b.box(12, 18, 6, 12, 18, 100, c("steel"))
    # slit windows (spiral-ish) on +X
    for z in (30, 52, 74, 96):
        for x in range(0, 34):
            for y in (16, 17):
                if b.g.a[x, y, z] in (red, wh) and x > 17:
                    for zz in (z, z + 1, z + 2):
                        b.g.a[x, y, zz] = c("glass")
    # gallery
    zg = 106
    b.disc(cx, cy, zg, 11.5, c("iron"), z1=zg + 1)
    b.disc(cx, cy, zg + 2, 7.5, c("wood_floor"), z1=zg + 2, mode="empty") if False else None
    zr = zg + 4
    X, Y = np.ogrid[0:34, 0:34]
    d2 = (X + 0.5 - cx) ** 2 + (Y + 0.5 - cy) ** 2
    ringm = (d2 <= 11.4 ** 2) & (d2 > 10.0 ** 2)
    for z in (zg + 2, zg + 3):
        sub = b.g.a[:, :, z]
        post = ringm & (((np.arange(34)[:, None] + np.arange(34)[None, :]) % 2) == 0)
        sub[post] = c("iron")
    b.g.a[:, :, zg + 4][ringm] = c("iron")
    # lantern room
    zl0, zl1 = zg + 2, zg + 15
    for z in range(zl0, zl1 + 1):
        r = 6.2
        b.disc(cx, cy, z, r, c("sign_yellow"), r_in=r - 2)
    ang = np.arctan2(Y + 0.5 - cy, X + 0.5 - cx)
    pil = ((((ang + math.pi) / (math.pi / 4)) % 1.0) < 0.22) | ((((ang + math.pi) / (math.pi / 4)) % 1.0) > 0.78)
    ringl = (d2 <= 6.2 ** 2) & (d2 > 4.2 ** 2)
    for z in range(zl0, zl1 + 1):
        sub = b.g.a[:, :, z]
        sub[ringl & pil] = c("iron")
    b.disc(cx, cy, zl0, 6.8, c("iron"), z1=zl0 + 1)
    b.disc(cx, cy, zl1 - 1, 6.8, c("iron"), z1=zl1)
    # lamp and lens
    for z in range(zl0 + 2, zl1 - 1):
        b.disc(cx, cy, z, 2.0, c("chrome"))
    b.disc(cx, cy, zl0 + 2, 5.0, c("brass"), r_in=None, z1=zl0 + 2) if False else None
    # roof dome
    for k in range(0, 9):
        r = 7.0 * math.sqrt(max(0.0, 1 - (k / 9.0) ** 2))
        r = max(r, 1.2)
        z = zl1 + 1 + k
        b.disc(cx, cy, z, r, red if k < 8 else c("brass"), r_in=(r - 2) if r > 4.0 else None)
    b.box(16, 16, zl1 + 10, 17, 17, 133, c("iron"))
    b.box(16, 16, 131, 17, 17, 133, c("brass"))
    # interior bits: crates and a table at ground level
    b.box(8, 12, 4, 12, 16, 7, c("wood")); b.box(8, 19, 4, 11, 22, 6, c("cargo") if False else c("stock_brown"))
    b.table(21, 22, 4, 5, 5, c("wood_lt"), c("wood_dk"), h=5)
    return b.save("building", 0, 700000, notes="Lighthouse: red/white bands, glowing lantern room, gallery rail. Door on +X.")


def build():
    out = []
    for fn in (clock_tower, pier_entrance, helter_skelter, souvenir_shop, lighthouse):
        r = fn()
        print("built", r["name"], r["size"], r["voxels"])
        out.append(r)
    return out
