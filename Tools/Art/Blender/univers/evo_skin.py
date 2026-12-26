"""Evolution, 3D universe proposals: the bones of an animal, and one skin that holds every component, moved by them only.

`bones` is the reference of section 4 of Docs/Art/UNIVERS.md, to carry over to Unreal: the pose given to the skin at each frame. `make` is the skin in
one mesh that was tried first, one per number of leg pairs; the game takes the pieces of evo_pieces.py, moved by the same bones.
The rules are those of a skeletal mesh of Unreal: every bone hangs from a still root and has one place, one rotation and three
scales; a vertex follows eight bones at most, with weights that never change; nothing else moves it.

Not in this skin yet: jaw that opens, lids, lips, beak, fangs, antennae, barbels, tuft, gliding membrane, coat.
Lengths are in girths. X forward, Y left, Z up. Axes are given as rows.
"""

import math

import numpy as np

import evo_animals as A
import evo_kit as K
from evo_kit import smin, smooth, unit

TAIL, TRUNK, NECK, DIGITS = 12, 13, 7, 5  # bones of the spine, digits of a hand
SPINE, RAYS = TAIL + TRUNK + NECK, 5
FIN_RAYS = dict(back=(12.5, 16, 20, 25), over=(0.5, 5, 9), under=(0.5, 5, 9))  # where the rays of the fins stand along the spine
INFLUENCES = 8
SPREAD, SLIDE = 0.35, 0.7  # how far weights, and places along the spine, melt into those of the neighbours, in body radii
FLESH, HORN, VEIL, EYE = range(4)
HORNS = dict(
    lyre=((0, 0, 0), (0, 0.2, 0.55), (-0.18, 0.62, 1.0), (0.1, 0.8, 1.5)),
    spike=((0, 0, 0), (0.02, 0.06, 0.5), (0.0, 0.14, 1.0), (-0.1, 0.22, 1.4)),
    ram=((0, 0, 0), (-0.2, 0.25, 0.35), (-0.6, 0.45, 0.3), (-0.75, 0.6, -0.15), (-0.45, 0.72, -0.5), (-0.05, 0.8, -0.35)),
)
NONE = 1e-3  # size of what is missing
NAPE = 0.9  # length of the neck that shows under which it fills up, in body radii
FLANK = 0.95  # where a limb that fades goes flat, in body radii


# ------------------------------------------------------------------ the body
def turn(axis, angle):
    x, y, z = unit(axis)
    c, s = math.cos(angle), math.sin(angle)
    k = 1 - c
    return np.array(
        [
            [c + x * x * k, x * y * k - z * s, x * z * k + y * s],
            [y * x * k + z * s, c + y * y * k, y * z * k - x * s],
            [z * x * k - y * s, z * y * k + x * s, c + z * z * k],
        ]
    )


def along(a, b, ref):
    """Axes of a bone from a to b."""
    x = unit(b - a)
    y = unit(np.cross(ref, x))
    return np.array([x, y, np.cross(x, y)])


def limb(d, side):
    """Axes of a limb bone that points to d: turned the shortest way from a limb that hangs. Taken from a fixed axis they would flip when an arm goes level."""
    hang = unit(np.array([0, 0.3 * side, -1.0]))
    d, axis = unit(d), np.cross(hang, unit(d))
    F = along(np.zeros(3), hang, np.array([0, side, 0.0]))
    return F if np.linalg.norm(axis) < 1e-6 else F @ turn(axis, math.atan2(np.linalg.norm(axis), hang @ d)).T


def palm(ahead, back):
    """Axes of a palm turned towards `ahead`, the back of the hand towards `back` (left side; mirrored on the right)."""

    def axes(side):
        x, z = unit(np.array(ahead) * [1, side, 1]), np.array(back, float) * [1, side, 1]
        z = unit(z - x * (z @ x))
        return np.array([x, np.cross(z, x), z])

    return axes


