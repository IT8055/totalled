"""Downtown part 2: corner buildings, office block, cinema, department store."""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from bld import B, distribute
from models.common import shopfront

STOCK = ["stock_red", "stock_blue", "stock_yellow", "stock_green", "stock_pink", "stock_orange", "stock_purple"]


def stock(b, keys=STOCK):
    return [b.c(k) for k in keys]


def parapet(b, x1, y1, R, par, wall, trim):
    b.box(0, 0, R + 2, x1, y1, R + 1 + par, wall)
    b.box(2, 2, R + 2, x1 - 2, y1 - 2, R + 1 + par, 0)
    b.box(0, 0, R + 1 + par, x1, y1, R + 1 + par, trim)
    b.box(2, 2, R + 1 + par, x1 - 2, y1 - 2, R + 1 + par, 0)


def dentils(f, u0, u1, z, c):
    for u in range(u0, u1 + 1, 2):
        f.box(u, z, u, z, -1, -1, c)


def bank_corner():
    b = B("bank_corner", 94, 94, 100)
    c = b.c
    fo, gh = 12, 30
    x1, y1 = 94 - 1 - fo, 91
    slabs = [30, 51]
    R = 72
    stone, trim, dark = c("stone_pale"), c("stone_mid"), c("stone_dark")
    b.shell(0, 0, x1, y1, 0, R + 1, stone, slabs=slabs, floorc=c("wood_floor"), roofc=c("concrete"), skin=c("plaster"))
    b.box(1, 1, 0, x1 - 1, y1 - 1, 1, c("stone_grey"))
    f1, f2 = b.face("+x", fo, 0, y1), b.face("+y", 2, fo, 93)
    parapet(b, x1, y1, R, 4, stone, trim)
    for f, u0 in ((f1, 0), (f2, fo)):
        L = f.length
        f.courses(6, gh - 8, 5, trim, u0)
        f.box(u0, R, L - 1, R + 1, -2, -1, trim)
        dentils(f, u0, L - 1, R - 1, trim)
        f.box(u0, R + 5, L - 1, R + 5, -1, -1, trim)
        for zs in slabs:
            f.box(u0, zs, L - 1, zs + 1, -1, -1, trim)
    # windows: ground tall, upper smaller
    g, fr = c("glass"), c("white")
    for u in distribute(fo + 3, 93 - 4, 8, 5):
        f2.window(u, 6, 8, 18, g, c("brass"), mull=1, sill=trim, lintel=trim)
    for u in (6, 14, 72, 80):
        pass
    for u in (4, 16):
        f1.window(u, 6, 8, 18, g, c("brass"), mull=1, sill=trim, lintel=trim)
    for u in (70, 80):
        f1.window(u, 6, 8, 18, g, c("brass"), mull=1, sill=trim, lintel=trim)
    for zs in slabs:
        for u in distribute(fo + 3, 93 - 4, 7, 7):
            f2.window(u, zs + 5, 7, 12, g, fr, transom=6, sill=trim, lintel=trim)
        for u in (4, 14, 24, 68, 78):
            f1.window(u, zs + 5, 7, 12, g, fr, transom=6, sill=trim, lintel=trim)
        for u in (34, 44, 54):
            f1.window(u, zs + 5, 7, 12, g, fr, transom=6, sill=trim, lintel=trim)
    # portico on +X: columns, entablature, steps
    f1.box(26, 0, 69, 1, -10, -1, c("stone_grey"))              # porch floor
    f1.box(26, 0, 69, 0, -12, -11, c("stone_grey"))              # step
    for u in (28, 38, 54, 64):
        f1.box(u - 1, 2, u + 4, 3, -9, -4, trim)                # plinth
        f1.box(u, 4, u + 3, 23, -8, -5, stone)                  # shaft
        f1.box(u - 1, 24, u + 4, 25, -9, -4, trim)              # capital
    f1.box(26, 26, 69, 30, -10, -1, trim)                       # entablature
    f1.box(26, 31, 69, 31, -10, -9, dark)                       # coping
    f1.centred_text("BANK", 28, 67, 25, c("brass"), 1, -11, -11)
    # entrance doors
    f1.carve(43, 2, 52, 19, 0, 1)
    f1.box(43, 2, 52, 19, 0, 1, c("brass"))
    f1.box(44, 3, 47, 17, 0, 1, c("glass"))
    f1.box(48, 3, 51, 17, 0, 1, c("glass"))
    f1.box(43, 20, 52, 22, 0, 1, c("brass"))
    f1.box(42, 2, 42, 22, 0, 1, dark); f1.box(53, 2, 53, 22, 0, 1, dark)
    # attic with clock and pediment
    b.box(56, 30, 76, x1, 63, 93, stone)
    b.box(58, 32, 76, x1 - 2, 61, 91, 0)
    for k in range(6):
        b.box(56, 30 + k * 3, 94 + k, x1, 63 - k * 3, 94 + k, stone)
    b.box(56, 30, 94, x1, 63, 94, trim)
    b.box(56, 30, 99, x1, 63, 99, trim)
    b.box(56, 30, 92, x1, 63, 93, trim)
    f1.box(29, 76, 66, 77, -1, -1, trim)
    f1.disc(47.5, 85, 8, -1, -1, c("black"))
    f1.disc(47.5, 85, 7, -2, -2, c("white"))
    f1.box(47, 85, 48, 85, -2, -2, c("black"))
    for u, z in ((47, 91), (48, 91), (47, 78), (48, 78), (41, 85), (54, 85)):
        f1.at(u, z, -2, c("black"))
    for z in range(86, 91):
        f1.box(47, z, 48, z, -3, -3, c("black"))          # minute hand
    for u in range(49, 53):
        f1.box(u, 85, u, 85, -3, -3, c("black"))          # hour hand
    # interior: banking hall
    for (px, py) in ((30, 30), (54, 30), (30, 62), (54, 62)):
        b.box(px, py, 2, px + 3, py + 3, 29, stone)
    b.counter(46, 8, 50, 86, 2, c("wood_dk"), c("stone_grey"), h=8)
    for y in range(10, 86, 9):
        b.box(47, y, 10, 48, y + 5, 15, c("glass_lt"))
        b.box(47, y, 16, 48, y + 5, 16, c("brass"))
        b.desk(34, y, 2, 6, 6, c("desk"), c("wood_dk"))
        b.chair(41, y + 2, 2, c("stock_red"), "x-")
    # vault
    b.box(4, 28, 2, 26, 66, 27, c("concrete_dk"))
    b.box(6, 30, 2, 22, 64, 25, 0)
    b.box(23, 40, 2, 26, 54, 17, c("steel"))
    b.box(26, 44, 7, 26, 50, 13, c("chrome"))
    for y in (32, 40, 48, 56):
        b.box(7, y, 2, 12, y + 5, 12, c("brass"))
        b.box(7, y, 13, 12, y + 5, 13, c("dark_metal"))
    # upstairs offices
    for zs in slabs:
        z0 = zs + 2
        b.partition("x", 40, 2, 91, z0, zs + 20, c("plaster"), door=(40, 52))
        for y in range(8, 88, 16):
            b.desk(10, y, z0, 8, 8, c("desk"), c("wood_dk"))
            b.chair(19, y + 2, z0, c("sofa"), "x-")
            b.desk(50, y, z0, 8, 8, c("desk"), c("wood_dk"))
            b.chair(59, y + 2, z0, c("sofa"), "x-")
        b.shelf(3, 4, 5, 88, z0, 14, c("wood"), stock(b, ["stock_blue", "stock_white", "stock_green"]), axis="y")
    return b.save("building", 0, 3500000, notes="Corner bank: facades on +X (portico, clock) and +Y. Portico protrudes 12 voxels.")


