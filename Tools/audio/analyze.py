"""Analytical verification (we cannot listen): level, spectrum, loop seam, spectrograms, manifest."""
import glob
import json
import os

import numpy as np
import soundfile as sf
from PIL import Image, ImageDraw
from scipy import signal

EXTRA = ["engine_loop", "impact_heavy_1", "impact_small_1", "explosion_big", "glass_smash_1", "crowd_panic", "fail", "detonate_ready"]
SPECTRO_NAMES = ["tally_tick", "tally_coin", "tally_item", "tally_item_big", "bonus_big",
                 "multiplier_up", "reel_spin_loop", "jackpot"]

# What each family should look like: (label, test(features) -> bool)
CHECKS = {
    "impact_small": ("15-80% below 200 Hz and onset (first 30 ms) >1 kHz level within 10 dB of the <200 Hz level", lambda f: 0.15 < f["lo200"] < 0.8 and f["early_hi"] > -10),
    "impact_medium": ("strong low end (>35% below 200 Hz) and onset (first 30 ms) >1 kHz level within 10 dB of the <200 Hz level", lambda f: f["lo200"] > 0.35 and f["early_hi"] > -10),
    "impact_heavy": ("strong low end (>40% below 200 Hz) and onset (first 30 ms) >1 kHz level within 10 dB of the <200 Hz level", lambda f: f["lo200"] > 0.40 and f["early_hi"] > -10),
    "explosion": (">60% below 200 Hz and onset >1 kHz level within 12 dB of <200 Hz level", lambda f: f["lo200"] > 0.60 and f["early_hi"] > -12),
    "glass": ("centroid >3 kHz", lambda f: f["centroid"] > 3000),
    "tally": ("centroid >1 kHz, <3% below 200 Hz", lambda f: f["centroid"] > 1000 and f["lo200"] < 0.03),
    "coins": ("centroid >3 kHz", lambda f: f["centroid"] > 3000),
}


def _early_hi(m, sr):
    """Onset broadband-ness: level of the >1 kHz band relative to the <200 Hz band over the first 30 ms (dB)."""
    from scipy import signal as sg
    seg = m[: int(0.03 * sr)]
    seg = np.concatenate([seg, np.zeros(2000)])
    hi = sg.sosfilt(sg.butter(4, 1000, "high", fs=sr, output="sos"), seg)
    lo = sg.sosfilt(sg.butter(4, 200, "low", fs=sr, output="sos"), seg)
    return float(20 * np.log10((np.sqrt(np.mean(hi ** 2)) + 1e-9) / (np.sqrt(np.mean(lo ** 2)) + 1e-9)))


def features(x, sr):
    m = x if x.ndim == 1 else x.mean(axis=1)
    spec = np.abs(np.fft.rfft(m * np.hanning(len(m)))) ** 2
    fr = np.fft.rfftfreq(len(m), 1.0 / sr)
    tot = spec.sum() + 1e-18
    d = np.diff(m)
    wrap = abs(m[0] - m[-1])
    return dict(
        dur=len(m) / sr,
        ch=1 if x.ndim == 1 else x.shape[1],
        peak=20 * np.log10(np.max(np.abs(x)) + 1e-12),
        rms=20 * np.log10(np.sqrt(np.mean(x ** 2)) + 1e-12),
        centroid=float((fr * spec).sum() / tot),
        lo200=float(spec[fr < 200].sum() / tot),
        hi4k=float(spec[fr > 4000].sum() / tot),
        seam=float(wrap / (np.sqrt(np.mean(d ** 2)) + 1e-12)),
        start=float(abs(m[0])), end=float(abs(m[-1])),
        early_hi=_early_hi(m, sr),
    )


def _cmap(v):
    stops = [(0.0, (8, 6, 24)), (0.25, (60, 20, 110)), (0.5, (190, 40, 90)), (0.75, (250, 150, 30)), (1.0, (255, 250, 200))]
    v = np.clip(v, 0, 1)
    out = np.zeros(v.shape + (3,))
    for (a, ca), (b, cb) in zip(stops[:-1], stops[1:]):
        m = (v >= a) & (v <= b)
        w = ((v - a) / (b - a))[m][:, None]
        out[m] = np.array(ca) * (1 - w) + np.array(cb) * w
    return out.astype(np.uint8)


