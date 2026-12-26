"""Evolution, 3D universe proposals: gentler heads and fine coats on the realistic animals of evo_animals.py.

Owner, 26/12/2026: keep the realistic look, make the heads cuter; it is not a game for children. What makes a real young animal cute, and nothing
more: a round forehead, a short muzzle, large dark eyes that look at something, no brow that frowns, a fine coat. A face is a few numbers in half
sizes of the head (x forward, y left, z up); an animal takes one with the gene `face`. Without it, evo_animals.py draws its former head.
The strange faces (stalks, trunk) follow the same rules. scene_beasts.py draws.
"""

import math

import bpy
import numpy as np
from mathutils import Matrix, Vector

import evo_animals as A
import evo_flora as F
import evo_kit as K
from evo_kit import smin, smooth, unit

UP = np.array([0.0, 0.0, 1.0])
FAWN = dict(
    skull=((-0.16, 0, 0.08), (0.8, 0.9, 0.82)),
    brow=((0.2, 0, 0.21), (0.52, 0.62, 0.48)),
    cheeks=((0.1, 0.55, -0.3), (0.46, 0.38, 0.4)),
    muzzle=((0.6, 0, -0.27), (0.47, 0.35, 0.32)),
    tip=((0.9, 0, -0.26), (0.21, 0.23, 0.21)),
    lips=((0.85, 0.15, -0.37), (0.23, 0.165, 0.155)),
    jaw=((0.46, 0, -0.52), (0.42, 0.24, 0.13)),
    eye=(0.44, 0.475, -0.01),
    look=(0.82, 0.57, 0.0),
    size=0.272,
    lids=(37, -39),
    mouth=(-0.46, 0.36, 0.13, 0.95),  # height of the lips, where their corner is, how much it rises, where the split under the nose stands (0: none)
    nose=(1.0, -0.2, 1.22),  # place and size of the leather
    iris=("#2f170a", "#8f5524"),
    ears=(1.3, 1.12, 0.35),  # length and width against the former ones, how far to the side
    whiskers=7,
    mask="fawn",
)
FACES = dict(
    fawn=FAWN,
    kid=dict(  # long neck: the calf of a giraffe
        FAWN,
        muzzle=((0.68, 0, -0.32), (0.52, 0.34, 0.3)),
        tip=((1.03, 0, -0.33), (0.22, 0.27, 0.21)),
        lips=((0.96, 0.15, -0.44), (0.24, 0.18, 0.15)),
        jaw=((0.56, 0, -0.56), (0.46, 0.25, 0.13)),
        eye=(0.36, 0.53, 0.02),
        look=(0.74, 0.67, 0.0),
        size=0.262,
        mouth=(-0.52, 0.42, 0.13, 1.1),
        nose=(1.16, -0.27, 0.9),
        ears=(1.15, 1.0, 0.75),
        whiskers=0,
    ),
    lamb=dict(  # wool: the face comes out of it
        FAWN,
        cheeks=((0.08, 0.58, -0.28), (0.5, 0.42, 0.44)),
        muzzle=((0.56, 0, -0.27), (0.46, 0.38, 0.33)),
        size=0.285,
        eye=(0.45, 0.46, -0.02),
        iris=("#120a08", "#3c2618"),
        ears=(0.8, 1.05, 0.9),
        whiskers=5,
        mask="lamb",
    ),
    gecko=dict(  # scales: a wide head, a wide smile, eyes that stand out
        FAWN,
        skull=((-0.12, 0, 0.0), (0.8, 0.92, 0.68)),
        brow=((0.25, 0, 0.06), (0.56, 0.7, 0.46)),
        cheeks=((0.12, 0.52, -0.22), (0.52, 0.42, 0.34)),
        muzzle=((0.56, 0, -0.16), (0.5, 0.52, 0.33)),
        tip=((0.86, 0, -0.16), (0.24, 0.38, 0.24)),
        lips=None,
        jaw=((0.42, 0, -0.38), (0.56, 0.48, 0.17)),
        eye=(0.36, 0.6, 0.15),
        look=(0.72, 0.68, 0.12),
        size=0.33,
        lids=(46, -44),
        mouth=(-0.31, 0.02, 0.24, 0),
        nose=None,
        nostrils=(1.03, 0.13, -0.06),
        iris=("#4a2708", "#c98a2c"),
        slit=1.12,
        fangs=1,
        whiskers=0,
        mask="body",
    ),
    newt=dict(  # wet skin: half otter, half newt
        FAWN,
        skull=((-0.14, 0, 0.04), (0.8, 0.94, 0.76)),
        brow=((0.24, 0, 0.12), (0.54, 0.68, 0.48)),
        cheeks=((0.12, 0.54, -0.24), (0.52, 0.42, 0.38)),
        muzzle=((0.54, 0, -0.2), (0.48, 0.5, 0.33)),
        tip=((0.82, 0, -0.19), (0.24, 0.36, 0.23)),
        lips=None,
        jaw=((0.4, 0, -0.43), (0.54, 0.46, 0.17)),
        eye=(0.42, 0.58, 0.05),
        look=(0.76, 0.65, 0.06),
        size=0.262,
        lids=(44, -42),
        mouth=(-0.33, 0.1, 0.15, 0),
        nose=None,
        nostrils=(0.98, 0.12, -0.08),
        iris=("#0d0a0c", "#2f2016"),
        whiskers=0,
        mask="body",
        gills=1,
    ),
    chick=dict(  # beak: the round face of a young owl
        FAWN,
        skull=((-0.1, 0, 0.08), (0.84, 0.94, 0.86)),
        brow=((0.2, 0, 0.12), (0.56, 0.72, 0.62)),
        cheeks=((0.16, 0.5, -0.24), (0.5, 0.44, 0.46)),
        muzzle=((0.5, 0, -0.16), (0.36, 0.34, 0.34)),
        tip=None,
        lips=None,
        jaw=None,
        eye=(0.56, 0.42, 0.04),
        look=(0.93, 0.36, 0.0),
        size=0.3,
        lids=(48, -46),
        mouth=None,
        nose=None,
        beak=1.0,
        iris=("#1a0f08", "#6b4a1c"),
        ears=(0.55, 0.8, 0.0),
        whiskers=0,
        mask="disc",
    ),
    stalks=dict(  # strange: the eyes of a snail on a mammal
        FAWN,
        brow=((0.2, 0, 0.14), (0.52, 0.62, 0.46)),
        eye=(0.42, 0.98, 1.28),
        look=(0.95, 0.12, 0.05),
        size=0.33,
        lids=(52, -52),
        stalk=[((0.16, 0.36, 0.45), 0.2), ((0.24, 0.66, 0.92), 0.14), ((0.36, 0.93, 1.2), 0.2)],
        ears=(0.9, 1.2, 1.0),
        mask="body",
    ),
    trunk=dict(  # strange: a muzzle that never ends
        FAWN,
        eye=(0.42, 0.5, 0.1),
        muzzle=((0.62, 0, -0.24), (0.5, 0.36, 0.32)),
        tip=None,
        lips=None,
        size=0.235,
        trunk=[
            ((0.7, 0, -0.24), 0.33),
            ((1.25, 0, -0.42), 0.27),
            ((1.62, 0, -1.0), 0.22),
            ((1.86, 0, -1.72), 0.18),
            ((2.3, 0, -2.1), 0.15),
            ((2.72, 0, -1.92), 0.13),
        ],
        mouth=None,
        nose=None,
        ears=(1.7, 1.3, 0.9),
        whiskers=0,
        mask="body",
    ),
)
_old = {k: getattr(A, k) for k in ("head_shape", "head_distance", "paint", "ear")}
_face = None  # face of the animal being built: ears do not know their body


