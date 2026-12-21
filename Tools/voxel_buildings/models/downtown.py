"""Downtown (British city centre) buildings."""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from bld import B, distribute
from models.common import shopfront, terrace, upstairs

STOCK = ["stock_red", "stock_blue", "stock_yellow", "stock_green", "stock_pink", "stock_orange", "stock_purple"]


def stock(b, keys=STOCK):
    return [b.c(k) for k in keys]


def shop_terrace_a():
    b = B("shop_terrace_a", 60, 54, 74)
    c = b.c
    slabs, ph, f, x1 = terrace(b, dict(fo=5, gh=24, n_up=2, R=68, par=4, wall="brick_red", trim="stone_pale",
                                       glass="glass", frame="white", sill="stone_pale", win_w=8, win_h=11,
                                       win_n=3, mull=1))
    shopfront(b, f, 24, 3, c("green_dk"), c("green_dk"), c("green_dk"), c("glass"), 34, 8, c("green_dk"),
              mull=14, text="CAFE", text_col=c("sign_orange"), scale=2 if False else 1, glass_top=None)
    f.awning(3, f.length - 4, 15, 5, 2, [c("green"), c("cream")], stripe=3)
    # bigger CAFE letters: scale 2 sign on the fascia would not fit (7 tall band), keep scale 1
    # interior: cafe
    b.partition("x", 14, 2, 51, 2, 23, c("plaster"), door=(22, 30))
    b.counter(22, 8, 25, 38, 2, c("wood_dk"), c("counter_top"), h=6)
    for i, y in enumerate(range(10, 37, 5)):
        b.box(23, y, 8, 24, y + 2, 9, c(["stock_pink", "stock_yellow", "stock_orange", "stock_white", "stock_red", "stock_green"][i % 6]))
    b.box(22, 40, 2, 25, 44, 7, c("steel"))
    b.box(23, 41, 8, 24, 43, 10, c("dark_metal"))     # coffee machine
    b.shelf(15, 6, 17, 40, 2, 16, c("wood"), stock(b, ["stock_white", "stock_teal", "stock_blue", "stock_yellow"]))
    for (tx, ty) in ((34, 8), (34, 28), (44, 8), (44, 28)):
        b.table(tx, ty, 2, 6, 6, c("counter_top"), c("dark_metal"), h=6)
        b.chair(tx - 3, ty + 2, 2, c("red"), "x-")
        b.chair(tx + 7, ty + 2, 2, c("red"), "x+")
    b.table(34, 41, 2, 4, 4, c("wood_lt"), c("dark_metal"), h=6)
    # kitchen
    b.box(4, 4, 2, 11, 10, 7, c("steel"))
    b.box(4, 30, 2, 11, 48, 7, c("counter_top"))
    upstairs(b, slabs, ph, x1, kinds=("lounge", "bed"))
    return b.save("building", 0, 420000, notes="Cafe, striped awning, 3 storeys red brick. Awning protrudes 5 voxels. Front +X.")


def shop_terrace_b():
    b = B("shop_terrace_b", 60, 46, 84)
    c = b.c
    slabs, ph, f, x1 = terrace(b, dict(fo=1, gh=22, n_up=3, R=79, par=3, wall="brick_yellow", trim="render_white",
                                       glass="glass", frame="white", sill="render_white", win_w=7, win_h=11,
                                       win_n=3, mull=0, chim="brick_yellow_dk"))
    shopfront(b, f, 22, 3, c("blue_dk"), c("blue_dk"), c("blue"), c("glass"), 33, 7, c("blue_dk"),
              mull=12, text="NEWS", text_col=c("sign_yellow"))
    # shop interior: racks along x, counter by the door
    b.partition("x", 16, 2, 43, 2, 21, c("plaster"), door=(14, 22))
    sk = stock(b)
    for y in (8, 18, 28):
        b.shelf(20, y, 44, y + 2, 2, 12, c("steel_lt"), sk, axis="x")
    b.counter(48, 2, 51, 30, 2, c("blue_dk"), c("counter_top"), h=6)
    for i, y in enumerate(range(4, 28, 4)):
        b.box(49, y, 8, 50, y + 2, 9, c(STOCK[i % 7]))
    b.shelf(53, 2, 55, 28, 2, 16, c("wood"), sk, axis="y")        # cigarette/sweets wall
    b.box(4, 4, 2, 12, 20, 6, c("wood"))                              # stock room
    upstairs(b, slabs, ph, x1, kinds=("lounge", "bed", "desk"))
    return b.save("building", 0, 480000, notes="Newsagent, 4 storeys London stock brick, sash windows.")


