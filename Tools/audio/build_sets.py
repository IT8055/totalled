"""Build the alternative sound-effect sets B (MELLOW, out_b) and C (RETRO, out_c) and write MANIFEST_SFX_SETS.md.

  python build_sets.py                 build both sets, analyse, write the manifest
  python build_sets.py --set b         only set B (the manifest still lists whatever set C files exist)
  python build_sets.py --only coin     only sounds whose name contains 'coin'
  python build_sets.py --report        skip synthesis, only re-run analysis, spectrograms and manifest

Same finishing rules as build_audio.py: one-shots get fades and are peak-normalised to the sound's peak level;
loops get no fades, are DC-free, loudness-matched to -14 LUFS with a memoryless soft limiter, and are filtered
circularly so they stay seamless. On top of that one-shots get a gentle level fit (soft saturation, then the set's
low-pass) so their RMS lands near the set A original. Never writes music_* files and never touches out/.
"""
import os
import re
import subprocess
import sys
import time

import numpy as np
import soundfile as sf
from scipy import signal

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from dsp import SR, cfilter, fade, normalize_peak, softlimit  # noqa: E402
from sets_common import NAMES, ORIG  # noqa: E402
import sounds_set_b  # noqa: E402
import sounds_set_c  # noqa: E402
import analyze  # noqa: E402

SETS = {
    "b": dict(title="B (MELLOW)", reg=sounds_set_b.SOUNDS_B, out=os.path.join(HERE, "out_b"), lp=4500.0,
              order=6, rms_offset=-1.5, spec=os.path.join(HERE, "spectrograms_b")),
    "c": dict(title="C (RETRO)", reg=sounds_set_c.SOUNDS_C, out=os.path.join(HERE, "out_c"), lp=7500.0,
              order=8, rms_offset=0.0, spec=os.path.join(HERE, "spectrograms_c")),
}
MANIFEST = os.path.join(HERE, "MANIFEST_SFX_SETS.md")
LOOP_LUFS = -14.0
LOOP_CEIL_DB = -1.0
SPEC_NAMES = ["tally_tick", "jackpot", "medal_platinum", "engine_loop", "detonate_ready", "fail", "coin_cascade_loop",
              "reel_spin_loop", "boost", "tally_item_big"]
G_MAX = 4.0
E_MAX = 1.3


def measure_lufs(path):
    p = subprocess.run(["ffmpeg", "-nostats", "-i", path, "-af", "ebur128=peak=true", "-f", "null", "-"],
                       capture_output=True, text=True)
    m = re.search(r"I:\s+(-?[\d.]+)\s+LUFS", p.stderr.split("Summary:")[-1])
    return float(m.group(1)) if m else None


def write_wav(path, x):
    sf.write(path, np.clip(x, -1.0, 1.0), SR, subtype="PCM_16")


def force_channels(x, ch):
    x = np.asarray(x, float)
    if ch == 1 and x.ndim == 2:
        return x.mean(axis=1)
    if ch == 2 and x.ndim == 1:
        return np.stack([x, x], axis=1)
    return x


def lowpass(x, fc, order=4):
    sos = signal.butter(order, fc, "low", fs=SR, output="sos")
    return signal.sosfilt(sos, x, axis=0)


def rms_db(x):
    return 20 * np.log10(np.sqrt(np.mean(x ** 2)) + 1e-12)


def chain(meta, x, g, fc, order=4):
    """g > 0: soft saturation (drive g) raises RMS; g < 0: peak expansion |x|^(1+|g|) lowers RMS at the same peak.
    Then the set low-pass, fades and peak normalisation."""
    pk = np.max(np.abs(x)) + 1e-12
    if g > 0.02:
        x = np.tanh(g * x / pk) / np.tanh(g) * pk
    elif g < -0.02:
        x = np.sign(x) * pk * (np.abs(x) / pk) ** (1.0 - g)
    x = lowpass(x, fc, order)
    x = fade(x, meta["fade_in"], meta["fade_out"])
    return normalize_peak(x, meta["peak_db"])


