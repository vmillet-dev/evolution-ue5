"""Evolution, 3D universe proposals: the bones of an animal, and what stands on its flesh.

`bones` is the reference of section 4 of Docs/Art/UNIVERS.md, to carry over to Unreal: the pose given to the pieces of evo_pieces.py at each frame. `flesh`
shares the vertices of a piece between them, `organs` makes claws, hooves, webs, wings, fins, shell and plates.
The rules are those of a skeletal mesh of Unreal: every bone hangs from a still root and has one place, one rotation and three
scales; a vertex follows eight bones at most, with weights that never change; nothing else moves it.

The jaw, the lids, the places for a sense and what stands on them have their bones, that follow the head: their gestures are to come. Not here yet: lips, gliding membrane.
Lengths are in girths. X forward, Y left, Z up. Axes are given as rows.
"""

import math

import numpy as np

import evo_animals as A
import evo_kit as K
import evo_look as LK
from evo_kit import smin, smooth, unit

TAIL, TRUNK, NECK, DIGITS = 12, 13, 7, 5  # bones of the spine, digits of a hand
SPINE, RAYS = TAIL + TRUNK + NECK, 5
FIN_RAYS = dict(back=(12.5, 16, 20, 25), over=(0.5, 5, 9), under=(0.5, 5, 9))  # where the rays of the fins stand along the spine
INFLUENCES = 8
SPREAD, SLIDE = 0.35, 0.7  # how far weights, and places along the spine, melt into those of the neighbours, in body radii
FLESH, HORN, VEIL = range(3)
NONE = 1e-3  # size of what is missing
NAPE = 0.9  # length of the neck that shows under which it fills up, in body radii
SKULL = np.array([1.35, 0.47, 0.47])  # room the head takes at the end of the neck, in head scales
# Places for a sense on the head, as many as the genome has slots: an ear, a feeler, one more eye. Where each of them is, as FEvoSenseSlotGene counts (along the head, 0 at
# its back and 1 at its tip; around it, 0 under and 1 on top), and how wide, in head scales. Each is there three times: on the left (1), on the right (-1), in the middle (0).
SENSES = ((0.16, 0.68, 0.11), (0.4, 0.84, 0.1), (0.16, 0.4, 0.11), (0.4, 0.16, 0.08), (0.04, 0.86, 0.1), (0.72, 0.84, 0.07), (0.84, 0.46, 0.07), (0.62, 0.14, 0.07))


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


def hand(L, o):
    """The end of a limb: palm and five digits, those that are missing folded just under their knuckle.
    o: digits (how many), length, thick, spread, curl, thumb, axes (see palm; the foot flat by default), claw, hoof, web."""
    r, F = L["reach"], o["axes"](L["side"]) if "axes" in o else np.eye(3)
    palm = L["path"][-1] + F[2] * (-0.33 * r) + F[0] * 0.1 * r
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
    return dict(palm=palm, axes=F, size=r, digits=digits, parts=o, flesh=np.array([0.75, 0.72, 0.5]) * r * o.get("palm", 1))


def seat(S, parts, thick, ends=None):
    """Gives a body its limbs in three parts and their hands. ends: one a pair (see hand)."""
    S["limbs"], S["parts"], S["head"] = [], parts, S["s"] * SKULL
    for q in S["legs"]:
        L = LK.joints(q, S["radius"], thick, S["foot"])
        L.update(reach=L["w"] * 1.55, vane=q.get("vane", 0), at=q.get("at"), toes=[], claws=[], kind="bones")
        if not q.get("free") and q.get("growth", 1) == 1:  # the sole on the ground
            L["path"][-1][2] = max(L["path"][-1][2], L["up"] + 0.8 * L["reach"])
        S["limbs"].append(L)
    S["ends"] = [hand(L, (ends or {}).get(L["pair"], {})) for L in S["limbs"]]
    return S


def body(genes, parts, pose=None, move=None, look=None, head=None, ends=None):
    """A body with its genes, in a posture: what `bones` needs. parts: fins, shell, plates (0..1). move: a last word on the limbs. head: a name of
    evo_look.HEADS."""
    L = dict(LK.shape_of(genes), **(look or {}))
    S = A.skeleton(genes, pose, {k: v for k, v in L.items() if k != "thick"})
    if move:
        move(S)
    return seat(LK.head_on(S, head), parts, L["thick"], ends)


