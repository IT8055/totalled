"""Village theme shared helpers: extra colours, hash noise, pitched roofs, stone textures, windows."""
import sys
import os
import math

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from bld import B, distribute  # noqa: E402,F401

EXTRA = {
    "thatch": ((222, 178, 74), "wood"), "thatch_dk": ((184, 136, 50), "wood"),
    "thatch_lt": ((242, 208, 112), "wood"), "thatch_cap": ((166, 118, 44), "wood"),
    "whitewash": ((250, 247, 238), "concrete"), "whitewash_sh": ((232, 228, 214), "concrete"),
    "honey": ((228, 182, 102), "stone"), "honey_dk": ((200, 150, 78), "stone"),
    "honey_lt": ((242, 206, 132), "stone"),
    "stoneslate": ((150, 138, 120), "stone"), "stoneslate_lt": ((178, 164, 140), "stone"),
    "stoneslate_dk": ((120, 108, 94), "stone"),
    "clay_tile": ((204, 88, 54), "stone"), "clay_tile_dk": ((168, 64, 40), "stone"),
    "clay_tile_lt": ((222, 112, 70), "stone"),
    "timber": ((58, 44, 36), "wood"),
    "gstone": ((156, 158, 160), "stone"), "gstone_dk": ((122, 124, 128), "stone"),
    "gstone_lt": ((186, 188, 188), "stone"), "gstone_warm": ((170, 164, 150), "stone"),
    "tar": ((52, 44, 40), "wood"), "tar_lt": ((72, 62, 56), "wood"),
    "hay": ((234, 202, 98), "wood"), "hay_dk": ((200, 164, 66), "wood"),
    "corr": ((120, 128, 134), "metal"), "corr_lt": ((152, 160, 166), "metal"),
    "leaf1": ((52, 142, 58), "foliage"), "leaf2": ((78, 172, 72), "foliage"),
    "leaf3": ((36, 112, 52), "foliage"), "leaf4": ((112, 194, 84), "foliage"),
    "blossom": ((252, 250, 244), "foliage"), "bramble": ((118, 44, 96), "foliage"),
    "berry": ((196, 30, 62), "foliage"), "stem": ((98, 70, 44), "wood"),
    "ds1": ((156, 146, 124), "stone"), "ds2": ((130, 120, 102), "stone"),
    "ds3": ((176, 166, 144), "stone"), "dsgap": ((72, 66, 58), "stone"),
    "moss": ((98, 140, 70), "foliage"),
    "rose": ((228, 64, 94), "foliage"), "rose_pink": ((250, 140, 170), "foliage"),
    "sg_red": ((214, 40, 56), "glass"), "sg_blue": ((40, 80, 214), "glass"),
    "sg_green": ((40, 170, 90), "glass"), "sg_yellow": ((250, 206, 50), "glass"),
    "sg_purple": ((140, 60, 190), "glass"), "lead": ((70, 74, 84), "metal"),
    "gold": ((255, 204, 56), "metal"), "clockface": ((252, 246, 220), "paint"),
    "door_green": ((40, 120, 78), "paint"), "door_red": ((196, 40, 44), "paint"),
    "door_blue": ((54, 100, 190), "paint"), "door_yellow": ((240, 190, 40), "paint"),
    "pub_green": ((28, 82, 60), "paint"), "post_red": ((214, 28, 36), "paint"),
    "turnip": ((196, 120, 220), "paint"), "pave": ((190, 182, 166), "stone"),
    "pave_dk": ((160, 152, 136), "stone"), "path": ((200, 176, 130), "stone"),
    "slate_blue": ((84, 92, 116), "stone"), "slate_blue_dk": ((60, 68, 90), "stone"),
    "oak": ((140, 98, 58), "wood"), "oak_dk": ((96, 64, 38), "wood"),
    "apple": ((220, 50, 40), "cargo"), "pear": ((170, 206, 60), "cargo"),
    "carrot": ((250, 130, 30), "cargo"), "cabbage": ((90, 190, 80), "cargo"),
    "paper": ((236, 236, 228), "paint"), "bell": ((214, 160, 50), "metal"),
}


