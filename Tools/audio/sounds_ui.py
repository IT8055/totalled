"""Fruit machine / UI sounds. Everything lives in C major so layered sounds stay musical."""
import numpy as np
from dsp import *
from registry import snd


def _r(name):
    return rng_for(name)


def bellnote(f, dur, tau=0.3, table=BELL, rng=None, body=0.35):
    """Bell with a soft triangle-ish body so it reads as a pitched 'ping'."""
    t = taxis(dur)
    y = modal(f, dur, tau, table, True, rng)
    tri = (2 / np.pi) * np.arcsin(np.sin(TAU * f * t))
    y += body * tri * np.exp(-t / (tau * 0.5)) * np.minimum(t / 0.001, 1)
    return y


def clunk(rng, dur=0.12, f_hi=190.0, f_lo=62.0, noise=1.0, tau=0.035):
    """Mechanical thump plus a click of band-limited noise."""
    t = taxis(dur)
    f = f_lo + (f_hi - f_lo) * np.exp(-t / 0.012)
    body = np.sin(phase_of(f)) * np.exp(-t / tau)
    n = len(t)
    click = bp(rng.standard_normal(n), 900, 4200) * np.exp(-t / 0.006)
    return softclip(body * 1.2 + noise * 0.9 * click, 1.5)


def coin_tink(rng, f=None, tau=None, dur=None):
    f = f if f is not None else rng.uniform(2600, 6800)
    tau = tau if tau is not None else rng.uniform(0.02, 0.08)
    dur = dur if dur is not None else tau * 6
    return modal(f, dur, tau, METAL, True, rng) * 0.8


@snd("tally_tick", "Bright two-partial blip (C6 + octave) with a 1 ms noise click and fast exponential decay.", family="tally")
def tally_tick():
    r = _r("tally_tick")
    t = taxis(0.035)
    y = np.sin(TAU * nf("C6") * t) + 0.45 * np.sin(TAU * nf("C7") * t) + 0.15 * np.sin(TAU * nf("G7") * t)
    y *= np.exp(-t / 0.009) * np.minimum(t / 0.0006, 1)
    y += 0.3 * hp(r.standard_normal(len(t)), 4000) * np.exp(-t / 0.0008)
    return y


@snd("tally_coin", "Modal coin ding: inharmonic partials 1, 2.32, 4.25, 6.63, 9.38 on C7 plus a high noise tink.", family="tally")
def tally_coin():
    r = _r("tally_coin")
    return modal(nf("C7"), 0.25, 0.085, COIN, True, r) + 0.25 * modal(nf("G6"), 0.25, 0.05, COIN, False, r)


@snd("tally_item", "Kerching: drawer clunk plus ratchet clicks, then a C6/G6/E7 bell chord with coin tinks.", family="tally")
def tally_item():
    r = _r("tally_item")
    y = zeros(0.5)
    place(y, clunk(r, 0.12), 0.0, 1.0)
    for i, tt in enumerate((0.018, 0.034, 0.05)):
        place(y, hp(r.standard_normal(480), 2500) * np.exp(-np.arange(480) / SR / 0.002), tt, 0.5)
    place(y, bellnote(nf("C6"), 0.45, 0.2, rng=r), 0.045, 0.9)
    place(y, bellnote(nf("G6"), 0.42, 0.16, rng=r), 0.06, 0.6)
    place(y, modal(nf("E7"), 0.4, 0.1, COIN, True, r), 0.075, 0.45)
    for tt in (0.09, 0.115, 0.14):
        place(y, coin_tink(r), tt, 0.35)
    return y


@snd("tally_item_big", "Bigger kerching: clunk, then C6-E6-G6-C7-E7 bell arpeggio with held C chord and coin sprinkle.", family="tally")
def tally_item_big():
    r = _r("tally_item_big")
    y = zeros(0.9)
    place(y, clunk(r, 0.14, 210, 55), 0.0, 1.1)
    for i, tt in enumerate((0.02, 0.038, 0.056, 0.074)):
        place(y, hp(r.standard_normal(480), 2500) * np.exp(-np.arange(480) / SR / 0.002), tt, 0.5)
    notes = ["C6", "E6", "G6", "C7", "E7"]
    for i, nm in enumerate(notes):
        place(y, bellnote(nf(nm), 0.6, 0.22, rng=r), 0.08 + 0.075 * i, 0.75)
    place(y, bellnote(nf("C6"), 0.7, 0.35, rng=r), 0.4, 0.5)
    place(y, bellnote(nf("G6"), 0.6, 0.3, rng=r), 0.4, 0.4)
    place(y, modal(nf("C7"), 0.5, 0.2, COIN, False, r), 0.4, 0.4)
    for tt in np.sort(r.uniform(0.1, 0.6, 14)):
        place(y, coin_tink(r), tt, 0.22)
    return y