def hand(S, L, o):
    """The end of a limb: palm and five digits, those that are missing folded just under their knuckle.
    o: digits (how many), length, thick, spread, curl, thumb, axes (see palm; the foot flat by default), claw, hoof, web."""
    r, F = L["ankle"] * S["foot"], o["axes"](L["side"]) if "axes" in o else np.eye(3)
    palm = L["foot"] + F[2] * (-0.33 * r) + F[0] * 0.1 * r
    there = [2, 1, 3, 0, 4][: o.get("digits", 0)]
    digits = []
    for k in range(DIGITS):
        a = (k - 2) * o.get("spread", 0.42) * L["side"]
        thumb = o.get("thumb", 0) * (k == 0)  # 0..1: how far this digit closes against the others
        d = (F[0] * math.cos(a) + F[1] * math.sin(a)) * (1 - thumb) + unit(F[1] * -L["side"] * 0.9 + F[0] * 0.35 - F[2] * 0.4) * thumb
        d = d if thumb in (0, 1) else unit(d)
        knuckle = palm + F[0] * 0.42 * r * math.cos(a) + F[1] * 0.52 * r * math.sin(a) - F[2] * 0.06 * r
        length, radius = o.get("length", 1.6) * r * (0.75 * thumb + (1 - 0.13 * abs(k - 2)) * (1 - thumb)), o.get("thick", 0.3) * r
        if k not in there:
            knuckle, length, radius = palm + (knuckle - palm) * 0.72, 0.03 * r, 0.2 * r
        bend = turn(np.cross(F[2], d), o.get("curl", 0.0))
        middle = knuckle + bend @ d * length * 0.5
        digits.append((knuckle, middle, middle + bend @ bend @ d * length * 0.5, radius, k in there))
    return dict(palm=palm, axes=F, size=r, digits=digits, parts=o)


def body(genes, parts, pose=None, move=None, flank=FLANK, look=None):
    """Bones at rest or in motion, from the genes (evo_animals) and the ends of the limbs. parts: front, rear (see hand), vane, horns, ears,
    fins, shell, plates (0..1). move: a last word on the limbs."""
    S = A.skeleton(genes, pose, look)
    if move:
        move(S)
    for L in S["legs"]:
        if L.get("growth", 1) < 1:
            P = S["points"][S["kind"] == 1]
            i = np.argmin(np.linalg.norm(P - L["hip"], axis=1))
            out = (L["hip"] - P[i]) * [0, 1, 1]
            L["out"] = unit(out)
            shift = L["out"] * max(flank * S["radii"][S["kind"] == 1][i] - np.linalg.norm(out), 0) * float(smooth(0.6, 0.0, L["growth"]))
            for key in ("hip", "knee", "foot"):
                L[key] = L[key] + shift
    S["head_shape"], S["parts"] = A.head_shape(S), parts
    S["ends"] = [hand(S, L, parts["front" if L["pair"] == 0 and not L.get("rear", S["pairs"] == 1) else "rear"]) for L in S["legs"]]
    return S


def raised(elbow, wrist):
    """The front limbs off the ground: elbow from the shoulder, wrist from the elbow, in lengths of the leg."""

    def move(S):
        for L in S["legs"]:
            if L["pair"] == 0:
                leg = np.linalg.norm(L["hip"] - L["knee"]) + np.linalg.norm(L["knee"] - L["foot"])
                L["knee"] = L["hip"] + np.array(elbow) * [1, L["side"], 1] * leg
                L["foot"] = L["knee"] + np.array(wrist) * [1, L["side"], 1] * leg

    return move


def bud(growth, pair=0):
    """A pair of limbs that is still growing: 1 = its full size."""

    def move(S):
        for L in S["legs"]:
            if L["pair"] == pair:
                L["growth"] = growth
                for key in ("knee", "foot"):
                    L[key] = L["hip"] + (L[key] - L["hip"]) * growth
                for key in ("thigh", "shin", "ankle"):
                    L[key] *= growth

    return move


def digit_bones(E):
    return [b for a, m, t, r, _ in E["digits"] for b in ((a, m, r, 0.9 * r), (m, t, 0.9 * r, 0.74 * r))]


