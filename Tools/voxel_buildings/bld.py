"""bld: building helpers on top of voxlib (faces, windows, text, awnings, roofs, furniture, saving).

Axes: +X = building front, +Y = left of the front door, +Z up. All ranges inclusive.
"""
import json
import os
import sys

import numpy as np

sys.dont_write_bytecode = True
from voxlib import Grid, Palette, write_vox, read_vox, OUT_DIR  # noqa: E402

# ---------------------------------------------------------------- colours: key -> (rgb, kind)
COL = {
    # brick, render, stone, concrete
    "brick_red": ((190, 62, 46), "brick"), "brick_red_dk": ((150, 42, 34), "brick"),
    "brick_yellow": ((222, 196, 112), "brick"), "brick_yellow_dk": ((196, 168, 88), "brick"),
    "brick_brown": ((138, 88, 62), "brick"), "brick_brown_dk": ((104, 64, 46), "brick"),
    "brick_orange": ((214, 118, 60), "brick"),
    "render_white": ((246, 244, 236), "concrete"), "render_cream": ((248, 232, 184), "concrete"),
    "render_pink": ((244, 176, 190), "concrete"), "render_blue": ((150, 200, 240), "concrete"),
    "render_mint": ((160, 224, 196), "concrete"), "render_grey": ((200, 202, 206), "concrete"),
    "stone_pale": ((232, 222, 196), "stone"), "stone_mid": ((206, 194, 166), "stone"),
    "stone_dark": ((160, 150, 130), "stone"), "stone_grey": ((170, 172, 176), "stone"),
    "concrete": ((184, 186, 190), "concrete"), "concrete_lt": ((208, 210, 214), "concrete"),
    "concrete_dk": ((120, 124, 130), "concrete"), "concrete_floor": ((150, 152, 158), "concrete"),
    "tarmac": ((70, 72, 78), "concrete"),
    # glass
    "glass": ((54, 78, 108), "glass"), "glass_lt": ((84, 120, 156), "glass"),
    "glass_dk": ((36, 50, 72), "glass"),
    # painted things
    "white": ((250, 250, 250), "paint"), "black": ((36, 36, 42), "paint"),
    "red": ((226, 40, 44), "paint"), "red_dk": ((160, 24, 30), "paint"),
    "blue": ((30, 96, 220), "paint"), "blue_dk": ((18, 52, 140), "paint"),
    "navy": ((24, 38, 96), "paint"), "sky": ((120, 196, 255), "paint"),
    "green": ((36, 170, 80), "paint"), "green_dk": ((16, 84, 56), "paint"),
    "yellow": ((255, 212, 32), "paint"), "orange": ((255, 128, 24), "paint"),
    "pink": ((255, 120, 184), "paint"), "purple": ((148, 70, 200), "paint"),
    "teal": ((24, 170, 170), "paint"), "cream": ((255, 240, 200), "paint"),
    "mint": ((150, 235, 200), "paint"), "lilac": ((200, 170, 240), "paint"),
    "peach": ((255, 190, 150), "paint"), "grey": ((150, 152, 158), "paint"),
    "motorway_blue": ((16, 70, 170), "paint"),
    "copper_green": ((74, 190, 160), "metal"), "copper": ((190, 110, 60), "metal"),
    "slate": ((74, 82, 104), "stone"), "slate_dk": ((54, 60, 80), "stone"),
    "terracotta": ((206, 100, 64), "stone"),
    "tile_green": ((20, 96, 70), "paint"), "tile_green_lt": ((34, 128, 92), "paint"),
    # wood and interior
    "wood": ((176, 122, 70), "wood"), "wood_dk": ((112, 70, 40), "wood"),
    "wood_lt": ((226, 186, 120), "wood"), "wood_floor": ((204, 152, 96), "wood"),
    "plaster": ((240, 228, 204), "interior"), "plaster_pink": ((246, 196, 206), "interior"),
    "plaster_blue": ((190, 220, 244), "interior"), "plaster_green": ((196, 232, 208), "interior"),
    "plaster_yellow": ((250, 232, 160), "interior"),
    "carpet_red": ((176, 50, 60), "interior"), "carpet_blue": ((60, 90, 170), "interior"),
    "carpet_grey": ((120, 124, 140), "interior"), "sofa": ((60, 150, 160), "interior"),
    "bed_blue": ((90, 130, 220), "interior"), "bed_pink": ((240, 140, 170), "interior"),
    "linen": ((250, 250, 244), "interior"),
    "counter_top": ((236, 236, 240), "interior"), "desk": ((190, 150, 100), "interior"),
    "dark_metal": ((60, 64, 72), "metal"), "steel": ((150, 156, 168), "metal"),
    "steel_lt": ((200, 206, 216), "metal"), "iron": ((46, 50, 58), "metal"),
    "brass": ((236, 190, 70), "metal"), "chrome": ((220, 226, 236), "chrome"),
    # stock colours (cargo)
    "stock_red": ((230, 60, 60), "cargo"), "stock_blue": ((60, 120, 240), "cargo"),
    "stock_yellow": ((255, 214, 50), "cargo"), "stock_green": ((70, 200, 90), "cargo"),
    "stock_pink": ((255, 130, 190), "cargo"), "stock_orange": ((255, 150, 40), "cargo"),
    "stock_purple": ((160, 90, 220), "cargo"), "stock_white": ((245, 245, 245), "cargo"),
    "stock_teal": ((50, 200, 200), "cargo"), "stock_brown": ((150, 100, 60), "cargo"),
    # signs / lights
    "sign_white": ((255, 255, 245), "light_sign"), "sign_yellow": ((255, 220, 70), "light_sign"),
    "sign_red": ((255, 70, 60), "light_sign"), "sign_blue": ((90, 170, 255), "light_sign"),
    "sign_pink": ((255, 100, 200), "light_sign"), "sign_green": ((90, 255, 140), "light_sign"),
    "sign_orange": ((255, 160, 50), "light_sign"), "sign_cyan": ((80, 240, 240), "light_sign"),
    "lit_window": ((255, 236, 150), "light_sign"),
    "bulb": ((255, 244, 190), "light_sign"),
    "amber": ((255, 170, 30), "light_amber"),
    # misc
    "foliage": ((60, 170, 70), "foliage"), "foliage_lt": ((110, 210, 90), "foliage"),
    "flower_red": ((240, 60, 80), "foliage"), "flower_yellow": ((255, 220, 60), "foliage"),
    "rubber": ((40, 40, 46), "rubber"), "plastic_red": ((230, 50, 50), "plastic"),
    "plastic_white": ((245, 245, 245), "plastic"), "plastic_blue": ((60, 130, 240), "plastic"),
    "plastic_yellow": ((255, 215, 50), "plastic"),
    "cloth_red": ((230, 50, 60), "cloth"), "cloth_white": ((248, 248, 248), "cloth"),
    "cloth_blue": ((50, 110, 230), "cloth"), "cloth_yellow": ((255, 210, 50), "cloth"),
    "cloth_green": ((40, 170, 90), "cloth"), "cloth_pink": ((255, 140, 190), "cloth"),
    "cloth_orange": ((255, 140, 40), "cloth"), "cloth_navy": ((30, 50, 120), "cloth"),
    "cloth_teal": ((30, 170, 170), "cloth"),
    "fuel": ((255, 90, 30), "fuel"),
    "pump_body": ((20, 190, 190), "metal"), "pump_orange": ((255, 120, 20), "metal"),
    "cone": ((238, 190, 110), "paint"), "ice_pink": ((255, 150, 200), "paint"),
    "ice_cream": ((255, 246, 214), "paint"), "ice_choc": ((120, 70, 40), "paint"),
    "cherry": ((230, 20, 50), "paint"),
}

