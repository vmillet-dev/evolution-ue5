"""Evolution, 3D universe proposals: the bodies of the animals, from their genes. Nothing is modelled per species.

The lengths come from the game's own body plan (Tools/Art/Blender/body_plans.py mirrors the C++), the pose from the same rules as EvoSkeleton::Build: a
spine from the tail tip to the head, legs of two bones. Here too: the pigments of the lineages, and the species of the images. evo_look.py dresses them.

Lengths are in girths (the unit of the body plan). X forward, Y left, Z up, feet on Z = 0.
"""

import math
import os

import numpy as np

import evo_kit as K
from evo_kit import TAU, smooth, unit

UP = np.array([0.0, 0.0, 1.0])
_SOURCE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "body_plans.py")
_plans = {}
with open(_SOURCE, encoding="utf-8") as _f:
    # The formulas only: the file goes on by building its own sheet.
    exec(compile(_f.read().split("# ---------------------------------------------------------------- geometry helpers")[0], _SOURCE, "exec"), _plans)
raw_plan, body_plan = _plans["raw_plan"], _plans["body_plan"]


# ------------------------------------------------------------------ colours of the lineages
# The hue of a lineage picks its pigments among natural families instead of a raw rainbow: coat, dark of the pattern, belly, eyes.
FAMILIES = [
    (0.00, "#b4472f", "#4e1f1d", "#f3cfa6", "#f2b63c"),  # brick
    (0.07, "#d97a35", "#5c2b1a", "#fbe3c0", "#8bbf4a"),  # fox
    (0.13, "#d9a54f", "#6e4523", "#fbeecb", "#5b8f3e"),  # sand
    (0.21, "#a99a45", "#4a4321", "#eee6b8", "#e2892f"),  # olive straw
    (0.31, "#6f9a4a", "#28402a", "#dfe6ae", "#f0a63a"),  # moss
    (0.45, "#3f9a84", "#173d42", "#d6ecca", "#f2c14b"),  # lagoon
    (0.55, "#5b8fa8", "#22384d", "#e4ece4", "#e9a243"),  # slate
    (0.66, "#6d78a8", "#2b2c52", "#e8e3e6", "#f0c65a"),  # dusk
    (0.78, "#8d6391", "#3a2444", "#f0dcdc", "#9fd0a0"),  # plum
    (0.90, "#b9596b", "#4c1f31", "#f6d7cc", "#7fb7c9"),  # rose wood
    (1.00, "#b4472f", "#4e1f1d", "#f3cfa6", "#f2b63c"),
]


def pigments(hue, pigment=0.5):
    """Coat, dark, belly, eye (linear RGB). pigment: pale at 0, deep at 1 (the Pigment gene)."""
    hue = hue % 1.0
    hues = [f[0] for f in FAMILIES]
    out = []
    for k in range(1, 5):
        c = np.array([K.col(f[k]) for f in FAMILIES])
        out.append(np.array([np.interp(hue, hues, c[:, i]) for i in range(3)]))
    pale = np.array(K.col("#f4e8d2"))
    if pigment < 0.5:
        t = (0.5 - pigment) * 1.3
        out[0] = out[0] + (pale - out[0]) * t
        out[1] = out[1] + (out[0] - out[1]) * t * 0.6
    else:
        t = (pigment - 0.5) * 1.35
        out[0] = out[0] * (1 - t) + out[1] * t * 1.2
        out[2] = out[2] * (1 - 0.35 * t)
    return out


# ------------------------------------------------------------------ distances
def egg(p, c, r, axes=None):
    """Ellipsoid of half sizes r, in the frame axes (rows)."""
    q = p - np.asarray(c)
    if axes is not None:
        q = q @ np.asarray(axes).T
    r = np.asarray(r, float)
    a = np.linalg.norm(q / r, axis=-1)
    b = np.linalg.norm(q / (r * r), axis=-1)
    return a * (a - 1.0) / np.maximum(b, 1e-6)


def bone(p, a, b, ra, rb):
    ab = b - a
    t = np.clip((p - a) @ ab / max(ab @ ab, 1e-9), 0, 1)
    return np.linalg.norm(p - a - t[:, None] * ab, axis=-1) - (ra + (rb - ra) * t)