@snd("bonus_small", "Three-note C6-E6-G6 rise: bell with triangle body, staccato then a held top note.", family="bonus")
def bonus_small():
    r = _r("bonus_small")
    y = zeros(0.4)
    for i, nm in enumerate(("C6", "E6", "G6")):
        place(y, bellnote(nf(nm), 0.3 if i < 2 else 0.26, 0.09 if i < 2 else 0.14, rng=r), 0.085 * i, 1.0)
    place(y, shimmer(0.2, r, 7000, 0.12, 0.06), 0.17)
    return y


@snd("bonus_big", "Six-note brass fanfare C5 E5 G5 C6 E6 G6 into a held C major chord with bells, shimmer and reverb.", family="bonus", fade_out=0.05)
def bonus_big():
    r = _r("bonus_big")
    y = zeros(1.2)
    notes = ["C5", "E5", "G5", "C6", "E6", "G6"]
    for i, nm in enumerate(notes):
        last = i == 5
        d = 0.75 if last else 0.13
        place(y, brass(nf(nm), d, 0.012, 0.04 if not last else 0.25, 4200), 0.1 * i, 0.55)
        place(y, bellnote(nf(nm) * 2, 0.4, 0.14, rng=r), 0.1 * i, 0.35)
    place(y, chord_brass(["C5", "E5", "G5", "C6"], 0.5, attack=0.015, release=0.3), 0.6, 0.5)
    place(y, bellnote(nf("C7"), 0.55, 0.3, rng=r), 0.6, 0.6)
    place(y, shimmer(0.5, r, 6000, 0.25, 0.2), 0.6)
    return reverb(y, r, 0.7, 0.18)[: int(1.2 * SR)]


@snd("multiplier_up", "Exponential sine glissando 500 to 2093 Hz in 0.38 s landing on a C7 coin ding.", family="bonus")
def multiplier_up():
    r = _r("multiplier_up")
    y = zeros(0.6)
    g = taxis(0.38)
    f = 500.0 * (nf("C7") / 500.0) ** (g / 0.38)
    ph = phase_of(f)
    gl = (np.sin(ph) + 0.35 * np.sin(2 * ph) + 0.12 * np.sin(3 * ph)) * (0.4 + 0.6 * g / 0.38)
    gl *= np.minimum(g / 0.004, 1)
    place(y, gl * 0.7, 0.0)
    place(y, bellnote(nf("C7"), 0.25, 0.1, rng=r), 0.38, 1.0)
    place(y, bellnote(nf("C6"), 0.3, 0.14, rng=r), 0.38, 0.5)
    return y


@snd("reel_spin_loop", "Periodic 1 s loop (all components have integer cycles per second): band noise whirr, 120 Hz motor stack, 16 soft ticks.", loop=True, family="reel")
def reel_spin_loop():
    r = _r("reel_spin_loop")
    n = SR
    t = np.arange(n) / SR
    whirr = cnoise(n, r, 350, 3800, 0.4) * (1 + 0.35 * np.cos(TAU * 24 * t))
    motor = sum(np.sin(TAU * 120 * h * t + h) / h for h in range(1, 9)) * (1 + 0.3 * np.sin(TAU * 8 * t))
    tick = np.zeros(n)
    for i in range(16):
        c = bp(r.standard_normal(600), 1800, 5500) * np.exp(-np.arange(600) / SR / 0.0025)
        c += 0.6 * np.sin(TAU * 1700 * np.arange(600) / SR) * np.exp(-np.arange(600) / SR / 0.004)
        cplace(tick, c, i / 16.0, 1.0 if i % 4 else 1.4)
    return 0.30 * whirr + 0.14 * motor + 0.9 * tick


@snd("reel_stop", "Mechanical clunk (pitch-dropping thump + noise click) followed by a C6 bell ding.", family="reel")
def reel_stop():
    r = _r("reel_stop")
    y = zeros(0.3)
    place(y, clunk(r, 0.12, 170, 58), 0.0, 1.0)
    place(y, bellnote(nf("C6"), 0.25, 0.1, rng=r), 0.035, 0.8)
    place(y, bellnote(nf("G6"), 0.2, 0.06, rng=r), 0.035, 0.3)
    return y


