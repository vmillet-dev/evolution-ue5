"""Evolution, 3D universe proposals: animals grown from their genes.

One generator for every body. The lengths come from the game's own body plan (Tools/Art/Blender/body_plans.py mirrors the
C++), the resting pose from the same rules as EvoSkeleton::Build: a spine from the tail tip to the head, legs of two bones.
Around these bones a distance field gives one continuous skin; then, driven by genes, a coat (fur, short hair, scales, wet
skin), a pattern that follows the body and organs. Nothing is modelled per species.

Lengths are in girths (the unit of the body plan). X forward, Y left, Z up, feet on Z = 0.
"""

import math
import os

import bpy
import numpy as np

import evo_kit as K
from evo_kit import TAU, smin, smooth, unit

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


# ------------------------------------------------------------------ head
def head_shape(S):
    """Parts of the head in its own frame (half sizes = 1), from the diet genes."""
    g = S["genes"]
    hunter = g.get("hunter", 0.0)
    snout, beak, browse = g.get("insects", 0.0), g.get("seeds", 0.0), g.get("browsing", 0.0)
    long_ = 0.12 * browse + 0.55 * snout - 0.06 * hunter
    thin = 1 - 0.55 * snout
    H = dict(
        eggs=[
            ((-0.24, 0, 0.14), (0.66, 0.86, 0.88)),  # skull
            ((0.44 + long_ * 0.5, 0, -0.2), (0.62 + long_ * 0.6, 0.6 * thin + 0.05 * hunter, 0.52 * thin)),  # muzzle
            ((0.86 + long_, 0, -0.2), (0.24, 0.5 * thin, 0.42 * thin)),  # nose
            ((0.3 + long_ * 0.5, 0, -0.52), (0.6 + long_ * 0.5, (0.46 + 0.14 * hunter) * thin, 0.3)),
        ],  # jaw
        pairs=[
            ((-0.02, 0.5, -0.3), (0.42, 0.36, 0.46 + 0.1 * hunter)),  # cheeks
            ((0.14, 0.5, 0.56 + 0.02 * hunter), (0.32, 0.27, 0.17 + 0.05 * hunter)),
        ],  # brows
        mouth=(-0.42, 0.12, 1.1 + long_),
        nostril=(1.0 + long_, 0.24 * thin, -0.1),
        nose=(0.98 + long_, 0.0, -0.06),
        long=long_,
        thin=thin,
        beak=beak,
        hunter=hunter,
    )
    size = 0.27 * (0.8 + 0.75 * g.get("vision", 0.4))
    if hunter > 0.5:
        H.update(eye=(0.3, 0.5, 0.26), look=(0.86, 0.48, 0.1), eye_size=size * 0.92, lids=(26, -34))
    else:
        H.update(eye=(0.18, 0.67, 0.2), look=(0.56, 0.82, 0.05), eye_size=size * 1.04, lids=(53, -43))
    if beak > 0.2:
        H["eggs"][1] = ((0.3, 0, -0.16), (0.5, 0.52, 0.48))
        H["eggs"][2] = ((0.56, 0, -0.16), (0.2, 0.4, 0.38))
        H["eggs"][3] = ((0.2, 0, -0.46), (0.42, 0.42, 0.26))
    return H


def to_head(S, p):
    return ((p - S["skull"]) @ S["axes"].T) / S["head"]


def from_head(S, q):
    return S["skull"] + (np.asarray(q, float) * S["head"]) @ S["axes"]


def eyes(S):
    """Centre, radius, look and up directions of each eye, in the world."""
    H = S["head_shape"]
    out = []
    for sgn in (1, -1):
        c = from_head(S, np.array(H["eye"]) * [1, sgn, 1])
        look = unit((np.array(H["look"]) * [1, sgn, 1]) @ S["axes"])
        up = unit(S["axes"][2] - look * (S["axes"][2] @ look))
        out.append((c, H["eye_size"] * S["head"][2], look, up, sgn))
    return out


def head_distance(S, p):
    H = S["head_shape"]
    q = (p - S["skull"]) @ S["axes"].T
    s = S["head"]
    d = None
    for c, r in H["eggs"]:
        e = egg(q, np.array(c) * s, np.array(r) * s)
        d = e if d is None else smin(d, e, 0.34 * s[2])
    for c, r in H["pairs"]:
        m = q * [1, 1, 1]
        m[:, 1] = np.abs(m[:, 1])
        d = smin(d, egg(m, np.array(c) * s, np.array(r) * s), 0.3 * s[2])
    u = q / s
    # Mouth line and nostrils: small furrows.
    z0, start, end = H["mouth"]
    line = z0 + 0.1 * np.cos((u[:, 0] - start) * 2.2) - 0.04
    front = smooth(start - 0.02, start + 0.16, u[:, 0])
    if H["beak"] <= 0.2:
        d = d + 0.05 * s[2] * np.exp(-(((u[:, 2] - line) / 0.045) ** 2)) * front
        n = np.array(H["nostril"])
        d = d + 0.09 * s[2] * np.exp(-((np.abs(u[:, 1]) - n[1]) ** 2 / 0.006 + (u[:, 2] - n[2]) ** 2 / 0.008 + (u[:, 0] - n[0]) ** 2 / 0.05))
    for c, r, look, up, sgn in eyes(S):
        w = p - c
        top, low = (math.radians(a) for a in H["lids"])
        n1 = -math.sin(top) * look + math.cos(top) * up
        n2 = -(-math.sin(low) * look + math.cos(low) * up)
        lids = np.maximum(np.linalg.norm(w, axis=1) - r * 1.17, -np.maximum(w @ n1, w @ n2))
        d = smin(d, lids, 0.12 * r)
        d = np.maximum(d, -(np.linalg.norm(w, axis=1) - r * 0.99))
    return d


# ------------------------------------------------------------------ whole body
def foot_kind(g):
    if g.get("claws", 0):
        return "claws"
    if g.get("fins", 0):
        return "web"
    if g.get("hunter", 0) > 0.5 or g.get("climb", 0) > 0.3:
        return "paw"
    return "hoof"


