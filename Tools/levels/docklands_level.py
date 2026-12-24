"""Writes Content/TotalledData/Levels/docklands.json: FREIGHT LINE, the Dock Road level crossing at Port Brackmouth.

    python docklands_level.py

Layout (metres, X east, Y north, traffic on the left):
  * Dock Road runs west to east along y = 0, two lanes each way. The player starts at the west end in the
    eastbound outer lane (dock_f0, y = -1.75) and has about 650 m to the crossing.
  * The railway crosses Dock Road at x = CX heading south. It comes in along the quay (y = +95) from the west,
    swings south through a 60 m curve, crosses the road, then curves west again along y = -95 and stops at a red
    signal. The freight train runs to a fixed timetable, so it is on the crossing whenever the player gets there.
  * Both eastbound lanes queue at the lowered half barriers (an articulated tanker at the head of the inner lane),
    the westbound lanes queue on the far side, and Quay Road crosses Dock Road just east of the railway with
    steady lorry traffic. A gold tank wagon in the middle of the train carries the jackpot. The signal box (the destructible landmark) and the fuel depot stand beside the track
    on the far side of the road, where the train drags the wreckage.
All place and company names are invented.
"""
import json
import math
import os
import random

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.normpath(os.path.join(HERE, "..", "..", "Content", "TotalledData", "Levels", "docklands.json"))

CX = 70.0              # the level crossing (railway centre line)
ROAD_END = 612.0       # Dock Road runs from -ROAD_END to +ROAD_END
QX = CX + 45.0         # Quay Road centre line
RAIL_R = 60.0          # curve radius of the railway
RAIL_N, RAIL_S = 95.0, -95.0
TRAIN_KMH = 55.0
# The "*" marks the jackpot unit: the tank wagon that is on the crossing when a car at full chat gets there.
# Long enough that the slowest garage vehicles (buses, about 22 s) still meet it.
TRAIN = ("freight_loco+container_wagon+tank_wagon+container_wagon+*tank_wagon+tank_wagon+container_wagon+container_wagon"
         "+tank_wagon+container_wagon+tank_wagon+container_wagon+container_wagon")
# Timetable: the coupe on test_line reaches the outer eastbound lane at the crossing at about level time 16.35 s.
# Aim the boundary between the two middle tank wagons (67.9 m behind the front buffers) at that moment.
# The train runs about 0.6 s behind a straight calculation (it starts moving when the countdown ends).
IMPACT_T, AIM_OFFSET_M, TRAIN_LAG_S = 16.35, 67.9, 0.6
TRAIN_FRONT_AT_ROAD_S = IMPACT_T - (AIM_OFFSET_M + 11.75) / (TRAIN_KMH / 3.6) - TRAIN_LAG_S
LANE_F0, LANE_F1, LANE_B0, LANE_B1 = -1.75, -5.25, 1.75, 5.25
STOP = 5.6             # stop lines this far either side of the railway centre line

rng = random.Random(4471)


def r2(v):
    return round(v, 2)


def pt(x, y):
    return [r2(x), r2(y)]


# ------------------------------------------------------------------------------------------------ railway path
def rail_points():
    pts = []
    # North straight, heading east along the quay.
    x = -450.0
    while x < CX - RAIL_R:
        pts.append((x, RAIL_N))
        x += 10.0
    # Curve south: centre (CX - R, RAIL_N - R).
    cx, cy = CX - RAIL_R, RAIL_N - RAIL_R
    for k in range(0, 31):
        a = math.radians(90.0 - 3.0 * k)
        pts.append((cx + RAIL_R * math.cos(a), cy + RAIL_R * math.sin(a)))
    # Straight across the road.
    y = cy - 5.0
    while y > -(RAIL_N - RAIL_R):
        pts.append((CX, y))
        y -= 5.0
    # Curve west: centre (CX - R, -(RAIL_N - R)).
    cx, cy = CX - RAIL_R, -(RAIL_N - RAIL_R)
    for k in range(0, 31):
        a = math.radians(-3.0 * k)
        pts.append((cx + RAIL_R * math.cos(a), cy + RAIL_R * math.sin(a)))
    x = CX - RAIL_R - 10.0
    while x >= -560.0:
        pts.append((x, RAIL_S))
        x -= 10.0
    # Drop exact duplicates.
    out = []
    for p in pts:
        if not out or math.hypot(p[0] - out[-1][0], p[1] - out[-1][1]) > 0.05:
            out.append(p)
    return out


def path_s(pts, target):
    """Arc length along pts to the first point equal to target (within 0.1 m)."""
    s = 0.0
    for i in range(1, len(pts)):
        s += math.hypot(pts[i][0] - pts[i - 1][0], pts[i][1] - pts[i - 1][1])
        if math.hypot(pts[i][0] - target[0], pts[i][1] - target[1]) < 0.1:
            return s
    raise ValueError(target)