@snd("jackpot", "Full payout: 12-note bell run, 3 s coin-tink cascade, G-G-G-C brass fanfare, bell crash, bass root, reverb.", family="stinger", fade_out=0.35)
def jackpot():
    r = _r("jackpot")
    D = 4.0
    y = zeros(D)
    run = ["C5", "E5", "G5", "C6", "E6", "G6", "C7", "E7", "G7", "C7", "E7", "G7"]
    for i, nm in enumerate(run):
        place(y, bellnote(nf(nm), 0.5, 0.2, rng=r), 0.07 * i, 0.55)
    # coin cascade: rate ramps up then thins out
    t = 0.05
    while t < 3.6:
        rate = 30 + 110 * np.clip((t - 0.05) / 1.3, 0, 1) * np.clip((3.7 - t) / 1.8, 0, 1)
        t += r.exponential(1.0 / rate)
        place(y, coin_tink(r), t, r.uniform(0.12, 0.3))
    # fanfare: three G chords then the tonic
    for tt in (0.9, 1.1, 1.3):
        place(y, chord_brass(["G4", "B4", "D5", "G5"], 0.17, attack=0.012, release=0.04), tt, 0.6)
    place(y, chord_brass(["C4", "E4", "G4", "C5", "E5", "G5"], 2.1, attack=0.02, release=0.9), 1.5, 0.7)
    place(y, brass(nf("C3"), 1.8, 0.02, 0.8, 1500), 1.5, 0.7)
    for k, tt in enumerate(np.arange(1.5, 3.4, 0.22)):
        nm = ["C6", "G6", "E7", "C7"][k % 4]
        place(y, bellnote(nf(nm), 0.8, 0.3, rng=r), tt, 0.5 * np.exp(-(tt - 1.5) / 1.6))
    place(y, shimmer(1.5, r, 5500, 0.5, 0.6), 1.5)
    out = reverb(y, r, 1.0, 0.16)[: int(D * SR)]
    return out


@snd("coin_cascade_loop", "Circular placement of 135 random modal coin tinks (3-6.5 kHz) plus a faint pile-clatter bed: 1.5 s seamless loop.", loop=True, family="coins")
def coin_cascade_loop():
    r = _r("coin_cascade_loop")
    n = int(1.5 * SR)
    y = np.zeros(n)
    for _ in range(135):
        cplace(y, coin_tink(r, r.uniform(2800, 6500), r.uniform(0.015, 0.06)), r.uniform(0, 1.5), r.lognormal(-0.2, 0.5))
    bed = cnoise(n, r, 900, 3500, 0.5)
    bed *= 0.5 + 0.5 * np.clip(cnoise(n, r, 4, 40), -1.5, 1.5) / 1.5
    return y + 0.35 * bed


def _stinger(name, tail, steps, chord, grand, shimmer_amt, rev, pad_notes=None, sub=False):
    """Medal stinger: pickup notes then a held chord; grandeur parameter scales richness."""
    r = _r(name)
    D = tail
    y = zeros(D)
    t = 0.0
    for nm, d, g in steps:
        place(y, brass(nf(nm), d, 0.012, 0.05, 3800), t, 0.5 * g)
        place(y, bellnote(nf(nm) * 2, 0.4, 0.12, rng=r), t, 0.25 * g)
        t += d
    hold = D - t - 0.1
    place(y, chord_brass(chord, hold, attack=0.02, release=min(0.8, hold * 0.6)), t, 0.65)
    place(y, bellnote(nf(chord[-1]) * 2, min(hold, 1.5), 0.45, rng=r), t, 0.5 * grand)
    place(y, bellnote(nf(chord[0]) * 2, min(hold, 1.5), 0.5, rng=r), t, 0.35 * grand)
    if shimmer_amt:
        place(y, shimmer(hold, r, 5200, shimmer_amt, hold * 0.5), t)
    if pad_notes:
        place(y, pad(pad_notes, hold + 0.1, 0.25, hold * 0.7), t, 0.5)
    if sub:
        tt = taxis(hold)
        place(y, np.sin(TAU * nf("C2") * tt) * np.exp(-tt / (hold * 0.5)), t, 0.6)
    return reverb(y, r, rev, 0.12 + 0.04 * grand)[: int(D * SR)]


