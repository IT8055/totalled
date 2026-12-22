"""Set B, MELLOW: warm, round, low-fatigue. Marimba, kalimba, felt piano, wood ticks, soft pads, low whooshes.

Lower pitch than set A, slower attacks where the job allows, nothing sustained above ~4.5 kHz (the build also
low-passes every file at 4.5 kHz). Own registry (SOUNDS_B), never touches set A's SOUNDS table.
"""
import numpy as np
from dsp import *
from sets_common import make_registry, R, fit_len

SOUNDS_B, snd = make_registry("b")
L = "b"
PENT = ["C5", "D5", "E5", "G5", "A5", "C6", "D6", "E6", "G6"]


# ------------------------------------------------------------------ voices
def marimba(f, dur, tau=0.22, vel=1.0, rng=None):
    """Rosewood bar: sine + partials at 4x and 10x (the tuned-bar ratios) with fast-dying uppers, soft thump."""
    t = taxis(dur)
    y = np.sin(TAU * f * t) * np.exp(-t / tau)
    for ratio, a, d in ((4.0, 0.28, 0.25), (10.0, 0.08, 0.1)):
        if f * ratio < 4200:
            y += vel * a * np.sin(TAU * f * ratio * t) * np.exp(-t / (tau * d))
    if rng is not None:
        y += 0.22 * lp(rng.standard_normal(len(t)), 900, 2) * np.exp(-t / 0.006)
    return y * np.minimum(t / 0.003, 1) * np.clip((dur - t) / 0.012, 0, 1)


def kalimba(f, dur, tau=0.3, rng=None):
    """Thumb-piano tine: sine, soft 5.4x partial that dies quickly, tiny pluck noise, 2 ms attack."""
    t = taxis(dur)
    y = np.sin(TAU * f * t) * np.exp(-t / tau) + 0.1 * np.sin(TAU * f * 2 * t) * np.exp(-t / (tau * 0.4))
    if f * 5.4 < 4200:
        y += 0.14 * np.sin(TAU * f * 5.4 * t) * np.exp(-t / (tau * 0.12))
    if rng is not None:
        y += 0.12 * lp(rng.standard_normal(len(t)), 2200, 2) * np.exp(-t / 0.003)
    return y * np.minimum(t / 0.002, 1) * np.clip((dur - t) / 0.012, 0, 1)


def felt(f, dur, tau=0.5, vel=1.0):
    """Felt-piano-like tone: sine with four gentle partials, gently detuned double, 6 ms attack."""
    t = taxis(dur)
    y = np.zeros_like(t)
    for h, a in ((1, 1.0), (2, 0.5), (3, 0.24), (4, 0.11), (5, 0.05)):
        if f * h < 4200:
            y += a * (np.sin(TAU * f * h * t) + 0.5 * np.sin(TAU * f * 1.002 * h * t + 0.7)) * np.exp(-t / (tau / h ** 0.6))
    return y * vel * np.minimum(t / 0.006, 1) * np.clip((dur - t) / 0.02, 0, 1) / 1.5


def wood(f, dur, rng, tau=0.018, click=0.4):
    """Soft woodblock tap: sine with a quick downward bend plus a low-passed click."""
    t = taxis(dur)
    ft = f * (1 + 0.35 * np.exp(-t / 0.007))
    y = np.sin(phase_of(ft)) * np.exp(-t / tau)
    y += click * lp(rng.standard_normal(len(t)), 1800, 2) * np.exp(-t / 0.0025)
    return y * np.minimum(t / 0.0007, 1) * np.clip((dur - t) / 0.006, 0, 1)


def chord(fn, notes, dur, spread=0.012, **kw):
    y = zeros(dur)
    for i, nm in enumerate(notes):
        place(y, fn(nf(nm), dur - spread * i, **kw), spread * i)
    return y / np.sqrt(len(notes))


def thump(dur=0.12, f0=150.0, f1=62.0, tau=0.04):
    t = taxis(dur)
    f = f1 + (f0 - f1) * np.exp(-t / 0.015)
    return np.sin(phase_of(f)) * np.exp(-t / tau) * np.minimum(t / 0.002, 1)


