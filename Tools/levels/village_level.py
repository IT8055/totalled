"""Writes Content/TotalledData/Levels/village.json: MARKET DAY, a country lane into Little Puddleby on market day.

python village_level.py

Level metres, the mini-roundabout at (0, 0). The player drives +X. Left-hand traffic: the eastbound lane is on the
-Y side of the road. Everything is placed from the road's centre line, which is built here as a dense polyline
(the game draws and drives it as given, "smooth": 0), so hedges, lanes and test lines all agree.
"""
import bisect
import json
import math
import os
import random

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.normpath(os.path.join(HERE, "..", "..", "Content", "TotalledData", "Levels", "village.json"))

LANE_W = 3.2
HALF = LANE_W  # one lane each way
OUR = -LANE_W * 0.5  # eastbound lane centre, as a signed offset to the right of travel (+Y on the straight)
ONC = LANE_W * 0.5

rng = random.Random(1907)


def r2(v):
    return round(v, 2)


# ------------------------------------------------------------------------------------------------ road centre line
def fillet_path(ctrl, radius, step):
    """Polyline with every corner replaced by a circular arc, sampled about every `step` metres."""
    pts = [ctrl[0]]
    for i in range(1, len(ctrl) - 1):
        ax, ay = ctrl[i - 1]
        bx, by = ctrl[i]
        cx, cy = ctrl[i + 1]
        d1 = (bx - ax, by - ay)
        d2 = (cx - bx, cy - by)
        l1 = math.hypot(*d1)
        l2 = math.hypot(*d2)
        u1 = (d1[0] / l1, d1[1] / l1)
        u2 = (d2[0] / l2, d2[1] / l2)
        cross = u1[0] * u2[1] - u1[1] * u2[0]
        dot = max(-1.0, min(1.0, u1[0] * u2[0] + u1[1] * u2[1]))
        theta = math.acos(dot)
        if theta < 1e-4:
            pts.append((bx, by))
            continue
        t = radius * math.tan(theta / 2.0)
        p0 = (bx - u1[0] * t, by - u1[1] * t)
        # centre of the arc: to the side the road turns to
        side = 1.0 if cross > 0 else -1.0
        n1 = (-u1[1] * side, u1[0] * side)
        c = (p0[0] + n1[0] * radius, p0[1] + n1[1] * radius)
        a0 = math.atan2(p0[1] - c[1], p0[0] - c[0])
        n = max(2, int(theta * radius / 4.0))
        for k in range(n + 1):
            a = a0 + side * theta * k / n
            pts.append((c[0] + radius * math.cos(a), c[1] + radius * math.sin(a)))
    pts.append(ctrl[-1])
    # resample straights so no segment is longer than step
    out = [pts[0]]
    for p in pts[1:]:
        q = out[-1]
        d = math.hypot(p[0] - q[0], p[1] - q[1])
        k = max(1, int(math.ceil(d / step)))
        for j in range(1, k + 1):
            out.append((q[0] + (p[0] - q[0]) * j / k, q[1] + (p[1] - q[1]) * j / k))
    # drop near duplicates
    clean = [out[0]]
    for p in out[1:]:
        if math.hypot(p[0] - clean[-1][0], p[1] - clean[-1][1]) > 0.5:
            clean.append(p)
    return clean


class Path:
    def __init__(self, pts):
        self.p = pts
        self.cum = [0.0]
        for i in range(1, len(pts)):
            self.cum.append(self.cum[-1] + math.hypot(pts[i][0] - pts[i - 1][0], pts[i][1] - pts[i - 1][1]))
        self.length = self.cum[-1]

    def at(self, s):
        """Point, unit tangent and right normal (+Y on an eastbound straight) at arc length s."""
        s = max(0.0, min(self.length, s))
        lo, hi = 0, len(self.cum) - 1
        while hi - lo > 1:
            mid = (lo + hi) // 2
            if self.cum[mid] <= s:
                lo = mid
            else:
                hi = mid
        seg = self.cum[hi] - self.cum[lo]
        t = (s - self.cum[lo]) / seg if seg > 1e-6 else 0.0
        a, b = self.p[lo], self.p[hi]
        x = a[0] + (b[0] - a[0]) * t
        y = a[1] + (b[1] - a[1]) * t
        tx, ty = (b[0] - a[0]) / max(seg, 1e-6), (b[1] - a[1]) / max(seg, 1e-6)
        return (x, y), (tx, ty), (-ty, tx)

    def off(self, s, lateral):
        (x, y), _, n = self.at(s)
        return (x + n[0] * lateral, y + n[1] * lateral)

    def yaw(self, s):
        _, t, _ = self.at(s)
        return math.degrees(math.atan2(t[1], t[0]))

    def s_at_x(self, x):
        # x only ever grows along this road, so a table of (x, s) every 0.25 m is searched by bisection.
        if not hasattr(self, "_xs"):
            self._ss = [i * 0.25 for i in range(int(self.length / 0.25) + 1)]
            self._xs = [self.at(s)[0][0] for s in self._ss]
        i = bisect.bisect_left(self._xs, x)
        if i <= 0:
            return self._ss[0]
        if i >= len(self._xs):
            return self._ss[-1]
        return self._ss[i] if abs(self._xs[i] - x) < abs(self._xs[i - 1] - x) else self._ss[i - 1]


CTRL = [(-640.0, 40.0), (-480.0, 40.0), (-405.0, 14.0), (-300.0, 14.0), (-222.0, 0.0), (0.0, 0.0), (190.0, 0.0)]
ROAD = Path(fillet_path(CTRL, 150.0, 6.0))
S0 = ROAD.s_at_x(0.0)  # arc length of the junction


def sx(x):
    return ROAD.s_at_x(x)


def lane_line(lateral_fn, s_from, s_to, step=6.0):
    """Points of a driving line: lateral_fn(s) gives the offset from the centre line (negative = eastbound lane)."""
    pts = []
    s = s_from
    while s < s_to:
        pts.append([r2(v) for v in ROAD.off(s, lateral_fn(s))])
        s += step
    pts.append([r2(v) for v in ROAD.off(s_to, lateral_fn(s_to))])
    return pts


