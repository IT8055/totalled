"""World sounds: arcade-punchy, mono, short tails."""
import numpy as np
from dsp import *
from registry import snd


def _r(name):
    return rng_for(name)


# ------------------------------------------------------------------ loops
@snd("engine_loop", "Exactly periodic (1 s) additive engine: 110 Hz firing stack + 55 Hz half-order, exhaust chuff noise, integer-rate irregularity; saturated.", loop=True, family="vehicle")
def engine_loop():
    r = _r("engine_loop")
    n = SR
    t = np.arange(n) / SR
    y = np.zeros(n)
    for h in range(1, 40):
        amp = h ** -1.15 * (1.0 + 0.5 * np.cos(h * 2.1))
        y += amp * np.sin(TAU * 110 * h * t + r.uniform(0, TAU))
    for h in range(1, 12):
        y += 0.5 * h ** -1.0 * np.sin(TAU * 55 * h * t + r.uniform(0, TAU)) * (h % 2 == 1)
    irregular = 1 + 0.22 * np.sin(TAU * 11 * t + 0.7) + 0.12 * np.sin(TAU * 27 * t + 2.0) + 0.08 * np.sin(TAU * 5 * t)
    chuff = cnoise(n, r, 60, 1100, 1.0) * (0.55 + 0.45 * np.cos(TAU * 110 * t))
    y = y / np.std(y) * irregular + 0.55 * chuff
    y = cfilter(y, 45, 3200, 3)
    return softclip(y / np.std(y) * 0.5, 2.2)


@snd("skid_loop", "Periodic 1 s tyre squeal: 14 integer-Hz sines (1.5-2.6 kHz) with integer-rate FM, formant-shaped noise, rubber grumble.", loop=True, family="vehicle")
def skid_loop():
    r = _r("skid_loop")
    n = SR
    t = np.arange(n) / SR
    y = np.zeros(n)
    for _ in range(14):
        f = int(r.integers(1500, 2600))
        lf = int(r.integers(1, 6))
        depth = r.uniform(15, 70)
        y += r.uniform(0.4, 1.0) * np.sin(TAU * f * t + (depth / lf) * np.sin(TAU * lf * t + r.uniform(0, TAU)) + r.uniform(0, TAU))
    y /= 4.0
    sq = cnoise(n, r, 1300, 3200, 0.0, 3) * (1 + 0.5 * np.sin(TAU * 7 * t))
    rub = cnoise(n, r, 120, 600, 0.0)
    y = softclip(y * (1 + 0.3 * np.sin(TAU * 3 * t)) + 0.6 * sq + 0.35 * rub, 1.3)
    return y


@snd("metal_scrape_loop", "Periodic 1 s scrape: inharmonic integer-Hz partials, rough AM at 37 and 53 Hz, slow stick-slip amplitude noise.", loop=True, family="vehicle")
def metal_scrape_loop():
    r = _r("metal_scrape_loop")
    n = SR
    t = np.arange(n) / SR
    y = np.zeros(n)
    for _ in range(22):
        f = int(r.integers(500, 3600))
        lf = int(r.integers(1, 9))
        y += r.uniform(0.3, 1.0) * np.sin(TAU * f * t + (r.uniform(10, 90) / lf) * np.sin(TAU * lf * t) + r.uniform(0, TAU))
    rough = 1 + 0.5 * np.cos(TAU * 37 * t) + 0.3 * np.cos(TAU * 53 * t + 1)
    stick = np.clip(0.65 + 0.5 * cnoise(n, r, 3, 22), 0.15, 1.5)
    noise = cnoise(n, r, 1200, 7500, 0.0)
    y = (y / 5.0 + 0.9 * noise) * rough * stick
    return softclip(y / np.std(y) * 0.6, 1.8)


