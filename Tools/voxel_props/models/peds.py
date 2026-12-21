"""Pedestrians and the motorbike rider: 10 characters + rider, four or five poses each.

Characters are built in a 'stand' frame (+X front, +Y left, torso 3 wide) with leg and arm offsets for the
walk poses. The dive pose is the stand figure (without arms and carried items) rotated to lie along +X,
face down, with both arms stretched out ahead.
"""
import numpy as np

from .common import M, finish, run

SKIN = ((240, 192, 152), "skin")
SKIN_D = ((190, 128, 90), "skin")
SKIN_M = ((214, 160, 118), "skin")
CL = "cloth"
BLACK = ((28, 28, 32), "plastic")


def C(r, g, b, kind=CL):
    return ((r, g, b), kind)


# ---------------------------------------------------------------- decorations (stand frame)
def d_office(m, c):
    m.box(3, 4, 5, 3, 4, 8, "tie")
    m.box(3, 3, 7, 3, 3, 8, "shirt")
    m.box(3, 5, 7, 3, 5, 8, "shirt")
    if c["carry"]:
        hx = 3 + c["ra"]
        m.box(hx - 1, 2, 1, hx + 1, 2, 3, "case")
        m.set(hx, 2, 3, "brass")


def d_builder(m, c):
    m.box(1, 3, 11, 3, 5, 11, "hat")
    m.box(1, 3, 12, 3, 5, 12, "hat")
    m.box(4, 3, 11, 4, 5, 11, "hat")
    m.box(2, 3, 6, 3, 5, 6, "refl")
    m.box(2, 3, 5, 3, 5, 5, "belt")
    for (y, o) in ((2, c["ra"]), (6, c["la"])):
        m.box(2 + o, y, 6, 3 + o, y, 6, "refl")


def d_shopper(m, c):
    m.box(1, 3, 11, 3, 5, 11, "hair")
    m.box(1, 3, 5, 1, 5, 10, "hair")
    if c["carry"]:
        m.box(3 + c["ra"], 2, 1, 4 + c["ra"], 2, 3, "bag1")
        m.box(3 + c["la"], 6, 1, 4 + c["la"], 6, 3, "bag2")


def d_tourist(m, c):
    m.box(3, 3, 10, 3, 5, 10, "eye")
    m.box(0, 2, 11, 4, 6, 11, "straw")
    m.box(1, 3, 12, 3, 5, 12, "straw")
    m.box(1, 3, 12, 1, 5, 12, "hatband")
    m.box(4, 3, 6, 4, 5, 7, "cam")
    m.set(5, 4, 6, "lens")


def d_jogger(m, c):
    m.box(1, 3, 11, 3, 5, 11, "band")
    m.box(1, 3, 12, 2, 5, 12, "hair")
    m.box(1, 3, 9, 1, 5, 10, "hair")
    m.box(0, 4, 9, 0, 4, 11, "hair")
    m.box(3, 4, 6, 3, 4, 7, "bib")
    m.box(2, 3, 5, 3, 5, 5, "shorts_band")


def d_pensioner(m, c):
    m.box(0, 2, 11, 3, 6, 11, "cap")
    m.box(4, 3, 11, 4, 5, 11, "cap")
    m.box(1, 3, 9, 1, 5, 10, "hair")
    m.box(2, 3, 10, 2, 3, 10, "hair")
    m.box(2, 5, 10, 2, 5, 10, "hair")
    m.set(3, 4, 6, "button")
    m.set(3, 4, 8, "button")
    if c["carry"]:
        sx = 4 + c["ra"]
        m.box(sx, 2, 0, sx, 2, 5, "stick")


def d_chef(m, c):
    m.box(1, 3, 11, 3, 5, 11, "white2")
    m.box(0, 2, 12, 4, 6, 12, "white2")
    m.box(3, 3, 8, 3, 5, 8, "scarf")
    m.box(3, 4, 5, 3, 4, 7, "button")