# ------------------------------------------------------------------ tally
@snd("tally_tick", "Very soft low woodblock tick: 400-540 Hz bending sine, 7 ms decay, faint low-passed click; 35 ms.", family="tally")
def tally_tick():
    r = R("tally_tick", L)
    return wood(430, 0.035, r, tau=0.007, click=0.25)


@snd("tally_coin", "Two soft kalimba tines G5 then C6, 50 ms apart, round and short.", family="tally")
def tally_coin():
    r = R("tally_coin", L)
    y = zeros(0.25)
    place(y, kalimba(nf("G5"), 0.2, 0.07, r), 0.0, 0.8)
    place(y, kalimba(nf("C6"), 0.2, 0.09, r), 0.05, 1.0)
    return y


@snd("tally_item", "Wood tap, then a marimba C5 G5 E5 chord rolled 20 ms apart with a kalimba C6 on top.", family="tally")
def tally_item():
    r = R("tally_item", L)
    y = zeros(0.5)
    place(y, wood(300, 0.08, r, 0.03, 0.5), 0.0, 0.9)
    for i, nm in enumerate(("C5", "G5", "E5")):
        place(y, marimba(nf(nm), 0.42, 0.14, rng=r), 0.04 + 0.02 * i, 0.7)
    place(y, kalimba(nf("C6"), 0.3, 0.1, r), 0.1, 0.4)
    return y


@snd("tally_item_big", "Wood tap, rising marimba arpeggio C5 E5 G5 C6 (70 ms apart), felt-piano C5+G5 hold, soft kalimba sprinkle.", family="tally")
def tally_item_big():
    r = R("tally_item_big", L)
    y = zeros(0.9)
    place(y, wood(260, 0.1, r, 0.035, 0.5), 0.0, 1.0)
    for i, nm in enumerate(("C5", "E5", "G5", "C6")):
        place(y, marimba(nf(nm), 0.5, 0.17, rng=r), 0.05 + 0.07 * i, 0.7)
    place(y, chord(felt, ["C5", "G5"], 0.55, tau=0.3), 0.34, 0.7)
    for tt in np.sort(r.uniform(0.3, 0.7, 5)):
        place(y, kalimba(nf(r.choice(PENT[3:])), 0.25, 0.08, r), tt, 0.22)
    return y


# ------------------------------------------------------------------ bonus
@snd("bonus_small", "Three marimba notes C5 E5 G5, short, short, then a held top note.", family="bonus")
def bonus_small():
    r = R("bonus_small", L)
    y = zeros(0.4)
    for i, nm in enumerate(("C5", "E5", "G5")):
        place(y, marimba(nf(nm), 0.3 if i < 2 else 0.3, 0.1 if i < 2 else 0.16, rng=r), 0.085 * i)
    return y


@snd("bonus_big", "Marimba arpeggio C4 E4 G4 C5 E5 G5, then a felt-piano C major chord with a soft pad and a warm damped reverb.", family="bonus", fade_out=0.05)
def bonus_big():
    r = R("bonus_big", L)
    y = zeros(1.2)
    for i, nm in enumerate(("C4", "E4", "G4", "C5", "E5", "G5")):
        place(y, marimba(nf(nm), 0.5, 0.2, rng=r), 0.1 * i, 0.7)
    place(y, chord(felt, ["C4", "E4", "G4", "C5"], 0.6, tau=0.35), 0.6, 0.8)
    place(y, pad(["C4", "G4"], 0.6, 0.15, 0.3), 0.6, 0.35)
    place(y, marimba(nf("C6"), 0.5, 0.2, rng=r), 0.6, 0.35)
    return fit_len(reverb(y, r, 0.7, 0.2, damp=3000), 1.2)