def field(S, missing=True):
    """The skin made for this body alone, as a distance. missing: with the folded digits too."""
    r = S["radius"]

    def f(p):
        d, _ = A.spine_distance(p, S)
        for L, E in zip(S["legs"], S["ends"]):
            near = np.linalg.norm(p - (L["hip"] + L["foot"]) * 0.5, axis=1) < np.linalg.norm(L["hip"] - L["foot"]) * 0.5 + 1.0
            q = p[near]
            e = smin(A.leg_distance(S, L, q), A.egg(q, E["palm"], np.array([0.75, 0.72, 0.5]) * E["size"], E["axes"]), L["ankle"] * 0.5)
            for k, (a, b, ra, rb) in enumerate(digit_bones(E)):
                if missing or E["digits"][k // 2][4]:
                    e = smin(e, A.bone(q, a, b, ra, rb), 0.17 * E["size"])
            d[near] = smin(d[near], e, r * 0.3)
        near = np.linalg.norm(p - S["skull"], axis=1) < S["head"].max() * 2.6
        d[near] = smin(d[near], A.head_distance(S, p[near]), r * 0.32)
        return d

    return f


# ------------------------------------------------------------------ the bones
def line(S):
    """The spine as a curve that never steps back (it does at the root of the tail): places, radii, depths, kinds, length so far."""
    P, keep = S["points"], [0]
    for i in range(1, len(P)):
        if len(keep) < 2 or S["kind"][i] == 2 or (P[i] - P[keep[-1]]) @ (P[keep[-1]] - P[keep[-2]]) > 0:  # a neck may turn sharply: grazing
            keep.append(i)
    P = P[keep]
    return P, S["radii"][keep], S["depth"][keep], S["kind"][keep], np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))])


def spine(S):
    """Bones of the spine: as many in the tail, the trunk and the neck of any body, regular in each. Those of the neck share what shows of it, up
    to the back of the skull; the last one is at its tip, inside the head."""
    P, R, D, kind, arc = line(S)
    a, b = arc[kind == 1][0], arc[kind == 1][-1]
    shown = max(arc[-1] - b - 0.48 * S["head"][0], 0.12 * S["radius"])
    share = S.get("share", np.linspace(0, 1, TRUNK))  # where the bones of the trunk stand along it (evo_pieces.py places them by limb)
    at = np.concatenate([a * np.arange(TAIL) / TAIL, a + (b - a) * share, b + shown * np.arange(1, NECK) / (NECK - 1), arc[-1:]])
    on = lambda x, y: np.stack([np.interp(x, arc, y[:, k]) for k in range(3)], 1) if y.ndim > 1 else np.interp(x, arc, y)
    radius, depth = on(at, R), on(at, D)
    # When next to nothing shows of the neck it fills up between the shoulders and the head, or it would be a groove.
    short = float(smooth(NAPE, 0.1, shown / S["radius"]))
    radius[-NECK:] += short * np.maximum(np.linspace(radius[-NECK - 1], S["head"][1:].mean() * 0.9, NECK) - radius[-NECK:], 0)
    # A bone looks along the spine as it goes over one thickness: sections would cross at the base of a raised neck.
    reach = np.minimum(radius * np.maximum(1, depth), np.minimum(at, arc[-1] - at))
    way = on(at + reach, P) - on(at - reach, P)
    way[[0, -1]] = P[1] - P[0], P[-1] - P[-2]
    x = unit(way)
    y = unit(np.cross(A.UP, x))
    step = np.gradient(at)
    for _ in range(10):  # no sudden change of stretch
        step = np.convolve(np.pad(step, 1, mode="edge"), [0.25, 0.5, 0.25], "valid")
    return dict(place=on(at, P), axes=np.stack([x, y, np.cross(x, y)], 1), size=np.stack([step, radius, radius * depth], 1), at=at)


def between(B, x):
    """Place, axes and size of a point of the spine between two of its bones."""
    i = int(np.clip(math.floor(x), 0, SPINE - 2))
    f = x - i
    mix = lambda key: B[key][i] * (1 - f) + B[key][i + 1] * f
    ax = unit(mix("axes")[0])
    y = unit(np.cross(A.UP, ax))
    return mix("place"), np.array([ax, y, np.cross(ax, y)]), mix("size")


