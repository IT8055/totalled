"""motorbike and scooter (wheels built in, no wheel models, no rider)."""
import numpy as np
from voxlib import Palette, Grid, save_model


def bike_palette():
    pal = Palette()
    P = {}
    P["body"] = pal.paint("body", 1.0)
    P["body2"] = pal.paint("body_dark", 0.7)
    P["tyre"] = pal.add("tyre", (24, 24, 27), "rubber")
    P["hub"] = pal.add("hub", (225, 232, 240), "chrome")
    P["engine"] = pal.add("engine", (120, 126, 140), "metal")
    P["chrome"] = pal.add("chrome", (210, 216, 226), "chrome")
    P["black"] = pal.add("black_plastic", (30, 30, 34), "plastic")
    P["seat"] = pal.add("seat", (34, 34, 40), "interior")
    P["head"] = pal.add("headlight", (255, 248, 200), "light_head")
    P["tail"] = pal.add("taillight", (235, 20, 25), "light_tail")
    P["amber"] = pal.add("indicator", (255, 160, 20), "light_amber")
    P["glass"] = pal.add("glass", (38, 52, 74), "glass")
    P["fuel"] = pal.add("fuel", (255, 150, 30), "fuel")
    P["box"] = pal.add("delivery_box", (255, 120, 30), "cargo")
    P["boxlogo"] = pal.add("delivery_logo", (255, 235, 120), "light_sign")
    return pal, P


def disc(g, P, x0, z0, n, y):
    off = np.arange(n) - (n - 1) / 2.0
    for xi, dx in enumerate(off):
        for zi, dz in enumerate(off):
            d = float(np.hypot(dx, dz))
            if d > n / 2.0:
                continue
            for yy in (y - 1, y, y + 1):
                hub = d <= (0.8 if n == 4 else 1.2) and yy != y
                g.set(x0 + xi, yy, z0 + zi, P["hub"] if hub else P["tyre"])


def build_motorbike():
    pal, P = bike_palette()
    g = Grid(14, 5, 8)
    disc(g, P, 0, 0, 5, 2)          # rear wheel, centre cell (2,2)
    disc(g, P, 9, 0, 5, 2)          # front wheel, centre cell (11,2)
    # swingarm
    for y in (0, 4):
        g.box(1, y, 2, 5, y, 2, P["engine"])
        g.box(5, y, 1, 5, y, 3, P["engine"])
    # engine, exhaust
    g.box(5, 1, 1, 9, 3, 3, P["engine"])
    g.box(6, 0, 1, 9, 0, 1, P["chrome"])
    g.box(6, 4, 1, 9, 4, 1, P["chrome"])
    g.box(6, 0, 2, 6, 0, 3, P["chrome"])
    # tank (paint) with enclosed fuel core
    g.box(5, 1, 4, 9, 3, 5, P["body"])
    g.set(7, 2, 4, P["fuel"])
    g.box(6, 2, 6, 8, 2, 6, P["body"])
    g.box(10, 2, 4, 10, 2, 5, P["body2"])
    # seat and tail
    g.box(0, 1, 5, 5, 3, 5, P["body"])
    g.box(1, 1, 6, 5, 3, 6, P["seat"])
    g.box(0, 1, 6, 0, 3, 6, P["body"])
    g.set(0, 1, 5, P["tail"]); g.set(0, 3, 5, P["tail"]); g.set(0, 2, 5, P["amber"])
    # front end: forks, head tube, bars, light, screen
    for y in (0, 4):
        g.box(11, y, 2, 11, y, 6, P["chrome"])
    g.box(11, 2, 5, 11, 2, 6, P["body"])
    g.box(11, 0, 7, 11, 4, 7, P["black"])
    g.set(12, 2, 6, P["head"])
    g.box(10, 1, 5, 13, 3, 5, P["body"])
    g.set(12, 2, 7, P["glass"])
    g.set(10, 2, 6, P["body"])
    g.set(10, 2, 5, P["body"])
    g.set(11, 0, 6, P["amber"]); g.set(11, 4, 6, P["amber"])
    return save_model(g, pal, "motorbike", "bike", 0.0, [], 190, 6000,
                      notes="Wheels are part of the body (no wheel models). Ground is z=0.")


def build_scooter():
    pal, P = bike_palette()
    g = Grid(12, 5, 9)
    disc(g, P, 0, 0, 4, 2)          # rear wheel x 0..3
    disc(g, P, 8, 0, 4, 2)          # front wheel x 8..11
    for y in (0, 4):
        g.box(1, y, 2, 4, y, 2, P["engine"])
        g.box(10, y, 1, 10, y, 7, P["chrome"])
    # rear body with fuel core, engine covers
    g.box(0, 1, 4, 7, 3, 5, P["body"])
    g.set(6, 2, 5, P["fuel"])
    g.box(4, 1, 1, 5, 3, 3, P["body2"])
    g.box(4, 2, 3, 4, 2, 3, P["engine"])
    # floorboard and leg shield
    g.box(5, 1, 1, 8, 3, 1, P["black"])
    g.box(9, 1, 4, 10, 3, 7, P["body"])
    g.box(6, 1, 2, 8, 1, 4, P["body"]) if False else None
    g.box(9, 2, 2, 9, 2, 3, P["body2"])
    g.box(9, 1, 1, 9, 3, 1, P["black"])
    g.box(9, 1, 2, 9, 1, 3, P["body2"]); g.box(9, 3, 2, 9, 3, 3, P["body2"])
    g.box(10, 2, 4, 11, 2, 4, P["body"])
    g.set(11, 2, 5, P["head"]); g.set(11, 2, 6, P["head"])
    g.box(9, 0, 8, 10, 4, 8, P["black"])
    g.set(9, 1, 7, P["body"])
    g.set(10, 1, 8, P["body"]) if False else None
    g.set(11, 1, 8, P["amber"]); g.set(11, 3, 8, P["amber"])
    # seat
    g.box(5, 1, 6, 8, 3, 6, P["seat"])
    # delivery box on the back (paint in a second shade of the tint, plus lit logo)
    g.box(0, 0, 6, 4, 4, 8, P["box"])
    g.box(0, 1, 7, 0, 3, 7, P["boxlogo"])
    for z in (6, 7, 8):
        pass
    g.set(0, 0, 6, P["tail"]); g.set(0, 4, 6, P["tail"])
    g.box(1, 0, 8, 4, 0, 8, P["body2"]); g.box(1, 4, 8, 4, 4, 8, P["body2"])
    return save_model(g, pal, "scooter", "bike", 0.0, [], 120, 3000,
                      notes="Delivery scooter with a rear top box. Wheels are part of the body. Ground is z=0.")


def build():
    return [build_motorbike(), build_scooter()]
