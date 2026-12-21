"""Render building previews.

blender -b --python-exit-code 1 --python render_buildings.py -- [name | cut:name | sheet ...]
  name       3/4 front view  -> previews/<name>.png (with a 30x12x10 reference car in front)
  cut:name   cutaway (front half of the Y range removed) -> previews/<name>_cut.png
  sheet      contact sheet per theme -> previews/sheet_<theme>.png
No args: render all buildings and all sheets.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.dont_write_bytecode = True
import numpy as np  # noqa: E402
import bpy  # noqa: E402
import render_preview as rp  # noqa: E402
from registry import THEMES, ALL  # noqa: E402

W, H = 960, 720
CORNER = {"bank_corner", "pub_corner"}


def car_array():
    a = np.zeros((30, 12, 10), np.uint8)
    a[:, :, 1:6] = 1
    a[8:22, 1:11, 6:10] = 2
    a[8:22, 1:11, 7:9] = 3
    a[:, :, 0] = 0
    a[3:6, 0:12, 0:2] = 0
    return a


def load(name):
    return rp.load_model(name)


def one(name, cut=False, car=True):
    meta, arr, rgba = load(name)
    table, emis = rp.model_colours(meta, rgba, name)
    if cut:
        arr = arr.copy()
        arr[:, arr.shape[1] // 2 + 1:, :] = 0
    sc, co, cam, engine = rp.setup_scene(W, H)
    mats = rp.make_materials()
    parts = [rp.faces_for(arr, (0, 0, 0), table, emis)]
    if car and not cut:
        ct = np.zeros((256, 3), np.float32)
        ct[1] = (0.85, 0.15, 0.15); ct[2] = (0.6, 0.1, 0.1); ct[3] = (0.3, 0.45, 0.6)
        parts.append(rp.faces_for(car_array(), (arr.shape[0] + 6, arr.shape[1] * 0.5 - 6, 0), ct, np.zeros(256, np.float32)))
    verts = np.concatenate([p[0] for p in parts]); cols = np.concatenate([p[1] for p in parts])
    ems = np.concatenate([p[2] for p in parts])
    rp.make_object(name, verts, cols, ems, mats=mats)
    rp.add_ground(mats, (verts[:, 0].mean(), verts[:, 1].mean()), 900, 0)
    az = 62 if cut else (46 if name in CORNER else 33)
    rp.aim_camera(co, cam, rp.corners_of(verts.min(0), verts.max(0)), W, H, az=az, el=26, margin=1.08)
    out = os.path.join(rp.PREV, name + ("_cut" if cut else "") + ".png")
    rp.render_to(out)
    print("rendered", out)


def sheet(theme):
    names = [n for n in THEMES[theme] if os.path.exists(os.path.join(rp.PREV, n + ".png"))]
    if names:
        rp.contact_sheet(names, os.path.join(rp.PREV, "sheet_" + theme + ".png"), cols=3)
        print("sheet", theme, len(names))


def main():
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    rp.OUT_DIR  # noqa
    if not args:
        for n in ALL:
            if os.path.exists(os.path.join(rp.OUT_DIR, n + ".json")):
                one(n)
        for t in THEMES:
            sheet(t)
        return
    for a in args:
        if a == "sheet":
            for t in THEMES:
                sheet(t)
        elif a.startswith("cut:"):
            one(a[4:], cut=True)
        else:
            one(a)


main()
