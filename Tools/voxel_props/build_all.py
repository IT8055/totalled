"""Regenerate every prop and pedestrian:
blender -b --python-exit-code 1 --python build_all.py [-- street motorway seaside peds ramps]"""
import importlib
import os
import sys

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

FAMILIES = ["street", "motorway", "seaside", "peds", "ramps", "docklands", "village"]


def main():
    only = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    results = []
    for fam in FAMILIES:
        if only and fam not in only:
            continue
        if not os.path.exists(os.path.join(HERE, "models", fam + ".py")):
            continue
        mod = importlib.import_module("models." + fam)
        results += mod.build()
    print("%-22s %-14s %8s %7s" % ("model", "size", "voxels", "pieces"))
    for r in results:
        print("%-22s %-14s %8d %7d" % (r["name"], "x".join(map(str, r["size"])), r["voxels"], r["pieces"]))
    from models.common import FAILURES
    if FAILURES:
        print("FAILURES:\n" + "\n".join(FAILURES))
        raise SystemExit(1)


main()
