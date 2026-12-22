"""Docklands props: level crossing furniture, loose containers, oil drums, dock lights and the yard ramp."""
from .common import M, finish, run
from .ramps import tops


def crossing_barrier():
    """Lowered half barrier: pedestal at y 0..4, red and white boom along +Y across two lanes, face +X."""
    L = 50
    m = M(5, L, 12)
    # Pedestal and counterweight.
    m.box(0, 0, 0, 4, 4, 0, "dconc")
    m.box(1, 1, 1, 3, 3, 9, "white")
    m.box(1, 1, 3, 3, 3, 3, "red")
    m.box(0, 0, 7, 4, 4, 10, "dsteel")
    m.box(0, 0, 10, 4, 1, 10, "red")
    # Boom: stripes every 4 voxels, a lamp at the tip and one halfway.
    for y in range(5, L):
        c = "red" if ((y - 5) // 4) % 2 == 0 else "white"
        m.box(1, y, 8, 3, y, 9, c)
    for y in (L - 2, 26):
        m.box(1, y, 10, 3, y, 10, "lred")
    # A drop skirt of rails under the outer half, which ends on a little foot so the prop stands level.
    m.box(2, L - 3, 0, 2, L - 3, 7, "dsteel")
    m.box(1, L - 4, 0, 3, L - 2, 0, "rubber")
    return finish(m, "crossing_barrier", "prop", 160, 2400,
                  "Lowered level crossing half barrier, pedestal at -Y, 7.5 m boom toward +Y, face +X")


def crossing_lights():
    """Twin red flashing lights and the white cross warning sign on a post, face +X."""
    m = M(3, 15, 33)
    m.box(0, 6, 0, 2, 8, 0, "dconc")
    m.box(1, 7, 1, 1, 7, 31, "black")
    for z in range(1, 12, 4):
        m.box(1, 7, z, 1, 7, z + 1, "white")
    # Backboard with the two lamps and their hoods.
    m.box(1, 1, 13, 1, 13, 19, "black")
    m.box(2, 1, 13, 2, 13, 13, "white")
    m.box(2, 1, 19, 2, 13, 19, "white")
    for yc in (3, 11):
        m.box(2, yc - 1, 15, 2, yc + 1, 17, "lred")
        m.box(2, yc - 1, 18, 2, yc + 1, 18, "iron")
    # Yellow "STOP" panel under the lamps.
    m.box(1, 3, 10, 2, 11, 12, "yellow")
    m.box(2, 4, 11, 2, 10, 11, "black")
    # Cross of St Andrew style warning sign: two white bars with red edges.
    for k in range(9):
        for (y, z) in ((3 + k, 22 + k), (11 - k, 22 + k)):
            m.box(1, y, z, 2, y, z, "white")
            if k > 0:
                m.box(2, y, z - 1, 2, y, z - 1, "red", mode="empty")
    m.box(1, 7, 31, 1, 7, 32, "black")
    return finish(m, "crossing_lights", "prop", 70, 2200, "Level crossing lights and warning cross on a post, face +X")


def _corrugate(m, x0, y0, z0, x1, y1, z1, ca, cb, along="x"):
    """Alternate two colours every other voxel along an axis over the existing solid voxels."""
    rng = range(x0, x1 + 1) if along == "x" else range(y0, y1 + 1)
    for i in rng:
        c = ca if i % 2 == 0 else cb
        if along == "x":
            m.box(i, y0, z0, i, y1, z1, c, mode="solid")
        else:
            m.box(x0, i, z0, x1, i, z1, c, mode="solid")


def shipping_container():
    """Loose 20 ft container dropped by the road, hollow with doors at -X, tinted body."""
    L, W, H = 40, 16, 17
    m = M(L, W, H)
    m.box(0, 0, 0, L - 1, W - 1, H - 1, "tint")
    m.box(1, 1, 1, L - 2, W - 2, H - 2, 0)
    _corrugate(m, 1, 0, 1, L - 2, W - 1, H - 2, "tint", "tint2")
    # Corner castings and the frame along the bottom and top.
    for x in (0, L - 1):
        for y in (0, W - 1):
            m.box(x, y, 0, x, y, H - 1, "iron")
    m.box(0, 0, 0, L - 1, W - 1, 0, "iron", mode="solid")
    m.box(0, 0, H - 1, L - 1, 0, H - 1, "iron")
    m.box(0, W - 1, H - 1, L - 1, W - 1, H - 1, "iron")
    # Doors with locking bars.
    for y in (4, 7, 8, 11):
        m.box(0, y, 2, 0, y, H - 3, "dsteel")
    m.box(0, 7, 2, 0, 8, H - 3, "iron")
    # Owner lettering panel on both long sides.
    for y in (0, W - 1):
        m.box(12, y, 10, 27, y, 12, "white")
    return finish(m, "shipping_container", "prop", 2300, 6000,
                  "Loose 6 m shipping container, doors at -X, tint = body colour", default_tint=(36, 96, 150))


def oil_drums():
    """Pallet of six oil drums. Fuel is sealed in every drum, so a breach sets the lot off."""
    m = M(12, 8, 9)
    m.box(0, 0, 0, 11, 7, 0, "dwood")
    for x0 in (0, 5, 10):
        m.box(x0, 0, 1, x0 + 1, 7, 1, "wood")
    cols = ("blue", "red", "blue", "dgreen", "blue", "red")
    k = 0
    for cx in (2.0, 6.0, 10.0):
        for cy in (2.0, 6.0):
            c = cols[k]
            k += 1
            m.cyl("z", cx, cy, 2.0, 2, 7, c)
            m.box(int(cx) - 1, int(cy) - 1, 4, int(cx), int(cy), 5, "fuel")
            m.box(int(cx) - 1, int(cy) - 1, 8, int(cx), int(cy), 8, "steel")
    return finish(m, "oil_drums", "prop", 1300, 900, "Pallet of six 200 litre oil drums, fuel sealed inside")


def dock_floodlight():
    """Tall yard floodlight mast with a lamp frame on top facing +X."""
    m = M(10, 10, 110)
    m.box(2, 2, 0, 7, 7, 1, "dconc")
    m.box(3, 3, 2, 6, 6, 60, "dsteel")
    m.box(4, 4, 61, 5, 5, 99, "dsteel")
    m.box(1, 0, 100, 8, 9, 101, "steel")
    for (x, y) in ((1, 0), (1, 9), (8, 0), (8, 9)):
        m.box(x, y, 102, x, y, 107, "steel")
    m.box(1, 0, 102, 1, 9, 107, "steel")
    for y in range(0, 10, 3):
        m.box(8, y, 103, 9, min(9, y + 1), 106, "lwhite")
        m.box(2, y, 103, 7, min(9, y + 1), 106, "iron")
    m.box(1, 0, 108, 8, 9, 108, "steel")
    m.box(4, 4, 109, 5, 5, 109, "lred")
    return finish(m, "dock_floodlight", "prop", 900, 9000, "16 m dock floodlight mast, lamps toward +X")


def rail_signal():
    """Colour light railway signal on a post, lamps toward +X, showing red."""
    m = M(4, 6, 34)
    m.box(0, 1, 0, 3, 4, 0, "dconc")
    m.box(1, 2, 1, 2, 3, 22, "dsteel")
    m.box(1, 1, 23, 3, 4, 33, "black")
    m.box(3, 2, 30, 3, 3, 31, "lred")
    m.box(3, 2, 27, 3, 3, 28, "iron")
    m.box(3, 2, 24, 3, 3, 25, "iron")
    m.box(1, 0, 22, 3, 5, 22, "white")
    m.box(0, 0, 10, 0, 5, 14, "white")
    m.box(0, 2, 11, 0, 3, 13, "black")
    return finish(m, "rail_signal", "prop", 80, 2500, "Railway colour light signal at danger, lamps toward +X")


def mooring_bollard():
    m = M(6, 6, 6)
    m.box(0, 0, 0, 5, 5, 0, "dconc")
    m.cyl("z", 3.0, 3.0, 2.0, 1, 4, "iron")
    m.box(0, 1, 4, 5, 4, 5, "iron")
    m.box(1, 0, 4, 4, 5, 5, "iron")
    return finish(m, "mooring_bollard", "prop", 600, 300, "Cast iron mooring bollard")


def yard_ramp():
    """Mobile container yard ramp: steel grid deck on wheels with yellow side rails, used as a jump."""
    L, H, T = 12.0, 1.3, 2.5
    top = tops(L, H, T)
    n = len(top)
    deck_w = 20
    side = 1
    W = deck_w + 2 * side
    m = M(n, W, max(top) + 8)
    y0, y1 = side, side + deck_w - 1
    for i, t in enumerate(top):
        zb = max(0, t - 2)
        # Open grid deck: light bars every other column with darker bearers.
        c = "lsteel" if i % 2 == 0 else "steel"
        m.box(i, y0 + 1, zb, i, y1 - 1, t - 1, c)
        for y in range(y0 + 2, y1 - 1, 3):
            m.set(i, y, t - 1, "dsteel")
        m.box(i, y0, zb, i, y0, t - 1, "yellow")
        m.box(i, y1, zb, i, y1, t - 1, "yellow")
        # Side stringers under the deck.
        rb = max(0, t - 4)
        for y in (y0 + 2, y1 - 2):
            m.box(i, y, rb, i, y, max(rb, t - 3), "iron")
    # Yellow and black hazard band across the lip.
    for i in range(n - 6, n):
        for y in range(y0 + 1, y1):
            m.set(i, y, top[i] - 1, "yellow" if ((i + y) // 2) % 2 == 0 else "black")
    # Hand rails outside the deck on yellow posts, following the slope.
    rail_h = 6
    for y in (0, W - 1):
        for i in range(n):
            m.set(i, y, max(0, top[i] - 1), "yellow")
        for i in range(12, n, 16):
            m.box(i, y, max(0, top[i] - 1), i, y, top[i] + rail_h, "yellow")
        for i in range(12, n):
            za, zb = sorted((top[i - 1], top[i]))
            m.box(i, y, za + rail_h, i, y, zb + rail_h, "yellow")
    # Legs at the high end and a wheel set under the middle.
    for y in (y0 + 2, y1 - 2):
        m.box(n - 3, y, 0, n - 2, y, top[n - 3] - 3, "dsteel")
        m.box(n - 4, y - 1, 0, n - 1, y + 1, 0, "iron")
    ax = n - 30
    for (ya, yb) in ((y0, y0 + 2), (y1 - 2, y1)):
        m.cyl("y", ax + 0.5, 3.0, 3.0, ya, yb, "rubber")
        m.cyl("y", ax + 0.5, 3.0, 1.4, ya, yb, "lsteel")
    m.box(ax, y0 + 3, 3, ax, y1 - 3, 3, "iron")
    m.box(ax, y0 + 3, 3, ax, y0 + 3, top[ax] - 3, "iron")
    m.box(ax, y1 - 3, 3, ax, y1 - 3, top[ax] - 3, "iron")
    for y in (0, W - 1):
        m.set(0, y, 0, "amber")
    return finish(m, "ramp_yard_ramp", "ramp", 7000, 18000,
                  "Mobile container yard ramp (L 12, H 1.3, toe 2.5, deck 3.0 m)")


def build():
    return run([crossing_barrier, crossing_lights, shipping_container, oil_drums, dock_floodlight, rail_signal,
                mooring_bollard, yard_ramp])