def d_punk(m, c):
    m.box(1, 4, 11, 3, 4, 12, "hawk")
    m.box(0, 4, 10, 0, 4, 12, "hawk")
    m.set(1, 4, 13, "hawk")
    m.set(3, 4, 13, "hawk")
    m.set(2 + c["ra"], 2, 8, "stud")
    m.set(2 + c["la"], 6, 8, "stud")
    m.box(3, 3, 5, 3, 5, 5, "stud")
    m.box(3, 4, 6, 3, 4, 8, "stripe")


def d_police(m, c):
    m.box(1, 3, 11, 3, 5, 11, "helm")
    m.box(4, 3, 11, 4, 5, 11, "helm")
    m.box(1, 3, 12, 3, 5, 12, "helm")
    m.box(1, 4, 12, 3, 4, 12, "badge")
    m.set(4, 4, 11, "badge")
    m.box(2, 3, 6, 3, 5, 6, "band")
    m.box(2, 3, 5, 3, 5, 5, "belt")
    m.set(3, 5, 8, "badge")


def d_icecream(m, c):
    m.box(1, 3, 11, 3, 5, 11, "hatband")
    m.box(1, 3, 12, 3, 5, 12, "paper")
    m.box(1, 3, 9, 1, 5, 10, "hair")
    for z, col in ((5, "apron1"), (6, "apron2"), (7, "apron1"), (8, "apron2")):
        m.box(3, 3, z, 3, 5, z, col)
    if c["carry"]:
        x = 4 + c["la"]
        m.set(x, 6, 4, "cone")
        m.set(x, 6, 5, "cone")
        m.set(x, 6, 6, "scoop1")
        m.set(x, 6, 7, "scoop2")


def d_rider(m, c):
    m.box(1, 3, 9, 3, 5, 11, "helmet")
    m.box(3, 3, 10, 3, 5, 10, "visor")
    m.box(2, 3, 6, 3, 5, 6, "accent")
    for (y, o) in ((2, c["ra"]), (6, c["la"])):
        m.box(2 + o, y, 8, 3 + o, y, 8, "accent")