def pub_corner():
    b = B("pub_corner", 80, 80, 74)
    c = b.c
    fo = 6
    x1, y1 = 79 - fo, 77
    gh, R = 26, 62
    slabs = [26, 44]
    brick, trim = c("brick_red_dk"), c("stone_pale")
    b.shell(0, 0, x1, y1, 0, R + 1, brick, slabs=slabs, floorc=c("wood_floor"), roofc=c("slate_dk"), skin=c("plaster"))
    b.box(1, 1, 0, x1 - 1, y1 - 1, 1, c("concrete_floor"))
    f1, f2 = b.face("+x", fo, 0, y1), b.face("+y", 2, fo, 79)
    g, br = c("glass"), c("brass")
    for f, lo, hi in ((f1, 0, y1), (f2, fo, 79)):
        f.box(lo, 0, hi, gh - 1, 0, 0, c("tile_green"), "solid")
        f.courses(5, gh - 8, 6, c("tile_green_lt"), lo, hi)
        f.box(lo, 0, hi, 1, -1, -1, c("stone_dark"))            # plinth
        f.box(lo, gh - 7, hi, gh - 1, 0, 0, c("tile_green_lt"), "solid")
        f.box(lo, gh, hi, gh + 1, -1, -1, trim)
        f.box(lo, R, hi, R + 1, -2, -1, trim)
        dentils(f, lo, hi, R - 1, trim)

    def pubwin(f, u):
        f.window(u, 6, 10, 12, g, br, mull=1, transom=8)
        f.box(u - 1, 5, u + 10, 5, -1, -1, c("stone_dark"))
        f.box(u - 1, 18, u + 10, 18, -1, -1, c("stone_dark"))

    def pubdoor(f, ud):
        f.carve(ud, 2, ud + 7, 17, 0, 1)
        f.box(ud, 2, ud + 7, 17, 0, 1, c("wood_dk"))
        f.box(ud + 1, 8, ud + 6, 16, 0, 1, g)
        f.box(ud - 1, 2, ud - 1, 19, 0, 1, br)
        f.box(ud + 8, 2, ud + 8, 19, 0, 1, br)
        f.box(ud - 1, 18, ud + 8, 19, 0, 1, br)
    for u in (4, 18, 46, 60):
        pubwin(f1, u)
    pubdoor(f1, 32)
    for u in (12, 26, 56, 68):
        pubwin(f2, u)
    pubdoor(f2, 41)
    f1.centred_text("THE CROWN", 1, y1 - 1, 20, br, 1, -1, -1)
    f2.centred_text("ALES", fo + 1, 78, 20, br, 1, -1, -1)
    for zs in slabs:
        for f, lo, hi in ((f1, 0, y1), (f2, fo, 79)):
            f.box(lo, zs, hi, zs + 1, -1, -1, trim)
            for u in distribute(lo + 3, hi - 3, 8, 5):
                f.window(u, zs + 5, 8, 11, g, c("white"), transom=5, sill=trim, lintel=trim)
    # hipped slate roof with chimneys
    b.hip(0, 0, x1, y1, R + 2, c("slate"), 1, 3, cap=9)
    for cx, cy in ((10, 10), (60, 10), (10, 62)):
        b.chimney(cx, cy, R + 2, R + 14, 4, c("brick_red"), cap=trim, pot=c("terracotta"))
    # hanging sign on a bracket at the +X face
    f1.box(55, 41, 55, 41, -1, -6, c("iron"))
    f1.box(54, 33, 56, 40, -6, -2, c("navy"))
    f1.box(55, 34, 55, 39, -5, -3, c("sign_yellow"))
    f1.box(54, 33, 56, 33, -6, -2, c("red"))
    # interior: bar
    b.counter(30, 8, 33, 56, 2, c("wood_dk"), c("wood_lt"), h=6)
    b.counter(30, 56, 56, 59, 2, c("wood_dk"), c("wood_lt"), h=6)
    b.shelf(24, 8, 26, 56, 2, 18, c("wood_dk"), stock(b, ["stock_green", "stock_brown", "stock_yellow", "stock_red", "stock_white"]), axis="y")
    for (tx, ty) in ((44, 10), (44, 28), (58, 38), (62, 10), (62, 24)):
        b.table(tx, ty, 2, 6, 6, c("wood_lt"), c("wood_dk"), h=5)
        b.box(tx - 2, ty + 1, 2, tx - 2, ty + 1, 4, c("carpet_red"))
        b.box(tx + 7, ty + 3, 2, tx + 7, ty + 3, 4, c("carpet_red"))
    b.box(4, 64, 2, 8, 70, 12, c("stone_dark"))   # fireplace
    for zs in slabs:
        z0 = zs + 2
        b.partition("x", 38, 2, 71, z0, zs + 17, c("plaster"), door=(30, 38))
        b.bed(6, 6, z0, 12, 8, c("wood_dk"), c("bed_blue"))
        b.bed(6, 40, z0, 12, 8, c("wood_dk"), c("bed_pink"))
        b.box(4, 60, z0, 8, 70, z0 + 9, c("wood"))
        b.sofa(46, 8, z0, 16, 6, c("sofa"))
        b.table(56, 40, z0, 8, 6, c("wood_lt"), c("wood_dk"), h=4)
    return b.save("building", 0, 900000, notes="Victorian corner pub, facades +X and +Y, hanging sign on +X, hipped roof. Body is 74x74 plus 6 voxel margin for signs.")