@snd("fire_loop", "Periodic 2 s fire: low-passed flame roar with slow noise modulation, 48 circularly placed crackle pops, faint hiss.", loop=True, family="ambience")
def fire_loop():
    r = _r("fire_loop")
    n = 2 * SR
    roar = cnoise(n, r, 90, 1700, 1.0)
    mod = np.clip(0.6 + 0.4 * cnoise(n, r, 0.5, 6, 0.0) / 1.5, 0.15, 1.3)
    hiss = cnoise(n, r, 3500, 9500, 0.0) * np.clip(0.4 + 0.5 * cnoise(n, r, 1, 12) / 2, 0.05, 1)
    y = 0.75 * roar * mod + 0.08 * hiss
    for _ in range(48):
        m = int(r.integers(60, 330))
        tt = np.arange(m) / SR
        f = r.uniform(900, 5000)
        pop = (bp(r.standard_normal(m), f * 0.6, f * 1.5) * np.exp(-tt / r.uniform(0.0012, 0.006)))
        cplace(y, pop, r.uniform(0, 2.0), r.lognormal(0.0, 0.6) * 1.5)
    for _ in range(5):
        tt = taxis(0.03)
        cplace(y, bp(r.standard_normal(len(tt)), 300, 2200) * np.exp(-tt / 0.008), r.uniform(0, 2), 3.0)
    return y


# ------------------------------------------------------------------ horns
def _horn(freqs, dur, name, index=1.6, drive=2.5, attack=0.01, release=0.05, pattern=None, breath=0.0):
    r = _r(name)
    n = int(round(dur * SR))
    t = np.arange(n) / SR
    y = np.zeros(n)
    for f in freqs:
        for det in (0.997, 1.003):
            ph = TAU * f * det * t
            y += np.sin(ph + index * np.sin(ph)) + 0.3 * np.sin(2 * ph + 0.4)
    y = softclip(y / (2 * len(freqs)), drive)
    if breath:
        y += breath * bp(r.standard_normal(n), 400, 2500)
    y = bp(y, 220 if min(freqs) > 200 else 70, 4500, 1)
    env = env_gate(n, attack, release)
    if pattern:
        env = np.zeros(n)
        for a, b in pattern:
            m = int(a * SR), int(b * SR)
            env[m[0]:m[1]] = env_gate(m[1] - m[0], attack, release)
    return y * env


@snd("horn_car_a", "Two-voice self-FM horn (G4 + C5) with detuned pairs, soft-clipped and band-limited to a small speaker; 600 ms.", family="horn", peak_db=-4.0)
def horn_car_a():
    return _horn([nf("G4"), nf("C5")], 0.6, "horn_car_a")


@snd("horn_car_b", "Higher two-note double honk (F4 + A4), 2 x 220 ms.", family="horn", peak_db=-4.0)
def horn_car_b():
    return _horn([nf("F4"), nf("A4")], 0.55, "horn_car_b", pattern=[(0.0, 0.22), (0.3, 0.55)])


@snd("horn_truck", "Deep air horn: C3 + G3 + C4 self-FM stack with breath noise and slow attack; 1.1 s.", family="horn", fade_out=0.06, peak_db=-4.0)
def horn_truck():
    return _horn([nf("C3"), nf("G3"), nf("C4")], 1.1, "horn_truck", index=1.2, drive=3.0, attack=0.04, release=0.12, breath=0.04)


@snd("horn_bus", "Buzzy mid-low bus horn: F3 + C4 with high FM index; 800 ms.", family="horn", fade_out=0.05, peak_db=-4.0)
def horn_bus():
    return _horn([nf("F3"), nf("C4")], 0.8, "horn_bus", index=2.4, drive=3.0, attack=0.02, release=0.09)