def face(S):
    return FACES.get(S["genes"].get("face"))


def lip(q, X):
    """Height of the line of the lips."""
    low, back, rise, front = X["mouth"]
    z = low - 0.02 * smooth(back + 0.14, back + 0.44, q[:, 0]) + rise * smooth(back + 0.3, back, q[:, 0])
    return z + (0.075 * np.exp(-((q[:, 1] / 0.075) ** 2)) * smooth(front - 0.15, front, q[:, 0]) if front else 0)


def head_shape(S):
    H, X = dict(_old["head_shape"](S)), face(S)
    if X:
        H.update(
            eye=X["eye"],
            look=X["look"],
            eye_size=X["size"],
            lids=X["lids"],
            long=0.0,
            thin=1.0,
            beak=0.0,
            hunter=0.0,
            nostril=(9, 9, 9),
            nose=(9, 9, 9),
            mouth=(9, 9, 9),
        )
    return H


def chain(q, points):
    """Distance to a soft tube through points with their radii."""
    path = K.curve([p for p, _ in points], 5)
    radii, d = np.interp(np.linspace(0, len(points) - 1, len(path)), np.arange(len(points)), [r for _, r in points]), None
    for a, b, ra, rb in zip(path, path[1:], radii, radii[1:]):
        e = A.bone(q, a, b, ra, rb)
        d = e if d is None else np.minimum(d, e)
    return d