@snd("medal_bronze", "Brass pickup G4 then C major triad (C4 E4 G4) with a bell; dry-ish, modest.", family="medal", fade_out=0.15)
def medal_bronze():
    return _stinger("medal_bronze", 1.0, [("G4", 0.14, 0.9)], ["C4", "E4", "G4"], 0.6, 0.0, 0.5)


@snd("medal_silver", "Brass run C5-E5-G5 into a C-E-G-C chord, double bell, light shimmer.", family="medal", fade_out=0.2)
def medal_silver():
    return _stinger("medal_silver", 1.5, [("C5", 0.11, 0.9), ("E5", 0.11, 0.9), ("G5", 0.13, 1.0)],
                    ["C4", "E4", "G4", "C5"], 1.0, 0.18, 0.7)


@snd("medal_gold", "Four-note brass ascent C5 E5 G5 C6 then wide chord, bells, cymbal shimmer.", family="medal", fade_out=0.3)
def medal_gold():
    return _stinger("medal_gold", 2.0, [("C5", 0.1, 0.9), ("E5", 0.1, 0.9), ("G5", 0.1, 1.0), ("C6", 0.16, 1.0)],
                    ["C4", "G4", "C5", "E5", "G5"], 1.5, 0.35, 1.0, pad_notes=["C4", "G4"])


@snd("medal_platinum", "Seven-note brass climb, huge chord with pad, sub root, bright bells and long shimmer.", family="medal", fade_out=0.45)
def medal_platinum():
    steps = [("C4", 0.1, 0.8), ("E4", 0.1, 0.85), ("G4", 0.1, 0.9), ("C5", 0.1, 0.95), ("E5", 0.1, 1.0),
             ("G5", 0.1, 1.0), ("C6", 0.2, 1.0)]
    return _stinger("medal_platinum", 2.5, steps, ["C3", "G3", "C4", "E4", "G4", "C5", "E5"], 2.0, 0.55, 1.3,
                    pad_notes=["C4", "E4", "G4", "C5"], sub=True)


@snd("new_best", "Rising C-major-pentatonic bell sparkle run (11 notes, 45 ms apart) ending in a C7/E7/G7 ring with glass shimmer.", family="stinger", fade_out=0.3)
def new_best():
    r = _r("new_best")
    y = zeros(1.5)
    pent = ["C6", "D6", "E6", "G6", "A6", "C7", "D7", "E7", "G7", "A7", "C8"]
    for i, nm in enumerate(pent):
        place(y, modal(nf(nm), 0.35, 0.09, COIN, True, r), 0.045 * i, 0.5 + 0.03 * i)
    t0 = 0.045 * len(pent)
    for nm in ("C7", "E7", "G7"):
        place(y, bellnote(nf(nm), 0.9, 0.35, rng=r), t0, 0.5)
    place(y, bellnote(nf("C6"), 0.9, 0.4, rng=r), t0, 0.45)
    place(y, shimmer(0.9, r, 6500, 0.3, 0.3, 0.05), t0)
    for tt in r.uniform(t0, 1.2, 12):
        place(y, modal(r.choice([nf("C8"), nf("G7"), nf("E8")]), 0.25, 0.05, COIN, True, r), tt, 0.25)
    return reverb(y, r, 0.9, 0.2)[: int(1.5 * SR)]


@snd("fail", "Comic trombone: sawtooth stack at E4-Eb4-D4 then a sagging Db4 with vibrato, swept resonant wah filter on each note.", family="stinger", fade_out=0.08)
def fail():
    r = _r("fail")
    D = 1.5
    n = int(D * SR)
    t = np.arange(n) / SR
    f = np.full(n, 330.0)
    amp = np.zeros(n)
    wah = np.zeros(n)
    segs = [(0.0, 0.34, 330.0), (0.38, 0.72, 311.1), (0.76, 1.08, 293.7)]
    for a, b, fr in segs:
        m = (t >= a) & (t < b)
        ph = (t[m] - a) / (b - a)
        f[m] = fr * (1 - 0.012 * ph)
        amp[m] = np.minimum((t[m] - a) / 0.02, 1) * np.minimum((b - t[m]) / 0.03, 1)
        wah[m] = 350 + 1500 * np.sin(np.pi * ph) ** 0.8
    a, b = 1.12, 1.5
    m = (t >= a) & (t < b)
    ph = (t[m] - a) / (b - a)
    f[m] = 277.2 * (1 - 0.16 * ph ** 1.6) * (1 + 0.012 * np.sin(TAU * 5.5 * (t[m] - a)) * ph * 4)
    amp[m] = np.minimum((t[m] - a) / 0.02, 1) * (1 - ph ** 2.2)
    wah[m] = 1500 * (1 - ph) ** 1.2 + 300
    sig = harm(phase_of(f), 14, 1.0, f0=f) + 0.7 * harm(phase_of(f * 1.006) + 1.1, 14, 1.0, f0=f)
    y = svf(sig, np.maximum(wah, 250), 2.2, "bp") * 0.8 + 0.25 * svf(sig, 700, 0.8, "lp")
    return softclip(y * amp, 1.2)