def spine_distance(p, S):
    """Distance to the swept spine, and where along it (index, continuous)."""
    best, where = np.full(len(p), 1e9), np.zeros(len(p))
    P, R, D = S["points"], S["radii"], S["depth"]
    for i in range(len(P) - 1):
        a, ab = P[i], P[i + 1] - P[i]
        t = np.clip((p - a) @ ab / max(ab @ ab, 1e-9), 0, 1)
        q = p - a - t[:, None] * ab
        depth = D[i] + (D[i + 1] - D[i]) * t
        # Section taller than wide (or flat for bodies lying on the ground).
        side = unit(np.cross(UP, ab / np.linalg.norm(ab)))
        y = q @ side
        rest = np.linalg.norm(q - y[:, None] * side, axis=-1) / depth
        d = np.hypot(y, rest) - (R[i] + (R[i + 1] - R[i]) * t)
        better = d < best
        best = np.where(better, d, best)
        where = np.where(better, i + t, where)
    return best, where


# ------------------------------------------------------------------ pose
LOOK = dict(
    leg_scale=0.8,
    head=(0.57, 0.47, 0.48),
    leg=0.155,
    thigh=1.75,
    foot=1.55,
    neck=(0.74, 0.56),
    tail=0.6,
    depth=1.08,
    legless=0.86,
    chest=0.16,
    belly=0.14,
    girth=1.06,
)