# ------------------------------------------------------------------ impacts
def _impact(name, dur, weight, variant):
    r = rng_for(name)
    n = int(dur * SR)
    t = np.arange(n) / SR
    w = weight
    f_hi = 260 - 150 * w + r.uniform(-15, 15)
    f_lo = 120 - 75 * w + r.uniform(-6, 6)
    tau_b = 0.04 + 0.2 * w
    f = f_lo + (f_hi - f_lo) * np.exp(-t / (0.02 + 0.03 * w))
    body = np.sin(phase_of(f)) * np.exp(-t / tau_b) * np.minimum(t / 0.001, 1)
    # broadband transient
    trans = bp(r.standard_normal(n), 900, 9000) * np.exp(-t / 0.004)
    # crunch cluster: many tiny resonant bursts
    y = np.zeros(n)
    clen = 0.09 + 0.34 * w
    count = int(40 + 160 * w)
    for _ in range(count):
        tt = r.exponential(clen / 2.2)
        if tt > clen * 1.6:
            continue
        fr = r.uniform(250, 4200)
        m = int(r.uniform(0.002, 0.012 + 0.012 * w) * SR)
        k = np.arange(m) / SR
        burst = (np.sin(TAU * fr * k + r.uniform(0, TAU)) + 0.8 * r.standard_normal(m)) * np.exp(-k / (m / SR / 4))
        place(y, burst, tt, r.lognormal(-0.8, 0.6))
    # metal ring
    ring = np.zeros(n)
    for _ in range(5 + int(4 * w)):
        fr = r.uniform(180, 2600)
        ring += r.uniform(0.2, 1.0) * np.sin(TAU * fr * t + r.uniform(0, TAU)) * np.exp(-t / (r.uniform(0.03, 0.09) + 0.2 * w * r.uniform(0.2, 1)))
    pk = lambda a: a / (np.max(np.abs(a)) + 1e-9)
    body, trans, y, ring = pk(body), pk(trans), pk(y), pk(ring)
    # fixed component weights keep the three variants of a size consistent
    mix = (0.32 + 0.3 * w) * body + (0.8 + 0.5 * w) * trans + 1.0 * y + 0.4 * ring
    if w > 0.4:
        rum = lp(r.standard_normal(n), 260 + 100 * w, 2) * np.exp(-t / (0.12 + 0.25 * w))
        mix += 0.7 * w * pk(rum)
    return softclip(mix / np.max(np.abs(mix)) * 0.9, 2.0)


for _i in (1, 2, 3):
    snd(f"impact_small_{_i}", "Light hit: 250-120 Hz thump, broadband noise transient, 40-event crunch cluster, short metal ring; saturated.", family="impact_small", fade_out=0.05)(
        (lambda i: (lambda: _impact(f"impact_small_{i}", 0.3, 0.0 + 0.04 * i, i)))(_i))
    snd(f"impact_medium_{_i}", "Medium crunch: 180-85 Hz sweep body, transient, ~120-event crunch cluster, ring, light rumble; saturated.", family="impact_medium", fade_out=0.08)(
        (lambda i: (lambda: _impact(f"impact_medium_{i}", 0.6, 0.45 + 0.04 * i, i)))(_i))
    snd(f"impact_heavy_{_i}", "Heavy wreck hit: 110-45 Hz sweep with 0.3 s sub body, transient, ~200-event crunch, ring, rumble tail; saturated.", family="impact_heavy", fade_out=0.15)(
        (lambda i: (lambda: _impact(f"impact_heavy_{i}", 1.0, 0.9 + 0.03 * i, i)))(_i))


# ------------------------------------------------------------------ glass
def _glass(name, dur, density):
    r = rng_for(name)
    n = int(dur * SR)
    t = np.arange(n) / SR
    y = hp(r.standard_normal(n), 2800, 3) * np.exp(-t / 0.012) * 1.2
    y += hp(r.standard_normal(n), 3500, 2) * np.exp(-t / 0.11) * 0.18
    tt = 0.0
    while tt < dur * 0.9:
        rate = density * np.exp(-tt / (dur * 0.45)) + 8
        tt += r.exponential(1.0 / rate)
        f = r.uniform(2500, 9500)
        tau = r.uniform(0.006, 0.05)
        place(y, modal(f, tau * 6, tau, [(1, 1, 1), (1.59, 0.6, 0.7), (2.14, 0.4, 0.5)], False, r), tt, r.lognormal(-1.0, 0.7))
    y += 0.25 * bp(r.standard_normal(n), 800, 2500) * np.exp(-t / 0.02)
    return y


