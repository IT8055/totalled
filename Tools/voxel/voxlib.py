"""voxlib: tiny voxel authoring library for TOTALLED.

Axes: +X forward, +Y left, +Z up. Voxel (0,0,0) is the rear-right-bottom cell.
All box / range arguments are INCLUSIVE cell indices. Colour 0 erases (carve).
Modes for every primitive:  'set' (default) write everywhere,
'empty' only fill empty cells, 'solid' only recolour already filled cells.
"""
import json
import os
import struct
import numpy as np

KINDS = {"paint", "metal", "chrome", "glass", "rubber", "plastic", "light_head", "light_tail",
         "light_amber", "light_sign", "interior", "cargo", "fuel", "wood", "cloth"}
CATEGORIES = {"car", "taxi", "van", "bus", "truck", "trailer", "bike", "wheel", "train"}

OUT_DIR = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..",
                                        "Content", "TotalledData", "Voxels"))


class Palette:
    def __init__(self):
        self.entries = []  # dict(name, rgb, kind, tint)
        self.by_name = {}

    def add(self, name, rgb, kind, tint=None):
        if name in self.by_name:
            return self.by_name[name]
        assert kind in KINDS, kind
        assert len(self.entries) < 127, "palette full"
        self.entries.append(dict(name=name, rgb=tuple(int(v) for v in rgb), kind=kind, tint=tint))
        idx = len(self.entries)
        self.by_name[name] = idx
        return idx

    def paint(self, name, v=1.0):
        """Tintable paint stored as a scaled neutral grey; v is the tint multiplier."""
        g = int(round(200 * v))
        return self.add(name, (g, g, g), "paint", tint=v)

    def rgba(self):
        arr = np.zeros((256, 4), np.uint8)
        arr[:, 3] = 255
        for i, e in enumerate(self.entries):
            arr[i, :3] = e["rgb"]
        return arr