def shop_terrace_c():
    b = B("shop_terrace_c", 60, 40, 66)
    c = b.c
    slabs, ph, f, x1 = terrace(b, dict(fo=1, gh=22, n_up=2, R=60, par=4, wall="render_white", trim="render_grey",
                                       glass="glass", frame="blue_dk", sill="render_blue", win_w=8, win_h=11,
                                       win_n=2, mull=1, chim="render_white"))
    shopfront(b, f, 22, 2, c("blue"), c("blue"), c("navy"), c("glass"), 28, 7, c("blue"),
              mull=11, text="FISH CHIPS", text_col=c("sign_yellow"))
    # glow band lines above and below the lettering
    f.box(2, 15, f.length - 3, 15, -1, -1, c("sign_red"))
    b.partition("x", 18, 2, 37, 2, 21, c("plaster"), door=(24, 31))
    b.counter(46, 2, 49, 24, 2, c("blue_dk"), c("steel_lt"), h=6)
    b.box(47, 6, 8, 48, 10, 11, c("amber"))                              # hot cabinet glow
    b.box(47, 14, 8, 48, 18, 10, c("stock_yellow"))
    b.box(36, 4, 2, 41, 20, 8, c("steel"))                               # fryer range
    b.box(37, 6, 9, 40, 18, 9, c("stock_orange"))
    b.box(19, 8, 12, 19, 30, 17, c("sign_yellow"))                       # menu board
    b.box(19, 10, 14, 19, 28, 14, c("black"))
    b.box(19, 10, 16, 19, 22, 16, c("black"))
    b.shelf(20, 32, 30, 35, 2, 14, c("steel"), stock(b, ["stock_white", "stock_yellow", "stock_red"]), axis="x")
    b.box(4, 4, 2, 12, 12, 6, c("counter_top"))
    upstairs(b, slabs, ph, x1, kinds=("lounge", "bed"))
    return b.save("building", 0, 380000, notes="Fish and chip takeaway, glowing FISH CHIPS fascia, white render upstairs.")


def shop_terrace_d():
    b = B("shop_terrace_d", 60, 54, 80)
    c = b.c
    slabs, ph, f, x1 = terrace(b, dict(fo=4, gh=26, n_up=2, R=74, par=4, wall="brick_brown", trim="stone_pale",
                                       glass="glass", frame="white", sill="stone_pale", win_w=8, win_h=13,
                                       win_n=2, mull=1, chim="brick_brown_dk", wins={0: [4, 41]}))
    gh = 26
    shopfront(b, f, gh, 3, c("green_dk"), c("green_dk"), c("green_dk"), c("glass"), 36, 8, c("green_dk"),
              mull=13, text="BOOKS", text_col=c("brass"), text_d=-1, fascia_h=7)
    # ground floor bay window (left of door) and a first floor bay
    f.bay(4, 29, 0, gh - 9, 4, c("green_dk"), c("glass"), c("green_dk"), floor=c("green_dk"))
    f.box(5, 2, 28, 5, -4, -4, c("green_dk"))      # riser
    zs = slabs[0]
    f.bay(19, 34, zs, zs + 21, 4, c("white"), c("glass"), c("slate"), floor=c("stone_pale"))
    # interior: bookshop
    b.partition("x", 15, 2, 51, 2, gh - 1, c("plaster"), door=(24, 31))
    bk = stock(b, ["stock_red", "stock_blue", "stock_green", "stock_yellow", "stock_purple", "stock_orange", "stock_brown"])
    for y in (12, 22, 32):
        b.shelf(20, y, 44, y + 2, 2, 20, c("wood_dk"), bk, axis="x")
    b.shelf(20, 48, 50, 50, 2, 20, c("wood_dk"), bk, axis="x")
    b.counter(47, 40, 52, 46, 2, c("wood_dk"), c("wood_lt"), h=6)
    b.table(46, 8, 2, 4, 8, c("wood_lt"), c("wood_dk"), h=4)             # display table in bay
    b.box(48, 9, 6, 49, 12, 6, c("stock_red")); b.box(48, 13, 6, 49, 15, 6, c("stock_blue"))
    b.shelf(3, 3, 7, 40, 2, 20, c("wood_dk"), bk, axis="y")
    upstairs(b, slabs, ph, x1, kinds=("desk", "lounge"))
    return b.save("building", 0, 460000, notes="Bookshop, dark green shopfront, ground bay window and first floor bay, brown brick.")


def build_shops():
    out = []
    for fn in (shop_terrace_a, shop_terrace_b, shop_terrace_c, shop_terrace_d):
        r = fn()
        print("built", r["name"], r["size"], r["voxels"])
        out.append(r)
    return out


def build():
    from models import downtown2
    return downtown2.build()