@snd("multiplier_up", "Smooth sine glissando 260 to 1047 Hz in 0.38 s with a soft attack, landing on a marimba C5 with a C4 under it.", family="bonus")
def multiplier_up():
    r = R("multiplier_up", L)
    y = zeros(0.6)
    g = taxis(0.38)
    f = 260.0 * (nf("C6") / 260.0) ** (g / 0.38)
    ph = phase_of(f)
    gl = (np.sin(ph) + 0.15 * np.sin(2 * ph)) * (0.4 + 0.6 * g / 0.38) * np.minimum(g / 0.02, 1)
    place(y, gl * 0.6, 0.0)
    place(y, marimba(nf("C5"), 0.22, 0.12, rng=r), 0.38, 1.0)
    place(y, marimba(nf("C4"), 0.22, 0.15, rng=r), 0.38, 0.5)
    return y


# ------------------------------------------------------------------ reel
@snd("reel_spin_loop", "Periodic 1 s gentle loop (integer cycles per second): low band-noise whirr, 60 Hz soft motor stack, 12 soft wood thumps.", loop=True, family="reel")
def reel_spin_loop():
    r = R("reel_spin_loop", L)
    n = SR
    t = np.arange(n) / SR
    whirr = cnoise(n, r, 150, 1200, 0.3, 3) * (1 + 0.3 * np.cos(TAU * 24 * t))
    motor = sum(np.sin(TAU * 60 * h * t + h) / h ** 1.5 for h in range(1, 6)) * (1 + 0.25 * np.sin(TAU * 8 * t))
    tick = np.zeros(n)
    for i in range(12):
        tt = np.arange(900) / SR
        c = lp(r.standard_normal(900), 900, 2) * np.exp(-tt / 0.004) + 0.7 * np.sin(TAU * 380 * tt) * np.exp(-tt / 0.007)
        cplace(tick, c, i / 12.0, 1.0 if i % 3 else 1.3)
    return 0.30 * whirr + 0.10 * motor + 0.6 * tick


@snd("reel_stop", "Soft low thump (150 to 62 Hz) followed by a marimba C5 and a faint G5.", family="reel")
def reel_stop():
    r = R("reel_stop", L)
    y = zeros(0.3)
    place(y, thump(0.15, 150, 62, 0.05), 0.0, 1.0)
    place(y, marimba(nf("C5"), 0.26, 0.11, rng=r), 0.035, 0.8)
    place(y, marimba(nf("G5"), 0.2, 0.07), 0.035, 0.25)
    return y


@snd("jackpot", "Marimba run C4..G6 (12 notes), 3 s soft kalimba cascade, felt-piano G-G-G-C fanfare, held C chord with pad and C2 root, marimba rolls, damped reverb.", family="stinger", fade_out=0.35)
def jackpot():
    r = R("jackpot", L)
    D = 4.0
    y = zeros(D)
    run = ["C4", "E4", "G4", "C5", "E5", "G5", "C5", "E5", "G5", "C6", "E6", "G6"]
    for i, nm in enumerate(run):
        place(y, marimba(nf(nm), 0.5, 0.22, rng=r), 0.07 * i, 0.5)
    t = 0.05
    while t < 3.6:
        rate = 22 + 55 * np.clip((t - 0.05) / 1.3, 0, 1) * np.clip((3.7 - t) / 1.8, 0, 1)
        t += r.exponential(1.0 / rate)
        place(y, kalimba(nf(r.choice(PENT)), 0.3, r.uniform(0.04, 0.1), r), t, r.uniform(0.08, 0.2))
    for tt in (0.9, 1.1, 1.3):
        place(y, chord(felt, ["G3", "B3", "D4", "G4"], 0.2, tau=0.1), tt, 0.7)
    place(y, chord(felt, ["C3", "G3", "C4", "E4", "G4", "C5"], 2.1, tau=0.9), 1.5, 0.8)
    place(y, felt(nf("C2"), 1.9, 0.8), 1.5, 0.8)
    place(y, pad(["C4", "G4", "E5"], 2.0, 0.4, 1.0), 1.5, 0.35)
    for k, tt in enumerate(np.arange(1.5, 3.4, 0.22)):
        nm = ["C5", "G5", "E6", "C6"][k % 4]
        place(y, marimba(nf(nm), 0.8, 0.28, rng=r), tt, 0.4 * np.exp(-(tt - 1.5) / 1.6))
    return fit_len(reverb(y, r, 1.2, 0.2, damp=3200), D)