# 3x5 pixel font
_F = {
    "A": ".#.|#.#|###|#.#|#.#", "B": "##.|#.#|##.|#.#|##.", "C": ".##|#..|#..|#..|.##",
    "D": "##.|#.#|#.#|#.#|##.", "E": "###|#..|##.|#..|###", "F": "###|#..|##.|#..|#..",
    "G": ".##|#..|#.#|#.#|.##", "H": "#.#|#.#|###|#.#|#.#", "I": "###|.#.|.#.|.#.|###",
    "J": "..#|..#|..#|#.#|.#.", "K": "#.#|#.#|##.|#.#|#.#", "L": "#..|#..|#..|#..|###",
    "M": "#.#|###|###|#.#|#.#", "N": "###|#.#|#.#|#.#|#.#", "O": ".#.|#.#|#.#|#.#|.#.",
    "P": "##.|#.#|##.|#..|#..", "Q": ".#.|#.#|#.#|##.|.##", "R": "##.|#.#|##.|#.#|#.#",
    "S": ".##|#..|.#.|..#|##.", "T": "###|.#.|.#.|.#.|.#.", "U": "#.#|#.#|#.#|#.#|###",
    "V": "#.#|#.#|#.#|#.#|.#.", "W": "#.#|#.#|###|###|#.#", "X": "#.#|#.#|.#.|#.#|#.#",
    "Y": "#.#|#.#|.#.|.#.|.#.", "Z": "###|..#|.#.|#..|###", "&": ".#.|#.#|.##|#.#|.##",
    "0": "###|#.#|#.#|#.#|###", "1": ".#.|##.|.#.|.#.|###", "2": "##.|..#|.#.|#..|###",
    "3": "##.|..#|.#.|..#|##.", "4": "#.#|#.#|###|..#|..#", "5": "###|#..|##.|..#|##.",
    "6": ".##|#..|###|#.#|###", "7": "###|..#|.#.|.#.|.#.", "8": "###|#.#|###|#.#|###",
    "9": "###|#.#|###|..#|##.", "-": "...|...|###|...|...", "!": ".#.|.#.|.#.|...|.#.",
    ".": "...|...|...|...|.#.", "'": ".#.|.#.|...|...|...",
}


