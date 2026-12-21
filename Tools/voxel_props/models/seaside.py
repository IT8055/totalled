"""Seaside props."""
import math

from .common import M, finish, run


def deck_chair():
    m = M(10, 6, 8)
    for y, c in ((1, "tint"), (2, "white"), (3, "tint"), (4, "white")):
        m.line((1, y, 6), (4, y, 2), c)
        m.line((4, y, 2), (8, y, 3), c)
    for y in (0, 5):
        m.line((1, y, 6), (4, y, 2), "wood")
        m.line((4, y, 2), (8, y, 3), "wood")
        m.line((4, y, 2), (2, y, 0), "wood")
        m.line((8, y, 3), (8, y, 0), "wood")
        m.line((1, y, 6), (0, y, 0), "wood")
    return finish(m, "deck_chair", "prop", 4, 20, "Striped deck chair, seat faces +X",
                  default_tint=(230, 60, 60))


def beach_umbrella():
    m = M(17, 17, 19)
    cx = cy = 8.5
    layers = [(13, 8.3), (14, 7.0), (15, 5.2), (16, 3.4), (17, 1.6)]
    m.box(8, 8, 0, 8, 8, 17, "white")
    for i, (z, r) in enumerate(layers):
        rin = layers[i + 1][1] - 1.1 if i + 1 < len(layers) else -1
        for x in range(17):
            for y in range(17):
                d = math.hypot(x + 0.5 - cx, y + 0.5 - cy)
                if d <= r and d > rin:
                    sec = int((math.atan2(y + 0.5 - cy, x + 0.5 - cx) % (2 * math.pi)) / (2 * math.pi) * 8)
                    m.set(x, y, z, "tint" if sec % 2 == 0 else "white")
    m.set(8, 8, 18, "yellow")
    return finish(m, "beach_umbrella", "prop", 8, 40, "Striped beach umbrella",
                  default_tint=(40, 150, 235))


def seaside_railing():
    m = M(2, 27, 9)
    posts = (0, 8, 17, 25)
    for y0 in posts:
        m.box(0, y0, 0, 1, y0 + 1, 7, "white")
        m.set(0, y0, 8, "white")
    m.box(0, 0, 7, 1, 26, 7, "white")
    m.box(0, 0, 4, 0, 26, 4, "white")
    m.box(0, 0, 1, 0, 26, 1, "white")
    for y in range(27):
        if y % 2 == 1 and not any(p <= y <= p + 1 for p in posts):
            m.box(0, y, 1, 0, y, 7, "white")
    return finish(m, "seaside_railing", "prop", 120, 500, "4 m white iron railing segment")


def lamp_post_seaside():
    m = M(4, 16, 33)
    m.box(0, 7, 0, 3, 8, 1, "dgreen")
    m.box(0, 6, 0, 3, 9, 1, "dgreen")
    m.box(1, 7, 2, 2, 8, 24, "dgreen")
    for z in (2, 8, 16):
        m.box(0, 6, z, 3, 9, z, "yellow")
    m.box(0, 6, 3, 3, 9, 3, "dgreen")
    m.box(1, 2, 23, 2, 13, 24, "dgreen")
    for (y0, y1, ya, yb) in ((7, 3, 7, 3), (8, 12, 8, 12)):
        for x in (1, 2):
            m.line((x, y0, 18), (x, y1, 22), "dgreen")
    for yc in (2, 12):
        m.box(1, yc, 25, 2, yc + 1, 25, "yellow")
        m.box(1, yc, 24, 2, yc + 1, 24, "dgreen")
        m.sph(2, yc + 1, 28.4, 2.4, "lwhite")
        m.box(1, yc, 31, 2, yc + 1, 31, "dgreen")
    m.box(1, 7, 25, 2, 8, 29, "dgreen")
    m.sph(2, 8, 30.4, 1.5, "yellow")
    return finish(m, "lamp_post_seaside", "prop", 140, 2200, "Ornate 5 m promenade lamp, twin globes")