@snd("coin_cascade_loop", "Circular placement of 70 soft kalimba/marimba tinks (520-1570 Hz) over a low murmuring noise bed: 1.5 s seamless loop.", loop=True, family="coins")
def coin_cascade_loop():
    r = R("coin_cascade_loop", L)
    n = int(1.5 * SR)
    y = np.zeros(n)
    for i in range(70):
        f = nf(r.choice(PENT[:8]))
        tau = r.uniform(0.03, 0.09)
        v = kalimba(f, tau * 6, tau, r) if i % 2 else marimba(f, tau * 6, tau, rng=r)
        cplace(y, v, r.uniform(0, 1.5), r.lognormal(-0.2, 0.45))
    bed = cnoise(n, r, 300, 1400, 0.8, 3)
    bed *= 0.5 + 0.5 * np.clip(cnoise(n, r, 4, 40), -1.5, 1.5) / 1.5
    return y + 0.25 * bed


# ------------------------------------------------------------------ medals
def _stinger(name, D, steps, chord_notes, grand, sparkles, rev, pad_notes=None, sub=False):
    """Marimba pickup run, then a felt-piano chord hold; grandeur scales richness, layers and reverb."""
    r = R(name, L)
    y = zeros(D)
    t = 0.0
    for nm, d, g in steps:
        place(y, marimba(nf(nm), 0.45, 0.2, rng=r), t, 0.7 * g)
        t += d
    hold = D - t - 0.1
    place(y, chord(felt, chord_notes, hold, tau=min(hold * 0.5, 0.9)), t, 0.9)
    place(y, marimba(nf(chord_notes[-1]), min(hold, 1.2), 0.35, rng=r), t, 0.4 * grand)
    place(y, marimba(nf(chord_notes[0]), min(hold, 1.2), 0.4, rng=r), t, 0.3 * grand)
    for k in range(sparkles):
        place(y, kalimba(nf(r.choice(PENT[3:])), 0.5, r.uniform(0.1, 0.2), r), t + r.uniform(0.05, hold * 0.8), 0.2 * np.exp(-k / (sparkles + 1.0)))
    if pad_notes:
        place(y, pad(pad_notes, hold + 0.1, 0.25, hold * 0.7), t, 0.45)
    if sub:
        tt = taxis(hold)
        place(y, np.sin(TAU * nf("C2") * tt) * np.exp(-tt / (hold * 0.5)) * np.minimum(tt / 0.02, 1), t, 0.6)
    return fit_len(reverb(y, r, rev, 0.12 + 0.04 * grand, damp=3200), D)


@snd("medal_bronze", "Marimba G3 pickup then a felt-piano C major triad (C4 E4 G4); modest, light reverb.", family="medal", fade_out=0.15)
def medal_bronze():
    return _stinger("medal_bronze", 1.0, [("G3", 0.16, 0.9)], ["C4", "E4", "G4"], 0.6, 0, 0.5)


@snd("medal_silver", "Marimba run C4 E4 G4 into a felt-piano C-E-G-C chord with a marimba ring and a few kalimba notes.", family="medal", fade_out=0.2)
def medal_silver():
    return _stinger("medal_silver", 1.5, [("C4", 0.12, 0.9), ("E4", 0.12, 0.9), ("G4", 0.14, 1.0)],
                    ["C4", "E4", "G4", "C5"], 1.0, 3, 0.7)


@snd("medal_gold", "Marimba ascent C4 E4 G4 C5, wide felt-piano chord C3-G4, soft pad, six kalimba sparkles.", family="medal", fade_out=0.3)
def medal_gold():
    return _stinger("medal_gold", 2.0, [("C4", 0.11, 0.9), ("E4", 0.11, 0.9), ("G4", 0.11, 1.0), ("C5", 0.17, 1.0)],
                    ["C3", "G3", "C4", "E4", "G4"], 1.5, 6, 1.0, pad_notes=["C3", "G3"])