def leg_distance(S, L, p):
    d = bone(p, L["hip"], L["knee"], L["thigh"], L["shin"])
    # Haunch: the mass that joins the leg to the trunk.
    d = smin(
        d,
        egg(p, L["hip"] * 0.62 + L["knee"] * 0.38 + np.array([0, -L["side"] * L["thigh"] * 0.25, L["thigh"] * 0.5]), np.array([1.35, 0.95, 1.6]) * L["thigh"]),
        L["thigh"] * 0.7,
    )
    d = smin(d, bone(p, L["knee"], L["foot"], L["shin"], L["ankle"]), L["shin"] * 0.6)
    return d


def foot_parts(S, L):
    """Toes of a foot: list of (centre, half sizes), and its claws (base, tip, radius)."""
    kind, r = foot_kind(S["genes"]), L["ankle"] * S["foot"]
    f = L["foot"]
    ground = f[2] - r * 0.75
    toes, claws = [], []
    if kind == "hoof":
        for t in (-1, 1):
            toes.append((np.array([f[0] + r * 0.34, f[1] + t * r * 0.36, ground + r * 0.42]), np.array([0.74, 0.4, 0.5]) * r))
    else:
        n = 3 if kind != "web" else 4
        spread = 0.42 if kind != "web" else 0.6
        toes.append((np.array([f[0] + r * 0.12, f[1], ground + r * 0.42]), np.array([0.72, 0.68, 0.46]) * r))
        for i in range(n):
            a = (i - (n - 1) / 2) * spread
            c = np.array([f[0] + r * (0.18 + 0.86 * math.cos(a)), f[1] + r * 0.98 * math.sin(a), ground + r * 0.27])
            toes.append((c, np.array([0.42, 0.25, 0.27]) * r))
            if kind in ("claws", "paw"):
                size = 0.55 + 0.35 * S["genes"].get("claws", 0) if kind == "claws" else 0.3
                d = np.array([math.cos(a), math.sin(a), 0])
                claws.append((c + d * r * 0.26 + UP * r * 0.05, c + d * r * (0.3 + size * 1.1) - UP * r * 0.2, r * 0.13 * (1 + 0.4 * (kind == "claws"))))
    return toes, claws


def skin(S, step=0.03):
    """One closed surface around the bones."""
    S["head_shape"] = head_shape(S)
    P, R = S["points"], S["radii"]
    far = S.get("far", 1.0)  # how far a strange head reaches, against an ordinary one (evo_heads.py)
    parts = [P - R[:, None] * 1.4, P + R[:, None] * 1.4, [from_head(S, np.array([x, y, z]) * far) for x in (-1, 1.7) for y in (-1.1, 1.1) for z in (-1.1, 1.2)]]
    for L in S["legs"]:
        parts.append(
            [L["knee"] - L["thigh"] * 1.5, L["knee"] + L["thigh"] * 1.5, L["foot"] - S["foot"] * L["ankle"] * 1.8, L["foot"] + S["foot"] * L["ankle"] * 1.8]
        )
    box = np.concatenate([np.asarray(q, float).reshape(-1, 3) for q in parts])
    low, high = box.min(0) - 0.1, box.max(0) + 0.1

    def field(p):
        d, _ = spine_distance(p, S)
        for L in S["legs"]:
            near = (np.abs(p - (L["hip"] + L["foot"]) * 0.5) < np.abs(L["hip"] - L["foot"]) * 0.5 + S["radius"] * 1.4 + L["thigh"] * 2).all(1)
            if near.any():
                q = p[near]
                e = leg_distance(S, L, q)
                for c, r in foot_parts(S, L)[0]:
                    e = smin(e, egg(q, c, r), L["ankle"] * 0.35)
                d[near] = smin(d[near], e, S["radius"] * 0.3)
        near = np.linalg.norm(p - S["skull"], axis=1) < S["head"].max() * 2.6 * far
        if near.any():
            q = p[near]
            d[near] = smin(d[near], head_distance(S, q), S["radius"] * 0.32)
            # The body never fills the eyes.
            for c, r, *_ in eyes(S):
                d[near] = np.maximum(d[near], -(np.linalg.norm(q - c, axis=1) - r * 0.99))
        return d

    v, t = K.mesh_field(field, low, high, step)
    # One step of smoothing hides the grid without losing the folds.
    e = np.concatenate([t[:, [0, 1]], t[:, [1, 2]], t[:, [2, 0]]])
    for _ in range(2):
        total, count = np.zeros_like(v), np.zeros(len(v))
        for a, b in ((0, 1), (1, 0)):
            np.add.at(total, e[:, a], v[e[:, b]])
            np.add.at(count, e[:, a], 1)
        v = v * 0.5 + total / np.maximum(count, 1)[:, None] * 0.5
    return v, t


# ------------------------------------------------------------------ where a point is on the body
def locate(S, p, n):
    """Body coordinates of points of the skin: along (0 tail tip, 1 nose), high (-1 belly, 1 back), leg (0 hip, 1 foot), head (0..1)."""
    d, w = spine_distance(p, S)
    i = np.clip(w.astype(int), 0, len(S["points"]) - 2)
    t = w - i
    centre = S["points"][i] + (S["points"][i + 1] - S["points"][i]) * t[:, None]
    along = S["length"][i] + (S["length"][i + 1] - S["length"][i]) * t
    kind = S["kind"][np.round(w).astype(int)]
    q = to_head(S, p)
    head = smooth(1.55, 0.95, np.linalg.norm(q * [0.72, 1, 1] - [0.1, 0, 0], axis=1))
    out = p - centre
    high = np.clip(out[:, 2] / np.maximum(np.linalg.norm(out, axis=1), 1e-6), -1, 1)
    high = high * (1 - head) + np.clip(q[:, 2] * 1.1 + 0.05, -1, 1) * head
    leg = np.zeros(len(p))
    which = np.full(len(p), -1)
    for k, L in enumerate(S["legs"]):
        e = leg_distance(S, L, p)
        for c, r in foot_parts(S, L)[0]:
            e = np.minimum(e, egg(p, c, r))
        mine = (e < d + 0.02) & (e < 0.12)
        s = np.clip((L["hip"][2] - p[:, 2]) / max(L["hip"][2], 1e-3), 0, 1)
        leg = np.where(mine, np.maximum(leg, s), leg)
        which = np.where(mine, k, which)
    total = S["length"][-1] + S["head"][0] * 1.5
    # The nose is the end of the body: the head carries on along the spine.
    x = along * (1 - head) + (S["length"][-1] + (q[:, 0] + 0.5) * S["head"][0]) * head
    flow = unit(S["points"][i] - S["points"][i + 1])
    flow = unit(flow * (1 - head)[:, None] - S["axes"][0] * head[:, None] + np.array([0, 0, -0.45]) * (1 - smooth(0.2, 0.95, high))[:, None])
    onleg = which >= 0
    flow = np.where((onleg & (leg > 0.25))[:, None], np.array([-0.25, 0, -1.0]), flow)
    flow = unit(flow - n * np.sum(flow * n, 1, keepdims=True))
    return dict(p=p, n=n, along=x, share=x / total, high=high, leg=leg, which=which, head=head, face=q, kind=kind, flow=flow)