RAIL = rail_points()
S_NORTH_KERB = path_s(RAIL, (CX, RAIL_N - RAIL_R)) + (RAIL_N - RAIL_R - 10.0)
S_SIGNAL = path_s(RAIL, (CX - RAIL_R - 10.0, RAIL_S)) + (CX - RAIL_R - 10.0 - (-300.0))
TRAIN_S0 = S_NORTH_KERB - TRAIN_KMH / 3.6 * TRAIN_FRONT_AT_ROAD_S


def offset_poly(pts, d):
    """Shift a polyline sideways by d (positive = left of travel)."""
    out = []
    n = len(pts)
    for i in range(n):
        a = pts[max(0, i - 1)]
        b = pts[min(n - 1, i + 1)]
        dx, dy = b[0] - a[0], b[1] - a[1]
        L = math.hypot(dx, dy) or 1.0
        out.append((pts[i][0] - dy / L * d, pts[i][1] + dx / L * d))
    return out


# ------------------------------------------------------------------------------------------------ level
L = {
    "name": "FREIGHT LINE",
    "subtitle": "Dock Road level crossing, Port Brackmouth",
    "hint": "Beat the freight to the crossing. Aim for the tank wagons.",
    "size_m": [1228, 306],
    "base": "shoulder",
    "focus_m": pt(CX - 4.0, -1.0),
    "sun": {"pitch": -30, "yaw": 228, "color": [255, 222, 186], "intensity": 7.5, "sky": 1.2, "fog": [184, 198, 214]},
}

# Ground paint: water and quay edge to the north, the railway bed, yard markings.
paint = [
    {"type": "water", "rect": [-614, 124, 614, 153]},
    {"type": "median", "rect": [-614, 121.5, 614, 124]},
]
for i in range(len(RAIL) - 1):
    a, b = RAIL[i], RAIL[i + 1]
    paint.append({"type": "dirt", "from": pt(*a), "to": pt(*b), "width_m": 5.0})
for i in range(len(RAIL) - 1):
    a, b = RAIL[i], RAIL[i + 1]
    paint.append({"type": "road", "from": pt(*a), "to": pt(*b), "width_m": 2.8})
for i in range(1, len(RAIL) - 1):
    paint.append({"type": "dirt", "circle": [r2(RAIL[i][0]), r2(RAIL[i][1]), 2.5]})
for i in range(1, len(RAIL) - 1):
    paint.append({"type": "road", "circle": [r2(RAIL[i][0]), r2(RAIL[i][1]), 1.4]})
# Pedestrian refuges by the crossing.
paint.append({"type": "pavement", "rect": [CX - 4.5, -10, CX - 2.5, -7]})
L["paint"] = paint

lines = []
SLEEPER = [92, 70, 52]
STEEL = [176, 178, 184]
for i in range(len(RAIL) - 1):
    a, b = RAIL[i], RAIL[i + 1]
    lines.append({"from": pt(*a), "to": pt(*b), "color": SLEEPER, "width": 16, "dash": [2, 3]})
for off in (-0.72, 0.72):
    side = offset_poly(RAIL, off)
    for i in range(len(side) - 1):
        lines.append({"from": pt(*side[i]), "to": pt(*side[i + 1]), "color": STEEL, "width": 1})
# Stop lines at the barriers and at the Quay Road junction.
lines.append({"from": pt(CX - STOP + 0.2, -0.2), "to": pt(CX - STOP + 0.2, -6.8), "color": "white", "width": 3})
lines.append({"from": pt(CX + STOP - 0.2, 0.2), "to": pt(CX + STOP - 0.2, 6.8), "color": "white", "width": 3})
# Container yard bay lines on the hardstanding.
for (x0, x1, y0, y1, step) in ((-590, -20, 26, 44, 14), (CX + 8, CX + 36, 14, 70, 14), (-590, -30, 56, 84, 14)):
    for x in range(int(x0), int(x1) + 1, step):
        lines.append({"from": pt(x, y0), "to": pt(x, y1), "color": [214, 196, 90], "width": 1})
L["lines"] = lines

L["roads"] = [
    {"id": "dock", "from": [-ROAD_END, 0], "to": [ROAD_END, 0], "lanes": 2, "lane_width": 3.5, "pavement": 3.0,
     "verge": "pavement", "speed_kmh": 48, "centre": "dash", "overrun": 4},
    {"id": "quay", "from": [QX, -150], "to": [QX, 118], "lanes": 1, "lane_width": 3.6, "pavement": 2.2,
     "verge": "pavement", "speed_kmh": 40, "centre": "dash", "overrun": 2},
]
L["junctions"] = [{"rect": [QX - 3.6, -7.0, QX + 3.6, 7.0], "box": True}]

# ------------------------------------------------------------------------------------------------ lanes
def straight(x0, x1, y, step=10.0):
    n = int(abs(x1 - x0) / step)
    return [pt(x0 + (x1 - x0) * k / n, y) for k in range(n + 1)]