CHARS = {
    1: dict(key="office", deco=d_office, cols=dict(
        skin=SKIN, hair=C(80, 50, 30), top=C(58, 68, 104), sleeve=C(58, 68, 104), pants=C(48, 56, 88),
        shoes=((24, 24, 28), "rubber"), tie=C(220, 30, 40), shirt=C(245, 245, 245), case=((140, 86, 44), "plastic"),
        brass=((230, 190, 60), "metal")), hair=True, mass_note="office worker, suit and briefcase", ),
    2: dict(key="builder", deco=d_builder, cols=dict(
        skin=SKIN_M, hair=C(60, 40, 30), top=C(255, 120, 0), sleeve=C(255, 120, 0), pants=C(52, 72, 124),
        shoes=((110, 70, 40), "rubber"), hat=((250, 250, 245), "plastic"), refl=C(215, 220, 225),
        belt=C(110, 70, 40)), hair=False, boot=2),
    3: dict(key="shopper", deco=d_shopper, cols=dict(
        skin=SKIN, hair=C(250, 205, 80), top=C(205, 40, 150), sleeve=C(205, 40, 150), pants=C(50, 92, 176),
        shoes=((245, 245, 245), "rubber"), bag1=((225, 40, 50), "plastic"), bag2=((255, 200, 30), "plastic")),
        hair=False),
    4: dict(key="tourist", deco=d_tourist, short=True, cols=dict(
        skin=SKIN_D, hair=C(60, 40, 30), top=C(0, 190, 205), sleeve=C(0, 190, 205), pants=C(215, 185, 120),
        shoes=((245, 245, 245), "rubber"), legskin=SKIN_D, eye=BLACK, straw=C(245, 218, 120),
        hatband=C(225, 40, 50), cam=BLACK, lens=((196, 202, 210), "metal")), hair=False),
    5: dict(key="jogger", deco=d_jogger, short=True, cols=dict(
        skin=SKIN, hair=C(190, 85, 40), top=C(175, 235, 40), sleeve=SKIN, pants=C(30, 44, 120),
        shoes=((225, 40, 55), "rubber"), legskin=SKIN, band=C(225, 40, 60), bib=C(245, 245, 245),
        shorts_band=C(30, 44, 120)), hair=False),
    6: dict(key="pensioner", deco=d_pensioner, cols=dict(
        skin=SKIN, hair=C(238, 238, 244), top=C(205, 150, 50), sleeve=C(205, 150, 50), pants=C(112, 88, 64),
        shoes=((90, 56, 34), "rubber"), cap=C(118, 104, 62), button=C(110, 70, 30),
        stick=((120, 76, 40), "wood")), hair=False),
    7: dict(key="chef", deco=d_chef, cols=dict(
        skin=SKIN, hair=C(80, 50, 30), top=C(246, 246, 244), sleeve=C(246, 246, 244), pants=C(84, 88, 118),
        shoes=((24, 24, 28), "rubber"), white2=C(246, 246, 244), scarf=C(220, 30, 40),
        button=((40, 40, 46), "plastic")), hair=False),
    8: dict(key="punk", deco=d_punk, boot=2, cols=dict(
        skin=SKIN, hair=C(80, 50, 30), top=C(34, 34, 40), sleeve=C(34, 34, 40), pants=C(200, 28, 56),
        shoes=((24, 24, 28), "rubber"), hawk=C(255, 45, 175), stud=((196, 202, 210), "metal"),
        stripe=C(245, 245, 245)), hair=False),
    9: dict(key="police", deco=d_police, boot=1, cols=dict(
        skin=SKIN_M, hair=C(60, 40, 30), top=C(24, 34, 88), sleeve=C(24, 34, 88), pants=C(24, 34, 88),
        shoes=((24, 24, 28), "rubber"), helm=((26, 28, 36), "plastic"), badge=((200, 206, 214), "metal"),
        band=C(240, 236, 40), belt=((30, 30, 34), "plastic")), hair=False),
    10: dict(key="icecream", deco=d_icecream, cols=dict(
        skin=SKIN, hair=C(110, 62, 40), top=C(246, 246, 244), sleeve=C(246, 246, 244), pants=C(70, 112, 205),
        shoes=((245, 245, 245), "rubber"), hatband=C(255, 110, 170), paper=C(246, 246, 244),
        apron1=C(255, 110, 170), apron2=C(246, 246, 244), cone=C(224, 176, 100), scoop1=C(255, 110, 170),
        scoop2=C(250, 240, 200)), hair=False),
}
RIDER = dict(key="rider", deco=d_rider, boot=1, cols=dict(
    skin=SKIN, hair=C(60, 40, 30), top=C(32, 32, 38), sleeve=C(32, 32, 38), pants=C(32, 32, 38),
    shoes=((24, 24, 28), "rubber"), helmet=((225, 35, 45), "plastic"), visor=((46, 66, 96), "glass"),
    accent=C(255, 140, 0), glove=C(24, 24, 28)), hand="glove")

POSES = {  # lo, ro, ra, la
    "stand": (0, 0, 0, 0), "walk_a": (1, -1, 1, -1), "walk_b": (-1, 1, -1, 1), "dive": (0, 0, 0, 0),
}


def _register(m, spec):
    cols = dict(spec["cols"])
    cols.setdefault("eye", BLACK)
    for k, (rgb, kind) in cols.items():
        m.define(k, rgb, kind)
    for k in cols:
        m.c(k)


