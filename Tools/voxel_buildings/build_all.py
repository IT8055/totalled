"""Regenerate every building: blender -b --python-exit-code 1 --python build_all.py [-- theme ...]
Writes Content/TotalledData/Voxels/<name>.vox + .json. Fails if any voxel is not grounded."""
import os, sys, importlib
sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from registry import THEMES


def main():
    only = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    results = []
    for theme in THEMES:
        if only and theme not in only:
            continue
        if not os.path.exists(os.path.join(HERE, "models", theme + ".py")):
            continue
        mod = importlib.import_module("models." + theme)
        results += mod.build()
    print("%-20s %-14s %8s %5s" % ("model", "size", "voxels", "pal"))
    for r in results:
        print("%-20s %-14s %8d %5d" % (r["name"], "x".join(map(str, r["size"])), r["voxels"], r["palette"]))


main()