def weave(points_xy):
    """Polyline through (x, y) control points, with every straight cut into 10 m steps."""
    out = []
    for i in range(len(points_xy) - 1):
        (xa, ya), (xb, yb) = points_xy[i], points_xy[i + 1]
        n = max(1, int(math.hypot(xb - xa, yb - ya) / 10.0))
        for k in range(n):
            t = k / float(n)
            # Smooth lane changes.
            ts = t * t * (3 - 2 * t) if abs(yb - ya) > 0.01 else t
            out.append(pt(xa + (xb - xa) * t, ya + (yb - ya) * ts))
    out.append(pt(*points_xy[-1]))
    return out


PAD_X = (-400.0, -285.0, -170.0)
RAMP_TOE_X = CX - 76.0   # the fastest jump (about 51 m at 153 mph) comes down just short of the barrier
RAMP_Y = 3.4
lanes = [
    {"id": "rail", "speed_kmh": TRAIN_KMH, "points": [pt(*p) for p in RAIL]},
    {"id": "test_line", "speed_kmh": 60, "points": straight(-600.0, CX - 2.0, LANE_F0)},
    {"id": "pad_line", "speed_kmh": 60, "auto_only": True,
     "points": weave([(-600, LANE_F0), (-470, LANE_F0), (-430, LANE_B0), (-150, LANE_B0), (-110, LANE_F0),
                      (CX - 2.0, LANE_F0)])},
    {"id": "ramp_line", "speed_kmh": 200, "auto_only": True,
     "points": weave([(-600, LANE_F0), (-470, LANE_F0), (-430, LANE_B0), (-150, LANE_B0), (-80, RAMP_Y),
                      (CX + 40.0, RAMP_Y)])},
]
L["lanes"] = lanes

# Signals: the crossing barriers and Quay Road are always red for Dock Road; the train stops well clear.
L["signals"] = [
    {"lanes": ["dock_f0"], "stop_at": pt(CX - STOP, LANE_F0), "cycle": 400},
    {"lanes": ["dock_f1"], "stop_at": pt(CX - STOP, LANE_F1), "cycle": 400},
    {"lanes": ["dock_b0"], "stop_at": pt(CX + STOP, LANE_B0), "cycle": 400},
    {"lanes": ["dock_b1"], "stop_at": pt(CX + STOP, LANE_B1), "cycle": 400},
    {"lanes": ["rail"], "stop_at": pt(-300.0, RAIL_S), "cycle": 400},
]

# ------------------------------------------------------------------------------------------------ structures
structures = []


def place(model, x, y, yaw):
    structures.append({"model": model, "pos": pt(x, y), "yaw": yaw})


# South side of Dock Road west of the railway: warehouses and the port office facing the road.
x = -600.0
south_models = ["dock_warehouse_a", "dock_port_office", "dock_warehouse_b", "dock_warehouse_a", "dock_warehouse_b",
                "dock_warehouse_a", "dock_warehouse_b", "dock_warehouse_a", "dock_warehouse_b", "dock_warehouse_a"]
WIDTH = {"dock_warehouse_a": 24.0, "dock_warehouse_b": 18.0, "dock_port_office": 13.8, "dock_stack_a": 12.15,
         "dock_stack_b": 12.15, "dock_stack_c": 12.45}
DEPTH = {"dock_warehouse_a": 12.3, "dock_warehouse_b": 12.3, "dock_port_office": 7.8, "dock_stack_a": 7.2,
         "dock_stack_b": 4.8, "dock_stack_c": 4.8}
south_gaps = [16, 30, 22, 40, 18, 26, 34, 20, 28, 24]
for m, g in zip(south_models, south_gaps):
    w = WIDTH[m]
    if x + w > CX - 75:
        break
    place(m, x + w / 2, -12.5 - DEPTH[m] / 2, 90)
    x += w + g

# North side: container stacks along the road, a second row deeper in the yard, quay cranes.
x = -598.0
stack_models = ["dock_stack_a", "dock_stack_b", "dock_stack_c"]
while x < CX - 82:
    m = rng.choice(stack_models)
    w = WIDTH[m]
    place(m, x + w / 2, 13.0 + DEPTH[m] / 2, -90)
    x += w + rng.choice((4.0, 6.0, 8.0, 18.0, 26.0))
x = -580.0
while x < -40:
    m = rng.choice(stack_models)
    w = WIDTH[m]
    place(m, x + w / 2, 60.0 + DEPTH[m] / 2, -90)
    x += w + rng.choice((14.0, 30.0, 45.0))
for cx in (-330.0, -90.0):
    place("dock_crane", cx, 118.0, 90)

# Around the crossing.
place("dock_stack_a", CX - 21.0, 17.6, -90)      # inside the north curve, hides the train until late
place("dock_stack_b", CX - 37.0, 16.4, -90)
place("dock_stack_c", CX - 22.0, 31.0, -90)
place("dock_stack_c", CX + 24.0, 21.0, -90)      # north east container yard
place("dock_stack_a", CX + 22.0, 46.0, -90)
place("dock_signal_box", CX + 7.6, -16.6, 180)   # beside the track, south east of the crossing
place("dock_fuel_tank", CX + 27.0, -27.0, 0)
place("dock_fuel_tank", CX + 27.0, -41.5, 0)
place("dock_fuel_tank", CX + 15.5, -52.0, 0)
place("dock_warehouse_b", CX - 32.0, -13.0 - 6.15, 90)   # inside the south curve

