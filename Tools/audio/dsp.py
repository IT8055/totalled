"""Small DSP toolkit shared by all TOTALLED sound generators (numpy/scipy only).

Everything is deterministic: each sound gets its own RNG seeded from its file name.
Conventions: SR = 48 kHz, mono sounds are 1-D float arrays, stereo are (N, 2).
"""
import zlib
import numpy as np
from scipy import signal

SR = 48000
TAU = 2.0 * np.pi
_NOTE = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}


def rng_for(name, salt=0):
    return np.random.default_rng(zlib.crc32(name.encode("ascii")) + salt)


def mf(m):
    """MIDI note number to Hz."""
    return 440.0 * 2.0 ** ((m - 69) / 12.0)


def nf(name):
    """'C6', 'F#4', 'Bb3' to Hz."""
    letter, rest = name[0], name[1:]
    semi = _NOTE[letter]
    while rest and rest[0] in "#b":
        semi += 1 if rest[0] == "#" else -1
        rest = rest[1:]
    return mf(12 * (int(rest) + 1) + semi)


def taxis(dur):
    return np.arange(int(round(dur * SR))) / SR


def zeros(dur):
    return np.zeros(int(round(dur * SR)))


# ------------------------------------------------------------------ mixing
def place(buf, sig, t0, gain=1.0):
    """Add sig into buf at time t0 seconds (clipped to the buffer)."""
    i0 = int(round(t0 * SR))
    if i0 >= len(buf):
        return buf
    j0 = max(0, -i0)
    n = min(len(sig) - j0, len(buf) - (i0 + j0))
    if n > 0:
        buf[i0 + j0:i0 + j0 + n] += gain * sig[j0:j0 + n]
    return buf


def cplace(buf, sig, t0, gain=1.0):
    """Like place but wraps around the end (for seamless loops)."""
    n = len(buf)
    i0 = int(round(t0 * SR)) % n
    m = len(sig)
    if m >= n:
        sig = sig[:n]
        m = n
    first = min(m, n - i0)
    buf[i0:i0 + first] += gain * sig[:first]
    if first < m:
        buf[:m - first] += gain * sig[first:]
    return buf


def normalize_peak(x, db=-1.0):
    p = np.max(np.abs(x))
    if p < 1e-12:
        return x
    return x * (10 ** (db / 20.0) / p)