def blend(s, a, b, width, va, vb):
    """Smoothly va before s=a, vb between a+width and b-width, va again after b."""
    def ease(t):
        t = max(0.0, min(1.0, t))
        return 0.5 - 0.5 * math.cos(math.pi * t)
    if s <= a or s >= b:
        return va
    k = min(ease((s - a) / width), ease((b - s) / width))
    return va + (vb - va) * k


# ------------------------------------------------------------------------------------------------ level parts
L = {
    "name": "MARKET DAY",
    "subtitle": "Market cross, Little Puddleby",
    "hint": "Get past the tractors. Then go to market.",
    "origin_m": [220, -10],
    "size_m": [880, 330],
    "base": "grass",
    "focus_m": [0, 0],
    "sun": {"pitch": -40, "yaw": 145, "color": [255, 238, 208], "intensity": 7.6, "sky": 1.22, "fog": [176, 200, 222]},
}
paint_under, paint, lines, structures, props, parked, traffic, peds = [], [], [], [], [], [], [], []


def struct(model, x, y, yaw):
    structures.append({"model": model, "pos": [r2(x), r2(y)], "yaw": r2(yaw)})


def prop(model, x, y, yaw=0.0, tint=None):
    e = {"model": model, "pos": [r2(x), r2(y)], "yaw": r2(yaw)}
    if tint:
        e["tint"] = tint
    props.append(e)


def row(models, start, d, face_yaw, gap):
    structures.append({"row": {"models": models, "start": [r2(start[0]), r2(start[1])], "dir": list(d),
                               "face_yaw": face_yaw, "gap_m": gap}})


WIDTH = {"village_cottage_a": 9.0, "village_cottage_b": 7.5, "village_cottage_c": 8.4, "village_pub": 15.0,
         "village_shop": 9.0, "village_barn": 15.9}
DEPTH = {"village_cottage_a": 7.5, "village_cottage_b": 7.5, "village_cottage_c": 7.5, "village_pub": 10.5,
         "village_shop": 8.1, "village_barn": 9.0}
COTS = ["village_cottage_a", "village_cottage_c", "village_cottage_b"]


def cottages(n, seed):
    rr = random.Random(seed)
    out = []
    last = None
    for _ in range(n):
        m = rr.choice([c for c in COTS if c != last])
        out.append(m)
        last = m
    return out


def row_len(models, gap):
    return sum(WIDTH[m] for m in models) + gap * (len(models) - 1)


# ---- ground
# Fields either side of the lane (ploughed and grazing), the farmyard, the brook and the duck pond.
paint_under += [
    {"type": "dirt", "rect": [-630, 52, -515, 150]},
    {"type": "dirt", "rect": [-450, 30, -360, 150]},
    {"type": "dirt", "rect": [-600, -150, -470, 26]},
    {"type": "dirt", "rect": [-300, -150, -240, -10]},
    {"type": "plaza", "rect": [-528, 50, -468, 98]},  # farmyard
]
# The brook, wandering across under the bridge at x = -338.
brook = [(-352, -165), (-346, -100), (-336, -40), (-339, 14), (-334, 60), (-344, 110), (-338, 165)]
for a, b in zip(brook, brook[1:]):
    paint_under.append({"type": "water", "from": list(a), "to": list(b), "width_m": 5.0})
for p in brook[1:-1]:
    paint_under.append({"type": "water", "circle": [p[0], p[1], 2.5]})
paint_under.append({"type": "water", "circle": [-60.0, -52.0, 9.0]})  # duck pond on the green
# Village pavements (the carriageways paint over them), market square, churchyard path.
PAVE = 2.5
paint_under += [
    {"type": "pavement", "rect": [-205, -(HALF + PAVE), 190, HALF + PAVE]},
    {"type": "pavement", "rect": [-(HALF + PAVE), -110, HALF + PAVE, 110]},
    {"type": "plaza", "rect": [-44, -44, -6, -HALF]},
    {"type": "pavement", "rect": [24, -26, 56, -HALF]},
    {"type": "pavement", "rect": [-122, -(HALF + PAVE + 3.7), -44, -HALF]},
]

L["paint_under"] = paint_under
L["roads"] = [
    {"id": "street", "points": [[r2(x), r2(y)] for x, y in ROAD.p], "lanes": 1, "lane_width": LANE_W, "pavement": 0,
     "speed_kmh": 48, "centre": "dash", "yellow_edge": False, "smooth": 0, "overrun": 12},
    {"id": "church", "from": [0, -165], "to": [0, 165], "lanes": 1, "lane_width": LANE_W, "pavement": 0,
     "speed_kmh": 30, "centre": "dash", "yellow_edge": False, "overrun": 6},
]
L["junctions"] = [{"circle": [0, 0, 6.4]}]
# Lay-by on the green side where the low-loader is parked, and parking bays down Church Lane beside the green.
paint += [
    {"type": "shoulder", "rect": [-122, -(HALF + 3.4), -44, -HALF]},
    {"type": "shoulder", "rect": [-(HALF + 2.8), -66, -HALF, -12]},
    # The mini-roundabout's middle is flush (a painted dome, not a kerbed island), so it never stops a car dead.
    {"type": "shoulder", "circle": [0, 0, 1.6]},
]
L["paint"] = paint
# Mini-roundabout ring and give-way lines.
ring = []
for k in range(16):
    a0 = 2 * math.pi * k / 16
    a1 = 2 * math.pi * (k + 1) / 16
    ring.append({"from": [r2(2.0 * math.cos(a0)), r2(2.0 * math.sin(a0))],
                 "to": [r2(2.0 * math.cos(a1)), r2(2.0 * math.sin(a1))], "color": "white", "width": 2})
lines += ring
for (a, b) in (((-6.6, -HALF + 0.2), (-6.6, -0.2)), ((6.6, 0.2), (6.6, HALF - 0.2)),
               ((0.2, -6.6), (HALF - 0.2, -6.6)), ((-HALF + 0.2, 6.6), (-0.2, 6.6))):
    lines.append({"from": list(a), "to": list(b), "color": "white", "width": 2, "dash": [4, 3]})
L["lines"] = lines