def bones(S):
    """Every bone, always in the same order: names, places, axes, sizes. What is missing keeps its bones, at its root and without size."""
    out, g = [], S["parts"]
    add = lambda name, place, axes, size: out.append((name, np.asarray(place, float), np.asarray(axes, float), np.maximum(np.broadcast_to(size, 3), 1e-5)))
    B = spine(S)
    for k in range(SPINE):
        add(f"spine_{k}", B["place"][k], B["axes"][k], B["size"][k])
    # Head
    H, ax, head = S["head_shape"], S["axes"], S["head"]
    (c, r), (c2, r2) = H["eggs"][1], H["eggs"][2]
    add("skull", S["skull"], ax, head)
    add("muzzle", A.from_head(S, (0.05, 0, -0.2)), ax, head * [max(c[0] + r[0], c2[0] + r2[0]) - 0.05, r[1] / 0.6, r[2] / 0.52])
    for c, r, look, up, side in A.eyes(S):
        add(f"eye_{side}", c, [look, np.cross(up, look), up], r)
    for s in (1, -1):
        m = np.array([1, s, 1])
        add(f"horn_{s}", A.from_head(S, m * [-0.1, 0.36, 0.6]), ax, max(g.get("horns", 0), NONE) * head[2] * 1.9)
        size = max(g.get("ears", 0), NONE) * head[2] * 1.9
        root, out_, front = A.from_head(S, m * [-0.45, 0.55, 0.42]), unit((m * [-0.35, 0.8, 0.75]) @ ax), unit((m * [0.85, 0.4, 0.1]) @ ax)
        F = np.array([out_, unit(np.cross(front - out_ * (front @ out_), out_)), unit(front - out_ * (front @ out_))])
        add(f"ear_{s}_0", root, F, size)
        add(f"ear_{s}_1", root + out_ * size * 0.5, F, size)
    # Limbs
    for n, (L, E) in enumerate(zip(S["legs"], S["ends"])):
        o, F, r, side = E["parts"], E["axes"], E["size"], L["side"]
        # A limb that fades goes flat against the flank, as wide as it would be: drawn in to a point, it would leave a pit.
        thin = float(smooth(0.6, 0.0, L.get("growth", 1)))
        thigh, shin = L["knee"] - L["hip"], L["foot"] - L["knee"]
        wide = max(L["thigh"], L["thigh"] / max(L.get("growth", 1), 0.02) * thin)
        way = unit(unit(thigh) * (1 - thin) + L.get("out", unit(thigh)) * thin)
        add(f"thigh_{n}", L["hip"], limb(way, side), [np.linalg.norm(thigh), wide, wide])
        add(f"shin_{n}", L["knee"], limb(shin, side), [np.linalg.norm(shin), L["shin"], L["shin"]])
        add(f"palm_{n}", E["palm"], F, r)
        for k, (a, m, t, rad, there) in enumerate(E["digits"]):
            add(f"digit_{n}_{k}_0", a, along(a, m, F[2]), [np.linalg.norm(m - a), rad, rad])
            add(f"digit_{n}_{k}_1", m, along(m, t, F[2]), [np.linalg.norm(t - m), rad, rad])
        for k, (a, m, t, rad, there) in enumerate(E["digits"]):
            claw = o.get("claw", 0) * there
            add(f"claw_{n}_{k}", t - unit(t - m) * rad * 0.5, along(m, t, F[2]), [max(claw, NONE) * r * 1.1, *[rad * min(1, 3 * claw)] * 2])
        add(f"hoof_{n}", E["palm"], F, max(o.get("hoof", 0), NONE) * r)
        for k in range(DIGITS - 1):
            p, q = E["digits"][k], E["digits"][k + 1]
            web = o.get("web", 0) * (p[4] and q[4])
            root, end_, wide = (p[0] + q[0]) * 0.5, (p[2] + q[2]) * 0.5, np.linalg.norm(p[2] - q[2])
            x = unit(end_ - root)
            z = unit(F[2] - x * (F[2] @ x))
            add(f"web_{n}_{k}", root, [x, np.cross(z, x), z], [max(web, NONE) * np.linalg.norm(end_ - root), wide if web else NONE * r, r])
        # A veil is held by rays: each stands on the limb and is as long as the veil there.
        vane = L.get("vane", g.get("vane", 0) if L["pair"] == 0 and not L.get("rear") else 0)  # any pair may be a wing
        tip = E["digits"][2][2]
        flank = L["hip"] + np.array([-S["trunk"] * 0.62, 0, S["radius"] * 0.1])
        for k, root in enumerate((L["hip"], (L["hip"] + L["knee"]) * 0.5, L["knee"], (L["knee"] + L["foot"]) * 0.5, E["palm"])):
            u = k / RAYS
            edge = flank * (1 - u) + tip * u + np.array([-0.27, 0, -0.03]) * S["trunk"] * math.sin(math.pi * min(1, u + 0.12))
            way = edge - root
            add(f"ray_{n}_{k}", root, along(root, edge, unit(tip - L["hip"])), [max(vane, NONE) * np.linalg.norm(way), L["shin"], L["shin"]])
    # Fins, shell and plates stand on the spine
    for name, xs in FIN_RAYS.items():
        for k, x in enumerate(xs):
            p, F, size = between(B, x)
            up = -1 if name == "under" else 1
            F = F if up > 0 else np.array([F[0], -F[1], -F[2]])
            add(f"fin_{name}_{k}", p + F[2] * size[2] * 0.72, F, [size[0], size[1], max(g.get("fins", 0), NONE) * S["radius"] * (1.25 if up > 0 else 1)])
    for name, low, high in (("shell", 0.62, 1.3), ("plates", 0.5, 1.0)):
        for k in range(4):
            p, F, size = between(B, TAIL + (TRUNK - 1) * (0.1 + 0.27 * k))
            add(f"{name}_{k}", p, F, size * [1, *[low + (high - low) * g.get(name, 0)] * 2])
    names, place, axes, size = zip(*out)
    assert np.all(np.linalg.det(np.array(axes)) > 0.99), "an axis is mirrored"
    return dict(names=list(names), place=np.array(place), axes=np.array(axes), size=np.array(size))


