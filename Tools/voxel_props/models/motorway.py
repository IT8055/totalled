"""Motorway props."""
from .common import M, finish, run


def crash_barrier():
    m = M(4, 27, 7)
    rows = {2: (2,), 3: (2, 3), 4: (3,), 5: (2, 3), 6: (2,)}
    for z, xs in rows.items():
        for x in xs:
            m.box(x, 0, z, x, 26, z, "lsteel")
    for y in (2, 13, 24):
        m.box(0, y, 0, 1, y, 6, "dsteel")
        m.box(1, y, 2, 1, y, 6, "dsteel")
    m.box(3, 13, 4, 3, 13, 4, "amber")
    return finish(m, "crash_barrier", "prop", 150, 400, "4 m armco W-beam segment, traffic side +X")


def concrete_barrier():
    m = M(7, 40, 6)
    m.box(0, 0, 0, 6, 39, 1, "concrete")
    m.box(1, 0, 2, 5, 39, 3, "concrete")
    m.box(2, 0, 4, 4, 39, 5, "concrete")
    m.box(2, 0, 5, 4, 39, 5, "white")
    for y in (0, 39):
        m.box(1, y, 2, 5, y, 3, "dconc")
    m.box(1, 19, 2, 5, 20, 3, "dconc")
    return finish(m, "concrete_barrier", "prop", 2500, 900, "6 m step profile barrier")


def noise_barrier():
    m = M(4, 67, 20)
    m.box(0, 0, 0, 3, 66, 2, "concrete")
    for y0 in (0, 21, 43, 65):
        m.box(0, y0, 3, 3, y0 + 1, 19, "dsteel")
    for z in range(3, 20):
        c = "wood" if (z // 2) % 2 else "lwood"
        for (ya, yb) in ((2, 20), (23, 41), (45, 63)):
            m.box(1, ya, z, 2, yb, z, c)
    return finish(m, "noise_barrier", "prop", 3000, 2500, "10 m timber panel noise barrier with steel posts")


def motorway_light():
    m = M(4, 20, 79)
    m.box(0, 8, 0, 3, 11, 20, "steel")
    m.box(1, 8, 0, 2, 11, 0, "dsteel")
    m.box(3, 9, 5, 3, 10, 10, "iron")
    m.box(1, 9, 21, 2, 10, 78, "steel")
    m.box(1, 0, 77, 2, 19, 78, "steel")
    for (ya, yb) in ((9, 4), (10, 15)):
        for x in (1, 2):
            m.line((x, ya, 68), (x, yb, 76), "steel")
    for (y0, y1) in ((0, 3), (16, 19)):
        m.box(0, y0, 74, 3, y1, 76, "lsteel")
        m.box(1, y0 + 1, 73, 2, y1 - 1, 73, "lwhite")
    return finish(m, "motorway_light", "prop", 400, 4500, "12 m mast with double arm toward +Y and -Y")


def speed_camera():
    m = M(5, 4, 27)
    m.box(0, 0, 0, 3, 3, 0, "dsteel")
    m.box(1, 1, 1, 2, 2, 16, "steel")
    m.box(0, 0, 17, 4, 3, 26, "yellow")
    m.box(0, 0, 26, 4, 3, 26, "dsteel")
    m.box(4, 1, 23, 4, 2, 24, "glass")
    m.box(4, 1, 19, 4, 2, 20, "lwhite")
    m.box(4, 0, 21, 4, 3, 21, "iron")
    m.box(4, 0, 17, 4, 3, 17, "iron")
    return finish(m, "speed_camera", "prop", 90, 3000, "Yellow camera housing on grey pole, lenses toward +X")


def emergency_phone():
    m = M(3, 4, 13)
    m.box(0, 1, 0, 1, 2, 6, "dsteel")
    m.box(0, 0, 7, 2, 3, 11, "orange")
    m.box(0, 0, 12, 2, 3, 12, "red")
    m.box(2, 1, 8, 2, 2, 10, "white")
    m.set(2, 1, 9, "black")
    return finish(m, "emergency_phone", "prop", 25, 600, "Orange emergency telephone box on post")


def sign_marker():
    m = M(2, 3, 10)
    m.box(0, 0, 0, 1, 2, 9, "blue")
    m.box(1, 0, 6, 1, 2, 7, "white")
    m.box(0, 0, 0, 1, 2, 1, "dblue")
    return finish(m, "sign_marker", "prop", 15, 60, "Blue distance marker post")


def roadworks_sign():
    m = M(6, 13, 15)
    widths = [11, 9, 9, 7, 7, 5, 5, 3, 3, 1]
    for r, w in enumerate(widths):
        z = 4 + r
        y0 = 6 - (w - 1) // 2
        for k in range(w):
            edge = (k == 0 or k == w - 1 or r == 0)
            m.set(5, y0 + k, z, "red" if edge else "white")
    m.set(5, 6, 13, "red")
    for z in (7, 8, 9):
        m.set(5, 6, z, "black")
    m.set(5, 6, 10, "black")
    m.set(5, 5, 8, "black")
    m.set(5, 7, 8, "black")
    m.set(5, 5, 6, "black")
    m.set(5, 7, 6, "black")
    for y in (2, 10):
        m.box(5, y, 0, 5, y, 3, "dsteel")
    m.box(5, 2, 0, 5, 10, 0, "dsteel")
    m.line((4, 6, 7), (0, 6, 0), "dsteel")
    m.box(0, 6, 0, 5, 6, 0, "dsteel")
    m.set(4, 6, 6, "dsteel")
    m.set(4, 6, 7, "dsteel")
    return finish(m, "roadworks_sign", "prop", 15, 100, "Roadworks triangle on A-frame, face +X")


def arrow_board():
    m = M(27, 16, 22)
    m.box(0, 2, 3, 20, 13, 4, "yellow")
    for y in (0, 14):
        m.cyl("y", 8.5, 2.5, 2.5, y, y + 1, "rubber")
    for y in (0, 14):
        m.box(8, y, 2, 8, y + 1, 2, "steel")
    m.box(8, 2, 2, 8, 13, 2, "dsteel")
    for y in (3, 12):
        m.box(8, y, 3, 8, y, 3, "dsteel")
    m.line((20, 3, 3), (26, 7, 3), "dsteel")
    m.line((20, 12, 3), (26, 8, 3), "dsteel")
    m.box(26, 7, 3, 26, 8, 4, "dsteel")
    m.box(26, 7, 0, 26, 8, 2, "dsteel")
    m.box(26, 7, 0, 26, 8, 0, "rubber")
    m.box(2, 5, 5, 6, 10, 7, "dsteel")
    m.box(10, 7, 5, 11, 8, 13, "dsteel")
    m.box(10, 0, 14, 12, 15, 21, "black")
    for y in (0, 15):
        m.box(12, y, 14, 12, y, 21, "yellow")
    m.box(12, 0, 14, 12, 15, 14, "yellow")
    m.box(12, 0, 21, 12, 15, 21, "yellow")
    arrow = [(y, z) for y in range(2, 10) for z in (17, 18)]
    arrow += [(10, z) for z in range(15, 21)] + [(11, z) for z in range(16, 20)] + [(12, 17), (12, 18)]
    for (y, z) in arrow:
        m.set(12, y, z, "amber")
    return finish(m, "arrow_board", "prop", 400, 4000, "Trailer arrow board, amber arrow lights toward +Y")


def build():
    return run([crash_barrier, concrete_barrier, noise_barrier, motorway_light, speed_camera,
                emergency_phone, sign_marker, roadworks_sign, arrow_board])