def office_block():
    b = B("office_block", 100, 120, 200)
    c = b.c
    x1, y1 = 99 - 8, 118          # 8 voxels for the entrance canopy
    gh, n_up, ph = 28, 8, 20
    R = gh + n_up * ph            # 188
    slabs = [gh + i * ph for i in range(n_up)]
    con, conlt = c("concrete"), c("concrete_lt")
    b.shell(0, 0, x1, y1, 0, R + 1, con, slabs=slabs, floorc=c("carpet_grey"), roofc=c("concrete_dk"), skin=c("plaster"))
    b.box(1, 1, 0, x1 - 1, y1 - 1, 1, c("concrete_floor"))
    f1, f2 = b.face("+x", 8, 0, y1), b.face("+y", 1, 8, 99)
    g, mul = c("glass"), c("concrete_dk")
    # glass curtain ribbons on +X and +Y
    for f, u0, u1 in ((f1, 3, 115), (f2, 11, 96)):
        n = (u1 - u0 + 1) // 8
        for zs in slabs[1:] + [R]:
            pass
        for zs in slabs:
            zz = zs + 3
            f.box(u0, zz, u1, zz + 14, 0, 1, g)
            for k in range(0, u1 - u0 + 1, 8):
                f.box(u0 + k, zz, u0 + k + 1, zz + 14, 0, 1, mul)
            f.box(u0, zz + 14, u1, zz + 14, 0, 1, mul)
            f.box(u0, zz, u1, zz, 0, 1, mul)
            f.box(0, zs, f.length - 1, zs + 1, -1, -1, conlt)       # slab edge band
        f.box(0, R, f.length - 1, R + 1, -1, -1, conlt)
        f.box(0, R + 2, f.length - 1, R + 3, -1, -1, conlt)
    # top storey windows below the roof slab: ribbon at the last storey too
    zz = R - ph + 3
    # lobby: all glass with piers
    f1.carve(4, 2, 115, 24, 0, 1)
    f1.box(4, 2, 115, 24, 0, 1, g)
    for u in range(4, 116, 12):
        f1.box(u, 2, u + 1, 24, 0, 1, mul)
    f1.box(4, 2, 115, 4, 0, 1, c("concrete_dk"))
    f1.box(4, 24, 115, 24, 0, 1, mul)
    f1.carve(54, 2, 65, 19, 0, 1)
    f1.box(54, 2, 65, 19, 0, 1, c("chrome"))
    f1.box(55, 3, 58, 18, 0, 1, g); f1.box(61, 3, 64, 18, 0, 1, g)
    f1.box(59, 3, 60, 19, 0, 1, c("steel"))
    # entrance canopy
    f1.box(44, 26, 75, 27, -8, -1, conlt)
    f1.box(44, 28, 75, 28, -8, -8, c("sign_blue"))
    f1.box(44, 26, 75, 26, -8, -8, c("sign_blue"))
    # interior: core, columns, desks
    b.box(60, 44, 2, 78, 76, R, c("concrete_dk"))
    b.box(62, 46, 2, 76, 74, R, 0)
    for zs in slabs:
        b.box(62, 46, zs, 76, 74, zs + 1, c("concrete_dk"))
        b.box(61, 58, zs + 2, 62, 62, zs + 13, 0)         # door gap into the core
        b.box(62, 52, zs + 2, 65, 68, zs + 4, c("steel"))
    for px in (30, 60, 84 - 4):
        for py in (30, 60, 90):
            if 60 <= px <= 78 and 44 <= py <= 76:
                continue
            b.box(px, py, 2, px + 3, py + 3, R, c("concrete"))
    # lobby furniture
    b.counter(40, 40, 46, 80, 2, c("steel"), c("counter_top"), h=7)
    b.box(41, 50, 8, 41, 70, 12, c("sign_cyan"))
    b.sofa(20, 14, 2, 16, 6, c("sofa"), along="y"); b.sofa(20, 90, 2, 16, 6, c("sofa"), along="y")
    b.table(24, 40, 2, 10, 10, c("glass_lt"), c("chrome"), h=4)
    for zs in slabs:
        z0 = zs + 2
        for y in range(8, 112, 18):
            for x in (14, 40, 82 - 12):
                if 60 <= x <= 78 and 44 <= y <= 76:
                    continue
                b.desk(x, y, z0, 8, 8, c("desk"), c("concrete_lt"))
                b.chair(x + 9, y + 2, z0, c("stock_blue"), "x-")
    # roof parapet ring and sign band
    b.box(0, 0, R + 2, x1, y1, R + 5, con)
    b.box(2, 2, R + 2, x1 - 2, y1 - 2, R + 5, 0)
    b.box(0, 0, R + 6, x1, y1, R + 6, c("concrete_dk"))
    b.box(2, 2, R + 6, x1 - 2, y1 - 2, R + 6, 0)
    f1.box(2, R + 2, 115, R + 8, 0, 1, c("navy"))
    f1.box(2, R + 9, 115, R + 9, 0, 1, c("concrete_dk"))
    f1.centred_text("ZENITH", 2, 115, R + 4, c("sign_cyan"), 1, -1, -1)
    f1.box(56, 29, 63, R + 1, -1, -1, c("orange"))
    # roof plant
    top = R + 2
    b.box(20, 30, top, 54, 70, top + 8, c("concrete_lt"))
    b.box(22, 32, top, 52, 68, top + 7, 0)
    b.box(20, 30, top + 8, 54, 70, top + 9, c("concrete_dk"))
    for (px, py) in ((12, 80), (12, 96), (30, 84), (30, 100)):
        b.box(px, py, top, px + 9, py + 9, top + 5, c("steel_lt"))
        b.box(px + 2, py + 2, top + 6, px + 7, py + 7, top + 6, c("dark_metal"))
    b.box(70, 20, top, 78, 28, top + 3, c("steel"))
    b.box(68, 40, top, 70, 42, top + 9, c("steel_lt"))        # mast
    b.box(68, 40, top + 10, 70, 42, 199, c("red"))
    b.box(66, 90, top, 80, 105, top + 3, c("concrete_dk"))
    return b.save("building", 0, 6000000, notes="Modern office block, 9 storeys, glass ribbons on +X and +Y, entrance canopy protrudes 8 voxels.")