class Grid:
    def __init__(self, sx, sy, sz):
        self.a = np.zeros((sx, sy, sz), np.uint8)

    @property
    def size(self):
        return tuple(int(v) for v in self.a.shape)

    # ---- internals
    def _apply(self, sl, c, mode):
        sub = self.a[sl]
        if mode == "set":
            sub[...] = c
        elif mode == "empty":
            sub[sub == 0] = c
        elif mode == "solid":
            sub[sub != 0] = c
        else:
            raise ValueError(mode)

    def _mask(self, m, c, mode):
        if mode == "set":
            self.a[m] = c
        elif mode == "empty":
            self.a[m & (self.a == 0)] = c
        elif mode == "solid":
            self.a[m & (self.a != 0)] = c

    def _clip(self, lo, hi):
        sx, sy, sz = self.a.shape
        lo = [max(0, int(v)) for v in lo]
        hi = [min(s - 1, int(v)) for v, s in zip(hi, (sx, sy, sz))]
        if any(l > h for l, h in zip(lo, hi)):
            return None
        return tuple(slice(l, h + 1) for l, h in zip(lo, hi))

    # ---- primitives
    def set(self, x, y, z, c, mode="set"):
        if 0 <= x < self.a.shape[0] and 0 <= y < self.a.shape[1] and 0 <= z < self.a.shape[2]:
            self._apply((slice(x, x + 1), slice(y, y + 1), slice(z, z + 1)), c, mode)

    def get(self, x, y, z):
        if 0 <= x < self.a.shape[0] and 0 <= y < self.a.shape[1] and 0 <= z < self.a.shape[2]:
            return int(self.a[x, y, z])
        return 0

    def box(self, x0, y0, z0, x1, y1, z1, c, mode="set"):
        x0, x1 = sorted((x0, x1)); y0, y1 = sorted((y0, y1)); z0, z1 = sorted((z0, z1))
        sl = self._clip((x0, y0, z0), (x1, y1, z1))
        if sl is not None:
            self._apply(sl, c, mode)

    def carve_box(self, x0, y0, z0, x1, y1, z1):
        self.box(x0, y0, z0, x1, y1, z1, 0)

    def hollow_box(self, x0, y0, z0, x1, y1, z1, c, t=1, mode="set", open_faces=()):
        """Shell of thickness t. open_faces: any of '-x','+x','-y','+y','-z','+z' left open."""
        self.box(x0, y0, z0, x1, y1, z1, c, mode)
        ix0 = x0 + (0 if "-x" in open_faces else t); ix1 = x1 - (0 if "+x" in open_faces else t)
        iy0 = y0 + (0 if "-y" in open_faces else t); iy1 = y1 - (0 if "+y" in open_faces else t)
        iz0 = z0 + (0 if "-z" in open_faces else t); iz1 = z1 - (0 if "+z" in open_faces else t)
        if ix0 <= ix1 and iy0 <= iy1 and iz0 <= iz1:
            self.box(ix0, iy0, iz0, ix1, iy1, iz1, 0)

    def ramp(self, x0, x1, y0, y1, zb, h0, h1, c, mode="set"):
        """Slope along X. Column x0 has solid height h0 cells starting at z=zb, column x1 has h1."""
        for x in range(min(x0, x1), max(x0, x1) + 1):
            t = 0.0 if x1 == x0 else (x - x0) / (x1 - x0)
            h = int(np.floor(h0 + (h1 - h0) * t + 0.5))
            if h > 0:
                self.box(x, y0, zb, x, y1, zb + h - 1, c, mode)

    def ellipsoid(self, cx, cy, cz, rx, ry, rz, c, mode="set"):
        """Centre in continuous coordinates (cell i spans i..i+1)."""
        X, Y, Z = np.ogrid[0:self.a.shape[0], 0:self.a.shape[1], 0:self.a.shape[2]]
        m = ((X + 0.5 - cx) / rx) ** 2 + ((Y + 0.5 - cy) / ry) ** 2 + ((Z + 0.5 - cz) / rz) ** 2 <= 1.0
        self._mask(m, c, mode)

    def sphere(self, cx, cy, cz, r, c, mode="set"):
        self.ellipsoid(cx, cy, cz, r, r, r, c, mode)

    def cyl(self, axis, c1, c2, r, a0, a1, c, mode="set", r2=None):
        """Cylinder along axis ('x','y','z'); (c1,c2) continuous centre in the two other axes
        (in ascending axis order); a0..a1 inclusive cell range along the axis. r2 = optional
        second radius for the c2 direction (elliptic)."""
        r2 = r if r2 is None else r2
        sx, sy, sz = self.a.shape
        X, Y, Z = np.ogrid[0:sx, 0:sy, 0:sz]
        if axis == "x":
            u, v, w = Y + 0.5, Z + 0.5, X
        elif axis == "y":
            u, v, w = X + 0.5, Z + 0.5, Y
        else:
            u, v, w = X + 0.5, Y + 0.5, Z
        m = (((u - c1) / r) ** 2 + ((v - c2) / r2) ** 2 <= 1.0) & (w >= a0) & (w <= a1)
        self._mask(m, c, mode)

    def carve_cyl(self, *a, **k):
        a = list(a)
        # signature: axis,c1,c2,r,a0,a1 then colour 0
        self.cyl(*a, 0, **k)

    def mirror_y(self):
        """Copy the low-Y half onto the high-Y half (mirror across the Y centre plane)."""
        W = self.a.shape[1]
        h = (W + 1) // 2
        self.a[:, W - h:, :] = self.a[:, :h, :][:, ::-1, :]

    def stamp(self, other, ox, oy, oz, skip_empty=True):
        o = other.a if isinstance(other, Grid) else other
        sx, sy, sz = o.shape
        x0, y0, z0 = int(ox), int(oy), int(oz)
        gx0, gy0, gz0 = max(0, x0), max(0, y0), max(0, z0)
        gx1, gy1, gz1 = min(self.a.shape[0], x0 + sx), min(self.a.shape[1], y0 + sy), min(self.a.shape[2], z0 + sz)
        if gx0 >= gx1 or gy0 >= gy1 or gz0 >= gz1:
            return
        src = o[gx0 - x0:gx1 - x0, gy0 - y0:gy1 - y0, gz0 - z0:gz1 - z0]
        dst = self.a[gx0:gx1, gy0:gy1, gz0:gz1]
        if skip_empty:
            m = src != 0
            dst[m] = src[m]
        else:
            dst[...] = src

    # ---- analysis
    def count(self):
        return int(np.count_nonzero(self.a))

    def bbox(self):
        idx = np.argwhere(self.a)
        return idx.min(0), idx.max(0)

    def exposed(self):
        """Boolean mask of filled cells with at least one empty 6-neighbour (outside counts empty)."""
        f = self.a != 0
        p = np.pad(f, 1, constant_values=False)
        ex = ~(p[2:, 1:-1, 1:-1] & p[:-2, 1:-1, 1:-1] & p[1:-1, 2:, 1:-1] & p[1:-1, :-2, 1:-1]
               & p[1:-1, 1:-1, 2:] & p[1:-1, 1:-1, :-2])
        return f & ex

    def components(self):
        """Number of 6-connected components and their sizes."""
        f = self.a != 0
        seen = np.zeros_like(f)
        sizes = []
        sx, sy, sz = f.shape
        for start in map(tuple, np.argwhere(f)):
            if seen[start]:
                continue
            stack = [start]
            seen[start] = True
            n = 0
            while stack:
                x, y, z = stack.pop()
                n += 1
                for dx, dy, dz in ((1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0), (0, 0, 1), (0, 0, -1)):
                    nx, ny, nz = x + dx, y + dy, z + dz
                    if 0 <= nx < sx and 0 <= ny < sy and 0 <= nz < sz and f[nx, ny, nz] and not seen[nx, ny, nz]:
                        seen[nx, ny, nz] = True
                        stack.append((nx, ny, nz))
            sizes.append(n)
        return sizes

    def fuel_enclosed(self, idx):
        """True if no fuel cell has an empty 6-neighbour (fully enclosed)."""
        f = self.a == idx
        if not f.any():
            return True
        sol = np.pad(self.a != 0, 1, constant_values=False)
        ok = True
        for dx, dy, dz in ((1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0), (0, 0, 1), (0, 0, -1)):
            nb = sol[1 + dx:sol.shape[0] - 1 + dx, 1 + dy:sol.shape[1] - 1 + dy, 1 + dz:sol.shape[2] - 1 + dz]
            if (f & ~nb).any():
                ok = False
        return ok