# ---- hedgerows, walls and the bridge along the approach
VERGE = 1.3
HEDGE_OFF = HALF + VERGE + 0.75
WALL_OFF = HALF + VERGE + 0.3
BRIDGE_X = -338.0
s_bridge = sx(BRIDGE_X)
s_village = sx(-205.0)
gaps = [(sx(-505.0), 9.0, +1), (sx(-432.0), 7.0, -1), (sx(-280.0), 7.0, +1), (sx(-560.0), 7.0, -1)]  # field gates


def in_gap(s, side):
    for gs, w, gside in gaps:
        if gside == side and abs(s - gs) < w * 0.5 + 10.05:
            return True
    return False


SEG = 20.1
for side in (-1, +1):
    s = 4.0
    k = 0
    while s + SEG < s_village:
        mid = s + SEG * 0.5
        if abs(mid - s_bridge) < 10.05 + 8.0 + 3.0:
            s += SEG
            continue
        if in_gap(mid, side):
            s += SEG
            continue
        wall = (sx(-470.0) < mid < sx(-395.0)) or (s_bridge - 70.0 < mid < s_bridge + 40.0)
        off = (WALL_OFF if wall else HEDGE_OFF) * side
        x, y = ROAD.off(mid, off)
        struct("village_wall" if wall else "village_hedge", x, y, ROAD.yaw(mid) + 90.0)
        k += 1
        s += SEG + 0.15
for side in (-1, +1):
    x, y = ROAD.off(s_bridge, side * (HALF + 0.12 + 0.45))
    struct("village_bridge_parapet", x, y, ROAD.yaw(s_bridge) + 90.0)

# Field gates in the gaps, with a churn stand by the farm gate.
for gs, w, side in gaps:
    x, y = ROAD.off(gs, side * (HEDGE_OFF + 0.4))
    prop("village_field_gate", x, y, ROAD.yaw(gs) + 90.0)
x, y = ROAD.off(sx(-492.0), HEDGE_OFF + 1.0)
prop("village_milk_churns", x, y, 0)

# The farm: barn and a second barn across the lane, bales in the yard and the fields.
struct("village_barn", -498.0, 84.0, -90.0)
struct("village_barn", -420.0, -36.0, 90.0)
for i, (bx, by) in enumerate([(-520, 60), (-517, 63), (-475, 60), (-479, 64), (-472, 66)]):
    prop("village_hay_bale", bx, by, 90.0 * (i % 2))
for (bx, by) in [(-430, -20), (-405, -22)]:
    prop("village_straw_stack", bx, by, 0.0)
rb = random.Random(5)
for _ in range(16):
    bx = rb.uniform(-600, -480)
    by = rb.uniform(-130, -10)
    prop("village_hay_bale", bx, by, rb.choice([0, 90, 45]))
for _ in range(10):
    bx = rb.uniform(-440, -370)
    by = rb.uniform(45, 140)
    prop("village_hay_bale", bx, by, rb.choice([0, 90, 30]))
# Oaks along the hedgerows, set well back from the lane.
s = 40.0
side = 1
while s < s_village - 20:
    if abs(s - s_bridge) > 25 and not in_gap(s, side):
        x, y = ROAD.off(s, side * (HEDGE_OFF + 4.5 + rb.uniform(0, 3)))
        prop("village_oak", x, y, rb.uniform(0, 360))
    s += rb.uniform(28, 42)
    side = -side
# Ducks on the brook either side of the bridge, and on the pond.
for (dx, dy) in [(-337.5, -18), (-336.5, -30), (-338.5, 34), (-60, -50), (-57, -55), (-63, -54), (-58, -48)]:
    prop("village_duck", dx, dy, rb.uniform(0, 360))
# Approach signs: speed limit at the village edge, a fingerpost at the farm.
x, y = ROAD.off(sx(-212.0), -(HALF + 1.0))
prop("road_sign_speed", x, y, ROAD.yaw(sx(-212.0)) + 180.0)
x, y = ROAD.off(sx(-216.0), HALF + 1.0)
prop("road_sign_speed", x, y, ROAD.yaw(sx(-216.0)))
x, y = ROAD.off(sx(-512.0), -(HEDGE_OFF + 1.4))
prop("village_signpost", x, y, 0)

# ---- the village street, west of the junction
FAC = HALF + PAVE + 1.0  # facade line: one metre of front garden behind the pavement
south_west = cottages(9, 11)
row(south_west, (-200.0, -FAC), (1, 0), 90, 2.6)
north_west = cottages(16, 12)
while row_len(north_west, 2.4) > 178:
    north_west.pop()
row(north_west, (-200.0, FAC), (1, 0), -90, 2.4)
struct("village_shop", -13.6, FAC + DEPTH["village_shop"] * 0.5, -90)
# east of the junction
struct("village_cottage_c", 12.6, -(FAC + 3.75), 90)
struct("village_church", 40.0, -(FAC + 6.0 + 5.55), 90)
row(cottages(9, 13), (58.0, -FAC), (1, 0), 90, 3.0)
struct("village_pub", 16.0, FAC + DEPTH["village_pub"] * 0.5, -90)
row(cottages(11, 14), (27.0, FAC), (1, 0), -90, 2.5)
# Church Lane (-Y arm) east side, and both sides beyond the green
row(cottages(5, 15), (FAC, -16.0), (0, -1), 180, 3.0)
row(cottages(4, 16), (-FAC, -74.0), (0, -1), 0, 3.0)
row(cottages(3, 17), (FAC, -78.0), (0, -1), 180, 3.0)
# Mill Lane (+Y arm)
row(cottages(6, 18), (FAC, 22.0), (0, 1), 180, 3.0)
row(cottages(6, 19), (-FAC, 18.0), (0, 1), 0, 3.0)

# ---- the green and the market
struct("village_cross", -18.0, -19.0, 0)
for (ox, oy) in [(-74, -20), (-86, -46), (-40, -64), (-78, -70), (-24, -78)]:
    prop("village_oak", ox, oy, rb.uniform(0, 360))
stalls = ["village_stall_veg", "village_stall_cake", "market_stall"]
k = 0
# A row facing the street, a row facing Church Lane, and a back row facing the cross.
for x in (-41.0, -36.0, -31.0, -26.0):
    prop(stalls[k % 3], x, -8.4, -90.0)
    k += 1
for y in (-27.0, -32.0, -37.0):
    prop(stalls[k % 3], -9.0, y, 180.0)
    k += 1