def cinema():
    b = B("cinema", 94, 106, 106)
    c = b.c
    fo = 10
    x1, y1 = 93 - fo, 105
    cream, trim = c("render_cream"), c("render_white")
    gold = c("brass")
    # main auditorium block
    H = 57
    b.shell(0, 0, x1, y1, 0, H, cream, slabs=[], floorc=c("concrete_floor"), roofc=c("concrete"), skin=c("plaster_pink"))
    # front tower (foyer + upper floors)
    tx0 = 52
    b.box(tx0, 20, 0, x1, 85, 98, cream)
    b.box(tx0 + 2, 22, 2, x1 - 2, 83, 96, 0)
    for zs in (26, 50, 74):
        b.box(tx0, 20, zs, x1, 85, zs + 1, c("wood_floor"))
        b.box(tx0 + 2, 22, zs, x1 - 2, 83, zs + 1, c("wood_floor"))
    b.box(tx0, 20, 97, x1, 85, 98, c("concrete"))
    b.box(tx0, 20, 0, x1, 85, 1, c("concrete_floor"))
    b.box(tx0 + 2, 22, 2, x1 - 2, 83, 25, 0)
    b.box(tx0 + 2, 22, 2, x1 - 2, 83, 25, 0)
    # open the foyer into the auditorium hall (door through the shared wall region)
    b.box(tx0 - 1, 44, 2, tx0 + 2, 62, 16, 0)
    # inner skin colours
    f = b.face("+x", fo)
    L = f.length
    # ground floor front: glass foyer across the whole width
    f.carve(3, 2, 102, 24, 0, 1)
    f.box(3, 2, 102, 24, 0, 1, c("glass"))
    for u in range(3, 103, 10):
        f.box(u, 2, u + 1, 24, 0, 1, gold)
    f.box(3, 2, 102, 3, 0, 1, c("stone_dark")); f.box(3, 24, 102, 24, 0, 1, gold)
    f.carve(46, 2, 59, 19, 0, 1)
    f.box(46, 2, 59, 19, 0, 1, gold); f.box(47, 3, 50, 18, 0, 1, c("glass")); f.box(52, 3, 58, 18, 0, 1, c("glass"))
    f.box(51, 3, 51, 19, 0, 1, gold)
    # art deco stepped front: piers with fluting and gold chevrons
    for u in range(22, 84, 4):
        f.box(u, 28, u, 96, -1, -1, c("render_mint")) if False else None
    f.box(0, 25, L - 1, 25, -1, -1, trim)
    # the marquee is a box under the first floor line
    mq0, mq1 = 14, 91
    f.box(mq0, 22, mq1, 33, -10, -1, c("red"))
    f.box(mq0, 34, mq1, 34, -10, -1, gold)
    f.box(mq0, 21, mq1, 21, -10, -1, gold)
    f.box(mq0 - 1, 22, mq0 - 1, 33, -10, -1, gold); f.box(mq1 + 1, 22, mq1 + 1, 33, -10, -1, gold)
    for u in range(mq0, mq1 + 1, 2):
        f.box(u, 35, u, 35, -10, -10, c("bulb"))       # bulbs on top front edge
        f.box(u, 20, u, 20, -10, -10, c("bulb"))
    for z in range(22, 34, 2):
        f.box(mq0 - 1, z, mq0 - 1, z, -10, -10, c("bulb")) if False else None
        f.box(mq0, z, mq0, z, -11, -11, c("bulb")); f.box(mq1, z, mq1, z, -11, -11, c("bulb"))
    f.box(mq0 + 2, 23, mq1 - 2, 32, -11, -11, c("sign_red"))
    f.centred_text("NOW SHOWING", mq0 + 2, mq1 - 2, 26, c("sign_white"), 1, -12, -12)
    # tower piers and windows
    zt = 36
    for zs in (26, 50, 74):
        f.box(tx0 * 0 + 20, zs, 85, zs + 1, -1, -1, trim) if False else None
    for u in (24, 34, 44, 54, 64, 74):
        pass
    # tower is only x>=52: facade of the tower is at wall plane, 66 wide (u 20..85)
    for zs in (26, 50, 74):
        f.box(20, zs, 85, zs + 1, -1, -1, trim)
        for u in distribute(24, 81, 8, 4):
            f.window(u, zs + 5, 8, 14, c("glass"), gold, mull=1, sill=trim)
    for u in range(22, 84, 6):
        f.box(u, 28, u + 1, 95, -1, -1, c("render_mint"), "empty") if False else None
    f.box(20, 98, 85, 98, -1, -1, trim); f.box(20, 99, 85, 100, 0, 0, 0)
    # stepped crown
    b.box(tx0 + 4, 30, 98, x1 - 2, 75, 101, cream)
    b.box(tx0 + 6, 32, 98, x1 - 4, 73, 100, 0)
    b.box(tx0 + 8, 38, 101, x1 - 6, 67, 104, cream)
    b.box(tx0 + 10, 40, 101, x1 - 8, 65, 103, 0)
    b.box(66, 50, 105, 68, 55, 105, gold)
    # vertical fin sign on the left (blade sign, letters on both faces)
    fu = 8
    f.box(fu, 35, fu + 3, 100, -9, -1, c("red"))
    f.box(fu - 1, 35, fu - 1, 100, -9, -1, gold); f.box(fu + 4, 35, fu + 4, 100, -9, -1, gold)
    word = "CINEMA"
    from bld import _F
    zt0 = 98
    for i, chh in enumerate(word):
        rows = _F[chh].split("|")
        for r, row in enumerate(rows):
            for q, px in enumerate(row):
                if px == "#":
                    zz = zt0 - i * 6 - r
                    f.at(fu + 4, zz, -8 + q, c("sign_white")) if False else None
                    f.box(fu + 5, zz, fu + 5, zz, -7 + q, -7 + q, c("sign_yellow"))
                    f.box(fu - 2, zz, fu - 2, zz, -5 - q, -5 - q, c("sign_yellow"))
    # ensure connectivity of the blade letters with gold edge strips (face to face)
    # side wall pilasters on +Y/-Y are skipped (plain walls)
    # auditorium parapet and ground side windows
    b.box(0, 0, H + 1, x1, y1, H + 3, cream)
    b.box(2, 2, H + 1, x1 - 2, y1 - 2, H + 3, 0)
    b.box(0, 0, H + 3, x1, y1, H + 3, trim)
    b.box(tx0 - 2, 20, H + 1, tx0 - 2, 85, H + 3, cream) if False else None
    # interior: raked seating facing the screen at the back wall (x small)
    b.box(3, 14, 2, 4, 92, 36, c("white"))
    b.box(3, 14, 2, 3, 92, 36, c("sign_white")) if False else None
    b.box(3, 12, 2, 5, 12, 36, c("carpet_red")); b.box(3, 94, 2, 5, 94, 36, c("carpet_red"))
    row = 0
    for x in range(22, 50, 4):
        rise = row
        b.box(x, 6, 2, x + 3, 99, 2 + rise, c("concrete_floor"))
        for y0, y1_ in ((8, 40), (46, 60), (66, 98)):
            b.box(x + 1, y0, 3 + rise, x + 2, y1_, 4 + rise, c("carpet_red"))
            b.box(x + 2, y0, 5 + rise, x + 2, y1_, 7 + rise, c("carpet_red"))
        row += 1
    # projector room / foyer: candy counter and posters
    b.counter(60, 30, 63, 60, 2, c("red"), c("counter_top"), h=6)
    for i, y in enumerate(range(31, 60, 4)):
        b.box(61, y, 8, 62, y + 2, 9, c(["stock_red", "stock_yellow", "stock_white", "stock_pink"][i % 4]))
    for y in (24, 70):
        b.box(x1 - 3, y, 2, x1 - 3, y + 8, 14, c("sign_pink")) if False else None
    b.box(tx0 + 2, 30, 8, tx0 + 2, 36, 18, c("sign_blue")) if False else None
    for zs in (26, 50, 74):
        z0 = zs + 2
        b.partition("y", 54, tx0 + 2, x1 - 2, z0, zs + 20, c("plaster"), door=(x1 - 12, x1 - 8)) if False else None
        b.table(tx0 + 6, 30, z0, 10, 8, c("wood_lt"), c("wood_dk"))
        b.sofa(tx0 + 4, 60, z0, 14, 6, c("sofa"))
        b.desk(x1 - 12, 30, z0, 8, 8, c("desk"), c("wood_dk"))
    return b.save("building", 0, 2200000, notes="Art deco cinema: marquee with bulbs (protrudes 10) and blade fin sign on +X. Auditorium behind, tower in front.")