# ---------------------------------------------------------------- file writers
def _chunk(cid, content, children=b""):
    return cid + struct.pack("<ii", len(content), len(children)) + content + children


def write_vox(path, grid, palette):
    a = grid.a
    sx, sy, sz = a.shape
    idx = np.argwhere(a)
    xyzi = struct.pack("<i", len(idx)) + b"".join(
        struct.pack("<BBBB", int(x), int(y), int(z), int(a[x, y, z])) for x, y, z in idx)
    rgba = palette.rgba()
    # XYZI index i uses RGBA[i-1]; our palette entry i-1 is already colour for index i
    rgba_bytes = b"".join(struct.pack("<BBBB", *map(int, c)) for c in rgba)
    children = (_chunk(b"SIZE", struct.pack("<iii", sx, sy, sz)) + _chunk(b"XYZI", xyzi)
                + _chunk(b"RGBA", rgba_bytes))
    data = b"VOX " + struct.pack("<i", 150) + _chunk(b"MAIN", b"", children)
    with open(path, "wb") as f:
        f.write(data)


def read_vox(path):
    """Return (array[x,y,z] uint8, rgba[256,4]) from a .vox written by write_vox."""
    with open(path, "rb") as f:
        d = f.read()
    assert d[:4] == b"VOX "
    pos = 8
    size = None
    cells = None
    rgba = None

    def walk(pos, end):
        nonlocal size, cells, rgba
        while pos < end:
            cid = d[pos:pos + 4]
            n, m = struct.unpack("<ii", d[pos + 4:pos + 12])
            body = pos + 12
            if cid == b"SIZE":
                size = struct.unpack("<iii", d[body:body + 12])
            elif cid == b"XYZI":
                k = struct.unpack("<i", d[body:body + 4])[0]
                cells = np.frombuffer(d[body + 4:body + 4 + 4 * k], np.uint8).reshape(-1, 4)
            elif cid == b"RGBA":
                rgba = np.frombuffer(d[body:body + 1024], np.uint8).reshape(256, 4)
            if m:
                walk(body + n, body + n + m)
            pos = body + n + m

    walk(pos, len(d))
    a = np.zeros(size, np.uint8)
    a[cells[:, 0], cells[:, 1], cells[:, 2]] = cells[:, 3]
    return a, rgba


