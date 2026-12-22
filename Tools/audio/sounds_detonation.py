"""The player's earned detonation: the biggest sound of every run.

Built in layers so it reads on small speakers (crack, saturated punch harmonics,
mid-band roar) and still carries weight on a subwoofer (sub drop, rumble tail):

  crack    broadband N-wave transient + bright 30 ms noise burst + 45 ms mid crunch
  punch    112 -> 50 Hz pitch drop in 0.2 s, asymmetrically saturated (harmonics 100-400 Hz)
  sub      58 -> 27 Hz drop with a 0.85 s decay, kept below the punch
  boom     65-320 Hz noise body, 0.3 s decay
  roar     pink noise, low-pass sweeping ~5 kHz -> ~340 Hz over ~1.5 s, turbulent amplitude
  echoes   low-passed slapback copies of the blast off nearby buildings (L/R differ)
  rumble   3-4 s low noise with slow irregular swells, partly different per channel
  debris   sparse metal clanks (with bounces), glass tinkles and thuds, 0.3-3 s, panned
  bus      1.5 s street reverb, 20 Hz high-pass, glue saturation, look-ahead peak limiter

Layer levels are set as shares of the dry energy (SHARE), so the spectral balance is tunable.

Deterministic: every layer has its own RNG from dsp.rng_for("detonation", salt).
"""
import numpy as np
from scipy import signal
from scipy.ndimage import maximum_filter1d, uniform_filter1d

from dsp import SR, TAU, METAL, rng_for, lp, hp, bp, svf, cnoise, modal, phase_of
from registry import snd

NAME = "detonation"
DUR = 4.6
T0 = 0.002  # blast onset, just after the 0.5 ms build fade-in

# energy share of each layer in the dry mix (before reverb, glue and limiting; tuned by measurement)
SHARE = dict(crack=0.025, punch=0.17, sub=0.075, boom=0.05, roar=0.45, rumble=0.13, echoes=0.04, debris=0.05)
PRE_RMS_DB = -10.0  # mix level fed to the glue saturation and limiter
GLUE = 1.2  # soft-clip knee (linear units); the limiter does the rest
REVERB_WET = 0.12


# ------------------------------------------------------------------ helpers
def _r(salt):
    return rng_for(NAME, salt)


def _st(x):
    """Mono to (N, 2)."""
    return np.stack([x, x], axis=1)


def _pan(x, p):
    """Constant-power pan, p in [-1, 1]."""
    a = (p + 1) * np.pi / 4
    return np.stack([x * np.cos(a), x * np.sin(a)], axis=1)


def _rise(t, tau):
    return 1.0 - np.exp(-np.maximum(t, 0) / tau)


