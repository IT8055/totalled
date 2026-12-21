"""Shared building-block routines: terraced shop generator, shopfronts, upstairs rooms."""
import sys
import os

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from bld import B, distribute  # noqa: E402


def shopfront(b, f, gh, pil, riser, frame, fascia, glass, door_u, door_w, door_panel, mull=13,
              text=None, text_col=None, scale=1, text_d=-1, glass_top=None, fascia_h=7, door_glass=None,
              inner_glass=None):
    """Glass shopfront across the face. pil = end pillar width. Door at door_u..door_u+door_w-1."""
    L = f.length
    band0 = gh - fascia_h
    gt = band0 - 2 if glass_top is None else glass_top  # top row of glass
    # opening between pillars
    f.carve(pil, 2, L - 1 - pil, gt, 0, 1)
    f.box(pil, 2, L - 1 - pil, 5, 0, 1, riser)
    f.box(pil, 6, L - 1 - pil, gt, 0, 1, glass)
    # transom bar and fascia
    f.box(pil, band0 - 1, L - 1 - pil, band0 - 1, 0, 1, frame)
    f.box(0, band0, L - 1, gh - 1, 0, 1, fascia)
    # mullions
    n = max(1, (L - 2 * pil) // mull)
    us = [pil + int(round((i + 1) * (L - 2 * pil) / (n + 1.0))) - 1 for i in range(n)]
    for u in us:
        if door_u - 3 <= u <= door_u + door_w + 1:
            continue
        f.box(u, 2, u + 1, gt, 0, 1, frame)
    # door with frame and the glass above it as transom
    f.carve(door_u - 1, 2, door_u + door_w, gt, 0, 1)
    f.box(door_u - 1, 2, door_u - 1, gt, 0, 1, frame)
    f.box(door_u + door_w, 2, door_u + door_w, gt, 0, 1, frame)
    f.box(door_u, 2, door_u + door_w - 1, 15, 0, 1, door_panel)
    f.box(door_u + 1, 7, door_u + door_w - 2, 14, 0, 1, door_glass if door_glass is not None else glass)
    f.box(door_u, 16, door_u + door_w - 1, 16, 0, 1, frame)
    if gt >= 17:
        f.box(door_u, 17, door_u + door_w - 1, gt, 0, 1, glass)
    if text:
        f.centred_text(text, 1, L - 2, band0 + 1, text_col, scale, text_d, text_d)


def terrace(b, p):
    """Terraced shop with upper storeys. p: dict of options (see keys)."""
    sx, sy = b.sx, b.sy
    fo, gh, n_up, R, par = p["fo"], p["gh"], p["n_up"], p["R"], p["par"]
    ph = (R - gh) // n_up
    assert gh + n_up * ph == R, (b.name, gh, n_up, R)
    slabs = [gh + i * ph for i in range(n_up)]
    x1 = sx - 1 - fo
    c = b.c
    wall = c(p["wall"])
    trim = c(p["trim"])
    b.shell(0, 0, x1, sy - 1, 0, R + 1, wall, slabs=slabs, floorc=c(p.get("floor", "wood_floor")),
            roofc=c(p.get("roofc", "slate_dk")), skin=c(p.get("skin", "plaster")))
    # ground slab colour
    b.box(1, 1, 0, x1 - 1, sy - 2, 1, c("concrete_floor"))
    # slab edge colouring at the front is wall coloured: shell box covers it
    f = b.face("+x", fo)
    L = f.length
    # parapet, cornice, string courses
    b.box(0, 0, R + 2, x1, sy - 1, R + 1 + par, wall)
    b.box(2, 2, R + 2, x1 - 2, sy - 3, R + 1 + par, 0)
    b.box(0, 0, R + 1 + par, x1, sy - 1, R + 1 + par, trim)
    b.box(2, 2, R + 1 + par, x1 - 2, sy - 3, R + 1 + par, 0)
    f.box(0, R, L - 1, R + 1, -1, -1, trim)
    f.box(0, R + 1 + par, L - 1, R + 1 + par, -1, -1, trim)
    for zs in slabs:
        f.box(0, zs, L - 1, zs + 1, -1, -1, trim)
    if p.get("upper"):
        f.box(0, slabs[0] + 2, L - 1, R - 1, 0, 0, c(p["upper"]), "solid")
    # upper windows
    g, fr = c(p["glass"]), c(p["frame"])
    sill = c(p["sill"])
    for si, zs in enumerate(slabs):
        z = zs + 5
        us = p.get("wins", {}).get(si) or distribute(3, L - 4, p["win_w"], p["win_n"])
        for u in us:
            f.window(u, z, p["win_w"], p["win_h"], g, fr, mull=p.get("mull", 0), transom=p["win_h"] // 2,
                     sill=sill, lintel=sill if p.get("lintel", True) else None)
    # chimney stacks
    if p.get("chimneys", True):
        for yy in (1, sy - 5):
            b.chimney(26, yy, R + 2, R + par + 6, 4, c(p.get("chim", p["wall"])), cap=trim, pot=c("terracotta"))
    return slabs, ph, f, x1


def upstairs(b, slabs, ph, x1, kinds=("bed", "lounge", "desk")):
    """Simple rooms on each upper storey: a partition with a door, then furniture."""
    sy = b.sy
    c = b.c
    xm = (x1 // 2)
    for i, zs in enumerate(slabs):
        z0, z1 = zs + 2, zs + ph - 1
        door = (sy // 2 - 3, sy // 2 + 3)
        b.partition("x", xm, 2, sy - 3, z0, z1, c("plaster"), door=door)
        kind = kinds[i % len(kinds)]
        # back room
        if kind in ("bed", "lounge"):
            b.bed(4, 4, z0, 12, 8, c("wood_dk"), c("bed_blue" if i % 2 == 0 else "bed_pink"))
            b.box(4, sy - 8, z0, 7, sy - 4, z0 + 9, c("wood"))          # wardrobe
            b.box(xm - 6, 4, z0, xm - 5, 12, z0 + 2, c("desk"))
        else:
            for k in range(2):
                b.desk(4, 5 + k * 14, z0, 8, 8, c("desk"), c("wood_dk"))
                b.chair(13, 8 + k * 14, z0, c("sofa"), "x-")
        # front room
        if kind == "lounge":
            b.sofa(xm + 4, 6, z0, 16, 6, c("sofa"), along="y")
            b.table(xm + 12, sy // 2 - 3, z0, 8, 6, c("wood_lt"), c("wood_dk"), h=4)
            b.box(x1 - 4, sy - 12, z0, x1 - 3, sy - 4, z0 + 7, c("dark_metal"))  # tv unit
        elif kind == "bed":
            b.bed(xm + 4, sy - 16, z0, 12, 8, c("wood_dk"), c("bed_pink"))
            b.box(xm + 3, 4, z0, xm + 8, 9, z0 + 2, c("carpet_red"))
        else:
            b.table(xm + 5, 6, z0, 12, 8, c("wood_lt"), c("wood_dk"))
            for yy in (5, 14):
                b.chair(xm + 7, yy, z0, c("stock_red"), "y+")
            b.shelf(x1 - 5, 4, x1 - 3, sy - 5, z0, 14, c("wood"),
                    [c("stock_blue"), c("stock_green"), c("stock_yellow"), c("stock_red")], axis="y")