def save_model(g, pal, name, category, ground_z, wheels, mass, value, hitch=None, notes="",
               default_tint=None, expect_size=None, fuel_names=("fuel",), allow_multi=False,
               out_dir=None):
    out_dir = out_dir or OUT_DIR
    os.makedirs(out_dir, exist_ok=True)
    assert category in CATEGORIES
    a = g.a
    used = sorted(int(v) for v in np.unique(a) if v)
    assert used, name + ": empty"
    assert max(used) <= len(pal.entries) and max(used) <= 127, (name, used)
    lo, hi = g.bbox()
    size = list(g.size)
    # must tightly fit so that size_vox is exact and the origin is the min corner
    assert tuple(lo) == (0, 0, 0) and tuple(hi + 1) == tuple(size), \
        "%s: bbox %s..%s does not match grid %s" % (name, lo, hi, size)
    comps = g.components()
    if len(comps) != 1 and not allow_multi:
        raise SystemExit("%s: %d disconnected pieces, sizes %s" % (name, len(comps), sorted(comps)[:8]))
    for fn in fuel_names:
        if fn in pal.by_name and not g.fuel_enclosed(pal.by_name[fn]):
            raise SystemExit(name + ": fuel not fully enclosed")
    materials = {str(i): pal.entries[i - 1]["kind"] for i in used}
    tint = {str(i): pal.entries[i - 1]["tint"] for i in used if pal.entries[i - 1]["tint"] is not None}
    for i in used:
        e = pal.entries[i - 1]
        if e["tint"] is not None:
            assert e["kind"] == "paint"
    meta = {"name": name, "category": category, "size_vox": size, "ground_z_vox": float(ground_z),
            "materials": materials}
    if tint:
        meta["tint"] = tint
        if default_tint is not None:
            meta["default_tint"] = list(default_tint)
    meta["wheels"] = [dict(pos_vox=[float(v) for v in w["pos"]], model=w["model"],
                           steer=bool(w.get("steer", False)), drive=bool(w.get("drive", False)))
                      for w in wheels]
    meta["mass_kg"] = mass
    meta["value"] = value
    if hitch is not None:
        meta["hitch_vox"] = [float(v) for v in hitch]
    if notes:
        meta["notes"] = notes
    write_vox(os.path.join(out_dir, name + ".vox"), g, pal)
    with open(os.path.join(out_dir, name + ".json"), "w") as f:
        json.dump(meta, f, indent=2)
    # round trip check
    b, _ = read_vox(os.path.join(out_dir, name + ".vox"))
    assert (b == a).all(), name + ": vox round trip mismatch"
    return dict(name=name, size=size, voxels=g.count(), pieces=len(comps))


# ---------------------------------------------------------------- shared helpers
def wheel_arch(g, cx, cz, r, ys, extra=0.45):
    """Carve a round wheel-arch (cells whose centre is within r+extra of (cx,cz)) over y range ys=(y0,y1)."""
    X, Z = np.ogrid[0:g.a.shape[0], 0:g.a.shape[2]]
    m2 = (X + 0.5 - cx) ** 2 + (Z + 0.5 - cz) ** 2 <= (r + extra) ** 2
    y0, y1 = ys
    for y in range(y0, y1 + 1):
        if 0 <= y < g.a.shape[1]:
            sl = g.a[:, y, :]
            sl[m2] = 0