def head_distance(S, p):
    X = face(S)
    if not X:
        return _old["head_distance"](S, p)
    q, s = A.to_head(S, p), S["head"][2]
    m = q * [1, 1, 1]
    m[:, 1] = np.abs(m[:, 1])
    d = A.egg(q, *X["skull"])
    for part, k in (("brow", 0.3), ("cheeks", 0.3), ("muzzle", 0.2), ("tip", 0.12), ("lips", 0.08), ("jaw", 0.09)):
        if X[part]:
            d = smin(d, A.egg(m if part in ("cheeks", "lips") else q, *X[part]), k)
    if X.get("trunk"):
        rings = np.cos(np.linalg.norm(q - [0.6, 0, 0.2], axis=1) * 34) * smooth(1.0, 1.5, q[:, 0] - 0.5 * q[:, 2])
        d = smin(d, chain(q, X["trunk"]) + 0.014 * rings, 0.16)
    if X.get("stalk"):
        d = smin(d, chain(m, X["stalk"]), 0.22)
    if X["mouth"]:
        back, front = X["mouth"][1], X["mouth"][3]
        d = d + 0.03 * np.exp(-(((q[:, 2] - lip(q, X)) / 0.026) ** 2)) * smooth(back - 0.03, back + 0.09, q[:, 0])
        if front:
            low = X["mouth"][0] + 0.055
            split = smooth(front - 0.02, front + 0.03, q[:, 0]) * smooth(low - 0.02, low + 0.03, q[:, 2]) * smooth(low + 0.17, low + 0.11, q[:, 2])
            d = d + 0.02 * np.exp(-((q[:, 1] / 0.022) ** 2)) * split
    if X.get("nostrils"):
        d = np.maximum(d, -A.egg(m, X["nostrils"], (0.06, 0.028, 0.02)))
    d = d * s
    for c, r, look, up, sgn in A.eyes(S):
        w = p - c
        out = np.cross(look, up) * -sgn
        tilt = unit(up + out * 0.16)  # the lids fall a little outwards: gentle, never a frown
        top, low = (math.radians(a) for a in X["lids"])
        n1, n2 = -math.sin(top) * look + math.cos(top) * tilt, -(-math.sin(low) * look + math.cos(low) * up)
        far = np.linalg.norm(w, axis=1)
        d = smin(d, np.maximum(far - r * 1.16, -np.maximum(w @ n1, w @ n2)), 0.16 * r)
        cut = np.maximum(far - r * 1.5, np.maximum(w @ n1, w @ n2) - 0.02 * r)
        d = np.maximum(d, -np.maximum(cut, r * 0.3 - w @ look))
        d = np.maximum(d, -(far - r * 0.99))
    return d


def paint(S, B, bare=True):
    """The coat of the body as it was; the face in soft shades instead of hard patches. bare: the skin itself, with the rim of its lids."""
    c, X = _old["paint"](S, B), face(S)
    if not X:
        return c
    mix = lambda c, e, t: c + (np.asarray(e) - c) * np.clip(t, 0, 1)[:, None]
    earth = S["genes"].get("natural", 0)  # the same greys as the body (see paint in evo_animals.py)
    grey = lambda x: x + (np.full(3, x @ [0.3, 0.55, 0.15]) * [1.12, 1.0, 0.82] - x) * earth
    coat, dark, cream = (grey(x) for x in A.pigments(S["genes"].get("hue", 0.1), S["genes"].get("pigment", 0.5))[:3])
    q, p = B["face"], B["p"]
    m, wob = np.abs(q[:, 1]), K.fbm(p, 5.0, 3, 8) - 0.5
    eye = np.array(X["eye"])
    around = np.min([np.linalg.norm((q - eye * [1, k, 1]) * [0.8, 1, 1.1], axis=1) for k in (1, -1)], axis=0) / X["size"]
    if X["mask"] == "body":  # the pattern of the body goes on over the face
        h = mix(c, coat, 0.45 * smooth(0.1, 0.5, q[:, 0]))
        h = mix(h, cream, 0.95 * smooth(-0.2, -0.36, q[:, 2] + 0.08 * wob) * (q[:, 0] > -0.5))
    else:
        h = np.tile(coat, (len(p), 1)) * (1 + 0.16 * wob[:, None])
        h = mix(h, dark, 0.34 * smooth(0.45, 0.95, q[:, 2] + 0.2 * wob) + 0.2 * smooth(0.16, 0.05, m) * smooth(0.25, 0.7, q[:, 0]))
        if X["mask"] == "fawn":
            h = mix(h, cream, 0.95 * smooth(-0.24, -0.42, q[:, 2] + 0.1 * wob - 0.05 * smooth(0.6, 0.95, q[:, 0])))
            h = mix(h, cream, 0.55 * smooth(1.85, 1.18, around + 0.3 * wob))
        elif X["mask"] == "lamb":
            h = mix(h, cream, 0.75 * smooth(0.55, 0.1, q[:, 2] + 0.2 * wob))
            h = mix(h, dark, 0.5 * smooth(0.62, 0.95, q[:, 0]) * smooth(0.0, -0.2, q[:, 2]))
        else:  # the disc of a young owl
            h = mix(h, cream, 0.92 * smooth(2.1, 1.75, around + 0.35 * wob) * smooth(0.0, 0.3, q[:, 0]))
            h = mix(h, dark, 0.35 * smooth(1.35, 1.1, around + 0.2 * wob))
            h = mix(h, cream, smooth(-0.3, -0.45, q[:, 2] + 0.1 * wob))
    if X["mouth"]:
        back = X["mouth"][1]
        h = mix(h, K.col("#3a2520"), 0.75 * np.exp(-(((q[:, 2] - lip(q, X)) / 0.028) ** 2)) * smooth(back - 0.03, back + 0.09, q[:, 0]))
    if X.get("trunk"):
        h = mix(h, K.col("#c98f7a"), 0.7 * smooth(2.35, 2.75, q[:, 0]))
    if bare:  # around the eye the lids are bare skin: the coat itself stays pale
        h = mix(h, K.col("#2a1a16"), 0.95 * smooth(1.2, 1.07, around))
    near = smooth(0.45, 0.8, B["head"]) * smooth(-0.9, -0.45, q[:, 0])
    if X.get("stalk") or X.get("trunk"):
        near = np.maximum(near, smooth(0.12, 0.02, head_distance(S, p)) * smooth(-0.5, -0.1, q[:, 0]))
    return np.clip(mix(c, h, near), 0.002, 1)


