"""Regenerate all TOTALLED audio.

  python build_audio.py              synthesise every sound, then analyse + spectrograms + MANIFEST.md
  python build_audio.py --only coin  only sounds whose name contains 'coin'
  python build_audio.py --music      also (re)generate the three music loops via ComfyUI ACE-Step (see music.py)
  python build_audio.py --report     skip synthesis, only re-run analysis/spectrograms/manifest

Synthesis is seeded from each file name so output is deterministic.
Requires numpy, scipy, soundfile, pillow and ffmpeg on PATH (for loudness measurement of loops).
"""
import json
import os
import re
import subprocess
import sys
import time

import numpy as np
import soundfile as sf

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from dsp import SR, fade, normalize_peak, softlimit  # noqa: E402
from registry import SOUNDS  # noqa: E402
import sounds_ui  # noqa: E402,F401
import sounds_world  # noqa: E402,F401
import sounds_detonation  # noqa: E402,F401

OUT = os.path.join(HERE, "out")
LOOP_LUFS = -14.0
PEAK_DB = -1.0


def measure_lufs(path):
    p = subprocess.run(["ffmpeg", "-nostats", "-i", path, "-af", "ebur128=peak=true", "-f", "null", "-"],
                       capture_output=True, text=True)
    tail = p.stderr.split("Summary:")[-1]
    m = re.search(r"I:\s+(-?[\d.]+)\s+LUFS", tail)
    return float(m.group(1)) if m else None


def write_wav(path, x):
    sf.write(path, np.clip(x, -1.0, 1.0), SR, subtype="PCM_16")


def finish(meta, x):
    x = np.asarray(x, float)
    if x.ndim == 2 and np.allclose(x[:, 0], x[:, 1]):
        x = x[:, 0]
    x = x - np.mean(x, axis=0)
    if meta["loop"]:
        return x
    x = fade(x, meta["fade_in"], meta["fade_out"])
    return normalize_peak(x, meta.get("peak_db", PEAK_DB))


def loudness_match_loop(path, x, target):
    ceil = 10 ** (PEAK_DB / 20.0)
    x = normalize_peak(x, -6.0)
    for _ in range(4):
        write_wav(path, x)
        cur = measure_lufs(path)
        if cur is None or abs(cur - target) < 0.3:
            break
        x = softlimit(x * 10 ** ((target - cur) / 20.0), 0.7, ceil)
    return x


def build(only=None):
    os.makedirs(OUT, exist_ok=True)
    for name, meta in SOUNDS.items():
        if only and only not in name:
            continue
        t0 = time.time()
        x = finish(meta, meta["fn"]())
        path = os.path.join(OUT, name + ".wav")
        if meta["loop"]:
            x = loudness_match_loop(path, x, meta["lufs"] or LOOP_LUFS)
        write_wav(path, x)
        print(f"built {name:24s} {len(x) / SR:5.2f}s  {time.time() - t0:4.1f}s")


def main():
    args = sys.argv[1:]
    only = args[args.index("--only") + 1] if "--only" in args else None
    if "--report" not in args:
        build(only)
    if "--music" in args:
        import music
        music.main()
    import analyze
    analyze.run(OUT, os.path.join(HERE, "spectrograms"), os.path.join(HERE, "MANIFEST.md"), SOUNDS)


if __name__ == "__main__":
    main()