@snd("ui_move", "60 ms soft E6 sine tick with 1 ms attack.", family="ui", fade_out=0.006)
def ui_move():
    t = taxis(0.06)
    return (np.sin(TAU * nf("E6") * t) + 0.2 * np.sin(TAU * 2 * nf("E6") * t)) * np.exp(-t / 0.014) * np.minimum(t / 0.001, 1)


@snd("ui_select", "Two soft-square blips C6 then G6, 150 ms.", family="ui", fade_out=0.02, peak_db=-6.0)
def ui_select():
    y = zeros(0.15)
    for tt, nm, d in ((0.0, "C6", 0.06), (0.055, "G6", 0.095)):
        t = taxis(d)
        s = harm(TAU * nf(nm) * t, 7, 1.0, odd=True) * np.exp(-t / 0.05) * env_gate(len(t), 0.002, 0.02)
        place(y, lp(s, 6000, 1), tt)
    return y


@snd("ui_back", "Two soft-square blips G5 then C5, descending, 150 ms.", family="ui", fade_out=0.02, peak_db=-6.0)
def ui_back():
    y = zeros(0.15)
    for tt, nm, d in ((0.0, "G5", 0.06), (0.055, "C5", 0.095)):
        t = taxis(d)
        s = harm(TAU * nf(nm) * t, 7, 1.0, odd=True) * np.exp(-t / 0.05) * env_gate(len(t), 0.002, 0.02)
        place(y, lp(s, 4500, 1), tt)
    return y


@snd("countdown_beep", "200 ms G5 odd-harmonic beep with flat top.", family="countdown", fade_out=0.02, peak_db=-9.0)
def countdown_beep():
    t = taxis(0.2)
    return lp(harm(TAU * nf("G5") * t, 9, 1.0, odd=True), 5000, 1) * env_gate(len(t), 0.004, 0.03)


@snd("countdown_go", "500 ms C6/E6/G6 brass-ish chord with octave bell, higher and longer than the beep.", family="countdown", fade_out=0.15)
def countdown_go():
    r = _r("countdown_go")
    y = zeros(0.5)
    place(y, chord_brass(["C6", "E6", "G6"], 0.5, attack=0.008, release=0.18, bright=6000), 0, 0.6)
    place(y, bellnote(nf("C7"), 0.45, 0.2, rng=r), 0.0, 0.6)
    return y


@snd("detonate_ready", "Three rising self-FM alarm sweeps (700 to 1500 Hz, 233 ms each) that end on a C7 ding.", family="alert", fade_out=0.05)
def detonate_ready():
    r = _r("detonate_ready")
    D = 0.7
    n = int(D * SR)
    t = np.arange(n) / SR
    cyc = 0.2
    ph_in = (t % cyc) / cyc
    f = 700.0 * (1500.0 / 700.0) ** ph_in
    f = np.where(t < 3 * cyc, f, nf("C7"))
    ph = phase_of(f)
    y = np.sin(ph + 2.0 * np.sin(1.5 * ph)) * 0.7 + 0.4 * np.sin(2 * ph)
    gate = np.where(t < 3 * cyc, np.minimum(ph_in / 0.03, 1) * np.minimum((1 - ph_in) / 0.08 + 0.2, 1), 0)
    y = softclip(y * gate, 1.4)
    place(y, bellnote(nf("C7"), 0.1, 0.1, rng=r), 3 * cyc, 0.9)
    return y


@snd("pickup", "Bright collect: E6 then C7 coin-bells 60 ms apart plus a sparkle of high tinks.", family="ui", fade_out=0.05)
def pickup():
    r = _r("pickup")
    y = zeros(0.3)
    place(y, bellnote(nf("E6"), 0.25, 0.08, rng=r), 0.0, 0.8)
    place(y, bellnote(nf("C7"), 0.24, 0.1, rng=r), 0.06, 1.0)
    place(y, modal(nf("G7"), 0.2, 0.04, COIN, True, r), 0.09, 0.4)
    return y