for x in (-38.0, -32.0, -26.0):
    prop(stalls[k % 3], x, -36.0, 90.0)
    k += 1
for (cx, cy) in [(-28.5, -11.5), (-40.5, -11.2), (-12.5, -40.0), (-16.5, -40.2), (-35.0, -33.0), (-29.0, -33.2), (-23.0, -11.3)]:
    prop("crate_stack", cx, cy, rb.uniform(0, 90))
for x in range(-64, -8, 7):
    prop("bunting_pole", x + 0.5, HALF + PAVE - 0.35, 0)
prop("bench", -24.0, -26.0, 0)
prop("bench", -12.5, -14.5, 90)
prop("flower_bed", -18.0, -29.5, 0)
prop("village_pub_sign", 7.4, FAC + 0.3, -90)
prop("phone_box", -7.2, 5.0, 0)
prop("post_box", -19.6, 5.25, 0)
prop("bench", -24.0, 5.3, 90)
prop("bus_shelter", -138.0, -(HALF + PAVE * 0.62), 90)
prop("bus_stop_sign", -132.0, -(HALF + 0.5), 0)
prop("bus_stop_sign", 70.0, HALF + 0.5, 0)
prop("village_signpost", -6.4, -6.4, 45)
prop("village_signpost", 6.4, 6.4, 225)
for (gx, gy, gyaw) in [(-7.6, -4.6, 0), (7.6, 4.6, 180), (4.6, -7.6, 90), (-4.6, 7.6, -90)]:
    prop("road_sign_roundabout", gx, gy, gyaw)
# Street furniture along the village street.
for x in range(-196, -126, 24):  # none along the lay-by, where the ramp run-in is
    prop("lamp_post", x, -(HALF + 0.5), 90)
for x in range(-188, -30, 24):
    prop("lamp_post", x, HALF + 0.5, -90)
for x in range(20, 186, 26):
    prop("lamp_post", x, -(HALF + 0.5), 90)
    prop("lamp_post", x + 13, HALF + 0.5, -90)
for x in (-170, -140, -110, 40, 96, 150):
    prop("litter_bin", x, HALF + 0.9, 0)
for (x, y) in [(-150, -(HALF + 0.9)), (-60, -(HALF + 3.6)), (100, -(HALF + 0.9))]:
    prop("litter_bin", x, y, 0)
for x in (-166, -118, -70, 110, 160):
    prop("planter_tree", x, HALF + PAVE - 0.6, 0)
for y in (-70, -80, -90):
    prop("lamp_post", HALF + 0.5, y, 180)
for y in (24, 48, 72):
    prop("lamp_post", -(HALF + 0.5), y, 0)

# ---- more dressing: the fields after haymaking, trees, and the village's back gardens
ROAD_PTS = [ROAD.at(s)[0] for s in range(0, int(ROAD.length), 3)]


def clear_of_road(x, y, d):
    return all((x - px) ** 2 + (y - py) ** 2 > d * d for px, py in ROAD_PTS)


def clear_of(x, y, spots, d):
    return all((x - sx_) ** 2 + (y - sy_) ** 2 > d * d for sx_, sy_ in spots)


FARM_SPOTS = [(-498.0, 84.0), (-420.0, -36.0)]
placed = []
rf = random.Random(41)
tries = 0
while len(placed) < 70 and tries < 5000:
    tries += 1
    x, y = rf.uniform(-640.0, -222.0), rf.uniform(-150.0, 140.0)
    if abs(x - BRIDGE_X) < 9.0 or not clear_of_road(x, y, 11.0) or not clear_of(x, y, FARM_SPOTS, 16.0):
        continue
    if not clear_of(x, y, placed, 7.0):
        continue
    placed.append((x, y))
    if len(placed) % 7 == 0:
        prop("village_straw_stack", x, y, rf.choice([0.0, 90.0]))
    elif len(placed) % 5 == 0:
        prop("village_oak", x, y, rf.uniform(0, 360))
    else:
        prop("village_hay_bale", x, y, rf.choice([0.0, 90.0, 30.0, 60.0]))
# The fields beyond the gardens east of the village.
placed = []
tries = 0
while len(placed) < 40 and tries < 5000:
    tries += 1
    x, y = rf.uniform(64.0, 205.0), rf.choice([-1.0, 1.0]) * rf.uniform(34.0, 150.0)
    if not clear_of(x, y, placed, 8.0):
        continue
    placed.append((x, y))
    prop("village_oak" if len(placed) % 4 == 0 else "village_hay_bale", x, y, rf.choice([0.0, 90.0, 45.0]))
# Ducks about the pond and down the brook.
for k in range(8):
    a = k * 0.785 + 0.3
    prop("village_duck", -60.0 + 5.5 * math.cos(a), -52.0 + 5.5 * math.sin(a), rf.uniform(0, 360))
for dy in (-60.0, -75.0, 52.0, 70.0, 95.0):
    prop("village_duck", BRIDGE_X + rf.uniform(-1.0, 1.0), dy, rf.uniform(0, 360))
# Back gardens behind the cottage rows on the high street: a tree or a flower bed in each, a bench now and then.
for x in range(-196, -30, 9):
    for side in (-1, +1):
        if side < 0 and x > -110:
            continue  # the green and the market square
        gy = side * (FAC + 13.0 + rf.uniform(0.0, 3.0))
        pick = rf.random()
        prop("planter_tree" if pick < 0.45 else ("flower_bed" if pick < 0.85 else "bench"), x + rf.uniform(-2, 2), gy,
             rf.choice([0.0, 90.0]))