@snd("medal_platinum", "Seven-note marimba climb C3..C5, huge felt-piano chord with pad, C2 sub root, ten kalimba sparkles, long damped reverb.", family="medal", fade_out=0.45)
def medal_platinum():
    steps = [("C3", 0.11, 0.8), ("E3", 0.11, 0.85), ("G3", 0.11, 0.9), ("C4", 0.11, 0.95), ("E4", 0.11, 1.0),
             ("G4", 0.11, 1.0), ("C5", 0.22, 1.0)]
    return _stinger("medal_platinum", 2.5, steps, ["C3", "G3", "C4", "E4", "G4", "C5", "E5"], 2.0, 10, 1.5,
                    pad_notes=["C3", "E3", "G3", "C4"], sub=True)


@snd("new_best", "Rising pentatonic marimba/kalimba run C4..C6 (11 notes, 55 ms apart) into a felt C5/E5/G5 ring with C4 and pad, soft sparkles.", family="stinger", fade_out=0.3)
def new_best():
    r = R("new_best", L)
    y = zeros(1.5)
    pent = ["C4", "D4", "E4", "G4", "A4", "C5", "D5", "E5", "G5", "A5", "C6"]
    for i, nm in enumerate(pent):
        v = marimba(nf(nm), 0.4, 0.13, rng=r) if i % 2 == 0 else kalimba(nf(nm), 0.4, 0.14, r)
        place(y, v, 0.055 * i, 0.5 + 0.03 * i)
    t0 = 0.055 * len(pent)
    place(y, chord(felt, ["C5", "E5", "G5"], 0.85, tau=0.4), t0, 0.8)
    place(y, marimba(nf("C4"), 0.8, 0.35, rng=r), t0, 0.5)
    place(y, pad(["C4", "G4"], 0.8, 0.12, 0.5), t0, 0.3)
    for tt in r.uniform(t0, 1.15, 8):
        place(y, kalimba(nf(r.choice(["C6", "E6", "G6"])), 0.25, 0.06, r), tt, 0.14)
    return fit_len(reverb(y, r, 0.9, 0.22, damp=3200), 1.5)


# ------------------------------------------------------------------ fail
@snd("fail", "Gentle falling low horn: soft harmonic stack at E3-Eb3-D3 then a sagging Db3 with slow vibrato, slow-opening low-pass 'wah' on each note.", family="stinger", fade_out=0.08)
def fail():
    r = R("fail", L)
    D = 1.5
    n = int(D * SR)
    t = np.arange(n) / SR
    f = np.full(n, 164.8)
    amp = np.zeros(n)
    wah = np.full(n, 400.0)
    for a, b, fr in [(0.0, 0.34, 164.8), (0.38, 0.72, 155.6), (0.76, 1.08, 146.8)]:
        m = (t >= a) & (t < b)
        ph = (t[m] - a) / (b - a)
        f[m] = fr * (1 - 0.012 * ph)
        amp[m] = np.minimum((t[m] - a) / 0.045, 1) * np.minimum((b - t[m]) / 0.04, 1) * (1 - 0.55 * ph ** 1.5)
        wah[m] = 380 + 520 * np.sin(np.pi * ph) ** 0.8
    a, b = 1.12, 1.5
    m = (t >= a) & (t < b)
    ph = (t[m] - a) / (b - a)
    f[m] = 138.6 * (1 - 0.16 * ph ** 1.6) * (1 + 0.012 * np.sin(TAU * 5.0 * (t[m] - a)) * ph * 4)
    amp[m] = np.minimum((t[m] - a) / 0.045, 1) * (1 - ph ** 2.2)
    wah[m] = 700 * (1 - ph) ** 1.2 + 280
    sig = harm(phase_of(f), 12, 1.6, f0=f) + 0.6 * harm(phase_of(f * 1.004) + 1.1, 12, 1.6, f0=f)
    y = svf(sig, np.maximum(wah, 250), 0.9, "lp")
    return softclip(y * amp, 1.0)


