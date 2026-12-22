"""Jump ramp dressings and their warning boards.

A ramp's collision is a smooth wedge built in the game (ATotalledRamp); these models are display only and follow
the same profile so the wheels sit on the voxels. The profile, in metres along the ramp from the toe:
    tan(a) = H / (L - T / 2)
    z(x) = tan(a) * x * x / (2 T)   for x < T   (the curved toe)
    z(x) = tan(a) * (x - T / 2)     for x >= T  (straight up to the lip at x = L, z = H)
Keep L, H and T here in step with "length_m", "height_m" and "toe_m" of the ramp in the level files.
+X runs up the ramp, the toe is at x = 0 and the model is centred across Y.
"""
import random

from .common import M, finish, run

VOX = 0.15


def profile(length, height, toe):
    """Surface height in metres at the middle of each voxel column, toe to lip."""
    n = int(round(length / VOX))
    tan_a = height / (length - toe * 0.5)
    out = []
    for i in range(n):
        x = (i + 0.5) * VOX
        z = tan_a * x * x / (2.0 * toe) if x < toe else tan_a * (x - toe * 0.5)
        out.append(min(z, height))
    return out


def tops(length, height, toe, lowest=1):
    """Number of voxels in each column so the top face sits on the collision surface."""
    return [max(lowest, int(round(z / VOX))) for z in profile(length, height, toe)]