def department_store():
    b = B("department_store", 94, 160, 134)
    c = b.c
    fo = 8
    x1, y1 = 93 - fo, 159
    gh, n_up, ph = 30, 4, 21
    R = gh + n_up * ph          # 114
    slabs = [gh + i * ph for i in range(n_up)]
    wall, trim = c("brick_orange"), c("stone_pale")
    b.shell(0, 0, x1, y1, 0, R + 1, wall, slabs=slabs, floorc=c("wood_floor"), roofc=c("slate_dk"), skin=c("plaster"))
    b.box(1, 1, 0, x1 - 1, y1 - 1, 1, c("concrete_floor"))
    f = b.face("+x", fo)
    L = 160
    # parapet band with big sign
    par = 12
    b.box(0, 0, R + 2, x1, y1, R + 1 + par, wall)
    b.box(2, 2, R + 2, x1 - 2, y1 - 2, R + 1 + par, 0)
    b.box(0, 0, R + 1 + par, x1, y1, R + 1 + par, trim)
    b.box(2, 2, R + 1 + par, x1 - 2, y1 - 2, R + 1 + par, 0)
    f.box(0, R, L - 1, R + 1, -2, -1, trim)
    f.box(0, R + 1 + par, L - 1, R + 1 + par, -1, -1, trim)
    f.box(6, R + 2, L - 7, R + 1 + par - 1, -1, -1, c("navy"))
    f.centred_text("EMPORIUM", 6, L - 7, R + 3, c("sign_yellow"), 2, -2, -2)
    for zs in slabs:
        f.box(0, zs, L - 1, zs + 1, -1, -1, trim)
    # piers + windows on upper storeys
    g = c("glass")
    for zs in slabs:
        for u in distribute(4, L - 5, 11, 9):
            f.window(u, zs + 4, 11, 14, g, c("white"), mull=2, transom=7, sill=trim, lintel=trim)
    for u in range(0, L, 17):
        f.box(u, gh + 2, u + 1, R - 1, -1, -1, c("brick_red"), "empty") if False else None
    # ground floor: display windows and doors
    f.carve(3, 2, L - 4, 22, 0, 1)
    f.box(3, 2, L - 4, 5, 0, 1, c("stone_dark"))
    f.box(3, 6, L - 4, 22, 0, 1, g)
    f.box(0, 23, L - 1, 29, 0, 1, c("navy"))
    f.centred_text("DEPARTMENT STORE", 3, L - 4, 24, c("sign_white"), 1, -1, -1)
    for u in range(3, L - 3, 15):
        f.box(u, 6, u + 2, 22, 0, 1, trim)
    f.box(3, 22, L - 4, 22, 0, 1, c("stone_dark"))
    for ud in (60, 91):
        f.carve(ud - 1, 2, ud + 8, 22, 0, 1)
        f.box(ud - 1, 2, ud - 1, 22, 0, 1, c("brass")); f.box(ud + 8, 2, ud + 8, 22, 0, 1, c("brass"))
        f.box(ud, 2, ud + 7, 17, 0, 1, c("brass")); f.box(ud + 1, 3, ud + 6, 16, 0, 1, g)
        f.box(ud, 18, ud + 7, 22, 0, 1, g)
    cols = [c("red"), c("white"), c("blue"), c("white")]
    for u0 in (5, 21, 37, 105, 121, 137):
        f.awning(u0, u0 + 14, 22, 8, 2, [c("red"), c("white")] if u0 < 100 else [c("blue"), c("white")], stripe=3, slope=2)
    f.awning(62, 89, 24, 8, 2, [c("green"), c("white")], stripe=3, slope=2) if False else None
    # flagpoles
    for (px, py, col) in ((4, 4, "cloth_red"), (4, 155, "cloth_blue"), (x1 - 6, 78, "cloth_yellow"), (x1 - 6, 4, "cloth_green"),
                          (x1 - 6, 155, "cloth_red")):
        b.box(px, py, R + 2, px, py, 133, c("steel_lt"))
        b.box(px - 6, py, 129, px - 1, py, 133, c(col))
        b.box(px, py, 133, px, py, 133, c("brass"))
    # interior: shop floors, counters, racks, escalators as ramps
    sk = stock(b)
    for zs in [0] + slabs:
        z0 = zs + 2
        top = zs + (gh if zs == 0 else ph) - 2
        for y in range(10, 150, 22):
            b.shelf(20, y, 40, y + 2, z0, 14, c("steel_lt"), sk, axis="x")
            b.counter(50, y + 4, 54, y + 14, z0, c("wood_dk"), c("counter_top"), h=6)
            b.box(51, y + 5, z0 + 6, 52, y + 12, z0 + 7, c(STOCK[(y // 22) % 7]))
        for k in range(12):                    # escalator ramp (stepped, filled down to the floor)
            b.box(58 + k * 2, 70, z0, 59 + k * 2, 76, z0 + k, c("steel"))
        b.shelf(3, 4, 5, y1 - 3, z0, 16, c("wood"), sk, axis="y")
    # structural columns inside
    for px in (20, 50, 66):
        for py in (14, 50, 110, 146):
            b.box(px, py, 2, px + 3, py + 3, R, c("concrete"))
    return b.save("building", 0, 7500000, notes="Five storey department store, awnings protrude 8, flagpoles and rooftop EMPORIUM sign band.")


def build():
    from models import downtown as d1
    out = d1.build_shops()
    for fn in (bank_corner, pub_corner, office_block, cinema, department_store):
        r = fn()
        print("built", r["name"], r["size"], r["voxels"])
        out.append(r)
    return out