# ------------------------------------------------------------------ ui
@snd("ui_move", "60 ms soft wood-marimba tap on C5, 2 ms attack.", family="ui", fade_out=0.006)
def ui_move():
    t = taxis(0.06)
    return (np.sin(TAU * nf("C5") * t) + 0.12 * np.sin(TAU * 4 * nf("C5") * t)) * np.exp(-t / 0.016) * np.minimum(t / 0.002, 1)


@snd("ui_select", "Two soft marimba notes C5 then G5 (rising), 150 ms.", family="ui", fade_out=0.02, peak_db=-6.0)
def ui_select():
    r = R("ui_select", L)
    y = zeros(0.15)
    place(y, marimba(nf("C5"), 0.1, 0.07, rng=r), 0.0)
    place(y, marimba(nf("G5"), 0.095, 0.09, rng=r), 0.055)
    return y


@snd("ui_back", "Two soft marimba notes G4 then C4 (falling, lower and duller than select), 150 ms.", family="ui", fade_out=0.02, peak_db=-6.0)
def ui_back():
    r = R("ui_back", L)
    y = zeros(0.15)
    place(y, marimba(nf("G4"), 0.1, 0.07, rng=r), 0.0)
    place(y, marimba(nf("C4"), 0.095, 0.09, rng=r), 0.055)
    return lp(y, 1800, 1)


@snd("countdown_beep", "200 ms G4 sine beep with a faint third harmonic, 8 ms soft attack, flat top.", family="countdown", fade_out=0.02, peak_db=-9.0)
def countdown_beep():
    t = taxis(0.2)
    return (np.sin(TAU * nf("G4") * t) + 0.12 * np.sin(TAU * 3 * nf("G4") * t)) * env_gate(len(t), 0.008, 0.04)


@snd("countdown_go", "500 ms marimba C5/E5/G5 chord with a felt C5 and a C6 on top: higher and longer than the beep.", family="countdown", fade_out=0.15)
def countdown_go():
    r = R("countdown_go", L)
    y = zeros(0.5)
    for nm in ("C5", "E5", "G5"):
        place(y, marimba(nf(nm), 0.5, 0.25, rng=r), 0.0, 0.7)
    place(y, felt(nf("C5"), 0.5, 0.3), 0.0, 0.5)
    place(y, marimba(nf("C6"), 0.45, 0.2, rng=r), 0.0, 0.4)
    return y


@snd("detonate_ready", "Three rising soft sine alarm sweeps (300 to 600 Hz, mild FM, 200 ms each, soft gate open ~60% of each sweep) ending on a marimba C5 ding.", family="alert", fade_out=0.05)
def detonate_ready():
    r = R("detonate_ready", L)
    n = int(0.7 * SR)
    t = np.arange(n) / SR
    cyc = 0.2
    ph_in = (t % cyc) / cyc
    f = np.where(t < 3 * cyc, 300.0 * 2.0 ** ph_in, nf("C5"))
    ph = phase_of(f)
    y = np.sin(ph + 0.8 * np.sin(ph)) * 0.8 + 0.3 * np.sin(2 * ph)
    gate = np.where(t < 3 * cyc, np.minimum(ph_in / 0.12, 1) * np.clip((0.55 - ph_in) / 0.2, 0, 1) ** 0.7 * (1 - 0.5 * ph_in), 0)
    y = softclip(y * gate, 1.2)
    place(y, marimba(nf("C5"), 0.1, 0.1, rng=r), 3 * cyc, 0.9)
    return y


@snd("pickup", "Soft collect: marimba G4 then C5 60 ms apart plus a quiet kalimba G5.", family="ui", fade_out=0.05)
def pickup():
    r = R("pickup", L)
    y = zeros(0.3)
    place(y, marimba(nf("G4"), 0.25, 0.1, rng=r), 0.0, 0.8)
    place(y, marimba(nf("C5"), 0.24, 0.12, rng=r), 0.06, 1.0)
    place(y, kalimba(nf("G5"), 0.2, 0.06, r), 0.09, 0.4)
    return y