def text_width(s, scale=1, gap=1):
    w = 0
    for ch in s:
        w += (2 * scale if ch == " " else 3 * scale + gap)
    return max(0, w - gap)


def distribute(u0, u1, w, n):
    """n windows of width w evenly placed inside [u0, u1]; returns left edges (inclusive cells)."""
    gap = ((u1 - u0 + 1) - n * w) / (n + 1.0)
    return [int(round(u0 + gap * (i + 1) + w * i)) for i in range(n)]


class Face:
    """Facade coordinate system. +x face: u = y. +y face: u = (sx-1) - x so that u grows to the right
    as seen from outside. d = depth into the building (0 = outer wall surface, negative = outward)."""

    def __init__(self, b, side, off=0, lo=None, hi=None):
        self.b, self.side, self.off = b, side, off
        self.length = b.sy if side in ("+x", "-x") else b.sx
        self.lo = 0 if lo is None else lo
        self.hi = self.length - 1 if hi is None else hi

    def _m(self, u0, z0, u1, z1, d0, d1):
        u0, u1 = sorted((u0, u1))
        d0, d1 = sorted((d0, d1))
        z0, z1 = sorted((z0, z1))
        u0, u1 = max(u0, self.lo), min(u1, self.hi)
        if u0 > u1:
            return None
        if self.side == "+x":
            X = self.b.sx - 1 - self.off
            return (X - d1, u0, z0, X - d0, u1, z1)
        if self.side == "-x":
            X = self.off
            return (X + d0, self.b.sy - 1 - u1, z0, X + d1, self.b.sy - 1 - u0, z1)
        if self.side == "-y":
            Y = self.off
            return (u0, Y + d0, z0, u1, Y + d1, z1)
        Y = self.b.sy - 1 - self.off
        return (self.b.sx - 1 - u1, Y - d1, z0, self.b.sx - 1 - u0, Y - d0, z1)

    def box(self, u0, z0, u1, z1, d0, d1, c, mode="set"):
        m = self._m(u0, z0, u1, z1, d0, d1)
        if m is not None:
            self.b.g.box(*m, c, mode)

    def carve(self, u0, z0, u1, z1, d0=0, d1=1):
        self.box(u0, z0, u1, z1, d0, d1, 0)

    def at(self, u, z, d, c):
        self.box(u, z, u, z, d, d, c)

    def get(self, u, z, d):
        m = self._m(u, z, u, z, d, d)
        return 0 if m is None else self.b.g.get(m[0], m[1], m[2])

    # ---- features
    def window(self, u, z, w, h, glass, frame, mull=0, transom=0, sill=None, lintel=None, d1=1):
        """Window with outer frame ring at d=0 (1 voxel), glass, optional vertical mullion count
        (mull = number of vertical bars) and a horizontal transom row (z offset from bottom)."""
        self.box(u, z, u + w - 1, z + h - 1, 0, d1, glass)
        if frame is not None:
            self.box(u, z, u + w - 1, z, 0, 0, frame)
            self.box(u, z + h - 1, u + w - 1, z + h - 1, 0, 0, frame)
            self.box(u, z, u, z + h - 1, 0, 0, frame)
            self.box(u + w - 1, z, u + w - 1, z + h - 1, 0, 0, frame)
            for i in range(mull):
                uu = u + int(round((i + 1) * (w - 1) / (mull + 1.0)))
                self.box(uu, z, uu, z + h - 1, 0, 0, frame)
            if transom:
                self.box(u, z + transom, u + w - 1, z + transom, 0, 0, frame)
        if sill is not None:
            self.box(u - 1, z - 1, u + w, z - 1, -1, 0, sill)
        if lintel is not None:
            self.box(u - 1, z + h, u + w, z + h, -1, 0, lintel)

    def door(self, u, z, w, h, panel, glass=None, frame=None):
        self.box(u, z, u + w - 1, z + h - 1, 0, 1, panel)
        if glass is not None:
            self.box(u + 1, z + h // 3, u + w - 2, z + h - 2, 0, 1, glass)
        if frame is not None:
            self.box(u - 1, z, u - 1, z + h, 0, 1, frame)
            self.box(u + w, z, u + w, z + h, 0, 1, frame)
            self.box(u - 1, z + h, u + w, z + h, 0, 1, frame)

    def text(self, s, u, z, c, scale=1, d0=0, d1=0, gap=1):
        """Draw text with left edge at u and bottom row at z (letters are 5*scale tall)."""
        cu = u
        for ch in s:
            if ch == " ":
                cu += 2 * scale
                continue
            rows = _F[ch].split("|")
            for r, row in enumerate(rows):
                for q, px in enumerate(row):
                    if px == "#":
                        zz = z + (4 - r) * scale
                        uu = cu + q * scale
                        self.box(uu, zz, uu + scale - 1, zz + scale - 1, d0, d1, c)
            cu += 3 * scale + gap
        return cu

    def centred_text(self, s, u0, u1, z, c, scale=1, d0=0, d1=0):
        w = text_width(s, scale)
        self.text(s, (u0 + u1 + 1 - w) // 2, z, c, scale, d0, d1)

    def awning(self, u0, u1, z_top, proj, drop, colors, stripe=3, slope=2):
        """Striped sloping awning attached to the wall (d=-1..-proj). Top edge at z_top at the wall,
        falling by one voxel every `slope` voxels outward, with a 2-high valance."""
        for u in range(u0, u1 + 1):
            c = colors[((u - u0) // stripe) % len(colors)]
            for k in range(proj):
                z = z_top - k // slope
                self.box(u, z - 1, u, z, -(k + 1), -(k + 1), c)
            zv = z_top - (proj - 1) // slope
            self.box(u, zv - drop, u, zv, -proj, -proj, c)

    def disc(self, u, z, r, d0, d1, c):
        for uu in range(int(u - r - 1), int(u + r + 2)):
            for zz in range(int(z - r - 1), int(z + r + 2)):
                if (uu + 0.5 - u) ** 2 + (zz + 0.5 - z) ** 2 <= r * r:
                    self.box(uu, zz, uu, zz, d0, d1, c)

    def courses(self, z0, z1, step, c, u0=0, u1=None, d=0):
        """Whole-row course lines (recolours existing wall cells only)."""
        u1 = self.length - 1 if u1 is None else u1
        for z in range(z0, z1 + 1, step):
            self.box(u0, z, u1, z, d, d, c, "solid")

    def bay(self, u0, u1, z0, z1, proj, frame, glass, roof, floor=None, inner=None):
        """Projecting bay window (box shaped), hollow, open to the room behind."""
        self.carve(u0 + 1, z0 + 2, u1 - 1, z1 - 2, 0, 1)
        # shell
        self.box(u0, z0, u1, z0 + 1, -proj, -1, floor if floor is not None else frame)
        self.box(u0, z1 - 1, u1, z1, -proj, -1, roof)
        # front and side panes
        self.box(u0, z0 + 2, u1, z1 - 2, -proj, -proj, glass)
        self.box(u0, z0 + 2, u0, z1 - 2, -proj, -1, glass)
        self.box(u1, z0 + 2, u1, z1 - 2, -proj, -1, glass)
        # frames: corners and transom
        for u in (u0, u1):
            self.box(u, z0 + 2, u, z1 - 2, -proj, -proj, frame)
        self.box(u0, z0 + 2, u1, z0 + 2, -proj, -proj, frame)
        self.box(u0, z1 - 2, u1, z1 - 2, -proj, -proj, frame)
        for k in range(1, 3):
            uu = u0 + k * (u1 - u0) // 3
            self.box(uu, z0 + 2, uu, z1 - 2, -proj, -proj, frame)
        # clear the inside of the bay
        self.carve(u0 + 1, z0 + 2, u1 - 1, z1 - 2, -proj + 1, -1)


class B:
    def __init__(self, name, sx, sy, sz):
        self.name, self.sx, self.sy, self.sz = name, sx, sy, sz
        self.g = Grid(sx, sy, sz)
        self.pal = Palette()
        self.tints = {}

    def c(self, key):
        rgb, kind = COL[key]
        return self.pal.add(key, rgb, kind)

    def tint(self, name, v=1.0):
        return self.pal.paint(name, v)

    def box(self, x0, y0, z0, x1, y1, z1, c, mode="set"):
        self.g.box(x0, y0, z0, x1, y1, z1, c, mode)

    def face(self, side="+x", off=0, lo=None, hi=None):
        return Face(self, side, off, lo, hi)

    # ---- structure
    def shell(self, x0, y0, x1, y1, z0, z1, wall, slabs=(), floorc=None, roofc=None, skin=None, t=2):
        """Hollow building box with 2 thick walls; slabs = list of slab bottom z (2 thick); roof slab
        is the top t layers of the box (z1-1..z1) unless roofc is None. Interior wall skin recoloured."""
        g = self.g
        g.box(x0, y0, z0, x1, y1, z1, wall)
        g.box(x0 + t, y0 + t, z0 + t, x1 - t, y1 - t, z1 - t, 0)
        if roofc is not None:
            g.box(x0, y0, z1 - 1, x1, y1, z1, roofc)
        g.box(x0, y0, z0, x1, y1, z0 + 1, floorc if floorc is not None else wall)
        for zs in slabs:
            g.box(x0 + 1, y0 + 1, zs, x1 - 1, y1 - 1, zs + 1, floorc if floorc is not None else wall)
        if skin is not None:
            top = z1 - 2
            g.box(x0 + 1, y0 + 1, z0 + 2, x1 - 1, y0 + 1, top, skin, "solid")
            g.box(x0 + 1, y1 - 1, z0 + 2, x1 - 1, y1 - 1, top, skin, "solid")
            g.box(x0 + 1, y0 + 1, z0 + 2, x0 + 1, y1 - 1, top, skin, "solid")
            g.box(x1 - 1, y0 + 1, z0 + 2, x1 - 1, y1 - 1, top, skin, "solid")

    def partition(self, axis, pos, a0, a1, z0, z1, c, door=None, t=1):
        """Interior wall. axis 'x': wall at x=pos spanning y a0..a1; axis 'y': at y=pos spanning x.
        door = (lo, hi) gap in the span coordinate (height 12 from z0)."""
        if axis == "x":
            self.g.box(pos, a0, z0, pos + t - 1, a1, z1, c)
            if door:
                self.g.box(pos, door[0], z0, pos + t - 1, door[1], z0 + 11, 0)
        else:
            self.g.box(a0, pos, z0, a1, pos + t - 1, z1, c)
            if door:
                self.g.box(door[0], pos, z0, door[1], pos + t - 1, z0 + 11, 0)

    # ---- furniture (all sit on a floor at z, so they attach to it)
    def counter(self, x0, y0, x1, y1, z, body, top, h=5):
        self.box(x0, y0, z, x1, y1, z + h - 2, body)
        self.box(x0, y0, z + h - 1, x1, y1, z + h - 1, top)

    def shelf(self, x0, y0, x1, y1, z, h, frame, stock, axis="y"):
        """Shelving unit: frame box with open shelves every 4 voxels carrying coloured stock.
        Long side runs along `axis`."""
        g = self.g
        g.box(x0, y0, z, x1, y1, z + h - 1, frame)
        # carve shelf bays (keep 1 voxel frame at the ends and planks every 4)
        if axis == "y":
            ya, yb = y0 + 1, y1 - 1
            for zz in range(z + 1, z + h - 1):
                if (zz - z) % 4 != 0:
                    g.box(x0, ya, zz, x1, yb, zz, 0)
            k = 0
            for zz in range(z + 1, z + h - 1):
                if (zz - z) % 4 != 0:
                    for yy in range(ya, yb + 1):
                        if ((yy + k) // 2) % 3 != 2 and (zz - z) % 4 in (1, 2):
                            col = stock[((yy + k) // 2 + zz) % len(stock)]
                            g.box(x0, yy, zz, x1, yy, zz, col)
                k += 1
        else:
            xa, xb = x0 + 1, x1 - 1
            for zz in range(z + 1, z + h - 1):
                if (zz - z) % 4 != 0:
                    g.box(xa, y0, zz, xb, y1, zz, 0)
            k = 0
            for zz in range(z + 1, z + h - 1):
                if (zz - z) % 4 != 0:
                    for xx in range(xa, xb + 1):
                        if ((xx + k) // 2) % 3 != 2 and (zz - z) % 4 in (1, 2):
                            col = stock[((xx + k) // 2 + zz) % len(stock)]
                            g.box(xx, y0, zz, xx, y1, zz, col)
                k += 1

    def table(self, x, y, z, w, d, top, leg=None, h=5):
        leg = top if leg is None else leg
        for (xx, yy) in ((x, y), (x + w - 1, y), (x, y + d - 1), (x + w - 1, y + d - 1)):
            self.box(xx, yy, z, xx, yy, z + h - 2, leg)
        self.box(x, y, z + h - 1, x + w - 1, y + d - 1, z + h - 1, top)

    def bed(self, x, y, z, length, width, frame, cover, along="x"):
        if along == "x":
            self.box(x, y, z, x + length - 1, y + width - 1, z + 2, frame)
            self.box(x + 1, y + 1, z + 3, x + length - 2, y + width - 2, z + 3, cover)
            self.box(x, y, z + 3, x, y + width - 1, z + 5, frame)  # headboard
            self.box(x + 1, y + 1, z + 4, x + 2, y + width - 2, z + 4, self.c("linen"))
        else:
            self.box(x, y, z, x + width - 1, y + length - 1, z + 2, frame)
            self.box(x + 1, y + 1, z + 3, x + width - 2, y + length - 2, z + 3, cover)
            self.box(x, y, z + 3, x + width - 1, y, z + 5, frame)
            self.box(x + 1, y + 1, z + 4, x + width - 2, y + 2, z + 4, self.c("linen"))

    def desk(self, x, y, z, w, d, top, body, h=5, comp=True):
        self.box(x, y, z, x + w - 1, y + d - 1, z + h - 2, body)
        self.box(x, y, z + h - 1, x + w - 1, y + d - 1, z + h - 1, top)
        if comp:
            self.box(x + w // 2 - 1, y + d // 2 - 1, z + h, x + w // 2, y + d // 2, z + h, self.c("dark_metal"))
            self.box(x + w // 2 - 1, y + d // 2 + 1, z + h, x + w // 2, y + d // 2 + 1, z + h + 1, self.c("glass_lt"))

    def chair(self, x, y, z, c, back="x+"):
        self.box(x, y, z, x + 1, y + 1, z + 2, c)
        if back == "x+":
            self.box(x + 1, y, z + 3, x + 1, y + 1, z + 4, c)
        elif back == "x-":
            self.box(x, y, z + 3, x, y + 1, z + 4, c)
        elif back == "y+":
            self.box(x, y + 1, z + 3, x + 1, y + 1, z + 4, c)
        else:
            self.box(x, y, z + 3, x + 1, y, z + 4, c)

    def sofa(self, x, y, z, length, depth, c, along="y"):
        if along == "y":
            self.box(x, y, z, x + depth - 1, y + length - 1, z + 2, c)
            self.box(x, y, z + 3, x, y + length - 1, z + 5, c)
        else:
            self.box(x, y, z, x + length - 1, y + depth - 1, z + 2, c)
            self.box(x, y, z + 3, x + length - 1, y, z + 5, c)

    # ---- roofs
    def gable(self, x0, y0, x1, y1, zbase, c, rise=1, run=1, ridge="y", t=2, cap=None, eave=0):
        """Pitched roof sheet 2 thick, ridge along y (slope in x) or along x. Peaks at the middle."""
        g = self.g
        if ridge == "y":
            mid = (x0 + x1) / 2.0
            for x in range(x0 - eave, x1 + eave + 1):
                dd = min(x - (x0 - eave), (x1 + eave) - x)
                h = int(dd * rise / run)
                g.box(x, y0, zbase + h, x, y1, zbase + h + t - 1, c)
            if cap is not None:
                pass
        else:
            for y in range(y0 - eave, y1 + eave + 1):
                dd = min(y - (y0 - eave), (y1 + eave) - y)
                h = int(dd * rise / run)
                g.box(x0, y, zbase + h, x1, y, zbase + h + t - 1, c)

    def gable_ends(self, x0, y0, x1, y1, zbase, c, rise=1, run=1, ridge="y", t=2):
        """Triangular gable-end walls (2 thick) below a gable roof sheet, closing it at the low-y/high-y ends."""
        g = self.g
        if ridge == "y":
            for x in range(x0, x1 + 1):
                dd = min(x - x0, x1 - x)
                h = int(dd * rise / run)
                g.box(x, y0, zbase, x, y0 + t - 1, zbase + h, c)
                g.box(x, y1 - t + 1, zbase, x, y1, zbase + h, c)
        else:
            for y in range(y0, y1 + 1):
                dd = min(y - y0, y1 - y)
                h = int(dd * rise / run)
                g.box(x0, y, zbase, x0 + t - 1, y, zbase + h, c)
                g.box(x1 - t + 1, y, zbase, x1, y, zbase + h, c)

    def hip(self, x0, y0, x1, y1, zbase, c, rise, run, t=2, cap=None):
        """Hipped roof sheet (2 thick) over the box; height grows rise/run per voxel inwards, up to cap."""
        sx, sy = self.sx, self.sy
        X, Y = np.ogrid[0:sx, 0:sy]
        dmin = np.minimum(np.minimum(X - x0, x1 - X), np.minimum(Y - y0, y1 - Y))
        inside = (X >= x0) & (X <= x1) & (Y >= y0) & (Y <= y1)
        h = (np.maximum(dmin, 0) * rise // run)
        if cap is not None:
            h = np.minimum(h, cap)
        for xx, yy in np.argwhere(inside):
            z = zbase + int(h[xx, yy])
            self.g.a[xx, yy, z:z + t] = c

    def chimney(self, x, y, z0, z1, w, c, cap=None, pot=None):
        self.box(x, y, z0, x + w - 1, y + w - 1, z1, c)
        if cap is not None:
            self.box(x - 1, y - 1, z1 + 1, x + w, y + w, z1 + 1, cap)
        if pot is not None:
            top = z1 + (2 if cap is not None else 1)
            for dx in (0, w - 1):
                for dy in (0, w - 1):
                    self.box(x + dx, y + dy, top, x + dx, y + dy, top + 1, pot)

    # ---- round shapes (horizontal slices)
    def disc(self, cx, cy, z, r, c, r_in=None, mode="set", z1=None):
        sx, sy = self.sx, self.sy
        X, Y = np.ogrid[0:sx, 0:sy]
        d2 = (X + 0.5 - cx) ** 2 + (Y + 0.5 - cy) ** 2
        m = d2 <= r * r
        if r_in is not None:
            m &= d2 > r_in * r_in
        for zz in range(z, (z if z1 is None else z1) + 1):
            if 0 <= zz < self.sz:
                sub = self.g.a[:, :, zz]
                if mode == "set":
                    sub[m] = c
                elif mode == "empty":
                    sub[m & (sub == 0)] = c
                elif mode == "solid":
                    sub[m & (sub != 0)] = c

    def save(self, category, ground_z, value, notes="", default_tint=None, out_dir=None, mass=0):
        return save_building(self, value, notes, default_tint, out_dir, mass)


# ---------------------------------------------------------------- connectivity + saving
def grounded_check(g):
    """Return number of filled voxels NOT 6-connected to a z=0 voxel (frontier BFS)."""
    f = g.a != 0
    seen = np.zeros_like(f)
    seen[:, :, 0] = f[:, :, 0]
    front = np.argwhere(seen)
    sx, sy, sz = f.shape
    dirs = np.array([(1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0), (0, 0, 1), (0, 0, -1)])
    while len(front):
        nb = (front[:, None, :] + dirs[None, :, :]).reshape(-1, 3)
        ok = ((nb >= 0) & (nb < np.array([sx, sy, sz]))).all(1)
        nb = nb[ok]
        nb = nb[f[nb[:, 0], nb[:, 1], nb[:, 2]] & ~seen[nb[:, 0], nb[:, 1], nb[:, 2]]]
        if not len(nb):
            break
        nb = np.unique(nb, axis=0)
        seen[nb[:, 0], nb[:, 1], nb[:, 2]] = True
        front = nb
    return int((f & ~seen).sum()), np.argwhere(f & ~seen)


def save_building(b, value, notes="", default_tint=None, out_dir=None, mass=0):
    out_dir = out_dir or OUT_DIR
    os.makedirs(out_dir, exist_ok=True)
    g, pal, name = b.g, b.pal, b.name
    a = g.a
    used = sorted(int(v) for v in np.unique(a) if v)
    assert used, name + ": empty"
    assert max(used) <= len(pal.entries) and max(used) <= 127, (name, used)
    lo, hi = g.bbox()
    size = list(g.size)
    if tuple(lo) != (0, 0, 0):
        raise SystemExit("%s: bbox min %s is not at origin" % (name, lo))
    if tuple(hi + 1) != tuple(size):
        print("  note %s: trailing empty space, bbox %s vs grid %s (cropping)" % (name, tuple(hi + 1), size))
        g.a = a = a[:hi[0] + 1, :hi[1] + 1, :hi[2] + 1].copy()
        size = list(g.size)
    for s in size:
        assert s <= 255, name
    bad, where = grounded_check(g)
    if bad:
        w = where
        raise SystemExit("%s: %d voxels not connected to ground, e.g. %s (min %s max %s)" %
                         (name, bad, w[0].tolist(), w.min(0).tolist(), w.max(0).tolist()))
    for key in ("fuel",):
        if key in pal.by_name and not g.fuel_enclosed(pal.by_name[key]):
            raise SystemExit(name + ": fuel not fully enclosed")
    materials = {str(i): pal.entries[i - 1]["kind"] for i in used}
    tint = {str(i): pal.entries[i - 1]["tint"] for i in used if pal.entries[i - 1]["tint"] is not None}
    meta = {"name": name, "category": "building", "size_vox": size, "ground_z_vox": 0,
            "materials": materials}
    if tint:
        meta["tint"] = tint
        if default_tint is not None:
            meta["default_tint"] = list(default_tint)
    meta["mass_kg"] = mass
    meta["value"] = value
    if notes:
        meta["notes"] = notes
    write_vox(os.path.join(out_dir, name + ".vox"), g, pal)
    with open(os.path.join(out_dir, name + ".json"), "w") as f:
        json.dump(meta, f, indent=2)
    r, _ = read_vox(os.path.join(out_dir, name + ".vox"))
    assert (r == a).all(), name + ": round trip mismatch"
    return dict(name=name, size=size, voxels=g.count(), palette=len(used))
