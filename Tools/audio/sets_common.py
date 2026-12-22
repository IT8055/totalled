"""Shared plumbing for the alternative sound-effect sets B (MELLOW) and C (RETRO).

Own registries (so set A's SOUNDS table is never touched), the table of set A reference values used for
drop-in checks and level targets, and a few helpers. Nothing here edits dsp.py.
"""
import numpy as np
from dsp import SR, TAU, rng_for

NAMES = ["tally_tick", "tally_coin", "tally_item", "tally_item_big", "bonus_small", "bonus_big", "multiplier_up",
         "reel_spin_loop", "reel_stop", "jackpot", "coin_cascade_loop", "medal_bronze", "medal_silver",
         "medal_gold", "medal_platinum", "new_best", "fail", "ui_move", "ui_select", "ui_back",
         "countdown_beep", "countdown_go", "detonate_ready", "pickup", "engine_loop", "boost", "slowmo_in",
         "slowmo_out"]

# Set A reference, measured from Tools/audio/out (samples, channels, peak dBFS, RMS dBFS, centroid Hz).
ORIG = {
    "tally_tick": (1680, 1, -1.0, -13.28, 1258), "tally_coin": (12000, 1, -1.0, -18.51, 2427),
    "tally_item": (24000, 1, -1.0, -15.70, 1742), "tally_item_big": (43200, 1, -1.0, -15.40, 2700),
    "bonus_small": (19200, 1, -1.0, -14.80, 2107), "bonus_big": (57600, 2, -1.0, -14.45, 1859),
    "multiplier_up": (28800, 1, -1.0, -15.84, 2008), "reel_spin_loop": (48000, 1, -1.2, -15.18, 1531),
    "reel_stop": (14400, 1, -1.0, -15.26, 1167), "jackpot": (192000, 2, -1.0, -16.54, 1004),
    "coin_cascade_loop": (72000, 1, -1.3, -17.59, 6996), "medal_bronze": (48000, 2, -1.0, -16.34, 701),
    "medal_silver": (72000, 2, -1.0, -16.65, 978), "medal_gold": (96000, 2, -1.0, -17.57, 1500),
    "medal_platinum": (120000, 2, -1.0, -16.22, 1435), "new_best": (72000, 2, -1.0, -17.05, 3762),
    "fail": (72000, 1, -1.0, -11.22, 873), "ui_move": (2880, 1, -1.0, -13.37, 1369),
    "ui_select": (7200, 1, -6.0, -12.49, 1863), "ui_back": (7200, 1, -6.0, -12.86, 725),
    "countdown_beep": (9600, 1, -9.0, -10.81, 1046), "countdown_go": (24000, 1, -1.0, -14.27, 2090),
    "detonate_ready": (33600, 1, -1.0, -13.59, 1959), "pickup": (14400, 1, -1.0, -15.66, 2558),
    "engine_loop": (48000, 1, -8.8, -12.55, 236), "boost": (38400, 1, -3.0, -10.29, 1070),
    "slowmo_in": (28800, 1, -1.0, -15.28, 978), "slowmo_out": (24000, 1, -1.0, -18.45, 1551),
}


def make_registry(letter):
    """Return (registry dict, decorator). Same call shape as registry.snd, plus ch= channel count."""
    reg = {}

    def snd(name, how, loop=False, family="misc", fade_out=0.008, fade_in=0.0015, peak_db=-1.0):
        def deco(fn):
            reg[name] = dict(fn=fn, how=how, loop=loop, family=family, fade_out=fade_out, fade_in=fade_in,
                             lufs=None, peak_db=peak_db, ch=ORIG[name][1], letter=letter)
            return fn
        return deco
    return reg, snd


def R(name, letter):
    """Per-sound RNG seeded from the file name plus the set letter (like dsp.rng_for)."""
    return rng_for(f"{name}_{letter}")


def stereoize(x, delay=0.011, mix=0.9):
    """Cheap stereo from mono: right channel is a delayed copy, so the result is genuinely 2-channel."""
    d = int(delay * SR)
    r = np.concatenate([np.zeros(d), x[: len(x) - d]]) * mix
    return np.stack([x, r], axis=1)


def fit_len(x, dur):
    """Pad with silence or trim so the result is exactly dur seconds."""
    n = int(round(dur * SR))
    if x.shape[0] >= n:
        return x[:n]
    pad = np.zeros((n - x.shape[0],) + x.shape[1:])
    return np.concatenate([x, pad], axis=0)