# East of Quay Road.
x = QX + 14.0
for m in ["dock_warehouse_a", "dock_warehouse_b", "dock_port_office", "dock_warehouse_a", "dock_warehouse_b",
          "dock_warehouse_a", "dock_warehouse_b", "dock_warehouse_a"]:
    w = WIDTH[m]
    if x + w > 600:
        break
    place(m, x + w / 2, -12.5 - DEPTH[m] / 2, 90)
    x += w + 24.0
x = QX + 12.0
while x < 590:
    m = rng.choice(stack_models)
    w = WIDTH[m]
    place(m, x + w / 2, 13.0 + DEPTH[m] / 2, -90)
    x += w + rng.choice((6.0, 10.0, 30.0))
L["structures"] = structures

# ------------------------------------------------------------------------------------------------ props
props = []


def prop(model, x, y, yaw=0):
    props.append({"model": model, "pos": pt(x, y), "yaw": yaw})


props.append({"model": "lamp_post", "from": [-600, -8.9], "to": [CX - 14, -8.9], "spacing": 36, "yaw": 0})
props.append({"model": "lamp_post", "from": [-590, 8.9], "to": [CX - 14, 8.9], "spacing": 36, "yaw": 180})
props.append({"model": "lamp_post", "from": [QX + 12, -8.9], "to": [600, -8.9], "spacing": 36, "yaw": 0})
props.append({"model": "lamp_post", "from": [QX + 12, 8.9], "to": [600, 8.9], "spacing": 36, "yaw": 180})
props.append({"model": "mooring_bollard", "from": [-600, 122.6], "to": [600, 122.6], "spacing": 24, "yaw": 0})
props.append({"model": "dock_floodlight", "from": [-560, 50], "to": [-40, 50], "spacing": 65, "yaw": -90})
props.append({"model": "dock_floodlight", "from": [-540, -40], "to": [-60, -40], "spacing": 80, "yaw": 90})

# Level crossing furniture.
prop("crossing_barrier", CX - 4.2, -5.05, 0)
prop("crossing_barrier", CX + 4.2, 5.05, 180)
prop("crossing_lights", CX - 7.0, -8.8, 180)
prop("crossing_lights", CX - 7.0, 8.8, 180)
prop("crossing_lights", CX + 7.0, 8.8, 0)
prop("crossing_lights", CX + 7.0, -8.8, 0)
prop("rail_signal", CX + 3.2, 42.0, 90)
prop("rail_signal", -298.0, RAIL_S - 3.2, 0)
prop("road_sign_speed", -560.0, -8.6, 180)

# Fuel depot by the crossing: drums and bottles along the fence, so the pile-up sets them off.
for k, x in enumerate((CX + 13.0, CX + 16.5, CX + 20.0, CX + 23.5, CX + 27.0, CX + 30.5, CX + 34.0)):
    prop("oil_drums" if k % 3 != 2 else "gas_bottles", x, -12.2, 0)
prop("oil_drums", CX + 36.0, -20.0, 90)
prop("oil_drums", CX + 36.0, -23.0, 90)
prop("gas_bottles", CX + 18.0, -24.0, 0)
prop("fuel_pump", CX + 17.0, -33.0, 0)
prop("fuel_pump", CX + 17.0, -37.0, 0)
prop("concrete_barrier", CX + 10.5, -30.0, 0)

# North east yard by the crossing: loose containers and pallets the wreckage can scatter.
prop("shipping_container", CX + 14.0, 13.6, 0)
prop("oil_drums", CX + 8.4, 11.8, 0)
prop("shipping_container", CX + 30.0, 13.6, 0)
prop("crate_stack", CX + 22.0, 13.0, 0)
prop("crate_stack", CX + 23.4, 13.0, 0)
prop("skip", CX + 9.0, 30.0, 90)
# North west corner by the barrier and the south west corner.
prop("shipping_container", CX - 14.0, 12.6, 0)
prop("cone", CX - 11.0, -9.0)
prop("street_cabinet", CX - 9.5, -9.2, 0)
prop("crate_stack", CX - 18.0, -12.0)
prop("crate_stack", CX - 19.4, -12.0)
prop("gas_bottles", CX - 16.0, -12.2)

# Yard clutter along the approach: pallets and containers between the stacks, skips by the warehouses.
for k in range(16):
    x = -560 + k * 36 + rng.uniform(-6, 6)
    m = rng.choice(["crate_stack", "shipping_container", "crate_stack", "skip", "oil_drums", "shipping_container"])
    prop(m, r2(x), r2(rng.uniform(28, 46)), rng.choice((0, 90)))
for k in range(12):
    x = -580 + k * 46 + rng.uniform(-5, 5)
    m = rng.choice(["skip", "crate_stack", "wheelie_bin", "gas_bottles", "crate_stack"])
    prop(m, r2(x), r2(-11.6), 0)
# Bus stop on the approach.
prop("bus_stop_sign", -250.0, -9.0, 90)
prop("bus_shelter", -244.0, -9.4, 90)
prop("bus_stop_sign", -150.0, 9.0, -90)
L["props"] = props

