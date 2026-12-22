"""Village part 2: church, market cross, barn, hedge, dry-stone wall, bridge parapet."""
import sys
import os
import math
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from bld import B, distribute, grounded_check
from models.vcommon import (col, hv, pitched, pitched_x, gable_fill, fill_wall, recolour_walls,
                            diamond_window, arch_window, octagon_d, stone_pick_factory)


# ================================================================== hedge and walls
def village_hedge():
    b = B("village_hedge", 10, 134, 14)
    c = lambda k: col(b, k)
    leaf = [c("leaf1"), c("leaf2"), c("leaf3"), c("leaf4"), c("leaf1"), c("leaf3")]
    g = b.g.a
    for y in range(134):
        n = (0.9 * math.sin(y * 0.23) + 0.7 * math.sin(y * 0.61 + 1.3) + 0.5 * math.sin(y * 1.37 + 0.4)) / 2.1
        for x in range(10):
            dx = abs(x - 4.5)
            top = 10.0 + 2.4 * n + 0.9 * (hv(x, y, 2, 3) - 1) - 0.09 * dx * dx
            ti = int(round(top))
            ti = min(ti, 12)
            # body
            for z in range(4, ti + 1):
                if x in (0, 9) and (z > ti - 1 or z < 6 or hv(x, y, z, 3) != 0):
                    continue
                if x in (1, 8) and hv(x, y, z + 7, 5) == 0:
                    continue
                g[x, y, z] = leaf[hv(x, y, z, len(leaf))]
    # tall tufts break the line, reaching the top row
    for y in range(3, 134, 17):
        for x in range(3, 7):
            for z in range(9, 14):
                if hv(x, y + z, 3, 4) != 0:
                    g[x, y + (x % 2), z] = leaf[hv(x, y, z, len(leaf))]
    # woody stems and lower twigs
    stem, stem_lt = c("stem"), c("oak_dk")
    for y0 in range(1, 134, 5):
        y = min(y0 + hv(y0, 0, 7, 2), 132)
        for x0 in (3, 5):
            xx = x0 + hv(y0, x0, 3, 2) - 0
            for z in range(0, 5):
                g[xx, y, z] = stem if z < 4 else stem_lt
                g[xx + 1, y + 1, z] = stem
        # twigs reaching the edge
        for k in range(1, 4):
            g[3 - k // 2, y, 3 + (k % 2)] = stem if hv(y, k, 1, 2) else leaf[2]
            g[6 + k // 2, y + 1, 3 + (k % 2)] = stem
    for y in range(134):
        for x in (2, 3, 4, 5, 6, 7):
            if g[x, y, 3] == 0 and hv(x, y, 8, 5) < 2:
                g[x, y, 3] = leaf[2]
            if g[x, y, 2] == 0 and hv(x, y, 9, 4) == 0 and 3 <= x <= 6:
                g[x, y, 2] = leaf[2]
    # make sure both outer faces are touched and base leaves low on the edges
    for y in range(0, 134, 9):
        g[0, y, 5] = leaf[0]; g[9, y + 2, 5] = leaf[1]
        g[1, y, 4] = leaf[2]; g[8, y, 4] = leaf[2]
    # hawthorn blossom and bramble
    for y in range(134):
        for x in range(10):
            for z in range(4, 14):
                if g[x, y, z] and (x in (0, 1, 8, 9) or z >= 10 or g[x, y, min(13, z + 1)] == 0):
                    if hv(x, y, z, 23) == 0:
                        g[x, y, z] = c("blossom")
    for yc, side in ((18, 0), (54, 9), (92, 0), (118, 9)):
        for dy in range(-3, 4):
            for z in range(4, 9):
                if hv(yc + dy, z, 5, 3) != 0:
                    xx = 0 if side == 0 else 9
                    g[xx, yc + dy, z] = c("bramble") if hv(yc + dy, z, 6, 4) else c("berry")
                    xx2 = 1 if side == 0 else 8
                    if g[xx2, yc + dy, z]:
                        g[xx2, yc + dy, z] = c("bramble")
    bad, where = grounded_check(b.g)
    for p in where:
        g[p[0], p[1], p[2]] = 0
    return b.save("building", 0, 6000, notes="Hedgerow 20 m, identical on both sides. Hawthorn blossom and bramble patches.")


def village_wall():
    b = B("village_wall", 4, 134, 8)
    c = lambda k: col(b, k)
    st = [c("ds1"), c("ds2"), c("ds3"), c("ds1")]
    gap = c("dsgap")
    g = b.g.a
    for crs, (z0, z1) in enumerate(((0, 1), (2, 3), (4, 5))):
        y = -(hv(crs, 1, 1, 6))
        bid = 0
        while y < 134:
            w = 4 + hv(y + 7, crs, 2, 5)
            for yy in range(max(0, y), min(134, y + w)):
                for x in range(4):
                    for z in range(z0, z1 + 1):
                        col_ = st[hv(bid, crs, x // 2, len(st))] if True else 0
                        edge = (yy == y) or (yy == y + w - 1)
                        face = x in (0, 3)
                        if face and edge and hv(yy, z, 3, 3) == 0:
                            col_ = gap
                        elif face and z == z0 and hv(yy, crs, 4, 8) == 0:
                            col_ = gap
                        g[x, yy, z] = col_
            y += w
            bid += 1
    # coping stones set on edge
    y = 0
    bid = 0
    while y < 134:
        w = 3 + hv(y, 5, 8, 2)
        for yy in range(y, min(134, y + w)):
            for x in range(4):
                for z in (6, 7):
                    cc = [c("gstone_lt"), c("ds3"), c("gstone_lt")][hv(bid, 2, 1, 3)]
                    if yy == y + w - 1 and w == 4 and hv(bid, 2, 2, 2):
                        cc = gap
                    if z == 7 and x in (0, 3) and hv(yy, x, 6, 5) == 0:
                        cc = c("moss")
                    g[x, yy, z] = cc
        y += w
        bid += 1
    return b.save("building", 0, 5000, notes="Dry-stone wall 20 m, coping stones along the top.")


def village_bridge_parapet():
    b = B("village_bridge_parapet", 6, 106, 10)
    c = lambda k: col(b, k)
    pick = stone_pick_factory(b, ["gstone", "gstone_warm", "gstone_lt", "gstone_dk", "gstone"], "gstone_dk", 2, 5)
    g = b.g.a
    for y in range(106):
        pier = y < 8 or y >= 98
        for x in range(6):
            if pier:
                for z in range(0, 8):
                    g[x, y, z] = pick(x, y, z)
            elif 1 <= x <= 4:
                for z in range(0, 7):
                    g[x, y, z] = pick(x, y, z)
        # coping row on the wall
        if not pier:
            for x in range(1, 5):
                g[x, y, 7] = c("gstone_lt") if (y % 6) else c("gstone_dk")
        else:
            for x in range(6):
                g[x, y, 8] = c("gstone_lt")
            if 1 <= (y if y < 8 else y - 98) <= 6:
                for x in range(1, 5):
                    g[x, y, 9] = c("gstone_lt")
    for y in range(0, 106):
        for x in range(6):
            for z in range(0, 3):
                if g[x, y, z] and hv(x, y, z + 11, 6) == 0:
                    g[x, y, z] = c("moss")
    return b.save("building", 0, 40000, notes="Stone bridge parapet 16 m with a pier each end. Wall 4 deep x 8 high, piers 6 x 10.")



# ================================================================== market cross (buttercross)
def village_cross():
    b = B("village_cross", 46, 46, 60)
    c = lambda k: col(b, k)
    g = b.g.a
    sx = 46
    N = 23.0
    def cx(x): return x + 0.5 - N
    # stepped octagonal base
    for apo, z0, z1, ck in ((23.0, 0, 1, "gstone_dk"), (20.5, 2, 3, "gstone"), (18.0, 4, 5, "gstone_warm")):
        for x in range(sx):
            for y in range(sx):
                dx, dy = cx(x), cx(y)
                ax, ay = abs(dx), abs(dy)
                if ax <= apo and ay <= apo and ax + ay <= apo * math.sqrt(2.0):
                    for z in range(z0, z1 + 1):
                        g[x, y, z] = c(ck) if hv(x // 2, y // 2, z, 9) else c("gstone_lt")
    # pillar placement: base pillar offsets (13.5, 5.5) and swaps / mirrors, as cell indices
    base = [(36, 28), (28, 36)]
    pillars = set()
    for (px, py) in base:
        for (a, bb) in ((px, py), (45 - px, py), (px, 45 - py), (45 - px, 45 - py)):
            pillars.add((a, bb))
    pillars = sorted(pillars)
    assert len(pillars) == 8
    for (px, py) in pillars:
        g[px - 2:px + 3, py - 2:py + 3, 6:8] = c("gstone_dk")          # plinth
        g[px - 1:px + 2, py - 1:py + 2, 8:26] = c("gstone_warm")        # shaft
        for z in range(8, 26, 3):
            g[px - 1:px + 2, py - 1:py + 2, z] = c("gstone")
        g[px - 2:px + 3, py - 2:py + 3, 26:28] = c("gstone_lt")         # capital
    # arches between neighbouring pillars (ordered round the octagon)
    ang = lambda p: math.atan2(p[1] + 0.5 - N, p[0] + 0.5 - N)
    ring = sorted(pillars, key=ang)
    for k in range(8):
        P1, P2 = ring[k], ring[(k + 1) % 8]
        mx, my = (P1[0] + P2[0]) / 2.0 + 0.5, (P1[1] + P2[1]) / 2.0 + 0.5
        tx, ty = P2[0] - P1[0], P2[1] - P1[1]
        Lc = math.hypot(tx, ty)
        tx, ty = tx / Lc, ty / Lc
        nx, ny = -ty, tx
        r = Lc / 2.0 - 1.9
        for x in range(sx):
            for y in range(sx):
                px_, py_ = x + 0.5 - mx, y + 0.5 - my
                s = px_ * tx + py_ * ty
                n = px_ * nx + py_ * ny
                if abs(n) <= 1.0 and abs(s) <= Lc / 2.0:
                    for z in range(20, 28):
                        if (z + 0.5 - 20.0) > 1.2 * math.sqrt(max(0.0, r * r - s * s)):
                            g[x, y, z] = c("gstone_lt") if z >= 26 or abs(abs(s) - r) < 1.2 else c("gstone")
    # central shaft
    g[21:25, 21:25, 6:8] = c("gstone_dk")
    g[21:25, 21:25, 8:30] = c("gstone_warm")
    for z in range(8, 30, 4):
        g[21:25, 21:25, z] = c("gstone")
    # cornice ring and roof wall plate
    for x in range(sx):
        for y in range(sx):
            d = octagon_d(cx(x), cx(y))
            if 11.5 <= d <= 15.4:
                g[x, y, 28] = c("gstone_lt")
            if 12.3 <= d <= 14.5:
                g[x, y, 29] = c("gstone_warm")
    # stone-slate pyramid roof
    A, slope, zb = 17.5, 0.9, 30
    def hz(d):
        return int((A - max(d, 3.0)) * slope)
    for x in range(sx):
        for y in range(sx):
            dx, dy = cx(x), cx(y)
            d = octagon_d(dx, dy)
            if d <= A:
                bot = zb + hz(d)
                for z in range(bot, bot + 3):
                    row = (int(d * 1.0) + (1 if hv(int(d), x + y, 1, 3) == 0 else 0)) % 2
                    g[x, y, z] = c("stoneslate") if row == 0 else c("stoneslate_lt")
                    if hv(x, y, z, 11) == 0:
                        g[x, y, z] = c("stoneslate_dk")
                if (d >= 12.3 and d <= 14.5) or d < 3.0:
                    for z in range(30, bot):
                        g[x, y, z] = c("oak_dk")
                # eaves edge
                if d > A - 1.0:
                    g[x, y, bot] = c("stoneslate_dk")
    # hip ribs from the apex to the eight roof corners
    for x in range(sx):
        for y in range(sx):
            dx, dy = cx(x), cx(y)
            ax, ay = abs(dx), abs(dy)
            d = octagon_d(dx, dy)
            if 3.0 <= d <= A:
                hip = abs(ay - 0.4142 * ax) < 0.75 or abs(ax - 0.4142 * ay) < 0.75
                if hip:
                    z = zb + hz(d) + 3
                    if z < 56:
                        g[x, y, z] = c("stoneslate_dk")
    # open lantern, gilded ball, weathervane
    zt = zb + hz(0.0) + 2
    gold = c("gold")
    for px_ in (21, 24):
        for py_ in (21, 24):
            g[px_, py_, zt + 1:zt + 6] = c("gstone_lt")
    g[20:26, 20:26, zt + 6] = c("gstone_dk")
    g[21:25, 21:25, zt + 7] = c("stoneslate")
    g[22:24, 22:24, zt + 8] = c("stoneslate_dk")
    g[22:24, 22:24, zt + 2:zt + 6] = gold
    zc = zt + 10.6
    for x in range(20, 26):
        for y in range(20, 26):
            for z in range(zt + 8, zt + 14):
                if (x + .5 - 23) ** 2 + (y + .5 - 23) ** 2 + (z + .5 - zc) ** 2 <= 2.0 ** 2:
                    g[x, y, z] = gold
    ztop = int(zc + 2.0)
    g[22:24, 22:24, ztop:60] = c("iron")
    g[19:27, 22:24, 58] = c("iron")
    g[26:28, 22:24, 58:60] = c("iron")
    g[19, 22:24, 59] = c("iron")
    return b.save("building", 0, 650000, notes="Octagonal open market cross. Eight pillars with arches, see-through between them. Slate pyramid roof, lantern, gilded ball, weathervane.")


# ================================================================== barn
def village_barn():
    b = B("village_barn", 60, 106, 60)
    c = lambda k: col(b, k)
    X0, X1, Y0, Y1 = 3, 56, 2, 103
    board_cols = [c("tar"), c("tar"), c("tar_lt"), c("tar")]
    def board(x, y, z):
        u = x + y
        v = u % 4
        if z % 11 == 0:
            return c("tar_lt")
        return c("tar_lt") if v == 0 and hv(u // 4, z // 6, 0, 3) == 0 else (board_cols[v] if hv(u, z // 5, 1, 9) else c("tar_lt"))
    plinth = stone_pick_factory(b, ["gstone_warm", "gstone", "gstone_dk", "gstone_warm"], "gstone_dk", 3, 6)
    b.shell(X0, Y0, X1, Y1, 0, 36, c("tar"), slabs=[], floorc=c("path"), roofc=None, skin=c("oak"))
    recolour_walls(b, X0, Y0, 6, X1, Y1, 36, board)
    recolour_walls(b, X0, Y0, 0, X1, Y1, 5, plinth)
    b.box(X0 + 2, Y0 + 2, 0, X1 - 2, Y1 - 2, 1, c("path"))
    def corr(x, y, z):
        base = c("corr") if (y % 2 == 0) else c("corr_lt")
        if hv(x // 3, y // 5, z, 40) == 0:
            return c("bramble") if False else c("brick_brown")
        return base
    slope = 0.8
    bottom = pitched(b, 0, 59, 0, 105, 34, 3, slope, corr, end_round=0)
    gable_fill(b, X0, X1, Y0, Y1, 37, bottom, 2, board)
    # roof timbers: eave edge
    b.box(0, 0, 34, 0, 105, 34, c("corr_lt"))
    b.box(59, 0, 34, 59, 105, 34, c("corr_lt"))
    # front (+X) with big doors, sliding
    f = b.face("+x", 3)
    f.carve(38, 6, 67, 33, 0, 1)
    f.box(36, 6, 36, 34, -1, 1, c("oak_dk")); f.box(69, 6, 69, 34, -1, 1, c("oak_dk"))
    f.box(36, 34, 69, 35, -1, 1, c("oak_dk"))
    f.box(36, 5, 69, 5, 0, 0, c("gstone_lt"))
    # rail and the two leaves
    f.box(36, 34, 86, 34, -2, -2, c("iron"))
    for (u0, u1) in ((38, 52), (68, 82)):
        f.box(u0, 6, u1, 32, -1, -1, c("tar_lt"))
        for u in range(u0, u1 + 1, 3):
            f.box(u, 6, u, 32, -1, -1, c("tar"))
        f.box(u0, 6, u1, 7, -1, -1, c("oak_dk")); f.box(u0, 31, u1, 32, -1, -1, c("oak_dk"))
        f.box(u0, 19, u1, 19, -1, -1, c("oak_dk"))
        for k in range(0, 12):
            f.at(u0 + 1 + k, 8 + k, -2, c("oak_dk")); f.at(u1 - 1 - k, 8 + k, -2, c("oak_dk"))
        for u in (u0 + 3, u1 - 3):
            f.box(u, 33, u, 33, -2, -1, c("iron"))
    # hayloft hatch up in the gable end and vents
    for sd in ("-y", "+y"):
        fs = b.face(sd, 2, 3, 56) if sd == "-y" else b.face(sd, 2, 3, 56)
        fs.box(26, 40, 29, 47, 0, 1, 0)
        fs.box(26, 40, 29, 47, 0, 1, c("tar_lt"))
        fs.box(27, 41, 28, 46, 0, 1, 0)
        fs.box(27, 41, 28, 41, 0, 1, c("hay"))
        fs.box(26, 40, 29, 40, -1, -1, c("oak_dk")); fs.box(26, 47, 29, 47, -1, -1, c("oak_dk"))
        fs.box(26, 40, 26, 47, -1, -1, c("oak_dk")); fs.box(29, 40, 29, 47, -1, -1, c("oak_dk"))
    # side wall vents
    for sd in ("-x",):
        fr = b.face("-x", X0, Y0, Y1)
        for u in range(8, 100, 14):
            fr.box(u, 22, u + 1, 28, 0, 1, c("tar_lt"))
            fr.box(u, 24, u, 27, 0, 1, 0) if False else None
    # interior: hay loft, bales, tractor-free
    b.box(5, 4, 24, 22, 101, 25, c("oak_dk"))
    for y in range(4, 102, 12):
        b.box(5, y, 2, 6, y + 1, 23, c("oak_dk"))
        b.box(22, y, 2, 23, y + 1, 23, c("oak_dk"))
    for (x, y, nz) in ((6, 6, 3), (14, 6, 3), (6, 18, 3), (6, 30, 2), (14, 30, 3), (6, 80, 3), (14, 80, 3), (6, 92, 3)):
        for k in range(nz):
            b.box(x, y, 26 + k * 4, x + 6, y + 9, 29 + k * 4, c("hay") if (k + y) % 2 else c("hay_dk"))
    for (x, y, w, d, nz) in ((26, 52, 8, 12, 5), (36, 58, 8, 10, 4), (26, 70, 8, 10, 3), (26, 34, 8, 12, 4), (36, 40, 8, 10, 3)):
        for k in range(nz):
            for xx in range(x, x + w, 4):
                b.box(xx, y + (k % 2) * 2, 2 + k * 4, xx + 3, y + d - 1 - (k % 2) * 2, 5 + k * 4,
                      c("hay") if (k + xx) % 2 else c("hay_dk"))
    # loose hay heap by the doors, straw floor
    for x in range(30, 52):
        for y in range(48, 76):
            h = int(5 - 0.5 * (abs(x - 40) + abs(y - 62) * 0.4))
            if h > 0:
                b.box(x, y, 2, x, y, 1 + h, c("hay") if hv(x, y, 1, 3) else c("hay_dk"))
    b.box(40, 10, 2, 46, 22, 6, c("oak"))
    return b.save("building", 0, 260000, notes="Farm barn, tarred boards on stone plinth, sliding doors on +X, corrugated roof, hay inside.")



# ================================================================== parish church
def village_church():
    b = B("village_church", 74, 174, 130)
    c = lambda k: col(b, k)
    g = b.g.a
    pick = stone_pick_factory(b, ["gstone", "gstone_lt", "gstone", "gstone_warm", "gstone_dk", "gstone"], "gstone_dk", 4, 7)
    sg = [c("sg_red"), c("sg_blue"), c("sg_yellow"), c("sg_green"), c("sg_blue"), c("sg_purple")]
    lead, stone_lt = c("lead"), c("gstone_lt")
    def slate(x, y, z):
        v = hv((y + (z % 2) * 2) // 3, z, 7, 6)
        return [c("slate"), c("slate_dk"), c("slate"), c("slate_blue"), c("slate"), c("slate_dk")][v]
    ridge_c = lambda x, y, z: c("slate_dk")
    # ---------------- solid masses
    NX0, NX1, NY0, NY1, NZ = 17, 56, 32, 139, 40        # nave
    CX0, CX1, CY0, CY1, CZ = 24, 49, 0, 33, 29           # chancel
    TX0, TX1, TY0, TY1 = 20, 53, 140, 173                # tower
    PX0, PX1, PY0, PY1, PZ = 57, 73, 69, 93, 22          # porch
    for (x0, x1, y0, y1, z1) in ((NX0, NX1, NY0, NY1, NZ), (CX0, CX1, CY0, CY1, CZ),
                                 (TX0, TX1, TY0, TY1, 117), (PX0, PX1, PY0, PY1, PZ)):
        b.box(x0, y0, 0, x1, y1, z1, c("gstone"))
        recolour_walls(b, x0, y0, 0, x1, y1, z1, pick, t=3)
    # plinth course round everything
    for (x0, x1, y0, y1, z1) in ((NX0, NX1, NY0, NY1, 0), (CX0, CX1, CY0, CY1, 0), (TX0, TX1, TY0, TY1, 0)):
        recolour_walls(b, x0, y0, 0, x1, y1, 3, lambda x, y, z: c("gstone_dk") if z < 2 else c("gstone_warm"), t=1)
    # ---------------- interiors
    def carve(x0, y0, z0, x1, y1, z1):
        b.box(x0, y0, z0, x1, y1, z1, 0)
    carve(NX0 + 2, NY0 + 2, 2, NX1 - 2, NY1 - 2, NZ)          # nave
    carve(CX0 + 2, CY0 + 2, 2, CX1 - 2, CY1, CZ)              # chancel (opens into the nave)
    carve(TX0 + 3, TY0 + 3, 2, TX1 - 3, TY1 - 3, 117)         # tower
    carve(PX0, PY0 + 2, 2, PX1 - 2, PY1 - 2, PZ)              # porch
    # floors: stone flags
    for x in range(0, 74):
        for y in range(0, 174):
            for z in (0, 1):
                if g[x, y, z] and (g[x, y, z + 1] == 0 or z == 0):
                    pass
    for (x0, y0, x1, y1) in ((NX0 + 2, NY0 + 2, NX1 - 2, NY1 - 2), (CX0 + 2, CY0 + 2, CX1 - 2, CY1),
                             (TX0 + 3, TY0 + 3, TX1 - 3, TY1 - 3), (PX0, PY0 + 2, PX1 - 2, PY1 - 2)):
        for x in range(x0, x1 + 1):
            for y in range(y0, y1 + 1):
                g[x, y, 0:2] = c("gstone_lt") if (x // 3 + y // 3) % 2 else c("gstone_warm")
    # chancel arch into the nave, tower arch
    def pointed(x0, x1, y0, y1, z0, hs, axis):
        w = x1 - x0 + 1 if axis == "x" else y1 - y0 + 1
        for i in range(w):
            top = z0 + hs + min(i, w - 1 - i)
            if axis == "x":
                b.box(x0 + i, y0, z0, x0 + i, y1, top, 0)
            else:
                b.box(x0, y0 + i, z0, x1, y0 + i, top, 0)
    pointed(28, 45, 32, 33, 2, 18, "x")                       # chancel arch
    pointed(29, 44, 138, 142, 2, 20, "x")                     # tower arch to the nave
    pointed(PX0 - 2, PX0 - 1 + 0, 76, 86, 2, 14, "y")         # door from porch to nave (x 55..56)
    pointed(NX1 - 1, NX1, 76, 86, 2, 14, "y")
    pointed(PX1 - 1, PX1, 76, 86, 2, 14, "y")                 # porch front arch
    # porch door frame / inner door
    for x in (NX1 - 1, NX1):
        for y in range(76, 87):
            for z in range(2, 17):
                pass
    # ---------------- vestry on the -X side of the chancel
    VX0, VX1, VY0, VY1, VZ = 0, 23, 5, 25, 19
    b.box(VX0, VY0, 0, VX1, VY1, VZ, c("gstone"))
    recolour_walls(b, VX0, VY0, 0, VX1, VY1, VZ, pick, t=3)
    carve(VX0 + 2, VY0 + 2, 2, VX1, VY1 - 2, VZ)
    carve(24, 12, 2, 27, 18, 12)
    b.box(2, VY0 + 2, 0, VX1, VY1 - 2, 1, c("gstone_warm"))
    v_bottom = pitched_x(b, VX0, VX1, VY0 - 1, VY1 + 1, 18, 3, 0.9, slate, cap=ridge_c)
    for y in range(VY0, VY1 + 1):
        for z in range(VZ + 1, v_bottom(y)):
            for x in (0, 1):
                g[x, y, z] = pick(x, y, z)
    vf = b.face("-x", 0, 173 - VY1, 173 - VY0)
    arch_window(vf, 173 - (15 + 3), 6, 4, 8, sg, lead, stone_lt, sill=stone_lt)
    vs = b.face("-y", VY0, VX0, VX1)
    arch_window(vs, 9, 6, 4, 8, sg, lead, stone_lt, sill=stone_lt)
    b.box(6, 8, 2, 8, 22, 5, c("oak"))                      # vestry cupboard
    b.table(12, 14, 2, 6, 5, c("wood_lt"), c("oak_dk"), h=5)
    b.box(2, 14, 2, 3, 18, 10, c("oak_dk"))
    # ---------------- roofs
    nave_bottom = pitched(b, 16, 57, NY0, NY1, 40, 3, 1.1, slate, cap=ridge_c)
    gable_fill(b, NX0, NX1, NY0, NY1, 41, nave_bottom, 2, pick)
    ch_bottom = pitched(b, 23, 50, CY0, CY1 - 1, 30, 3, 1.1, slate, cap=ridge_c)
    gable_fill(b, CX0, CX1, CY0, CY1 - 1, 30, ch_bottom, 2, pick)
    pr_bottom = pitched_x(b, 56, 73, PY0 - 1, PY1 + 1, 22, 3, 1.0, slate, cap=ridge_c)
    for y in range(PY0, PY1 + 1):
        for z in range(PZ + 1, pr_bottom(y)):
            for x in (72, 73):
                g[x, y, z] = pick(x, y, z)
    # eaves cornice on the nave walls and string course
    for x0, x1, y0, y1, z in ((NX0, NX1, NY0, NY1, 39),):
        b.box(x0 - 1, y0, z, x0 - 1, y1, z + 1, stone_lt)
        b.box(x1 + 1, y0, z, x1 + 1, y1, z + 1, stone_lt)
    # ---------------- nave windows and buttresses
    fp = b.face("+x", 73 - NX1, NY0, NY1)
    fm = b.face("-x", NX0, 173 - NY1, 173 - NY0)
    def window_u(side, ycentre, w):
        y0 = ycentre - w // 2
        return y0 if side == "+x" else 173 - (y0 + w - 1)
    for ycs, side, f in (((40, 52, 64, 100, 112, 124), "+x", fp), ((40, 52, 64, 76, 88, 100, 112, 124), "-x", fm)):
        for yc in ycs:
            u = window_u(side, yc, 6)
            arch_window(f, u, 9, 6, 17, sg, lead, stone_lt, sill=stone_lt)
    for side, f, ys in (("+x", fp, (34, 46, 58, 106, 118, 130)), ("-x", fm, (34, 46, 58, 70, 82, 94, 106, 118, 130))):
        for yb in ys:
            u0 = yb - 1 if side == "+x" else 173 - (yb + 1)
            f.box(u0, 0, u0 + 2, 18, -3, -1, pick(0, 0, 0)) if False else None
            for z in range(0, 31):
                dd = 3 if z < 20 else (2 if z < 27 else 1)
                for d in range(1, dd + 1):
                    for u in range(u0, u0 + 3):
                        f.at(u, z, -d, pick(u + d, u, z))
    # ---------------- chancel windows
    cf1 = b.face("+x", 73 - CX1, CY0, 30)
    for yc in (8, 20):
        arch_window(cf1, yc, 8, 5, 12, sg, lead, stone_lt, sill=stone_lt)
    ce = b.face("-y", 0, CX0, CX1)
    arch_window(ce, 6, 7, 14, 14, sg, lead, stone_lt, sill=stone_lt)
    # east window high in the nave gable (three lancets), seen above the chancel roof
    ng = b.face("-y", NY0, NX0, NX1)
    arch_window(ng, 34, 47, 4, 9, sg, lead, stone_lt)
    arch_window(ng, 28, 47, 4, 4, sg, lead, stone_lt)
    arch_window(ng, 40, 47, 4, 4, sg, lead, stone_lt)
    # ---------------- porch door and details
    pf = b.face("+x", 0, PY0, PY1)
    for y in range(76, 87):
        pass
    pf2 = b.face("+x", 73 - NX1, 76, 86)
    for u in range(76, 87):
        top = 2 + 14 + min(u - 76, 86 - u)
        pf2.box(u, 2, u, top, 0, 1, c("oak_dk") if (u - 76) % 3 else c("oak"))
    # porch inner bench
    b.box(59, PY0 + 2, 2, 71, PY0 + 3, 3, c("oak"))
    b.box(59, PY1 - 3, 2, 71, PY1 - 2, 3, c("oak"))
    # ---------------- tower
    tf = b.face("+x", 73 - TX1, TY0, TY1)
    tb = b.face("+y", 0, 173 - TX1, 173 - TX0)
    tm = b.face("-x", TX0, 173 - TY1, 173 - TY0)
    # corner buttresses (outer)
    for (bx0, bx1) in ((17, 19), (54, 56)):
        for z in range(0, 62):
            hw = 3 if z < 40 else (2 if z < 56 else 0)
            if hw == 0:
                continue
            for x in range(bx0, bx1 + 1):
                for y in range(173 - hw + 1, 174):
                    g[x, y, z] = pick(x, y, z)
        for z in range(0, 40):
            for x in range(bx0, bx1 + 1):
                for y in range(170, 173 - 2):
                    g[x, y, z] = pick(x, y, z)
    # string courses
    for z in (34, 35, 74, 75, 98, 99):
        for f in (tf, tm):
            f.box(0, z, 173, z, -1, -1, stone_lt) if False else None
    tf_len = (TY0, TY1)
    for z in (36, 70, 96):
        tf.box(TY0, z, TY1, z, -1, -1, stone_lt)
        tm.box(173 - TY1, z, 173 - TY0, z, -1, -1, stone_lt)
        tb.box(173 - TX1, z, 173 - TX0, z, -1, -1, stone_lt)
    # lancets low down, louvred belfry openings, clock
    for f, ulo, uhi in ((tf, TY0, TY1), (tm, 173 - TY1, 173 - TY0)):
        arch_window(f, (ulo + uhi) // 2 - 1, 20, 3, 10, sg, lead, stone_lt)
        for u in ((ulo + uhi) // 2 - 9, (ulo + uhi) // 2 + 4):
            arch_window(f, u, 100, 5, 12, [c("dark_metal"), c("steel")], c("iron"), stone_lt, sill=stone_lt)
    arch_window(tb, (173 - TX1 + 173 - TX0) // 2 - 1, 20, 3, 10, sg, lead, stone_lt)
    for u in ((173 - TX1 + 173 - TX0) // 2 - 9, (173 - TX1 + 173 - TX0) // 2 + 4):
        arch_window(tb, u, 100, 5, 12, [c("dark_metal"), c("steel")], c("iron"), stone_lt, sill=stone_lt)
    uc = (TY0 + TY1) // 2
    tf.disc(uc + 0.5, 84.5, 9.3, -1, -1, stone_lt)
    tf.disc(uc + 0.5, 84.5, 8.0, -1, -1, c("clockface"))
    for (du, dz) in ((0, 7), (0, -7), (7, 0), (-7, 0)):
        tf.at(uc + du, 84 + dz, -1, c("black"))
    for k in range(0, 5):
        tf.at(uc, 84 + k, -2, c("black"))
    for k in range(1, 6):
        tf.at(uc + k, 84, -2, c("black"))
    tf.at(uc, 84, -2, c("brass"))
    # corbel / battlement parapet
    PT = 118
    carve(TX0 + 3, TY0 + 3, 116, TX1 - 3, TY1 - 3, 117)
    b.box(TX0 + 3, TY0 + 3, 114, TX1 - 3, TY1 - 3, 115, c("slate_dk"))   # leaded roof floor
    for x in range(TX0, TX1 + 1):
        for y in range(TY0, TY1 + 1):
            edge = (x <= TX0 + 2 or x >= TX1 - 2 or y <= TY0 + 2 or y >= TY1 - 2)
            if edge:
                for z in range(118, 123):
                    g[x, y, z] = pick(x, y, z)
                u = x + y
                if (u % 5) < 3:
                    for z in range(123, 127):
                        g[x, y, z] = c("gstone") if hv(x, y, z, 4) else c("gstone_lt")
    # corner pinnacles
    for (px, py) in ((TX0, TY0), (TX1 - 3, TY0), (TX0, TY1 - 3), (TX1 - 3, TY1 - 3)):
        b.box(px, py, 118, px + 3, py + 3, 127, c("gstone"))
        b.box(px + 1, py + 1, 128, px + 2, py + 2, 128, stone_lt)
        b.box(px + 1, py + 1, 129, px + 2, py + 2, 129, c("gstone_dk"))
    # lead flat roof, central stair turret, weathervane
    b.box(32, 150, 116, 41, 163, 117, c("slate_dk"))
    b.box(34, 153, 118, 39, 160, 123, c("gstone"))
    b.box(35, 154, 124, 38, 159, 125, c("slate_dk"))
    b.box(36, 156, 126, 37, 157, 128, c("iron"))
    b.box(36, 154, 129, 37, 159, 129, c("gold"))
    b.box(36, 159, 128, 37, 160, 128, c("gold"))
    b.box(36, 154, 128, 37, 155, 128, c("gold"))
    # tower interior floors and a bell
    for zf in (40, 78, 94):
        b.box(TX0 + 3, TY0 + 3, zf, TX1 - 3, TY1 - 3, zf + 1, c("wood_floor"))
        b.box(TX0 + 3, TY0 + 3, zf, TX1 - 3, TY0 + 3, zf + 1, c("oak_dk"))
    b.box(35, 153, 94, 38, 160, 95, c("oak_dk"))
    b.box(28, 155, 108, 45, 158, 109, c("oak_dk"))
    for (x0, x1_) in ((31, 33), (40, 42)):
        b.box(x0, 154, 98, x1_ + 0, 159, 107, c("bell"))
    for k in range(3):
        b.box(31 + 1 - 1, 154, 96 + 0, 33 - 1, 159, 97, c("oak_dk"))
    b.box(34, 156, 90, 34, 156, 107, c("iron"))
    # ---------------- interior furniture: pews, altar, pulpit, font
    wood, wood_d = c("oak"), c("oak_dk")
    for y in list(range(40, 72, 4)) + list(range(96, 136, 4)):
        for (x0, x1_) in ((22, 32), (41, 51)):
            b.box(x0, y, 2, x1_, y + 1, 3, wood)
            b.box(x0, y + 2, 2, x1_, y + 2, 7, wood_d)
            b.box(x0, y, 2, x0, y + 2, 3, wood_d)
            b.box(x1_, y, 2, x1_, y + 2, 3, wood_d)
    for x in range(34, 40):
        for y in range(36, 138):
            b.g.a[x, y, 2] = c("carpet_red")
    b.box(27, 40, 2, 33, 44, 11, wood_d); b.box(26, 39, 12, 34, 45, 13, wood)     # pulpit
    b.box(30, 120, 2, 34, 124, 7, c("gstone_lt")); b.box(29, 119, 8, 35, 125, 9, c("gstone"))   # font
    b.box(26, 2, 2, 47, 28, 3, c("gstone_warm"))                                    # raised chancel floor
    b.box(30, 4, 4, 43, 6, 4, c("gstone_lt"))
    b.box(32, 6, 4, 41, 8, 9, c("linen"))                                           # altar
    b.box(31, 6, 10, 42, 8, 10, c("carpet_red"))
    b.box(36, 7, 11, 37, 7, 17, c("gold")); b.box(34, 7, 15, 39, 7, 15, c("gold"))   # cross
    b.box(33, 7, 11, 33, 7, 13, c("cream")); b.box(40, 7, 11, 40, 7, 13, c("cream"))
    for y in (14, 20, 26):
        b.box(28, y, 4, 29, y + 1, 5, wood_d); b.box(28, y, 6, 28, y + 1, 9, wood_d)
        b.box(44, y, 4, 45, y + 1, 5, wood_d); b.box(45, y, 6, 45, y + 1, 9, wood_d)
    # small cross on the chancel-end gable, ridge detail
    b.box(36, 32, 65, 37, 33, 72, stone_lt)
    b.box(34, 32, 69, 39, 33, 70, stone_lt)
    return b.save("building", 0, 2600000, notes="Parish church. Nave along Y, chancel at -Y end, square tower at +Y end (clock on +X), porch on +X.")


def build():
    return [village_hedge(), village_wall(), village_bridge_parapet(), village_cross(), village_barn(), village_church()]