def col(b, key):
    if key in EXTRA:
        rgb, kind = EXTRA[key]
        return b.pal.add(key, rgb, kind)
    return b.c(key)


def hv(x, y, z=0, n=2, salt=0):
    """Cheap deterministic hash noise in 0..n-1."""
    h = (x * 73856093) ^ (y * 19349663) ^ (z * 83492791) ^ (salt * 2654435761)
    h ^= h >> 13
    h = (h * 1274126177) & 0xFFFFFFFF
    h ^= h >> 16
    return h % n


# ------------------------------------------------------------------ roofs
def pitched(b, x0, x1, y0, y1, zb, t, slope, pick, rnd=0, end_round=0, cap=None):
    """Roof sheet, ridge along Y, slope in X. pick(x, y, z) -> colour. rnd raises the underside of the
    eaves (rounded profile). end_round raises the underside at the gable ends. Returns bottom(x)."""
    g = b.g
    maxdd = (x1 - x0) // 2

    def bottom(x):
        dd = min(x - x0, x1 - x)
        return zb + int(dd * slope) + max(0, rnd - dd)

    for x in range(x0, x1 + 1):
        bot = bottom(x)
        dd = min(x - x0, x1 - x)
        top = bot + t - 1 - max(0, rnd - dd)  # keep top surface smooth
        top = zb + int(dd * slope) + t - 1
        for y in range(y0, y1 + 1):
            e = min(y - y0, y1 - y)
            bb = bot + max(0, end_round - e)
            for z in range(bb, top + 1):
                g.a[x, y, z] = pick(x, y, z)
        if cap is not None and dd >= maxdd:
            for y in range(y0, y1 + 1):
                if top + 1 < b.sz:
                    g.a[x, y, top + 1] = cap(x, y, top + 1)
    return bottom


def pitched_x(b, x0, x1, y0, y1, zb, t, slope, pick, rnd=0, end_round=0, cap=None):
    """Roof sheet, ridge along X, slope in Y."""
    g = b.g
    maxdd = (y1 - y0) // 2

    def bottom(y):
        dd = min(y - y0, y1 - y)
        return zb + int(dd * slope) + max(0, rnd - dd)

    for y in range(y0, y1 + 1):
        dd = min(y - y0, y1 - y)
        bot = bottom(y)
        top = zb + int(dd * slope) + t - 1
        for x in range(x0, x1 + 1):
            e = min(x - x0, x1 - x)
            bb = bot + max(0, end_round - e)
            for z in range(bb, top + 1):
                g.a[x, y, z] = pick(x, y, z)
        if cap is not None and dd >= maxdd:
            for x in range(x0, x1 + 1):
                if top + 1 < b.sz:
                    g.a[x, y, top + 1] = cap(x, y, top + 1)
    return bottom


def gable_fill(b, wx0, wx1, ya, yb, zfrom, bottom_fn, wall_t, pick):
    """Fill gable-end walls (thickness wall_t) at y=ya (low) and y=yb (high) for x in wx0..wx1 up to the
    roof underside bottom_fn(x)."""
    g = b.g
    for x in range(wx0, wx1 + 1):
        for z in range(zfrom, bottom_fn(x)):
            for k in range(wall_t):
                g.a[x, ya + k, z] = pick(x, ya + k, z)
                g.a[x, yb - k, z] = pick(x, yb - k, z)


