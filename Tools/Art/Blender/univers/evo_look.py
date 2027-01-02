"""The look the owner chose on 26/12/2026: great carved locks.

One writing for the whole planet: a leaf, a blade of grass, a lock of hair, a feather and a scale are the same small solid piece, folded and pointed. The
animals are adults with true joints, a carved coat and soft eyes: a round, wide pupil for every one of them.

Made for Unreal from the start. Every piece is solid: nothing transparent, no strand of hair. A lock takes the colour of the place where it is rooted: one
colour a lock, and the pattern of the lineage is cut out lock by lock. How locks go with pieces and bones: evo_pieces.py.

`build` draws any genome of the game: limbs, coat, organs and way of life come from its genes. Bodies: evo_animals.skeleton (the game's own body plan).
Frame of a head: x to the nose, y to the left, z up, in head scales, from the middle of the skull.
"""

import math

import bpy
import numpy as np
from mathutils import Matrix

import evo_animals as A
import evo_kit as K
from evo_kit import smin, unit

UP = np.array([0.0, 0.0, 1.0])
col = lambda c: np.array(K.col(c))


def smooth(lo, hi, x):
    """0 at lo, 1 at hi; the bounds may change from one point to the next."""
    lo, hi = np.asarray(lo, float), np.asarray(hi, float)
    gap = hi - lo
    t = np.clip((np.asarray(x, float) - lo) / np.where(gap == 0, 1e-9, gap), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def mixed(a, b, t):
    """Colour a towards colour b where t is 1."""
    a = np.asarray(a, float)
    return a + (np.asarray(b, float) - a) * np.clip(np.asarray(t, float), 0, 1)[..., None]


# ------------------------------------------------------------------ meshing
def solid(field, low, high, step, coarse=5):
    """Mesh of a distance field, computed only near its surface: a fine grid at the price of a rough one."""
    import openvdb

    low, high = np.asarray(low, float), np.asarray(high, float)
    value = lambda p: np.concatenate([field(p[i : i + 300000]) for i in range(0, len(p), 300000)])
    big = step * coarse
    n = np.ceil((high - low) / big).astype(int) + 1
    g = np.stack(np.meshgrid(*[low[k] + np.arange(n[k]) * big for k in range(3)], indexing="ij"), -1)
    d = value(g.reshape(-1, 3)).reshape(n)
    corners = np.stack([d[i : n[0] - 1 + i, j : n[1] - 1 + j, k : n[2] - 1 + k] for i in (0, 1) for j in (0, 1) for k in (0, 1)])
    active = (np.abs(corners).min(0) < big * 1.25) | (np.sign(corners).min(0) != np.sign(corners).max(0))
    wide = lambda x: np.repeat(np.repeat(np.repeat(x, coarse, 0), coarse, 1), coarse, 2)
    size = (n - 1) * coarse + 1
    out = np.full(size, step * 4, np.float32)
    out[:-1, :-1, :-1] = wide(np.sign(d[:-1, :-1, :-1])).astype(np.float32) * step * 4
    mask = np.zeros(size, bool)
    mask[:-1, :-1, :-1] = wide(active)
    mask[1:] |= mask[:-1].copy()
    mask[:, 1:] |= mask[:, :-1].copy()
    mask[:, :, 1:] |= mask[:, :, :-1].copy()
    at = np.argwhere(mask)
    out[mask] = np.clip(value(low + at * step), -step * 4, step * 4)
    grid = openvdb.FloatGrid(background=float(step * 4))
    grid.copyFromArray(out)
    p, t, q = grid.convertToPolygons(isovalue=0.0, adaptivity=0.0)
    p, q = np.asarray(p, float) * step + low, np.asarray(q, int).reshape(-1, 4)
    t = np.concatenate([np.asarray(t, int).reshape(-1, 3), q[:, [0, 1, 2]], q[:, [0, 2, 3]]])[:, ::-1]
    m = K.vertex_normals(p, t)
    probe = np.arange(0, len(p), max(1, len(p) // 200))
    if np.mean(field(p[probe] + m[probe] * step) - field(p[probe] - m[probe] * step)) < 0:
        t = t[:, ::-1]
    return p, t


egg = A.egg
cap = lambda p, a, b, ra, rb: A.bone(p, np.asarray(a, float), np.asarray(b, float), ra, rb)


def tilted(yaw=0.0, pitch=0.0):
    """Axes (rows) of an egg turned by these angles (degrees)."""
    y, p = math.radians(yaw), math.radians(pitch)
    x = np.array([math.cos(p) * math.cos(y), math.cos(p) * math.sin(y), math.sin(p)])
    s = unit(np.cross(UP, x))
    return np.array([x, s, np.cross(x, s)])


# ------------------------------------------------------------------ heads: one for each way of life
def _grazer(long=1.0, eye=1.0):
    x = lambda v: 0.3 + (v - 0.3) * long
    return dict(
        eyes=dict(at=(0.35, 0.325, 0.08), r=0.125 * eye, look=(0.68, 0.72, 0.03), lids=(42, -38), tilt=0.1),
        parts=[
            ("egg", (-0.26, 0, 0.09), ((0.57, 0.45, 0.44),), 0),
            ("egg", (0.07, 0, 0.14), ((0.45, 0.37, 0.3),), 0.2),
            ("EGG", (0.12, 0.3, -0.09), ((0.4, 0.17, 0.22),), 0.2),
            ("cap", ((0.3, 0, -0.03), (x(1.12), 0, -0.23)), (0.28, 0.18), 0.2),
            ("egg", (x(1.15), 0, -0.21), ((0.17, 0.165, 0.14),), 0.1),
            ("EGG", (x(1.02), 0.085, -0.34), ((0.26 * long, 0.11, 0.1),), 0.1),
            ("CAP", ((-0.12, 0.2, -0.36), (x(0.98), 0.04, -0.44)), (0.14, 0.085), 0.1),
            ("EGG", (-0.15, 0.3, -0.21), ((0.32, 0.16, 0.3),), 0.2),
            ("EGG", (0.32, 0.27, 0.24), ((0.23, 0.08, 0.05),), 0.15),
        ],
        mouth=dict(line=[(0.5, -0.35), (0.75, -0.4), (x(1.05), -0.41), (x(1.22), -0.37)], split=-0.29),
        nose=((x(1.27), 0, -0.18), (0.11, 0.14, 0.1), "deer"),
        bare=0.62,
        ear=("lance", 0.8, 0.27),
    )


HEADS = dict(
    grazer=_grazer(),
    browser=dict(_grazer(1.22, 0.98), scale=0.96, ear=("lance", 0.92, 0.28), bare=0.7),
    small=dict(_grazer(0.72, 1.12), scale=1.08, ear=("lance", 1.0, 0.32), bare=0.52),
    woolly=dict(
        _grazer(),
        scale=1.12,
        eyes=dict(at=(0.36, 0.36, 0.05), r=0.112, look=(0.7, 0.71, 0.0), lids=(38, -36), tilt=0.06),
        parts=[
            ("egg", (-0.24, 0, 0.08), ((0.58, 0.5, 0.46),), 0),
            ("egg", (0.1, 0, 0.15), ((0.42, 0.42, 0.33),), 0.2),
            ("EGG", (0.1, 0.33, -0.1), ((0.42, 0.2, 0.26),), 0.2),
            ("cap", ((0.3, 0, -0.05), (0.98, 0, -0.22)), (0.32, 0.23), 0.2),
            ("egg", (1.02, 0, -0.2), ((0.17, 0.2, 0.15),), 0.1),
            ("EGG", (0.9, 0.1, -0.35), ((0.24, 0.13, 0.11),), 0.1),
            ("CAP", ((-0.12, 0.22, -0.38), (0.84, 0.05, -0.46)), (0.16, 0.1), 0.1),
            ("EGG", (-0.15, 0.33, -0.22), ((0.34, 0.18, 0.32),), 0.2),
        ],
        mouth=dict(line=[(0.45, -0.36), (0.7, -0.42), (0.95, -0.43), (1.1, -0.38)], split=-0.3),
        nose=((1.14, 0, -0.16), (0.11, 0.17, 0.11), "deer"),
        ear=("lance", 0.55, 0.22),
    ),
    fang=dict(  # a hunter in fur
        scale=1.18,
        eyes=dict(at=(0.46, 0.27, 0.075), r=0.122, look=(0.84, 0.54, 0.02), lids=(42, -38), tilt=0.1),
        parts=[
            ("egg", (-0.26, 0, 0.09), ((0.6, 0.5, 0.42),), 0),
            ("egg", (0.12, 0, 0.12), ((0.46, 0.4, 0.28),), 0.2),
            ("EGG", (0.1, 0.38, -0.08), ((0.38, 0.2, 0.24),), 0.22),
            ("CAP", ((0.3, 0.12, 0.23), (0.4, 0.36, 0.19)), (0.06, 0.045), 0.18),
            ("egg", (0.7, 0, -0.14), ((0.5, 0.3, 0.26),), 0.2),
            ("cap", ((0.25, 0, 0.13), (1.04, 0, 0.0)), (0.17, 0.135), 0.16),
            ("egg", (1.08, 0, -0.05), ((0.12, 0.15, 0.1),), 0.08),
            ("EGG", (0.96, 0.13, -0.21), ((0.25, 0.155, 0.15),), 0.1),
            ("egg", (0.84, 0, -0.475), ((0.2, 0.14, 0.1),), 0.12),
            ("CAP", ((-0.15, 0.27, -0.38), (0.82, 0.06, -0.43)), (0.17, 0.09), 0.12),
            ("EGG", (-0.17, 0.38, -0.2), ((0.32, 0.18, 0.34),), 0.22),
        ],
        mouth=dict(line=[(0.45, -0.31), (0.68, -0.38), (0.92, -0.395), (1.06, -0.385), (1.16, -0.365)], split=-0.1),
        nose=((1.15, 0, -0.03), (0.095, 0.145, 0.09), "cat"),
        bare=0.75,
        ear=("round", 0.42, 0.26),
        fangs=((0.93, 0.15, -0.38), 0.12),
    ),
    raptor=dict(  # a hunter in scales
        scale=1.1,
        eyes=dict(at=(0.24, 0.3, 0.1), r=0.142, look=(0.7, 0.71, 0.03), lids=(48, -44), tilt=0.05),
        parts=[
            ("egg", (-0.24, 0, 0.06), ((0.52, 0.4, 0.4),), 0),
            ("egg", (0.1, 0, 0.1), ((0.42, 0.35, 0.29),), 0.2),
            ("cap", ((0.2, 0, 0.0), (0.9, 0, -0.08)), (0.28, 0.2), 0.2),
            ("egg", (0.92, 0, -0.1), ((0.17, 0.18, 0.15),), 0.08),
            ("CAP", ((-0.24, 0.2, -0.24), (0.86, 0.06, -0.29)), (0.14, 0.1), 0.1),
            ("CAP", ((0.06, 0.26, 0.27), (0.44, 0.21, 0.24)), (0.055, 0.04), 0.12),
            ("EGG", (-0.08, 0.28, -0.12), ((0.32, 0.17, 0.23),), 0.18),
        ],
        carve=[("EGG", (0.98, 0.12, 0.0), ((0.05, 0.03, 0.022), tilted(-10, 20)), 0.02)],
        mouth=dict(line=[(0.02, -0.17), (0.3, -0.19), (0.62, -0.175), (0.9, -0.175), (1.06, -0.15)]),
        teeth=(0.56, 0.92, 4),
        bare=0.34,
    ),
    snout=dict(  # ants and grubs
        scale=1.0,
        eyes=dict(at=(0.4, 0.3, 0.04), r=0.108, look=(0.7, 0.71, 0.03), lids=(52, -44), tilt=0.02),
        parts=[
            ("egg", (-0.2, 0, 0.05), ((0.58, 0.44, 0.42),), 0),
            ("cap", ((0.12, 0, 0.02), (1.6, 0, -0.36)), (0.35, 0.1), 0.25),
            ("egg", (1.62, 0, -0.35), ((0.12, 0.11, 0.1),), 0.08),
            ("EGG", (0.08, 0.28, -0.12), ((0.38, 0.15, 0.2),), 0.2),
            ("CAP", ((-0.12, 0.17, -0.33), (1.44, 0.03, -0.48)), (0.13, 0.055), 0.1),
            ("EGG", (0.36, 0.24, 0.23), ((0.2, 0.07, 0.045),), 0.12),
        ],
        mouth=dict(line=[(0.8, -0.355), (1.1, -0.42), (1.45, -0.445), (1.66, -0.42)], split=-0.38),
        nose=((1.71, 0, -0.32), (0.085, 0.1, 0.075), "dog"),
        bare=0.62,
        ear=("round", 0.42, 0.2),
    ),
    beak=dict(  # seeds
        scale=1.12,
        eyes=dict(at=(0.3, 0.345, 0.1), r=0.15, look=(0.74, 0.67, 0.02), lids=(52, -50), tilt=0.06),
        parts=[
            ("egg", (-0.2, 0, 0.08), ((0.52, 0.45, 0.46),), 0),
            ("egg", (0.1, 0, 0.12), ((0.42, 0.4, 0.33),), 0.2),
            ("EGG", (0.12, 0.27, -0.12), ((0.36, 0.2, 0.26),), 0.2),
            ("egg", (0.38, 0, -0.07), ((0.28, 0.27, 0.27),), 0.2),
        ],
        beak=True,
        bare=0.5,
    ),
    swimmer=dict(
        scale=1.12,
        eyes=dict(at=(0.42, 0.42, 0.13), r=0.15, look=(0.72, 0.67, 0.16), lids=(56, -50), tilt=0.05),
        parts=[
            ("egg", (-0.22, 0, 0.03), ((0.64, 0.5, 0.37),), 0),
            ("egg", (0.32, 0, -0.05), ((0.6, 0.47, 0.27),), 0.25),
            ("egg", (0.86, 0, -0.08), ((0.3, 0.36, 0.19),), 0.15),
            ("egg", (0.22, 0, -0.27), ((0.74, 0.41, 0.18),), 0.15),
            ("EGG", (0.24, 0.37, 0.18), ((0.24, 0.17, 0.14),), 0.14),
            ("cap", ((-0.5, 0, 0.32), (0.3, 0, 0.27)), (0.07, 0.03), 0.16),
        ],
        carve=[("EGG", (1.1, 0.12, 0.0), ((0.04, 0.022, 0.018),), 0.02)],
        mouth=dict(line=[(0.12, -0.1), (0.4, -0.19), (0.75, -0.215), (1.16, -0.19)]),
        gills=True,
        bare=-9,
    ),
    serpent=dict(
        scale=1.0,
        eyes=dict(at=(0.36, 0.3, 0.1), r=0.125, look=(0.68, 0.73, 0.05), lids=(48, -46), tilt=0.05),
        parts=[
            ("egg", (-0.22, 0, 0.0), ((0.6, 0.42, 0.29),), 0),
            ("cap", ((0.1, 0, -0.02), (0.9, 0, -0.08)), (0.3, 0.21), 0.2),
            ("EGG", (-0.16, 0.28, -0.05), ((0.36, 0.2, 0.19),), 0.18),
            ("CAP", ((0.1, 0.24, 0.17), (0.5, 0.2, 0.14)), (0.06, 0.05), 0.12),
        ],
        carve=[("EGG", (1.02, 0.12, -0.01), ((0.05, 0.026, 0.02),), 0.02)],
        mouth=dict(line=[(-0.12, -0.09), (0.3, -0.135), (0.8, -0.135), (1.12, -0.12)]),
        bare=0.3,
    ),
    climber=dict(  # fruit, high up
        scale=1.14,
        eyes=dict(at=(0.4, 0.27, 0.07), r=0.132, look=(0.84, 0.54, 0.03), lids=(46, -42), tilt=0.05),
        parts=[
            ("egg", (-0.2, 0, 0.08), ((0.54, 0.49, 0.46),), 0),
            ("egg", (0.12, 0, 0.12), ((0.42, 0.42, 0.34),), 0.2),
            ("EGG", (0.14, 0.32, -0.12), ((0.36, 0.2, 0.24),), 0.2),
            ("cap", ((0.34, 0, -0.08), (0.84, 0, -0.2)), (0.25, 0.14), 0.18),
            ("egg", (0.88, 0, -0.17), ((0.12, 0.12, 0.105),), 0.08),
            ("CAP", ((-0.1, 0.2, -0.33), (0.68, 0.04, -0.37)), (0.14, 0.08), 0.1),
        ],
        mouth=dict(line=[(0.4, -0.29), (0.6, -0.325), (0.82, -0.32)], split=-0.2),
        nose=((0.985, 0, -0.14), (0.075, 0.1, 0.075), "dog"),
        bare=0.62,
        ear=("round", 0.72, 0.42),
    ),
    armoured=dict(  # under a shell
        scale=0.96,
        eyes=dict(at=(0.36, 0.33, 0.08), r=0.128, look=(0.7, 0.71, 0.02), lids=(44, -42), tilt=0.04),
        parts=[
            ("egg", (-0.2, 0, 0.04), ((0.56, 0.42, 0.4),), 0),
            ("cap", ((0.1, 0, 0.0), (0.76, 0, -0.1)), (0.35, 0.24), 0.2),
            ("egg", (0.84, 0, -0.17), ((0.16, 0.17, 0.2),), 0.1),
            ("EGG", (0.06, 0.28, -0.12), ((0.36, 0.16, 0.22),), 0.18),
            ("CAP", ((-0.12, 0.2, -0.32), (0.7, 0.05, -0.36)), (0.14, 0.1), 0.1),
            ("EGG", (0.32, 0.26, 0.21), ((0.24, 0.12, 0.07),), 0.12),
        ],
        carve=[("EGG", (0.98, 0.07, -0.06), ((0.04, 0.024, 0.018),), 0.02)],
        mouth=dict(line=[(0.22, -0.2), (0.5, -0.27), (0.8, -0.29), (1.02, -0.36)]),
        bare=0.3,
    ),
)


def kind(g):
    """The head that goes with a way of life."""
    if g.get("head"):
        return g["head"]
    if not g.get("legs", 2):
        return "serpent"
    for gene, least, name in (("fins", 0, "swimmer"), ("shell", 0, "armoured"), ("seeds", 0.3, "beak"), ("insects", 0.3, "snout")):
        if g.get(gene, 0) > least:
            return name
    if g.get("hunter", 0) > 0.5:
        return "raptor" if g.get("coat") == "scales" else "fang"
    if g.get("climb", 0) > 0.3 or g.get("membrane", 0):
        return "climber"
    if g.get("browsing", 0) > 0.4:
        return "browser"
    if g.get("fur", 0.4) > 0.8:
        return "woolly"
    return "small" if g.get("size", 0.45) < 0.42 else "grazer"


# ------------------------------------------------------------------ bones
LOOKS = dict(girth=0.68, neck=(0.78, 0.55), tail=0.34, chest=0.25, belly=0.07, depth=1.12, leg_scale=0.82, thick=1.12)


def shape_of(g):
    """What the coat and the way of life change in the proportions."""
    L = dict(LOOKS)
    if g.get("coat") == "smooth" or g.get("shell"):
        L.update(neck=(0.92, 0.8), tail=0.6 if g.get("fins") else 0.4, chest=0.08, girth=0.74, thick=1.3)
    if g.get("coat") == "scales" and not g.get("shell"):
        L.update(neck=(0.78, 0.56), tail=0.62, girth=0.66)
    if g.get("fur", 0.4) > 0.8:
        L.update(neck=(0.9, 0.7), girth=0.8, chest=0.3, thick=1.3)
    return L


def joints(q, r, thick, foot):
    """The four joints of a limb from the hip, knee and foot the game gives, with its thickness: a leg that stands gets its hock (its wrist in front), a limb
    that is free stays straight. r: radius of the body."""
    hip, sgn, grown = q["hip"], q["side"], q.get("growth", 1)
    if q.get("free"):
        w = q["ankle"] * 0.95
        path, radii = [hip, q["knee"], (q["knee"] + q["foot"]) / 2, q["foot"]], [q["thigh"] * 1.05, q["shin"], q["ankle"] * 1.02, q["ankle"] * 0.95]
        return dict(path=np.array(path, float), radii=radii, muscles=[], side=sgn, pair=q["pair"], w=w, up=q["foot"][2])
    whole = hip + (q["foot"] - hip) / max(grown, 1e-3)  # where the foot of the full limb would be
    h, hind = max(hip[2], 0.25), q["hind"]
    x, y = whole[0], hip[1] + (whole[1] - hip[1]) * (1.4 if h < 0.7 else 1.0)
    up = max(0.0, whole[2] - q["ankle"] / max(grown, 1e-3) * foot * 0.75) if q["lift"] else 0.0
    w = thick * max(h, 0.55) * 0.105 * (0.75 + 0.25 * min(1.6, r / 0.4)) * q.get("thick", 1)
    if hind:
        path = [hip, hip + [0.2 * h, 0.05 * sgn, -0.42 * h], [x - 0.19 * h, y, 0.3 * h + up], [x - 0.02 * h, y, 0.07 * h + up]]
        radii = [w * 2.3, w * 1.35, w * 0.68, w * 0.64]
    else:
        path = [hip, hip + [-0.1 * h, 0.05 * sgn, -0.4 * h], [x + 0.01 * h, y, 0.23 * h + up], [x + 0.06 * h, y, 0.07 * h + up]]
        radii = [w * 1.9, w * 1.15, w * 0.7, w * 0.64]
    path = hip + (np.array(path, float) - hip) * grown
    k = min(1.0, h / 0.9)  # short legs have small haunches, hidden by the trunk
    big = [
        (
            hip * (1 - 0.45 * k) + path[1] * 0.45 * k + [-0.05 * h if hind else 0.02 * h, -sgn * w * 0.5, 0.06 * h],
            np.array([1.35, 0.85, 2.1 * k]) * w * k * (1.55 if hind else 1.25),
        )
    ]
    return dict(path=path, radii=[a * grown for a in radii], muscles=big if grown == 1 else [], side=sgn, pair=q["pair"], w=w * grown, up=up)


def head_on(S, name=None, s=None):
    """Gives a body its head: which one, its scale (from the body, or s), its place at the end of the neck."""
    g = S["genes"]
    name = name or kind(g)
    H = dict(HEADS[name])
    H["eyes"] = dict(H["eyes"], r=H["eyes"]["r"] * (0.84 + 0.42 * g.get("vision", 0.4)))
    s = s or (0.3 + 0.36 * S["radius"]) * H.get("scale", 1.0)
    S.update(s=s, head_kind=name, look=H, neck_k=0.42 * s)
    S["skull"] = S["neck_tip"] + S["head_dir"] * s * 0.18 + S["axes"][2] * s * 0.1
    return S


def bones(g, pose=None, look=None):
    """A body of the game with legs in three parts, a neck that carries a true head, and room for its organs."""
    L = dict(shape_of(g), **(look or {}))
    S = A.skeleton(dict(g, hump=1.7 * g.get("hump", 0)), pose, {k: v for k, v in L.items() if k != "thick"})  # a hump stands over the locks
    S = head_on(dict(S, genes=g))
    ends = {"claws": "claw", "web": "web", "hoof": "hoof", "paw": dict(raptor="talon", climber="hand").get(S["head_kind"], "paw")}[A.foot_kind(g)]
    if S["head_kind"] == "beak":
        ends = "talon"
    S["limbs"] = [_foot(dict(joints(q, S["radius"], L["thick"], S["foot"]), kind=ends)) for q in S["legs"]]
    if (pose or {}).get("swim"):
        S["limbs"] = [_trail(q, pose["swim"]) for q in S["limbs"]]
    return S


def _trail(L, share):
    """A limb folded back along the body, as in the water. share: 0 it stands, 1 it trails."""
    a, b = (math.radians(x) * share for x in (70 + 13 * L["side"] * (1 if L["pair"] % 2 else -1), 62))

    def turn(v, centre, angle):
        v, c, s = np.asarray(v, float) - centre, math.cos(angle), math.sin(angle)
        return np.stack([v[..., 0] * c + v[..., 2] * s, v[..., 1], v[..., 2] * c - v[..., 0] * s], -1) + centre

    hip, zero = np.array(L["path"][0]), np.zeros(3)
    path = turn(L["path"], hip, a)
    foot = lambda p: turn(turn(p, hip, a), path[-1], b)
    toes = [(foot(t[0]), t[1], turn(t[2] if len(t) > 2 else np.eye(3), zero, a + b)) for t in L["toes"]]
    claws = [(foot(p), turn(d, zero, a + b), *more) for p, d, *more in L["claws"]]
    return dict(L, path=path, muscles=[(turn(m[0], hip, a), *m[1:]) for m in L["muscles"]], toes=toes, claws=claws)


def _foot(L):
    """Toes, hooves and claws at the end of a limb."""
    end, w, sgn = L["path"][-1], L["w"], L["side"]
    toes, claws = [], []
    ahead = unit(np.array([1.0, 0.06 * sgn, 0.0]))
    aside = np.array([-ahead[1], ahead[0], 0.0])
    f = np.array([end[0], end[1], L["up"]])
    if L["kind"] == "hoof":
        for t in (-1, 1):
            toes.append((f + ahead * w * 0.45 + aside * t * w * 0.33 + UP * w * 0.42, np.array([0.8, 0.34, 0.5]) * w))
    else:
        n, spread, long, fat, claw = dict(
            paw=(4, 0.36, 1.05, 0.42, 0.5),
            talon=(3, 0.5, 1.9, 0.3, 1.0),
            claw=(4, 0.32, 1.1, 0.4, 1.4),
            hand=(5, 0.36, 1.6, 0.25, 0.35),
            web=(5, 0.36, 1.9, 0.25, 0.2),
        )[L["kind"]]
        toes.append((f + UP * w * 0.5, np.array([1.05, 0.88, 0.58]) * w))
        for i in range(n):
            a = (i - (n - 1) / 2) * spread
            d = ahead * math.cos(a) + aside * math.sin(a)
            size = w * long * (1 - 0.12 * abs(i - (n - 1) / 2))
            toes.append((f + d * (w * 0.55 + size * 0.45) + UP * w * fat * 0.95, np.array([size * 0.62, w * fat, w * fat]), np.array([d, np.cross(UP, d), UP])))
            claws.append((f + d * (w * 0.55 + size) + UP * w * fat * 0.9, d, w * claw))
        if L["kind"] == "talon":
            toes.append((f - ahead * w * 0.9 + UP * w * 0.3, np.array([0.7, 0.28, 0.28]) * w))
            claws.append((f - ahead * w * 1.45 + UP * w * 0.28, -ahead, w * claw * 0.7))
    return dict(L, toes=toes, claws=claws)


# ------------------------------------------------------------------ the skin, as a distance
def limb_distance(L, p):
    """Distance to a limb, and where along it (0 hip, 1 toes)."""
    P, R, d, best, at = L["path"], L["radii"], None, np.full(len(p), 1e9), np.zeros(len(p))
    long = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))])
    for i in range(len(P) - 1):
        ab = P[i + 1] - P[i]
        t = np.clip((p - P[i]) @ ab / max(ab @ ab, 1e-9), 0, 1)
        e = np.linalg.norm(p - P[i] - t[:, None] * ab, axis=1) - (R[i] + (R[i + 1] - R[i]) * t)
        at = np.where(e < best, (long[i] + t * (long[i + 1] - long[i])) / long[-1], at)
        best = np.minimum(best, e)
        d = e if d is None else smin(d, e, L["w"] * 0.8)
    for big in L["muscles"]:
        d = smin(d, egg(p, *big), L["w"] * 1.6)
    for toe in L["toes"]:
        e = egg(p, *toe)
        d = smin(d, e, L["w"] * (0.5 if L["kind"] != "hoof" else 0.25))
        at = np.where(e < best, 1.0, at)
        best = np.minimum(best, e)
    return d, at