def chevron_face(m, x, y0, z0, w, h, point_plus_y, ca, cb):
    """Chevrons on a board in the YZ plane at x. Tips point to +Y (or -Y)."""
    zc = (h - 1) * 0.5
    for j in range(w):
        for k in range(h):
            yy = j if point_plus_y else (w - 1 - j)
            s = yy + abs(k - zc)
            m.set(x, y0 + j, z0 + k, ca if (int(s) // 3) % 2 == 0 else cb)


def car_transporter_ramp():
    """Unhitched car transporter trailer with its top deck lowered to the road as a loading ramp."""
    L, H, T = 15.0, 1.6, 3.0
    top = tops(L, H, T)
    n = len(top)
    deck_w = 20
    side = 1
    W = deck_w + 2 * side
    m = M(n, W, max(top) + 12)
    y0, y1 = side, side + deck_w - 1
    for i, t in enumerate(top):
        # Deck plate, two voxels thick, with a tread stripe every fourth column.
        zb = max(0, t - 2)
        c = "lsteel" if i % 4 == 0 else "dsteel"
        m.box(i, y0 + 1, zb, i, y1 - 1, t - 1, c)
        # Yellow edges so the deck reads against the road.
        m.box(i, y0, zb, i, y0, t - 1, "yellow")
        m.box(i, y1, zb, i, y1, t - 1, "yellow")
        # Chassis rails under the deck.
        rb = max(0, t - 4)
        for y in (y0 + 3, y1 - 3):
            m.box(i, y, rb, i, y, max(rb, t - 3), "iron")
    # Hazard stripes painted across the top of the deck just before the lip.
    for i in range(n - 8, n):
        for y in range(y0 + 1, y1):
            if ((i + y) // 2) % 2 == 0:
                m.set(i, y, top[i] - 1, "yellow")
            else:
                m.set(i, y, top[i] - 1, "black")
    # Front end of the deck (the lip face): black and yellow hazard stripes.
    for z in range(max(0, top[-1] - 2), top[-1]):
        for y in range(y0, y1 + 1):
            m.set(n - 1, y, z, "yellow" if ((y + z) // 2) % 2 == 0 else "black")
    # Front cross member, king pin plate and landing legs with foot pads.
    m.box(n - 4, y0, top[-1] - 4, n - 2, y1, top[-1] - 3, "blue")
    for y in (y0 + 3, y1 - 3):
        m.box(n - 9, y, 0, n - 8, y, top[n - 9] - 3, "dsteel")
        m.box(n - 10, y - 1, 0, n - 7, y + 1, 0, "iron")
        m.box(n - 9, y, 2, n - 8, y, 2, "lsteel")
    # Tandem axles with twin wheels under the front half.
    for ax in (n - 32, n - 20):
        for (ya, yb) in ((y0, y0 + 2), (y1 - 2, y1)):
            m.cyl("y", ax + 0.5, 3.0, 3.0, ya, yb, "rubber")
            m.cyl("y", ax + 0.5, 3.0, 1.4, ya, yb, "lsteel")
        m.box(ax, y0 + 3, 3, ax, y1 - 3, 3, "iron")
        m.box(ax, y0 + 3, 3, ax, y0 + 3, top[ax] - 3, "iron")
        m.box(ax, y1 - 3, 3, ax, y1 - 3, top[ax] - 3, "iron")
        # Mudguards.
        for (ya, yb) in ((y0, y0 + 2), (y1 - 2, y1)):
            m.box(ax - 4, ya, top[ax] - 3, ax + 5, yb, top[ax] - 3, "black")
    # Side frame of the upper deck, outside the driving width: blue posts and a top rail that follow the slope.
    post_h = 8
    for y in (0, W - 1):
        for i in range(n):
            m.set(i, y, max(0, top[i] - 1), "blue")
        for i in range(10, n, 15):
            m.box(i, y, max(0, top[i] - 1), i, y, top[i] + post_h, "blue")
        for i in range(10, n):
            za, zb = sorted((top[i - 1], top[i]))
            m.box(i, y, za + post_h, i, y, zb + post_h, "blue" if i % 6 else "lsteel")
    # Amber marker lights along the side rail and red tail lights at the toe end.
    for y in (0, W - 1):
        for i in range(17, n, 15):
            m.set(i, y, top[i] + post_h, "amber")
    for y in (0, W - 1):
        m.set(0, y, 0, "lred")
    return finish(m, "ramp_car_transporter", "ramp", 9000, 45000,
                  "15 m car transporter trailer, top deck lowered as a jump ramp (L 15, H 2.1, toe 3, deck 3.0 m)")


def earth_mound_ramp():
    """Roadworks spoil heap pushed into a ramp on the hard shoulder."""
    L, H, T, BACK = 12.0, 1.65, 3.0, 3.0
    top = tops(L, H, T)
    nb = int(round(BACK / VOX))
    peak = top[-1]
    top = top + [max(1, int(round(peak * (1.0 - (k + 1) / float(nb + 1))))) for k in range(nb)]
    n = len(top)
    track_w = 22
    side = 3
    W = track_w + 2 * side
    m = M(n, W, max(top) + 4)
    rng = random.Random(7)
    y0, y1 = side, side + track_w - 1
    for i, t in enumerate(top):
        for y in range(W):
            if y0 <= y <= y1:
                h = t
            else:
                d = (y0 - y) if y < y0 else (y - y1)
                h = max(1, t - 2 * d - rng.randint(0, 1))
            m.box(i, y, 0, i, y, h - 1, "soil")
            # Compacted gravel on the running surface, with a little variation.
            if y0 <= y <= y1:
                c = "rubble" if rng.random() < 0.55 else ("rubble3" if rng.random() < 0.5 else "dconc")
                m.set(i, y, h - 1, c)
                if h >= 2 and rng.random() < 0.3:
                    m.set(i, y, h - 2, "rubble2")
            elif rng.random() < 0.15:
                m.set(i, y, h - 1, "rubble2")
    # Tyre tracks rolled into the surface by the dumper.
    for i in range(n):
        for y in (y0 + 5, y0 + 6, y1 - 6, y1 - 5):
            m.set(i, y, top[i] - 1, "dconc")
    # Orange and white marker posts stuck in the shoulders of the heap, and a lip board.
    for i in range(6, n - nb, 14):
        for y in (1, W - 2):
            base = max(1, top[i] - 2 * (side - 1) - 1)
            for z in range(base, base + 6):
                m.set(i, y, z, "orange" if (z - base) % 2 == 0 else "white")
    lip = n - nb - 1
    for y in range(y0, y1 + 1):
        m.set(lip, y, top[lip] - 1, "orange" if (y // 2) % 2 == 0 else "white")
    return finish(m, "ramp_earth_mound", "ramp", 30000, 2000,
                  "Roadworks earth ramp (L 12, H 1.65, toe 3, back slope 3, track 3.3 m)")


def stunt_kicker_ramp():
    """Promenade stunt show kicker: timber deck on a scaffold, striped skirts and bunting."""
    L, H, T = 10.0, 1.5, 2.0
    top = tops(L, H, T)
    n = len(top)
    deck_w = 20
    side = 1
    W = deck_w + 2 * side
    pole_h = 16
    m = M(n, W, max(top) + pole_h + 2)
    y0, y1 = side, side + deck_w - 1
    for i, t in enumerate(top):
        zb = max(0, t - 2)
        # Deck boards run across the ramp, light and dark in turn.
        m.box(i, y0, zb, i, y1, t - 1, "lwood" if (i // 2) % 2 == 0 else "wood")
        # Red and white striped skirt boards down both sides.
        for y in (0, W - 1):
            m.box(i, y, 0, i, y, t - 1, "red" if (i // 4) % 2 == 0 else "white")
    # Big yellow arrows painted up the deck.
    for a0 in (8, 26, 44):
        for k in range(6):
            for y in range(y0 + 3, y1 - 2):
                yc = (y0 + y1) * 0.5
                if abs(abs(y - yc) - (5 - k)) < 0.8 and a0 + k < n:
                    m.set(a0 + k, y, top[a0 + k] - 1, "yellow")
    # Red lip edge.
    for y in range(y0, y1 + 1):
        m.set(n - 1, y, top[-1] - 1, "red")
    # Scaffold frame under the high end and the back face boarded in.
    for i in range(n - 1, n - 24, -6):
        for y in (y0 + 2, y1 - 2):
            m.box(i, y, 0, i, y, top[i] - 2, "steel")
        m.box(i, y0 + 2, 1, i, y1 - 2, 1, "steel")
    m.box(n - 1, y0, 0, n - 1, y1, top[-1] - 2, "dwood")
    for z in range(0, top[-1] - 1, 3):
        m.box(n - 1, y0, z, n - 1, y1, z, "white")
    # Flag poles at the lip corners, outside the deck, with bunting strung back to the toe.
    for y in (0, W - 1):
        m.box(n - 1, y, top[-1], n - 1, y, top[-1] + pole_h, "lsteel")
        m.set(n - 1, y, top[-1] + pole_h, "yellow")
        m.box(0, y, 1, 0, y, 7, "lsteel")
        zt = top[-1] + pole_h - 1
        for i in range(n):
            z = int(round(7 + (zt - 7) * (i / float(n - 1)) ** 1.6))
            m.set(i, y, z, "black")
            if i % 3 == 1 and z - 1 > top[i]:
                flag = ("cloth_red", "cloth_yellow", "cloth_blue", "cloth_white", "cloth_green")[(i // 3) % 5]
                m.set(i, y, z - 1, flag)
            if i > 0:
                zp = int(round(7 + (zt - 7) * ((i - 1) / float(n - 1)) ** 1.6))
                for zz in range(min(z, zp), max(z, zp) + 1):
                    m.set(i, y, zz, "black")
        # Pennant at the top of each pole.
        m.box(n - 3, y, top[-1] + pole_h - 3, n - 2, y, top[-1] + pole_h - 1, "cloth_red")
    return finish(m, "ramp_stunt_kicker", "ramp", 2500, 6000,
                  "Seaside stunt show kicker ramp (L 10, H 1.5, toe 2, deck 3.0 m)")


def chevron_board(name, plus_y):
    """Red and white chevron board on two legs, face +X."""
    w, h = 10, 5
    m = M(2, w, 7 + h)
    chevron_face(m, 1, 0, 7, w, h, plus_y, "red", "white")
    for y in (2, w - 3):
        m.box(0, y, 0, 0, y, 7 + h - 1, "dsteel")
    m.box(0, 1, 0, 1, 3, 0, "iron")
    m.box(0, w - 4, 0, 1, w - 2, 0, "iron")
    return finish(m, name, "prop", 25, 150,
                  "Chevron board, face +X, chevrons point toward %sY" % ("+" if plus_y else "-"))


def chevron_board_right():
    return chevron_board("chevron_board_right", True)


def chevron_board_left():
    return chevron_board("chevron_board_left", False)


def build():
    return run([car_transporter_ramp, earth_mound_ramp, stunt_kicker_ramp, chevron_board_right, chevron_board_left])