# ------------------------------------------------------------------ pattern: a function of body coordinates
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


def paint(S, B):
    """Colour of the coat at body points. The markers of the lineage (pattern, scale, seed) are inherited like its hue."""
    g = S["genes"]
    coat, dark, belly, _ = pigments(g.get("hue", 0.1), g.get("pigment", 0.5))
    if g.get("natural", 0):
        grey = lambda x: x + (np.full(3, x @ [0.3, 0.55, 0.15]) * [1.12, 1.0, 0.82] - x) * g["natural"]
        coat, dark, belly = grey(coat), grey(dark), grey(belly)
    kind, size, seed = g.get("pattern", "plain"), g.get("pattern_scale", 1.0), g.get("seed", 1)
    r = S["radius"]
    p, high, x = B["p"], B["high"], B["along"]
    wob = K.fbm(p, 1.6 / r * 0.5, 3, seed) - 0.5
    fine = K.fbm(p, 7.0, 2, seed + 3) - 0.5
    back = smooth(0.1, 0.85, high + wob * 0.5)
    under = smooth(-0.12, -0.5, high + wob * 0.55) * (1 - smooth(0.35, 0.6, B["leg"]))
    c = coat * (1.0 + 0.12 * wob[:, None]) + (dark - coat) * (back * 0.22)[:, None]
    m = np.zeros(len(p))
    reach = smooth(-0.35, 0.15, high)  # patterns fade towards the belly
    if kind in ("spots", "rosettes", "speckles", "patches"):
        q = np.stack([x, p[:, 1], p[:, 2]], 1) + (K.fbm(p, 3.0, 2, seed + 9)[:, None] - 0.5) * 0.12
        s = {"spots": 3.4, "rosettes": 2.5, "speckles": 7.5, "patches": 2.0}[kind] / size
        f1, f2, name = cells(q, s, seed)
        if kind == "patches":
            m = smooth(0.09, 0.17, f2 - f1) * reach
        elif kind == "rosettes":
            ring = smooth(0.46, 0.4, f1) * smooth(0.2, 0.27, f1 + 0.08 * (name - 0.5))
            m = np.maximum(ring, smooth(0.12, 0.08, f1)) * reach
        else:
            big = 0.36 if kind == "spots" else 0.3
            m = smooth(big, big - 0.07, f1 + 0.16 * (name - 0.5)) * reach
    elif kind == "stripes":
        k = 7.2 / size
        s = np.sin(k * x + 3.4 * wob + 0.9 * np.sin(2.1 * x + seed) - 1.1 * (1 - high) ** 1.3)
        m = smooth(0.1, 0.42, s - 0.62 * (1 - smooth(-0.5, 0.75, high))) * reach
    elif kind == "saddle":
        trunk = smooth(0.28, 0.4, B["share"]) * smooth(0.78, 0.66, B["share"])
        m = smooth(0.05, 0.25, high + wob * 0.55) * trunk
    m = m * (1 - B["head"] * 0.55)
    if g.get("bands", 0):
        # Rings on the tail and the legs.
        tail = (B["kind"] == 0) & (B["leg"] < 0.1)
        m = np.where(tail, np.maximum(m, smooth(0.0, 0.3, np.sin(x * 11.0))), m)
        m = np.where(B["leg"] > 0.35, np.maximum(m, smooth(0.1, 0.4, np.sin(B["leg"] * 26.0)) * 0.9), m)
    c = c + (dark - c) * (m * g.get("contrast", 0.85))[:, None]
    c = c + (belly - c) * under[:, None]
    if g.get("socks", 0):
        c = c + ((dark if g["socks"] > 0 else belly) - c) * smooth(0.55, 0.72, B["leg"] + wob * 0.12)[:, None]
    # Face: pale muzzle, dark around the eyes, a dark nose.
    H, q = S["head_shape"], B["face"]
    muzzle = smooth(0.35, 0.72, q[:, 0] - H["long"] * 0.6 + wob * 0.25) * smooth(0.35, 0.0, q[:, 2]) * B["head"]
    c = c + (belly - c) * (muzzle * 0.75)[:, None]
    if g.get("mask", 0):
        for sgn in (1, -1):
            e = np.array(H["eye"]) * [1, sgn, 1]
            w = q - e
            streak = smooth(0.42, 0.26, np.hypot(w[:, 0] * 0.55 + w[:, 2] * 0.35, np.hypot(w[:, 2] * 1.2, w[:, 1] * 0.7)))
            c = c + (dark * 0.8 - c) * (streak * B["head"] * g["mask"])[:, None]
    n = np.array(H["nose"])
    if H["beak"] <= 0.2 and g.get("coat", "fur") not in ("fur", "short"):
        w = np.array(H["nostril"])
        hole = smooth(0.13, 0.07, np.sqrt(((np.abs(q[:, 1]) - w[1]) * 1.0) ** 2 + ((q[:, 2] - w[2]) * 0.9) ** 2 + ((q[:, 0] - w[0]) * 0.35) ** 2)) * B["head"]
        c = c * (1 - 0.8 * hole)[:, None]
    elif H["beak"] <= 0.2:
        pad = smooth(0.34, 0.24, np.hypot(np.hypot((q[:, 0] - n[0]) * 0.75, q[:, 1] * 0.85), (q[:, 2] - n[2]) * 1.25)) * B["head"]
        c = c + (np.array(K.col("#2b1e1f")) - c) * (pad * 0.92)[:, None]
    line = H["mouth"][0] + 0.1 * np.cos((q[:, 0] - H["mouth"][1]) * 2.2) - 0.04
    lip = np.exp(-(((q[:, 2] - line) / 0.05) ** 2)) * smooth(H["mouth"][1], H["mouth"][1] + 0.15, q[:, 0]) * B["head"]
    c = c * (1 - 0.6 * lip)[:, None]
    # Hooves.
    if foot_kind(g) == "hoof":
        for L in S["legs"]:
            z = (p[:, 2] - (L["foot"][2] - S["foot"] * L["ankle"] * 0.75)) / (S["foot"] * L["ankle"])
            hoof = smooth(0.95, 0.78, z) * (np.hypot(p[:, 0] - L["foot"][0], p[:, 1] - L["foot"][1]) < S["foot"] * L["ankle"] * 1.5)
            c = c + (np.array(K.col("#3a2c27")) - c) * hoof[:, None]
    return np.clip(c * (1 + fine[:, None] * 0.12), 0.002, 1)


