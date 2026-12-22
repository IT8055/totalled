"""Music loops via ACE-Step 1.5 (turbo AIO checkpoint) in a local ComfyUI, then loop-made in numpy.

  python music.py              generate candidates through ComfyUI (uses a running server, or starts and stops its own), then process
  python music.py --style b|c  extra styles: B synthwave -> out_b, C lo-fi -> out_c (raw takes in music_raw/b, music_raw/c)
  python music.py --reprocess  skip ComfyUI, rebuild the loops from the raw candidates in music_raw/

Rules followed: one ComfyUI process only (an already running server is reused, never duplicated),
jobs are strictly serial, models are freed (POST /free) after the last job, and a server that this
script started is stopped again at the end.

Loop making: ACE-Step ends songs early (silent tail), so each candidate is generated much longer than needed.
The active region is found, the beat grid (tempo refined around the requested BPM, bar phase from onset flux) is
estimated, and a bar-aligned window of `bars` bars + XFADE is chosen where the head and tail sound most alike.
The tail is then cross-faded into the head (equal power), giving a loop whose end flows into its start.
"""
import json
import os
import subprocess
import sys
import time
import urllib.request
import urllib.parse
import uuid

import numpy as np
import soundfile as sf
from scipy import signal

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from dsp import SR, loop_xfade, softlimit, normalize_peak  # noqa: E402

COMFY_ROOT = r"E:\AI\_Launchers\ComfyUI-Easy-Install"
URL = "http://127.0.0.1:8188"
RAW = os.path.join(HERE, "music_raw")
OUT = os.path.join(HERE, "out")
XFADE = 3.0
SEEDS = (101, 202, 303, 404, 505)
SOURCE_SECONDS = {"music_menu_loop": 110.0, "music_tally_loop": 100.0, "music_run_loop": 110.0}
NO_ENDING = ", continuous groove from the first beat to the last, no intro, no outro, no ending, no fade out, steady energy"
# Revamp (hard, loud, exciting). Prompts describe the sound wanted and what to avoid; no artist names.
TRACKS = {
    "music_menu_loop": dict(
        bpm=124, bars=16, key="E minor",
        tags=("Big beat breakbeat funk rock, swagger and attitude, instrumental, crunchy loud distorted breakbeat drums, "
              "fuzz bass riff, wah guitar and overdriven guitar riff, gritty Hammond organ stabs, punchy brass stabs, "
              "dusty snare, heavy compression, minor blues tonality, confident, cool and menacing, "
              "not cute, not jolly, no chiptune, no glockenspiel, no ukulele, no whistling, no vocals, no singing"),
        how="ACE-Step 1.5 turbo (ComfyUI), 124 BPM E minor, big-beat funk rock prompt; 16 bars, tail cross-faded into head (3 s equal power)."),
    "music_tally_loop": dict(
        bpm=128, bars=16, key="D minor", hi_max=0.20,
        tags=("Punchy up-tempo funk breakbeat, instrumental, tight hard drums, driving funk bassline, "
              "big brass stabs and horn hits building like a jackpot, dorian groove, tense then triumphant, "
              "rhythm guitar scratches, sparse arrangement with space on top, no long lead melody, "
              "not cute, no chiptune, no glockenspiel, no bells, no whistling, no vocals, no singing"),
        how="ACE-Step 1.5 turbo (ComfyUI), 128 BPM D minor, funk breakbeat brass-stab prompt; 16 bars, tail cross-faded into head (3 s equal power)."),
    "music_run_loop": dict(
        bpm=174, bars=32, key="F minor",
        tags=("Breakneck car chase drum and bass, jungle, 174 BPM, fast aggressive chopped breakbeats, hard snare, "
              "growling distorted reese bass, overdriven guitar stabs, dark and urgent, relentless, minor key, "
              "hard hitting and loud, instrumental, "
              "no cute melodies, no chiptune, no whistling, no ukulele, no glockenspiel, no bright major key, no vocals, no singing"),
        how="ACE-Step 1.5 turbo (ComfyUI), 174 BPM F minor, dark drum and bass prompt; 32 bars, tail cross-faded into head (3 s equal power)."),
}