def ear(parts, base, out, forward, length, width, color, inner="#e6a59b", droop=0.0):
    if _face:
        long, wide, aside = _face["ears"]
        out = out + np.array([0, np.sign(out[1]) * aside, -0.3 * aside])
        length, width, inner, droop = length * long, width * wide, "#d99a8b", droop + 0.12
    _old["ear"](parts, base, out, forward, length, width, color, inner, droop)


A.head_shape, A.head_distance, A.paint, A.ear = head_shape, head_distance, paint, ear


# ------------------------------------------------------------------ a fine coat: thin locks, short on the face, long on the neck
def pelt(S, v, t, n, rng, count=900000):
    g, X = S["genes"], face(S)
    p, _, tri = A.spread_points(v, t, count, 2, weight=1 + 5 * smooth(0.4, 0.9, A.locate(S, v, n)["head"]))
    nrm = unit(n[t[tri]].mean(1))
    B = A.locate(S, p, nrm)
    q, head, leg = B["face"], smooth(0.3, 0.8, B["head"]), B["leg"]
    root = S["length"][S["kind"] == 1][-1]
    neck, front = smooth(root - 0.2, root + 0.3, B["along"]) * (1 - head), head * smooth(-0.5, 0.35, q[:, 0])
    brush = (B["kind"] == 0) * smooth(0.13, 0.03, B["share"]) * min(1, g.get("tuft", 0))  # end of the tail
    if g.get("coat", "fur") == "short":
        long = 0.05 + 0.03 * neck + 0.16 * neck * smooth(0.75, 0.95, B["high"]) * (g.get("mane", 0) > 0)
        long = long * (1 - head) + 0.05 * head
    else:
        k = 0.4 + 1.3 * g.get("fur", 0.45)  # about 1 for the fur of a fox
        long = k * (0.15 + 0.1 * neck + 0.1 * smooth(0.1, -0.6, B["high"]) * (1 - head) * (leg < 0.2))
        long = long * (1 - 0.6 * smooth(0.25, 0.65, leg) * (1 - head))
        side = np.abs(q[:, 1])
        cheek = head * smooth(0.45, 0.7, side) * smooth(0.3, -0.1, q[:, 0]) * smooth(0.3, -0.15, q[:, 2])
        crown = head * smooth(0.6, 0.85, q[:, 2]) * smooth(0.45, 0.2, side) * smooth(0.45, 0.2, q[:, 0])
        long = long * (1 - head) + head * k * (0.11 + 0.17 * cheek + 0.1 * crown)
        long = long * (1 - front) + front * (0.052 + 0.05 * smooth(0.35, 0.8, side) - 0.022 * smooth(0.6, 0.95, q[:, 0]))
        long = np.maximum(long, 0.13 * crown * k)
    long = long + 0.22 * brush
    bare = np.zeros(len(p), bool)
    for c, r, *_ in A.eyes(S):
        bare |= np.linalg.norm(p - c, axis=1) < r * 1.17
    if X["mouth"]:
        bare |= (np.abs(q[:, 2] - lip(q, X)) < 0.028) & (q[:, 0] > X["mouth"][1]) & (head > 0.5)
    if X["nose"]:
        x, z, k = X["nose"]
        bare |= (np.hypot(np.hypot((q[:, 0] - x - 0.06) * 0.75, q[:, 1]), (q[:, 2] - z) * 1.2) < 0.13 * k) & (head > 0.5)
    if X.get("trunk"):
        bare |= q[:, 0] - 0.2 * q[:, 2] > 1.55
    for L in S["legs"]:
        sole = S["foot"] * L["ankle"]
        bare |= (np.hypot(*(p - L["foot"])[:, :2].T) < sole * 1.6) & (p[:, 2] < L["foot"][2] + sole * 0.15)
    # Even without heaps: one lock per cell of a grid as fine as the coat is short.
    gap, keep = np.clip(long * 0.085, 0.0048, 0.0125), np.zeros(len(p), bool)
    for size in np.unique(np.round(gap, 3)):
        of = np.flatnonzero(~bare & (np.round(gap, 3) == size))
        _, first = np.unique(np.floor(p[of] / size).astype(int), axis=0, return_index=True)
        keep[of[first]] = True
    i = np.flatnonzero(keep)
    p, nrm, long, gap = p[i], nrm[i], long[i], gap[i]
    B = {k: x[i] for k, x in B.items()}
    # Locks lean together: noise of the scale of a lock, then a little of each. Wool curls much more.
    wool = g.get("wool", 0)
    lean = np.stack([K.noise(p, 16.0 - 7 * wool, 30 + k) for k in range(3)], 1) - 0.5
    calm = 1 - B["head"] * smooth(-0.3, 0.4, B["face"][:, 0])
    flow = unit(B["flow"] + lean * (0.75 + 1.5 * wool * calm)[:, None] + rng.normal(0, 0.09, (len(p), 3)))
    flow = unit(flow - nrm * (flow * nrm).sum(1, keepdims=True))
    lift, size = 0.26 + 0.3 * smooth(0.1, 0.24, long) + 0.2 * wool, long * rng.uniform(0.75, 1.2, len(p))
    w, tt, nf, share, index = K.leaves(
        p - nrm * 0.006, unit(flow + nrm * lift[:, None]), nrm, size, gap * 1.6, fold=0.1, curl=0.2 + 0.5 * wool, shape=0.34, sharp=True
    )
    tone = 1 + rng.normal(0, 0.11, len(p)) + 0.24 * (K.noise(p, 11.0, 3) - 0.5)
    c = paint(S, B, False)
    c = c + (A.pigments(g.get("hue", 0.1), g.get("pigment", 0.5))[1] - c) * (brush[i] * 0.9)[:, None]
    c = c[index] * tone[index][:, None] * (0.62 + 0.52 * share)[:, None]
    return w, tt, unit(nf * 0.2 + nrm[index] * 0.8), np.clip(c, 0, 1.1)