def to_head(S, p):
    return ((p - S["skull"]) @ S["axes"].T) / S["s"]


def from_head(S, q):
    return S["skull"] + (np.asarray(q, float) * S["s"]) @ S["axes"]


def eyes(S):
    """Each eye: centre, radius, where it looks, its up, its side."""
    e, out = S["look"]["eyes"], []
    for sgn in (1, -1):
        look = unit((np.array(e["look"], float) * [1, sgn, 1]) @ S["axes"])
        up = unit(S["axes"][2] - look * (S["axes"][2] @ look))
        aside = np.cross(look, up) * -sgn  # outwards
        out.append((from_head(S, np.array(e["at"], float) * [1, sgn, 1]), e["r"] * S["s"], look, unit(up - aside * e.get("tilt", 0.0)), sgn))
    return out


def jaw(S):
    """Where the jaw turns, and its tip."""
    line = S["look"]["mouth"]["line"] if S["look"].get("mouth") else ((0.2, -0.16), (0.62, -0.2))  # a beak has no lips
    return from_head(S, (min(0.0, line[0][0] - 0.15), 0, line[0][1] + 0.15)), from_head(S, (line[-1][0], 0, line[-1][1] - 0.06))


def under_lips(S, q):
    """How much of these points of a head (in its frame) hangs from the jaw: all that is under the lips, from a little before its hinge."""
    (x, _, z), tip = to_head(S, np.array(jaw(S)))
    line = np.array([(x, z), *(S["look"]["mouth"]["line"] if S["look"].get("mouth") else [(tip[0], tip[2] + 0.06)])])
    return smooth(0.03, -0.03, q[:, 2] - np.interp(q[:, 0], line[:, 0], line[:, 1])) * smooth(x - 0.05, x + 0.3, q[:, 0])