# ------------------------------------------------------------------ coats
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


def thin(p, gap):
    """Drops points closer to another than gap (a number or one per point): even coats without holes or heaps."""
    gap = np.broadcast_to(gap, (len(p),))
    cell = float(gap.max())
    key = np.floor(p / cell).astype(int)
    grid, kept = {}, []
    for i in range(len(p)):
        k = tuple(key[i])
        ok = True
        for dx in (-1, 0, 1):
            for dy in (-1, 0, 1):
                for dz in (-1, 0, 1):
                    for j in grid.get((k[0] + dx, k[1] + dy, k[2] + dz), ()):
                        if ((p[i] - p[j]) ** 2).sum() < gap[i] ** 2:
                            ok = False
                            break
                    if not ok:
                        break
                if not ok:
                    break
            if not ok:
                break
        if ok:
            grid.setdefault(k, []).append(i)
            kept.append(i)
    return np.array(kept, int)


def coat(S, v, t, n, seed=1):
    """Solid tufts or scales over the skin: dict of arrays (vertices, triangles, normals, colour, kind)."""
    g = S["genes"]
    kind = g.get("coat", "fur")
    if kind in ("smooth", "painted"):
        return None
    r = S["radius"]
    eye = eyes(S)
    feet = [(L["foot"], S["foot"] * L["ankle"]) for L in S["legs"]]
    if kind in ("fur", "short"):
        length = r * (0.2 + 0.46 * g.get("fur", 0.4)) if kind == "fur" else r * 0.17
        gap = r * (0.078 if kind == "fur" else 0.07) * (0.85 + 0.45 * g.get("fur", 0.4))
    else:
        length, gap = r * 0.27 * g.get("scale_size", 1.0), r * 0.155 * g.get("scale_size", 1.0)
    length, gap = length * g.get("fine", 1.0) ** 0.7 * g.get("long", 1.0), gap * g.get("fine", 1.0)
    p, _, tri = spread_points(v, t, int(g.get("coat_density", 1.0) * 42000), seed)
    nrm = unit(n[t[tri]].mean(1))
    B = locate(S, p, nrm)
    q, head, leg = B["face"], B["head"], B["leg"]
    face = head * smooth(-0.55, 0.25, q[:, 0])
    # How long the coat is on each part of the body.
    k = 1 - 0.72 * face - 0.45 * smooth(0.3, 0.7, leg) * (1 - head)
    if kind == "fur":
        neck = (B["kind"] == 2) * (1 - head)
        k = k + neck * 0.35 + 0.4 * neck * smooth(0.5, 0.9, B["high"]) * g.get("mane", 0.0) * 2
        k = k + 0.35 * smooth(-0.1, -0.7, B["high"]) * (1 - face) * (leg < 0.2)
        k = k + 0.35 * head * smooth(-0.1, -0.6, q[:, 0]) + 0.5 * (B["kind"] == 0) * g.get("brush", 0.0) * smooth(0.35, 0.0, B["share"])
    k = np.clip(k, 0.2, 2.2)
    open_ = np.ones(len(p), bool)
    for c, rad, look, *_ in eye:
        w = p - c
        open_ &= np.linalg.norm(w, axis=1) > rad * 1.22
    H = S["head_shape"]
    nose = np.array(H["nose"])
    if kind != "scales":
        open_ &= ~((np.hypot(np.hypot((q[:, 0] - nose[0]) * 0.75, q[:, 1] * 0.85), (q[:, 2] - nose[2]) * 1.25) < 0.42) & (head > 0.5))
    lip = np.abs(q[:, 2] - (H["mouth"][0] + 0.1 * np.cos((q[:, 0] - H["mouth"][1]) * 2.2) - 0.04)) < 0.07
    open_ &= ~(lip & (q[:, 0] > H["mouth"][1]) & (head > 0.5))
    for f, rad in feet:
        open_ &= ~((np.hypot(p[:, 0] - f[0], p[:, 1] - f[1]) < rad * 1.6) & (p[:, 2] < f[2] + rad * 0.15))
    if g.get("shell", 0):
        open_ &= ~((B["kind"] == 1) & (B["high"] > 0.12) & (leg < 0.3))
    idx = np.flatnonzero(open_)
    idx = idx[thin(p[idx], gap * np.clip(k[idx], 0.42, 1.25) ** 0.8)]
    p, nrm, k = p[idx], nrm[idx], k[idx]
    B = {a: b[idx] for a, b in B.items()}
    c = paint(S, B)
    rng = np.random.default_rng(seed + 5)
    m = len(p)
    flow = unit(B["flow"] + rng.normal(0, 0.16 if kind == "fur" else 0.03, (m, 3)))
    flow = unit(flow - nrm * np.sum(flow * nrm, 1, keepdims=True))
    if kind in ("fur", "short"):
        lift = 0.2 + 0.3 * g.get("fur", 0.4) if kind == "fur" else 0.1
        axis = unit(flow + nrm * (lift + rng.uniform(-0.08, 0.1, m))[:, None])
        size = length * k * rng.uniform(0.8, 1.2, m)
        width = np.maximum(gap * 1.7 * np.clip(k, 0.42, 1.25) ** 0.8, size * 0.3)
        w, tt, nf, share, index = K.leaves(
            p - nrm * size[:, None] * 0.05, axis, nrm, size, width, fold=0.08, curl=0.14 + 0.14 * g.get("fur", 0.4), shape=0.36, sharp=True
        )
        soft = 0.86
        tint = 0.86 + 0.26 * share
    else:
        size = length * np.clip(k, 0.45, 1.2) * rng.uniform(0.95, 1.05, m)
        w, tt, nf, share, index = K.leaves(
            p - flow * size[:, None] * 0.3 + nrm * size[:, None] * 0.02, unit(flow + nrm * 0.1), nrm, size, size * 0.92, fold=-0.1, curl=0.1, shape=0.52
        )
        soft = 0.45
        tint = 0.72 + 0.42 * share
    tone = 1 + rng.normal(0, 0.045 if kind == "fur" else 0.06, m)
    color = c[index] * tone[index][:, None] * tint[:, None]
    return dict(v=w, t=tt, n=unit(nf * (1 - soft) + nrm[index] * soft), c=np.clip(color, 0, 1.2), kind=kind, count=m)