def _stand_frame(spec, pose, arms=True, carry=True):
    m = M(12, 9, 16)
    _register(m, spec)
    lo, ro, ra, la = POSES[pose]
    short = spec.get("short")
    boot = spec.get("boot", 1)

    def leg(y, o):
        x0 = 2 + o
        for z in range(5):
            if z < boot:
                c = "shoes"
            elif short and z <= 2:
                c = "legskin"
            else:
                c = "pants"
            m.box(x0, y, z, x0 + 1, y, z, c)
        m.set(x0 + 2, y, 0, "shoes")

    leg(5, lo)
    leg(3, ro)
    m.box(2, 4, 4, 3, 4, 4, "pants")
    m.box(2, 3, 5, 3, 5, 8, "top")
    if arms:
        for (y, o) in ((2, ra), (6, la)):
            m.box(2 + o, y, 5, 3 + o, y, 8, "sleeve")
            m.box(2 + o, y, 4, 3 + o, y, 4, spec.get("hand", "skin"))
    m.box(1, 3, 9, 3, 5, 11, "skin")
    m.set(3, 3, 10, "eye")
    m.set(3, 5, 10, "eye")
    if spec.get("hair") and "hair" in spec["cols"]:
        m.box(1, 3, 11, 3, 5, 11, "hair")
        m.box(1, 3, 9, 1, 5, 10, "hair")
    spec["deco"](m, dict(lo=lo, ro=ro, ra=ra, la=la, carry=carry and arms))
    return m


def make_stand(spec, pose):
    return _stand_frame(spec, pose)


def make_dive(spec):
    m = _stand_frame(spec, "dive", arms=False, carry=False)
    a = m.g.a
    idx = np.argwhere(a)
    xmax = int(idx[:, 0].max())
    zmax = int(idx[:, 2].max())
    d = M(zmax + 1 + 8, 9, xmax + 1)
    d.p = m.p
    d.extra = m.extra
    for (x, y, z) in idx:
        d.g.a[z, y, xmax - x] = a[x, y, z]
    # arms stretched out ahead (torso rows were x=2..3)
    zr = (xmax - 3, xmax - 2)
    hand = spec.get("hand", "skin")
    for y in (2, 6):
        d.box(8, y, zr[0], 10, y, zr[1], "sleeve")
        d.box(11, y, zr[0], 14, y, zr[1], hand)
    return d


def make_rider_sit():
    m = M(10, 9, 10)
    spec = RIDER
    _register(m, spec)
    for y in (3, 5):
        m.box(5, y, 0, 6, y, 0, "shoes")
        m.set(5, y, 1, "shoes")
        m.box(1, y, 2, 5, y, 2, "pants")
    m.box(0, 3, 2, 2, 5, 3, "pants")
    m.box(0, 3, 4, 2, 5, 4, "top")
    m.box(1, 3, 5, 3, 5, 5, "top")
    m.box(2, 3, 6, 4, 5, 8, "helmet")
    m.box(4, 3, 7, 4, 5, 7, "visor")
    for y in (2, 6):
        m.box(2, y, 5, 4, y, 5, "sleeve")
        m.box(2, y, 5, 3, y, 5, "accent")
        m.box(5, y, 4, 5, y, 5, "sleeve")
        m.box(6, y, 4, 7, y, 4, "glove")
    m.box(1, 3, 6, 1, 5, 6, "accent")
    return m


def _note(spec):
    return spec.get("mass_note", "")


NAMES = {1: "office worker", 2: "builder", 3: "shopper", 4: "tourist", 5: "jogger", 6: "pensioner",
         7: "chef", 8: "punk", 9: "police officer", 10: "ice cream seller"}


def build():
    jobs = []

    def job(name, fn, note):
        def f():
            return finish(fn(), name, "ped", 75, 0, note)
        f.__name__ = name
        jobs.append(f)

    for n, spec in CHARS.items():
        base = "ped_%02d" % n
        for pose in ("stand", "walk_a", "walk_b"):
            job("%s_%s" % (base, pose), (lambda s=spec, p=pose: make_stand(s, p)),
                "%s, pose %s, faces +X" % (NAMES[n], pose))
        job("%s_dive" % base, (lambda s=spec: make_dive(s)), "%s diving clear along +X, arms ahead" % NAMES[n])
    for pose in ("stand", "walk_a", "walk_b"):
        job("rider_01_" + pose, (lambda p=pose: make_stand(RIDER, p)), "Motorbike rider on foot, pose " + pose)
    job("rider_01_sit", make_rider_sit, "Motorbike rider seated; boots on pegs at z=0, hands at the grips toward +X")
    job("rider_01_dive", (lambda: make_dive(RIDER)), "Motorbike rider diving clear along +X")
    return run(jobs)