def lip_line(H, x):
    m = np.array(H["mouth"]["line"], float)
    return np.interp(x, m[:, 0], m[:, 1])


def head_distance(S, p):
    H, s, q = S["look"], S["s"], to_head(S, p)
    m = q * [1, 1, 1]
    m[:, 1] = np.abs(m[:, 1])

    def shape(name, a, b):
        u = m if name.isupper() else q
        return egg(u, a, *b) if name.lower() == "egg" else cap(u, *a, *b)

    d = None
    for name, a, b, k in H["parts"]:
        e = shape(name, a, b)
        d = e if d is None else smin(d, e, k)
    for name, a, b, k in H.get("carve", ()):
        d = -smin(-d, shape(name, a, b), k)
    M = H.get("mouth")
    if M:
        back, front = M["line"][0][0], M["line"][-1][0]
        d = d + 0.028 * np.exp(-(((q[:, 2] - lip_line(H, q[:, 0])) / 0.02) ** 2)) * smooth(back - 0.02, back + 0.1, q[:, 0])
        if M.get("split"):  # the furrow under the nose
            z0 = lip_line(H, np.array([front]))[0]
            on = smooth(front - 0.35, front - 0.2, q[:, 0]) * smooth(z0, z0 + 0.03, q[:, 2]) * smooth(M["split"], M["split"] - 0.05, q[:, 2])
            d = d + 0.02 * np.exp(-((q[:, 1] / 0.02) ** 2)) * on
    d = d * s
    e = H["eyes"]
    for c, r, look, up, _ in eyes(S):
        w = p - c
        top, low = (math.radians(a) for a in e["lids"])
        n1, n2 = -math.sin(top) * look + math.cos(top) * up, -(-math.sin(low) * look + math.cos(low) * up)
        far = np.linalg.norm(w, axis=1)
        d = smin(d, np.maximum(far - r * 1.17, -np.maximum(w @ n1, w @ n2)), 0.2 * r)  # the flesh around the eye
        cut = np.maximum(far - r * 1.7, np.maximum(w @ n1, w @ n2) - 0.02 * r)
        d = np.maximum(d, -np.maximum(cut, r * 0.25 - w @ look))
        d = np.maximum(d, -(far - r * 0.99))
    return d


def body_distance(S, p):
    """The whole animal, in one skin."""
    d, _ = A.spine_distance(p, S)
    r = S["radius"]
    for L in S["limbs"]:
        lo, hi = L["path"].min(0) - L["w"] * 4.5, L["path"].max(0) + L["w"] * 4.5
        near = ((p > lo) & (p < hi)).all(1)
        if near.any():
            d[near] = smin(d[near], limb_distance(L, p[near])[0], min(r * 0.3, L["w"] * 1.5))
    near = np.linalg.norm(p - S["skull"], axis=1) < S["s"] * 2.4
    if near.any():
        d[near] = smin(d[near], head_distance(S, p[near]), S["neck_k"])
        for c, rad, *_ in eyes(S):
            d[near] = np.maximum(d[near], -(np.linalg.norm(p[near] - c, axis=1) - rad * 0.99))
    return d