for _i, _d in ((1, 0.7), (2, 0.8), (3, 0.65)):
    snd(f"glass_smash_{_i}", "High-passed crack transient, 110 ms shatter hiss and ~100 random modal glass tinkles (2.5-9.5 kHz) with decaying density.", family="glass", fade_out=0.1)(
        (lambda i, d: (lambda: _glass(f"glass_smash_{i}", d, 150 + 20 * i)))(_i, _d))


# ------------------------------------------------------------------ debris and masonry
def _rattle(name, dur):
    r = rng_for(name)
    n = int(dur * SR)
    y = np.zeros(n)
    centres = r.uniform(0.0, dur * 0.7, 7)
    for _ in range(230):
        c = r.choice(centres)
        tt = abs(c + r.normal(0, 0.06)) if r.random() < 0.8 else r.uniform(0, dur * 0.95)
        tt *= np.exp(-tt / 1.2)
        fr = r.uniform(500, 5200)
        tau = r.uniform(0.002, 0.014)
        k = np.arange(int(tau * 7 * SR)) / SR
        blk = (np.sin(TAU * fr * k) + 0.4 * np.sin(TAU * fr * 2.3 * k)) * np.exp(-k / tau)
        place(y, blk, tt, r.lognormal(-1.0, 0.8) * (1.2 - tt / dur))
    t = np.arange(n) / SR
    y += 0.05 * lp(r.standard_normal(n), 1800) * np.exp(-t / 0.4)
    return y


@snd("debris_rattle_1", "230 randomly clustered mini-resonators (blocks, 500-5200 Hz, 2-14 ms decay) with decaying density; 800 ms.", family="debris", fade_out=0.12)
def debris_rattle_1():
    return _rattle("debris_rattle_1", 0.8)


@snd("debris_rattle_2", "Second seed of the block clatter with different clusters; 800 ms.", family="debris", fade_out=0.12)
def debris_rattle_2():
    return _rattle("debris_rattle_2", 0.8)


def _crumble(name, dur):
    r = rng_for(name)
    n = int(dur * SR)
    t = np.arange(n) / SR
    crack = bp(r.standard_normal(n), 700, 4500) * np.exp(-t / 0.025) * 1.3
    rumble = lp(r.standard_normal(n), 650, 2) * np.minimum(t / 0.03, 1) * np.exp(-t / 0.42) * 1.4
    y = crack + rumble
    for _ in range(95):
        tt = abs(r.exponential(0.35))
        if tt > dur - 0.05:
            continue
        fr = r.uniform(110, 750)
        tau = r.uniform(0.012, 0.05)
        k = np.arange(int(tau * 6 * SR)) / SR
        thud = np.sin(TAU * fr * k * (1 + 0.3 * np.exp(-k / 0.01))) * np.exp(-k / tau)
        thud += 0.6 * lp(r.standard_normal(len(k)), 2200, 1) * np.exp(-k / (tau * 0.5))
        place(y, thud, tt, r.lognormal(-0.7, 0.6) * np.exp(-tt / 0.8))
    y += 0.08 * hp(r.standard_normal(n), 3500) * np.exp(-t / 0.5)
    return softclip(y / np.max(np.abs(y)) * 0.85, 1.6)


@snd("brick_crumble_1", "Masonry collapse: crack, 650 Hz low-passed rumble (0.42 s decay), ~95 pitched thuds with falling density, dust hiss; 1.2 s.", family="debris", fade_out=0.2)
def brick_crumble_1():
    return _crumble("brick_crumble_1", 1.2)


@snd("brick_crumble_2", "Second seed of the masonry collapse.", family="debris", fade_out=0.2)
def brick_crumble_2():
    return _crumble("brick_crumble_2", 1.2)