# ------------------------------------------------------------------------------------------------ parked
L["parked"] = [
    {"model": "reach_stacker", "pos": pt(CX + 22.0, 30.0), "yaw": 180, "tint": [236, 184, 28]},
    {"model": "reach_stacker", "pos": pt(-260.0, 36.0), "yaw": 0, "tint": [236, 184, 28]},
    {"model": "dock_forklift", "pos": pt(CX + 34.0, 30.0), "yaw": 90, "tint": [232, 112, 24]},
    {"model": "dock_forklift", "pos": pt(CX + 31.0, -14.6), "yaw": 180, "tint": [232, 112, 24]},
    {"model": "dock_forklift", "pos": pt(-420.0, 30.0), "yaw": 0, "tint": [232, 112, 24]},
    {"model": "trailer_tanker", "pos": pt(CX + 20.0, -45.0), "yaw": 90},
    {"model": "truck_rigid", "pos": pt(CX - 30.0, -31.5), "yaw": 0},
    {"model": "van", "pos": pt(CX - 45.0, -31.5), "yaw": 0},
    {"model": "pickup", "pos": pt(CX - 20.0, -12.0 - 1.0), "yaw": 0},
    {"model": "truck_rigid", "pos": pt(-470.0, -16.0), "yaw": 90},
    {"model": "van", "pos": pt(-300.0, -14.6), "yaw": 0},
    {"model": "estate", "pos": pt(-120.0, -14.6), "yaw": 180},
]

# ------------------------------------------------------------------------------------------------ traffic
def s_f(x):
    return r2(x + ROAD_END)


def s_b(x):
    return r2(ROAD_END - x)


traffic = [
    # The freight train, on the crossing whenever the player arrives. It is the jackpot.
    {"lane": "rail", "model": TRAIN, "s_m": r2(TRAIN_S0), "speed_kmh": TRAIN_KMH, "jackpot": True,
     "tint": [18, 112, 104]},
    # Queues at the lowered barriers. Inner lane: an articulated tanker at the head.
    {"lane": "dock_f1", "model": "truck_cab+trailer_tanker", "s_m": s_f(CX - STOP - 0.2 - 3.0), "speed_kmh": 0},
    {"queue": {"lane": "dock_f1", "mix": {"van": 2, "saloon": 2, "bus_single": 1, "truck_rigid": 1},
               "seed": 11, "count": 3, "gap_m": 1.8, "head_s_m": s_f(CX - STOP - 0.2 - 20.3 - 1.8)}},
    # The outer lane is left clear to the barrier, so the player has a straight shot at the train.
    # Westbound queue on the far side of the crossing.
    {"queue": {"lane": "dock_b0", "mix": {"saloon": 2, "van": 1, "suv": 1, "hatchback": 2}, "seed": 13, "count": 4,
               "gap_m": 1.6, "head_s_m": s_b(CX + STOP + 0.2)}},
    {"lane": "dock_b1", "model": "truck_cab+trailer_tanker", "s_m": s_b(CX + STOP + 0.2 + 3.0), "speed_kmh": 0},
    {"queue": {"lane": "dock_b1", "mix": {"bus_double": 1, "pickup": 1, "hatchback": 1, "van": 1}, "seed": 14,
               "count": 2, "gap_m": 1.6, "head_s_m": s_b(CX + STOP + 0.2 + 20.3 + 1.8)}},
    # Eastbound inner lane: slow lorries and buses to blast past on the way in. They join the queue.
    {"stream": {"lane": "dock_f1", "mix": {"truck_cab+container_trailer": 4, "truck_cab+trailer_box": 1,
                "truck_cab+trailer_tanker": 1, "truck_rigid": 2, "van": 2, "bus_double": 1, "saloon": 2,
                "motorbike": 1}, "seed": 21, "from_s_m": s_f(-575), "to_s_m": s_f(CX - 150),
                "gap_m": [10, 26], "speed_kmh": 40}},
    # Oncoming traffic: both westbound lanes on the approach, all of it already west of the ramp.
    {"stream": {"lane": "dock_b1", "mix": {"truck_cab+container_trailer": 3, "truck_rigid": 1, "van": 2,
                "hatchback": 2, "saloon": 2, "coach": 1, "motorbike": 1}, "seed": 22, "from_s_m": s_b(CX - 100),
                "to_s_m": s_b(-560), "gap_m": [12, 30], "speed_kmh": 48}},
    {"stream": {"lane": "dock_b0", "mix": {"saloon": 2, "hatchback": 2, "van": 1, "motorbike": 1, "black_cab": 1},
                "seed": 23, "from_s_m": s_b(-445), "to_s_m": s_b(-600), "gap_m": [10, 22], "speed_kmh": 48}},
    # Quay Road: steady lorries across Dock Road just past the railway.
    {"flow": {"lane": "quay_f0", "mix": {"truck_cab+container_trailer": 4, "truck_rigid": 1, "van": 1,
              "pickup": 1}, "seed": 31, "from_t": 0, "to_t": 60, "gap_s": [3.0, 5.5], "speed_kmh": 40}},
    {"flow": {"lane": "quay_b0", "mix": {"truck_cab+container_trailer": 3, "truck_cab+trailer_box": 1, "van": 1,
              "hatchback": 1}, "seed": 32, "from_t": 0, "to_t": 60, "gap_s": [3.0, 5.5], "speed_kmh": 40}},
    {"stream": {"lane": "quay_f0", "mix": {"truck_cab+container_trailer": 2, "van": 1}, "seed": 33,
                "from_s_m": 20, "to_s_m": 250, "gap_m": [24, 40], "speed_kmh": 40}},
    {"stream": {"lane": "quay_b0", "mix": {"truck_cab+container_trailer": 2, "truck_rigid": 1}, "seed": 34,
                "from_s_m": 20, "to_s_m": 250, "gap_m": [24, 40], "speed_kmh": 40}},
    # Eastbound beyond the junction, heading away.
    {"stream": {"lane": "dock_f0", "mix": {"saloon": 1, "van": 1, "truck_rigid": 1}, "seed": 35,
                "from_s_m": s_f(QX + 20), "to_s_m": s_f(560), "gap_m": [30, 60]}},
]
L["traffic"] = traffic