# ------------------------------------------------------------------ eyes, nose, beak, gills, hairs
def eye_material(name, top, low, slit=0.0):
    """Large, dark and wet: a wide pupil in a deep iris, lit by what surrounds it."""
    b = K.Shader(name)
    x, y, z = b.xyz(b.local())
    d = b.math("SQRT", y * y + z * z)
    fibres = b.noise(b.join(b.math("ARCTAN2", z, y) * 7.0, d * 2.0, 0.0), 1.0, detail=3.0)
    iris = b.hsv(b.blend(b.smooth(0.7, -0.9, z), top, low), v=0.6 + fibres * 0.75)
    hole = b.math("SQRT", (y * slit) ** 2.0 + (z * 0.8) ** 2.0) if slit else d
    c = b.blend(b.smooth(0.52, 0.62, hole), "#050305", iris)
    c = b.blend(b.smooth(0.74, 0.86, d), c, "#120a08")
    return b.finish(b.surface(c, rough=0.45, spec=0.3, coat=0.5, coat_rough=0.045), haze=False)


def leather(S, x, z, k):
    """The nose: a small wet pad with its nostrils."""

    def pad(q):
        m = q * [1, 1, 1]
        m[:, 1] = np.abs(m[:, 1])
        d = A.egg(q, (1.03, 0, -0.17), (0.1, 0.135, 0.085))
        d = smin(d, A.egg(m, (1.02, 0.07, -0.2), (0.095, 0.085, 0.075)), 0.05)
        d = smin(d, A.egg(q, (1.04, 0, -0.265), (0.06, 0.05, 0.05)), 0.05)
        d = -smin(-d, A.egg(m, (1.115, 0.07, -0.205), (0.06, 0.028, 0.026)), 0.012)
        d = -smin(-d, A.egg(m, (1.07, 0.14, -0.225), (0.05, 0.05, 0.016)), 0.012)
        return d + 0.012 * np.exp(-((q[:, 1] / 0.012) ** 2)) * smooth(-0.2, -0.24, q[:, 2])

    a, b = K.mesh_field(pad, (0.88, -0.24, -0.36), (1.2, 0.24, -0.04), 0.008)
    return S["skull"] + (((a - [1.0, 0, -0.2]) * k + [x, 0, z]) * S["head"]) @ S["axes"], b