# ---------------------------------------------------------------- additional styles (B synthwave, C lo-fi)
# Built for long sessions: longer loops, nothing harsh, groove-led, instrumental. No artist names.
CALM = (", instrumental, groove-led, smooth and warm, soft top end, no harsh distortion, no piercing highs, "
        "no repeating lead melody, no vocals, no singing, no choir, no humming, no spoken words")
TRACKS_B = {
    "music_menu_loop": dict(
        bpm=100, bars=32, key="A minor", hi_max=0.10,
        tags=("Retro synthwave, 100 BPM, minor key, warm analog pads, slow pulsing bass, gated reverb snare, "
              "gentle arpeggio, night drive mood, cool and relaxed, spacious, evolving" + CALM),
        how="retro synthwave night-drive prompt"),
    "music_run_loop": dict(
        bpm=128, bars=48, key="E minor", hi_max=0.14,
        tags=("Driving synthwave, 128 BPM, punchy side-chained bass, fast arpeggios, electronic toms, "
              "tight kick and snare, urgent but smooth, steady forward drive, minor key" + CALM),
        how="driving synthwave prompt"),
    "music_tally_loop": dict(
        bpm=118, bars=32, key="C major", hi_max=0.14,
        tags=("Bright triumphant synth-pop, 118 BPM, lifting chords, brass-like synth stabs, hand claps, "
              "building pay-out feel, warm, uplifting, tight groove" + CALM),
        how="triumphant synth-pop prompt"),
}
TRACKS_C = {
    "music_menu_loop": dict(
        bpm=82, bars=24, key="F major", hi_max=0.08, hi_min=0.001,
        tags=("Lo-fi hip hop, 82 BPM, mellow electric piano chords, warm upright bass, soft dusty boom bap drums, "
              "light vinyl texture, laid back, jazzy, relaxed, cosy" + CALM),
        how="lo-fi hip hop prompt"),
    "music_run_loop": dict(
        bpm=96, bars=32, key="D minor", hi_max=0.10, hi_min=0.002,
        tags=("Funky laid-back boom bap, 96 BPM, head-nodding cruising groove, clavinet and electric piano, "
              "round bass, crisp but soft drums, steady rolling groove" + CALM),
        how="laid-back funky boom bap prompt"),
    "music_tally_loop": dict(
        bpm=100, bars=32, key="G major", hi_max=0.10, hi_min=0.002,
        tags=("Feel-good jazzy lo-fi funk, 100 BPM, electric piano stabs, muted trumpet hits, building, warm, "
              "satisfying pay-out feel, mellow drums" + CALM),
        how="feel-good jazzy lo-fi funk prompt"),
}
SOURCE_B = {"music_menu_loop": 190.0, "music_run_loop": 200.0, "music_tally_loop": 160.0}
SOURCE_C = {"music_menu_loop": 170.0, "music_run_loop": 190.0, "music_tally_loop": 180.0}
# style key -> config. Style "a" is the original behaviour and files, untouched.
STYLES = {
    "a": dict(tracks=TRACKS, source=SOURCE_SECONDS, raw=RAW, out=OUT, air=2.0, sets=False),
    "b": dict(tracks=TRACKS_B, source=SOURCE_B, raw=os.path.join(RAW, "b"), out=os.path.join(HERE, "out_b"), air=0.0, sets=True),
    "c": dict(tracks=TRACKS_C, source=SOURCE_C, raw=os.path.join(RAW, "c"), out=os.path.join(HERE, "out_c"), air=0.0, sets=True),
}


def http(path, data=None, timeout=60):
    req = urllib.request.Request(URL + path, data=None if data is None else json.dumps(data).encode(),
                                 headers={"Content-Type": "application/json"})
    with urllib.request.urlopen(req, timeout=timeout) as r:
        return r.read()


def server_up():
    try:
        http("/system_stats", timeout=3)
        return True
    except Exception:
        return False