# ------------------------------------------------------------------ explosions
def _explosion(name, dur, big):
    r = rng_for(name)
    n = int(dur * SR)
    t = np.arange(n) / SR
    k = 1.8 if big else 1.0
    f = (22 if big else 30) + ((68 if big else 78) - (22 if big else 30)) * np.exp(-t / (0.35 * k))
    sub = np.sin(phase_of(f)) * np.minimum(t / 0.006, 1) * np.exp(-t / (0.55 * k))
    mid = np.sin(phase_of(95 + 90 * np.exp(-t / 0.06))) * np.exp(-t / (0.18 * k))
    fc = 8000.0 * np.exp(-t / (0.26 * k)) + 150
    body = svf(r.standard_normal(n), fc, 0.9, "lp")
    body = svf(body, fc * 1.2, 0.8, "lp") * np.minimum(t / 0.004, 1) * np.exp(-t / (0.32 * k))
    crack = hp(r.standard_normal(n), 1200) * np.exp(-t / 0.012)
    y = 1.0 * sub * (1.3 if big else 1.0) + 0.6 * mid + 1.0 * body / (np.max(np.abs(body)) + 1e-9) + 0.8 * crack
    # debris crackle tail
    for _ in range(int(60 * dur * k)):
        tt = r.exponential(0.5 * k) + 0.05
        if tt > dur - 0.05:
            continue
        m = int(r.uniform(0.002, 0.01) * SR)
        kk = np.arange(m) / SR
        pop = bp(r.standard_normal(m), 500, 3500) * np.exp(-kk / 0.002)
        place(y, pop, tt, r.lognormal(-1.2, 0.6) * np.exp(-tt / (0.9 * k)))
    return softclip(y / np.max(np.abs(y)) * 0.9, 2.0 if big else 1.7)


@snd("explosion_1", "Fireball: 78-30 Hz sub sweep, 95-185 Hz thump, low-pass noise sweeping 7 kHz to 120 Hz, crack transient, crackle tail; 1.5 s.", family="explosion", fade_out=0.25)
def explosion_1():
    return _explosion("explosion_1", 1.5, False)


@snd("explosion_2", "Second explosion seed with different noise and debris.", family="explosion", fade_out=0.25)
def explosion_2():
    return _explosion("explosion_2", 1.5, False)


@snd("explosion_big", "Tanker blast: 68-22 Hz sub with ~1 s decay, longer noise sweep, heavy saturation and debris tail; 2.5 s.", family="explosion", fade_out=0.45)
def explosion_big():
    return _explosion("explosion_big", 2.5, True)


# ------------------------------------------------------------------ transitions
@snd("slowmo_in", "Pitch-dropping whoosh: band noise sweeping 6 kHz to 200 Hz plus a 900-70 Hz sine sweep and a sub thump; 600 ms.", family="whoosh", fade_out=0.1)
def slowmo_in():
    r = _r("slowmo_in")
    D = 0.6
    n = int(D * SR)
    t = np.arange(n) / SR
    fc = 6000.0 * (200 / 6000.0) ** (t / D)
    nz = svf(r.standard_normal(n), fc, 1.6, "bp")
    f = 900.0 * (70 / 900.0) ** (t / D) ** 0.8
    tone = np.sin(phase_of(f)) + 0.3 * np.sin(2 * phase_of(f))
    env = np.minimum(t / 0.03, 1) * (1 - 0.6 * t / D)
    sub = np.sin(phase_of(90 - 40 * t / D)) * np.exp(-t / 0.18)
    return (0.9 * nz / np.std(nz) * 0.3 + 0.45 * tone) * env + 0.6 * sub


@snd("slowmo_out", "Rising whoosh: band noise sweeping 200 Hz to 6 kHz plus an 80-900 Hz sine sweep, quick cut at the peak; 500 ms.", family="whoosh", fade_out=0.015)
def slowmo_out():
    r = _r("slowmo_out")
    D = 0.5
    n = int(D * SR)
    t = np.arange(n) / SR
    fc = 200.0 * (6000 / 200.0) ** (t / D)
    nz = svf(r.standard_normal(n), fc, 1.6, "bp")
    f = 80.0 * (900 / 80.0) ** ((t / D) ** 1.3)
    tone = np.sin(phase_of(f)) + 0.3 * np.sin(2 * phase_of(f))
    env = (t / D) ** 1.5
    return (0.9 * nz / np.std(nz) * 0.3 + 0.4 * tone) * env