def digit_bones(E):
    return [b for a, m, t, r, _ in E["digits"] for b in ((a, m, r, 0.9 * r), (m, t, 0.9 * r, 0.74 * r))]


def field(S):
    """The skin made for this body alone, as a distance."""
    r = S["radius"]

    def f(p):
        d, _ = A.spine_distance(p, S)
        for L, E in zip(S["limbs"], S["ends"]):
            low, high = L["path"].min(0) - E["size"] * 2.5 - 3 * L["radii"][0], L["path"].max(0) + E["size"] * 2.5 + 3 * L["radii"][0]
            near = ((p > low) & (p < high)).all(1)
            if not near.any():
                continue
            q = p[near]
            e = smin(LK.limb_distance(L, q)[0], A.egg(q, E["palm"], E["flesh"], E["axes"]), L["w"] * 0.5)
            for k, (a, b, ra, rb) in enumerate(digit_bones(E)):
                if E["digits"][k // 2][4]:
                    e = smin(e, A.bone(q, a, b, ra, rb), 0.17 * E["size"])
            d[near] = smin(d[near], e, min(r * 0.3, L["w"] * 1.5))
        near = np.linalg.norm(p - S["skull"], axis=1) < S["s"] * 2.4
        if near.any():
            d[near] = smin(d[near], LK.head_distance(S, p[near]), S["neck_k"])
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


def senses(S):
    """The places for a sense on a head: for each, where its middle is on the skin, its axes (out of the skin, then to its left, then towards the nose) and its size."""
    H, out, far = S["look"], {}, np.linspace(1.3, 0, 1301)[:, None]
    mouth = H["mouth"]["line"] if H.get("mouth") else ((0.1, -0.12), (0.62, -0.1))
    tip, low = max(x for x, _ in mouth), mouth[-1][1]
    depth = lambda q: LK.head_distance(S, LK.from_head(S, q)) / S["s"]
    seen = []
    for k, (u, high, size) in enumerate(SENSES):
        x = -0.62 + (tip + 0.6) * u
        heart = np.array([x, 0, np.interp(x, [-0.2, tip], [0.05, 0.55 * low])])
        for side in (1, 0):
            turn = (1 - high) * math.pi if side else math.pi * (high < 0.5)
            ray = heart + far * np.array([0, math.sin(turn), math.cos(turn)])
            c = ray[int(np.argmax(depth(ray) < 0))]
            e = np.eye(3) * 0.03
            n = unit(depth(c + e) - depth(c - e)) * [1, side, 1]
            # A narrow head, or an eye too near: a smaller place.
            size_ = min(size, *[np.linalg.norm(c - d) - r - 0.02 for d, r in seen if side], c[1] - 0.02 if side else 9, np.linalg.norm(c - H["eyes"]["at"]) - 1.7 * H["eyes"]["r"])
            if side:
                seen.append((c, size_))
            for s in (1, -1) if side else (0,):
                mirror = np.array([1, s or 1, 1])
                x_, z = n * mirror, np.array([1.0, 0, 0]) if abs(n[0]) < 0.9 else np.array([0, 0, 1.0])
                z = unit(z - x_ * (z @ x_))
                out[f"sense_{s}_{k}"] = LK.from_head(S, c * mirror), np.array([x_, np.cross(z, x_), z]) @ S["axes"], max(size_, 0.04) * S["s"]
    return out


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
    # Head: rigid. The muzzle has its own bone, for the genes that stretch it.
    add("skull", S["skull"], S["axes"], S["s"])
    add("muzzle", LK.from_head(S, (0.3, 0, -0.1)), S["axes"], S["s"])
    for c, r, look, up, side in LK.eyes(S):
        add(f"eye_{side}", c, [look, np.cross(up, look), up], r)
    # The jaw turns on its hinge, under the ear; the lids, upper then lower, on the middle of their eye. What stands on a place for a sense has two bones of its own.
    hinge, chin = LK.jaw(S)
    add("jaw", hinge, along(hinge, chin, S["axes"][2]), [np.linalg.norm(chin - hinge), 0.2 * S["s"], 0.2 * S["s"]])
    for c, r, look, up, side in LK.eyes(S):
        for k in range(2):
            add(f"lid_{side}_{k}", c, [look, np.cross(up, look), up], r)
    for name, (c, F, size) in (places := senses(S)).items():
        add(name, c, F, size)
    c, F, size = places["sense_1_0"]
    for k in range(2):
        add(f"organ_{k}", c + F[0] * size * (0.35 + 3.0 * k), F, [3.0 * size, size, size])
    # Limbs: three bones, a palm, digits, claws
    for n, (L, E) in enumerate(zip(S["limbs"], S["ends"])):
        o, F, r, side, P = E["parts"], E["axes"], E["size"], L["side"], L["path"]
        for k, bone in enumerate(("thigh", "shin", "cannon")):
            way = P[k + 1] - P[k]
            add(f"{bone}_{n}", P[k], limb(way, side), [np.linalg.norm(way), L["radii"][k], L["radii"][k]])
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
        vane, tip = L.get("vane", 0), E["digits"][2][2]  # any pair may be a wing
        flank = P[0] + np.array([-S["trunk"] * 0.62, 0, S["radius"] * 0.1])
        for k, root in enumerate((P[0], (P[0] + P[1]) * 0.5, P[1], P[2], E["palm"])):
            u = k / RAYS
            edge = flank * (1 - u) + tip * u + np.array([-0.27, 0, -0.03]) * S["trunk"] * math.sin(math.pi * min(1, u + 0.12))
            way = edge - root
            add(f"ray_{n}_{k}", root, along(root, edge, unit(tip - P[0])), [max(vane, NONE) * np.linalg.norm(way), L["radii"][1], L["radii"][1]])
    # Fins, shell and plates stand on the spine
    for name, xs in FIN_RAYS.items():
        for k, x in enumerate(xs):
            p, F, size = between(B, x)
            up = -1 if name == "under" else 1
            F = F if up > 0 else np.array([F[0], -F[1], -F[2]])
            add(f"fin_{name}_{k}", p + F[2] * size[2] * 0.72, F, [size[0], size[1], max(g.get("fins", 0), NONE) * S["radius"] * (1.3 if up > 0 else 1)])
    for name, low, high in (("shell", 0.62, 1.3), ("plates", 0.5, 1.0)):
        for k in range(4):
            p, F, size = between(B, TAIL + (TRUNK - 1) * (0.1 + 0.27 * k))
            add(f"{name}_{k}", p, F, size * [1, *[low + (high - low) * g.get(name, 0)] * 2])
    names, place, axes, size = zip(*out)
    assert np.all(np.linalg.det(np.array(axes)) > 0.99), "an axis is mirrored"
    return dict(names=list(names), place=np.array(place), axes=np.array(axes), size=np.array(size))


# ------------------------------------------------------------------ the flesh, and what stands on it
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
    dh = LK.head_distance(S, v)
    groups, dist, soft = [None, "skull"], [ds, dh], [0.13 * r, 0.2 * r]
    for n, (L, E) in enumerate(zip(S["limbs"], S["ends"])):
        J, a = L["path"], L["radii"]
        for k, bone in enumerate(("thigh", "shin", "cannon")):
            groups.append(f"{bone}_{n}"), dist.append(A.bone(v, J[k], J[k + 1], a[k], a[k + 1])), soft.append(0.35 * a[k + 1])
        groups.append(f"palm_{n}"), dist.append(A.egg(v, E["palm"], E["flesh"], E["axes"])), soft.append(0.3 * E["size"])
        for k, (a, b, ra, rb) in enumerate(digit_bones(E)):
            groups.append(f"digit_{n}_{k // 2}_{k % 2}"), dist.append(A.bone(v, a, b, ra, rb)), soft.append(0.3 * rb)
    dist = np.array(dist)
    near = dist.argmin(0)
    s = np.array(soft)[near]
    s = np.where((near == 0) & (dh < 0.5 * r), soft[1], s)
    M = np.exp(-np.maximum(dist - dist.min(0), 0) / s).T
    # The head only holds what lies ahead of the nape: behind, a short neck would make a ruff.
    q = LK.to_head(S, v)
    ahead = smooth(-0.9, -0.4, q[:, 0])
    M[:, 1] *= ahead
    M[:, 0] = np.maximum(M[:, 0], (1 - ahead) * (dh < 0.4 * r))
    M[M < 0.02] = 0
    M /= M.sum(1, keepdims=True)
    # Skull, muzzle, jaw and lids share the head: a lid holds its half of the rim of its eye, the jaw all that is under the lips.
    share = {}
    for c, rad, _, up, side in LK.eyes(S):
        rim, above = smooth(1.8, 1.2, np.linalg.norm(v - c, axis=1) / rad), smooth(-0.15, 0.15, (v - c) @ up / rad)
        share[f"lid_{side}_0"], share[f"lid_{side}_1"] = rim * above, rim * (1 - above)
    rest, jaw, muzzle = 1 - np.clip(sum(share.values()), 0, 1), LK.under_lips(S, q), smooth(0.45, 0.8, q[:, 0])
    share.update(jaw=rest * jaw, muzzle=rest * (1 - jaw) * muzzle)
    M = np.concatenate([M, M[:, 1:2] * np.stack(list(share.values()), 1)], 1)
    M[:, 1] *= rest * (1 - jaw) * (1 - muzzle)
    groups += list(share)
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
    """What stands on the flesh: claws, hooves, webs, wings, fins, shell and plates. Vertices, triangles, material, weights, how far from its root each vertex
    is (0..1), and the bone each one belongs to."""
    name, parts = {n: k for k, n in enumerate(B["names"])}, []
    of = lambda bone: (B["place"][name[bone]], B["axes"][name[bone]], B["size"][name[bone]])

    def on(bone, p):
        """Points given in the frame of a bone, 1 = its size."""
        c, F, size = of(bone)
        return c + (np.asarray(p, float) * size) @ F

    def add(v, t, material, at, which, far=None):
        parts.append((v, t, material, held(B, np.asarray(at, float), [name[w] for w in which]), np.zeros(len(v)) if far is None else far, which[0]))

    ball, ball_t = K.ico(2)
    for n, E in enumerate(S["ends"]):
        for k in range(DIGITS):
            c, ct = cone([(0, 0, 0), (0.55, 0, 0), (1, 0, 0)], (0.86, 0.6, 0.08))
            bend = np.interp(c[:, 0], [0, 0.55, 1], [0, 0.25, -0.75])
            add(on(f"claw_{n}_{k}", np.stack([c[:, 0], c[:, 1], c[:, 2] + bend], 1)), ct, HORN, np.zeros(len(c)), [f"claw_{n}_{k}"])
        for s in (1, -1):  # cloven
            hoof = np.stack([ball[:, 0] * 0.6 + 0.3 - 0.12 * ball[:, 2], ball[:, 1] * 0.27 + 0.25 * s, np.maximum(ball[:, 2], -0.6) * 0.42 - 0.2], 1)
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
        add(w, wt, VEIL, np.repeat(at, len(us)), rays, np.tile(us, len(at)))
    for fin, xs in FIN_RAYS.items():
        at, us = np.linspace(0, len(xs) - 1, 17), np.linspace(0, 1, 5)
        high = np.sin(np.pi * (np.arange(17) + 0.9) / 17.8) ** 0.7 * (1 - 0.16 * (np.arange(17) % 2))
        rows = []
        for a, h in zip(at, high):
            i = min(int(a), len(xs) - 2)
            root, end = (on(f"fin_{fin}_{i}", p) * (1 - a + i) + on(f"fin_{fin}_{i + 1}", p) * (a - i) for p in ((0, 0, 0), (0, 0, 1)))
            rows.append([root + (end - root) * h * u for u in us])
        w, wt = sheet(rows)
        add(w, wt, VEIL, np.repeat(at, len(us)), [f"fin_{fin}_{k}" for k in range(len(xs))], np.tile(us, len(at)))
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
