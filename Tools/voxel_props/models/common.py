"""Shared helpers for the TOTALLED props and pedestrians."""
import json
import math
import os

import numpy as np

from voxlib import Grid, Palette, write_vox, read_vox, OUT_DIR, KINDS

COL = {
    "steel": ((150, 158, 168), "metal"), "dsteel": ((92, 100, 110), "metal"),
    "lsteel": ((196, 202, 210), "metal"), "iron": ((36, 38, 44), "metal"),
    "black": ((28, 28, 32), "plastic"), "rubber": ((30, 30, 32), "rubber"),
    "grey": ((120, 124, 130), "plastic"),
    "white": ((242, 242, 238), "paint"), "red": ((214, 28, 32), "paint"),
    "dred": ((150, 20, 28), "paint"), "blue": ((30, 92, 210), "paint"),
    "dblue": ((20, 44, 120), "paint"), "green": ((40, 170, 72), "paint"),
    "dgreen": ((22, 98, 54), "paint"), "yellow": ((255, 208, 20), "paint"),
    "orange": ((255, 122, 20), "paint"), "pink": ((255, 120, 185), "paint"),
    "purple": ((140, 70, 200), "paint"), "cream": ((246, 232, 190), "paint"),
    "tan": ((222, 176, 110), "paint"), "dtan": ((190, 140, 80), "paint"),
    "glass": ((46, 66, 96), "glass"), "water": ((52, 128, 196), "glass"),
    "wood": ((176, 116, 58), "wood"), "dwood": ((120, 76, 40), "wood"),
    "lwood": ((224, 174, 102), "wood"),
    "concrete": ((176, 176, 170), "concrete"), "dconc": ((126, 126, 124), "concrete"),
    "stone": ((196, 186, 168), "stone"), "soil": ((96, 64, 40), "stone"),
    "foliage": ((54, 172, 62), "foliage"), "dfol": ((34, 128, 50), "foliage"),
    "lfol": ((112, 208, 70), "foliage"),
    "fl_red": ((235, 40, 50), "foliage"), "fl_yellow": ((255, 215, 40), "foliage"),
    "fl_pink": ((255, 110, 190), "foliage"), "fl_purple": ((150, 70, 220), "foliage"),
    "fl_white": ((250, 250, 245), "foliage"), "fl_orange": ((255, 140, 30), "foliage"),
    "skin": ((240, 192, 152), "skin"), "dskin": ((190, 130, 90), "skin"),
    "amber": ((255, 170, 0), "light_amber"), "lred": ((255, 40, 30), "light_tail"),
    "lgreen": ((40, 255, 100), "light_sign"), "lwhite": ((255, 250, 215), "light_head"),
    "fuel": ((255, 60, 200), "fuel"),
    "rubble": ((140, 134, 128), "cargo"), "rubble2": ((176, 84, 60), "cargo"),
    "rubble3": ((200, 190, 160), "cargo"),
    "fr_red": ((230, 40, 40), "cargo"), "fr_orange": ((255, 140, 20), "cargo"),
    "fr_green": ((110, 200, 40), "cargo"), "fr_yellow": ((255, 224, 40), "cargo"),
    "fr_purple": ((130, 50, 160), "cargo"),
    "candy_pink": ((255, 100, 170), "cargo"), "candy_green": ((80, 220, 120), "cargo"),
    "candy_yellow": ((255, 224, 60), "cargo"), "candy_blue": ((70, 150, 255), "cargo"),
    "cloth_white": ((246, 246, 242), "cloth"), "cloth_red": ((220, 40, 50), "cloth"),
    "cloth_blue": ((40, 100, 220), "cloth"), "cloth_yellow": ((255, 205, 40), "cloth"),
    "cloth_green": ((60, 180, 80), "cloth"), "cloth_pink": ((255, 120, 185), "cloth"),
}
TINTS = {"tint": 1.0, "tint2": 0.75, "tint3": 0.5}