def finish_oneshot(meta, x, fc, target, target_hi, order=4):
    """Fit the RMS into [target, target_hi] with the gentlest saturation or peak expansion that does it."""
    x = x - np.mean(x, axis=0)
    y = chain(meta, x, 0.0, fc, order)
    r0 = rms_db(y)
    if target <= r0 <= target_hi:
        return y, 0.0
    sign = 1.0 if r0 < target else -1.0
    goal = target if sign > 0 else target_hi
    gmax = G_MAX if sign > 0 else E_MAX
    lo, hi = 0.0, gmax
    for _ in range(14):
        mid = 0.5 * (lo + hi)
        r = rms_db(chain(meta, x, sign * mid, fc, order))
        below = r < goal
        if below == (sign > 0):
            lo = mid  # not far enough yet
        else:
            hi = mid
    g = sign * hi
    return chain(meta, x, g, fc, order), g


def loudness_match_loop(path, x):
    ceil = 10 ** (LOOP_CEIL_DB / 20.0)
    x = normalize_peak(x, -6.0)
    for _ in range(5):
        write_wav(path, x)
        cur = measure_lufs(path)
        if cur is None or abs(cur - LOOP_LUFS) < 0.3:
            break
        x = softlimit(x * 10 ** ((LOOP_LUFS - cur) / 20.0), 0.7, ceil)
    return x


def build(key, only=None):
    cfg = SETS[key]
    os.makedirs(cfg["out"], exist_ok=True)
    for name in NAMES:
        meta = cfg["reg"][name]
        if only and only not in name:
            continue
        t0 = time.time()
        x = force_channels(meta["fn"](), meta["ch"])
        path = os.path.join(cfg["out"], name + ".wav")
        note = ""
        if meta["loop"]:
            x = x - np.mean(x, axis=0)
            x = cfilter(x, 0, cfg["lp"], cfg["order"])
            x = loudness_match_loop(path, x)
        else:
            x, g = finish_oneshot(meta, x, cfg["lp"], ORIG[name][3] + cfg["rms_offset"], ORIG[name][3] + 1.0, cfg["order"])
            note = f"drive {g:.2f}"
        write_wav(path, x)
        print(f"[{key}] built {name:20s} {x.shape[0] / SR:5.2f}s {note:12s} {time.time() - t0:4.1f}s", flush=True)


def check_row(key, name, f, loop):
    """Drop-in checks against the set A original. Returns a list of problem strings."""
    n0, ch0, pk0, rms0, cen0 = ORIG[name]
    d0 = n0 / SR
    issues = []
    if not (0.8 * d0 - 1e-6 <= f["dur"] <= 1.2 * d0 + 1e-6):
        issues.append("duration")
    if f["ch"] != ch0:
        issues.append("channels")
    dr = f["rms"] - rms0
    lo_lim = -3.0 if key == "b" else -2.0
    if not (lo_lim <= dr <= 2.0):
        issues.append(f"RMS {dr:+.1f} dB")
    if not loop and abs(f["peak"] - ORIG[name][2]) > 0.15:
        issues.append("peak")
    if loop and f["seam"] > 4.0:
        issues.append("seam")
    if loop and f["lufs"] is not None and abs(f["lufs"] - LOOP_LUFS) > 0.5:
        issues.append("LUFS")
    if key == "b" and f["centroid"] > 1500 and f["centroid"] >= cen0:
        issues.append("centroid")
    return issues


def hi_share(x, sr, fc):
    m = x if x.ndim == 1 else x.mean(axis=1)
    spec = np.abs(np.fft.rfft(m * np.hanning(len(m)))) ** 2
    fr = np.fft.rfftfreq(len(m), 1.0 / sr)
    return float(spec[fr > fc].sum() / (spec.sum() + 1e-18))


def analyse(key):
    cfg = SETS[key]
    rows, problems = [], []
    os.makedirs(cfg["spec"], exist_ok=True)
    for name in NAMES:
        path = os.path.join(cfg["out"], name + ".wav")
        if not os.path.exists(path):
            continue
        meta = cfg["reg"][name]
        x, sr = sf.read(path)
        info = sf.info(path)
        f = analyze.features(x, sr)
        f["lufs"] = measure_lufs(path) if meta["loop"] else None
        f["hi5k"] = hi_share(x, sr, 5000)
        f["hi8k"] = hi_share(x, sr, 8000)
        if sr != SR or info.subtype != "PCM_16":
            problems.append(f"{name}: format {sr} {info.subtype}")
        if not meta["loop"] and (f["start"] > 0.01 or f["end"] > 0.01):
            problems.append(f"click risk start {f['start']:.3f} end {f['end']:.3f}")
        issues = check_row(key, name, f, meta["loop"])
        rows.append((name, f, meta, issues))
        if name in SPEC_NAMES:
            analyze.spectrogram_png(path, x, sr, os.path.join(cfg["spec"], name + ".png"), f"{name} [{key}]")
    return rows, problems