def spectrogram_png(path, x, sr, out_png, title):
    m = x if x.ndim == 1 else x.mean(axis=1)
    nper = 512 if len(m) / sr < 1.2 else 2048
    f, t, Z = signal.stft(m, sr, nperseg=nper, noverlap=nper * 3 // 4)
    P = 20 * np.log10(np.abs(Z) + 1e-7)
    P = np.clip((P - (P.max() - 80)) / 80, 0, 1)
    fl = np.geomspace(60, 20000, 320)
    img = np.stack([np.interp(fl, f, P[:, i]) for i in range(P.shape[1])], axis=1)[::-1]
    W = 900
    rgb = Image.fromarray(_cmap(img)).resize((W, 320), Image.BILINEAR)
    canvas = Image.new("RGB", (W + 60, 320 + 34), (15, 15, 20))
    canvas.paste(rgb, (56, 18))
    d = ImageDraw.Draw(canvas)
    d.text((58, 3), f"{title}  ({len(m) / sr:.2f}s, log freq 60 Hz - 20 kHz)", fill=(230, 230, 230))
    for fv in (100, 200, 500, 1000, 2000, 5000, 10000, 20000):
        y = 18 + 319 - int(np.log(fv / 60) / np.log(20000 / 60) * 319)
        d.line([(52, y), (56, y)], fill=(200, 200, 200))
        d.text((8, y - 5), f"{fv}", fill=(200, 200, 200))
    for tv in np.arange(0, len(m) / sr, 0.5 if len(m) / sr > 1 else 0.1):
        xx = 56 + int(tv / (len(m) / sr) * W)
        d.line([(xx, 338), (xx, 334)], fill=(200, 200, 200))
        d.text((xx + 2, 335), f"{tv:g}", fill=(160, 160, 160))
    canvas.save(out_png)


def run(out_dir, spec_dir, manifest_path, sounds):
    os.makedirs(spec_dir, exist_ok=True)
    meta_json = os.path.join(os.path.dirname(manifest_path), "music_meta.json")
    music_meta = json.load(open(meta_json)) if os.path.exists(meta_json) else {}
    rows, problems = [], []
    from build_audio import measure_lufs
    for path in sorted(glob.glob(os.path.join(out_dir, "*.wav"))):
        name = os.path.basename(path)[:-4]
        x, sr = sf.read(path)
        info = sf.info(path)
        f = features(x, sr)
        meta = sounds.get(name) or music_meta.get(name) or {}
        loop = bool(meta.get("loop")) or name.endswith("_loop")
        fam = meta.get("family", "music" if name.startswith("music_") else "misc")
        f["lufs"] = measure_lufs(path) if loop else None
        ok = ""
        if fam in CHECKS:
            lab, test = CHECKS[fam]
            ok = "pass" if test(f) else "FAIL"
            if ok == "FAIL":
                problems.append(f"{name}: expected {lab}; got centroid {f['centroid']:.0f} Hz, lo200 {f['lo200']:.2f}")
        if sr != 48000 or info.subtype != "PCM_16":
            problems.append(f"{name}: format {sr} {info.subtype}")
        if loop and f["seam"] > 4.0:
            problems.append(f"{name}: loop seam ratio {f['seam']:.2f}")
        if not loop and (f["start"] > 0.01 or f["end"] > 0.01):
            problems.append(f"{name}: click risk start {f['start']:.3f} end {f['end']:.3f}")
        rows.append((name, f, loop, fam, meta.get("how", ""), ok))
        if name in SPECTRO_NAMES or name in EXTRA:
            spectrogram_png(path, x, sr, os.path.join(spec_dir, name + ".png"), name)
    lines = ["# TOTALLED audio manifest", "",
             "All files 48 kHz, 16-bit PCM. Regenerate: `python Tools/audio/build_audio.py` (add `--music` for the ComfyUI music loops).",
             "Synthesised sounds are seeded from the file name, so rebuilds are bit-identical.", "",
             "Seam ratio = |last sample - first sample| divided by the RMS sample-to-sample step. A value near 1 or below means the wrap point is no bigger than a normal sample step (no click). ",
             "Loops are loudness-matched to -14 LUFS (ffmpeg ebur128, integrated) with a memoryless soft limiter holding peaks under -1 dBFS (which preserves periodicity). One-shots are peak-normalised to -1 dBFS.", "",
             "| File | Dur (s) | Loop | Ch | Peak dBFS | RMS dBFS | Centroid Hz | <200 Hz | Seam / LUFS | Spectral check | How it was made |",
             "|---|---|---|---|---|---|---|---|---|---|---|"]
    for name, f, loop, fam, how, ok in rows:
        seam = f"seam {f['seam']:.2f}, {f['lufs']:.1f} LUFS" if loop else "-"
        lines.append(f"| {name}.wav | {f['dur']:.2f} | {'yes' if loop else 'no'} | {f['ch']} | {f['peak']:.1f} | {f['rms']:.1f} | "
                     f"{f['centroid']:.0f} | {f['lo200'] * 100:.0f}% | {seam} | {ok or '-'} | {how} |")
    if problems:
        lines += ["", "## Open issues found by the analysis", ""] + [f"- {p}" for p in problems]
    open(manifest_path, "w", encoding="utf-8").write("\n".join(lines) + "\n")
    print(f"{len(rows)} files analysed, {len(problems)} issues")
    for p in problems:
        print("ISSUE", p)