def _smooth_noise(n, r, fc, order=2):
    """Zero-mean, unit-std noise low-passed at fc (slow random modulation)."""
    m = r.standard_normal(n + SR)
    m = signal.sosfiltfilt(signal.butter(order, fc, fs=SR, output="sos"), m)[SR // 2: SR // 2 + n]
    return m / (np.std(m) + 1e-12)


def _corr_pair(n, r, corr, make):
    """Two signals sharing a common component so their correlation is about corr."""
    c = make(n, r)
    a, b = make(n, r), make(n, r)
    w, v = np.sqrt(corr), np.sqrt(1 - corr)
    return w * c + v * a, w * c + v * b


def _place2(buf, sig, t0, gain=1.0):
    i0 = int(round(t0 * SR))
    if i0 >= len(buf):
        return
    m = min(len(sig), len(buf) - i0)
    buf[i0:i0 + m] += gain * sig[:m]


def _limit(x, ceil=0.89, look=0.002, release=0.05):
    """Look-ahead peak limiter on a stereo (N, 2) buffer: linked gain, never exceeds ceil."""
    a = np.max(np.abs(x), axis=1)
    gr = np.maximum(0.0, 20 * np.log10(np.maximum(a, 1e-9) / ceil))
    coef = np.exp(-1.0 / (release * SR))
    out = gr.tolist()
    prev = 0.0
    for i in range(len(out)):
        v = out[i]
        prev = v if v > prev else prev * coef
        out[i] = prev
    L = int(look * SR)
    held = maximum_filter1d(np.array(out), 2 * L + 1)
    sm = uniform_filter1d(held, L + 1)
    y = x * (10 ** (-sm / 20))[:, None]
    return np.clip(y, -ceil, ceil)


# ------------------------------------------------------------------ layers
def _crack(n):
    r = _r(1)
    t = np.arange(n) / SR
    # N-wave: sharp overpressure spike then a longer, shallower suction phase
    nw = np.where(t < 0.0007, t / 0.0007, 0.0)
    nw += np.where((t >= 0.0007) & (t < 0.0012), 1 - (t - 0.0007) / 0.0005 * 1.6, 0.0)
    nw += np.where((t >= 0.0012) & (t < 0.0045), -0.6 * (1 - (t - 0.0012) / 0.0033), 0.0)
    snap = hp(r.standard_normal(n), 150, 2) * np.exp(-t / 0.0018)
    core = 0.7 * nw + 0.9 * snap / (np.max(np.abs(snap)) + 1e-9)
    # bright burst ~30 ms, slightly decorrelated per side
    bl, br = _corr_pair(n, r, 0.75, lambda k, rr: rr.standard_normal(k))
    benv = _rise(t, 0.0003) * np.where(t < 0.008, 1.0, np.exp(-(t - 0.008) / 0.012))
    bright = np.stack([bp(bl, 1800, 14000, 2), bp(br, 1800, 14000, 2)], axis=1) * benv[:, None]
    bright /= np.max(np.abs(bright)) + 1e-9
    # mid crunch: the metal body of the car letting go
    cenv = _rise(t, 0.001) * np.exp(-t / 0.045)
    crunch = bp(r.standard_normal(n), 350, 3200, 2) * cenv
    crunch /= np.max(np.abs(crunch)) + 1e-9
    return 0.55 * _st(core) + 0.42 * bright + 0.30 * _st(crunch)


def _punch(n):
    t = np.arange(n) / SR
    f = 44 + 68 * np.exp(-t / 0.08)  # 112 Hz -> ~50 Hz at 0.2 s
    env = _rise(t, 0.0012) * np.exp(-t / 0.22)
    p = np.sin(phase_of(f)) * env
    bias = 0.25 * env
    drive = 5.0
    y = np.tanh(drive * (p + bias)) - np.tanh(drive * bias)  # asymmetric: odd + even harmonics
    y = lp(y, 900, 2)
    y = hp(y, 60, 1)  # lean on the harmonics; the sub layer carries the fundamental
    return _st(y)


def _boom(n):
    """Low-mid body of the blast (80-300 Hz), the part small speakers can carry."""
    r = _r(3)
    t = np.arange(n) / SR
    a, b = _corr_pair(n, r, 0.8, lambda k, rr: rr.standard_normal(k))
    env = _rise(t, 0.003) * np.exp(-t / 0.3) * np.exp(0.3 * np.tanh(_smooth_noise(n, r, 7.0)))
    return np.stack([bp(a, 65, 320, 2), bp(b, 65, 320, 2)], axis=1) * env[:, None]


def _sub(n):
    t = np.arange(n) / SR
    f = 27 + 31 * np.exp(-t / 0.32)
    env = _rise(t, 0.012) * np.exp(-t / 0.85)
    y = np.sin(phase_of(f) + 0.4) * env
    y = np.tanh(1.4 * y) / np.tanh(1.4)
    y = hp(y, 22, 2)
    return _st(y)


def _roar(n):
    r = _r(4)
    m = int(2.9 * SR)
    t = np.arange(m) / SR
    fc = 340 + 4700 * np.exp(-t / 0.33)
    out = np.zeros((n, 2))
    turb_c = _smooth_noise(m, r, 9.0)
    swell = _smooth_noise(m, r, 2.5)
    common = cnoise(m, r, lo=100, hi=16000, slope=0.5)
    for ch in range(2):
        # mostly shared between the sides (the fireball is in front of us), partly independent
        src = 0.9 * common + 0.44 * cnoise(m, r, lo=100, hi=16000, slope=0.5)
        y = svf(src, fc, 0.75, "lp")
        y = svf(y, fc * 1.15, 0.7, "lp")
        # turbulence: fast flutter (partly shared between sides) and slower billows
        turb = 0.65 * turb_c + 0.75 * _smooth_noise(m, r, 14.0)
        am = np.exp(0.5 * np.tanh(0.7 * turb) + 0.25 * np.tanh(swell))
        env = _rise(t, 0.006) * (np.exp(-t / 0.75) + 0.55 * np.exp(-((t - 0.16) / 0.12) ** 2))
        env *= np.clip((2.9 - t) / 0.6, 0, 1)
        out[:m, ch] = y * am * env
    # flame crackle pops inside the fireball
    for _ in range(70):
        tt = r.exponential(0.45) + 0.03
        if tt > 2.4:
            continue
        k = int(r.uniform(0.001, 0.006) * SR)
        kk = np.arange(k) / SR
        pop = bp(r.standard_normal(k), 900, 6000) * np.exp(-kk / 0.0015)
        _place2(out[:, 0] if r.random() < 0.5 else out[:, 1], pop, tt,
                r.lognormal(-1.6, 0.5) * np.exp(-tt / 0.8) * np.max(np.abs(out[:m, 0])))
    return out


def _echoes(n, dry):
    """Slapback reflections of the first 350 ms of the blast, darker each bounce, L/R differ."""
    m = int(0.35 * SR)
    src = dry[:m].mean(axis=1) * np.linspace(1, 0, m) ** 0.5
    out = np.zeros((n, 2))
    taps = {0: [(0.115, 0.42, 1500), (0.29, 0.30, 900), (0.53, 0.22, 600), (0.86, 0.15, 420), (1.30, 0.08, 300)],
            1: [(0.150, 0.40, 1400), (0.24, 0.28, 1000), (0.62, 0.20, 560), (0.97, 0.13, 380), (1.45, 0.07, 280)]}
    for ch, lst in taps.items():
        for d, g, fc in lst:
            e = lp(src, fc, 2)
            e = hp(e, 30, 1)
            _place2(out[:, ch], e, d, g)
    return out


def _rumble(n):
    r = _r(5)
    t = np.arange(n) / SR
    out = np.zeros((n, 2))
    macro = _rise(t - 0.05, 0.18) * np.exp(-np.maximum(t - 0.35, 0) / 1.4)
    sw_c = _smooth_noise(n, r, 1.3)
    y_c = cnoise(n, r, lo=28, hi=280, slope=0.4, steep=3)
    for ch in range(2):
        y = 0.6 * y_c + 0.8 * cnoise(n, r, lo=28, hi=280, slope=0.4, steep=3)
        # a second, darker strand whose cut-off drifts down as the blast rolls away
        y2 = svf(cnoise(n, r, lo=20, hi=900, slope=0.8), 420 * np.exp(-t / 1.4) + 90, 0.7, "lp")
        y2 /= np.std(y2) + 1e-9
        sw = 0.7 * sw_c + 0.7 * _smooth_noise(n, r, 1.6)
        swells = np.exp(0.45 * np.tanh(0.8 * sw))
        out[:, ch] = (0.8 * y + 0.4 * y2) * swells * macro
    return out


def _clank_hit(f, tau, r):
    """One short metal hit: a dense inharmonic partial cluster plus a noise scrape, mostly decayed in 100 ms."""
    m = int(tau * 6 * SR)
    k = np.arange(m) / SR
    y = np.zeros(m)
    ratios = [1.0, 2.76, 5.4] + list(r.uniform(1.3, 7.0, 4))
    for i, q in enumerate(ratios):
        if f * q > SR * 0.42:
            continue
        y += r.uniform(0.3, 1.0) / (1 + 0.3 * i) * np.sin(TAU * f * q * k + r.uniform(0, TAU)) * np.exp(-k / (tau * r.uniform(0.4, 1.0)))
    nz = bp(r.standard_normal(m), f * 0.8, min(f * 6, 16000), 1) * np.exp(-k / 0.004)
    y = y / (np.max(np.abs(y)) + 1e-9) + 0.9 * nz / (np.max(np.abs(nz)) + 1e-9)
    return y * np.minimum(k / 0.0004, 1)


def _clank(r):
    """A piece of panel landing: one to three hits, each bounce sooner and quieter."""
    f = r.uniform(300, 2400)
    tau = r.uniform(0.012, 0.04)
    hits = r.integers(1, 4)
    gap = r.uniform(0.08, 0.16)
    y = np.zeros(int((tau * 6 + gap * 2.2) * SR))
    t_hit, g = 0.0, 1.0
    for _ in range(hits):
        _place2(y, _clank_hit(f * r.uniform(0.97, 1.03), tau, r), t_hit, g)
        t_hit += gap
        gap *= r.uniform(0.5, 0.75)
        g *= r.uniform(0.35, 0.6)
    return y


def _tinkle(r):
    y = np.zeros(int(0.12 * SR))
    for _ in range(r.integers(2, 6)):
        f = r.uniform(2600, 8000)
        tau = r.uniform(0.005, 0.028)
        g = modal(f, tau * 5, tau, [(1, 1, 1), (1.59, 0.6, 0.7), (2.14, 0.4, 0.5)], False, r)
        _place2(y, g, r.uniform(0, 0.05), r.lognormal(-0.4, 0.5))
    return y


def _thud(r):
    tau = r.uniform(0.025, 0.06)
    k = np.arange(int(tau * 6 * SR)) / SR
    f = r.uniform(85, 210)
    y = np.sin(TAU * f * k * (1 + 0.35 * np.exp(-k / 0.012))) * np.exp(-k / tau)
    y += 0.7 * lp(r.standard_normal(len(k)), 1800, 1) * np.exp(-k / (tau * 0.4))
    return y


def _debris(n):
    r = _r(6)
    out = np.zeros((n, 2))
    tt = 0.3
    while True:
        rate = 26 * np.exp(-(tt - 0.3) / 0.75) + 3.5
        tt += r.exponential(1.0 / rate)
        if tt > 3.0:
            break
        u = r.random()
        if u < 0.4:
            y, lvl = _clank(r), 1.0
        elif u < 0.8:
            y, lvl = _tinkle(r), 0.7
        else:
            y, lvl = _thud(r), 0.5
        y = y / (np.max(np.abs(y)) + 1e-9)
        g = lvl * r.lognormal(-0.3, 0.45) * np.exp(-(tt - 0.3) / 1.6)
        s = _pan(y, r.uniform(-0.9, 0.9))
        _place2(out[:, 0], s[:, 0], tt, g)
        _place2(out[:, 1], s[:, 1], tt, g)
    return out


def _reverb(x, rt=1.5, predelay=0.018, damp=4200, wet=REVERB_WET):
    r = _r(7)
    n_ir = int(rt * 1.1 * SR)
    t = np.arange(n_ir) / SR
    out = np.zeros_like(x)
    for ch in range(2):
        ir = r.standard_normal(n_ir) * np.exp(-6.9 * t / rt)
        ir = lp(ir, damp, 1)
        ir = hp(ir, 60, 1)  # keep the low end dry and tight
        ir[: int(predelay * SR)] = 0
        ir /= np.sqrt(np.sum(ir ** 2)) + 1e-9
        out[:, ch] = signal.fftconvolve(x[:, ch], ir)[: len(x)]
    return x + wet * 2.2 * out


# ------------------------------------------------------------------ assembly
def _rms(x):
    return np.sqrt(np.mean(x ** 2)) + 1e-12


def build_layers():
    """Return dict of layer name -> (N, 2) arrays aligned to the blast at T0, scaled to SHARE of the dry energy."""
    n = int(DUR * SR)
    i0 = int(T0 * SR)
    m = n - i0

    def at(y):
        z = np.zeros((n, 2))
        z[i0:] = y[:m]
        return z

    L = {
        "crack": at(_crack(m)),
        "punch": at(_punch(m)),
        "sub": at(_sub(m)),
        "boom": at(_boom(m)),
        "roar": at(_roar(m)),
        "rumble": at(_rumble(m)),
        "debris": at(_debris(m)),
    }
    L["echoes"] = _echoes(n, L["crack"] / _rms(L["crack"]) * 0.2 + L["punch"] / _rms(L["punch"]) + L["roar"] / _rms(L["roar"]))
    return {k: v * np.sqrt(SHARE[k]) / _rms(v) for k, v in L.items()}


def mix(L):
    x = sum(L.values())
    x = _reverb(x)
    x = hp(x, 20, 2)  # strip infrasonic leftovers of the asymmetric punch saturation
    x = x * 10 ** (PRE_RMS_DB / 20) / _rms(x)
    x = GLUE * np.tanh(x / GLUE)  # glue saturation: rounds the biggest peaks, adds harmonics to the punch
    x = _limit(x, ceil=0.89)
    return x


@snd(NAME, "Player detonation, stereo 4.6 s: N-wave crack + 30 ms bright burst, 112-50 Hz saturated punch, "
     "58-27 Hz sub, 65-320 Hz noise body, pink-noise fireball roar with low-pass sweeping 5 kHz to 340 Hz and turbulent AM, "
     "building slapback echoes, swelling L/R rumble to 4 s, 32 panned metal, glass and thud debris hits (0.3-3 s), "
     "street reverb, look-ahead limiter.", family="explosion", fade_in=0.0005, fade_out=0.6)
def detonation():
    return mix(build_layers())