def palm_tree():
    m = M(21, 21, 40)
    top = 30
    for z in range(top + 1):
        s = round(3 * z / top)
        c = "dwood" if (z // 2) % 2 == 0 else "wood"
        m.box(9 + s, 10, z, 10 + s, 11, z, c)
    m.box(8, 9, 0, 11, 12, 1, "dwood")
    cx, cy = 10 + 3, 11
    m.sph(cx + 0.0, cy + 0.0, top + 1.2, 2.2, "dwood")
    m.sph(cx - 1, cy + 1, top - 0.5, 1.2, "dwood")
    dirs = [(1, 0), (0.7, 0.7), (0, 1), (-0.7, 0.7), (-1, 0), (-0.7, -0.7), (0, -1), (0.7, -0.7)]
    prof = [1, 2, 3, 3, 2, 1, 0, -1, -3, -5]
    for (dx, dy) in dirs:
        pts = []
        for t in range(1, 11):
            pts.append((int(round(cx + dx * t)), int(round(cy + dy * t)), top + 1 + prof[t - 1]))
        prev = (cx, cy, top + 1)
        for p in pts:
            m.line(prev, p, "foliage")
            prev = p
        for i, p in enumerate(pts):
            if 2 <= i <= 8:
                perp = ((0, 1), (0, -1)) if abs(dx) > abs(dy) else ((1, 0), (-1, 0))
                for (px, py) in perp:
                    qx, qy = int(round(p[0] + px)), int(round(p[1] + py))
                    m.set(qx, qy, p[2], "lfol")
                    m.set(qx, qy, p[2] - 1, "lfol")
                    m.set(p[0], p[1], p[2] - 1, "lfol", mode="empty")
    m.sph(cx + 0.5, cy - 1.2, top - 0.3, 1.1, "dwood")
    return finish(m, "palm_tree", "prop", 300, 600, "6 m palm tree")


def boat_trailer():
    m = M(34, 13, 12)
    cy = 6.0
    for x in range(3, 28):
        t = (x - 3) / 24.0
        f = 0.78 + 0.22 * t / 0.35 if t < 0.35 else 1 - 0.95 * ((t - 0.35) / 0.65) ** 1.6
        for zi, z in enumerate(range(6, 11)):
            hw = (3.2, 4.0, 4.6, 5.0, 5.2)[zi] * f
            for y in range(13):
                d = abs(y + 0.5 - cy)
                if d <= hw:
                    c = "dblue" if z <= 8 else "white"
                    m.set(x, y, z, c)
                    inner = d <= hw - 1.6 and 4 <= x <= 26
                    if z >= 7 and inner:
                        m.set(x, y, z, 0)
                        if z == 7:
                            m.set(x, y, z, "lwood")
    for x in (9, 15):
        for y in range(13):
            if m.g.get(x, y, 7) == m.c("lwood"):
                m.set(x, y, 8, "lwood")
    for y in (0, 11):
        m.cyl("y", 10.5, 2.5, 2.6, y, y + 1, "rubber")
        m.box(10, y, 2, 10, y + 1, 2, "steel")
    m.box(10, 2, 2, 10, 10, 2, "dsteel")
    for y in (3, 9):
        m.box(10, y, 3, 10, y, 3, "dsteel")
        m.box(2, y, 4, 28, y, 5, "dsteel")
    m.box(3, 3, 4, 3, 9, 4, "dsteel")
    m.box(24, 3, 4, 24, 9, 4, "dsteel")
    m.line((28, 3, 4), (33, 6, 4), "dsteel")
    m.line((28, 9, 4), (33, 6, 4), "dsteel")
    m.box(32, 5, 4, 33, 7, 5, "dsteel")
    m.box(31, 6, 1, 31, 6, 3, "dsteel")
    m.box(31, 6, 0, 31, 6, 0, "rubber")
    m.box(31, 6, 4, 31, 6, 4, "dsteel")
    return finish(m, "boat_trailer", "prop", 250, 900, "Rowing boat on a trailer, bow and tow hitch toward +X")


def telescope():
    m = M(14, 4, 12)
    m.box(0, 0, 0, 3, 3, 0, "dsteel")
    m.box(0, 0, 1, 3, 3, 8, "dblue")
    m.box(0, 0, 5, 3, 3, 6, "yellow")
    m.box(0, 0, 9, 3, 3, 9, "dsteel")
    m.box(3, 1, 2, 3, 2, 3, "lsteel")
    m.box(3, 1, 4, 3, 2, 4, "iron")
    m.box(4, 1, 9, 8, 2, 10, "white")
    m.box(9, 1, 10, 13, 2, 11, "white")
    m.box(7, 1, 9, 7, 2, 11, "red", mode="solid")
    m.box(13, 1, 10, 13, 2, 11, "glass")
    return finish(m, "telescope", "prop", 90, 1500, "Coin-operated promenade telescope, barrel toward +X")


def fountain():
    m = M(27, 27, 21)
    cx = cy = 13.5
    for x in range(27):
        for y in range(27):
            r = math.hypot(x + 0.5 - cx, y + 0.5 - cy)
            if r <= 13.5:
                m.set(x, y, 0, "stone")
                if r > 12.2:
                    m.box(x, y, 1, x, y, 4, "stone")
                else:
                    m.box(x, y, 1, x, y, 3, "water")
            if r <= 1.5:
                m.box(x, y, 1, x, y, 8, "stone")
            if r <= 0.8:
                m.box(x, y, 9, x, y, 13, "stone")
            if r <= 6.5:
                m.set(x, y, 8, "stone")
                if r > 5.4:
                    m.set(x, y, 9, "stone")
                else:
                    m.set(x, y, 9, "water")
            if r <= 3.6 and r <= 3.6:
                m.set(x, y, 13, "stone")
                m.set(x, y, 14, "stone" if r > 2.6 else "water")
            if r <= 0.8:
                m.box(x, y, 14, x, y, 17, "stone")
                m.box(x, y, 18, x, y, 20, "water")
    return finish(m, "fountain", "prop", 5000, 4000, "4 m round fountain with two tiers")


def flower_bed():
    m = M(21, 21, 5)
    cx = cy = 10.5
    for x in range(21):
        for y in range(21):
            r = math.hypot(x + 0.5 - cx, y + 0.5 - cy)
            if r > 10.5:
                continue
            if r > 9.0:
                m.box(x, y, 0, x, y, 2, "stone")
                continue
            m.box(x, y, 0, x, y, 1, "soil")
            if r > 8.0:
                col, h = "dfol", 2
            elif r > 5.4:
                col, h = "fl_red", 2
            elif r > 3.0:
                col, h = "fl_yellow", 3
            else:
                col, h = "fl_purple", 4
            m.box(x, y, 2, x, y, h, col)
    m.box(10, 10, 4, 10, 10, 4, "fl_white")
    return finish(m, "flower_bed", "prop", 800, 500, "3 m round flower bed")


def ice_cream_sign():
    m = M(7, 7, 16)
    m.box(1, 1, 0, 5, 5, 0, "red")
    m.box(2, 2, 1, 4, 4, 1, "white")
    widths = {2: 1, 3: 1, 4: 3, 5: 3, 6: 5, 7: 5, 8: 7}
    for z, w in widths.items():
        a = 3 - (w - 1) // 2
        for x in range(a, a + w):
            for y in range(a, a + w):
                m.set(x, y, z, "tan" if (x + y + z) % 2 == 0 else "dtan")
    m.sph(3.5, 3.5, 9.6, 3.3, "pink")
    m.sph(3.5, 3.5, 12.5, 2.5, "white")
    m.sph(3.5, 3.5, 15.2, 0.9, "red")
    return finish(m, "ice_cream_sign", "prop", 40, 450, "Giant ice cream cone sign on a base")


def seagull():
    m = M(4, 3, 3)
    m.define("wing", (168, 176, 188), "cloth")
    m.set(1, 0, 0, "orange")
    m.set(1, 2, 0, "orange")
    m.box(0, 0, 1, 2, 2, 1, "white")
    m.box(0, 0, 2, 1, 2, 2, "wing")
    m.set(2, 1, 2, "white")
    m.set(3, 1, 2, "yellow")
    return finish(m, "seagull", "prop", 1, 0, "Tiny seagull, beak toward +X")


def bunting_pole():
    m = M(3, 16, 24)
    m.box(0, 0, 0, 2, 2, 1, "dconc")
    m.box(1, 1, 2, 1, 1, 21, "white")
    m.set(1, 1, 22, "red")
    prev = (1, 1, 21)
    cols = ["cloth_red", "cloth_yellow", "cloth_blue", "cloth_green"]
    k = 0
    for y in range(2, 15):
        z = 21 - int(((y - 1) / 13.0) ** 1.6 * 4)
        p = (1, y, z)
        m.line(prev, p, "steel")
        prev = p
        if y % 2 == 1:
            m.box(1, y, z - 2, 1, y, z - 1, cols[k % 4])
            k += 1
    return finish(m, "bunting_pole", "prop", 20, 120, "Pole with a short string of flags toward +Y")


def lifebuoy_stand():
    m = M(3, 7, 12)
    m.box(0, 2, 0, 2, 4, 0, "dconc")
    m.box(1, 3, 1, 1, 3, 8, "white")
    for y in range(7):
        for z in range(5, 12):
            dy, dz = y + 0.5 - 3.5, z + 0.5 - 8.5
            r = math.hypot(dy, dz)
            if 1.6 <= r <= 3.6:
                sec = int((math.atan2(dz, dy) % (2 * math.pi)) / (math.pi / 2))
                m.set(2, y, z, "red" if sec % 2 == 0 else "white")
    return finish(m, "lifebuoy_stand", "prop", 25, 150, "Lifebuoy ring on a post, ring faces +X")


def rock_stall():
    m = M(9, 12, 16)
    for y in range(12):
        c = "pink" if (y // 2) % 2 == 0 else "white"
        m.box(2, y, 0, 7, y, 4, c)
        m.box(0, y, 13, 8, y, 14, c)
        if 2 <= y <= 9 and True:
            m.box(2, y, 15, 6, y, 15, c)
    m.box(1, 0, 5, 8, 11, 5, "wood")
    for (x, y) in ((1, 0), (1, 11), (8, 0), (8, 11)):
        m.box(x, y, 6, x, y, 12, "dwood")
    for i, c in enumerate(("candy_pink", "candy_green", "candy_yellow", "candy_blue")):
        y0 = 1 + i * 3
        m.box(4, y0, 6, 5, y0 + 1, 7, c)
        m.box(4, y0, 8, 5, y0 + 1, 8, "white")
    return finish(m, "rock_stall", "prop", 120, 600, "Striped seaside rock stall, front +X")


def build():
    return run([deck_chair, beach_umbrella, seaside_railing, lamp_post_seaside, palm_tree, boat_trailer,
                telescope, fountain, flower_bed, ice_cream_sign, seagull, bunting_pole, lifebuoy_stand,
                rock_stall])