# ------------------------------------------------------------------------------------------------ extras
L["ramps"] = [{
    "pos": pt(RAMP_TOE_X, RAMP_Y), "yaw": 0, "length_m": 12.0, "height_m": 1.3, "width_m": 3.0, "toe_m": 2.5,
    "back_m": 0.0, "model": "ramp_yard_ramp", "clear_m": [30, 2.0, 70, 2.0],
    "dressing": [
        {"model": "cone", "pos": pt(RAMP_TOE_X - 3.0, RAMP_Y - 1.9)},
        {"model": "cone", "pos": pt(RAMP_TOE_X - 3.0, RAMP_Y + 1.9)},
        {"model": "cone", "pos": pt(RAMP_TOE_X - 9.0, RAMP_Y - 1.9)},
        {"model": "cone", "pos": pt(RAMP_TOE_X - 9.0, RAMP_Y + 1.9)},
        {"model": "chevron_board_right", "pos": pt(RAMP_TOE_X - 14.0, 8.9), "yaw": 180},
    ]}]
L["boost_pads"] = [{"pos": pt(x, LANE_B0), "yaw": 0, "length": 14, "width": 3} for x in PAD_X]
L["pickups"] = [
    {"type": "wreck_mult", "pos": [r2(CX - 16.0), 5.0, 2.5]},
    {"type": "wreck_mult", "pos": [r2(CX + 16.0), -11.0, 2.5]},
]
L["bonuses"] = [
    {"type": "wreck_vehicle", "label": "END OF THE LINE", "model": "freight_loco", "count": 1, "value": 150000},
    {"type": "wreck_vehicle", "label": "TANK BUSTER", "model": "tank_wagon", "count": 2, "value": 120000},
    {"type": "hit_all", "label": "ALL CHANGE", "targets": ["freight_loco", "container_wagon", "tank_wagon"],
     "value": 100000},
    {"type": "destroy_structure", "label": "SIGNAL FAILURE", "model": "dock_signal_box", "fraction": 0.3,
     "value": 150000},
    {"type": "explosions", "label": "FUEL DEPOT", "count": 5, "value": 100000},
    {"type": "collect_all", "label": "DOCK DUES", "value": 120000},
]

# ------------------------------------------------------------------------------------------------ pedestrians
peds = [
    {"points": straight(-590.0, CX - 16.0, -8.6, 10.0), "count": 12, "seed": 1, "speed": [1.1, 1.6]},
    {"points": straight(CX - 16.0, -590.0, 8.6, 10.0), "count": 9, "seed": 2, "speed": [1.1, 1.6]},
    # Waiting at the barriers.
    {"points": [pt(CX - 18.0, -8.7), pt(CX - 11.0, -8.7)], "count": 4, "seed": 3, "speed": [0.3, 0.5]},
    {"points": [pt(CX + 11.0, 8.7), pt(CX + 18.0, 8.7)], "count": 3, "seed": 4, "speed": [0.3, 0.5]},
    {"points": [pt(CX + 12.0, -8.7), pt(CX + 38.0, -8.7)], "count": 3, "seed": 5, "speed": [0.9, 1.3]},
    # Dock workers in the yards and along the quay.
    {"points": [pt(CX + 10.0, 36.0), pt(CX + 36.0, 36.0), pt(CX + 36.0, 56.0), pt(CX + 10.0, 56.0)],
     "count": 4, "seed": 6, "speed": [0.9, 1.3]},
    {"points": straight(-560.0, -20.0, 104.0, 20.0), "count": 8, "seed": 7, "speed": [1.0, 1.4]},
    {"points": [pt(CX + 34.0, -18.0), pt(CX + 34.0, -60.0)], "count": 3, "seed": 8, "speed": [0.9, 1.2]},
    {"points": straight(QX + 14.0, 590.0, -8.6, 10.0), "count": 6, "seed": 9, "speed": [1.1, 1.6]},
    {"points": straight(590.0, QX + 14.0, 8.6, 10.0), "count": 5, "seed": 10, "speed": [1.1, 1.6]},
]
L["peds"] = peds