def write_manifest():
    lines = ["# TOTALLED alternative sound-effect sets", "",
             "Set B (MELLOW, `out_b/`) and set C (RETRO, `out_c/`). Each replaces the same 28 sounds as set A (ARCADE, `out/`) under the same file names.",
             "All files 48 kHz, 16-bit PCM, same channel count as set A. Regenerate: `python Tools/audio/build_sets.py` (`--set b|c`, `--only <text>`, `--report`).",
             "Synthesis is seeded from the file name plus the set letter, so rebuilds are bit-identical. Code: `sounds_set_b.py`, `sounds_set_c.py`, `sets_common.py`.", "",
             "Seam ratio = |last sample - first sample| divided by the RMS sample-to-sample step (near 1 or below means no click at the wrap). "
             "Loops are loudness-matched to -14 LUFS (ffmpeg ebur128). One-shots are peak-normalised to the same peak as set A. "
             "Orig columns are set A's values for the same file. `>5 kHz` and `>8 kHz` are the shares of spectral energy above those frequencies (set B is low-passed at 4.5 kHz, 6th order; set C at 7.5 kHz, 8th order). "
             "Drop-in check lists any rule that is outside its limit (duration +-20%, channels, RMS within -3/+2 dB for B and -2/+2 dB for C, loop seam, LUFS); `ok` means none.", ""]
    all_problems = []
    for key in ("b", "c"):
        cfg = SETS[key]
        rows, problems = analyse(key)
        lines += [f"## Set {cfg['title']}", "",
                  "| File | Dur (s) | Orig dur | Loop | Ch | Peak dBFS | RMS dBFS | Orig RMS | Centroid Hz | Orig centroid | <200 Hz | >5 kHz | >8 kHz | Seam / LUFS | Drop-in check | How it was made |",
                  "|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|"]
        for name, f, meta, issues in rows:
            n0, ch0, pk0, rms0, cen0 = ORIG[name]
            seam = f"seam {f['seam']:.2f}, {f['lufs']:.1f} LUFS" if meta["loop"] else "-"
            lines.append(f"| {name}.wav | {f['dur']:.3f} | {n0 / SR:.3f} | {'yes' if meta['loop'] else 'no'} | {f['ch']} | "
                         f"{f['peak']:.1f} | {f['rms']:.1f} | {rms0:.1f} | {f['centroid']:.0f} | {cen0} | "
                         f"{f['lo200'] * 100:.0f}% | {f['hi5k'] * 100:.1f}% | {f['hi8k'] * 100:.2f}% | {seam} | {', '.join(issues) or 'ok'} | {meta['how']} |")
            if issues:
                all_problems.append(f"set {key} {name}: {', '.join(issues)}")
        lines.append("")
        all_problems += [f"set {key} {p}" for p in problems]
        if len(rows) < len(NAMES):
            lines += [f"_Only {len(rows)} of {len(NAMES)} files exist for set {key} so far._", ""]
    if all_problems:
        lines += ["## Open issues found by the analysis", ""] + [f"- {p}" for p in all_problems]
    open(MANIFEST, "w", encoding="utf-8").write("\n".join(lines) + "\n")
    print(f"manifest written, {len(all_problems)} issues")
    for p in all_problems:
        print("ISSUE", p)


def main():
    args = sys.argv[1:]
    only = args[args.index("--only") + 1] if "--only" in args else None
    which = args[args.index("--set") + 1].lower() if "--set" in args else "both"
    keys = ["b", "c"] if which == "both" else [which]
    if "--report" not in args:
        for k in keys:
            build(k, only)
    write_manifest()


if __name__ == "__main__":
    main()
