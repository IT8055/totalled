"""Summarise an Unreal CSV profile of one TOTALLED attempt.

Usage: python analyse_csv.py <profile.csv> [more.csv ...]

Capture one with:
  UnrealEditor.exe Totalled.uproject -game ... -TotalledAuto -ExecCmds="csvprofile start"
The file lands in Saved/Profiling/CSV when the game exits.

The attempt is split by the game's own Totalled/Phase stat (2 = drive, 3 = pile-up,
4 and up = tally and results).
"""
import csv
import statistics
import sys

SKIP_FRAMES = 120  # start-up frames
BUDGET_MS = 16.7


def pct(values, p):
    v = sorted(values)
    return v[min(len(v) - 1, int(len(v) * p))]


def load(path):
    rows = list(csv.reader(open(path, encoding="utf-8", errors="ignore")))
    hdr = None
    for r in (rows[0], rows[-2], rows[-1]):
        if "FrameTime" in r:
            hdr = r
    if hdr is None:
        raise SystemExit("no header row found in " + path)
    data = []
    # Columns are appended as stats first appear, so early rows are shorter: pad them.
    n = len(hdr)
    for r in rows:
        if r is hdr or len(r) < 20 or "FrameTime" in r:
            continue
        try:
            vals = [float(x) if x != "" else 0.0 for x in r[:n]]
        except ValueError:
            continue
        data.append(vals + [0.0] * (n - len(vals)))
    return hdr, data[SKIP_FRAMES:]


def report(path):
    hdr, data = load(path)
    ix = {c: i for i, c in enumerate(hdr)}
    ft, gt = ix["FrameTime"], ix["GameThreadTime"]
    phase = ix.get("Totalled/Phase")
    if phase is None:
        raise SystemExit("no Totalled/Phase column: was the capture stopped cleanly?")
    t = 0.0
    times = []
    for d in data:
        t += d[ft] / 1000.0
        times.append(t)
    seg = {"drive": [], "pile-up": [], "tally": []}
    for d in data:
        ph = int(d[phase])
        if ph == 2:
            seg["drive"].append(d)
        elif ph == 3:
            seg["pile-up"].append(d)
        elif ph >= 4:
            seg["tally"].append(d)

    print("=" * 100)
    print(path)
    print("%d frames: drive %.1f s, pile-up %.1f s" % (len(data), sum(d[ft] for d in seg["drive"]) / 1000, sum(d[ft] for d in seg["pile-up"]) / 1000))
    main = ["FrameTime", "GameThreadTime", "RenderThreadTime", "GPUTime"]
    for name, frames in seg.items():
        if not frames:
            continue
        line = "%-8s n=%5d" % (name, len(frames))
        for c in main:
            xs = [d[ix[c]] for d in frames]
            line += " | %s avg %5.2f p99 %6.2f max %6.1f" % (c.replace("Time", "").replace("Thread", ""), statistics.mean(xs), pct(xs, 0.99), max(xs))
        over = [d for d in frames if d[gt] > BUDGET_MS]
        line += " | game>16.7ms: %d (%.1f%%), >33ms: %d" % (len(over), 100.0 * len(over) / len(frames), sum(1 for d in frames if d[gt] > 33.3))
        print(line)

    pile = seg["pile-up"]
    if not pile:
        return
    ex = [c for c in hdr if c.startswith("Exclusive/GameThread/")]
    counters = ("Phase", "Carves", "Explosions", "ActiveCrumbs", "ActiveFx", "CrumbTraces")
    ours = [c for c in hdr if c.startswith("Totalled/") and c.split("/")[-1] not in counters]

    def top(frames, label, cols, n):
        if not frames:
            return
        print("--- %s: game thread avg %.2f ms over %d frames" % (label, statistics.mean(d[gt] for d in frames), len(frames)))
        xs = sorted(((statistics.mean(d[ix[c]] for d in frames), c) for c in cols), reverse=True)[:n]
        print("    " + ", ".join("%s %.2f" % (c.split("/")[-1], v) for v, c in xs))

    counts = [c for c in hdr if c.startswith("Totalled/") and c.split("/")[-1] in counters[1:]]
    if counts:
        print("--- pile-up counters per frame: " + ", ".join("%s avg %.1f max %.0f" % (c.split("/")[-1], statistics.mean(d[ix[c]] for d in pile), max(d[ix[c]] for d in pile)) for c in counts))
    slow = [d for d in pile if d[gt] > BUDGET_MS]
    top(seg["drive"], "drive, engine buckets", ex, 7)
    top(pile, "pile-up, engine buckets", ex, 9)
    top(pile, "pile-up, game code (nested, so they overlap)", ours, 14)
    top(slow, "pile-up frames over 16.7 ms, engine buckets", ex, 7)
    top(slow, "pile-up frames over 16.7 ms, game code", ours, 14)
    print("    wall time in slow frames: %.1f s of %.1f s" % (sum(d[ft] for d in slow) / 1000, sum(d[ft] for d in pile) / 1000))
    worst = sorted(zip((d[gt] for d in data), times, data), key=lambda x: -x[0])[:8]
    for g, tt, d in worst:
        a = sorted(((d[ix[c]], c.split("/")[-1]) for c in ex), reverse=True)[:3]
        b = sorted(((d[ix[c]], c.split("/")[-1]) for c in ours), reverse=True)[:6]
        print("    t=%6.2fs game %6.1f ms : %s || %s" % (tt, g, ", ".join("%s %.1f" % (n, v) for v, n in a), ", ".join("%s %.1f" % (n, v) for v, n in b)))


if __name__ == "__main__":
    if len(sys.argv) < 2:
        raise SystemExit(__doc__)
    for p in sys.argv[1:]:
        report(p)