def skin(S, step=0.013):
    P, R = S["points"], S["radii"] * np.maximum(S["depth"], 1)
    far = S["s"] * 1.9
    box = [P - R[:, None] * 1.5, P + R[:, None] * 1.5, [S["skull"] - far, S["skull"] + far]]
    for L in S["limbs"]:
        box += [L["path"] - L["w"] * 3.4, L["path"] + L["w"] * 3.4]
    box = np.concatenate([np.asarray(b, float).reshape(-1, 3) for b in box])
    low = box.min(0) - 0.05
    low[2] = max(low[2], -0.02)
    return solid(lambda p: body_distance(S, p), low, box.max(0) + 0.05, step)


# ------------------------------------------------------------------ where a point is
def where(S, p, n):
    """Coordinates of points of the skin: along (0 tail, 1 nape), trunk (0 rump, 1 shoulders), round (1 the back, -1 the belly), kind (0 tail, 1 trunk,
    2 neck), head (0..1) and q (its frame), limb (which, -1 none) and leg (0 hip, 1 toes), flow (the way the coat lies)."""
    d, w = A.spine_distance(p, S)
    i = np.clip(w.astype(int), 0, len(S["points"]) - 2)
    t = w - i
    middle = S["points"][i] + (S["points"][i + 1] - S["points"][i]) * t[:, None]
    along = S["length"][i] + (S["length"][i + 1] - S["length"][i]) * t
    sort = S["kind"][np.round(w).astype(int)]
    first = S["length"][np.flatnonzero(S["kind"] == 1)]
    q = to_head(S, p)
    near = np.linalg.norm(q, axis=1) < 2.4
    e = np.full(len(p), 9.0)
    if near.any():
        e[near] = head_distance(S, p[near])
    head = smooth(0.1 * S["s"], -0.12 * S["s"], e - d)
    limb, leg, best = np.full(len(p), -1), np.zeros(len(p)), d + 0.01
    for k, L in enumerate(S["limbs"]):
        f, at = limb_distance(L, p)
        mine = (f < best) & (f < 0.1)
        best, limb, leg = np.where(mine, f, best), np.where(mine, k, limb), np.where(mine, at, leg)
    out = unit(p - middle)
    front = unit(S["points"][i + 1] - S["points"][i])
    top = UP - front * front[:, 2:3]
    turn = np.clip((out * top).sum(1) / np.maximum(np.linalg.norm(top, axis=1), 0.15), -1, 1)
    flow = -front + np.array([0, 0, -0.55]) * (1 - smooth(0.1, 0.95, turn))[:, None]
    side = np.sign(q[:, 1:2]) * smooth(0.0, 0.2, np.abs(q[:, 1:2]))
    fall = -S["axes"][0] + S["axes"][1] * side * 0.35 + S["axes"][2] * (0.35 * smooth(-0.1, 0.5, q[:, 2:3]) - 0.3 * smooth(0.0, -0.4, q[:, 2:3]))
    flow = flow * (1 - head)[:, None] + fall * head[:, None]
    for k, L in enumerate(S["limbs"]):
        on = limb == k
        if on.any():
            P = L["path"]
            seg = np.clip((leg[on] * (len(P) - 1)).astype(int), 0, len(P) - 2)
            t = smooth(0.12, 0.35, leg[on])[:, None]
            flow[on] = flow[on] * (1 - t) + (unit(P[seg + 1] - P[seg]) + [-0.25, 0, 0]) * t
    flow = unit(flow - n * (flow * n).sum(1, keepdims=True))
    trunk = (along - first[0]) / max(first[-1] - first[0], 1e-6)
    return dict(p=p, n=n, d=d, along=along, share=along / S["length"][-1], trunk=trunk, round=turn, kind=sort, head=head, q=q, limb=limb, leg=leg, flow=flow)


def sow(S, v, t, n, gap, count, seed=1):
    """Points evenly spread on a skin, `gap(B)` apart (0: none there). Returns their coordinates (see where) and their gaps."""
    p, _, tri = A.spread_points(v, t, count, seed)
    B = dict(where(S, p, unit(n[t[tri]].mean(1))), tri=tri)
    g = np.asarray(gap(B), float)
    keep = np.zeros(len(p), bool)
    level = np.round(np.log(np.maximum(g, 1e-4)) * 6)
    for k in np.unique(level[g > 1e-3]):
        of = np.flatnonzero((level == k) & (g > 1e-3))
        _, first = np.unique(np.floor(p[of] / math.exp(k / 6)).astype(int), axis=0, return_index=True)
        keep[of[first]] = True
    return {k: (x[keep] if np.ndim(x) else x) for k, x in B.items()}, g[keep]


# ------------------------------------------------------------------ colours
def palette(g):
    """Coat, dark, pale, ink of the dark ends, iris."""
    coat, dark, pale, eye = A.pigments(g.get("hue", 0.1), g.get("pigment", 0.5))
    iris = A.pigments(g["eye_hue"])[3] if "eye_hue" in g else eye
    return dict(coat=coat, dark=dark, pale=np.clip(pale * 1.03, 0, 1), ink=dark * 0.42, eye=mixed(iris, col("#5a4220"), 0.45))


def pattern(S, B, wide, wob):
    """The pattern of the lineage, 0..1: neutral, handed down and changed like the hue. Large simple shapes, cut out lock by lock."""
    g, body = S["genes"], B["limb"] < 0
    size, name = g.get("pattern_scale", 1.0), g.get("pattern", "plain")
    f1, f2, who = A.cells(B["p"], (3.3 if name in ("spots", "speckles") else 2.7) / size, g.get("seed", 1))
    on = np.where(body, (1 - B["head"]) * smooth(-0.4, 0.05, B["round"]), smooth(0.4, 0.26, B["leg"]))  # flanks, haunches and shoulders, not the belly
    trunk = np.where(body, (B["kind"] == 1) * smooth(1.0, 0.8, B["trunk"]), 1.0)
    if name in ("spots", "speckles"):
        return smooth(0.41, 0.34, f1 + 0.14 * (who - 0.5) + 0.06 * wob) * on * trunk
    if name == "rosettes":
        return smooth(0.44, 0.38, f1) * smooth(0.17, 0.24, f1) * on
    if name == "patches":
        return smooth(0.09, 0.15, f2 - f1) * on
    if name == "stripes":
        wave = np.sin(B["along"] / S["radius"] * 2.9 / size + 1.2 * (1 - np.where(body, B["round"], 0.4)) + 2.0 * wide)
        return smooth(0.05, 0.3, wave - 0.5 * (1 - smooth(-0.6, 0.6, np.where(body, B["round"], 0.3)))) * np.where(body, 1.0, on)
    if name == "saddle":
        return smooth(0.0, 0.2, B["round"] + 0.35 * wide) * smooth(0.12, 0.2, B["trunk"]) * smooth(0.86, 0.78, B["trunk"]) * trunk * body
    return np.zeros(len(B["p"]))


def natural(S, B):
    """Colour of the coat at these places: back, belly, socks, pattern, and a face that reads from afar (pale muzzle, pale ring and dark rim of the eye)."""
    g, C, H, q, m = S["genes"], palette(S["genes"]), S["look"], B["q"], np.abs(B["q"][:, 1])
    wide, wob = K.fbm(B["p"], 1.8, 3, 6) - 0.5, K.fbm(B["p"], 7.0, 3, 4) - 0.5
    side = np.array([L["side"] for L in S["limbs"]] + [0.0])
    body, limb, fur = B["limb"] < 0, B["limb"] >= 0, g.get("coat", "fur") in ("fur", "short")
    trunk = body * (1 - B["head"])
    inner = smooth(0.1, 0.75, -B["n"][:, 1] * side[B["limb"]]) * smooth(0.55, 0.3, B["leg"])
    belly = np.where(limb, 0.6 * inner, smooth(-0.05, -0.45, B["round"] + 0.18 * wide) * (B["kind"] > 0))
    belly = np.maximum(belly, body * smooth(0.75, 1.0, B["trunk"]) * smooth(0.42, 0.0, B["round"])) * (1 - B["head"])
    c = np.tile(C["coat"], (len(q), 1)) * (1 + 0.1 * wide[:, None])
    c = mixed(c, C["dark"], 0.5 * smooth(0.35, 0.95, B["round"] + 0.5 * wide) * trunk)
    c = mixed(c, C["dark"] * 0.9, 0.92 * pattern(S, B, wide, wob) * (1 - 0.7 * B["head"]))
    c = mixed(c, C["pale"], 0.95 * belly)
    socks, hoof = g.get("socks", 0), A.foot_kind(g) == "hoof"
    if socks or hoof:
        c = mixed(c, C["ink"] if socks >= 0 else C["pale"], 0.92 * limb * smooth(0.5, 0.66, B["leg"] + 0.06 * wob))
    if hoof:
        c = mixed(c, col("#2b201c"), limb * smooth(0.95, 0.98, B["leg"]))
    c = mixed(c, C["ink"], (B["kind"] == 0) * trunk * smooth(0.09, 0.05, B["share"]) * fur)
    e = np.array(H["eyes"]["at"])
    d = np.linalg.norm(np.stack([q[:, 0], m, q[:, 2]], 1) - e, axis=1) / H["eyes"]["r"]
    tip = max(x for x, _ in H["mouth"]["line"]) if H.get("mouth") else 0.6
    f = mixed(c, C["dark"], 0.5 * smooth(0.28, 0.42, q[:, 2] + 0.1 * wob) * smooth(0.45, 0.2, q[:, 0]))
    f = mixed(f, C["dark"], 0.35 * smooth(0.13, 0.07, m + 0.05 * wob) * smooth(0.35, 0.55, q[:, 0]) * smooth(tip, tip - 0.25, q[:, 0]))
    low = np.interp(q[:, 0], [-0.4, 0.3, tip], [-0.3, -0.24, -0.12])
    front = smooth(tip - 0.32, tip - 0.2, q[:, 0] - 0.5 * (q[:, 2] + 0.16) + 0.1 * wob) if H.get("mouth") and H.get("nose") else 0
    f = mixed(f, C["pale"], 0.95 * np.maximum(smooth(0.03, -0.05, q[:, 2] - low + 0.05 * wob), front))
    above = np.abs(q[:, 2] - e[2]) / np.maximum(d * H["eyes"]["r"], 1e-6)
    f = mixed(f, C["pale"], 0.75 * smooth(0.25, 0.8, above) * smooth(2.2, 1.7, d + 0.4 * wob) * smooth(1.35, 1.55, d))
    f = mixed(f, C["ink"] * 0.8, smooth(1.4, 1.15, d))
    return np.clip(c + (f - c) * B["head"][:, None], 0.002, 1)


# ------------------------------------------------------------------ the small solid pieces
DETAIL = ((3, 3), (4, 3), (8, 5))  # rows and columns of a piece: 10 triangles for a crowd, 14 for a scene, 60 for a portrait