# ------------------------------------------------------------------ organs
def cone(parts, path, radii, color, tip=None, sides=9, rings=0.0, slot=0):
    path = K.curve(path, 5)
    r = np.interp(np.linspace(0, 1, len(path)), np.linspace(0, 1, len(radii)), radii)
    if rings:
        r = r * (1 + rings * np.abs(np.sin(np.linspace(0, 1, len(path)) * 26)) * np.linspace(1, 0.1, len(path)))
    v, t, n, a, _ = K.tube(path, r, sides)
    c = np.array(K.col(color)) if isinstance(color, str) else np.asarray(color)
    e = c if tip is None else np.array(K.col(tip)) if isinstance(tip, str) else np.asarray(tip)
    parts.add(v, t, None if rings else n, slot=slot, paint=c + (e - c) * smooth(0.15, 0.9, a)[:, None])


def ear(parts, base, out, forward, length, width, color, inner="#e6a59b", droop=0.0):
    """Cupped ear: a leaf folded around its axis, skin inside, coat outside."""
    out, forward = unit(out), unit(forward)
    side = unit(np.cross(out, forward))
    forward = np.cross(side, out)
    rows, cols = 9, 7
    front, back = [], []
    for i in range(rows):
        t = i / (rows - 1)
        w = width * (math.sin(math.pi * min(1, 0.16 + 0.84 * t) ** 0.78) + 0.02)
        centre = base + out * length * t + (UP * -droop * length * t * t)
        for j in range(cols):
            s = (j / (cols - 1) - 0.5) * 2
            cup = (1 - s * s) * width * 0.55 * (1 - 0.6 * t)
            front.append(centre + side * w * s - forward * cup)
            back.append(centre + side * w * s * 1.03 - forward * (cup + width * 0.1))
    i, j = np.meshgrid(np.arange(rows - 1), np.arange(cols - 1), indexing="ij")
    a = (i * cols + j).ravel()
    tris = np.concatenate([np.stack([a, a + 1, a + cols + 1], 1), np.stack([a, a + cols + 1, a + cols], 1)])
    c, e = np.asarray(color), np.array(K.col(inner))
    edge = np.abs(np.tile(np.linspace(-1, 1, cols), rows))
    front, back = np.array(front), np.array(back)
    n = K.vertex_normals(front, tris)
    if np.mean(n @ forward) < 0:
        tris = tris[:, ::-1]
        n = -n
    parts.add(front, tris, n, paint=e + (c - e) * smooth(0.55, 0.95, edge)[:, None])
    parts.add(back, tris[:, ::-1], -n, paint=np.repeat(c[None] * 0.92, len(back), 0))