# ------------------------------------------------------------------ world
@snd("engine_loop", "Exactly periodic (1 s) smooth engine: 110 Hz firing stack with steep roll-off + 55 Hz half-order, faint low chuff, integer-rate wobble, low-passed at 900 Hz.", loop=True, family="vehicle")
def engine_loop():
    r = R("engine_loop", L)
    n = SR
    t = np.arange(n) / SR
    y = np.zeros(n)
    for h in range(1, 17):
        y += h ** -1.8 * (1.0 + 0.4 * np.cos(h * 1.7)) * np.sin(TAU * 110 * h * t + r.uniform(0, TAU))
    for h in (1, 3, 5, 7):
        y += 0.55 * h ** -1.4 * np.sin(TAU * 55 * h * t + r.uniform(0, TAU))
    irregular = 1 + 0.12 * np.sin(TAU * 7 * t + 0.7) + 0.07 * np.sin(TAU * 13 * t + 2.0)
    chuff = cnoise(n, r, 50, 500, 1.0, 3) * (0.5 + 0.5 * np.cos(TAU * 110 * t))
    y = y / np.std(y) * irregular + 0.22 * chuff
    y = cfilter(y, 40, 900, 3)
    return softclip(y / np.std(y) * 0.5, 1.2)


def _swish(n, fc, q, r):
    nz = svf(r.standard_normal(n), fc, q, "bp")
    return nz / np.std(nz)


@snd("boost", "Soft nitro swell: 110 to 440 Hz stacked sine rising, noise band sweeping 200 Hz to 1.8 kHz, sub thump, slow 120 ms attack; 800 ms.", family="whoosh", fade_out=0.2, peak_db=-3.0)
def boost():
    r = R("boost", L)
    D = 0.8
    n = int(D * SR)
    t = np.arange(n) / SR
    f = 110.0 * (440 / 110.0) ** (t / D)
    ph = phase_of(f)
    tone = np.sin(ph) + 0.45 * np.sin(2 * ph) + 0.2 * np.sin(3 * ph) + 0.08 * np.sin(4 * ph)
    nz = _swish(n, 200.0 * (1800 / 200.0) ** (t / D), 0.8, r)
    env = np.minimum(t / 0.12, 1) * np.clip((D - t) / 0.25, 0, 1) ** 0.8
    th = np.sin(phase_of(90 - 40 * np.minimum(t / 0.15, 1))) * np.exp(-t / 0.1)
    y = (0.5 * tone / np.std(tone) + 0.35 * nz) * env * 0.5 + 0.7 * th
    return softclip(y, 1.0)


@snd("slowmo_in", "Falling low whoosh: band noise sweeping 1.8 kHz to 150 Hz, 500 to 60 Hz sine sweep, soft sub thump; 600 ms.", family="whoosh", fade_out=0.1)
def slowmo_in():
    r = R("slowmo_in", L)
    D = 0.6
    n = int(D * SR)
    t = np.arange(n) / SR
    nz = _swish(n, 1800.0 * (150 / 1800.0) ** (t / D), 1.2, r)
    f = 500.0 * (60 / 500.0) ** ((t / D) ** 0.8)
    tone = np.sin(phase_of(f)) + 0.2 * np.sin(2 * phase_of(f))
    env = np.minimum(t / 0.04, 1) * (1 - 0.6 * t / D)
    sub = np.sin(phase_of(90 - 40 * t / D)) * np.exp(-t / 0.18)
    return (0.3 * nz + 0.45 * tone) * env + 0.55 * sub


@snd("slowmo_out", "Rising low whoosh: band noise sweeping 150 Hz to 2 kHz plus a 70-500 Hz sine sweep, quick cut at the peak; 500 ms.", family="whoosh", fade_out=0.015)
def slowmo_out():
    r = R("slowmo_out", L)
    D = 0.5
    n = int(D * SR)
    t = np.arange(n) / SR
    nz = _swish(n, 150.0 * (2000 / 150.0) ** (t / D), 1.2, r)
    f = 70.0 * (500 / 70.0) ** ((t / D) ** 1.3)
    tone = np.sin(phase_of(f)) + 0.2 * np.sin(2 * phase_of(f))
    env = (t / D) ** 1.5
    return (0.3 * nz + 0.4 * tone) * env