def fade(x, fin=0.002, fout=0.01):
    x = x.copy()
    n = len(x)
    a = min(int(fin * SR), n // 2)
    b = min(int(fout * SR), n // 2)
    if a > 0:
        w = np.sin(np.linspace(0, np.pi / 2, a)) ** 2
        x[:a] *= w if x.ndim == 1 else w[:, None]
    if b > 0:
        w = np.cos(np.linspace(0, np.pi / 2, b)) ** 2
        x[-b:] *= w if x.ndim == 1 else w[:, None]
    return x


def softclip(x, drive=1.0):
    return np.tanh(drive * x) / np.tanh(drive)


def softlimit(x, thresh=0.7, ceil=0.89):
    """Memoryless soft limiter: linear below thresh, tanh knee up to ceil."""
    a = np.abs(x)
    over = a > thresh
    y = x.copy()
    y[over] = np.sign(x[over]) * (thresh + (ceil - thresh) * np.tanh((a[over] - thresh) / (ceil - thresh)))
    return y


# ------------------------------------------------------------------ envelopes
def env_exp(n, attack=0.002, tau=0.1):
    t = np.arange(n) / SR
    return np.minimum(t / max(attack, 1e-5), 1.0) * np.exp(-t / tau)


def env_gate(n, attack=0.01, release=0.05):
    """Flat-top envelope with linear attack and release."""
    t = np.arange(n) / SR
    d = n / SR
    return np.clip(t / max(attack, 1e-5), 0, 1) * np.clip((d - t) / max(release, 1e-5), 0, 1)


# ------------------------------------------------------------------ filters
def _sos(kind, fc, order, fs=SR):
    return signal.butter(order, fc, btype=kind, fs=fs, output="sos")


def lp(x, fc, order=2):
    return signal.sosfilt(_sos("low", min(fc, SR * 0.45), order), x, axis=0)


def hp(x, fc, order=2):
    return signal.sosfilt(_sos("high", fc, order), x, axis=0)


def bp(x, lo, hi, order=2):
    return signal.sosfilt(_sos("band", [lo, min(hi, SR * 0.45)], order), x, axis=0)


def svf(x, fc, q=1.0, mode="bp"):
    """Time-varying TPT state variable filter. fc may be scalar or per-sample array."""
    x = np.asarray(x, float)
    n = len(x)
    fc = np.broadcast_to(np.asarray(fc, float), (n,))
    q = np.broadcast_to(np.asarray(q, float), (n,))
    g = np.tan(np.pi * np.clip(fc, 20, SR * 0.45) / SR)
    k = 1.0 / q
    a1 = 1.0 / (1.0 + g * (g + k))
    a2 = g * a1
    a3 = g * a2
    xl, a1l, a2l, a3l, kl = x.tolist(), a1.tolist(), a2.tolist(), a3.tolist(), k.tolist()
    ic1 = ic2 = 0.0
    out = [0.0] * n
    for i in range(n):
        v3 = xl[i] - ic2
        v1 = a1l[i] * ic1 + a2l[i] * v3
        v2 = ic2 + a2l[i] * ic1 + a3l[i] * v3
        ic1 = 2 * v1 - ic1
        ic2 = 2 * v2 - ic2
        if mode == "bp":
            out[i] = v1 * kl[i]  # unity gain at centre
        elif mode == "lp":
            out[i] = v2
        else:
            out[i] = xl[i] - kl[i] * v1 - v2
    return np.array(out)


def formant(x, freqs, qs, gains=None):
    """Parallel resonant formant bank."""
    y = np.zeros_like(x)
    for i, (f, q) in enumerate(zip(freqs, qs)):
        b, a = signal.iirpeak(f, q, fs=SR)
        y += (gains[i] if gains else 1.0) * signal.lfilter(b, a, x)
    return y


# ------------------------------------------------------------------ noise
def white(n, rng):
    return rng.standard_normal(n)


def cnoise(n, rng, lo=20.0, hi=20000.0, slope=0.0, steep=4):
    """Circularly-periodic noise (period exactly n samples) shaped in the frequency domain.
    slope: spectral tilt, magnitude ~ (f/1k)^-slope. Returned at RMS 1."""
    f = np.fft.rfftfreq(n, 1.0 / SR)
    mag = np.zeros_like(f)
    pos = f > 0
    ff = f[pos]
    mag[pos] = (ff / 1000.0) ** (-slope)
    mag[pos] *= 1.0 / np.sqrt(1.0 + (lo / ff) ** (2 * steep))
    mag[pos] *= 1.0 / np.sqrt(1.0 + (ff / hi) ** (2 * steep))
    ph = rng.uniform(0, TAU, len(f))
    spec = mag * np.exp(1j * ph)
    spec[0] = 0
    y = np.fft.irfft(spec, n)
    return y / (np.sqrt(np.mean(y ** 2)) + 1e-12)


def cfilter(x, lo=0.0, hi=1e9, steep=4):
    """Zero-phase circular band filter via FFT (keeps loops seamless)."""
    n = len(x)
    f = np.fft.rfftfreq(n, 1.0 / SR)
    h = np.ones_like(f)
    if lo > 0:
        h *= 1.0 / np.sqrt(1.0 + (lo / np.maximum(f, 1e-6)) ** (2 * steep))
    if hi < SR / 2:
        h *= 1.0 / np.sqrt(1.0 + (f / hi) ** (2 * steep))
    return np.fft.irfft(np.fft.rfft(x) * h, n)


# ------------------------------------------------------------------ tone generators
def sine(f, dur, phase=0.0):
    return np.sin(TAU * f * taxis(dur) + phase)


def harm(phase, nh=20, rolloff=1.0, fmax_ratio=None, f0=None, odd=False):
    """Band-limited additive harmonic stack driven by a phase array (radians).
    f0 (Hz, scalar or array) is used to keep harmonics under 0.45 SR."""
    y = np.zeros_like(phase)
    for h in range(1, nh + 1):
        if odd and h % 2 == 0:
            continue
        a = h ** (-rolloff)
        if f0 is not None:
            a = a * (np.asarray(f0) * h < SR * 0.42)
        y += a * np.sin(h * phase)
    return y


def phase_of(freq):
    return TAU * np.cumsum(freq) / SR


# modal partial tables: (ratio, amplitude, decay scale)
BELL = [(0.5, 0.25, 1.4), (1.0, 1.0, 1.0), (2.0, 0.55, 0.7), (2.4, 0.35, 0.5),
        (3.0, 0.30, 0.45), (4.2, 0.22, 0.3), (5.95, 0.15, 0.2), (8.1, 0.08, 0.12)]
COIN = [(1.0, 1.0, 1.0), (2.32, 0.65, 0.6), (4.25, 0.5, 0.38), (6.63, 0.35, 0.24), (9.38, 0.2, 0.15)]
METAL = [(1.0, 1.0, 1.0), (2.76, 0.7, 0.7), (5.4, 0.5, 0.5), (8.93, 0.3, 0.3)]


def modal(f, dur, tau, table=BELL, strike=True, rng=None):
    """Bank of decaying inharmonic partials with a tiny noise strike."""
    t = taxis(dur)
    y = np.zeros_like(t)
    for r, a, d in table:
        if f * r > SR * 0.45:
            continue
        ph = 0.0 if rng is None else rng.uniform(0, TAU)
        y += a * np.sin(TAU * f * r * t + ph) * np.exp(-t / (tau * d))
    y *= np.minimum(t / 0.0008, 1.0) * np.clip((dur - t) / 0.01, 0, 1)
    if strike:
        r2 = rng if rng is not None else np.random.default_rng(1)
        n = len(t)
        click = hp(r2.standard_normal(n), 3500) * np.exp(-t / 0.0015)
        y += 0.25 * click
    return y


def brass(f, dur, attack=0.03, release=0.08, bright=3500.0, detune=0.004):
    """Saw-ish brass: two detuned band-limited saws through a swelling low-pass."""
    n = int(round(dur * SR))
    t = np.arange(n) / SR
    y = harm(TAU * f * (1 + detune) * t, 24, 1.0, f0=f) + harm(TAU * f * (1 - detune) * t + 1.3, 24, 1.0, f0=f)
    swell = 700 + (bright - 700) * np.clip(t / (attack * 2.5), 0, 1) ** 0.7
    y = svf(y, swell, 0.9, "lp")
    return y * env_gate(n, attack, release)


def chord_brass(notes, dur, **kw):
    y = zeros(dur)
    for nme in notes:
        y += brass(nf(nme) if isinstance(nme, str) else nme, dur, **kw)
    return y / np.sqrt(len(notes))


def shimmer(dur, rng, lo=5500, gain=1.0, tau=0.5, attack=0.0):
    n = int(round(dur * SR))
    t = np.arange(n) / SR
    env = np.exp(-t / tau)
    if attack > 0:
        env = env * np.minimum(t / attack, 1)
    return hp(rng.standard_normal(n), lo, 3) * env * gain


def pad(notes, dur, attack=0.2, release=0.4):
    """Soft detuned-sine pad."""
    n = int(round(dur * SR))
    t = np.arange(n) / SR
    y = np.zeros(n)
    for nme in notes:
        f = nf(nme)
        for dt in (-0.003, 0.0, 0.003):
            y += np.sin(TAU * f * (1 + dt) * t) + 0.3 * np.sin(TAU * 2 * f * (1 + dt) * t)
    return y * env_gate(n, attack, release) / (len(notes) * 3)


# ------------------------------------------------------------------ reverb
def reverb(x, rng, rt=1.2, wet=0.25, predelay=0.012, damp=7000):
    """Cheap decorrelated stereo reverb (noise IR convolution). Returns (N + tail, 2)."""
    tail = rt * 1.1
    n_ir = int(tail * SR)
    t = np.arange(n_ir) / SR
    out = []
    for _ in range(2):
        ir = rng.standard_normal(n_ir) * np.exp(-6.9 * t / rt)
        ir = lp(ir, damp, 1)
        ir[: int(predelay * SR)] = 0
        ir /= np.sqrt(np.sum(ir ** 2)) + 1e-9
        out.append(signal.fftconvolve(x, ir))
    wetsig = np.stack(out, axis=1)
    dry = np.zeros_like(wetsig)
    dry[: len(x), 0] = x
    dry[: len(x), 1] = x
    return dry * (1 - wet * 0.5) + wetsig * wet * 2.2


def loop_xfade(x, fade_s):
    """Make an audio array loop by cross-fading its tail into its head (equal power).
    Result is shorter by fade_s; its end flows into its start."""
    f = int(fade_s * SR)
    head, tail = x[:f], x[-f:]
    w = np.linspace(0, np.pi / 2, f)
    if x.ndim == 2:
        w = w[:, None]
    mixed = head * np.sin(w) + tail * np.cos(w)
    return np.concatenate([mixed, x[f:-f]], axis=0)