# ------------------------------------------------------------------ stone textures
def stone_pick_factory(b, keys, mortar, course=4, blk=7):
    cols = [col(b, k) for k in keys]
    mc = col(b, mortar)

    def pick(x, y, z):
        u = x + y
        crs = z // course
        off = (crs % 2) * (blk // 2)
        bid = (u + off) // blk
        if (u + off) % blk == 0 and z % course != 0:
            return mc
        if z % course == 0:
            return mc if hv(bid, crs, 3, 3) == 0 else cols[hv(bid, crs, 1, len(cols))]
        return cols[hv(bid, crs, 2, len(cols))]
    return pick


def fill_wall(b, x0, y0, z0, x1, y1, z1, pick):
    g = b.g
    for x in range(x0, x1 + 1):
        for y in range(y0, y1 + 1):
            for z in range(z0, z1 + 1):
                g.a[x, y, z] = pick(x, y, z)


def recolour_walls(b, x0, y0, z0, x1, y1, z1, pick, t=2):
    """Recolour the outer t layers of an existing hollow box wall (only filled voxels)."""
    g = b.g
    for x in range(x0, x1 + 1):
        for y in range(y0, y1 + 1):
            if (x - x0 < t or x1 - x < t or y - y0 < t or y1 - y < t):
                for z in range(z0, z1 + 1):
                    if g.a[x, y, z]:
                        g.a[x, y, z] = pick(x, y, z)


# ------------------------------------------------------------------ windows
def diamond_window(f, u, z, w, h, glass, lead, frame):
    f.box(u, z, u + w - 1, z + h - 1, 0, 1, glass)
    for i in range(w):
        for j in range(h):
            if (i + j) % 3 == 0 or (i - j) % 3 == 0:
                f.at(u + i, z + j, 0, lead)
    f.box(u - 1, z - 1, u + w, z - 1, -1, 0, frame)
    f.box(u - 1, z + h, u + w, z + h, -1, 0, frame)
    f.box(u - 1, z, u - 1, z + h - 1, -1, 0, frame)
    f.box(u + w, z, u + w, z + h - 1, -1, 0, frame)


def arch_window(f, u, z0, w, hs, glass_cols, lead, frame, sill=None, d1=1):
    """Pointed arch window: straight part hs tall then a pointed head. glass_cols colours cycle per pane
    (2 columns wide), lead lines between."""
    heads = [min(i, w - 1 - i) for i in range(w)]
    for i in range(w):
        top = z0 + hs - 1 + heads[i]
        for z in range(z0, top + 1):
            pane = (i // 2) + (z - z0) // 5
            c = glass_cols[pane % len(glass_cols)]
            if i % 2 == 1 and w > 3 and i == w // 2:
                c = lead
            if (z - z0) % 5 == 4:
                c = lead
            f.box(i + u, z, i + u, z, 0, d1, c)
        # stone surround above the head (relief)
        f.box(i + u, top + 1, i + u, top + 1, -1, 0, frame)
    f.box(u - 1, z0, u - 1, z0 + hs - 1 + 0, -1, 0, frame)
    f.box(u + w, z0, u + w, z0 + hs - 1, -1, 0, frame)
    for i in range(w):
        pass
    # shoulders
    f.box(u - 1, z0 + hs, u - 1, z0 + hs, -1, 0, frame)
    f.box(u + w, z0 + hs, u + w, z0 + hs, -1, 0, frame)
    if sill is not None:
        f.box(u - 1, z0 - 1, u + w, z0 - 1, -2, 0, sill)


def octagon_d(dx, dy):
    """Octagonal 'radius' (apothem-style distance) for offsets from centre."""
    ax, ay = abs(dx), abs(dy)
    return max(ax, ay, (ax + ay) / math.sqrt(2.0))


def flowerbed(b, x0, y0, x1, y1, z, cols, soil=None):
    soil = soil if soil is not None else col(b, "wood_dk")
    b.box(x0, y0, z, x1, y1, z, soil)
    for x in range(x0, x1 + 1):
        for y in range(y0, y1 + 1):
            h = hv(x, y, 5, 4)
            if h == 0:
                b.g.a[x, y, z + 1] = col(b, "leaf1")
            elif h == 1:
                b.g.a[x, y, z + 1] = cols[hv(x, y, 9, len(cols))]
            elif h == 2:
                b.g.a[x, y, z + 1] = col(b, "leaf2")