def details(S, rng):
    """Beak, gills, whiskers and the down of the ears."""
    X, s, parts = face(S), S["head"][2], K.Parts()
    at = lambda *x: A.from_head(S, np.array(x, float))
    if X.get("beak"):
        k = X["beak"]
        for points, radii in (
            (((0.7, 0, -0.1), (0.7 + 0.24 * k, 0, -0.12), (0.7 + 0.34 * k, 0, -0.12 - 0.2 * k)), (0.21, 0.16, 0.02)),
            (((0.68, 0, -0.27), (0.68 + 0.13 * k, 0, -0.29), (0.68 + 0.21 * k, 0, -0.33)), (0.14, 0.1, 0.015)),
        ):
            A.cone(parts, [at(*p) for p in points], np.array(radii) * s, "#e0a24a", "#7a4a22", sides=14, slot=1)
    for sgn in (1, -1):
        if X.get("fangs"):  # two small tips under the lip
            y = 0.27 * sgn
            top = lip(np.array([[0.9, y, 0.0]]), X)[0]
            A.cone(parts, [at(0.88, y, top + 0.02), at(0.9, y, top - 0.05), at(0.89, y, top - 0.1)], np.array([0.032, 0.024, 0.004]) * s, "#fbf3df", slot=1)
        for k in range(X["whiskers"]):
            foot = at(0.86 + 0.09 * (k % 3) / 2, sgn * (0.27 - 0.02 * (k % 3)), -0.31 - 0.06 * (k // 3))
            way = unit(np.array([0.25 - 0.22 * (k % 3), sgn, 0.12 - 0.22 * (k // 3) + rng.normal(0, 0.05)])) @ S["axes"]
            long = s * rng.uniform(0.75, 1.15)
            path = K.curve([foot, foot + way * long * 0.5, foot + way * long - UP * long * 0.22], 5)
            a, b, c, _, _ = K.tube(path, np.linspace(0.0019, 0.0003, len(path)), 4)
            parts.add(a, b, c, paint=K.col("#cbb9a4"))
        if X.get("gills"):  # three plumes on each side of the neck, like those of a young newt
            for k in range(3):
                foot = at(-0.42, sgn * 0.72, 0.34 - 0.3 * k)
                way = unit(np.array([-0.55, sgn * 0.75, 0.62 - 0.42 * k])) @ S["axes"]
                path = K.curve([foot, foot + way * s * 0.5 + UP * 0.02, foot + way * s * 1.05 - UP * s * 0.14], 7)
                a, b, c, _, _ = K.tube(path, np.linspace(0.05, 0.012, len(path)) * s * 1.6, 7)
                parts.add(a, b, c, slot=2, paint=K.col("#b9525c"))
                i = np.repeat(np.arange(1, len(path)), 5)
                aside = unit(np.cross(way, rng.normal(0, 1, (len(i), 3))) + way * 0.5)
                a, b, c, share, _ = K.leaves(
                    path[i], aside, np.tile(way, (len(i), 1)), s * rng.uniform(0.16, 0.26, len(i)), 0.022, fold=0.1, curl=0.2, shape=0.4
                )
                parts.add(a, b, c, slot=2, paint=np.array(K.col("#d5616b")) * (0.8 + 0.4 * share[:, None]))
        if S["genes"].get("coat", "fur") in ("fur", "short") and X["ears"][0] > 0.7:
            aside = X["ears"][2]
            out = unit((np.array([-0.25, 0.75, 0.8]) * [1, sgn, 1]) @ S["axes"] + np.array([0, sgn * aside, -0.3 * aside]))
            ahead, count = unit(np.array([0.8, 0.45 * sgn, 0.05]) @ S["axes"]), 260
            foot = at(-0.42, sgn * 0.55, 0.62) + out * rng.uniform(0.02, 0.2, count)[:, None] * s * 1.4
            foot = foot + np.cross(out, ahead) * rng.normal(0, 0.12, count)[:, None] * s + ahead * 0.02 * s
            way, long = unit(out + ahead * 0.35 + rng.normal(0, 0.22, (count, 3))), s * rng.uniform(0.16, 0.42, count)
            a, b, c, _, _ = K.leaves(foot, way, np.tile(ahead, (count, 1)), long, 0.0075, fold=0.1, curl=0.2, shape=0.3, sharp=True)
            parts.add(a, b, c, paint=np.array(K.col("#ecd2bb")))
    return parts


def gaze(name, S, watch=None):
    """The nose and the eyes. watch: the point they look at."""
    X, objects = face(S), []
    if X["nose"]:
        b = K.Shader("EVO_Nose_" + name)
        grain = b.smooth(0.3, 0.05, b.cells(b.local(), 95.0))
        wet = b.surface(K.col("#241615"), rough=0.45, spec=0.4, coat=0.25, coat_rough=0.3, normal=b.bump(grain, 0.35, 0.004))
        a, c = leather(S, *X["nose"])
        objects.append(K.add_object(name + "_nose", K.make_mesh(name + "_nose", a, c, normals=K.vertex_normals(a, c), material=b.finish(wet, haze=False))))
    iv, it = K.ico(5)
    glass = eye_material("EVO_GentleEye_" + name, *X["iris"], X.get("slit", 0.0))
    for k, (e, r, look_, up, sgn) in enumerate(A.eyes(S)):
        if watch is not None:  # the lids stay where the bones put them, the iris turns to what the animal watches
            look_ = unit(look_ * 0.5 + unit(np.asarray(watch) - e) * 0.5)
            up = unit(up - look_ * (up @ look_))
        o = K.add_object(f"{name}_eye{k}", K.make_mesh("eye", iv, it, normals=iv, material=glass))
        side = np.cross(up, look_)
        o.matrix_world = Matrix([[look_[i] * r, side[i] * r, up[i] * r, e[i]] for i in range(3)] + [[0, 0, 0, 1]])
        objects.append(o)
    return objects


# ------------------------------------------------------------------ an animal
def beast(name, genes, pose=None, look=None, watch=None, shape=None, step=0.024, half=None, seed=5):
    """A realistic animal with one of these faces. watch: the point it looks at. shape(S): a last word on its bones. half: keeps what is ahead of
    x = half (two of them make an animal with a head at both ends). Returns its objects, its bones and its bounds."""
    global _face
    rng = np.random.default_rng(seed)
    S = A.skeleton(genes, pose, dict(dict(head=(0.57, 0.545, 0.55)), **(look or {})))
    if shape:
        shape(S)
    X = face(S)
    S["far"] = 2.0 if X.get("trunk") or X.get("stalk") else 1.0
    v, t = A.skin(S, step)
    n, mats, kind = K.vertex_normals(v, t), A.shared_materials(), genes.get("coat", "fur")
    ahead = lambda v, t: t if half is None else t[v[t][:, :, 0].mean(1) > half]
    objects = []
    add = lambda key, *a, **k: objects.append(K.add_object(name + "_" + key, K.make_mesh(name + "_" + key, *a, **k)))
    color = A.paint(S, A.locate(S, v, n)) * (0.8 if kind != "smooth" else 1)
    add("skin", v, ahead(v, t), normals=n, attrs=dict(paint=color), material=mats["smooth" if kind == "smooth" else "short"])
    if kind in ("fur", "short"):
        w, tt, nw, c = pelt(S, v, t, n, rng)
        add("coat", w, ahead(w, tt), normals=nw, attrs=dict(paint=c), material=mats["fur"])
    elif kind == "scales":
        cover = A.coat(S, v, t, n, genes.get("seed", 1))
        add("coat", cover["v"], ahead(cover["v"], cover["t"]), normals=cover["n"], attrs=dict(paint=cover["c"]), material=mats["scales"])
    _face, S["genes"] = X, dict(genes, tuft=0)  # the end of the tail belongs to the coat
    grown = A.organs(S, A.pigments(genes.get("hue", 0.1), genes.get("pigment", 0.5)))
    _face, S["genes"] = None, genes
    for key, parts in (("organs", grown), ("details", details(S, rng))):
        if parts.count:
            m = parts.mesh(name + "_" + key, [mats["short" if key == "organs" else "fur"], mats["horn"], mats["wet"]])
            objects.append(K.add_object(name + "_" + key, m))
    objects += gaze(name, S, watch)
    return objects, S, (v.min(0), v.max(0))


# ------------------------------------------------------------------ the place, the same for all
def stage(objects, S, close=False, wide=700, tall=700, samples=24):
    """A meadow, its light, and a camera that frames these objects in three quarters. S: bones of the animal the light and the focus are for."""
    way, rng = unit(np.array([5.6, -5.4, 0.0])), np.random.default_rng(5)  # from the animal to us
    bpy.context.view_layer.update()
    points = []
    for o in objects:
        v = np.empty(len(o.data.vertices) * 3, np.float32)
        o.data.vertices.foreach_get("co", v)
        m = np.array(o.matrix_world)
        used = np.empty(len(o.data.loops), np.int32)
        o.data.loops.foreach_get("vertex_index", used)
        points.append(v.reshape(-1, 3)[np.unique(used[::7])] @ m[:3, :3].T + m[:3, 3])
    points = np.concatenate(points)
    across = np.cross(UP, way)
    side, high = points @ across, points[:, 2]
    width, tall_ = np.ptp(side), np.ptp(high)
    head = S["skull"]
    if close:
        target, fit, far = head + UP * 0.12, S["head"][2] * 5.2, 5.0
    else:
        centre = points.mean(0)
        target = centre - across * (centre @ across - (side.min() + side.max()) / 2)
        target[2] = (high.min() + high.max()) / 2
        fit, far = max(tall_ * 1.13, width * 1.1), 9.0
    eye = target + way * far + UP * (0.5 if not close else 0.05)
    light = bpy.data.lights.new("Catch", "AREA")
    light.size, light.energy, light.color = 0.8, 95, (1.0, 0.97, 0.92)
    o = K.add_object("Catch", light)
    o.location = head + way * 2.4 + np.array([-0.9, -0.6, 1.6])
    o.rotation_euler = (Vector(head) - o.location).to_track_quat("-Z", "Y").to_euler()
    g = np.linspace(-30, 30, 60)
    gx, gy = np.meshgrid(g, g, indexing="ij")
    rise = 0.9 * smooth(6, 26, np.hypot(gx, gy).ravel()) * K.fbm(np.stack([gx.ravel(), gy.ravel()], 1), 0.16, 3, 5)
    ground = np.stack([gx.ravel(), gy.ravel(), rise], 1)
    i, j = np.meshgrid(np.arange(59), np.arange(59), indexing="ij")
    c = (i * 60 + j).ravel()
    tint = lambda p: np.array(K.col("#6d8248")) + (np.array(K.col("#9ea661")) - np.array(K.col("#6d8248"))) * K.fbm(p, 0.5, 3, 2)[:, None]
    soil = K.Shader("EVO_BeastGround")
    soil = soil.finish(soil.surface(soil.attr("paint"), rough=0.9), haze=False)
    K.add_object("ground", K.make_mesh("ground", ground, quads=np.stack([c, c + 60, c + 61, c + 1], 1), attrs=dict(paint=tint(ground)), material=soil))
    blades = F.grass_material("EVO_BeastGrass", tip="#c3cf74")
    source = K.library(
        "tuft", [bpy.data.objects.new("m", F.grass_clump(k + 1, 15, h, 0.1, 0.018, [blades], 0.45)) for k, h in enumerate((0.13, 0.17, 0.1, 0.21))]
    )
    count = 26000
    p = np.stack([rng.uniform(-14, 6, count), rng.uniform(-6, 14, count)], 1)
    p = np.c_[p, 0 * p[:, 0]]
    turn = rng.uniform(0, 2 * math.pi, count)
    turns = np.stack([np.cos(turn / 2), 0 * turn, 0 * turn, np.sin(turn / 2)], 1)
    K.scatter("grass", source, p, turns, rng.uniform(0.7, 1.3, count), rng.integers(0, 4, count), ground=tint(p))
    K.sky("#8fbfe8", "#f4e9d6", "#8d9a68", 0.75, camera_zenith="#9cc6e6", camera_horizon="#dfe9e2")
    K.sun((0.55, -0.65, 0.62), "#ffe2b8", 3.4, 2.5)
    K.sun((-0.85, 0.5, 0.45), "#ffcf9a", 1.5, 6.0, "Rim")
    lens = 36 * far / fit
    if not close:  # what is near looks larger: centre and fill the picture with what the camera really sees
        for _ in range(3):
            f = unit(target - eye)
            r = unit(np.cross(f, UP))
            u = np.cross(r, f)
            q = points - eye
            depth = q @ f
            x, y = (q @ r) / depth, (q @ u) / depth
            move = r * (x.min() + x.max()) / 2 + u * (y.min() + y.max()) / 2
            eye, target = eye + move * far, target + move * far
            lens = min(lens, 36 / (np.ptp(x) * 1.1), 36 / (np.ptp(y) * 1.12)) if _ == 0 else min(36 / (np.ptp(x) * 1.1), 36 / (np.ptp(y) * 1.12))
    K.camera(eye, target, lens, focus=float(np.linalg.norm(eye - head)), fstop=1.4)
    K.setup(wide, tall, samples, look="AgX - Medium High Contrast", exposure=0.1)