# ------------------------------------------------------------------ the skin
def sheet(rows):
    rows = np.asarray(rows, float)
    n, m = rows.shape[:2]
    i, j = np.meshgrid(np.arange(n - 1), np.arange(m - 1), indexing="ij")
    a = (i * m + j).ravel()
    return rows.reshape(-1, 3), np.concatenate([np.stack([a, a + 1, a + m + 1], 1), np.stack([a, a + m + 1, a + m], 1)])


def cone(path, radii, sides=8):
    path, a = np.asarray(path, float), np.arange(sides) * K.TAU / sides
    rows = []
    for k, p in enumerate(path):
        x = unit(path[min(k + 1, len(path) - 1)] - path[max(k - 1, 0)])
        y = unit(np.cross(x, [0.31, 0.95, 0.12]))
        rows.append(p + (np.cos(a)[:, None] * y + np.sin(a)[:, None] * np.cross(x, y)) * radii[k])
    v, t = sheet([np.concatenate([r, r[:1]]) for r in rows])
    return v, t


def held(B, at, which):
    """Weights of points placed at `at` among bones that follow each other (their numbers in `which`)."""
    w = np.zeros((len(at), len(B["names"])))
    x = np.clip(at, 0, len(which) - 1)
    i = np.minimum(x.astype(int), max(len(which) - 2, 0))
    n = np.arange(len(at))
    w[n, np.asarray(which)[i]] += 1 - (x - i)
    if len(which) > 1:
        w[n, np.asarray(which)[i + 1]] += x - i
    return w