@snd("whoosh_pass", "Close vehicle pass: Gaussian-gated band noise whose centre rises then falls, plus a Doppler engine tone gliding 300 to 190 Hz; 400 ms.", family="whoosh", fade_out=0.05)
def whoosh_pass():
    r = _r("whoosh_pass")
    D = 0.4
    n = int(D * SR)
    t = np.arange(n) / SR
    g = np.exp(-(((t - 0.17) / 0.085) ** 2))
    fc = 700 + 2600 * g
    nz = svf(r.standard_normal(n), fc, 1.2, "bp")
    f = 190 + 110 / (1 + np.exp((t - 0.17) / 0.03))
    tone = harm(phase_of(f), 10, 1.2, f0=f)
    return (nz / np.std(nz) * 0.6 + 0.45 * tone) * g


@snd("boost", "Nitro surge: ignition thump, 180 to 1100 Hz saw turbine rising, band noise sweeping 400 Hz to 5 kHz, sub rumble; 800 ms.", family="whoosh", fade_out=0.2, peak_db=-3.0)
def boost():
    r = _r("boost")
    D = 0.8
    n = int(D * SR)
    t = np.arange(n) / SR
    f = 180.0 * (1100 / 180.0) ** (t / D)
    saw = svf(harm(phase_of(f), 16, 1.0, f0=f), 900 + 3500 * t / D, 0.9, "lp")
    nz = svf(r.standard_normal(n), 400.0 * (5000 / 400.0) ** (t / D), 1.1, "bp")
    rum = lp(r.standard_normal(n), 220, 2) * 2.0
    env = np.minimum(t / 0.06, 1) * np.clip((D - t) / 0.25, 0, 1) ** 0.8
    thump = np.sin(phase_of(120 - 70 * np.minimum(t / 0.15, 1))) * np.exp(-t / 0.09)
    y = (0.5 * saw / np.std(saw) * 0.5 + 0.5 * nz / np.std(nz) * 0.45 + 0.25 * rum / np.std(rum)) * env + 0.8 * thump
    return softclip(y, 1.4)


# ------------------------------------------------------------------ crowd
_VOWELS = {"a": ([800, 1200, 2800], [7, 9, 10], [1.0, 0.6, 0.25]),
           "e": ([450, 2000, 2800], [7, 10, 10], [1.0, 0.5, 0.25]),
           "o": ([500, 900, 2700], [7, 9, 10], [1.0, 0.45, 0.2])}


@snd("crowd_panic", "Seven overlapping synthesised voices: glottal saw stacks with rising/falling f0 (330-1000 Hz), vibrato, vowel formant banks (a/e/o) and breath noise; 1.5 s.", family="crowd", fade_out=0.2, peak_db=-3.0)
def crowd_panic():
    r = _r("crowd_panic")
    D = 1.5
    out = zeros(D)
    for v in range(7):
        start = r.uniform(0.0, 0.55)
        d = r.uniform(0.55, 0.95)
        n = int(d * SR)
        t = np.arange(n) / SR
        f_a, f_b = r.uniform(330, 620), r.uniform(620, 1000)
        x = t / d
        f0 = f_a + (f_b - f_a) * np.sin(np.pi * np.clip(x * 1.3, 0, 1) * 0.5) - 0.12 * f_b * np.clip(x - 0.6, 0, 1)
        f0 *= 1 + 0.015 * np.sin(TAU * r.uniform(5.5, 7.5) * t) * np.minimum(t / 0.25, 1)
        src = harm(phase_of(f0), 24, 1.3, f0=f0) + 0.12 * r.standard_normal(n)
        fm, qs, gs = _VOWELS[r.choice(list(_VOWELS))]
        y = formant(src, fm, qs, gs)
        y *= env_gate(n, 0.05, 0.18) * (1 + 0.3 * np.sin(TAU * 4 * t + v))
        y += 0.15 * bp(r.standard_normal(n), 1500, 4500) * env_gate(n, 0.05, 0.18)
        place(out, y / (np.std(y) + 1e-9), start, 0.5 * r.uniform(0.6, 1.0))
    out = bp(out, 180, 6500, 1)
    return softclip(out / np.std(out) * 0.35, 1.2)