def locks(p, way, normal, length, width, curl=0.22, sway=0.3, seed=1, blunt=0.0, detail=1, ridge=0.3):
    """Carved pieces: folded, pointed, with a ridge in the middle. blunt: 0 a lock, 1 a feather (broad, round end). ridge: height of the fold.
    Returns vertices, triangles, normals, across (-1..1), along (0..1), index of the piece."""
    rng, n = np.random.default_rng(seed), len(p)
    rows, cols = DETAIL[detail]
    way = unit(way)
    normal = unit(normal - way * (normal * way).sum(1, keepdims=True))
    side = np.cross(way, normal)
    length, width, curl = (np.broadcast_to(x, (n,)) for x in (length, width, curl))
    turn = rng.normal(0, sway, n)
    t = np.linspace(0, 1, rows + 1)[:-1]
    top = 0.34 + 0.24 * blunt
    outline = np.where(t < top, 0.55 + 0.45 * np.sin(np.minimum(t / top, 1) * np.pi / 2), np.maximum(1 - (t - top) / (1 - top), 0) ** (0.72 - 0.3 * blunt))
    u, high = (
        (np.array([-1, 0, 1.0]), np.array([-0.4 * ridge, ridge, -0.4 * ridge]))
        if cols == 3
        else (np.array([-1, -0.55, 0, 0.55, 1]), np.array([-0.4, 0.53, 1.0, 0.53, -0.4]) * ridge)
    )
    spine = lambda t: p + way * (length * t)[:, None] - normal * (curl * length * t * t)[:, None] + side * (turn * length * t * t)[:, None]
    x = [spine(a) + side * (width * 0.5 * o * k)[:, None] + normal * (width * o * h)[:, None] for a, o in zip(t, outline) for k, h in zip(u, high)] + [
        spine(1.0)
    ]
    across, along = np.append(np.tile(u, rows), 0), np.append(np.repeat(t, cols), 1)
    f, m = [], len(x)
    for i in range(rows - 1):
        for j in range(cols - 1):
            a = i * cols + j
            f += [[a, a + 1, a + cols + 1], [a, a + cols + 1, a + cols]]
    f += [[(rows - 1) * cols + j, (rows - 1) * cols + j + 1, m - 1] for j in range(cols - 1)]
    nr = np.stack([unit(normal + side * 0.95 * k) for k in across], 1)
    tris = (np.arange(n)[:, None, None] * m + np.array(f)[None]).reshape(-1, 3)
    return np.stack(x, 1).reshape(-1, 3), tris, nr.reshape(-1, 3), np.tile(across, n), np.tile(along, n), np.repeat(np.arange(n), m)


class Coat:
    """The skin and the pieces rooted in it: one mesh, one material."""

    def __init__(self, S, detail=1):
        self.S, self.detail, self.rows, self.count, self.pieces, self.triangles = S, detail, [], 0, 0, 0

    def add(self, v, t, n, paint, u=0.0, w=0.0, who=0.0):
        self.rows.append((v, np.asarray(t) + self.count, n, paint, *(np.broadcast_to(np.asarray(x, float), (len(v),)) for x in (u, w, who))))
        self.count, self.triangles = self.count + len(v), self.triangles + len(t)

    def grow(self, B, way, length, width, color=None, seed=1, dark=0.42, light=1.2, **shape):
        """Locks, feathers or scales rooted at these places: darker at the root, each a little apart from its neighbours."""
        c, k = natural(self.S, B) if color is None else color, len(B["p"])
        v, t, n, u, w, who = locks(B["p"] - B["n"] * 0.012, way, B["n"], length, width, seed=seed, detail=self.detail, **shape)
        rng = np.random.default_rng(seed + 50)
        tone = (dark + (light - dark) * smooth(0.02, 0.6, w)) * np.exp(rng.normal(0, 0.09, k))[who] * (1 - 0.28 * u * u)
        self.add(v, t, n, np.clip(np.broadcast_to(c, (k, 3))[who] * tone[:, None], 0.002, 1), u, w, rng.uniform(0.02, 1, k)[who])
        self.pieces += k

    def mesh(self, name, material):
        v, t, n, paint, u, w, who = (np.concatenate([r[k] for r in self.rows]) for k in range(7))
        return K.make_mesh(name, v, t, normals=n, attrs=dict(paint=paint, u=u, w=w, who=who), material=material)


def coat_material(sort="fur", dabs=0.0):
    """Skin and pieces share a material: the grain of the gouge along each piece, a fine grain on bare skin. The same for all the animals of a sort.
    dabs: seen from afar, the pieces that are gone are painted there, that many to the unit."""
    m = bpy.data.materials.get("LOOK_coat_" + sort + ("_far" if dabs else ""))
    if m:
        return m
    b = K.Shader("LOOK_coat_" + sort + ("_far" if dabs else ""))
    u, w, who, p = b.value("u"), b.value("w"), b.value("who"), b.local()
    piece = b.smooth(0.0, 0.01, who)
    if sort == "smooth":
        fine = b.noise(p, 24.0, detail=3.0)
        h = b.smooth(0.34, 0.1, b.cells(p, 9.0)) * 0.5 + fine * 0.3
        c = b.hsv(b.attr("paint"), v=0.92 + fine * 0.16)
        return b.finish(b.surface(c, rough=0.36, spec=0.45, coat=0.35, coat_rough=0.18, soft=0.1, soft_radius=(0.08, 0.04, 0.03), normal=b.bump(h, 0.35, 0.02)))
    grain = b.lerp(piece, b.noise(p, 30.0, detail=3.0) * 0.4 + 0.3, b.noise(b.join(u * 5.0, w * 0.9, who * 60.0), 1.0, detail=2.0))
    c = b.hsv(b.attr("paint"), v=0.82 + grain * 0.36)
    hard = sort == "scales"
    if dabs:
        near = b.cells(b.scale(p, (dabs * 0.6, dabs, dabs)), 1.0)
        c = b.hsv(c, v=b.lerp(piece, 1.12 - b.smooth(0.15, 0.75, near) * 0.38, 1.0))
        grain = b.lerp(piece, 1.0 - near, grain)
    s = b.surface(
        c, rough=0.45 if hard else 0.72, spec=0.35 if hard else 0.2, coat=0.12 if hard else 0.0, sheen=0.0 if hard else 0.25, normal=b.bump(grain, 0.4, 0.01)
    )
    return b.finish(s if hard else b.over(0.12, s, b.translucent(c)))


# ------------------------------------------------------------------ what grows on a body
def cone(parts, path, radii, color, tip=None, sides=8, slot=0, rings=0.0, turns=30, steps=4):
    path = K.curve(path, steps)
    r = np.interp(np.linspace(0, 1, len(path)), np.linspace(0, 1, len(radii)), radii)
    if rings:
        r = r * (1 + rings * np.abs(np.sin(np.linspace(0, 1, len(path)) * turns)) * np.linspace(1, 0.1, len(path)))
    v, t, n, a, _ = K.tube(path, r, sides)
    c = col(color) if isinstance(color, str) else np.asarray(color)
    e = c if tip is None else col(tip) if isinstance(tip, str) else np.asarray(tip)
    parts.add(v, t, n, slot=slot, paint=c + (e - c) * smooth(0.15, 0.95, a)[:, None])


HORNS = dict(  # paths in the head frame, thickness at five places
    lyre=([(-0.06, 0.2, 0.36), (-0.14, 0.32, 0.72), (-0.34, 0.5, 1.06), (-0.42, 0.5, 1.42), (-0.24, 0.36, 1.76)], (0.135, 0.125, 0.095, 0.058, 0.012)),
    sabre=([(-0.06, 0.18, 0.38), (-0.2, 0.22, 0.86), (-0.56, 0.26, 1.28), (-1.04, 0.28, 1.5)], (0.13, 0.115, 0.08, 0.045, 0.012)),
    ram=(
        [(-0.1, 0.26, 0.34), (-0.3, 0.6, 0.56), (-0.62, 0.86, 0.28), (-0.5, 0.92, -0.2), (-0.06, 0.94, -0.34), (0.22, 0.98, -0.08)],
        (0.2, 0.19, 0.155, 0.1, 0.02),
    ),
    screw=([(-0.08, 0.2, 0.36), (-0.16, 0.42, 0.74), (-0.42, 0.36, 1.08), (-0.5, 0.62, 1.42), (-0.74, 0.62, 1.84)], (0.14, 0.125, 0.1, 0.07, 0.012)),
    knobs=([(-0.1, 0.22, 0.38), (-0.14, 0.26, 0.62), (-0.18, 0.28, 0.82)], (0.085, 0.075, 0.08, 0.09, 0.05)),
)