def flesh(S, B, v, t):
    """Weights of the flesh: by distance to each bone, then spread over the neighbours, less on small parts."""
    r, name = S["radius"], {n: k for k, n in enumerate(B["names"])}
    P, R, D, _, arc = line(S)
    ds, w = A.spine_distance(v, dict(S, points=P, radii=R, depth=D))
    x = np.interp(np.interp(w, np.arange(len(P)), arc), spine(S)["at"], np.arange(SPINE))
    dh = A.head_distance(S, v)
    groups, dist, soft = [None, "skull"], [ds, dh], [0.13 * r, 0.2 * r]
    for n, (L, E) in enumerate(zip(S["legs"], S["ends"])):
        parts = [
            ("thigh", A.bone(v, L["hip"], L["knee"], L["thigh"], L["shin"]), L["shin"]),
            ("shin", A.bone(v, L["knee"], L["foot"], L["shin"], L["ankle"]), L["ankle"]),
            ("palm", A.egg(v, E["palm"], np.array([0.75, 0.72, 0.5]) * E["size"], E["axes"]), E["size"]),
        ]
        for key, d, s in parts:
            groups.append(f"{key}_{n}"), dist.append(d), soft.append(0.3 * s)
        for k, (a, b, ra, rb) in enumerate(digit_bones(E)):
            groups.append(f"digit_{n}_{k // 2}_{k % 2}"), dist.append(A.bone(v, a, b, ra, rb)), soft.append(0.3 * rb)
    dist = np.array(dist)
    near = dist.argmin(0)
    s = np.array(soft)[near]
    s = np.where((near == 0) & (dh < 0.5 * r), soft[1], s)
    M = np.exp(-np.maximum(dist - dist.min(0), 0) / s).T
    # The head only holds what lies ahead of the nape: behind, a short neck would make a ruff.
    q = A.to_head(S, v)
    ahead = smooth(-1.0, -0.4, q[:, 0])
    M[:, 1] *= ahead
    M[:, 0] = np.maximum(M[:, 0], (1 - ahead) * (dh < 0.4 * r))
    M[M < 0.02] = 0
    M /= M.sum(1, keepdims=True)
    # Skull, muzzle and the rim of the eyes share the head.
    eyes = [smooth(1.8, 1.2, np.linalg.norm(v - c, axis=1) / rad) for c, rad, *_ in A.eyes(S)]
    rest, muzzle = 1 - np.clip(eyes[0] + eyes[1], 0, 1), smooth(0.1, 0.55, q[:, 0])
    M = np.concatenate([M, (M[:, 1] * rest * muzzle)[:, None], *[(M[:, 1] * e)[:, None] for e in eyes]], 1)
    M[:, 1] *= rest * (1 - muzzle)
    groups += ["muzzle", "eye_1", "eye_-1"]
    e = np.concatenate([t[:, [0, 1]], t[:, [1, 2]], t[:, [2, 0]]])
    e = np.unique(np.concatenate([e, e[:, ::-1]]), axis=0)
    start, count = np.searchsorted(e[:, 0], np.arange(len(v))), np.bincount(e[:, 0], minlength=len(v))[:, None]
    mean = lambda y: np.add.reduceat(y[e[:, 1]], start, axis=0) / count
    keep = np.clip(0.4 + 0.55 * (1 - s / (0.13 * r)), 0.4, 0.93)[:, None]
    x = x[:, None]
    edge = np.linalg.norm(v[e[:, 0]] - v[e[:, 1]], axis=1).mean()
    turns = lambda reach: max(1, round((reach * r / edge) ** 2 / 0.6))
    for _ in range(turns(SPREAD)):
        M = keep * M + (1 - keep) * mean(M)
    for _ in range(turns(SLIDE)):
        x = 0.4 * x + 0.6 * mean(x)
    W = held(B, x[:, 0], range(SPINE)) * M[:, :1]
    for k, g in enumerate(groups[1:], 1):
        W[:, name[g]] += M[:, k]
    return W


