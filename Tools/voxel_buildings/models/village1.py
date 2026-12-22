"""Village part 1: three cottages, the pub and the village shop."""
import sys
import os
import math
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from bld import B, distribute
from models.vcommon import (col, hv, pitched, pitched_x, gable_fill, fill_wall, recolour_walls,
                            diamond_window, flowerbed, stone_pick_factory)


def picket_fence(b, y0, y1, x, gap=None, h=4):
    c = lambda k: col(b, k)
    wh, post = c("whitewash"), c("whitewash")
    for y in range(y0, y1 + 1):
        if gap and gap[0] <= y <= gap[1]:
            continue
        if (y - y0) % 4 == 0:
            b.box(x, y, 0, x, y, h, post)
        else:
            b.box(x, y, 0, x, y, h - 1 - (1 if (y - y0) % 4 == 2 else 0), wh)
    for y in range(y0, y1 + 1):
        if gap and gap[0] <= y <= gap[1]:
            continue
        b.box(x, y, 1, x, y, 1, wh)
        b.box(x, y, 3 if h >= 4 else 2, x, y, 3 if h >= 4 else 2, wh)


def front_path(b, x0, x1, y0, y1, colkey="path"):
    b.box(x0, y0, 0, x1, y1, 0, col(b, colkey))
    for x in range(x0, x1 + 1):
        for y in range(y0, y1 + 1):
            if hv(x, y, 1, 5) == 0:
                b.g.a[x, y, 0] = col(b, "pave_dk")