class M:
    """Model under construction: a Grid plus a palette addressed by colour name."""

    def __init__(self, sx, sy, sz):
        self.g = Grid(sx, sy, sz)
        self.p = Palette()
        self.extra = {}

    def c(self, n):
        if isinstance(n, (int, np.integer)):
            return int(n)
        if n in TINTS:
            return self.p.paint(n, TINTS[n])
        if n in self.extra:
            rgb, kind = self.extra[n]
            return self.p.add(n, rgb, kind)
        rgb, kind = COL[n]
        return self.p.add(n, rgb, kind)

    def define(self, name, rgb, kind):
        self.extra[name] = (rgb, kind)

    def box(self, x0, y0, z0, x1, y1, z1, c, mode="set"):
        self.g.box(x0, y0, z0, x1, y1, z1, 0 if c == 0 else self.c(c), mode)

    def set(self, x, y, z, c, mode="set"):
        self.g.set(x, y, z, 0 if c == 0 else self.c(c), mode)

    def cyl(self, axis, c1, c2, r, a0, a1, c, r2=None, mode="set"):
        self.g.cyl(axis, c1, c2, r, a0, a1, 0 if c == 0 else self.c(c), mode=mode, r2=r2)

    def sph(self, cx, cy, cz, r, c, mode="set"):
        self.g.sphere(cx, cy, cz, r, self.c(c), mode)

    def ell(self, cx, cy, cz, rx, ry, rz, c, mode="set"):
        self.g.ellipsoid(cx, cy, cz, rx, ry, rz, self.c(c), mode)

    def sell(self, cx, cy, cz, rx, ry, rz, c, n=3, mode="set"):
        """Super-ellipsoid (n=2 ellipsoid, higher n = boxier)."""
        a = self.g.a
        X, Y, Z = np.ogrid[0:a.shape[0], 0:a.shape[1], 0:a.shape[2]]
        mk = (np.abs((X + 0.5 - cx) / rx) ** n + np.abs((Y + 0.5 - cy) / ry) ** n
              + np.abs((Z + 0.5 - cz) / rz) ** n) <= 1.0
        self.g._mask(mk, self.c(c), mode)

    def line(self, p0, p1, c, t=1):
        """6-connected 3D line of t*t*t cubes."""
        ci = self.c(c)
        d = [abs(p1[i] - p0[i]) for i in range(3)]
        s = [1 if p1[i] >= p0[i] else -1 for i in range(3)]
        pos = list(p0)
        cnt = [0, 0, 0]

        def put():
            self.g.box(pos[0], pos[1], pos[2], pos[0] + t - 1, pos[1] + t - 1, pos[2] + t - 1, ci)

        put()
        for _ in range(sum(d)):
            best, bi = None, -1
            for i in range(3):
                if cnt[i] < d[i]:
                    v = (cnt[i] + 0.5) / d[i]
                    if best is None or v < best:
                        best, bi = v, i
            cnt[bi] += 1
            pos[bi] += s[bi]
            put()


FAILURES = []


def run(fns):
    """Run model builders, collecting failures instead of stopping at the first."""
    out = []
    for f in fns:
        try:
            out.append(f())
        except (SystemExit, AssertionError, Exception) as e:  # noqa: BLE001
            FAILURES.append("%s: %s" % (f.__name__, e))
            print("FAILED", f.__name__, e)
    return out


def stripes_y(i, a, b, n=2):
    return a if (i // n) % 2 == 0 else b


def small_pieces(g, limit=4):
    f = g.a != 0
    seen = np.zeros_like(f)
    out = []
    sx, sy, sz = f.shape
    for start in map(tuple, np.argwhere(f)):
        if seen[start]:
            continue
        stack, cells = [start], []
        seen[start] = True
        while stack:
            x, y, z = stack.pop()
            cells.append((x, y, z))
            for d in ((1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0), (0, 0, 1), (0, 0, -1)):
                n = (x + d[0], y + d[1], z + d[2])
                if 0 <= n[0] < sx and 0 <= n[1] < sy and 0 <= n[2] < sz and f[n] and not seen[n]:
                    seen[n] = True
                    stack.append(n)
        out.append(cells)
    out.sort(key=len)
    return [(len(c), tuple(int(v) for v in np.min(c, 0)), tuple(int(v) for v in np.max(c, 0))) for c in out[:-1][:limit]]


def finish(m, name, cat, mass, value, notes="", default_tint=None, check_fuel=True):
    """Crop to bbox (must stand on z=0), validate, write .vox and .json."""
    a = m.g.a
    idx = np.argwhere(a)
    assert len(idx), name + ": empty"
    lo, hi = idx.min(0), idx.max(0)
    assert lo[2] == 0, "%s: lowest voxel at z=%d, must stand on z=0" % (name, lo[2])
    sub = a[lo[0]:hi[0] + 1, lo[1]:hi[1] + 1, :hi[2] + 1].copy()
    g = Grid(*sub.shape)
    g.a[...] = sub
    comps = g.components()
    if len(comps) != 1:
        raise SystemExit("%s: %d disconnected pieces, sizes %s; small pieces at %s" % (
            name, len(comps), sorted(comps)[:8], small_pieces(g)))
    ents = m.p.entries
    used = sorted(int(v) for v in np.unique(sub) if v)
    assert max(used) <= 127
    if "fuel" in m.p.by_name:
        fi = m.p.by_name["fuel"]
        if not g.fuel_enclosed(fi):
            raise SystemExit(name + ": fuel not fully enclosed")
        assert name in ("gas_bottles", "fuel_pump", "oil_drums"), name + ": fuel only allowed in gas_bottles / fuel_pump / oil_drums"
    else:
        assert not any(ents[i - 1]["kind"] == "fuel" for i in used)
    materials = {str(i): ents[i - 1]["kind"] for i in used}
    tint = {str(i): ents[i - 1]["tint"] for i in used if ents[i - 1]["tint"] is not None}
    meta = {"name": name, "category": cat, "size_vox": list(g.size), "ground_z_vox": 0,
            "materials": materials}
    if tint:
        meta["tint"] = tint
        if default_tint is not None:
            meta["default_tint"] = list(default_tint)
    meta["mass_kg"] = mass
    meta["value"] = value
    if notes:
        meta["notes"] = notes
    os.makedirs(OUT_DIR, exist_ok=True)
    pal = Palette()
    pal.entries = ents
    write_vox(os.path.join(OUT_DIR, name + ".vox"), g, pal)
    with open(os.path.join(OUT_DIR, name + ".json"), "w") as f:
        json.dump(meta, f, indent=2)
    b, _ = read_vox(os.path.join(OUT_DIR, name + ".vox"))
    assert (b == g.a).all(), name + ": round trip mismatch"
    return dict(name=name, size=list(g.size), voxels=g.count(), pieces=1)