def start_server():
    exe = os.path.join(COMFY_ROOT, "python_embeded", "python.exe")
    proc = subprocess.Popen([exe, "-I", "-W", "ignore::FutureWarning", os.path.join(COMFY_ROOT, "ComfyUI", "main.py"),
                             "--windows-standalone-build", "--disable-auto-launch"], cwd=COMFY_ROOT,
                            stdout=open(os.path.join(HERE, "comfy_server.log"), "w"), stderr=subprocess.STDOUT)
    for _ in range(120):
        time.sleep(3)
        if server_up():
            return proc
        if proc.poll() is not None:
            raise RuntimeError("ComfyUI exited early, see comfy_server.log")
    raise RuntimeError("ComfyUI did not come up in 6 minutes")


def graph(tags, bpm, key, seconds, seed, prefix):
    return {
        "97": {"class_type": "CheckpointLoaderSimple", "inputs": {"ckpt_name": "ace_step_1.5_turbo_aio.safetensors"}},
        "94": {"class_type": "TextEncodeAceStepAudio1.5", "inputs": {
            "clip": ["97", 1], "tags": tags, "lyrics": "[Instrumental]", "seed": seed, "bpm": bpm,
            "duration": seconds, "timesignature": "4", "language": "unknown", "keyscale": key,
            "generate_audio_codes": True, "cfg_scale": 2.0, "temperature": 0.85, "top_p": 0.9, "top_k": 0, "min_p": 0.0}},
        "78": {"class_type": "ModelSamplingAuraFlow", "inputs": {"model": ["97", 0], "shift": 3}},
        "98": {"class_type": "EmptyAceStep1.5LatentAudio", "inputs": {"seconds": seconds, "batch_size": 1}},
        "47": {"class_type": "ConditioningZeroOut", "inputs": {"conditioning": ["94", 0]}},
        "3": {"class_type": "KSampler", "inputs": {
            "model": ["78", 0], "positive": ["94", 0], "negative": ["47", 0], "latent_image": ["98", 0],
            "seed": seed, "steps": 8, "cfg": 1, "sampler_name": "euler", "scheduler": "simple", "denoise": 1}},
        "18": {"class_type": "VAEDecodeAudio", "inputs": {"samples": ["3", 0], "vae": ["97", 2]}},
        "106": {"class_type": "SaveAudio", "inputs": {"audio": ["18", 0], "filename_prefix": prefix}},
    }


def run_job(g):
    pid = json.loads(http("/prompt", {"prompt": g, "client_id": str(uuid.uuid4())}))["prompt_id"]
    while True:
        time.sleep(3)
        h = json.loads(http(f"/history/{pid}"))
        if pid in h and h[pid].get("status", {}).get("completed") is not None:
            if h[pid]["status"].get("status_str") != "success":
                raise RuntimeError(json.dumps(h[pid]["status"])[:2000])
            out = h[pid]["outputs"]["106"]
            return out["audio"][0] if "audio" in out else list(out.values())[0][0]


def fetch(info, dest):
    q = urllib.parse.urlencode({"filename": info["filename"], "subfolder": info.get("subfolder", ""), "type": info.get("type", "output")})
    open(dest, "wb").write(http("/view?" + q, timeout=120))


def generate(style="a"):
    st = STYLES[style]
    os.makedirs(st["raw"], exist_ok=True)
    started = None
    if not server_up():
        print("starting ComfyUI")
        started = start_server()
    else:
        print("reusing running ComfyUI")
    try:
        for name, tr in st["tracks"].items():
            bar = 4 * 60.0 / tr["bpm"]
            seconds = st["source"][name]
            for seed in SEEDS:
                dest = os.path.join(st["raw"], f"{name}_s{seed}.flac")
                if os.path.exists(dest):
                    continue
                t0 = time.time()
                info = run_job(graph(tr["tags"] + NO_ENDING, tr["bpm"], tr["key"], seconds, seed, f"totalled/{name}_s{seed}"))
                fetch(info, dest)
                print(f"generated {name} seed {seed} ({seconds}s) in {time.time() - t0:.0f}s")
    finally:
        try:
            http("/free", {"unload_models": True, "free_memory": True})
        except Exception as e:
            print("free failed", e)
        if started is not None:
            started.terminate()
            try:
                started.wait(30)
            except Exception:
                started.kill()
            print("stopped the ComfyUI server this script started")