# ================================================================== cottage A: thatch
def cottage_a():
    b = B("village_cottage_a", 50, 60, 50)
    c = lambda k: col(b, k)
    wall = c("whitewash")
    X0, X1, Y0, Y1 = 3, 44, 3, 56
    b.shell(X0, Y0, X1, Y1, 0, 23, wall, slabs=[12], floorc=c("wood_floor"), roofc=None, skin=c("plaster"))
    # stone plinth, slightly shaded wall lower down
    plinth = stone_pick_factory(b, ["stoneslate", "stoneslate_lt", "stoneslate_dk"], "stoneslate_dk", 3, 5)
    recolour_walls(b, X0, Y0, 0, X1, Y1, 2, plinth)
    b.box(X0 + 2, Y0 + 2, 0, X1 - 2, Y1 - 2, 1, c("gstone_warm"))
    # thatch
    def thatch(x, y, z):
        v = hv(y, (x + z) // 2, 0, 9)
        return c("thatch_dk") if v == 0 else (c("thatch_lt") if v < 3 else c("thatch"))
    def ridge(x, y, z):
        return c("thatch_cap") if (y // 3) % 2 == 0 else c("thatch_dk")
    slope = 0.9
    bottom = pitched(b, 0, 47, 0, 59, 20, 5, slope, thatch, rnd=2, end_round=2, cap=ridge)
    gable_fill(b, X0, X1, Y0, Y1, 24, bottom, 2, lambda x, y, z: wall)
    # eyebrow bumps on the front slope
    for yc in (13, 39):
        for x in range(33, 48):
            dd = 47 - x
            topz = 20 + int(dd * slope) + 4
            tx = min(1.0, (dd + 1) / 3.0) * min(1.0, (14 - dd) / 4.0)
            for y in range(yc - 9, yc + 10):
                k = int(round(3.4 * tx * math.sqrt(max(0.0, 1 - ((y - yc) / 9.0) ** 2))))
                for z in range(topz + 1, topz + 1 + k):
                    b.g.a[x, y, z] = thatch(x, y, z)
        # the arch of straw over the window
    # chimney through the ridge (brick, on the left gable)
    b.chimney(21, 6, 2, 46, 6, c("brick_red"), cap=c("brick_red_dk"), pot=c("terracotta"))
    chim = b.g.a
    for z in range(4, 46, 4):
        b.box(21, 6, z, 26, 11, z, c("brick_red_dk"), "solid")
    # ---- front facade
    f = b.face("+x", 5)
    sill = c("stoneslate_lt")
    for u in (9, 36):
        # ground leaded window and upstairs window
        f.window(u, 5, 8, 6, c("glass_lt"), c("wood_dk"), mull=1, transom=3, sill=sill)
        f.window(u, 16, 8, 5, c("glass_lt"), c("wood_dk"), mull=1, transom=2, sill=sill)
        f.box(u - 1, 5, u - 1, 10, -1, -1, c("door_blue"))      # shutters
        f.box(u + 8, 5, u + 8, 10, -1, -1, c("door_blue"))
        f.box(u - 1, 16, u - 1, 20, -1, -1, c("door_blue"))
        f.box(u + 8, 16, u + 8, 20, -1, -1, c("door_blue"))
    f.door(22, 2, 7, 10, c("door_red"), frame=c("wood_dk"))
    f.box(27, 6, 27, 6, -1, -1, c("brass"))
    # little thatched hood over the door, on posts
    f.box(19, 13, 31, 13, -3, 0, c("thatch"))
    f.box(19, 14, 31, 14, -2, 0, c("thatch_lt"))
    f.box(19, 12, 31, 12, -3, -3, c("thatch_dk"))
    for u in (19, 31):
        f.box(u, 1, u, 12, -3, -3, c("wood_dk"))
    # side windows
    for sd in ("+y", "-y"):
        fs = b.face(sd, 3, 3, 56)
        fs.window(24, 5, 8, 6, c("glass_lt"), c("wood_dk"), mull=1, transom=3, sill=sill)
        fs.window(24, 16, 8, 5, c("glass_lt"), c("wood_dk"), mull=1, transom=2, sill=sill)
    # garden: path, beds, fence
    front_path(b, 45, 49, 22, 28)
    front_path(b, 45, 46, 18, 32)
    flowerbed(b, 46, 4, 48, 18, 0, [c("flower_red"), c("flower_yellow"), c("rose_pink"), c("rose")])
    flowerbed(b, 46, 33, 48, 55, 0, [c("flower_red"), c("flower_yellow"), c("rose_pink"), c("lilac")])
    picket_fence(b, 2, 57, 49, gap=(21, 29), h=4)
    # roses beside the door
    for z in range(2, 12):
        for u in (19, 20, 31, 32):
            if hv(u, z, 4, 3) != 0:
                f.at(u, z, -1, c("leaf1") if hv(u, z, 6, 3) else c("leaf2"))
            if hv(u, z, 8, 5) == 0:
                f.at(u, z, -1, c("rose"))
    # ---- interior
    b.box(5, 5, 2, 8, 12, 5, c("wood"))                # dresser
    b.box(21, 14, 2, 26, 16, 3, c("wood_dk"))
    b.sofa(32, 34, 2, 12, 5, c("sofa"), along="y")
    b.table(14, 24, 2, 8, 6, c("wood_lt"), c("wood_dk"), h=4)
    b.chair(10, 24, 2, c("stock_red"), "x+")
    b.chair(24, 26, 2, c("stock_red"), "x-")
    b.box(8, 20, 2, 12, 22, 7, c("brick_red_dk"))     # range / hearth
    b.bed(8, 8, 14, 14, 9, c("wood_dk"), c("bed_pink"), along="y")
    b.box(32, 6, 14, 36, 12, 22, c("wood"))            # wardrobe
    b.box(20, 40, 14, 24, 44, 15, c("carpet_red"))
    return b.save("building", 0, 320000, notes="Thatched cottage, front +X. Thatch with eyebrow dormers, brick chimney through the ridge.")


# ================================================================== cottage B: honey stone
def cottage_b():
    b = B("village_cottage_b", 50, 50, 57)
    c = lambda k: col(b, k)
    X0, X1, Y0, Y1 = 2, 43, 2, 47
    honey = stone_pick_factory(b, ["honey", "honey_lt", "honey_dk", "honey"], "honey_dk", 4, 6)
    b.shell(X0, Y0, X1, Y1, 0, 34, c("honey"), slabs=[16], floorc=c("wood_floor"), roofc=None, skin=c("plaster_yellow"))
    recolour_walls(b, X0, Y0, 0, X1, Y1, 34, honey)
    b.box(X0 + 2, Y0 + 2, 0, X1 - 2, Y1 - 2, 1, c("gstone_warm"))
    # plinth band
    for z in (2, 3):
        recolour_walls(b, X0, Y0, z, X1, Y1, z, lambda x, y, zz: c("stoneslate"))
    # stone-slate roof
    def slate(x, y, z):
        r = z // 2
        v = hv((y + (r % 2) * 2) // 4, r, 3, 5)
        return [c("stoneslate"), c("stoneslate_lt"), c("stoneslate_dk"), c("stoneslate"), c("stoneslate_lt")][v]
    def ridge(x, y, z):
        return c("stoneslate_dk")
    slope = 0.8
    bottom = pitched(b, 0, 45, 0, 49, 33, 3, slope, slate, cap=ridge)
    gable_fill(b, X0, X1, Y0, Y1, 35, bottom, 2, lambda x, y, z: honey(x, y, z))
    # drip-edge: stone verge on gable ends
    # chimney on the gable end
    b.chimney(20, 0, 2, 53, 6, c("brick_brown"), cap=c("stoneslate_lt"), pot=c("terracotta"))
    b.box(20, 0, 2, 25, 1, 53, c("brick_brown"))
    for z in range(5, 53, 4):
        b.box(20, 0, z, 25, 5, z, c("brick_brown_dk"), "solid")
    # facade
    f = b.face("+x", 6)
    sill = c("stoneslate_lt")
    wh = c("whitewash")
    for u in (8, 36):
        f.window(u, 5, 7, 9, c("glass_lt"), wh, mull=2, transom=4, sill=sill, lintel=sill)
        f.window(u, 22, 7, 9, c("glass_lt"), wh, mull=2, transom=4, sill=sill, lintel=sill)
    f.window(21, 24, 7, 9, c("glass_lt"), wh, mull=2, transom=4, sill=sill, lintel=sill)
    f.door(20, 2, 9, 11, c("door_blue"), glass=c("glass_lt"), frame=wh)
    f.box(27, 6, 27, 6, -1, -1, c("brass"))
    # porch over the door
    for u in (17, 30):
        f.box(u, 1, u, 12, -5, -5, wh)
        f.box(u + 1, 1, u + 1, 12, -5, -5, wh)
        f.box(u, 1, u + 1, 1, -5, -5, c("stoneslate"))
    f.box(16, 13, 32, 13, -6, 0, c("wood_dk"))
    bottom_p = pitched_x(b, 44, 49, 16, 33, 14, 2, 0.8, slate, cap=ridge)
    # path and garden
    front_path(b, 44, 49, 17, 32, "pave")
    # roses climbing the front wall
    for z in range(2, 31):
        for u in range(0, 46):
            near = min(abs(u - 24), abs(u - 12), abs(u - 40))
            if near > 7 and u not in (15, 16, 33, 34):
                continue
            if hv(u, z, 2, 4) != 0:
                continue
            if f.get(u, z, 0) == 0:
                continue
            # keep windows clear
            if f.get(u, z, 0) in (c("glass_lt"), c("whitewash")):
                continue
            f.at(u, z, -1, c("leaf1") if hv(u, z, 3, 2) else c("leaf3"))
            if hv(u, z, 7, 4) == 0:
                f.at(u, z, -1, c("rose") if hv(u, z, 11, 2) else c("rose_pink"))
    for u in (9, 12, 15, 38, 41):
        for z in range(2, 7):
            f.at(u, z, -1, c("leaf1"))
        f.at(u, 6, -1, c("rose"))
    # side windows
    for sd in ("+y", "-y"):
        fs = b.face(sd, 2, 2, 47)
        fs.window(18, 5, 7, 9, c("glass_lt"), wh, mull=2, transom=4, sill=sill)
        fs.window(18, 22, 7, 9, c("glass_lt"), wh, mull=2, transom=4, sill=sill)
    # fence + garden
    for y in range(3, 47):
        if 17 <= y <= 32:
            continue
        b.box(49, y, 0, 49, y, 3 + (1 if y % 3 == 0 else 0), c("stoneslate"))
    flowerbed(b, 46, 3, 48, 16, 0, [c("rose"), c("flower_yellow"), c("rose_pink"), c("lilac")])
    flowerbed(b, 46, 33, 48, 46, 0, [c("rose"), c("flower_red"), c("rose_pink"), c("flower_yellow")])
    # interior
    b.sofa(30, 6, 2, 12, 5, c("sofa"), along="y")
    b.table(14, 30, 2, 8, 6, c("wood_lt"), c("wood_dk"), h=4)
    b.chair(12, 30, 2, c("cloth_green"), "x+")
    b.chair(22, 32, 2, c("cloth_green"), "x-")
    b.box(5, 14, 2, 10, 17, 4, c("wood"))
    b.counter(5, 36, 9, 44, 2, c("wood"), c("counter_top"), h=5)
    b.bed(6, 6, 18, 14, 9, c("wood_dk"), c("bed_blue"), along="x")
    b.bed(24, 36, 18, 14, 9, c("wood_dk"), c("bed_pink"), along="x")
    b.box(32, 6, 18, 36, 11, 28, c("wood"))
    b.box(8, 22, 18, 12, 28, 18, c("carpet_blue"))
    return b.save("building", 0, 300000, notes="Honey stone cottage, stone-slate roof, porch, roses. Front +X.")


# ================================================================== cottage C: half-timbered
def sidef(b, sd, wall_y0, wall_y1, x0, x1):
    """Side face (+y or -y) for a wall box spanning x0..x1 whose outer y surfaces are wall_y0 / wall_y1."""
    if sd == "-y":
        return b.face("-y", wall_y0, x0, x1)
    return b.face("+y", b.sy - 1 - wall_y1, b.sx - 1 - x1, b.sx - 1 - x0)


def stud_rows(f, z0, z1, pitch, ulo, uhi, tim, diag=True):
    f.box(ulo, z0, uhi, z0 + 1, -1, -1, tim)
    f.box(ulo, z1 - 1, uhi, z1, -1, -1, tim)
    for u in range(ulo, uhi + 1, pitch):
        f.box(u, z0, u + 1, z1, -1, -1, tim)
    f.box(uhi - 1, z0, uhi, z1, -1, -1, tim)
    mid = (z0 + z1) // 2
    f.box(ulo, mid, uhi, mid, -1, -1, tim)
    if diag:
        for u in range(ulo + 2, uhi - 8, pitch * 2):
            for k in range(0, 5):
                f.at(u + 1 + k, mid + 1 + k, -1, tim)
                f.at(u + pitch * 2 - 1 - k, mid + 1 + k, -1, tim)


def cottage_c():
    b = B("village_cottage_c", 50, 56, 60)
    c = lambda k: col(b, k)
    wh, tim = c("whitewash"), c("timber")
    GX0, GX1, GY0, GY1 = 3, 41, 3, 52
    UX0, UX1, UY0, UY1 = 2, 45, 1, 54
    b.shell(GX0, GY0, GX1, GY1, 0, 19, wh, slabs=[], floorc=c("wood_floor"), roofc=None, skin=c("plaster"))
    b.box(GX0 + 2, GY0 + 2, 0, GX1 - 2, GY1 - 2, 1, c("gstone_warm"))
    plinth = stone_pick_factory(b, ["gstone", "gstone_warm", "gstone_dk"], "gstone_dk", 3, 5)
    recolour_walls(b, GX0, GY0, 0, GX1, GY1, 3, plinth)
    b.shell(UX0, UY0, UX1, UY1, 20, 37, wh, slabs=[], floorc=c("wood_floor"), roofc=None, skin=c("plaster"))
    b.box(UX0, UY0, 18, UX1, UY1, 19, c("oak_dk"))
    # the floor slab shows as a dark jetty beam; ground floor ceiling is that slab
    def tile(x, y, z):
        v = hv((y + (z % 2) * 2) // 3, z, 1, 6)
        return [c("clay_tile"), c("clay_tile_dk"), c("clay_tile"), c("clay_tile_lt"), c("clay_tile"), c("clay_tile_dk")][v]
    def ridge(x, y, z):
        return c("clay_tile_dk") if (y // 2) % 2 == 0 else c("brick_red_dk")
    slope = 0.75
    bottom = pitched(b, 0, 47, 0, 55, 36, 3, slope, tile, cap=ridge)
    gable_fill(b, UX0, UX1, UY0, UY1, 38, bottom, 2, lambda x, y, z: wh)
    # timber framing
    stud_rows(b.face("+x", 49 - UX1, UY0, UY1), 20, 37, 7, UY0, UY1, tim)
    stud_rows(b.face("+x", 49 - GX1, GY0, GY1), 4, 17, 8, GY0, GY1, tim)
    stud_rows(b.face("-x", UX0, UY0, UY1), 20, 37, 7, UY0, UY1, tim)
    stud_rows(b.face("-x", GX0, GY0, GY1), 4, 17, 8, GY0, GY1, tim)
    for sd in ("+y", "-y"):
        fs = sidef(b, sd, UY0 if sd == "-y" else UY1, UY0 if sd == "-y" else UY1, UX0, UX1)
        ulo, uhi = (UX0, UX1) if sd == "-y" else (49 - UX1, 49 - UX0)
        stud_rows(fs, 20, 37, 7, ulo, uhi, tim)
        fg2 = sidef(b, sd, GY0 if sd == "-y" else GY1, GY0 if sd == "-y" else GY1, GX0, GX1)
        ulo, uhi = (GX0, GX1) if sd == "-y" else (49 - GX1, 49 - GX0)
        stud_rows(fg2, 4, 17, 8, ulo, uhi, tim)
    # knee braces under the jetty
    for y in range(UY0 + 3, UY1 - 2, 8):
        for k in range(3):
            b.box(GX1 + 1 + k, y, 14 + k, GX1 + 1 + k, y + 1, 17, tim)
    fg = b.face("+x", 49 - GX1, GY0, GY1)
    fu = b.face("+x", 49 - UX1, UY0, UY1)
    lead, glass = c("lead"), c("glass_lt")
    for u in (8, 40):
        diamond_window(fg, u, 6, 8, 8, glass, lead, tim)
    fg.door(23, 2, 8, 12, c("door_green"), frame=tim)
    fg.box(29, 7, 29, 7, -1, -1, c("brass"))
    for u in (6, 18, 34, 45):
        diamond_window(fu, u, 24, 6, 9, glass, lead, tim)
    for sd in ("+y", "-y"):
        yu = UY0 if sd == "-y" else UY1
        yg = GY0 if sd == "-y" else GY1
        fs = sidef(b, sd, yu, yu, UX0, UX1)
        uc = 18 if sd == "-y" else 49 - 18 - 5
        diamond_window(fs, uc, 24, 6, 9, glass, lead, tim)
        fs2 = sidef(b, sd, yg, yg, GX0, GX1)
        uc = 17 if sd == "-y" else 49 - 17 - 7
        diamond_window(fs2, uc, 6, 8, 8, glass, lead, tim)
    b.chimney(20, 1, 2, 56, 6, c("brick_red"), cap=c("brick_red_dk"), pot=c("terracotta"))
    for z in range(6, 56, 4):
        b.box(20, 1, z, 25, 6, z, c("brick_red_dk"), "solid")
    # garden
    front_path(b, 43, 49, 24, 33, "pave")
    flowerbed(b, 45, 3, 48, 22, 0, [c("flower_yellow"), c("flower_red"), c("lilac"), c("rose_pink")])
    flowerbed(b, 45, 36, 48, 52, 0, [c("flower_yellow"), c("flower_red"), c("lilac"), c("rose_pink")])
    for y in range(2, 54):
        if 23 <= y <= 34:
            continue
        b.box(49, y, 0, 49, y, 3 if y % 4 else 4, c("oak_dk"))
    # interior
    b.table(14, 20, 2, 10, 7, c("wood_lt"), c("wood_dk"), h=5)
    b.chair(12, 21, 2, c("stock_red"), "x+")
    b.chair(25, 23, 2, c("stock_red"), "x-")
    b.sofa(30, 6, 2, 14, 5, c("sofa"), along="y")
    b.box(6, 40, 2, 9, 46, 9, c("brick_red_dk"))
    b.counter(8, 6, 11, 22, 2, c("wood"), c("counter_top"), h=5)
    b.bed(8, 8, 22, 14, 9, c("wood_dk"), c("bed_blue"), along="x")
    b.bed(8, 38, 22, 14, 9, c("wood_dk"), c("bed_pink"), along="x")
    b.box(32, 6, 22, 36, 12, 34, c("wood"))
    b.box(30, 38, 22, 34, 46, 22, c("carpet_red"))
    return b.save("building", 0, 340000, notes="Half-timbered cottage with jettied upper floor, clay tile roof, diamond panes. Front +X.")



# ================================================================== the pub
def basket(f, u, z, c, fl):
    """Hanging basket on a bracket against the facade (attached at d=-1)."""
    f.box(u - 1, z + 3, u + 1, z + 3, -2, -1, c("iron"))
    f.box(u - 1, z, u + 1, z + 2, -2, -1, c("leaf1"))
    f.box(u - 1, z, u + 1, z, -2, -1, c("wood_dk"))
    for k, uu in enumerate((u - 1, u, u + 1)):
        f.at(uu, z + 2, -2, fl[k % len(fl)])
        f.at(uu, z + 1, -2, fl[(k + 1) % len(fl)])
    f.at(u, z + 2, -1, fl[1 % len(fl)])


def picnic_table(b, x, y, along_len=8):
    c = lambda k: col(b, k)
    b.box(x + 1, y, 1, x + 2, y + along_len - 1, 1, c("oak_dk"))
    for yy in (y + 1, y + along_len - 2):
        b.box(x + 1, yy, 1, x + 2, yy, 3, c("oak_dk"))
    b.box(x + 1, y, 4, x + 2, y + along_len - 1, 4, c("oak"))
    b.box(x, y, 1, x, y + along_len - 1, 1, c("oak_dk"))
    b.box(x + 3, y, 1, x + 3, y + along_len - 1, 1, c("oak_dk"))
    for yy in (y + 1, y + along_len - 2):
        b.box(x, yy, 1, x, yy, 2, c("oak_dk"))
        b.box(x + 3, yy, 1, x + 3, yy, 2, c("oak_dk"))
    b.box(x, y, 3, x, y + along_len - 1, 3, c("oak"))
    b.box(x + 3, y, 3, x + 3, y + along_len - 1, 3, c("oak"))


def village_pub():
    b = B("village_pub", 70, 100, 66)
    c = lambda k: col(b, k)
    X0, X1, Y0, Y1 = 2, 61, 2, 97
    wh = c("whitewash")
    b.shell(X0, Y0, X1, Y1, 0, 42, wh, slabs=[20], floorc=c("wood_floor"), roofc=None, skin=c("plaster"))
    plinth = stone_pick_factory(b, ["gstone", "gstone_warm", "gstone_dk"], "gstone_dk", 3, 5)
    recolour_walls(b, X0, Y0, 0, X1, Y1, 3, plinth)
    b.box(X0 + 2, Y0 + 2, 0, X1 - 2, Y1 - 2, 1, c("gstone_warm"))
    # roof, dark blue-grey tiles
    def tile(x, y, z):
        r = z
        v = hv((y + (r % 2) * 2) // 3, r, 2, 6)
        return [c("slate_blue"), c("slate_blue_dk"), c("slate_blue"), c("slate_blue"), c("slate_blue_dk"), c("slate")][v]
    def ridge(x, y, z):
        return c("slate_blue_dk") if (y // 3) % 2 == 0 else c("slate_dk")
    slope = 0.55
    bottom = pitched(b, 0, 63, 0, 99, 41, 3, slope, tile, cap=ridge)
    gable_fill(b, X0, X1, Y0, Y1, 43, bottom, 2, lambda x, y, z: wh)
    # chimneys on both gables
    for y0 in (0, 94):
        b.chimney(29, y0, 2, 62, 6, c("brick_red"), cap=c("brick_red_dk"), pot=c("terracotta"))
        for z in range(6, 62, 4):
            b.box(29, y0, z, 34, y0 + 5, z, c("brick_red_dk"), "solid")
    # facade
    f = b.face("+x", 8)
    L = f.length
    gl, wd = c("glass_lt"), c("pub_green")
    # name board across the front (relief) with gold letters
    f.box(3, 16, 96, 22, -1, -1, wd)
    f.box(3, 16, 96, 16, -1, -1, c("gold"))
    f.box(3, 22, 96, 22, -1, -1, c("gold"))
    f.centred_text("THE TIPSY TURNIP", 3, 96, 17, c("sign_white"), 1, -2, -2)
    # bays (left and right of the door)
    for (u0, u1) in ((10, 31), (68, 89)):
        f.bay(u0, u1, 4, 15, 3, wd, gl, c("slate_blue_dk"), floor=c("gstone"))
    f.window(36, 5, 6, 10, gl, wd, mull=1, transom=5, sill=c("gstone_lt"))
    f.window(58, 5, 6, 10, gl, wd, mull=1, transom=5, sill=c("gstone_lt"))
    f.door(46, 2, 8, 13, c("door_red"), glass=gl, frame=wd)
    f.box(53, 7, 53, 7, -1, -1, c("brass"))
    f.box(44, 14, 55, 14, -3, -1, c("slate_blue_dk"))
    f.box(44, 15, 55, 15, -2, -1, c("slate_blue"))
    for u in (44, 55):
        f.box(u, 2, u, 13, -3, -3, c("oak_dk"))
    # upper windows
    for u in distribute(4, 95, 7, 7):
        f.window(u, 26, 7, 10, gl, wd, mull=1, transom=5, sill=c("gstone_lt"), lintel=c("gstone_lt"))
    # hanging baskets
    fl = [c("flower_red"), c("flower_yellow"), c("rose_pink"), c("lilac")]
    for u in (33, 43, 56, 66):
        basket(f, u, 9, c, fl)
    # hanging pub sign (turnip) from a bracket
    f.box(4, 38, 13, 38, -3, -1, c("iron"))
    for u in (5, 12):
        f.box(u, 36, u, 37, -3, -3, c("iron"))
    f.box(3, 26, 14, 35, -3, -3, c("cream"))
    f.box(4, 27, 13, 34, -3, -3, wd)
    art = ["..g..g..", ".g.gg.g.", "..gggg..", ".pppppp.", "pppppppp", ".wwwwww.", "..wwww..", "...ww..."]
    kc = {"g": c("green"), "p": c("turnip"), ".": wd, "w": c("white")}
    for r, row in enumerate(art):
        for q, ch in enumerate(row):
            f.at(5 + q, 33 - r, -3, kc[ch])
    # side windows
    for sd in ("+y", "-y"):
        fs = b.face(sd, 2, 2, 61) if sd == "-y" else b.face(sd, 2, 8, 67)
        for u in (10, 30):
            fs.window(u, 5, 8, 10, gl, wd, mull=1, transom=5, sill=c("gstone_lt"))
        for u in (10, 30):
            fs.window(u, 26, 8, 10, gl, wd, mull=1, transom=5, sill=c("gstone_lt"))
    fr = b.face("-x", X0, Y0, Y1)
    for u in distribute(6, 93, 8, 5):
        fr.window(u, 5, 8, 10, gl, wd, mull=1, transom=5, sill=c("gstone_lt"))
    for u in distribute(6, 93, 8, 5):
        fr.window(u, 26, 8, 10, gl, wd, mull=1, transom=5, sill=c("gstone_lt"))
    # terrace: paving, tables, benches, barrels
    for x in range(62, 70):
        for y in range(2, 98):
            b.g.a[x, y, 0] = c("pave") if hv(x // 2, y // 2, 4, 3) else c("pave_dk")
    for y in (8, 22, 68, 82):
        picnic_table(b, 66, y)
    for (bx, by) in ((66, 38), (66, 60)):
        b.box(bx, by, 1, bx + 2, by + 2, 5, c("oak"))
        b.box(bx, by, 3, bx + 2, by + 2, 3, c("iron"))
        b.box(bx, by, 6, bx + 2, by + 2, 6, c("leaf1"))
    # interior
    b.counter(14, 20, 17, 80, 2, c("oak_dk"), c("counter_top"), h=6)
    b.box(8, 22, 2, 9, 78, 14, c("wood"))                    # back shelves
    for y in range(23, 78, 3):
        b.box(8, y, 8, 9, y, 11, c("stock_green") if y % 2 else c("stock_blue"))
    for y in range(24, 78, 6):
        b.box(20, y, 2, 21, y + 1, 4, c("oak"))               # stools
    for (x, y) in ((28, 6), (28, 40), (28, 76), (44, 6), (44, 76)):
        b.table(x, y, 2, 6, 6, c("wood_lt"), c("oak_dk"), h=5)
        b.chair(x - 3, y + 1, 2, c("stock_red"), "x+")
        b.chair(x + 7, y + 3, 2, c("stock_red"), "x-")
    b.box(22, 92, 2, 36, 95, 8, c("brick_red_dk"))
    # upstairs rooms
    for y in (30, 64):
        b.partition("y", y, 4, 59, 22, 40, c("plaster"), door=(30, 36))
    for y0 in (8, 42, 76):
        b.bed(10, y0, 22, 14, 9, c("wood_dk"), c("bed_blue"), along="x")
        b.box(40, y0, 22, 44, y0 + 5, 32, c("wood"))
    return b.save("building", 0, 950000, notes="Village pub THE TIPSY TURNIP, front +X. Front 8 voxels are paved terrace with picnic tables; bays project 3.")



# ================================================================== village stores and post office
def crate(b, x, y, z, w, d, contents, wood="oak"):
    c = lambda k: col(b, k)
    b.box(x, y, z, x + w - 1, y + d - 1, z + 2, c(wood))
    for xx in range(x + 1, x + w - 1):
        for yy in range(y + 1, y + d - 1):
            b.g.a[xx, yy, z + 3] = col(b, contents[hv(xx, yy, z, len(contents))])


def village_shop():
    b = B("village_shop", 54, 60, 54)
    c = lambda k: col(b, k)
    X0, X1, Y0, Y1 = 2, 45, 2, 57
    brick = c("brick_orange")
    b.shell(X0, Y0, X1, Y1, 0, 37, brick, slabs=[22], floorc=c("wood_floor"), roofc=None, skin=c("plaster"))
    bpick = stone_pick_factory(b, ["brick_orange", "brick_red", "brick_orange", "brick_brown"], "brick_red_dk", 2, 5)
    recolour_walls(b, X0, Y0, 0, X1, Y1, 37, bpick)
    def slate(x, y, z):
        v = hv((y + (z % 2) * 2) // 3, z, 5, 5)
        return [c("slate"), c("slate_dk"), c("slate"), c("slate"), c("slate_blue")][v]
    slope = 0.55
    bottom = pitched(b, 0, 47, 0, 59, 36, 2, slope, slate, cap=lambda x, y, z: c("slate_dk"))
    gable_fill(b, X0, X1, Y0, Y1, 38, bottom, 2, lambda x, y, z: bpick(x, y, z))
    f = b.face("+x", 8)
    L = f.length
    # string course between floors and cornice
    f.box(0, 22, L - 1, 23, -1, -1, c("stone_pale"))
    f.box(0, 37, L - 1, 37, -1, -1, c("stone_pale"))
    f.box(0, 0, L - 1, 2, -1, -1, c("stone_mid"))
    from models.common import shopfront
    shopfront(b, f, 22, 3, c("green_dk"), c("green_dk"), c("green_dk"), c("glass_lt"), 44, 9, c("green_dk"),
              mull=11, text="VILLAGE STORES", text_col=c("cream"), text_d=-1)
    # red post office sign across the first floor
    f.box(8, 24, 53, 30, -1, -1, c("post_red"))
    f.box(8, 24, 53, 24, -1, -1, c("cream"))
    f.box(8, 30, 53, 30, -1, -1, c("cream"))
    f.centred_text("POST OFFICE", 9, 52, 25, c("white"), 1, -2, -2)
    # upstairs windows
    for u in distribute(4, 55, 8, 4):
        f.window(u, 32, 8, 5, c("glass_lt"), c("white"), mull=1, transom=2, sill=c("stone_pale"), lintel=None)
    # round red post box beside the door
    for sd in ("+y", "-y"):
        fs = b.face(sd, 2, 2, 45) if sd == "-y" else b.face(sd, 2, 8, 51)
        fs.window(10, 6, 8, 9, c("glass_lt"), c("white"), mull=1, transom=4, sill=c("stone_pale"))
        fs.window(24, 6, 8, 9, c("glass_lt"), c("white"), mull=1, transom=4, sill=c("stone_pale"))
        fs.window(10, 28, 8, 7, c("glass_lt"), c("white"), mull=1, transom=3, sill=c("stone_pale"))
        fs.window(24, 28, 8, 7, c("glass_lt"), c("white"), mull=1, transom=3, sill=c("stone_pale"))
    # chimneys
    for y0 in (3, 50):
        b.chimney(20, y0, 2, 50, 5, c("brick_red"), cap=c("stone_pale"), pot=c("terracotta"))
    b.box(20, 3, 2, 24, 7, 50, c("brick_red"))
    b.box(20, 50, 2, 24, 54, 50, c("brick_red"))
    # forecourt: paving, crates, newspaper board, post box, bench
    for x in range(46, 54):
        for y in range(2, 58):
            b.g.a[x, y, 0] = c("pave") if hv(x // 2, y // 2, 4, 3) else c("pave_dk")
    crate(b, 48, 6, 1, 5, 8, ["apple", "pear", "apple", "carrot"])
    crate(b, 48, 15, 1, 5, 8, ["cabbage", "cabbage", "carrot"])
    crate(b, 48, 24, 1, 5, 8, ["carrot", "apple", "pear"])
    b.box(49, 7, 5, 51, 12, 7, c("oak"))
    b.box(49, 7, 8, 51, 12, 8, c("apple"))
    # newspaper A-board
    b.box(50, 44, 1, 52, 44, 8, c("grey"))
    b.box(50, 51, 1, 52, 51, 8, c("grey"))
    b.box(50, 45, 4, 52, 50, 8, c("paper"))
    for z in (5, 7):
        b.box(52, 46, z, 52, 49, z, c("black"))
    b.box(50, 45, 1, 52, 50, 3, c("grey"))
    # pillar box
    b.box(49, 34, 1, 51, 36, 9, c("post_red"))
    b.box(49, 34, 10, 51, 36, 10, c("red_dk"))
    b.box(52, 35, 6, 52, 35, 7, c("black"))
    # bench
    b.box(49, 38, 1, 49, 43, 3, c("oak_dk"))
    b.box(48, 38, 3, 51, 43, 3, c("oak"))
    # interior: counters, shelves, post office grille
    b.counter(30, 6, 33, 50, 2, c("oak"), c("counter_top"), h=5)
    b.shelf(8, 6, 11, 52, 2, 14, c("wood"), [c("stock_red"), c("stock_blue"), c("stock_yellow"), c("stock_green")], axis="y")
    b.shelf(18, 8, 20, 30, 2, 10, c("wood"), [c("stock_orange"), c("stock_pink"), c("stock_green")], axis="y")
    b.box(14, 48, 2, 22, 52, 7, c("steel"))
    b.partition("x", 38, 40, 55, 24, 38, c("plaster"))
    b.desk(34, 44, 24, 8, 8, c("desk"), c("wood_dk"))
    b.bed(10, 8, 24, 14, 9, c("wood_dk"), c("bed_blue"), along="x")
    b.box(32, 8, 24, 36, 14, 36, c("wood"))
    return b.save("building", 0, 380000, notes="Village stores and post office, front +X. Forecourt in the front 8 voxels.")


def build():
    return [cottage_a(), cottage_b(), cottage_c(), village_pub(), village_shop()]