def skeleton(g, pose=None, look=None):
    """Bones at rest from the genes. pose: yaw and graze of the neck, alert, step (walk phase, 0: standing), tail (lift), curl."""
    L = dict(LOOK, **(look or {}))
    q = dict(yaw=0.0, graze=0.0, alert=0.0, step=None, tail=0.0, curl=0.0, twist=0.0)
    q.update(pose or {})
    B, rel = raw_plan(g), body_plan(g)
    r = 0.5 * B["girth"] * L["girth"] * (0.94 + 0.2 * g.get("fur", 0.2)) * (1 + 0.1 * g.get("lungs", 0.15))
    trunk, neck, tail, leg, pairs = B["trunk"], B["neck"], B["tail"], B["leg"] * L["leg_scale"], B["legs"]
    points, radii, depth, kind = [], [], [], []
    legs = []
    head_size = np.array(L["head"]) * [1 + 0.3 * g.get("browsing", 0), 1, 1] * (1 + 0.12 * (0.45 - g.get("size", 0.45)))
    head_size[1:] = np.maximum(head_size[1:], r * L["neck"][1] * 1.12)

    def add(p, rad, dep, k):
        points.append(np.asarray(p, float))
        radii.append(rad)
        depth.append(dep)
        kind.append(k)

    if pairs == 0:
        z = r * 0.98 * L["legless"]
        total = neck + trunk + tail
        n = 40
        wave = TAU / 2.7
        for i in range(n + 1):
            s = total * (1 - i / n)  # from the tail tip to the neck
            x = (neck + 0.5 * trunk) * 0.86 - s * 0.86
            y = 0.52 * min(1.0, s / 0.8) * math.sin(wave * s + 0.7) * (0.75 + 0.25 * min(1.0, s))
            lift = (0.42 + 0.4 * q["alert"]) * max(0.0, 1 - s / (neck + 0.75)) ** 2
            rad, dep, k = r, L["legless"], 1
            if s < neck:
                u = s / max(neck, 1e-3)
                rad, dep, k = r * K.mix(L["neck"][0], 1.0, u), K.mix(1.0, L["legless"], u), 2
            elif s > neck + trunk:
                u = (s - neck - trunk) / max(tail, 1e-3)
                rad, dep, k = r * K.mix(1.0, 0.13, u**0.9), K.mix(L["legless"], 1.0, u), 0
            add([x, y, rad * dep * 0.98 + lift], rad, dep, k)
        neck_tip = points[-1]
        d = unit(points[-1] - points[-2])
        d[2] = 0.05
        yaw = math.atan2(d[1], d[0]) * 0.4 + q["yaw"]
        head_dir = unit(np.array([math.cos(yaw), math.sin(yaw), -0.08 + 0.3 * q["alert"]]))
        centre = points[n // 2]
        side, trunk_up, hips = np.array([0, 1.0, 0]), UP, None
    else:
        biped = pairs == 1
        leg_r = L["leg"] * (0.75 + 0.35 * math.sqrt(rel["mass"] * 2 / pairs))
        ankle = L["foot"] * leg_r * 0.75
        z = leg * (0.8 if pairs >= 3 else 0.9) + ankle * 0.7 + r * 0.45
        pitch = math.radians(26) * (3 * B["balance"] - 2) if biped else 0.0
        axis = np.array([math.cos(pitch), 0, math.sin(pitch)])
        trunk_up = np.array([-math.sin(pitch), 0, math.cos(pitch)])
        side = np.array([0.0, 1.0, 0.0])
        hips = np.array([0, 0, z])
        centre = hips + axis * (0.15 * trunk if biped else 0)
        back, front = centre - axis * trunk * 0.5, centre + axis * trunk * 0.5
        if tail > 0:
            n, p = 14, back + axis * 0.15 * r
            chain = [p]
            for i in range(1, n + 1):
                u = i / n
                a = (-0.12 + 0.1 * u if biped else -0.45 + 0.6 * u) + q["tail"] * (0.4 + u) + q["curl"] * u * u * 4.2
                yaw = q["twist"] * u
                p = p + unit(-axis * math.cos(a) * math.cos(yaw) + side * math.sin(yaw) + UP * math.sin(a)) * tail / n
                chain.append(p)
            for i in range(n, -1, -1):
                u = i / n
                root = K.mix(0.86, L["tail"], float(smooth(0, 0.35, u)))
                rad = r * root * (1 - 0.84 * u)
                p = chain[i].copy()
                p[2] = max(p[2], rad)
                add(p, rad, K.mix(L["depth"], 1.0, min(1, 2 * u)), 0)
        else:
            for u in (0.95, 0.75, 0.45):
                add(back - axis * 0.75 * r * u, 0.8 * r * math.sqrt(1 - u * u), L["depth"], 0)
        n = 12
        for i in range(n + 1):
            u = i / n
            bump = lambda c, w: math.exp(-(((u - c) / w) ** 2))
            chest, belly = L["chest"] * bump(0.7, 0.2), L["belly"] * (bump(0.62, 0.22) - 0.6 * bump(0.15, 0.12))
            rad = r * (0.8 + 0.2 * math.sin(math.pi * (0.1 + 0.8 * u)) + chest)
            hump = g.get("hump", 0.0) * 0.42 * r * math.exp(-(((u - 0.5) / 0.2) ** 2))
            add(
                back + (front - axis * 0.3 * r - back) * u - trunk_up * (belly * rad - hump * 0.5),
                rad + hump * 0.35,
                L["depth"] + belly + 0.5 * chest + hump * 0.6,
                1,
            )
        base = front + trunk_up * 0.2 * r
        reach = head_size[2] * 0.75
        rise = 0.62 + 0.25 * min(1, neck / 1.5) + 0.35 * q["alert"]
        eat = max(-1.25, math.asin(np.clip((reach - base[2]) / max(neck, 1e-3), -1, 1)))
        a = K.mix(rise, eat, q["graze"])
        d = np.array([math.cos(a) * math.cos(q["yaw"]), math.cos(a) * math.sin(q["yaw"]), math.sin(a)])
        n = 7
        for i in range(1, n + 1):
            u = i / n
            w = K.mix(0.97, K.mix(*L["neck"], u), float(smooth(0, 0.35, u)))
            bow = axis * neck * 0.08 * math.sin(math.pi * u) * (1 - q["graze"])
            add(base + d * neck * u + bow, r * min(w, 1), K.mix(L["depth"], 1.0, min(1, 2 * u)), 2)
        neck_tip = points[-1]
        a = -0.12 - 0.85 * q["graze"] + 0.3 * q["alert"]
        yaw = q["yaw"] * 1.35
        head_dir = np.array([math.cos(a) * math.cos(yaw), math.cos(a) * math.sin(yaw), math.sin(a)])
        thigh = leg_r * L["thigh"]
        for k in range(pairs):
            x = 0.0 if biped else trunk * K.mix(0.34, -0.34, k / (pairs - 1))
            hind = biped or x < 0
            for sgn in (1, -1):
                hip = (hips if biped else centre + axis * x) + side * sgn * r * 0.6 - trunk_up * r * 0.35
                phase = 0.0
                if q["step"] is not None:
                    phase = (q["step"] + (0 if sgn > 0 else 0.5) + (0 if biped else (k % 2) * 0.5)) % 1.0
                    ahead = (0.5 - phase / 0.6) if phase < 0.6 else -0.5 + float(smooth(0, 1, (phase - 0.6) / 0.4))
                    lift = 0.0 if phase < 0.6 else 0.22 * math.sin(math.pi * (phase - 0.6) / 0.4)
                else:
                    ahead, lift = (0.05 if sgn > 0 else -0.09) * (1 if hind else -1), 0.0
                splay = leg * (0.1 + 0.07 * max(0, pairs - 2))
                foot = np.array([hip[0] + 0.85 * leg * ahead, sgn * (r * 0.6 + splay), ankle + lift * leg])
                span = foot - hip
                reach = np.linalg.norm(span)
                upper = max(leg * 0.53, reach * 0.505)
                bend = math.sqrt(max(upper**2 - (reach / 2) ** 2, 0))
                out = np.array([1.0 if hind else -1.0, sgn * (0.12 if pairs < 3 else 1.3), 0.25 if pairs < 3 else 0.9])
                out = unit(out - unit(span) * (out @ unit(span)))
                knee = hip + span * 0.5 + out * bend
                legs.append(dict(hip=hip, knee=knee, foot=foot, thigh=thigh, shin=leg_r * 1.08, ankle=leg_r * 0.82, side=sgn, hind=hind, lift=lift, pair=k))
    S = dict(
        points=np.array(points),
        radii=np.array(radii),
        depth=np.array(depth),
        kind=np.array(kind),
        legs=legs,
        neck_tip=neck_tip,
        head_dir=head_dir,
        head=head_size,
        radius=r,
        side=side,
        centre=centre,
        up=trunk_up,
        plan=B,
        rel=rel,
        trunk=trunk,
        pairs=pairs,
        foot=L["foot"],
        genes=g,
    )
    seg = np.linalg.norm(np.diff(S["points"], axis=0), axis=1)
    S["length"] = np.concatenate([[0], np.cumsum(seg)])
    f = head_dir
    s = unit(np.cross(UP, f))
    S["axes"] = np.array([f, s, np.cross(f, s)])  # rows: forward, left, up of the head
    S["skull"] = neck_tip + f * head_size[0] * 0.42 + S["axes"][2] * head_size[2] * 0.12
    return S


def foot_kind(g):
    if g.get("claws", 0):
        return "claws"
    if g.get("fins", 0):
        return "web"
    if g.get("hunter", 0) > 0.5 or g.get("climb", 0) > 0.3:
        return "paw"
    return "hoof"


# ------------------------------------------------------------------ points and patterns on a surface
def cells(p, scale, seed=0):
    """Distances to the two nearest points of a shuffled lattice (spots, patches), and a number per cell."""
    p = p * scale
    i = np.floor(p).astype(np.int64)
    f1, f2, name = np.full(len(p), 9.0), np.full(len(p), 9.0), np.zeros(len(p))
    for dx in (-1, 0, 1):
        for dy in (-1, 0, 1):
            for dz in (-1, 0, 1):
                j = i + [dx, dy, dz]
                h = [K._hash(j[:, 0], j[:, 1], j[:, 2], seed + k) for k in range(4)]
                d = np.linalg.norm(j + 0.12 + 0.76 * np.stack(h[:3], 1) - p, axis=1)
                nearer = d < f1
                f2 = np.where(nearer, f1, np.minimum(f2, d))
                name = np.where(nearer, h[3], name)
                f1 = np.where(nearer, d, f1)
    return f1, f2, name


def spread_points(v, t, count, seed=0, weight=None):
    """Even random points on a surface: position, normal, triangle."""
    a, b, c = v[t[:, 0]], v[t[:, 1]], v[t[:, 2]]
    f = np.cross(b - a, c - a)
    area = np.linalg.norm(f, axis=1) * 0.5
    if weight is not None:
        area = area * weight[t].mean(1)
    rng = np.random.default_rng(seed)
    edges = np.cumsum(area)
    pick = np.searchsorted(edges, (np.arange(count) + rng.uniform(0, 1, count)) / count * edges[-1])
    pick = np.minimum(pick, len(t) - 1)
    r1, r2 = np.sqrt(rng.uniform(0, 1, count)), rng.uniform(0, 1, count)
    p = a[pick] * (1 - r1)[:, None] + b[pick] * (r1 * (1 - r2))[:, None] + c[pick] * (r1 * r2)[:, None]
    return p, unit(f[pick]), pick


# ------------------------------------------------------------------ genes
GENES = dict(
    legs=2, body=0.2, neck=0.25, tail=0.4, leglen=0.5, tail_level=1, size=0.45, hue=0.1, pigment=0.5, fur=0.4, coat="fur", vision=0.4, heat=0.3, seed=1
)


def genome(**changes):
    return dict(GENES, **changes)


# ------------------------------------------------------------------ species of the images
# Lineages of the proposals. Names already in the game keep their hue; every value is a gene or a neutral marker.
SPECIES = {
    "soloudor": genome(hue=0.07, fur=0.45, pattern="spots", socks=1, mask=0.6, tuft=1.0, horns=1, seed=3),
    "pimulis": genome(hue=0.9, fur=0.3, pattern="stripes", pattern_scale=0.9, size=0.4, leglen=0.45, heat=0.35, vision=0.6, socks=-1, seed=12, body=0.16),
    "lumedor": genome(
        body=0.3,
        neck=0.9,
        tail=0.35,
        leglen=0.85,
        size=0.7,
        hue=0.13,
        coat="short",
        fur=0.15,
        pattern="patches",
        pattern_scale=1.1,
        browsing=0.8,
        tuft=1.0,
        heat=0.6,
        seed=4,
    ),
    "skarfang": genome(
        legs=1,
        body=0.3,
        neck=0.35,
        tail=0.75,
        leglen=0.78,
        tail_level=2,
        size=0.45,
        hue=0.0,
        coat="scales",
        pattern="stripes",
        hunter=1,
        bands=1,
        heat=0.1,
        fur=0,
        claws=1,
        seed=7,
    ),
    "fenouko": genome(
        legs=3,
        body=0.55,
        neck=0.08,
        tail=0.2,
        leglen=0.18,
        size=0.35,
        claws=1,
        hue=0.21,
        pigment=0.7,
        fur=0.3,
        pattern="stripes",
        insects=0.7,
        plates=0.6,
        vision=0.2,
        heat=0.2,
        seed=8,
    ),
    "kelbodor": genome(
        legs=4, body=0.72, neck=0.12, tail=0.3, leglen=0.3, size=0.6, shell=2, hue=0.55, coat="scales", fur=0, pattern="speckles", heat=0.0, seed=2
    ),
    "naloubi": genome(
        body=0.75, neck=0.1, tail=0.85, leglen=0.22, tail_level=2, hue=0.45, coat="smooth", fur=0, fins=2, pattern="spots", pattern_scale=0.8, heat=0.0, seed=6
    ),
    "brioumi": genome(
        legs=1, body=0.12, neck=0.3, tail=0.3, leglen=0.55, size=0.2, hue=0.62, fur=0.25, seeds=0.8, pattern="speckles", heat=0.1, tuft=1.2, seed=9
    ),
    "sinuel": genome(
        legs=0, body=0.85, neck=0.1, tail=0.55, size=0.35, hue=0.31, coat="scales", pattern="rosettes", pattern_scale=1.2, heat=0.0, fur=0, seed=5
    ),
    "nivelou": genome(
        hue=0.6,
        pigment=0.15,
        fur=1.0,
        size=0.75,
        leglen=0.4,
        body=0.28,
        neck=0.2,
        tail=0.2,
        horns=2,
        pattern="saddle",
        contrast=0.5,
        mane=0.8,
        heat=0.0,
        lungs=0.8,
        seed=15,
    ),
    "corallin": genome(
        body=0.7,
        neck=0.1,
        tail=0.8,
        leglen=0.2,
        tail_level=2,
        hue=0.04,
        coat="smooth",
        fur=0,
        fins=2,
        pattern="stripes",
        pattern_scale=1.1,
        heat=0.0,
        seed=16,
        contrast=0.9,
    ),
    "dromar": genome(
        hue=0.06,
        pigment=0.4,
        coat="short",
        fur=0.05,
        hump=1.0,
        heat=1.0,
        leglen=0.72,
        neck=0.42,
        body=0.24,
        size=0.55,
        tail=0.45,
        tuft=1.0,
        pattern="saddle",
        contrast=0.75,
        socks=-1,
        vision=0.55,
        seed=21,
    ),
    "mousselin": genome(
        hue=0.66,
        pigment=0.42,
        fur=0.85,
        size=0.4,
        leglen=0.35,
        body=0.14,
        neck=0.15,
        tail=0.15,
        horns=1,
        pattern="speckles",
        contrast=0.5,
        mane=0.5,
        heat=0.05,
        vision=0.5,
        seed=23,
    ),
    "cabrel": genome(
        hue=0.03,
        pigment=0.2,
        fur=0.5,
        size=0.5,
        leglen=0.6,
        body=0.2,
        neck=0.35,
        tail=0.12,
        horns=2,
        pattern="stripes",
        contrast=0.55,
        mane=0.4,
        heat=0.2,
        lungs=1.0,
        socks=1,
        seed=27,
    ),
    "velkar": genome(
        body=0.26,
        neck=0.16,
        tail=0.7,
        tail_level=2,
        leglen=0.5,
        size=0.5,
        hue=0.13,
        pigment=0.55,
        fur=0.35,
        hunter=1,
        pattern="rosettes",
        pattern_scale=0.9,
        heat=0.35,
        vision=0.6,
        tuft=0.6,
        seed=18,
    ),
    "volanel": genome(
        body=0.35,
        tail=0.9,
        tail_level=2,
        leglen=0.5,
        size=0.15,
        hue=0.78,
        fur=0.35,
        membrane=3,
        vision=0.95,
        climb=0.8,
        pattern="stripes",
        pattern_scale=0.8,
        heat=0.25,
        neck=0.2,
        seed=11,
    ),
}