# ------------------------------------------------------------------ analysis and loop making
def beat_score(x, bpm):
    """Autocorrelation of the onset envelope at the beat lag relative to neighbouring lags (higher = steadier grid)."""
    m = x.mean(axis=1) if x.ndim == 2 else x
    f, t, Z = signal.stft(m, SR, nperseg=1024, noverlap=512)
    mag = np.log1p(np.abs(Z) * 30)
    flux = np.maximum(np.diff(mag, axis=1), 0).sum(axis=0)
    flux -= flux.mean()
    hop = 512 / SR
    ac = np.correlate(flux, flux, "full")[len(flux) - 1:]
    ac /= ac[0] + 1e-12
    lag = int(round(60.0 / bpm / hop))
    peak = ac[lag - 1:lag + 2].max()
    base = np.median(ac[lag // 2:lag * 2])
    return float(peak - base)


def vocal_risk(x):
    """Crude check: fraction of frames with a strong 150-1000 Hz harmonic comb plus formant band dominance is not reliable;
    we only report the level in the 1.5-3.5 kHz band for the manifest (no vocals are requested in the prompt)."""
    return None


def flux_of(x):
    mono = x.mean(axis=1) if x.ndim == 2 else x
    f, t, Z = signal.stft(mono, SR, nperseg=1024, noverlap=512)
    mag = np.log1p(np.abs(Z) * 30)
    fl = np.maximum(np.diff(mag, axis=1), 0).sum(axis=0)
    return fl - fl.mean(), 512 / SR


def grid_fit(fl, hop, bpm0):
    """Refine tempo (+-3 BPM) and find beat phase and downbeat index. Returns bpm, time of a downbeat (s)."""
    best = None
    for bpm in np.arange(bpm0 - 3, bpm0 + 3.01, 0.1):
        beat = 60.0 / bpm
        for ph in np.arange(0, beat, hop):
            idx = np.round((ph + np.arange(0, len(fl) * hop - beat, beat)) / hop).astype(int)
            idx = idx[idx < len(fl)]
            sc = fl[idx].mean()
            if best is None or sc > best[0]:
                best = (sc, bpm, ph)
    _, bpm, ph = best
    beat = 60.0 / bpm
    nb = int((len(fl) * hop - ph) / beat)
    idx = np.round((ph + np.arange(nb) * beat) / hop).astype(int)
    idx = np.minimum(idx, len(fl) - 1)
    per = [fl[idx[j::4]].mean() for j in range(4)]
    j = int(np.argmax(per))
    return bpm, ph + j * beat


def logspec(seg):
    mono = seg.mean(axis=1)
    s = np.abs(np.fft.rfft(mono * np.hanning(len(mono)))) ** 2
    fr = np.fft.rfftfreq(len(mono), 1 / SR)
    edges = np.geomspace(40, 16000, 25)
    return np.log10(np.array([s[(fr >= a) & (fr < b)].sum() + 1e-12 for a, b in zip(edges[:-1], edges[1:])]))


def pick_window(x, bpm0, bars):
    fl, hop = flux_of(x)
    mono = x.mean(axis=1)
    sec = [float(np.sqrt(np.mean(mono[i:i + SR] ** 2))) for i in range(0, len(mono) - SR + 1, SR)]
    thr = 0.3 * float(np.median(sec))
    loud = [i for i, v in enumerate(sec) if v > thr]
    a, b = loud[0], loud[-1] + 1
    bpm, down = grid_fit(fl, hop, bpm0)
    bar = 4 * 60.0 / bpm
    L = bars * bar
    best = None
    k0 = int(np.ceil((a + 2 * bar - down) / bar))
    k = k0
    while down + k * bar + L + XFADE <= b - 0.5:
        s = down + k * bar
        i0, i1 = int(s * SR), int((s + L) * SR)
        n = int(bar * SR)
        d = float(np.mean(np.abs(logspec(x[i0:i0 + n]) - logspec(x[i1:i1 + n]))))
        d += 0.5 * abs(np.log10(np.sqrt(np.mean(mono[i0:i0 + n] ** 2)) + 1e-9) - np.log10(np.sqrt(np.mean(mono[i1:i1 + n] ** 2)) + 1e-9))
        if best is None or d < best[0]:
            best = (d, s)
        k += 1
    if best is None:
        return None
    return dict(bpm=bpm, start=best[1], loop_len=L, dist=best[0], active=(a, b))


BANDS = ((20, 120), (120, 2000), (2000, 20000))


def metrics(loop, req_bpm):
    """Measurements on a finished loop (stereo float). Used for seed choice and the before/after table."""
    m = loop.mean(axis=1)
    f, t, Z = signal.stft(m, SR, nperseg=2048, noverlap=1536)
    P = np.abs(Z) ** 2
    tot = P.sum() + 1e-12
    bands = [float(P[(f >= a) & (f < b)].sum() / tot) for a, b in BANDS]
    # onset density: peaks of positive spectral flux (above ~170 Hz so bass swells do not count)
    mag = np.log1p(np.abs(Z[f > 170]) * 30)
    fl = np.maximum(np.diff(mag, axis=1), 0).sum(axis=0)
    hop = 512 / SR
    thr = fl.mean() + 0.8 * fl.std()
    pk, _ = signal.find_peaks(fl, height=thr, distance=max(1, int(0.05 / hop)))
    dur = len(m) / SR
    density = len(pk) / dur
    # beatless stretch: longest run of 0.5 s windows with no onset peak or very low flux
    w = int(0.5 / hop)
    nwin = len(fl) // w
    quiet = [fl[i * w:(i + 1) * w].max() < thr * 0.6 for i in range(nwin)]
    run = best = 0
    for qv in quiet:
        run = run + 1 if qv else 0
        best = max(best, run)
    rms = float(np.sqrt(np.mean(m ** 2)))
    crest = 20 * np.log10(np.max(np.abs(m)) / (rms + 1e-12))
    # short-term (100 ms) crest: average of peak/rms per window, a "punch" measure
    n = int(0.1 * SR)
    cr = [20 * np.log10((np.max(np.abs(m[i:i + n])) + 1e-9) / (np.sqrt(np.mean(m[i:i + n] ** 2)) + 1e-9)) for i in range(0, len(m) - n, n)]
    # seam: jump across the wrap relative to the typical sample-to-sample step near it
    seam = float(np.abs(loop[0] - loop[-1]).mean() / (np.abs(np.diff(loop[:2000], axis=0)).mean() + 1e-9))
    # rough vocal check: speech-like 3-6 Hz envelope modulation in 300-3000 Hz relative to all modulation
    sos = signal.butter(4, [300, 3000], "bandpass", fs=SR, output="sos")
    env = np.abs(signal.hilbert(signal.sosfilt(sos, m[::1])))
    env = signal.resample_poly(env, 1, 480)  # 100 Hz
    env = env - env.mean()
    sp = np.abs(np.fft.rfft(env * np.hanning(len(env)))) ** 2
    fr = np.fft.rfftfreq(len(env), 0.01)
    vox = float(sp[(fr >= 3) & (fr <= 6)].sum() / (sp[(fr >= 0.5) & (fr <= 20)].sum() + 1e-12))
    return dict(sub=bands[0], mid=bands[1], hi=bands[2], density=density, beatless=best * 0.5, crest=float(crest),
                crest100=float(np.mean(cr)), seam=seam, vox=vox, beat=beat_score(loop, req_bpm))


def master_eq(loop, air=2.0):
    """Zero-phase circular (FFT) EQ so the loop stays periodic: tame sub-bass (-5 dB under 90 Hz, smooth to 0 dB at 220 Hz),
    gentle +2 dB air above 3 kHz. Keeps the bass from hogging the loudness budget."""
    n = len(loop)
    fr = np.fft.rfftfreq(n, 1 / SR)
    lo = -5.0 * np.clip((220.0 - fr) / 130.0, 0, 1) ** 1.5
    hi = air * np.clip((fr - 2000.0) / 2000.0, 0, 1)
    g = 10 ** ((lo + hi) / 20.0)
    return np.fft.irfft(np.fft.rfft(loop, axis=0) * g[:, None], n, axis=0)


def loop_extras(path, loop, tr, w, cands):
    """Checks on a finished loop for the extra styles: file level numbers, tempo of the finished loop, wrap spectrum match."""
    from build_audio import measure_lufs
    x, sr = sf.read(path)
    n = len(x)
    fl, hop = flux_of(x)
    bpm, _ = grid_fit(fl, hop, tr["bpm"])
    # spectrum of the 1.5 s before the wrap vs the 1.5 s after it (circular), mean abs log10 band difference
    k = int(1.5 * SR)
    before, after = x[-k:], x[:k]
    spec_d = float(np.mean(np.abs(logspec(before) - logspec(after))))
    # reference: same measure between two ordinary neighbouring 1.5 s blocks mid-loop
    mid = n // 2
    ref_d = float(np.mean(np.abs(logspec(x[mid - k:mid]) - logspec(x[mid:mid + k]))))
    rms_b = float(np.sqrt(np.mean(before ** 2)))
    rms_a = float(np.sqrt(np.mean(after ** 2)))
    return dict(duration=n / SR, bars=tr["bars"], requested_bpm=tr["bpm"], measured_bpm=float(bpm), bpm_loop_len=float(60.0 * tr["bars"] * 4 / (n / SR)),
                lufs=measure_lufs(path), peak_db=float(20 * np.log10(np.max(np.abs(x)))), wrap_spec_dist=spec_d,
                midloop_spec_dist_ref=ref_d, wrap_rms_ratio_db=float(20 * np.log10(rms_a / (rms_b + 1e-12))),
                window_start=float(w["start"]), window_tempo=float(w["bpm"]),
                seed_scores=[[c[1], round(float(c[0]), 2), c[5]] for c in cands])


def loop_xfade_flat(x, fade_s):
    """dsp.loop_xfade with the level held flat across the fade.

    The window is chosen where the tail and the head sound most alike, so an equal-power fade adds them almost
    coherently and the first seconds of every pass swell by up to 3 dB. Here the mix is divided by the gain that the
    measured power and correlation of the two predict, block by block, so the fade is as loud as the music either
    side of it. Where the two are unrelated the correction is 1 and this is the plain equal-power fade.
    """
    f = int(fade_s * SR)
    head, tail = x[:f], x[-f:]
    th = np.linspace(0, np.pi / 2, f)
    a, b = np.sin(th), np.cos(th)
    hm = head.mean(axis=1) if x.ndim == 2 else head
    tm = tail.mean(axis=1) if x.ndim == 2 else tail
    win = int(0.4 * SR)
    kernel = np.hanning(win)
    kernel /= kernel.sum()

    def smooth(v):
        return np.convolve(np.pad(v, win // 2, mode="reflect"), kernel, mode="same")[win // 2:win // 2 + len(v)]

    ph, pt, c = smooth(hm * hm), smooth(tm * tm), smooth(hm * tm)
    mixed_power = a * a * ph + b * b * pt + 2 * a * b * c
    wanted = a * a * ph + b * b * pt
    comp = np.sqrt(np.clip(wanted / np.maximum(mixed_power, 1e-12), 0.45, 1.0))
    if x.ndim == 2:
        a, b, comp = a[:, None], b[:, None], comp[:, None]
    mixed = (head * a + tail * b) * comp
    return np.concatenate([mixed, x[f:-f]], axis=0)


def process(style="a"):
    st = STYLES[style]
    RAW_, OUT_ = st["raw"], st["out"]
    os.makedirs(OUT_, exist_ok=True)
    meta = {}
    report = {}
    from build_audio import measure_lufs, write_wav
    for name, tr in st["tracks"].items():
        cands = []
        for seed in SEEDS:
            p = os.path.join(RAW_, f"{name}_s{seed}.flac")
            if not os.path.exists(p):
                continue
            x, sr = sf.read(p)
            if sr != SR:
                x = signal.resample_poly(x, SR, sr, axis=0)
            if x.ndim == 1:
                x = np.stack([x, x], axis=1)
            w = pick_window(x, tr["bpm"], tr["bars"])
            if w is None:
                print(f"{name} seed {seed}: no usable window (active region too short)")
                continue
            i0 = int(round(w["start"] * SR))
            n = int(round(w["loop_len"] * SR)) + int(XFADE * SR)
            # Style A keeps the fade it was made with; the later styles use the level one.
            loop = (loop_xfade if style == "a" else loop_xfade_flat)(x[i0:i0 + n], XFADE)
            loop = loop - loop.mean(axis=0)
            loop = master_eq(loop, st["air"])
            mt = metrics(loop, tr["bpm"])
            mt["tempo"] = w["bpm"]
            mt["dist"] = w["dist"]
            # reject: tempo off the request, mud, beatless stretch, weak grid
            bad = []
            if abs(w["bpm"] - tr["bpm"]) > 0.03 * tr["bpm"]:
                bad.append("tempo")
            if mt["beat"] < 0.05:
                bad.append("grid")
            if mt["sub"] > 0.84:
                bad.append("mud")
            if mt["hi"] > tr.get("hi_max", 1.0):
                bad.append("crowded top")
            if mt["hi"] < tr.get("hi_min", 0.01):
                bad.append("dull")
            if mt["beatless"] > 2.0:
                bad.append("beatless")
            if mt["seam"] > 4:
                bad.append("seam")
            score = (mt["density"] / 10.0 + mt["crest100"] / 6.0 + 2 * mt["beat"] - 2.0 * max(0, mt["sub"] - 0.5)
                     + 4 * min(mt["hi"], 0.15) - 0.3 * mt["dist"] - 3 * mt["vox"] - (100 if bad else 0))
            print(f"{name} seed {seed}: tempo {w['bpm']:.1f} dens {mt['density']:.1f}/s sub/mid/hi {mt['sub']:.2f}/{mt['mid']:.2f}/{mt['hi']:.2f} "
                  f"crest100 {mt['crest100']:.1f} beat {mt['beat']:.2f} beatless {mt['beatless']:.1f}s seam {mt['seam']:.2f} vox {mt['vox']:.2f} "
                  f"reject {bad} score {score:.2f}")
            cands.append((score, seed, loop, w, mt, bad))
        if not cands:
            continue
        cands.sort(key=lambda c: -c[0])
        score, seed, loop, w, mt, bad = cands[0]
        path = os.path.join(OUT_, name + ".wav")
        loop = normalize_peak(loop, -6.0)
        for _ in range(4):
            write_wav(path, loop)
            cur = measure_lufs(path)
            if cur is None or abs(cur + 14.0) < 0.3:
                break
            loop = softlimit(loop * 10 ** ((-14.0 - cur) / 20.0), 0.7, 10 ** (-1.0 / 20))
        write_wav(path, loop)
        fin = metrics(loop, tr["bpm"])
        report[name] = dict(seed=seed, tried=[c[1] for c in cands], final=fin, bad=bad)
        if st["sets"]:
            report[name].update(loop_extras(path, loop, tr, w, cands))
        how = (f"ACE-Step 1.5 turbo (ComfyUI), requested {tr['bpm']} BPM {tr['key']}, instrumental, hard revamp prompt; best of {len(cands)} seeds by measurement (seed {seed}). "
               f"Measured tempo {w['bpm']:.1f} BPM; {tr['bars']}-bar bar-aligned window taken from {w['start']:.1f} s with the {XFADE:.0f} s tail cross-faded into the head (equal power).")
        meta[name] = dict(loop=True, family="music", how=how)
        print(f"wrote {name}.wav {len(loop) / SR:.2f}s")
    if not st["sets"]:
        json.dump(meta, open(os.path.join(HERE, "music_meta.json"), "w"), indent=1)
        json.dump(report, open(os.path.join(HERE, "music_report.json"), "w"), indent=1)
    else:
        rp = os.path.join(HERE, "music_report_sets.json")
        allr = json.load(open(rp)) if os.path.exists(rp) else {}
        allr[style] = report
        json.dump(allr, open(rp, "w"), indent=1)


def main():
    style = "a"
    if "--style" in sys.argv:
        style = sys.argv[sys.argv.index("--style") + 1].lower()
    if style not in STYLES:
        raise SystemExit("unknown style " + style)
    os.makedirs(STYLES[style]["out"], exist_ok=True)
    if "--reprocess" not in sys.argv:
        generate(style)
    process(style)


if __name__ == "__main__":
    main()