def organs(S, B):
    """What stands on the flesh: eyes, horns, ears, claws, hooves, webs, wings, fins, shell and plates. Vertices, triangles, material, weights, and the
    bone each one belongs to."""
    name, parts = {n: k for k, n in enumerate(B["names"])}, []
    of = lambda bone: (B["place"][name[bone]], B["axes"][name[bone]], B["size"][name[bone]])

    def on(bone, p):
        """Points given in the frame of a bone, 1 = its size."""
        c, F, size = of(bone)
        return c + (np.asarray(p, float) * size) @ F

    def add(v, t, material, at, which):
        parts.append((v, t, material, held(B, np.asarray(at, float), [name[w] for w in which]), which[0]))

    ball, ball_t = K.ico(2)
    for s in (1, -1):
        add(on(f"eye_{s}", ball), ball_t, EYE, np.zeros(len(ball)), [f"eye_{s}"])
        path = [np.array([x, y * s, z]) for x, y, z in HORNS[S["parts"].get("horn", "lyre")]]
        h, ht = cone(path, np.interp(np.linspace(0, 1, len(path)), [0, 0.33, 0.67, 1], [0.137, 0.116, 0.074, 0.01]))
        add(on(f"horn_{s}", h), ht, HORN, np.zeros(len(h)), [f"horn_{s}"])
        us, xs = np.linspace(0, 1, 9), np.linspace(-1, 1, 7)
        wide = lambda u: 0.36 * math.sin(math.pi * min(1, 0.12 + 0.88 * u) ** 0.8)
        e, et = sheet([[(u, wide(u) * x, -0.13 * (1 - x * x)) for x in xs] for u in us])
        add(on(f"ear_{s}_0", e), et, FLESH, np.repeat(us, len(xs)), [f"ear_{s}_0", f"ear_{s}_1"])
    for n, E in enumerate(S["ends"]):
        for k in range(DIGITS):
            c, ct = cone([(0, 0, 0), (0.55, 0, 0), (1, 0, 0)], (0.86, 0.6, 0.08))
            bend = np.interp(c[:, 0], [0, 0.55, 1], [0, 0.25, -0.75])
            add(on(f"claw_{n}_{k}", np.stack([c[:, 0], c[:, 1], c[:, 2] + bend], 1)), ct, HORN, np.zeros(len(c)), [f"claw_{n}_{k}"])
        hoof = np.stack([ball[:, 0] * 0.92 + 0.1, ball[:, 1] * 0.84, np.maximum(ball[:, 2], -0.55) * 0.72 - 0.12], 1)
        add(on(f"hoof_{n}", hoof), ball_t, HORN, np.zeros(len(ball)), [f"hoof_{n}"])
        for k in range(DIGITS - 1):
            w, wt = sheet([[(u, (0.16 + 0.42 * u) * x, 0) for x in np.linspace(-1, 1, 5)] for u in np.linspace(0, 0.92, 5)])
            add(on(f"web_{n}_{k}", w), wt, VEIL, np.zeros(len(w)), [f"web_{n}_{k}"])
        rays = [f"ray_{n}_{k}" for k in range(RAYS)]
        at, us = np.linspace(0, RAYS - 1, 13), np.linspace(0, 1, 6)
        ends = [(B["place"][name[r]], on(r, (1, 0, 0))) for r in rays]
        rows = []
        for a in at:
            i = min(int(a), RAYS - 2)
            root, edge = (ends[i][j] * (1 - a + i) + ends[i + 1][j] * (a - i) for j in (0, 1))
            rows.append([root + (edge - root) * u for u in us])
        w, wt = sheet(rows)
        add(w, wt, VEIL, np.repeat(at, len(us)), rays)
    for fin, xs in FIN_RAYS.items():
        at, us = np.linspace(0, len(xs) - 1, 17), np.linspace(0, 1, 5)
        high = np.sin(np.pi * (np.arange(17) + 0.9) / 17.8) ** 0.7 * (1 - 0.16 * (np.arange(17) % 2))
        rows = []
        for a, h in zip(at, high):
            i = min(int(a), len(xs) - 2)
            root, end = (on(f"fin_{fin}_{i}", p) * (1 - a + i) + on(f"fin_{fin}_{i + 1}", p) * (a - i) for p in ((0, 0, 0), (0, 0, 1)))
            rows.append([root + (end - root) * h * u for u in us])
        w, wt = sheet(rows)
        add(w, wt, VEIL, np.repeat(at, len(us)), [f"fin_{fin}_{k}" for k in range(len(xs))])
    # Shell: a dome over the back. Plates: two rows of leaves of horn.
    at, turns = np.linspace(-0.35, 3.35, 11), np.linspace(-1.75, 1.75, 15)
    ring = lambda kind, a, p: (lambda i: on(f"{kind}_{i}", p) * (1 - a + i) + on(f"{kind}_{i + 1}", p) * (a - i))(int(np.clip(a, 0, 2)))
    dome = np.sqrt(np.maximum(0, 1 - (np.abs(at - 1.5) / 1.9) ** 4))
    w, wt = sheet([[ring("shell", a, (0, math.sin(b) * (0.7 + 0.3 * d), math.cos(b) * (0.7 + 0.3 * d))) for b in turns] for a, d in zip(at, dome)])
    add(w, wt, HORN, np.repeat(at, len(turns)), [f"shell_{k}" for k in range(4)])
    for s in (1, -1):
        for a in np.linspace(0, 3, 7):
            c, ct = cone([(0, 0, 0), (0, 0, 0.5), (0, 0, 1)], (0.34, 0.26, 0.02), 6)
            c = c * [0.9, 0.3, 1]
            root, up = ring("plates", a, (0, s * 0.34, 0.8)), unit(ring("plates", a, (0, s * 0.5, 1.5)) - ring("plates", a, (0, s * 0.34, 0.8)))
            x = unit(ring("plates", min(a + 0.5, 3), (0, 0, 0)) - ring("plates", max(a - 0.5, 0), (0, 0, 0)))
            y = unit(np.cross(up, x))
            c = root + (c * S["radius"] * (0.62 + 0.3 * math.sin(math.pi * a / 3))) @ np.array([np.cross(y, up), y, up])
            add(c, ct, HORN, np.full(len(c), a), [f"plates_{k}" for k in range(4)])
    return parts