for x in range(64, 186, 10):
    prop("planter_tree" if (x // 10) % 2 else "flower_bed", x, -(FAC + 13.0), 0.0)
    prop("flower_bed" if (x // 10) % 2 else "planter_tree", x - 30.0, FAC + 13.5, 0.0)
# Bunting on along the east street for market day, and flowers either side of the church.
for x in range(10, 64, 7):
    prop("bunting_pole", x + 0.5, HALF + PAVE - 0.35, 0)
for (cx, cy) in [(22.5, -18.0), (57.5, -18.0)]:
    prop("flower_bed", cx, cy, 0.0)
    prop("litter_bin", HALF + 0.9, y + 6, 0)

# ---- the jump ramp: a farm low-loader parked in the lay-by with its ramps down
# Angled a touch in towards the street. An ordinary jump comes down in the roundabout, among the crossing traffic,
# and goes on into the cars stopped beyond it; a slow one lands short and ploughs in; the longest there is (off the
# last pad) comes down on the stopped cars and the lorry, still inside the crash zone.
RAMP_TOE = (-58.0, -(HALF + 1.8))
RAMP_YAW = 2.5
L["ramps"] = [{
    "pos": [RAMP_TOE[0], r2(RAMP_TOE[1])], "yaw": RAMP_YAW, "length_m": 12.0, "height_m": 1.1, "width_m": 3.0, "toe_m": 3.0,
    "back_m": 0.0, "model": "village_ramp_lowloader", "clear_m": [45, 2.2, 66, 2.2],
    "dressing": [
        {"model": "village_hay_bale", "pos": [RAMP_TOE[0] + 14.5, r2(RAMP_TOE[1] - 3.6)], "yaw": 90},
        {"model": "village_straw_stack", "pos": [RAMP_TOE[0] - 6.0, r2(RAMP_TOE[1] - 3.4)], "yaw": 0},
    ],
}]

# ---- parked cars down Church Lane beside the green, and the delivery lorry outside the shop
park_models = ["hatchback", "estate", "saloon", "suv", "pickup", "hatchback", "estate", "van"]
y = -15.0
for i, m in enumerate(park_models):
    parked.append({"model": m, "pos": [-(HALF + 1.3), r2(y)], "yaw": 90.0 if i % 2 else -90.0})
    y -= 6.2
parked.append({"model": "truck_rigid", "pos": [36.0, OUR], "yaw": 0.0})
parked.append({"model": "pickup", "pos": [-150.0, -(HALF + 1.4)], "yaw": 0.0})
# A delivery van left in the lane outside the first cottages: round it on the wrong side.
parked.append({"model": "van", "pos": [-182.0, r2(OUR - 0.3)], "yaw": 0.0})

# ---- traffic
lanes_ref = {}


def spawn(lane, model, s, speed=None, tint=None, jackpot=False, t=None):
    e = {"lane": lane, "model": model}
    if t is not None:
        e["t"] = t
    else:
        e["s_m"] = r2(s)
    if speed is not None:
        e["speed_kmh"] = speed
    if tint:
        e["tint"] = tint
    if jackpot:
        e["jackpot"] = True
    traffic.append(e)


def queue(lane, head_s, models, gap=1.4):
    """Explicit queue: front bumper of the first at head_s."""
    s = head_s
    for m in models:
        ln = approx_len(m)
        lead = 4.0 if "+" in m else ln
        spawn(lane, m, s - lead * 0.5, speed=0)
        s -= ln + gap


def approx_len(m):
    if m.startswith("farm_tractor+"):
        return 4.2 + 6.0
    if m.startswith("truck_cab+"):
        return 6.0 + 0.6 + 11.6
    if m in ("bus_single", "bus_double", "coach"):
        return 11.5
    if m == "truck_rigid":
        return 7.6
    if m in ("van", "ice_cream_van", "pickup"):
        return 5.6
    if m in ("motorbike", "scooter"):
        return 2.2
    if m == "farm_tractor":
        return 4.2
    return 4.7


GREEN_BUS = [46, 128, 70]
CHURCH_LEN = 330.0  # church road lanes: -165 .. 165
# Church Lane queue waiting to join the roundabout from the green side (heading +Y on x = +1.6).
queue("church_f0", CHURCH_LEN * 0.5 - 6.9, [
    "farm_tractor+farm_trailer", "coach", "hatchback", "farm_tractor", "van", "estate", "suv", "bus_single"])
# Westbound queue on the far side of the roundabout (heading -X on y = +1.6).
STREET_LEN = ROAD.length
queue("street_b0", (STREET_LEN - S0) - 6.9, [
    "bus_single", "truck_cab+trailer_tanker", "hatchback", "coach", "van", "farm_tractor+farm_trailer",
    "saloon", "estate", "ice_cream_van", "hatchback"])
# Eastbound, just past the roundabout: cars stopped behind the delivery lorry unloading outside the pub. Whatever the
# coupe does at the roundabout, it ends up in the back of these, beside the tanker.
queue("street_f0", ROAD.s_at_x(36.0 - 3.8 - 1.4), ["ice_cream_van", "hatchback", "estate"])
# Market-day convoy crawling down Mill Lane, across the roundabout and up Church Lane (heading -Y on x = -1.6).
# Nothing as wide as a coach or bus in it: Church Lane is narrow and it passes the queue's coach and bus.
convoy = ["van", "hatchback", "farm_tractor+farm_trailer", "estate", "ice_cream_van", "suv", "motorbike", "saloon",
          "van", "hatchback", "farm_tractor", "pickup", "estate", "estate", "van", "saloon",
          "farm_tractor+farm_trailer", "hatchback", "suv", "estate", "van", "hatchback", "motorbike", "saloon"]
# Spaced as it comes, then slid along so an SUV is across the eastbound lane just as the unattended coupe gets there
# (at about T_JUNCTION, level seconds): something light to smash through, so the wreck carries on into the queues.
CONVOY_KMH = 18
T_JUNCTION = 16.6
conv = []
s = 300.0
for i, m in enumerate(convoy):
    ln = approx_len(m)
    lead = 4.0 if "+" in m else ln
    conv.append((m, s - lead * 0.5))
    s -= ln + 4.6 + (i * 7 % 5) * 0.6
target_s = conv[18][1]  # the SUV behind the second tractor and trailer
assert conv[18][0] == "suv"
want = (CHURCH_LEN * 0.5 - OUR) - CONVOY_KMH / 3.6 * T_JUNCTION  # its middle at y = -1.6 then
for m, cs in conv:
    spawn("church_b0", m, cs + (want - target_s), speed=CONVOY_KMH, tint=GREEN_BUS if m == "bus_single" else None)
L["signals"] = [
    {"lanes": ["church_f0"], "stop_at": [1.6, -6.9], "cycle": 400, "green": [[300, 390]]},
    {"lanes": ["street_b0"], "stop_at": [6.9, 1.6], "cycle": 400, "green": [[300, 390]]},
]
# The gold one: the tractor at the head of the Church Lane queue.
for e in traffic:
    if e["lane"] == "church_f0" and e["model"].startswith("farm_tractor+"):
        e["jackpot"] = True
        break

# Approach traffic: slow farm traffic in the eastbound lane to get round, oncoming traffic to dodge.
# Where the unattended coupe is when it drives test_line flat out (measured with -TotalledPosLog, without screenshots:
# their slow frames hold the physics back against level time): level seconds, x.
PLAYER_T = [(0.0, -605.0), (3.32, -604.9), (3.83, -592.8), (4.33, -576.4), (4.84, -556.1), (5.34, -532.8),
            (5.85, -506.4), (6.36, -478.7), (6.86, -451.0), (7.36, -423.3), (7.87, -396.0), (8.37, -368.2),
            (8.87, -340.7), (9.29, -318.1), (9.79, -291.0), (10.29, -268.4), (10.8, -241.9), (11.3, -215.4),
            (11.81, -188.6), (12.32, -165.0), (12.82, -138.5), (13.32, -111.8), (13.83, -85.1), (14.33, -62.8),
            (14.83, -36.3), (15.34, -9.6), (15.83, 16.0)]


def player_x(t):
    for (t0, x0), (t1, x1) in zip(PLAYER_T, PLAYER_T[1:]):
        if t0 <= t <= t1:
            return x0 + (x1 - x0) * (t - t0) / (t1 - t0)
    return PLAYER_T[-1][1]


# Overtaking zones on test_line (x ranges, in the oncoming lane). Slow traffic sits in the middle of the first three
# when the coupe gets there, and a parked van in the last; the oncoming traffic is kept clear of them.
ZONES = [(-532.0, -498.0), (-428.0, -390.0), (-304.0, -256.0), (-200.0, -172.0)]
ZONE_S = [(sx(a), sx(b)) for a, b in ZONES]
EASE = 18.0
# test_line stays out from the bus to past the van rather than tucking in between: a slow lorry or coach reaches the
# bus later, further on, and needs the room.
TEST_S = ZONE_S[:2] + [(ZONE_S[2][0], ZONE_S[3][1])]


def test_lateral(s):
    for a, b in TEST_S:
        if a - EASE < s < b + EASE:
            return blend(s, a - EASE, b + EASE, EASE, OUR, ONC)
    return OUR


KMH = 1.0 / 3.6


def player_t(x):
    for (t0, x0), (t1, x1) in zip(PLAYER_T, PLAYER_T[1:]):
        if x0 <= x <= x1 and x1 > x0:
            return t0 + (t1 - t0) * (x - x0) / (x1 - x0)
    return PLAYER_T[-1][0]


# Slow traffic in the eastbound lane, one group per overtaking zone: the group's middle is level with the coupe
# when the coupe is in the middle of the zone. (models front to back, speed km/h, gap between them in metres, and how
# far ahead of the coupe the group's middle should be then: the driver is slow to pull out, so a long, quick group
# that it closes on slowly wants to be a little further on)
GROUPS = [
    (["farm_tractor", "hatchback"], 25, 2.4, 0.0),
    (["farm_tractor+farm_trailer", "estate"], 25, 2.4, 0.0),
    (["bus_single", "van"], 40, 3.0, 4.0),
]
APPROACH_SLOW = []
for (za, zb), (models, v, gap, bias) in zip(ZONES, GROUPS):
    mid = 0.5 * (za + zb)
    tm = player_t(mid)
    total = sum(approx_len(m) for m in models) + gap * (len(models) - 1)
    front = mid + bias + total * 0.5 - v * KMH * tm  # front of the group at t = 0
    for m in models:
        ln = approx_len(m)
        lead = 4.2 if "+" in m else ln
        APPROACH_SLOW.append((m, v, front - lead * 0.5))
        front -= ln + gap
for m, v, x0 in APPROACH_SLOW:
    spawn("street_f0", m, sx(x0), speed=v, tint=GREEN_BUS if m == "bus_single" else None)

# ---- boost pads: in the oncoming lane, where test_line stays home
PADS_X = [-461.0, -345.0, -128.0]
L["boost_pads"] = []
for px in PADS_X:
    ps = sx(px)
    x, y = ROAD.off(ps, ONC)
    L["boost_pads"].append({"pos": [r2(x), r2(y)], "yaw": r2(ROAD.yaw(ps)), "length": 14, "width": 3.0})

# pad_line stays out on the wrong side from the first tractor all the way into the high street, over the pads between
# the farm traffic (the second is on the bridge) and the third outside the shops, then goes home for the square.
# (At pad speed the driver is too slow to tuck in and pull out again between them.)
PAD_SPANS = [(sx(-468.0), sx(-121.0))]


def pad_lateral(s):
    v = test_lateral(s)
    for a, b in PAD_SPANS:
        if a - EASE * 1.2 < s < b + EASE * 1.2:
            v = max(v, blend(s, a - EASE * 1.2, b + EASE * 1.2, EASE, OUR, ONC))
    return v


def pad_x(t):
    """Rough pad_line timing: as test_line up to the first pad, then about 160 mph."""
    x = player_x(t)
    t1 = player_t(PADS_X[0])
    return x if t <= t1 else PADS_X[0] + 72.0 * (t - t1)


# Oncoming: candidates every so often along the approach; any that would meet the coupe on test_line or pad_line
# while it is out on the wrong side are left out.
onc_models = ["hatchback", "estate", "van", "saloon", "motorbike", "suv", "pickup", "hatchback", "coach",
              "estate", "farm_tractor", "saloon", "van", "hatchback", "motorbike", "estate", "pickup", "suv"]
cands = []
x = -585.0
i = 0
rc = random.Random(77)
while x < -14.0:
    cands.append((onc_models[i % len(onc_models)], 45 if onc_models[i % len(onc_models)] != "farm_tractor" else 26, x))
    x += rc.uniform(11.0, 20.0)
    i += 1


def onc_conflict(m, v, x0):
    half = approx_len(m) * 0.5
    for where, lateral, margin in ((player_x, test_lateral, 0.0), (pad_x, pad_lateral, 3.0)):
        t = 3.0
        while t < 17.0:
            xp = where(t)
            lat = lateral(sx(xp))
            xo = x0 - v * KMH * t
            if lat > -0.6 and xo > xp - half - 3.0 - margin and xo - xp < 16.0 + half + margin * 2:
                return True
            t += 0.02
    return False


APPROACH_ONC = []
for m, v, x0 in cands:
    if not onc_conflict(m, v, x0) and all(abs(x0 - o[2]) > 14.0 for o in APPROACH_ONC):
        APPROACH_ONC.append((m, v, x0))
for m, v, x0 in APPROACH_ONC:
    spawn("street_b0", m, STREET_LEN - sx(x0), speed=v)

# The slow ones must never be in the coupe's way while it is back in its own lane.
for m, v, x0 in APPROACH_SLOW:
    t = 3.0
    while t < 16.0:
        xp = player_x(t)
        if test_lateral(sx(xp)) < 0.6 and abs(x0 + v * KMH * t - xp) < approx_len(m) * 0.5 + 6.0:
            print("WARNING: test_line runs into", m, "at t=%.2f x=%.1f" % (t, xp))
            break
        t += 0.02


RAMP_Y = RAMP_TOE[1]


def ramp_lateral(s):
    """test_line until it is out round the parked van, then one long sweep from the wrong side of the street into the
    lay-by to line up with the ramp (no tucking in between, which leaves the driver weaving on the run-in), then on
    along the ramp's heading. The street is straight along y = 0 here, so the lateral offset is the y coordinate."""
    a = sx(ZONES[3][1])
    b = sx(-82.0)
    if s <= a:
        return test_lateral(s)
    if s >= b:
        x = ROAD.at(s)[0][0]
        return min(OUR, RAMP_Y + math.tan(math.radians(RAMP_YAW)) * max(0.0, x - RAMP_TOE[0]))
    t = (s - a) / (b - a)
    return ONC + (RAMP_Y - ONC) * (0.5 - 0.5 * math.cos(math.pi * t))


# ---- driving lines
s_start = sx(-605.0)
s_end = sx(60.0)
L["lanes"] = [
    {"id": "test_line", "speed_kmh": 200, "points": lane_line(test_lateral, s_start, s_end)},
    {"id": "pad_line", "speed_kmh": 200, "auto_only": True, "points": lane_line(pad_lateral, s_start, s_end)},
    {"id": "ramp_line", "speed_kmh": 200, "auto_only": True, "points": lane_line(ramp_lateral, s_start, s_end)},
]
if os.environ.get("VILLAGE_FAST_RAMP"):
    # Testing only (never in the shipped file): both farm-traffic pads, then the ramp, for the longest jump there is.
    L["lanes"].append({"id": "fast_ramp", "speed_kmh": 200, "auto_only": True, "points": lane_line(
        lambda s: pad_lateral(s) if s <= sx(ZONES[3][1]) else ramp_lateral(s), s_start, s_end)})
# ---- pedestrians (pavements and the market square only)
PW = HALF + PAVE * 0.5
pg = [
    ([(-198, -PW), (-150, -PW)], 4), ([(-145, -PW), (-125, -PW)], 3), ([(-120, -(HALF + 4.8)), (-46, -(HALF + 4.8))], 4),
    ([(-198, PW), (-140, PW)], 5), ([(-135, PW), (-75, PW)], 5), ([(-70, PW), (-10, PW)], 6),
    ([(10, PW), (70, PW)], 5), ([(75, PW), (180, PW)], 5),
    ([(10, -PW), (24, -PW)], 2), ([(56, -PW), (180, -PW)], 6),
    ([(PW, -12), (PW, -100)], 5), ([(-PW, 12), (-PW, 100)], 5), ([(PW, 12), (PW, 100)], 5),
    ([(100, PW), (180, PW)], 4), ([(110, -PW), (178, -PW)], 4),
    ([(-PW, -68), (-PW, -100)], 2),
    ([(-43, -12), (-11.5, -12), (-11.5, -24), (-25, -26), (-43, -26), (-43, -12)], 9),
    ([(-43, -41), (-13, -41)], 4),
    ([(26, -9.5), (54, -9.5)], 3),
]
for i, (pts, n) in enumerate(pg):
    slow = i >= len(pg) - 3
    peds.append({"points": [[r2(a), r2(b)] for a, b in pts], "count": n, "seed": 100 + i,
                 "speed": [0.7, 1.2] if slow else [1.0, 1.5]})

# ---- the rest
x, y = ROAD.off(s_start, OUR)
L.update({
    "structures": structures, "props": props, "parked": parked, "traffic": traffic, "peds": peds,
    "player": {"pos": [r2(x), r2(y)], "yaw": r2(ROAD.yaw(s_start)), "speed_kmh": 70, "model": "player_coupe",
               "tint": [232, 44, 52]},
    "rules": {"run_time": 26, "pileup_time": 15, "detonate_at": 8, "sight_m": 22, "reaction_s": 0.8},
    "targets": {"bronze": 8600000, "silver": 17200000, "gold": 28700000, "platinum": 45900000},
    "bonuses": [
        {"type": "destroy_structure", "label": "MARKET CROSSED", "model": "village_cross", "fraction": 0.25, "value": 150000},
        {"type": "destroy_structure", "label": "LAST ORDERS", "model": "village_pub", "fraction": 0.06, "value": 120000},
        {"type": "wreck_vehicle", "label": "MUCK SPREADER", "model": "farm_tractor", "count": 2, "value": 80000},
        {"type": "hit_all", "label": "MARKET DAY", "targets": ["farm_trailer", "bus_single", "coach"], "value": 80000},
        {"type": "near_misses", "label": "COUNTRY LANE WEAVE", "count": 4, "value": 80000},
        {"type": "collect_all", "label": "TOKEN HOARDER", "value": 120000},
    ],
    "pickups": [
        {"type": "wreck_mult", "pos": [17.0, -4.8, 2.5]},
        {"type": "wreck_mult", "pos": [-14.0, -4.6, 2.5]},
    ],
})

# ---- backdrop
# Scenery round the village (see Source/Totalled/Game/TotalledBackdropDef.h): hedged fields, woods and copses, farms,
# more houses behind the village's own rows, the lanes carrying on, a neighbouring village with its spire, pylons, a
# water tower, and hills and a tree line on the horizon. Plain blocks, generated in the game and kept clear of the
# lanes, the level's own buildings and props and every scripted path.
L["backdrop"] = {
    "seed": 51,
    "keep_out": [
        {"circle": [0, 0, 40]},             # the market cross and the crash
        {"rect": [-125, -100, -4, -4]},     # the green and the market square
    ],
    "streets": [
        {"from": [-640, 40], "to": [-2000, 40], "width_m": 6.4, "pavement_m": 0},
        {"from": [190, 0], "to": [2000, 0], "width_m": 6.4, "pavement_m": 1.5},
        {"from": [0, 165], "to": [0, 1500], "width_m": 6.4, "pavement_m": 0},
        {"from": [0, -165], "to": [0, -1500], "width_m": 6.4, "pavement_m": 0},
        {"from": [1150, -900], "to": [1150, 900], "width_m": 6, "pavement_m": 1.5},
    ],
    "zones": [
        # More of Little Puddleby behind its own rows.
        {"rect": [-210, 32, -10, 260], "style": "houses", "palette": "brick", "density": 0.8, "seed": 1},
        {"rect": [10, 160, 240, 300], "style": "houses", "palette": "rural", "density": 0.8, "seed": 2},
        {"rect": [-210, -170, -128, -30], "style": "houses", "palette": "brick", "density": 0.8, "seed": 3},
        {"rect": [60, -320, 260, -165], "style": "houses", "palette": "rural", "density": 0.8, "seed": 4},
        {"rect": [-126, -330, -10, -104], "style": "houses", "palette": "rural", "density": 0.85, "seed": 20},
        {"rect": [64, 26, 260, 158], "style": "houses", "palette": "rural", "density": 0.8, "seed": 21},
        {"rect": [64, -163, 260, -26], "style": "houses", "palette": "brick", "density": 0.8, "seed": 22},
        # Houses strung out along the lane in from the fields, and a new estate beyond the village's back gardens.
        {"rect": [-440, 40, -214, 170], "style": "houses", "palette": "rural", "density": 0.7, "seed": 23},
        {"rect": [-430, -170, -214, -22], "style": "houses", "palette": "rural", "density": 0.7, "seed": 24},
        {"rect": [-440, 176, -214, 320], "style": "terraces", "palette": "brick", "height_m": [6, 9], "density": 0.8, "seed": 25},
        {"rect": [-210, -320, -132, -176], "style": "terraces", "palette": "brick", "height_m": [6, 9], "density": 0.8, "seed": 26},
        # The next village along the lane, round its own crossroads.
        {"rect": [1000, -260, 1400, 220], "style": "houses", "palette": "rural", "density": 0.85, "seed": 5},
        # Woods and copses.
        {"circle": [-700, 470, 110], "style": "woodland", "spacing_m": 13, "seed": 6},
        {"circle": [-1150, -520, 140], "style": "woodland", "spacing_m": 14, "seed": 7},
        {"circle": [620, -650, 120], "style": "woodland", "spacing_m": 13, "seed": 8},
        {"circle": [700, 560, 140], "style": "woodland", "spacing_m": 13, "seed": 9},
        {"circle": [-380, -700, 90], "style": "woodland", "spacing_m": 12, "seed": 10},
        {"circle": [260, 820, 100], "style": "woodland", "spacing_m": 13, "seed": 11},
        {"circle": [-1600, 200, 160], "style": "woodland", "spacing_m": 16, "seed": 12},
        # Copses along the lane, then fields everywhere else, the level's own bare grass included, with the odd farm.
        {"circle": [-560, 110, 45], "style": "woodland", "spacing_m": 9, "seed": 27},
        {"circle": [-520, -70, 50], "style": "woodland", "spacing_m": 9, "seed": 28},
        {"rect": [-840, -320, -215, 330], "style": "fields", "density": 0.5, "block_m": [70, 150], "seed": 13},
        {"rect": [-2000, 330, 2000, 1500], "style": "fields", "density": 0.6, "seed": 14},
        {"rect": [-2000, -1500, 2000, -320], "style": "fields", "density": 0.6, "seed": 15},
        {"rect": [-2000, -320, -840, 330], "style": "fields", "density": 0.6, "seed": 16},
        {"rect": [260, -320, 2000, 330], "style": "fields", "density": 0.6, "seed": 17},
    ],
    "pieces": [
        {"type": "church", "pos": [1230, -45], "yaw": 90, "palette": "stone", "size_m": [32, 12, 40], "seed": 1},
        {"type": "church", "pos": [-330, -230], "yaw": 0, "palette": "stone", "size_m": [30, 12, 34], "seed": 5},
        {"type": "water_tower", "pos": [-290, 345], "size_m": [0, 0, 30], "seed": 6},
        {"type": "silos", "pos": [-600, -120], "yaw": 0, "size_m": [26, 9, 16], "seed": 7},
        {"type": "water_tower", "pos": [-1250, 760], "size_m": [0, 0, 32], "seed": 2},
        {"type": "pylons", "pos": [-1950, -1050], "to": [1950, -1250], "count": 14, "seed": 3},
        {"type": "mast", "pos": [950, 1250], "size_m": [0, 0, 75], "seed": 4},
    ],
    "horizon": [
        {"style": "trees", "radius_m": 2250, "depth_m": 250, "arc": [0, 360], "count": 170, "seed": 1},
        {"style": "town", "radius_m": 2350, "depth_m": 250, "arc": [100, 135], "height_m": [6, 10], "count": 30,
         "palette": "rural", "seed": 2},
        {"style": "hills", "radius_m": 2700, "depth_m": 800, "arc": [0, 360], "height_m": [60, 170], "count": 40,
         "seed": 3, "ground": "pasture"},
    ],
}

with open(OUT, "w", newline="\n") as f:
    json.dump(L, f, indent=1)
print("wrote", OUT)
print("structures", len(structures), "props", len(props), "parked", len(parked), "traffic entries", len(traffic),
      "peds", sum(p["count"] for p in peds))
print("oncoming", len(APPROACH_ONC), [(m, round(x)) for m, v, x in APPROACH_ONC])
print("road length %.1f, junction at s %.1f, bridge at s %.1f" % (ROAD.length, S0, s_bridge))