def horns(parts, S, slot=0):
    g = S["genes"]
    level = g.get("horns", 0)
    if not level:
        return
    name = g.get("horn") or ("lyre", "sabre", "ram", "screw")[int(g.get("seed", 1)) // 4 % 4]
    path, thick = HORNS[name]
    size = (0.72 + 0.3 * level) * (0.85 if name == "ram" else 1.0)
    a = np.array(path[0])
    for s in (1, -1):
        pts = [from_head(S, (a + (np.array(p) - a) * size) * [1, s, 1]) for p in path]
        cone(
            parts,
            pts,
            np.array(thick) * S["s"] * (0.92 + 0.12 * level),
            "#e6d3a6",
            "#5d4130",
            sides=6 if S.get("light") else 10,
            rings=0.16,
            turns=34,
            slot=slot,
            steps=2 if S.get("light") else 5,
        )


def pinna(parts, base, out, ahead, length, width, inside, outside, cup=0.7, point=0.9, droop=0.1, slot=0):
    """An ear: a curved leaf of skin, light."""
    out, ahead = unit(out), unit(ahead)
    side = unit(np.cross(out, ahead))
    ahead = np.cross(side, out)
    rows, cols = 9, 6
    t, u = np.linspace(0, 1, rows), np.linspace(-1, 1, cols)
    w = width * (0.42 + 0.58 * np.sin(np.pi * np.clip(t * 0.62 + 0.12, 0, 1))) * np.maximum(1 - t ** (1.6 + 2.4 * (1 - point)), 0) ** (0.42 + 0.3 * point)
    g = np.empty((rows, cols, 3))
    for i in range(rows):
        bend = cup * (1 - 0.55 * t[i]) * 1.7
        a = u * bend
        g[i] = (
            base
            + out * length * t[i]
            - UP * droop * length * t[i] ** 2
            + side * (np.sin(a) / bend * w[i])[:, None]
            - ahead * (((np.cos(a) - 1) / bend + 1.0) * w[i] * 0.45)[:, None]
        )
    i, j = np.meshgrid(np.arange(rows - 1), np.arange(cols - 1), indexing="ij")
    a = (i * cols + j).ravel()
    f = np.concatenate([np.stack([a, a + 1, a + cols + 1], 1), np.stack([a, a + cols + 1, a + cols], 1)])
    front = g.reshape(-1, 3)
    n = K.vertex_normals(front, f)
    if np.mean(n @ ahead) < 0:
        f, n = f[:, ::-1], -n
    back = front - n * width * 0.06
    edge = smooth(0.55, 1.0, np.abs(np.tile(u, rows)))[:, None]
    ci, co = np.asarray(inside, float), np.asarray(outside, float)
    parts.add(front, f, n, slot=slot, paint=ci + (co - ci) * edge)
    parts.add(back, f[:, ::-1], -n, slot=slot, paint=co)


def ears(parts, S, C, slot=0):
    H, g = S["look"], S["genes"]
    if not H.get("ear") or g.get("coat") in ("scales", "smooth"):
        return
    sort, long, wide = H["ear"]
    grow = 0.72 + 0.95 * g.get("heat", 0.3)
    ax, s, round_ = S["axes"], S["s"], sort == "round"
    for k in (1, -1):
        base = from_head(S, np.array([-0.3, 0.37, 0.27] if round_ else [-0.36, 0.34, 0.26]) * [1, k, 1])
        out = (np.array([-0.15, 0.68, 0.72] if round_ else [-0.42, 0.78, 0.46 + 0.3 * g.get("heat", 0.3)]) * [1, k, 1]) @ ax
        pinna(
            parts,
            base,
            out,
            np.array([0.8, 0.4 * k, -0.05]) @ ax,
            s * long * grow,
            s * wide * grow**0.7,
            mixed(col("#dba68c"), C["coat"], 0.25),
            C["coat"] * 0.85,
            point=0.05 if round_ else 0.95,
            slot=slot,
        )


def nose(parts, S, color, slot=0):
    """A wet nose with its nostrils: a light model, the same for all, set at the end of the muzzle."""
    if not S["look"].get("nose"):
        return
    c, r, sort = S["look"]["nose"]

    def pad(q):
        m = q * [1, 1, 1]
        m[:, 1] = np.abs(m[:, 1])
        if sort == "cat":
            d = smin(egg(q, (0, 0, 0.25), (0.75, 0.95, 0.5)), egg(q, (0.1, 0, -0.35), (0.6, 0.42, 0.5)), 0.4)
            return -smin(-d, egg(m, (0.72, 0.5, -0.02), (0.5, 0.2, 0.17)), 0.1)
        if sort == "deer":
            d = smin(egg(q, (0, 0, 0.05), (0.9, 1.0, 0.85)), egg(m, (0.05, 0.55, 0.1), (0.75, 0.55, 0.7)), 0.3)
            return -smin(-d, egg(m, (0.7, 0.68, 0.12), (0.42, 0.24, 0.3)), 0.1)
        d = smin(egg(q, (0, 0, 0.1), (0.95, 0.85, 0.8)), egg(m, (0.0, 0.5, -0.05), (0.8, 0.52, 0.7)), 0.3)
        return -smin(-d, egg(m, (0.8, 0.5, -0.02), (0.5, 0.21, 0.24)), 0.1)

    v, t = K.decimate(*K.mesh_field(pad, (-1.2, -1.3, -1.25), (1.35, 1.3, 1.2), 0.07), 90 if S.get("light") else 300)
    v = from_head(S, v * np.array(r) + np.array(c))
    parts.add(v, t, None, slot=slot, paint=np.asarray(color))


def fan(coat, B, way, normal, length, width, inner, outer, seed=1, blunt=0.55, ridge=0.2):
    """A row of broad blades side by side, dark at the root and bright at the tip: tail feathers, a crest, plates of horn."""
    v, t, n, u, w, who = locks(B, way, normal, length, width, curl=0.04, sway=0.0, seed=seed, blunt=blunt, detail=coat.detail, ridge=ridge)
    c = mixed(np.tile(inner, (len(v), 1)), outer, smooth(0.2, 0.95, w)) * (0.86 + 0.28 * (who % 2))[:, None] * (1 - 0.25 * u * u)[:, None]
    rng = np.random.default_rng(seed)
    coat.add(v, t, n, np.clip(c, 0.002, 1), u, w, rng.uniform(0.02, 1, len(B))[who])
    coat.add(v - n * 0.004, t[:, ::-1], -n, np.clip(c * 0.9, 0.002, 1), u, w, rng.uniform(0.02, 1, len(B))[who])  # its other face
    coat.pieces += len(B)


def sail(parts, roots, tips, inner, outer, slot=3, scallop=0.14, steps=6):
    """Skin stretched between rays: between two of them, the edge draws back."""
    t = np.linspace(0, 1, steps)
    lines, rows = roots[:, None] + (tips - roots)[:, None] * t[None, :, None], []
    for a, b in zip(lines[:-1], lines[1:]):
        rows += [a, (a + b) / 2 - (a - a[:1] + b - b[:1]) / 2 * scallop * t[:, None]]
    g = np.stack(rows + [lines[-1]])
    m = len(g)
    i, j = np.meshgrid(np.arange(m - 1), np.arange(steps - 1), indexing="ij")
    a = (i * steps + j).ravel()
    f = np.concatenate([np.stack([a, a + 1, a + steps + 1], 1), np.stack([a, a + steps + 1, a + steps], 1)])
    x, u, ray = g.reshape(-1, 3), np.tile(t, m), np.repeat(np.arange(m) % 2 == 0, steps)
    c = np.clip(mixed(np.tile(inner, (len(x), 1)), outer, smooth(0.05, 0.95, u)) * np.where(ray, 0.72, 1.1)[:, None], 0.002, 1)
    n = K.vertex_normals(x, f)
    thick = (0.012 * ray * (1 - 0.7 * u))[:, None]  # the rays stand out
    parts.add(x + n * thick, f, n, slot=slot, paint=c)
    parts.add(x - n * (thick + 0.003), f[:, ::-1], -n, slot=slot, paint=c)


def fins(parts, S, C):
    """A sail on the back, another above and below the tail."""
    P, R, D, share, level = S["points"], S["radii"], S["depth"], S["length"] / S["length"][-1], S["genes"].get("fins", 1)
    warm = mixed(col("#ff9a4e"), C["pale"], 0.15)
    along = lambda u, a: np.stack([np.interp(u, share, a[:, k]) for k in range(3)], 1)
    for lo, hi, count, high, sign in (
        (0.02, 0.36, 11, 0.32 + 0.12 * level, 1),
        (0.02, 0.32, 10, 0.18 + 0.08 * level, -1),
        (0.42, 0.88, 13, 0.16 + 0.12 * level, 1),
    ):
        u = np.linspace(lo, hi, count)
        root = along(u, P) + UP * sign * (np.interp(u, share, R * D) * 0.85)[:, None]
        back = unit(along(u - 0.02, P) - along(u + 0.02, P))
        prof = np.sin(np.pi * (np.arange(count) + 0.6) / (count + 0.4)) ** 0.6
        sail(parts, root, root + unit(UP * sign + back * 0.9) * (high * prof)[:, None], C["coat"] * 0.8, warm)


def membrane(parts, S, C):
    """The skin of a glider, from the wrist to the ankle: its rays leave the flank."""
    level, r = S["genes"]["membrane"] / 3.0, S["radius"]
    for sgn in (1, -1):
        legs = sorted((L for L in S["limbs"] if L["side"] == sgn), key=lambda L: -L["path"][0][0])
        if len(legs) < 2:
            continue
        a, b = legs[0]["path"], legs[-1]["path"]
        u = np.linspace(0, 1, 12)[:, None]
        edge = (a[2] * 0.75 + a[3] * 0.25) * (1 - u) + (b[2] * 0.75 + b[3] * 0.25) * u
        edge = edge + np.array([0, sgn * r * 0.5 * level, 0]) * np.sin(np.pi * u) + UP * (0.55 - 0.3 * level) * a[0][2] * np.sin(np.pi * u) ** 0.8
        root = a[0] * (1 - u) + b[0] * u + np.array([0, sgn * r * 0.32, -r * 0.1])
        sail(parts, root, edge, C["coat"] * 0.75, mixed(col("#e9a389"), C["coat"], 0.35), scallop=0.05)


def gills(coat, S, C):
    """Plumes behind the head of a swimmer: stalks that carry small locks."""
    rng, parts = np.random.default_rng(4), K.Parts()
    for sgn in (1, -1):
        for k in range(3):
            foot, way = np.array([-0.5, 0.43, 0.2 - 0.17 * k]), unit(np.array([-0.62, 0.7, 0.55 - 0.45 * k]))
            pts = [from_head(S, q * [1, sgn, 1]) for q in (foot, foot + way * 0.4 + [0, 0.03, 0.08], foot + way * (0.78 - 0.1 * k))]
            cone(parts, pts, np.array([0.06, 0.045, 0.018]) * S["s"], C["dark"], "#d4657c", sides=6, steps=4, slot=1)
            path = K.curve(pts, 5)
            i = np.repeat(np.arange(2, len(path)), 5)
            tip = unit(np.gradient(path, axis=0))[i]
            d = unit(np.cross(tip, rng.normal(0, 1, (len(i), 3))) + tip * 0.6)
            v, t, n, u, w, who = locks(
                path[i], d, unit(np.cross(d, tip)), S["s"] * rng.uniform(0.2, 0.32, len(i)), S["s"] * 0.085, seed=k, curl=0.1, detail=coat.detail
            )
            coat.add(v, t, n, mixed(np.tile(col("#a53d58"), (len(v), 1)), col("#ffa3b2"), w), u, w, rng.uniform(0.02, 1, len(i))[who])
    return parts


def plates(coat, S, C):
    """Kites of horn along the back, in two staggered rows: the largest pieces of the coat, standing up."""
    P, R, D, along, r = S["points"], S["radii"], S["depth"], S["length"], S["radius"]
    count = max(6, int(along[-1] * 0.76 / (r * 0.5)))
    at = along[-1] * np.linspace(0.2, 0.96, count)
    p = np.stack([np.interp(at, along, P[:, k]) for k in range(3)], 1)
    front = unit(np.stack([np.interp(at + 0.2 * r, along, P[:, k]) for k in range(3)], 1) - p)
    high = r * (0.45 + 1.15 * S["genes"]["plates"]) * np.sin(np.pi * (np.arange(count) + 0.9) / (count + 0.8))
    row = np.where(np.arange(count) % 2, 1.0, -1.0)[:, None]
    root = p + UP * (np.interp(at, along, R * D) * 0.86)[:, None] + S["side"] * r * 0.13 * row
    way = unit(UP - front * 0.25 + S["side"] * row * 0.12)
    fan(coat, root, way, S["side"] * row + 0 * way, high, high * 0.95, C["dark"], col("#dcc795"), seed=4, blunt=0.3)


def dome(parts, S, dark, coat_c):
    """Domed shell of scutes over the trunk."""
    pts = S["points"]
    trunk = np.flatnonzero(S["kind"] == 1)
    a, b = pts[trunk[0]], pts[trunk[-1]]
    c = (a + b) * 0.5 + UP * S["radius"] * 0.06
    level = S["genes"]["shell"]
    half = np.array([np.linalg.norm(b - a) * 0.5 + S["radius"] * 0.42, S["radius"] * 1.22, S["radius"] * (1.24 + 0.14 * level)])
    f = unit(b - a)
    frame = np.array([f, S["side"], np.cross(f, S["side"])])
    v, t = K.ico(5)
    keep = v[:, 2] > -0.12
    scute = S["radius"] * 0.62
    rows = int(round(half[0] * 2 / scute)) + 1
    seeds = []
    for i in range(rows):
        x = -half[0] + (i + 0.5) / rows * 2 * half[0]
        for y in (0.0, -1.0, 1.0) if i % 2 == 0 else (-0.5, 0.5, -1.45, 1.45):
            seeds.append([x, y * scute * 1.12, 0])
    seeds = np.array(seeds)
    m = v * half
    # Measured over the dome: the way round the flanks counts, not the straight line.
    flat = np.stack([m[:, 0], np.arctan2(m[:, 1], np.maximum(m[:, 2], 0) + half[2] * 0.35) * half[1] * 1.15], 1)
    d = np.linalg.norm(flat[:, None] - seeds[None, :, :2], axis=2) / scute
    near = np.sort(d, 1)
    who = d.argmin(1)
    edge = near[:, 1] - near[:, 0]
    rise = smooth(0.02, 0.2, edge)
    knob = smooth(0.5, 0.0, near[:, 0])
    rim = smooth(0.1, -0.06, v[:, 2])
    p = v * (1 + (rise * 0.055 + knob * 0.05)[:, None]) * half * (1 + 0.07 * rim[:, None])
    p[:, 2] = np.where(v[:, 2] < 0, p[:, 2] * 0.6, p[:, 2])
    p = c + p @ frame
    used = t[keep[t].all(1)]
    ids, inv = np.unique(used, return_inverse=True)
    rings = 0.5 + 0.5 * np.sin(near[:, 0] * 22)
    light, deep = np.array(K.col("#c9a36a")), np.array(K.col("#5b4a2e"))
    tint = dark * 0.35 + deep * 0.65
    tone = tint + (light * 0.6 + coat_c * 0.4 - tint) * (smooth(0.1, 0.6, edge) * (0.55 + 0.25 * rings))[:, None]
    tone = tone * (0.4 + 0.6 * rise[:, None]) * (0.85 + 0.3 * K._hash(who, who * 3, who * 7, 5))[:, None]
    parts.add(p[ids], inv.reshape(-1, 3), None, paint=tone[ids])


def shell(parts, S, C, slot, light=False):
    """A dome of carved scutes."""
    heavy = K.Parts()
    dome(heavy, S, C["dark"] * 1.3, C["coat"])
    v, t, n, a = heavy.arrays()
    if not light:
        return parts.add(v, t, n, slot=slot, paint=a["paint"])
    v2, t2 = K.decimate(v, t, 2200)
    near = np.concatenate([((v[None] - v2[i : i + 200, None]) ** 2).sum(2).argmin(1) for i in range(0, len(v2), 200)])
    parts.add(v2, t2, None, slot=slot, paint=a["paint"][near])


# ------------------------------------------------------------------ eyes
def eye_material(inner, outer, size=0.52):
    """A deep eye: the iris lies under a clear dome, and its pupil is round and wide, the same for every animal. Seen along its own X axis."""
    key = "LOOK_eye_" + "".join("%02x" % int(255 * x) for x in inner)
    if bpy.data.materials.get(key):
        return bpy.data.materials[key]
    b = K.Shader(key)

    def turn(v):
        node = b.node("ShaderNodeVectorTransform", vector_type="VECTOR", convert_from="WORLD", convert_to="OBJECT")
        b.plug(v, node.inputs[0])
        return b.out(node)

    see = b.vec("NORMALIZE", turn(K.Sock(b, b.node("ShaderNodeNewGeometry").outputs["Incoming"])))
    up, p = b.vec("NORMALIZE", turn(b.normal())), b.local()
    r = b.node("ShaderNodeVectorMath", operation="REFRACT")
    b.plug(b.scale(see, -1.0), r.inputs[0])
    b.plug(up, r.inputs[1])
    r.inputs["Scale"].default_value = 1 / 1.34
    way, px = b.out(r), b.xyz(p)[0]
    _, y, z = b.xyz(b.vec("ADD", p, b.vec("SCALE", way, (0.7 - px) / b.math("MINIMUM", b.xyz(way)[0], -0.12))))
    d = b.math("SQRT", y * y + z * z)
    a = b.math("ARCTAN2", z, y)
    rays = b.noise(b.join(b.math("SINE", a) * 9.0, b.math("COSINE", a) * 9.0, d * 2.2), 1.0, detail=4.0, rough=0.65)
    c = b.hsv(b.blend(b.smooth(0.44, 0.74, d), tuple(inner), tuple(outer)), v=0.6 + rays * 0.8)
    c = b.blend(b.smooth(0.66, 0.78, d), c, "#140c08")
    c = b.blend(b.smooth(size * 0.72, size * 0.82, d) * -1.0 + 1.0, c, "#020202")
    c = b.blend(b.smooth(0.74, 0.62, px), c, "#241712")
    return b.finish(b.surface(c, rough=0.4, spec=0.35, coat=1.0, coat_rough=0.015), haze=False)


# ------------------------------------------------------------------ an animal
def bare(S, B):
    """Where nothing grows, 0..1: muzzle, around the eyes, hooves, under a shell."""
    H, q = S["look"], B["q"]
    near = np.linalg.norm(np.stack([q[:, 0], np.abs(q[:, 1]), q[:, 2]], 1) - H["eyes"]["at"], axis=1) / H["eyes"]["r"]
    edge = H.get("bare", 0.6)
    out = smooth(0.05, 0.3, B["head"]) * np.maximum(smooth(edge - 0.08, edge + 0.08, q[:, 0]), smooth(2.35, 1.75, near))
    out = np.maximum(out, smooth(0.82, 0.86, B["leg"]))
    if S["genes"].get("shell"):  # inside its dome
        P, r = S["points"][S["kind"] == 1], S["radius"]
        front = unit(P[-1] - P[0])
        w = (B["p"] - (P[0] + P[-1]) / 2) @ np.array([front, S["side"], np.cross(front, S["side"])]).T
        half = np.array([np.linalg.norm(P[-1] - P[0]) / 2 + r * 0.42, r * 1.22, r * (1.24 + 0.14 * S["genes"]["shell"])])
        out = np.maximum(out, smooth(0.98, 0.94, np.linalg.norm(w / half, axis=1)) * (w[:, 2] > -0.05 * r) * (B["limb"] < 0))
    if S["genes"].get("coat") == "scales":  # the belly
        out = np.maximum(out, (B["limb"] < 0) * smooth(-0.5, -0.6, B["round"]) * (1 - B["head"]))
    return out


def neck_of(B):
    return np.maximum((B["kind"] == 2) * (1 - B["head"]), smooth(0.8, 1.0, B["trunk"]) * (B["limb"] < 0) * (B["kind"] == 1) * (B["head"] < 0.5))


def coat_rules(S, size=1.0):
    """How the coat of a body grows. gap(B): between two pieces, 0 where nothing grows. shape(B, a): way, length and width of the pieces rooted there, and the
    options of `locks`. size: 1 as chosen by the owner, more for a lighter model."""
    g, r, s, bird = S["genes"], S["radius"] * size, S["s"] * size, S["head_kind"] == "beak"
    sort, fur = g.get("coat", "fur"), g.get("fur", 0.4)

    def gap(B):
        q = B["q"]
        if sort == "scales":
            a = 0.27 * r * np.interp(B["share"], [0, 0.3, 0.7, 1.0], [0.5, 0.9, 1.0, 0.8])
            a = np.where(B["limb"] >= 0, r * (0.21 - 0.08 * smooth(0.2, 0.7, B["leg"])), a)
        elif sort == "short":
            a = np.where(B["limb"] >= 0, r * (0.16 - 0.05 * smooth(0.2, 0.6, B["leg"])), 0.2 * r)
        else:
            a = np.where(B["limb"] >= 0, r * (0.186 - 0.068 * smooth(0.2, 0.6, B["leg"])), r * (0.235 + 0.06 * neck_of(B)))
            if bird:
                a = np.where((B["limb"] >= 0) & (B["leg"] > 0.42), 0.0, a)
        a = a + (np.interp(q[:, 0], [-0.4, 0.1, 0.5], [0.149, 0.096, 0.064]) * s - a) * smooth(0.05, 0.4, B["head"])
        return np.where(bare(S, B) > 0.5, 0.0, a)

    def shape(B, a):
        neck, head, body = neck_of(B), smooth(0.05, 0.4, B["head"]), B["limb"] < 0
        if sort == "scales":
            ridge = smooth(0.8, 0.97, B["round"]) * body * (1 - head)
            return (
                B["flow"] + B["n"] * (0.14 + 0.4 * ridge)[:, None],
                a * (1.75 + 0.6 * ridge),
                a * 1.55,
                dict(dark=0.5, light=1.16, blunt=0.45, sway=0.04, curl=0.1),
            )
        mane = neck * smooth(0.6, 0.85, B["round"])
        if bird:
            long, lift = a * (2.3 + 0.5 * neck) * (1 - 0.2 * head), 0.16 + 0.1 * neck
        elif sort == "short":
            long, lift = a * (1.7 + 2.2 * mane), 0.16 + 0.6 * mane
        else:
            under = 0.6 * smooth(0.2, -0.6, B["round"]) * body
            long = a * (2.7 + 1.5 * neck + under) * (1 - 0.25 * head) * (0.62 + 0.85 * fur * (1 - 0.65 * head))
            lift = (0.32 + 0.22 * neck + 0.1 * (fur > 0.8)) * (1 - 0.4 * head)
        more = dict(blunt=0.75 if bird else 0.0, sway=(0.1 if bird else 0.3) * (1 - 0.6 * head))
        return B["flow"] + B["n"] * lift[:, None], long, a * (1.55 if bird else 1.75), more

    return gap, shape


def grow(coat, S, v, t, n, size, outline=False):
    """The coat of a body: locks, feathers or scales, all the same carved piece. outline: only those that draw its shape from afar, on the neck, the back and
    the tail."""
    gap, shape = coat_rules(S, size)
    B, a = sow(S, v, t, n, gap, 60000, 4)
    if outline:
        on = (neck_of(B) > 0.3) | (B["round"] > 0.72) & (B["limb"] < 0) & (B["head"] < 0.3)
        B, a = {k: (x[on] if np.ndim(x) else x) for k, x in B.items()}, a[on]
    way, long, wide, more = shape(B, a)
    coat.grow(B, way, long, wide, seed=2, **more)


def tail_end(coat, S, C):
    """A brush at the end of the tail, or the open fan of a bird."""
    g, P, r, rng = S["genes"], S["points"], S["radius"], np.random.default_rng(3)
    if S["plan"]["tail"] < 0.05 or g.get("coat", "fur") not in ("fur", "short"):
        return
    d = unit(P[0] - P[min(3, len(P) - 1)])
    if S["head_kind"] == "beak":
        turn = np.linspace(-0.62, 0.62, 11)
        way = unit(d + np.cross(UP, d) * turn[:, None] + UP * 0.1)
        fan(
            coat,
            np.repeat((P[0] - d * 0.05)[None], 11, 0) + UP * (0.012 * np.cos(turn * 2.5))[:, None],
            way,
            np.tile(UP, (11, 1)),
            r * 1.55,
            r * 0.42,
            C["dark"],
            C["coat"],
            seed=5,
            blunt=0.9,
        )
        return
    k = 14 if S.get("light") else int(18 + 34 * min(1.0, g.get("tuft", 0.5)))
    way = unit(d + rng.normal(0, 0.34, (k, 3)))
    B = dict(p=P[0] + rng.normal(0, 0.045 * r, (k, 3)) - way * 0.15 * r, n=unit(rng.normal(0, 1, (k, 3))))
    coat.grow(
        B,
        way,
        r * rng.uniform(0.62, 1.05, k) * (0.55 + 0.5 * g.get("tuft", 0.5)),
        r * (0.38 if S.get("light") else 0.235),
        color=np.tile(C["ink"], (k, 1)),
        seed=5,
        dark=0.6,
        light=2.4,
        curl=0.25,
    )


def crest(coat, S, C):
    """A few feathers standing on the crown."""
    ax, u = S["axes"], np.linspace(0, 1, 9)
    at = from_head(S, np.stack([0.1 - 0.5 * u, 0.09 * np.sin(u * 40), 0.46 + 0 * u], 1))
    way = unit(ax[2] * 0.8 - ax[0] * (0.5 + 0.7 * u)[:, None])
    fan(coat, at, way, np.tile(ax[1], (9, 1)), S["s"] * (0.45 + 0.35 * np.sin(np.pi * (0.2 + 0.7 * u))), S["s"] * 0.17, C["dark"], C["pale"], seed=9, blunt=0.6)


def head_organs(parts, S, C):
    """What stands on the head: horns, ears, nose, beak, fangs, teeth, antennae, barbels. Slots of the parts: horn, skin, wet, veil, shell."""
    H, g, s, ax = S["look"], S["genes"], S["s"], S["axes"]
    at = lambda q, k=1: from_head(S, np.array(q, float) * [1, k, 1])
    horns(parts, S)
    ears(parts, S, C, 1)
    nose(parts, S, col("#241816"), 2)
    if H.get("beak"):
        cone(parts, [at(q) for q in ((0.42, 0, 0.05), (0.84, 0, 0.02), (1.08, 0, -0.3))], np.array([0.27, 0.2, 0.02]) * s, "#f0b549", "#7a4522", sides=12)
        cone(parts, [at(q) for q in ((0.4, 0, -0.2), (0.72, 0, -0.26), (0.88, 0, -0.33))], np.array([0.18, 0.12, 0.02]) * s, "#d99a3a", "#7a4522", sides=10)
    for k in (1, -1):
        if H.get("fangs"):
            c, size = H["fangs"]
            a = at(c, k)
            cone(parts, [a, a - ax[2] * s * size * 0.6, a - ax[2] * s * size], np.array([0.03, 0.022, 0.004]) * s, "#f6ead0", sides=6, steps=2)
        if H.get("teeth"):
            for x in np.linspace(*H["teeth"]):
                a, size = at((x, np.interp(x, [0.5, 0.95], [0.235, 0.135]), -0.165), k), s * 0.05
                cone(
                    parts, [a, a - ax[2] * size * 0.6, a - ax[2] * size - ax[0] * size * 0.25], np.array([0.24, 0.18, 0.02]) * size, "#f3e8cc", sides=5, steps=2
                )
        if g.get("antennae"):
            pts = [at(q, k) for q in ((0.1, 0.24, 0.36), (0.2, 0.4, 0.85), (0.6, 0.62, 1.12), (0.95, 0.7, 1.0))]
            cone(parts, pts, np.array([0.04, 0.03, 0.025, 0.05]) * s, C["dark"], C["pale"], sides=6, slot=1)
        if g.get("barbels"):
            pts = [at(q, k) for q in ((0.9, 0.16, -0.36), (1.0, 0.3, -0.7), (1.05, 0.34, -1.05))]
            cone(parts, pts, np.array([0.04, 0.03, 0.01]) * s, "#c4574b", sides=6, slot=1)


def dress(S, step=0.013, detail=1, budget=None):
    """Skin, coat and organs of a posed body. detail: fineness of a piece (see DETAIL). budget: None for the look as chosen, or a number of triangles, as an
    example of a lighter model: fewer and larger pieces; under 9 000 only those of its outline, the others painted; under 3 000 none. The number the game can
    afford is measured in Unreal, not here."""
    g, C, S["light"] = S["genes"], palette(S["genes"]), bool(budget)
    v, t = skin(S, step)
    n = K.vertex_normals(v, t)
    coat, hairy = Coat(S, 0 if budget else detail), g.get("coat", "fur") != "smooth"
    far = hairy and budget is not None and budget < 9000
    count = int(budget * (0.62 if budget < 3000 else 0.45 if far else 0.17 if hairy else 0.6)) if budget else 36000 if detail < 2 else len(t)
    v1, t1 = K.decimate(v, t, count) if count < len(t) else (v, t)
    n1 = K.vertex_normals(v1, t1)
    B = where(S, v1, n1)
    under = 0.72 + 0.28 * bare(S, B) if hairy and not far else np.ones(len(v1))  # darker under the locks
    coat.add(v1, t1, n1, natural(S, B) * under[:, None])
    skins = coat.triangles
    if hairy and not (budget and budget < 3000):
        grow(coat, S, v, t, n, 1.0 if not budget else 1.75 if far else max(1.0, math.sqrt(52000 / budget)), far)
    tail_end(coat, S, C)
    if S["head_kind"] == "beak":
        crest(coat, S, C)
    if g.get("plates", 0) > 0.05 and not g.get("shell"):
        plates(coat, S, C)
    parts = gills(coat, S, C) if S["look"].get("gills") else K.Parts()
    head_organs(parts, S, C)
    if g.get("fins"):
        fins(parts, S, C)
    if g.get("shell"):
        shell(parts, S, C, 4, bool(budget))
    if g.get("membrane"):
        membrane(parts, S, C)
    for L in S["limbs"] if not budget or budget > 9000 else ():
        for at, d, size in L["claws"]:
            a = at - d * size * 0.25
            path = [a, a + d * size * 0.55 + UP * size * 0.12, a + d * size - UP * size * 0.32]
            cone(parts, path, np.array([0.24, 0.19, 0.02]) * size, "#4a372d", "#17100d", sides=6, steps=3)
    return coat, parts, dict(skin=skins, coat=coat.triangles - skins, tufts=coat.pieces, organs=parts.triangles() if parts.count else 0, painted=far)


def materials():
    """Horn, bare skin, wet, veil, shell: the same for all the animals."""
    out = []
    for name in ("horn", "skin", "wet", "veil", "shell"):
        m = bpy.data.materials.get("LOOK_" + name)
        if not m:
            b = K.Shader("LOOK_" + name)
            c, p = b.attr("paint"), b.local()
            grain = b.noise(b.scale(p, (30.0, 30.0, 60.0)) if name == "horn" else p, 1.0 if name == "horn" else 26.0, detail=3.0)
            c = b.hsv(c, v=0.8 + grain * 0.4)
            if name == "wet":
                m = b.finish(b.surface(c, rough=0.34, spec=0.5, coat=0.5, coat_rough=0.18))
            elif name == "veil":
                m = b.finish(b.over(0.4, b.surface(c, rough=0.4, spec=0.35, coat=0.2), b.translucent(b.hsv(c, v=1.5))))
            else:
                m = b.finish(
                    b.surface(c, rough=0.55 if name != "shell" else 0.5, spec=0.35, sheen=0.2 if name == "skin" else 0.0, normal=b.bump(grain, 0.35, 0.008))
                )
        out.append(m)
    return out


def place_eyes(name, S, where=None, watch=None, detail=2):
    """The two eyes of a body, as objects. watch: a point they turn to, in the frame of the body."""
    iris, out = palette(S["genes"])["eye"], []
    glass = eye_material(iris * 0.62, iris * 0.34)
    iv, it = K.ico(2 + detail)
    dome = iv * (1 + 0.1 * smooth(0.55, 0.95, iv[:, :1]))
    for k, (c, r, ahead, up, _) in enumerate(eyes(S)):
        if watch is not None:
            ahead = unit(ahead * 0.55 + unit(np.asarray(watch) - c) * 0.45)
            up = unit(up - ahead * (up @ ahead))
        o = K.add_object("%s_eye%d" % (name, k), K.make_mesh(name + "_eye", dome, it, normals=K.vertex_normals(dome, it), material=glass), where)
        side = np.cross(up, ahead)
        o.matrix_world = Matrix([[ahead[i] * r, side[i] * r, up[i] * r, c[i]] for i in range(3)] + [[0, 0, 0, 1]])
        out.append(o)
    return out


def build(name, genes, pose=None, step=0.013, look=None, where=None, budget=None, watch=None, detail=1):
    """Animal from its genes, in the chosen look. Returns its root (an empty that holds its meshes) and what it is made of. pose: see evo_animals.skeleton.
    watch: a point it looks at, in its own frame. detail, budget: see dress."""
    S = bones(genes, pose, look if isinstance(look, dict) else None)
    coat, parts, facts = dress(S, min(step, 0.016), detail, budget)
    where = where or bpy.context.scene.collection
    root = bpy.data.objects.new(name, None)
    root.empty_display_size = 0.3
    where.objects.link(root)
    pieces = [
        K.add_object(
            name + "_coat",
            coat.mesh(
                name + "_coat",
                coat_material({"short": "fur"}.get(genes.get("coat"), genes.get("coat", "fur")), 3.4 / S["radius"] if facts.pop("painted") else 0),
            ),
            where,
        )
    ]
    if parts.count:
        pieces.append(K.add_object(name + "_organs", parts.mesh(name + "_organs", materials()), where))
    pieces += place_eyes(name, S, where, watch, 0 if budget else detail)
    for o in pieces:
        o.parent = root
    facts.update(
        eyes=sum(len(o.data.polygons) for o in pieces[-2:]),
        length=round(float(S["length"][-1] + 1.3 * S["s"]), 2),
        height=round(float(S["skull"][2] + S["s"]), 2),
        legs=S["pairs"],
    )
    facts["total"] = facts["skin"] + facts["coat"] + facts["organs"] + facts["eyes"]
    root["skull"], root["scale_of_head"] = tuple(S["skull"]), float(S["s"])
    return root, facts


def tile(name, genes, pose, cache, where=None, step=0.013, **options):
    """A copy of an animal, sharing its meshes with every other copy in the same pose."""
    key = (name, tuple(sorted((pose or {}).items())))
    if key not in cache:
        cache[key] = build(name, genes, pose, step, where=where, **options)
        return cache[key][0]
    root = bpy.data.objects.new(name, None)
    (where or bpy.context.scene.collection).objects.link(root)
    for child in cache[key][0].children:
        o = child.copy()
        (where or bpy.context.scene.collection).objects.link(o)
        o.parent = root
    return root