L["player"] = {"pos": pt(-592.0, LANE_F0), "yaw": 0.0, "speed_kmh": 85, "model": "player_coupe",
               "tint": [232, 44, 52]}
L["rules"] = {"run_time": 26, "pileup_time": 15, "detonate_at": 12, "sight_m": 24, "reaction_s": 0.8}
# From five unattended test_line runs in the coupe (31.2, 35.5, 36.2, 36.3 and 39.9 million, median 36.2 million).
L["targets"] = {"bronze": 11000000, "silver": 22000000, "gold": 36000000, "platinum": 58000000}

# ------------------------------------------------------------------------------------------------ backdrop
# Scenery around the level (see Source/Totalled/Game/TotalledBackdropDef.h): the rest of the port, the dock basin with
# quay cranes and ships, a tank farm, the town of Brackmouth to the south and fields and hills beyond. Plain blocks,
# generated in the game and kept clear of the roads, the railway, the yards' own furniture and every scripted path.
FAR = 1700.0
L["backdrop"] = {
    "seed": 41,
    # The crossing itself stays open, for the crash and the cameras. The railway is a lane, so it is kept clear anyway.
    "keep_out": [{"rect": [CX - 40.0, -46.0, QX + 40.0, 46.0]}],
    "streets": [
        {"from": [-ROAD_END, 0], "to": [-FAR, 0], "width_m": 14, "pavement_m": 3},
        {"from": [ROAD_END, 0], "to": [FAR, 0], "width_m": 14, "pavement_m": 3},
        {"from": [QX, -150], "to": [QX, -1300], "width_m": 7.2, "pavement_m": 2.2},
        {"from": [-900, -14], "to": [-900, -1300], "width_m": 8, "pavement_m": 2},
        {"from": [900, -14], "to": [900, -1300], "width_m": 8, "pavement_m": 2},
        {"from": [-FAR, -820], "to": [FAR, -820], "width_m": 9, "pavement_m": 3},
        {"from": [-FAR, 372], "to": [FAR, 372], "width_m": 9, "pavement_m": 2},
    ],
    "ground": [
        # The dock basin, and the far quay with its apron.
        {"rect": [-FAR, 124, FAR, 330], "type": "water"},
        {"rect": [-FAR, 118, -614, 124], "type": "concrete"},
        {"rect": [614, 118, FAR, 124], "type": "concrete"},
        {"rect": [-FAR, 330, FAR, 362], "type": "concrete"},
    ],
    "zones": [
        # Inside the level: more of the yards on its bare hardstanding.
        {"rect": [-614, 52, CX - 140, 121], "style": "containers", "ground": "none", "seed": 1},
        {"rect": [-614, -88, CX - 140, -30], "style": "containers", "ground": "none", "height_m": [5, 8], "seed": 2},
        {"rect": [QX + 75, 26, 614, 104], "style": "containers", "ground": "none", "seed": 3},
        # Round the crossing: transit sheds south of the road, stacks between the road and the quay, the tank farm and
        # its works to the east, more sheds behind.
        {"rect": [CX - 140, 26, QX + 75, 121], "style": "containers", "ground": "none", "seed": 18},
        {"rect": [CX - 140, -155, QX - 9, -30], "style": "sheds", "ground": "none", "palette": "docks",
         "height_m": [7, 12], "block_m": [30, 46], "lot_m": [24, 42], "street_m": 0, "seed": 19},
        {"rect": [QX + 9, -200, QX + 285, -30], "style": "tanks", "ground": "none", "density": 0.9, "seed": 4},
        {"rect": [QX + 290, -200, 614, -30], "style": "industrial", "ground": "none", "palette": "docks",
         "height_m": [7, 12], "street_m": 10, "seed": 20},
        {"rect": [CX - 140, -430, QX - 9, -165], "style": "sheds", "ground": "none", "palette": "docks",
         "height_m": [11, 18], "block_m": [60, 90], "lot_m": [55, 90], "seed": 21},
        {"rect": [QX + 9, -430, 614, -210], "style": "sheds", "ground": "none", "palette": "docks",
         "height_m": [11, 18], "block_m": [60, 100], "lot_m": [60, 110], "seed": 22},
        # South of the railway, inside and beyond the level.
        {"rect": [-FAR, -420, CX - 140, -103], "style": "containers", "ground": "none", "density": 0.85, "seed": 5},
        # Along Dock Road beyond both ends.
        {"rect": [-FAR, 14, -620, 116], "style": "containers", "ground": "none", "seed": 6},
        {"rect": [620, 14, FAR, 116], "style": "containers", "ground": "none", "seed": 7},
        {"rect": [-FAR, -95, -620, -14], "style": "industrial", "ground": "none", "palette": "docks", "seed": 8},
        {"rect": [620, -800, FAR, -14], "style": "terraces", "palette": "brick", "density": 0.85, "seed": 9},
        # Warehouses behind the yards, the container terminal across the basin and the sheds behind it.
        {"rect": [-FAR, -800, 614, -440], "style": "sheds", "palette": "docks", "density": 0.85, "seed": 10},
        {"rect": [-FAR, 382, FAR, 640], "style": "containers", "ground": "concrete", "density": 0.85, "seed": 11},
        {"rect": [-FAR, 660, FAR, 900], "style": "sheds", "palette": "docks", "density": 0.8, "seed": 12},
        # The town of Brackmouth to the south.
        {"rect": [-FAR, -1300, FAR, -830], "style": "terraces", "palette": "brick", "density": 0.85, "seed": 13},
        # Fields out to the hills.
        {"rect": [-2600, -2400, 2600, -1320], "style": "fields", "density": 0.5, "seed": 14},
        {"rect": [-2600, 920, 2600, 2100], "style": "fields", "density": 0.5, "seed": 15},
        {"rect": [-2600, -1320, -1720, 920], "style": "fields", "density": 0.5, "seed": 16},
        {"rect": [1720, -1320, 2600, 920], "style": "fields", "density": 0.5, "seed": 17},
    ],
    "pieces": [
        # Quay cranes on the level's own quay (beyond the crossing) and along the far quay, booms over the water.
        {"type": "quay_crane", "pos": [300, 110], "yaw": 0, "seed": 1},
        {"type": "quay_crane", "pos": [470, 110], "yaw": 0, "seed": 2},
        {"type": "quay_crane", "pos": [-820, 110], "yaw": 0, "seed": 3},
        {"type": "quay_crane", "pos": [-1120, 110], "yaw": 0, "seed": 4},
    ] + [{"type": "quay_crane", "pos": [x, 346], "yaw": 180, "seed": 10 + k}
         for k, x in enumerate((-1250, -900, -560, -200, 160, 520, 880, 1240))] + [
        # Ships alongside the far quay, one at the level's quay and one coming in.
        {"type": "ship", "pos": [-1050, 311], "yaw": 0, "size_m": [200], "color": [40, 50, 70], "seed": 1},
        {"type": "ship", "pos": [-380, 309], "yaw": 180, "size_m": [240], "color": [170, 40, 40], "seed": 2},
        {"type": "ship", "pos": [360, 311], "yaw": 0, "size_m": [210], "color": [30, 80, 60], "seed": 3},
        {"type": "ship", "pos": [1000, 313], "yaw": 180, "size_m": [170], "seed": 4},
        {"type": "ship", "pos": [-210, 141], "yaw": 0, "size_m": [150], "color": [40, 50, 70], "seed": 5},
        {"type": "ship", "pos": [140, 215], "yaw": 172, "size_m": [90], "seed": 6},
        # Landmarks behind the crossing: a grain terminal, a gasholder, a works chimney and yard cranes.
        {"type": "silos", "pos": [40, -205], "yaw": 0, "size_m": [60, 16, 34], "seed": 5},
        {"type": "gasholder", "pos": [330, -250], "seed": 6},
        {"type": "chimney", "pos": [190, -235], "size_m": [0, 0, 58], "seed": 7},
        {"type": "crane", "pos": [-40, -175], "size_m": [0, 0, 52], "seed": 8},
        # A grain terminal on the far quay, a chimney and a mast in the town, the church spire.
        {"type": "silos", "pos": [-1450, 420], "yaw": 0, "size_m": [70, 17, 38], "seed": 1},
        {"type": "chimney", "pos": [1350, -560], "size_m": [0, 0, 65], "seed": 2},
        {"type": "church", "pos": [-260, -1050], "yaw": 90, "palette": "stone", "size_m": [36, 13, 46], "seed": 3},
        {"type": "mast", "pos": [1500, -1200], "size_m": [0, 0, 80], "seed": 4},
    ],
    "horizon": [
        {"style": "town", "radius_m": 2350, "depth_m": 450, "arc": [195, 345], "height_m": [8, 14], "count": 110,
         "palette": "brick", "seed": 1},
        {"style": "skyline", "radius_m": 2500, "depth_m": 300, "arc": [60, 120], "height_m": [20, 45], "count": 30,
         "palette": "industrial", "seed": 2},
        {"style": "hills", "radius_m": 2900, "depth_m": 800, "arc": [0, 360], "height_m": [60, 170], "count": 40,
         "seed": 3},
    ],
}

if __name__ == "__main__":
    with open(OUT, "w", newline="\n") as f:
        json.dump(L, f, separators=(",", ":"))
    print("wrote", OUT)
    print("rail length %.1f m, front at s=%.1f, north kerb s=%.1f, signal s=%.1f" % (
        path_s(RAIL, RAIL[-1]), TRAIN_S0, S_NORTH_KERB, S_SIGNAL))
    print("structures %d, prop entries %d, parked %d, ped groups %d (%d peds)" % (
        len(structures), len(props), len(L["parked"]), len(peds), sum(p["count"] for p in peds)))