def organs(S, colors):
    """Everything grown on the body by a gene or a module. Returns Parts (attribute paint; slot 0 skin, 1 horn, 2 wet)."""
    g, r = S["genes"], S["radius"]
    coat_c, dark, belly, _ = colors
    parts = K.Parts()
    H, axes = S["head_shape"], S["axes"]
    horn, horn_tip = "#d8c49a", "#5a4636"
    heat = g.get("heat", 0.3)
    for sgn in (1, -1):
        hunter = H["hunter"] > 0.5
        base = from_head(S, np.array([-0.42, 0.55, 0.62]) * [1, sgn, 1])
        out = (np.array([-0.25, 0.75 if not hunter else 0.42, 0.8]) * [1, sgn, 1]) @ axes
        size = S["head"][2] * (0.62 + 1.5 * heat)
        if g.get("coat", "fur") in ("fur", "short") or heat > 0.25:
            ear(parts, base, out, np.array([0.8, 0.45 * sgn, 0.05]) @ axes, size, size * (0.33 if hunter else 0.36), coat_c * 0.92, droop=0.25 * heat)
        elif not g.get("face"):
            iv, it = K.ico(2)
            drum = from_head(S, np.array([-0.42, 0.8, 0.16]) * [1, sgn, 1])
            parts.add(drum + iv * S["head"][2] * 0.13, it, iv, slot=2, paint=dark * 0.6)
        for k in range(int(g.get("horns", 0))):
            if g["horns"] >= 1 and k == 0:
                b = from_head(S, np.array([-0.12, 0.34, 0.86]) * [1, sgn, 1])
                L = S["head"][2] * (0.95 + 0.75 * g["horns"])
                d = [(np.array(x) * [1, sgn, 1]) @ axes for x in ((0, 0.1, 0.5), (-0.12, 0.42, 0.95), (0.12, 0.62, 1.45))]
                cone(
                    parts,
                    [b - d[0] * 0.05] + [b + x * L * 0.62 for x in d],
                    np.array([0.2, 0.17, 0.11, 0.015]) * S["head"][2] * 1.05,
                    horn,
                    horn_tip,
                    rings=0.1,
                    slot=1,
                )
        if g.get("antennae", 0):
            b = from_head(S, np.array([0.1, 0.3, 0.88]) * [1, sgn, 1])
            L = S["head"][2] * (1.1 + 0.5 * g["antennae"])
            tip = b + (np.array([0.75, 0.35 * sgn, 1.15]) @ axes) * L
            cone(parts, [b, b + (np.array([0.1, 0.2 * sgn, 0.7]) @ axes) * L, tip], np.array([0.05, 0.035, 0.028]) * S["head"][2] * 1.3, dark, coat_c)
            iv, it = K.ico(2)
            parts.add(tip + iv * 0.085 * S["head"][2] * 1.3, it, iv, slot=2, paint=K.col("#ffd45e"))
        if H["hunter"] > 0.5:
            b = from_head(S, np.array([0.78, 0.27, -0.42]) * [1, sgn, 1])
            cone(
                parts,
                [b, b - axes[2] * S["head"][2] * 0.16, b - axes[2] * S["head"][2] * 0.3 - axes[0] * 0.02],
                np.array([0.055, 0.045, 0.008]) * S["head"][2],
                "#fbf3df",
                slot=1,
            )
        if g.get("barbels", 0):
            b = from_head(S, np.array([0.8 + H["long"], 0.3, -0.42]) * [1, sgn, 1])
            cone(
                parts,
                [
                    b,
                    b + (np.array([0.15, 0.25 * sgn, -0.35]) @ axes) * S["head"][2] * g["barbels"],
                    b + (np.array([0.1, 0.35 * sgn, -0.8]) @ axes) * S["head"][2] * g["barbels"],
                ],
                np.array([0.05, 0.035, 0.012]) * S["head"][2],
                "#c4574b",
                slot=2,
            )
    if H["beak"] > 0.2:
        for low, (a, b, c, w) in enumerate(
            (((0.42, 0, -0.02), (0.95, 0, -0.05), (1.3, 0, -0.42), 0.4), ((0.4, 0, -0.36), (0.78, 0, -0.42), (1.02, 0, -0.5), 0.27))
        ):
            cone(
                parts, [from_head(S, a), from_head(S, b), from_head(S, c)], np.array([w, w * 0.8, 0.03]) * S["head"][2], "#e8b04a", "#7a4a22", sides=12, slot=1
            )
    # Back: plates of the toughness gene, shell of its module.
    pts, rad, dep = S["points"], S["radii"], S["depth"]
    if g.get("plates", 0) > 0.05 and not g.get("shell", 0):
        # Thick kites in two staggered rows, dark at the edge, highest over the shoulders.
        along = S["length"]
        count = max(5, int(round((along[-1] * 0.98 - along[-1] * 0.2) / (r * 0.52))))
        edge = np.array([(-0.4, 0.0), (-0.5, 0.36), (-0.27, 0.78), (0.02, 1.0), (0.3, 0.7), (0.44, 0.34), (0.36, 0.0)])
        ring = np.arange(len(edge))
        fan = np.stack([np.full(len(edge), len(edge)), ring, np.roll(ring, -1)], 1)
        bone_c = np.array(K.col("#dcc795"))
        for m in range(count):
            at = along[-1] * (0.2 + 0.78 * m / (count - 1))
            p, q = (np.array([np.interp(at + d * r, along, pts[:, k]) for k in range(3)]) for d in (0.0, 0.2))
            f = unit(q - p)
            s = math.sin(math.pi * (m + 0.9) / (count + 0.8))
            h = r * (0.28 + 0.85 * g["plates"]) * s
            up = unit(UP - f * (np.dot(UP, f) + 0.22))
            foot = p + UP * np.interp(at, along, rad * dep) * 0.9 + S["side"] * r * 0.13 * (1 if m % 2 else -1)
            flat = foot + f * edge[:, :1] * h * 0.92 + up * edge[:, 1:] * h
            for sgn in (1, -1):
                v = np.concatenate([flat, [foot + up * h * 0.4 + S["side"] * sgn * h * 0.13]])
                c = np.concatenate([np.repeat((dark * 0.9)[None], len(edge), 0), bone_c[None]])
                parts.add(v, fan if sgn > 0 else fan[:, ::-1], None, slot=1, paint=c)
    if g.get("shell", 0):
        shell(parts, S, dark, coat_c)
    if g.get("membrane", 0):
        membrane(parts, S, coat_c, dark)
    if g.get("fins", 0):
        fins(parts, S, coat_c, dark, belly)
    for L in S["legs"]:
        for a, b, rad_ in foot_parts(S, L)[1]:
            cone(parts, [a, (a + b) * 0.5 + UP * rad_ * 0.5, b], [rad_, rad_ * 0.8, rad_ * 0.1], "#4d3a30", "#1f1614", sides=7, slot=1)
    if g.get("tuft", 0) and S["plan"]["tail"] > 0.2:
        end, d = pts[0], unit(pts[0] - pts[2])
        k = 34
        rng = np.random.default_rng(3)
        ax = unit(d + rng.normal(0, 0.42, (k, 3)))
        base = end - d * r * 0.1 + rng.normal(0, 0.05 * r, (k, 3))
        L = r * 0.75 * g["tuft"] * rng.uniform(0.7, 1.2, k)
        v, t, n, share, _ = K.leaves(base, ax, unit(rng.normal(0, 1, (k, 3))), L, L * 0.36, fold=0.15, curl=0.25, shape=0.45, sharp=True)
        parts.add(v, t, unit(n * 0.4 + unit(v - end) * 0.6), paint=dark * (0.8 + 0.7 * share[:, None]))
    return parts


def shell(parts, S, dark, coat_c):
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
    col = tint + (light * 0.6 + coat_c * 0.4 - tint) * (smooth(0.1, 0.6, edge) * (0.55 + 0.25 * rings))[:, None]
    col = col * (0.4 + 0.6 * rise[:, None]) * (0.85 + 0.3 * K._hash(who, who * 3, who * 7, 5))[:, None]
    parts.add(p[ids], inv.reshape(-1, 3), None, slot=1, paint=col[ids])


