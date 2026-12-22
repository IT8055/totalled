"""Set C, RETRO: 8-bit console style, charming not shrill.

Pulse waves (12.5 / 25 / 50 percent duty) and triangle bass are synthesised ADDITIVELY with a hard cap on harmonics
(nothing above ~7.5 kHz is ever generated, so there is no aliasing), amplitudes are stepped to 4-bit levels, the
noise channel is a 15-bit LFSR (long and short mode) sample-and-held at a clock rate, and the build low-passes
everything at 7.5 kHz. Fast arpeggios, pitch slides in 60 Hz steps, short jingles. Own registry (SOUNDS_C).
"""
import numpy as np
from dsp import *
from sets_common import make_registry, R, fit_len, stereoize

SOUNDS_C, snd = make_registry("c")
L = "c"
FMAX = 7500.0
PENT = ["C5", "D5", "E5", "G5", "A5", "C6", "D6", "E6", "G6", "A6", "C7"]


# ------------------------------------------------------------------ band-limited chip oscillators
def _w(f, k):
    """Smooth gate: 1 while harmonic k*f is under FMAX-600, fading to 0 at FMAX."""
    return np.clip((FMAX - k * np.asarray(f, float)) / 600.0, 0.0, 1.0)


def pulse_ph(ph, f, duty):
    """Band-limited pulse of the given duty from a phase array (radians) and the matching frequency (scalar or array)."""
    fmin = float(np.min(f))
    kmax = int(min(80, FMAX / max(fmin, 20.0)))
    y = np.zeros_like(ph)
    for k in range(1, kmax + 1):
        w = _w(f, k)
        if np.max(w) <= 0:
            break
        y += (2.0 / (k * np.pi)) * np.sin(k * np.pi * duty) * np.cos(k * (ph - np.pi * duty)) * w
    return y