def make(S, step=0.045):
    """The skin of a number of leg pairs: vertices, triangles, material of each, bones and weights of the vertices. S: body with every component."""
    B = bones(S)
    pts = [S["points"] - S["radii"][:, None] * 1.5, S["points"] + S["radii"][:, None] * 1.5, [S["skull"] - 0.95, S["skull"] + 0.95]]
    for L, E in zip(S["legs"], S["ends"]):
        ends = np.array([L["hip"], L["knee"], L["foot"], *[d[2] for d in E["digits"]]])
        pts += [ends - E["size"] * 1.3 - 0.05, ends + E["size"] * 1.3 + 0.05]
    pts = np.concatenate(pts)
    v, t = K.mesh_field(field(S), pts.min(0) - 0.05, pts.max(0) + 0.05, step)
    parts = [(v, t, FLESH, flesh(S, B, v, t)), *[o[:4] for o in organs(S, B)]]
    base = np.cumsum([0] + [len(p[0]) for p in parts])
    W = np.concatenate([p[3] for p in parts])
    most = int((W > 0.01).sum(1).max())
    which = np.argsort(-W, axis=1, kind="stable")[:, :INFLUENCES]
    w = np.take_along_axis(W, which, 1)
    return dict(
        v=np.concatenate([p[0] for p in parts]),
        t=np.concatenate([p[1] + b for p, b in zip(parts, base)]),
        material=np.concatenate([np.full(len(p[1]), p[2]) for p in parts]),
        which=which,
        weights=w / w.sum(1, keepdims=True),
        bones=B,
        flesh=len(v),
        most=most,
    )


def wear(skin, S, every=None):
    """The skin on this body: each vertex follows its bones, as the graphics card does. every: these vertices only."""
    old, new = skin["bones"], bones(S)
    assert old["names"] == new["names"]
    M = np.einsum("bki,bk,bkj->bij", old["axes"], new["size"] / old["size"], new["axes"])
    T = new["place"] - np.einsum("bi,bij->bj", old["place"], M)
    pick = slice(None) if every is None else every
    v, out = skin["v"][pick], 0.0
    for k in range(INFLUENCES):
        b = skin["which"][pick, k]
        out = out + skin["weights"][pick, k, None] * (np.einsum("ni,nij->nj", v, M[b]) + T[b])
    return out


def gap(skin, S, step=1):
    """How far the flesh stands from the skin made for this body alone, in body radii (above 0: outside), and the vertices looked at."""
    every = np.arange(0, skin["flesh"], step)
    return field(S, missing=False)(wear(skin, S, every)) / S["radius"], every


def rest(pairs):
    """The body the skin is made on: every component open, and nothing that touches anything else."""
    wide = dict(digits=5, length=2.3 if pairs < 3 else 1.5, thick=0.34, spread=0.5, claw=1, hoof=1, web=1)
    parts = dict(front=wide, rear=wide, vane=1, horns=1, ears=1, fins=1, shell=1, plates=1)

    def apart(S):
        for L in S["legs"]:
            fan = 0.5 - L["pair"] / max(pairs - 1, 1) if pairs > 2 else 0
            L["knee"] = L["knee"] + np.array([0.3 * fan, L["side"] * 0.26, 0])
            L["foot"] = L["foot"] + np.array([0.6 * fan, L["side"] * 0.42, 0])

    return body(A.genome(legs=pairs, vision=0.4, heat=0.0, hunter=0, body=(0.4, 0.25, 0.2, 0.55, 0.8)[pairs]), parts, move=apart)