def membrane(parts, S, coat_c, dark):
    """Skin stretched between the fore and hind legs."""
    front = [L for L in S["legs"] if not L["hind"] and L["pair"] == 0]
    hind = [L for L in S["legs"] if L["hind"]]
    if not front or not hind:
        return
    level = S["genes"]["membrane"] / 3.0
    for f, h in zip(front, hind[-2:]):
        s = f["side"]
        rows, cols = 12, 9
        g = []
        for i in range(rows):
            u = i / (rows - 1)
            root = f["hip"] * (1 - u) + h["hip"] * u + np.array([0, s * S["radius"] * 0.25, S["radius"] * 0.18])
            leg = (f["foot"] * 0.62 + f["knee"] * 0.38) * (1 - u) + (h["foot"] * 0.62 + h["knee"] * 0.38) * u
            out = leg + np.array([0, s * (0.1 + 0.85 * level * math.sin(math.pi * u) ** 0.6), 0.1 + 0.25 * level * math.sin(math.pi * u)])
            for j in range(cols):
                t = j / (cols - 1)
                p = root * (1 - t) + out * t
                p[2] += 0.05 * math.sin(u * math.pi * 5) * t - 0.1 * math.sin(math.pi * t)
                g.append(p)
        i, j = np.meshgrid(np.arange(rows - 1), np.arange(cols - 1), indexing="ij")
        a = (i * cols + j).ravel()
        tris = np.concatenate([np.stack([a, a + 1, a + cols + 1], 1), np.stack([a, a + cols + 1, a + cols], 1)])
        if s < 0:
            tris = tris[:, ::-1]
        u = np.repeat(np.linspace(0, 1, rows), cols)
        vein = smooth(0.75, 1.0, np.abs(np.sin(u * math.pi * 5)))
        c = coat_c * 0.9 + (np.array(K.col("#f0b49a")) - coat_c * 0.9) * 0.45
        parts.add(np.array(g), tris, None, slot=2, paint=c * (1 - 0.35 * vein[:, None]))


def fins(parts, S, coat_c, dark, belly):
    """Dorsal sail and tail fin: rays with skin between them."""
    level = S["genes"]["fins"]
    pts, rad, dep, length = S["points"], S["radii"], S["depth"], S["length"]
    share = length / length[-1]

    def sail(ids, height, up, slot=2):
        base = np.array([pts[i] + up * rad[i] * dep[i] * 0.86 for i in ids])
        n = len(ids)
        prof = np.sin(np.pi * (np.arange(n) + 0.6) / (n + 0.2)) ** 0.7
        back = unit(pts[ids[0]] - pts[ids[-1]])
        rows = []
        for k in range(5):
            t = k / 4
            edge = 1 - 0.1 * (np.arange(n) % 2) * (k == 4)
            rows.append(base + (up + back * 0.45 * t)[None] * (height * prof * t * edge)[:, None])
        v = np.concatenate(rows)
        i, j = np.meshgrid(np.arange(4), np.arange(n - 1), indexing="ij")
        a = (i * n + j).ravel()
        tris = np.concatenate([np.stack([a, a + 1, a + n + 1], 1), np.stack([a, a + n + 1, a + n], 1)])
        t = np.repeat(np.linspace(0, 1, 5), n)
        ray = np.tile(np.arange(n) % 2, 5)
        warm = np.array(K.col("#ff9a4d"))
        c = coat_c * 0.8 + (warm - coat_c * 0.8) * (smooth(0.25, 1.0, t) * 0.8)[:, None]
        c = c * (0.72 + 0.28 * ray[:, None])
        parts.add(v, tris, None, slot=slot, paint=c)
        parts.add(v + S["side"] * 0.004, tris[:, ::-1], None, slot=slot, paint=c)

    dense = np.flatnonzero((share > 0.34) & (share < 0.86))
    sail(dense, S["radius"] * (0.55 + 0.4 * level), UP)
    tail = np.flatnonzero(share < 0.3)
    if len(tail) > 3:
        sail(tail, S["radius"] * (0.75 + 0.35 * level), UP)
        sail(tail, S["radius"] * (0.5 + 0.25 * level), -UP)


# ------------------------------------------------------------------ materials
def coat_material(name, kind):
    """Coats and skins read the painted colour; what changes is how they take the light."""
    b = K.Shader(name)
    c = b.attr("paint")
    p = b.local()
    if kind == "fur":
        s = b.over(0.16, b.surface(c, rough=0.78, spec=0.12, sheen=0.35, sheen_tint=(1.0, 0.95, 0.85)), b.translucent(b.hsv(c, s=1.05, v=1.3)))
    elif kind == "scales":
        grain = b.noise(p, 30.0, detail=2.0)
        s = b.surface(b.hsv(c, v=0.9 + grain * 0.2), rough=0.34, spec=0.5, coat=0.25, coat_rough=0.25, normal=b.bump(grain, 0.12, 0.01))
    elif kind == "smooth":
        bumps = b.smooth(0.32, 0.12, b.cells(p, 13.0))
        fine = b.noise(p, 26.0, detail=3.0)
        c = b.blend(bumps * 0.25, c, b.hsv(c, v=1.45))
        s = b.surface(
            c, rough=0.3, spec=0.5, coat=0.55, coat_rough=0.12, soft=0.12, soft_radius=(0.12, 0.05, 0.03), normal=b.bump(bumps * 0.8 + fine * 0.35, 0.4, 0.02)
        )
    elif kind == "painted":
        # Brush strokes along the body, nothing in relief.
        stroke = b.noise(b.scale(p, (3.0, 14.0, 14.0)), 1.0, detail=3.0, rough=0.6, distort=0.5)
        s = b.surface(b.hsv(c, h=0.49 + stroke * 0.02, v=0.74 + stroke * 0.5), rough=0.62, spec=0.25, normal=b.bump(stroke, 0.18, 0.02))
    elif kind == "horn":
        grain = b.noise(b.scale(p, (16.0, 16.0, 40.0)), 1.0, detail=2.0)
        s = b.surface(b.hsv(c, v=0.82 + grain * 0.36), rough=0.42, spec=0.45, normal=b.bump(grain, 0.2, 0.01))
    elif kind == "wet":
        s = b.over(0.4, b.surface(c, rough=0.35, spec=0.4, coat=0.3), b.translucent(b.hsv(c, s=1.15, v=1.5)))
    else:
        grain = b.noise(p, 34.0, detail=3.0, rough=0.65)
        folds = b.noise(p, 7.0, detail=3.0)
        s = b.surface(b.hsv(c, v=0.9 + grain * 0.2), rough=0.66, spec=0.25, sheen=0.15, normal=b.bump(grain * 0.6 + folds * 0.6, 0.22, 0.015))
    return b.finish(s)