def tri_ph(ph, f):
    """Band-limited triangle (odd harmonics, 1/k^2)."""
    fmin = float(np.min(f))
    kmax = int(min(61, FMAX / max(fmin, 20.0)))
    y = np.zeros_like(ph)
    for k in range(1, kmax + 1, 2):
        w = _w(f, k)
        if np.max(w) <= 0:
            break
        y += (8.0 / np.pi ** 2) * ((-1) ** ((k - 1) // 2)) / (k * k) * np.sin(k * ph) * w
    return y


def qenv(e, levels=15):
    """4-bit style stepped volume."""
    return np.round(np.clip(e, 0, 1) * levels) / levels


def note(f, dur, duty=0.5, tau=None, wave="p", att=0.002, rel=0.005, vib=(0.0, 6.0), q=True):
    """One chip voice. f: Hz scalar or per-sample array. tau: exponential decay (None = flat). vib=(depth, rate Hz)."""
    n = int(round(dur * SR))
    t = np.arange(n) / SR
    fa = np.broadcast_to(np.asarray(f, float), (n,)).copy()
    if vib[0]:
        fa = fa * (1 + vib[0] * np.sin(TAU * vib[1] * t) * np.minimum(t / 0.08, 1))
    ph = phase_of(fa)
    y = pulse_ph(ph, fa, duty) if wave == "p" else tri_ph(ph, fa)
    env = np.ones(n) if tau is None else np.exp(-t / tau)
    env = env * np.minimum(t / att, 1) * np.clip((dur - t) / rel, 0, 1)
    return y * (qenv(env) if q else env)


def arp(notes, rate, dur, duty=0.25, tau=None, **kw):
    """Fast arpeggio: cycles through the notes `rate` times per second on one voice."""
    n = int(round(dur * SR))
    t = np.arange(n) / SR
    fr = np.array([nf(x) if isinstance(x, str) else x for x in notes])
    f = fr[(np.floor(t * rate).astype(int)) % len(fr)]
    return note(f, dur, duty, tau, **kw)


def slide(f0, f1, dur, duty=0.25, tau=None, steps=60.0, curve=1.0, **kw):
    """Pitch slide in console-style steps (frequency updated 60 times a second)."""
    n = int(round(dur * SR))
    t = np.arange(n) / SR
    tq = np.floor(t * steps) / steps
    f = f0 * (f1 / f0) ** (np.clip(tq / dur, 0, 1) ** curve)
    return note(f, dur, duty, tau, **kw)


def _lfsr(steps, short, rng):
    state = int(rng.integers(1, 1 << 15))
    tap = 6 if short else 1
    out = np.empty(steps)
    for i in range(steps):
        out[i] = 1.0 if state & 1 else -1.0
        fb = (state ^ (state >> tap)) & 1
        state = (state >> 1) | (fb << 14)
    return out


def noise(dur, clock, rng, short=False, tau=None, att=0.0005, rel=0.004):
    """NES-style noise channel: LFSR sample-and-held at `clock` Hz (scalar or per-sample array)."""
    n = int(round(dur * SR))
    t = np.arange(n) / SR
    c = np.broadcast_to(np.asarray(clock, float), (n,))
    idx = np.floor(np.cumsum(c) / SR).astype(int)
    y = _lfsr(int(idx[-1]) + 2, short, rng)[idx]
    env = np.ones(n) if tau is None else np.exp(-t / tau)
    env = env * np.minimum(t / att, 1) * np.clip((dur - t) / rel, 0, 1)
    return y * qenv(env)


def tri_drop(dur, f0, f1, tau, rate=0.02):
    """Triangle-channel kick / thunk with a falling pitch."""
    n = int(round(dur * SR))
    t = np.arange(n) / SR
    f = f1 + (f0 - f1) * np.exp(-t / rate)
    return tri_ph(phase_of(f), f) * qenv(np.exp(-t / tau)) * np.clip((dur - t) / 0.004, 0, 1)


def thunk(rng, dur=0.12, f0=190.0, f1=70.0, tau=0.04, hiss=0.35):
    return tri_drop(dur, f0, f1, tau) + hiss * noise(dur, 6000, rng, tau=0.012)


# ------------------------------------------------------------------ tally
@snd("tally_tick", "Tiny E5 25% pulse blip (7 ms decay, 3-bit steps) with a 4 ms noise-channel tick; 35 ms.", family="tally")
def tally_tick():
    r = R("tally_tick", L)
    y = zeros(0.035)
    place(y, note(nf("E5"), 0.032, 0.25, 0.007, q=True), 0.0, 1.0)
    place(y, noise(0.004, 9000, r, tau=0.0015), 0.0, 0.35)
    return y


@snd("tally_coin", "Classic two-note coin blip: 50% pulse B5 for 50 ms then E6 with a decay.", family="tally")
def tally_coin():
    y = zeros(0.25)
    place(y, note(nf("B5"), 0.055, 0.5, None), 0.0)
    place(y, note(nf("E6"), 0.19, 0.5, 0.08), 0.05)
    return y


@snd("tally_item", "Noise thunk plus triangle drop, then a fast 25% pulse arpeggio C5 E5 G5 C6 and a decaying C6 tail.", family="tally")
def tally_item():
    r = R("tally_item", L)
    y = zeros(0.5)
    place(y, thunk(r, 0.1), 0.0, 0.9)
    for i, nm in enumerate(("C5", "E5", "G5", "C6")):
        place(y, note(nf(nm), 0.03, 0.25, None), 0.04 + 0.03 * i, 0.7)
    place(y, note(nf("C6"), 0.34, 0.5, 0.1), 0.16, 0.7)
    place(y, note(nf("G5"), 0.3, 0.125, 0.09), 0.16, 0.5)
    return y


@snd("tally_item_big", "Noise thunk, five-note rising arpeggio C5 E5 G5 C6 E6 (20 ms each), then a 60 Hz arpeggiated C chord hold with a C3 triangle bass.", family="tally")
def tally_item_big():
    r = R("tally_item_big", L)
    y = zeros(0.9)
    place(y, thunk(r, 0.14, 210, 60, 0.06), 0.0, 1.0)
    for i, nm in enumerate(("C5", "E5", "G5", "C6", "E6")):
        place(y, note(nf(nm), 0.035, 0.25, None), 0.05 + 0.03 * i)
    place(y, arp(["C5", "E5", "G5", "C6"], 60, 0.7, 0.25, 0.28), 0.2, 0.6)
    place(y, note(nf("C3"), 0.65, wave="t", tau=0.4), 0.2, 0.7)
    place(y, noise(0.15, 8000, r, tau=0.05), 0.2, 0.18)
    return y


# ------------------------------------------------------------------ bonus
@snd("bonus_small", "Three pulse notes C5 E5 G5 (12.5% duty for the two short ones, 25% for the last), each with a stepped decay.", family="bonus")
def bonus_small():
    y = zeros(0.4)
    for i, nm in enumerate(("C5", "E5", "G5")):
        place(y, note(nf(nm), 0.075 if i < 2 else 0.23, 0.125 if i < 2 else 0.25, 0.04 if i < 2 else 0.09), 0.085 * i)
    return y


@snd("bonus_big", "Six-note 25% pulse fanfare C5 E5 G5 C6 E6 G6, then a 50 Hz arpeggiated C chord with 12.5% pulse octave, C3 triangle bass and a noise crash; stereo by 11 ms delay.", family="bonus", fade_out=0.05)
def bonus_big():
    r = R("bonus_big", L)
    y = zeros(1.2)
    for i, nm in enumerate(("C5", "E5", "G5", "C6", "E6", "G6")):
        place(y, note(nf(nm), 0.09 if i < 5 else 0.3, 0.25, None if i < 5 else 0.12), 0.1 * i, 0.7)
    place(y, arp(["C4", "E4", "G4", "C5"], 50, 0.6, 0.25, 0.3), 0.6, 0.6)
    place(y, arp(["C5", "E5", "G5", "C6"], 50, 0.6, 0.125, 0.25), 0.62, 0.3)
    place(y, note(nf("C3"), 0.55, wave="t", tau=0.3), 0.6, 0.8)
    place(y, noise(0.3, 10000, r, tau=0.1), 0.6, 0.2)
    return stereoize(fit_len(y, 1.2))


@snd("multiplier_up", "25% pulse slide 330 to 1568 Hz in 0.38 s (60 Hz pitch steps), landing on a C6 / C5 two-voice blip.", family="bonus")
def multiplier_up():
    y = zeros(0.6)
    place(y, slide(330, 1568, 0.38, 0.25, None, curve=1.3), 0.0, 0.7)
    place(y, note(nf("C6"), 0.22, 0.5, 0.08), 0.38, 0.9)
    place(y, note(nf("C5"), 0.22, 0.125, 0.1), 0.38, 0.5)
    return y


# ------------------------------------------------------------------ reel
@snd("reel_spin_loop", "Periodic 1 s loop: 120 Hz 12.5% pulse motor gated 16 times a second, 55 Hz triangle, 4.8 kHz-clock noise rustle, 16 noise ticks.", loop=True, family="reel")
def reel_spin_loop():
    r = R("reel_spin_loop", L)
    n = SR
    t = np.arange(n) / SR
    motor = pulse_ph(TAU * 120 * t + np.pi * 1.125, 120.0, 0.125) * (0.7 + 0.3 * np.sin(TAU * 16 * t))
    tri = tri_ph(TAU * 60 * t, 60.0)
    rust = r.choice([-1.0, 1.0], n // 10).repeat(10) * (0.5 - 0.5 * np.cos(TAU * 16 * t))
    tick = np.zeros(n)
    for i in range(16):
        cplace(tick, noise(0.006, 9000, r, tau=0.002, rel=0.001), i / 16.0, 1.0 if i % 4 else 1.4)
    return 0.3 * motor + 0.2 * tri + 0.3 * rust + 0.8 * tick


@snd("reel_stop", "Noise thunk with a triangle drop, then a C6 25% pulse ding with a quieter G6 on top.", family="reel")
def reel_stop():
    r = R("reel_stop", L)
    y = zeros(0.3)
    place(y, thunk(r, 0.12, 170, 60, 0.05), 0.0, 1.0)
    place(y, note(nf("C6"), 0.25, 0.25, 0.08), 0.035, 0.7)
    place(y, note(nf("G6"), 0.2, 0.125, 0.05), 0.035, 0.25)
    return y


@snd("jackpot", "Rising 25% pulse run (12 notes), 3 s of 12.5% pulse coin blips with a rate ramp, G-G-G-C fanfare, 50 Hz arpeggio chord hold with vibrato, triangle bass, noise crashes; stereo by 11 ms delay.", family="stinger", fade_out=0.35)
def jackpot():
    r = R("jackpot", L)
    D = 4.0
    y = zeros(D)
    run = ["C4", "E4", "G4", "C5", "E5", "G5", "C5", "E5", "G5", "C6", "E6", "G6"]
    for i, nm in enumerate(run):
        place(y, note(nf(nm), 0.1, 0.25, 0.06), 0.07 * i, 0.55)
    t = 0.05
    while t < 3.6:
        rate = 18 + 60 * np.clip((t - 0.05) / 1.3, 0, 1) * np.clip((3.7 - t) / 1.8, 0, 1)
        t += r.exponential(1.0 / rate)
        place(y, note(nf(r.choice(PENT)), 0.07, 0.125, 0.02), t, r.uniform(0.15, 0.3))
    for tt in (0.9, 1.1, 1.3):
        place(y, arp(["G4", "B4", "D5", "G5"], 60, 0.17, 0.25, 0.1), tt, 0.7)
    place(y, arp(["C4", "E4", "G4", "C5", "E5", "G5"], 50, 2.1, 0.25, 0.9, vib=(0.004, 5.5)), 1.5, 0.65)
    place(y, arp(["C5", "G5", "E6"], 40, 1.6, 0.125, 0.6), 1.55, 0.25)
    place(y, note(nf("C3"), 1.9, wave="t", tau=1.0), 1.5, 0.8)
    place(y, noise(0.7, 11000, r, tau=0.25), 1.5, 0.25)
    for k, tt in enumerate(np.arange(1.5, 3.4, 0.22)):
        place(y, arp([["C6", "G6", "E6", "C6"][k % 4]], 30, 0.12, 0.125, 0.05), tt, 0.35 * np.exp(-(tt - 1.5) / 1.6))
    return stereoize(fit_len(y, D))


@snd("coin_cascade_loop", "Circular placement of 80 short 12.5% / 25% pulse blips (520-2100 Hz, 15-35 ms decay) over a faint periodic noise bed: 1.5 s seamless loop.", loop=True, family="coins")
def coin_cascade_loop():
    r = R("coin_cascade_loop", L)
    n = int(1.5 * SR)
    y = np.zeros(n)
    for _ in range(80):
        tau = r.uniform(0.015, 0.035)
        v = note(nf(r.choice(PENT)), tau * 5, 0.125 if r.random() < 0.5 else 0.25, tau, att=0.001)
        cplace(y, v, r.uniform(0, 1.5), r.lognormal(-0.2, 0.4))
    return y + 0.06 * cnoise(n, r, 800, 3500, 0.5)


# ------------------------------------------------------------------ medals
def _stinger(name, D, steps, chord_notes, grand, bass, crash, octave_voice=False):
    """Pulse-run pickup, then a fast-arpeggio chord hold; grandeur adds an octave voice, triangle bass and noise crash."""
    r = R(name, L)
    y = zeros(D)
    t = 0.0
    for nm, d, g in steps:
        place(y, note(nf(nm), d, 0.25, None, rel=0.006), t, 0.65 * g)
        t += d
    hold = D - t - 0.1
    place(y, arp(chord_notes, 50, hold, 0.25, hold * 0.45, vib=(0.003, 5.5) if grand > 1 else (0, 6)), t, 0.65)
    if octave_voice:
        place(y, arp([nf(x) * 2 for x in chord_notes[1:]], 40, hold, 0.125, hold * 0.35), t + 0.01, 0.28)
    place(y, note(nf(bass), hold, wave="t", tau=hold * 0.55), t, 0.8)
    if crash:
        place(y, noise(min(hold, 0.9), 10000, r, tau=0.18 * grand), t, 0.2 * crash)
    return stereoize(fit_len(y, D))


@snd("medal_bronze", "25% pulse G4 pickup then an arpeggiated C major triad (C4 E4 G4) with a C3 triangle bass; modest.", family="medal", fade_out=0.15)
def medal_bronze():
    return _stinger("medal_bronze", 1.0, [("G4", 0.14, 0.9)], ["C4", "E4", "G4"], 0.6, "C3", 0)


@snd("medal_silver", "25% pulse run C5 E5 G5 into an arpeggiated C-E-G-C chord with a C3 bass and a light noise tick.", family="medal", fade_out=0.2)
def medal_silver():
    return _stinger("medal_silver", 1.5, [("C5", 0.11, 0.9), ("E5", 0.11, 0.9), ("G5", 0.13, 1.0)],
                    ["C4", "E4", "G4", "C5"], 1.0, "C3", 0.6)


@snd("medal_gold", "Four-note run C5 E5 G5 C6, wide arpeggio chord with a 12.5% octave voice, C2 triangle bass, noise crash.", family="medal", fade_out=0.3)
def medal_gold():
    return _stinger("medal_gold", 2.0, [("C5", 0.1, 0.9), ("E5", 0.1, 0.9), ("G5", 0.1, 1.0), ("C6", 0.16, 1.0)],
                    ["C4", "G4", "C5", "E5", "G5"], 1.5, "C2", 1.0, True)


@snd("medal_platinum", "Seven-note run C4..C6, huge 6-note arpeggio chord with vibrato and a 12.5% octave voice, C2 triangle bass, long noise crash.", family="medal", fade_out=0.45)
def medal_platinum():
    steps = [("C4", 0.1, 0.8), ("E4", 0.1, 0.85), ("G4", 0.1, 0.9), ("C5", 0.1, 0.95), ("E5", 0.1, 1.0),
             ("G5", 0.1, 1.0), ("C6", 0.2, 1.0)]
    return _stinger("medal_platinum", 2.5, steps, ["C3", "G3", "C4", "E4", "G4", "C5"], 2.0, "C2", 1.6, True)


@snd("new_best", "Rising pentatonic 12.5% pulse run C5..C7 (11 notes, 45 ms apart) into a 60 Hz arpeggio C5 E5 G5 C6 ring with C4 triangle and sparkle blips.", family="stinger", fade_out=0.3)
def new_best():
    r = R("new_best", L)
    y = zeros(1.5)
    for i, nm in enumerate(PENT):
        place(y, note(nf(nm), 0.1, 0.125, 0.04), 0.045 * i, 0.55 + 0.03 * i)
    t0 = 0.045 * len(PENT)
    place(y, arp(["C5", "E5", "G5", "C6"], 60, 0.9, 0.25, 0.35), t0, 0.65)
    place(y, note(nf("C4"), 0.9, wave="t", tau=0.4), t0, 0.7)
    for tt in r.uniform(t0, 1.2, 10):
        place(y, note(nf(r.choice(["C6", "E6", "G6"])), 0.06, 0.125, 0.02), tt, 0.25)
    return stereoize(fit_len(y, 1.5))


# ------------------------------------------------------------------ fail
@snd("fail", "Descending 25% pulse 'wah' E4-Eb4-D4 (with a triangle octave below) then a Db4 that slides down with 5.5 Hz vibrato and fades.", family="stinger", fade_out=0.08)
def fail():
    D = 1.5
    n = int(D * SR)
    t = np.arange(n) / SR
    f = np.full(n, 330.0)
    amp = np.zeros(n)
    for a, b, fr in [(0.0, 0.34, 330.0), (0.38, 0.72, 311.1), (0.76, 1.08, 293.7)]:
        m = (t >= a) & (t < b)
        ph = (t[m] - a) / (b - a)
        f[m] = fr * (1 - 0.012 * ph) * (1 + 0.006 * np.sin(TAU * 6 * (t[m] - a)))
        amp[m] = np.minimum((t[m] - a) / 0.01, 1) * np.minimum((b - t[m]) / 0.02, 1) * (1 - 0.35 * ph)
    a, b = 1.12, 1.5
    m = (t >= a) & (t < b)
    ph = (t[m] - a) / (b - a)
    f[m] = 277.2 * (1 - 0.16 * ph ** 1.6) * (1 + 0.012 * np.sin(TAU * 5.5 * (t[m] - a)) * ph * 4)
    amp[m] = np.minimum((t[m] - a) / 0.01, 1) * (1 - ph ** 2.2)
    p = phase_of(f)
    y = pulse_ph(p, f, 0.25) + 0.6 * tri_ph(phase_of(f / 2), f / 2)
    return y * qenv(amp)


# ------------------------------------------------------------------ ui
@snd("ui_move", "60 ms 25% pulse blip at E5 with stepped decay.", family="ui", fade_out=0.006)
def ui_move():
    return note(nf("E5"), 0.06, 0.25, 0.02, att=0.001)


@snd("ui_select", "Two 50% pulse blips C5 then G5 (rising), 150 ms.", family="ui", fade_out=0.02, peak_db=-6.0)
def ui_select():
    y = zeros(0.15)
    place(y, note(nf("C5"), 0.06, 0.5, 0.05), 0.0)
    place(y, note(nf("G5"), 0.095, 0.5, 0.05), 0.055)
    return y


@snd("ui_back", "Two 50% pulse blips G4 then C4 (falling, lower), 150 ms.", family="ui", fade_out=0.02, peak_db=-6.0)
def ui_back():
    y = zeros(0.15)
    place(y, note(nf("G4"), 0.06, 0.5, 0.05), 0.0)
    place(y, note(nf("C4"), 0.095, 0.5, 0.05), 0.055)
    return y


@snd("countdown_beep", "200 ms G5 50% pulse beep with a flat top and a 4 ms attack.", family="countdown", fade_out=0.02, peak_db=-9.0)
def countdown_beep():
    return note(nf("G5"), 0.2, 0.5, None, att=0.004, rel=0.03)


@snd("countdown_go", "500 ms: fast arpeggio C5 E5 G5 (three 30 ms steps) settling into a decaying C6 with a 12.5% C5 under it and a C3 triangle.", family="countdown", fade_out=0.15)
def countdown_go():
    y = zeros(0.5)
    place(y, arp(["C5", "E5", "G5"], 40, 0.1, 0.25), 0.0, 0.7)
    place(y, note(nf("C6"), 0.4, 0.5, 0.22), 0.1, 0.8)
    place(y, note(nf("E5"), 0.4, 0.125, 0.2), 0.1, 0.4)
    place(y, note(nf("C3"), 0.5, wave="t", tau=0.3), 0.0, 0.6)
    return y


@snd("detonate_ready", "Three rising 25% pulse siren sweeps (700 to 1500 Hz in 60 Hz steps, 200 ms each, gated, open 65%) ending on a C6 + G6 ding.", family="alert", fade_out=0.05)
def detonate_ready():
    n = int(0.7 * SR)
    t = np.arange(n) / SR
    cyc = 0.2
    ph_in = (t % cyc) / cyc
    tq = np.floor(t * 60) / 60
    f = np.where(t < 3 * cyc, 700.0 * (1500.0 / 700.0) ** ((tq % cyc) / cyc), nf("C6"))
    gate = np.where(t < 3 * cyc, np.clip((0.65 - ph_in) / 0.04, 0, 1), 0.0)
    y = pulse_ph(phase_of(f), f, 0.25) * qenv(gate * np.minimum(ph_in / 0.02, 1))
    place(y, note(nf("C6"), 0.1, 0.5, 0.06), 3 * cyc, 0.9)
    place(y, note(nf("G6"), 0.1, 0.125, 0.04), 3 * cyc, 0.4)
    return y


@snd("pickup", "Two 50% pulse blips E5 then C6 60 ms apart plus a 12.5% G6 tick.", family="ui", fade_out=0.05)
def pickup():
    y = zeros(0.3)
    place(y, note(nf("E5"), 0.25, 0.5, 0.07), 0.0, 0.8)
    place(y, note(nf("C6"), 0.24, 0.5, 0.09), 0.06, 1.0)
    place(y, note(nf("G6"), 0.1, 0.125, 0.03), 0.09, 0.35)
    return y


# ------------------------------------------------------------------ world
@snd("engine_loop", "Exactly periodic (1 s) chip buzz: 110 Hz 12.5% pulse with periodic FM wobble and alternating firing level, 165 Hz 25% pulse, 55 Hz triangle, gated noise chuff; band-limited.", loop=True, family="vehicle")
def engine_loop():
    r = R("engine_loop", L)
    n = SR
    t = np.arange(n) / SR
    # phase offsets put the wrap point in the middle of a flat part of each pulse (no edge at the seam)
    ph = TAU * 110 * t + 0.5 * np.sin(TAU * 7 * t) + np.pi * (1 + 0.125)
    firing = 0.75 + 0.25 * np.cos(TAU * 55 * t)
    y = pulse_ph(ph, 120.0, 0.125) * firing
    y += 0.3 * pulse_ph(TAU * 165 * t + 0.8 * np.sin(TAU * 13 * t) + np.pi * 1.25, 170.0, 0.25)
    y += 0.9 * tri_ph(TAU * 55 * t, 55.0)
    chuff = r.choice([-1.0, 1.0], n // 10).repeat(10) * (0.5 - 0.5 * np.cos(TAU * 110 * t)) ** 3
    return y + 0.25 * chuff


@snd("boost", "Nitro surge: two detuned 25% pulses sliding 180 to 1100 Hz in 60 Hz steps, noise channel with a rising clock, triangle thump; 800 ms.", family="whoosh", fade_out=0.2, peak_db=-3.0)
def boost():
    r = R("boost", L)
    D = 0.8
    n = int(D * SR)
    t = np.arange(n) / SR
    env = np.minimum(t / 0.06, 1) * np.clip((D - t) / 0.25, 0, 1) ** 0.8
    a = slide(180, 1100, D, 0.25, None, curve=1.0, rel=0.002)
    b = slide(184, 1130, D, 0.125, None, curve=1.0, rel=0.002)
    nz = noise(D, 2000.0 + 7000.0 * t / D, r, rel=0.002)
    y = (0.5 * a + 0.25 * b + 0.3 * nz) * env
    th = np.concatenate([0.8 * tri_drop(0.2, 120, 50, 0.09), np.zeros(n - int(0.2 * SR))])
    return softclip(y + th, 1.0)


@snd("slowmo_in", "Falling 50% pulse slide 900 to 70 Hz in 60 Hz steps, noise channel with a falling clock (9 kHz to 600 Hz), triangle sub thump; 600 ms.", family="whoosh", fade_out=0.1)
def slowmo_in():
    r = R("slowmo_in", L)
    D = 0.6
    n = int(D * SR)
    t = np.arange(n) / SR
    env = np.minimum(t / 0.03, 1) * (1 - 0.6 * t / D)
    tone = slide(900, 70, D, 0.5, None, curve=0.8, rel=0.002)
    nz = noise(D, 9000.0 * (600.0 / 9000.0) ** (t / D), r, rel=0.002)
    sub = np.concatenate([tri_drop(0.4, 90, 45, 0.18), np.zeros(n - int(0.4 * SR))])
    return (0.4 * tone + 0.3 * nz) * env + 0.6 * sub


@snd("slowmo_out", "Rising 50% pulse slide 80 to 900 Hz in 60 Hz steps plus noise channel with a rising clock (600 Hz to 9 kHz), cubic swell then cut; 500 ms.", family="whoosh", fade_out=0.015)
def slowmo_out():
    r = R("slowmo_out", L)
    D = 0.5
    n = int(D * SR)
    t = np.arange(n) / SR
    env = (t / D) ** 3.0
    tone = slide(80, 900, D, 0.5, None, curve=1.3, rel=0.002)
    nz = noise(D, 600.0 * (9000.0 / 600.0) ** (t / D), r, rel=0.002)
    return (0.4 * tone + 0.3 * nz) * env
