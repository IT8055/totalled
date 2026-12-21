"""wheel_car, wheel_van, wheel_truck. Axle along Y, symmetric about the Y mid-plane
(hub shows on both faces, so no left/right mirroring is needed)."""
import numpy as np
from voxlib import Palette, Grid, save_model


def build_wheel(name, n, chrome_r, metal_r):
    pal = Palette()
    rub = pal.add("tyre", (24, 24, 27), "rubber")
    met = pal.add("hub", (150, 156, 168), "metal")
    chr_ = pal.add("chrome_cap", (225, 232, 240), "chrome")
    g = Grid(n, 2, n)
    off = np.arange(n) - (n - 1) / 2.0
    for xi, dx in enumerate(off):
        for zi, dz in enumerate(off):
            d = float(np.hypot(dx, dz))
            if d > n / 2.0:
                continue
            c = rub
            if d <= metal_r:
                c = met
            if d <= chrome_r:
                c = chr_
            for y in range(2):
                g.set(xi, y, zi, c)
    mass = {4: 12, 5: 18, 7: 50}[n]
    return save_model(g, pal, name, "wheel", 0.0, [], mass, {4: 60, 5: 110, 7: 300}[n],
                      notes="Axle along Y. Hub on both faces, so it is symmetric: use for left and right.")


def build():
    return [build_wheel("wheel_car", 4, 0.8, 1.2),
            build_wheel("wheel_van", 5, 0.5, 1.5),
            build_wheel("wheel_truck", 7, 1.0, 2.3)]