def eye_material(name, color, pupil="round"):
    """Eye seen along its own X axis: pupil, fibres of the iris, dark ring, white rim, under a clear cornea."""
    b = K.Shader(name)
    p = b.local()
    x, y, z = b.xyz(p)
    d = b.math("SQRT", y * y + z * z)
    if pupil == "slit":
        hole = b.math("SQRT", (y * 2.6) ** 2.0 + (z * 0.92) ** 2.0)
    elif pupil == "bar":
        hole = b.math("SQRT", (y * 0.85) ** 2.0 + (z * 2.1) ** 2.0)
    else:
        hole = d * 1.12
    angle = b.math("ARCTAN2", z, y)
    fibres = b.noise(b.join(angle * 5.0, d * 2.0, 0.0), 1.0, detail=3.0)
    c = np.asarray(color)
    iris = b.blend(b.smooth(0.3, 0.8, d), tuple(c * 1.35 + 0.05), tuple(c * 0.55))
    iris = b.hsv(iris, v=0.75 + fibres * 0.55)
    iris = b.blend(b.smooth(0.0, 0.7, z) * 0.45, iris, tuple(c * 0.25))
    col = b.blend(b.smooth(0.44, 0.49, hole), "#07070a", iris)
    col = b.blend(b.smooth(0.7, 0.78, d), col, "#1a1210")
    col = b.blend(b.smooth(0.84, 0.92, d), col, "#e9ddcb")
    col = b.blend(b.smooth(0.0, 0.1, x) * -1.0 + 1.0, col, "#c9b5a3")
    # A spark towards the light: the eye lives at any distance.
    spark = b.smooth(0.17, 0.13, b.vec("DISTANCE", p, (0.8, 0.3, 0.44)))
    spark2 = b.smooth(0.08, 0.05, b.vec("DISTANCE", p, (0.84, -0.26, -0.24))) * 0.6
    return b.finish(b.surface(col, rough=0.25, spec=0.4, coat=1.0, coat_rough=0.02, glow="#ffffff", glow_strength=(spark + spark2) * 0.9))


# ------------------------------------------------------------------ an animal
def shared_materials():
    out = {}
    for kind in ("fur", "short", "scales", "smooth", "horn", "wet", "painted"):
        out[kind] = bpy.data.materials.get("EVO_Coat_" + kind) or coat_material("EVO_Coat_" + kind, kind)
    return out


def dress(S, step=0.034, budget=None):
    """Skin and coat of a posed body: vertices, triangles, normals, coat (or None).
    budget: about that many triangles in all, as a game needs them: lighter skin, fewer and wider tufts."""
    g = S["genes"]
    v, t = skin(S, step)
    if budget:
        v, t = K.decimate(v, t, int(budget * 0.42))
    n = K.vertex_normals(v, t)
    cover = coat(S, v, t, n, g.get("seed", 1))
    if cover and budget:
        wide = max(1.0, math.sqrt(len(cover["t"]) / (budget * 0.44)))
        S["genes"] = dict(g, fine=wide * g.get("fine", 1.0), long=wide**-0.5)
        cover = coat(S, v, t, n, g.get("seed", 1))
        S["genes"] = g
    return v, t, n, cover


def build(name, genes, pose=None, step=0.034, look=None, where=None, budget=None):
    """Animal from its genes. Returns its root (an empty with the pieces as children) and what it is made of.
    budget: about that many triangles in all (see dress)."""
    S = skeleton(genes, pose, look)
    v, t, n, cover = dress(S, step, budget)
    B = locate(S, v, n)
    color = paint(S, B)
    kind = genes.get("coat", "fur")
    mats = shared_materials()
    where = where or bpy.context.scene.collection
    root = bpy.data.objects.new(name, None)
    root.empty_display_size = 0.3
    where.objects.link(root)
    under = color * 0.72 if kind in ("fur", "scales") else color
    under = under + (color - under) * (B["head"] * smooth(0.3, 0.7, B["face"][:, 0]))[:, None]
    pieces = [
        K.add_object(
            name + "_skin",
            K.make_mesh(name + "_skin", v, t, normals=n, attrs=dict(paint=under), material=mats[kind if kind in ("smooth", "painted") else "short"]),
            where,
        )
    ]
    if cover:
        m = K.make_mesh(
            name + "_coat", cover["v"], cover["t"], normals=cover["n"], attrs=dict(paint=cover["c"]), material=mats["scales" if kind == "scales" else "fur"]
        )
        pieces.append(K.add_object(name + "_coat", m, where))
    colors = pigments(genes.get("hue", 0.1), genes.get("pigment", 0.5))
    grown = organs(S, colors)
    if grown.count:
        pieces.append(K.add_object(name + "_organs", grown.mesh(name + "_organs", [mats["short"], mats["horn"], mats["wet"]]), where))
    hunter = genes.get("hunter", 0) > 0.5
    shape = genes.get("pupil", "slit" if hunter else "bar" if S["pairs"] >= 2 and kind in ("fur", "short", "painted") else "round")
    eye_name = "EVO_Eye_{}_{:.2f}".format(shape, genes.get("eye_hue", genes.get("hue", 0.1)))
    iris = pigments(genes.get("eye_hue", genes.get("hue", 0.1)))[3]
    em = bpy.data.materials.get(eye_name) or eye_material(eye_name, iris, shape)
    iv, it = K.ico(2 if budget else 4)
    for k, (c, r, look_, up, sgn) in enumerate(eyes(S)):
        o = K.add_object("{}_eye{}".format(name, k), K.make_mesh(name + "_eye", iv, it, normals=iv, material=em), where)
        side = np.cross(up, look_)
        from mathutils import Matrix

        o.matrix_world = Matrix([[look_[i] * r, side[i] * r, up[i] * r, c[i]] for i in range(3)] + [[0, 0, 0, 1]])
        pieces.append(o)
    for o in pieces:
        o.parent = root
    facts = dict(
        skin=len(t),
        coat=len(cover["t"]) if cover else 0,
        tufts=cover["count"] if cover else 0,
        organs=grown.triangles(),
        eyes=2 * len(it),
        length=float(S["length"][-1] + S["head"][0] * 1.4),
        height=float(max(v[:, 2])),
        legs=S["pairs"],
    )
    return root, facts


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


def tile(name, genes, pose, cache, where=None, step=0.045):
    """A copy of an animal, sharing its meshes with every other copy in the same pose."""
    key = (name, tuple(sorted((pose or {}).items())))
    if key not in cache:
        cache[key] = build(name, genes, pose, step, where=where)
        return cache[key][0]
    source = cache[key][0]
    root = bpy.data.objects.new(name, None)
    (where or bpy.context.scene.collection).objects.link(root)
    for child in source.children:
        o = child.copy()
        (where or bpy.context.scene.collection).objects.link(o)
        o.parent = root
    return root
