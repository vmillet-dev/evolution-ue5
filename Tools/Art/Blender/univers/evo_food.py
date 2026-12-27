"""Evolution, 3D universe proposals: what the animals eat, and the plants the game already sows that had no new model.

Every food of the game shows how much of it is left (DA_Flora: FoodDisplay). Here left goes from 1 (full) to 0 (eaten): what is eaten goes, the plant stays.
Same writing as evo_flora: small solid leaves, colours on the vertices, nothing transparent.
Materials, by slot: 0 what is painted on the vertices, 1 leaves (evo_flora.leaf_material), 2 wood or stone.
"""

import numpy as np

import evo_flora as F
import evo_kit as K
from evo_flora import UP, blossom, stem, trunk
from evo_kit import TAU, unit

PAINT, LEAF, WOOD = 0, 1, 2


def around(a, out=1.0, up=0.0):
    return np.array([np.cos(a) * out, np.sin(a) * out, up])


def ball(parts, at, size, color, light=0.35, detail=2, slot=PAINT, squash=1.0):
    """Small round thing, lighter on top."""
    v, t = K.ico(detail)
    c = np.array(K.col(color))
    parts.add(np.asarray(at) + v * size * [1, 1, squash], t, v, slot=slot, paint=c * (1 - light * 0.6 + light * K.smooth(-0.6, 0.9, v[:, 2]))[:, None])


# ------------------------------------------------------------------ food of the trees
def fruit(kind="round", seed=1, left=1.0, materials=()):
    """Bunch hanging from a twig (top at the origin). kinds: round, berries, pod. Eaten: the stalks alone."""
    rng = np.random.default_rng(seed)
    parts = K.Parts()
    count = {"round": 5, "berries": 34, "pod": 6}[kind]
    foot = np.array([0, 0, -0.12])
    trunk(parts, [[0, 0, 0.05], [0.01, 0, -0.04], foot], [0.016, 0.013, 0.01], sides=6, lobes=0, slot=WOOD)
    for i in range(count):
        a, s = i * 2.4 + rng.normal(0, 0.2), (i + 0.5) / count
        if kind == "round":
            at = foot + around(a, 0.105, -0.07 - 0.15 * s)
        elif kind == "berries":
            at = foot + around(a, 0.095 * np.sin(np.pi * min(0.95, 0.22 + 0.72 * s)), -0.03 - 0.3 * s)
        else:
            at = foot + around(a, 0.085, -0.05 - 0.05 * s)
        stem(parts, foot - UP * 0.02, at + UP * 0.02, 0.0045, "#7a8a3a")
        if i >= round(left * count):
            continue
        if kind == "round":
            v, t = K.ico(3)
            dent = 1 - 0.3 * np.exp(-((v[:, 0] ** 2 + v[:, 1] ** 2) / 0.09)) * (v[:, 2] > 0)
            ripe = np.array(K.col("#e2432c")) + (np.array(K.col("#f7a63a")) - K.col("#e2432c")) * K.smooth(0.2, 0.9, v @ unit([0.5, -0.4, 0.55]))[:, None]
            parts.add(at - UP * 0.055 + v * [0.066, 0.066, 0.061] * dent[:, None], t, None, paint=ripe)
            nv, nt, nn, _, _ = K.leaves([at], [around(a, 0.8, 0.25)], [UP], 0.085, 0.045)
            parts.add(nv, nt, nn, paint=K.col("#5f9b35"))
        elif kind == "berries":
            ball(parts, at, 0.027 * rng.uniform(0.85, 1.12), ("#4a3b9e", "#5c49b8", "#3a4fae")[i % 3], 0.8, 2)
        else:
            d = unit(around(a, 0.42, -1.0))
            path = K.curve([at, at + d * 0.11 + around(a, 0.02), at + d * 0.24 - around(a, 0.025)], 4)
            wave = 1 + 0.16 * np.sin(np.linspace(0, 1, len(path)) * 26)
            v, t, n, s2, _ = K.tube(path, 0.021 * wave * np.sin(np.pi * np.linspace(0.08, 0.95, len(path))) ** 0.5, 8)
            c, e = np.array(K.col("#b4692c")), np.array(K.col("#e8b04a"))
            parts.add(v, t, n, paint=c + (e - c) * K.smooth(0.1, 0.8, s2)[:, None])
    v, t, n, _, _ = K.leaves(np.repeat([[0, 0, -0.03]], 4, 0), [around(k * TAU / 4 + 0.4, 1, 0.05) for k in range(4)], np.repeat([UP], 4, 0), 0.17, 0.085)
    parts.add(v, t, n, slot=LEAF, tone=0.6, shade=0.9, rise=0.7)
    return parts.mesh("fruit_" + kind, materials)


def browse(seed=1, left=1.0, materials=(), height=0.62):
    """Low leafy shoots under the trees. Eaten: bare twigs, a few leaves at the foot."""
    rng = np.random.default_rng(seed)
    parts = K.Parts()
    base, axis, normal, size, tone, shade, rise = ([] for _ in range(7))
    for k in range(13):
        a = k * 2.4 + rng.normal(0, 0.2)
        out = 0.06 + 0.2 * np.sqrt(k / 13)
        h = height * rng.uniform(0.75, 1.1) * (1 - 0.35 * out) * K.mix(0.72, 1.0, left)
        path = K.curve([around(a, out * 0.35, -0.03), around(a, out * 0.9, h * 0.5), around(a, out * 1.55, h)], 5)
        trunk(parts, path[::3], np.linspace(0.013, 0.004, len(path[::3])), sides=5, lobes=0, slot=WOOD)
        steps = 11
        for i in range(steps):
            s = (i + 1.2) / (steps + 0.6)
            if s > K.mix(0.24, 2.0, left) or (left < 1 and rng.uniform() > 0.25 + left):
                continue
            p = path[min(len(path) - 1, int(s * (len(path) - 1)))]
            for way in (0, np.pi):
                d = around(i * 1.6 + way + a, 1.0, 0.75)
                base.append(p)
                axis.append(d)
                normal.append(UP + d * 0.2)
                size.append(0.15 * np.sin(np.pi * (0.2 + 0.62 * s)) * rng.uniform(0.85, 1.15))
                tone.append(rng.uniform())
                shade.append(K.mix(0.35, 1.0, s))
                rise.append(s)
    if base:
        v, t, n, _, i = K.leaves(np.array(base), np.array(axis), np.array(normal), np.array(size), np.array(size) * 0.5, fold=0.2, curl=0.25)
        parts.add(v, t, n, slot=LEAF, tone=np.array(tone)[i], shade=np.array(shade)[i], rise=np.array(rise)[i])
    return parts.mesh("browse", materials)


# ------------------------------------------------------------------ food of the open ground
def grain(kind="ear", seed=1, left=1.0, materials=(), stalks=11):
    """Clump of stalks with their seeds. kinds: ear, plume, panicle. Eaten: bare straw."""
    rng = np.random.default_rng(seed)
    parts = K.Parts()
    straw = np.array(K.col("#c9b06a")) * (0.75 + 0.25 * left)
    gold = {"ear": ("#e0a02c", "#ffdc72"), "plume": ("#d9a58c", "#fff0dc"), "panicle": ("#b5532b", "#f0a04a")}[kind]
    c, e = np.array(K.col(gold[0])), np.array(K.col(gold[1]))
    a = rng.uniform(0, TAU, 26)
    foot = np.stack([np.cos(a), np.sin(a), np.zeros(26)], 1) * 0.07 * np.sqrt(rng.uniform(0, 1, 26))[:, None]
    v, t, n, s, _ = K.blades(foot, np.repeat([UP], 26, 0), np.stack([np.cos(a), np.sin(a), np.zeros(26)], 1) * 0.4, rng.uniform(0.16, 0.36, 26), 0.017)
    low, high = np.array(K.col("#6f8a35")) * K.mix(1.0, 1.0, left), np.array(K.col("#d6c26a"))
    parts.add(v, t, n, paint=low + (high - low) * K.smooth(0.0, 0.9, s)[:, None])
    for k in range(stalks):
        a = k * 2.4 + rng.normal(0, 0.3)
        r, h = 0.075 * np.sqrt((k + 0.5) / stalks), rng.uniform(0.46, 0.66)
        lean = around(a, 1.0) * rng.uniform(0.06, 0.17) * (1 if left > 0.5 else 1.6)
        path = K.curve([around(a, r, -0.02), around(a, r, h * 0.5) + lean * 0.35, around(a, r, h) + lean], 5)
        v, t, n, _, _ = K.tube(path, np.linspace(0.0065, 0.004, len(path)), 5)
        parts.add(v, t, n, paint=straw)
        top, up = path[-1], unit(path[-1] - path[-3])
        if rng.uniform() > left + 0.08:
            continue
        side, across = (x[0] for x in K.frame(up[None]))
        if kind == "ear":
            m = 22
            q, turn = np.arange(m) / m, np.arange(m) * np.pi / 2 + 0.3
            d = np.cos(turn)[:, None] * side + np.sin(turn)[:, None] * across
            at = top + up * (q * 0.15)[:, None] + d * 0.006
            v, t, n, s, _ = K.leaves(at, up * 1.0 + d * 0.5, d, 0.05 * (1 - 0.3 * q), 0.024, fold=-0.25, curl=-0.15)
            parts.add(v, t, n, paint=c + (e - c) * s[:, None])
            v, t, n, _, _ = K.leaves(at + up * 0.03, up * 1.0 + d * 0.42, d, 0.12, 0.004, sharp=True)
            parts.add(v, t, n, paint=e)
        elif kind == "plume":
            m = 70
            q, turn = np.sqrt(rng.uniform(0, 1, m)), rng.uniform(0, TAU, m)
            d = np.cos(turn)[:, None] * side + np.sin(turn)[:, None] * across
            v, t, n, s, _ = K.leaves(
                top - up * 0.03 + up * (q * 0.2)[:, None], up * 0.9 + d * 0.62, d + up * 0.3, 0.1 * (1.15 - 0.55 * q), 0.017, curl=0.35, sharp=True
            )
            parts.add(v, t, unit(np.repeat(d, 5, 0) + UP * 0.7), paint=c + (e - c) * K.smooth(0.0, 0.8, s)[:, None])
        else:
            for i in range(9):
                q, d = i / 9, np.cos(i * 2.4) * side + np.sin(i * 2.4) * across
                p = top - up * 0.02 + up * q * 0.16
                end = p + d * 0.075 * (1 - 0.5 * q) + up * 0.03 - UP * 0.035
                stem(parts, p, end, 0.002, "#b98a4a")
                for j in range(5):
                    ball(parts, p + (end - p) * (0.35 + 0.17 * j) - UP * 0.004, 0.0108, gold[(i + j) % 2], 0.4, 1)
    return parts.mesh("grain_" + kind, materials)


def turf(seed=1, left=1.0, materials=(), radius=0.36, height=0.27, colors=("#2c7a3e", "#5fae3c", "#c6dd5a"), blades=620, seeds=0):
    """Patch of meadow in one piece (in the scenes, grass is scattered and takes the colour of the ground). Eaten: cropped short, the soil shows."""
    rng = np.random.default_rng(seed)
    parts = K.Parts()
    c0, c1, c2 = (np.array(K.col(x)) for x in colors)
    v, t = F.disc(np.zeros(3), UP, radius * 1.02, 0.03, 30, (1.0, 0.85, 0.65, 0.4))
    soil = np.array(K.col("#7a5a3c")) + (c0 - K.col("#7a5a3c")) * K.mix(0.25, 0.85, left)
    parts.add(v - UP * 0.012, t, None, paint=soil * (0.8 + 0.4 * K.noise(v, 26.0, 3))[:, None])
    m = int(blades * K.mix(0.62, 1.0, left))
    a, r = rng.uniform(0, TAU, m), radius * np.sqrt(rng.uniform(0, 1, m))
    foot = np.stack([np.cos(a) * r, np.sin(a) * r, 0.03 * (1 - (r / radius) ** 2) - 0.012], 1)
    tuft = K.fbm(foot, 9.0, 2, seed)
    h = height * rng.uniform(0.6, 1.15, m) * (0.65 + 0.7 * tuft) * K.mix(0.24, 1.0, left)
    q = rng.uniform(0, TAU, m)
    lean = np.stack([np.cos(q), np.sin(q), np.zeros(m)], 1) * rng.uniform(0.1, 0.5, m)[:, None] + foot * [0.5, 0.5, 0]
    v, t, n, s, i = K.blades(foot, UP + rng.normal(0, 0.06, (m, 3)), lean, h, 0.021 * rng.uniform(0.75, 1.3, m))
    tone = rng.uniform(0.85, 1.15, m)[i][:, None]
    c = c0 + (c1 - c0) * K.smooth(0.0, 0.7, s)[:, None]
    c = c + (c2 - c) * (K.smooth(0.55, 1.0, s) * 0.55 * left)[:, None]
    parts.add(v, t, n, paint=c * tone)
    for k in range(seeds):
        a = k * 2.4
        foot = around(a, radius * 0.8 * np.sqrt((k + 0.5) / seeds))
        top = foot * 1.15 + UP * height * rng.uniform(1.15, 1.45)
        stem(parts, foot, top, 0.0032, "#c8b060")
        hv, ht, hn, _, _ = K.tube(K.curve([top - UP * 0.01, top + UP * 0.05, top + UP * 0.1], 3), [0.004, 0.011, 0.013, 0.013, 0.011, 0.007, 0.002], 6)
        parts.add(hv, ht, hn, paint=K.col("#ead28a"))
    return parts.mesh("turf", materials)


def insects(seed=1, left=1.0, materials=(), count=46, radius=0.42):
    """What the swarms of the game look like close by: small dark bodies, pale wings."""
    rng = np.random.default_rng(seed)
    parts = K.Parts()
    iv, it = K.ico(1)
    for k in range(int(count * left)):
        d = unit(rng.normal(0, 1, 3))
        at = d * [radius, radius, radius * 0.42] * rng.uniform(0.2, 1.0) ** 0.5 + UP * 0.47
        a, s = rng.uniform(0, TAU), rng.uniform(0.75, 1.25)
        way, side = around(a), around(a + np.pi / 2)
        parts.add(
            at + (iv[:, :1] * way * 0.018 + iv[:, 1:2] * side * 0.009 + iv[:, 2:] * UP * 0.009) * s,
            it,
            None,
            paint=K.col(("#3a2a18", "#2a3340", "#6a4a1c")[k % 3]),
        )
        v, t, n, _, _ = K.leaves(
            np.repeat(at[None] + UP * 0.006, 2, 0), [side * w - way * 0.35 + UP * 0.6 for w in (1, -1)], np.repeat([UP], 2, 0), 0.042 * s, 0.02 * s, curl=0
        )
        parts.add(v, t, n, paint=K.col("#f3f6e6"))
    return parts.mesh("insects", materials)


def tuber(seed=1, left=1.0, materials=()):
    """Rosette of broad leaves over swollen roots that show through the soil. Eaten: a dug hole, leaves lying down."""
    rng = np.random.default_rng(seed)
    parts = K.Parts()
    soil = np.array(K.col("#6d4a30"))
    # Mound, or the hole that diggers leave with its clods.
    v, t = F.disc(np.array([0, 0, 0.0]), UP, 0.27, 0.05 * left, 26, (1.0, 0.86, 0.7, 0.5, 0.28))
    r = np.hypot(v[:, 0], v[:, 1]) / 0.27
    v[:, 2] += (K.fbm(v, 9.0, 2, seed) - 0.5) * 0.045 * (r < 0.98) - 0.012 + 0.03 * (1 - left)
    if left < 1:
        v[:, 2] += (1 - left) * (0.055 * np.exp(-(((r - 0.74) / 0.16) ** 2)) - 0.0 * r)
    dark = 1 - (1 - left) * 0.62 * K.smooth(0.62, 0.35, r)
    parts.add(v, t, None, paint=soil * (0.8 + 0.35 * K.noise(v, 30.0, 2))[:, None] * dark[:, None])
    for i in range(int(16 * (1 - left))):
        a, s = rng.uniform(0, TAU), rng.uniform(0.018, 0.042)
        p, q = F.rock_shape(seed + i, s, 9, (1.2, 1.0, 0.8), 1)
        parts.add(p + around(a, rng.uniform(0.2, 0.36), s * 0.4), q, None, paint=soil * rng.uniform(0.8, 1.25))
    for i in range(6):
        a = TAU * i / 6 + rng.uniform(-0.25, 0.25)
        if i >= round(left * 6):
            continue
        iv, it = K.ico(3)
        d = unit(around(a, 0.8, 0.5))
        s1, s2 = (x[0] for x in K.frame(d[None]))
        ring = 1 + 0.035 * np.sin(iv[:, 2] * 24)
        p = around(a, 0.15, 0.004) + (iv[:, :1] * s1 + iv[:, 1:2] * s2) * 0.047 * ring[:, None] + iv[:, 2:] * d * 0.1
        c, e = np.array(K.col("#94462f")), np.array(K.col("#d98f63"))
        parts.add(p, it, None, paint=(c + (e - c) * K.smooth(-0.2, 0.9, iv[:, 2])[:, None]) * (0.93 + 0.07 * np.sin(iv[:, 2] * 24))[:, None])
    n = 11
    a = np.arange(n) * 2.4 + rng.normal(0, 0.15, n)
    lift = np.where(np.arange(n) % 2 == 0, 1.25, 0.72) * K.mix(0.14, 1.0, left)
    d = np.stack([np.cos(a), np.sin(a), lift], 1)
    base = np.stack([np.cos(a), np.sin(a), np.zeros(n)], 1) * 0.03 + UP * 0.05
    length = rng.uniform(0.29, 0.38, n) * K.mix(0.75, 1.0, left)
    for p, q, s in zip(base, unit(d), length):
        stem(parts, p - UP * 0.04, p + q * s * 0.42, 0.007, "#a8506a")
    v, t, nn, s, i = K.leaves(base + unit(d) * (length * 0.36)[:, None], d, UP - d * 0.35, length * 0.78, length * 0.47, fold=0.16, curl=0.32, shape=0.42)
    if left > 0.5:
        parts.add(v, t, nn, slot=LEAF, tone=rng.uniform(0, 1, n)[i], shade=0.5 + 0.5 * s, rise=0.45 + 0.4 * s)
    else:
        c, e = np.array(K.col("#7d7a35")), np.array(K.col("#c2a552"))
        parts.add(v, t, nn, paint=c + (e - c) * s[:, None])
    return parts.mesh("tuber", materials)


def lichen(seed=1, left=1.0, materials=()):
    """Stones under crusts (slot 1: the material of the stone does them) and grey cushions of thin forks between them. Eaten: bare stones (slot 2)."""
    rng = np.random.default_rng(seed)
    parts = K.Parts()
    for at, size, stretch in (((0, 0.06, 0), 0.22, (1.3, 1.0, 0.75)), ((0.33, -0.06, 0), 0.13, (1.1, 1.0, 0.8)), ((-0.32, -0.03, 0), 0.11, (1.2, 0.9, 0.75))):
        p, t = F.rock_shape(seed + int(size * 100), size, 13, stretch, 4)
        p = p + np.array(at) - UP * (p[:, 2].min() + size * 0.12)
        parts.add(p, t, None, slot=LEAF if left > 0.5 else WOOD, shade=K.smooth(-0.05, 0.1, p[:, 2]))
    c, e = np.array(K.col("#93a888")), np.array(K.col("#f1f4e2"))
    for at, r in (
        ((-0.1, -0.2), 0.1),
        ((0.12, -0.24), 0.115),
        ((0.3, -0.24), 0.075),
        ((-0.27, -0.17), 0.075),
        ((0.46, -0.02), 0.07),
        ((-0.47, 0.02), 0.065),
        ((0.02, -0.34), 0.07),
    ):
        r = r * K.mix(0.42, 1.0, left)
        if left < 1 and rng.uniform() < 0.45:
            continue
        foot = np.array([*at, 0.0])
        for q in K.fibonacci(74, seed + int(r * 1e4), 0.45):
            if q[2] < 0.02:
                continue
            knee = foot + q * r * 0.6
            v, t, n, s, _ = K.tube(np.array([foot, knee]), [0.005, 0.0055], 4, caps=False)
            parts.add(v, t, n, paint=c * 0.62)
            for turn in rng.uniform(0, TAU) + np.arange(3) * TAU / 3:
                s1, s2 = (x[0] for x in K.frame(q[None]))
                d = unit(q + (np.cos(turn) * s1 + np.sin(turn) * s2) * 0.62)
                v, t, n, s, _ = K.tube(np.array([knee, knee + d * r * 0.26, knee + d * r * 0.45 + UP * 0.006]), [0.0055, 0.0048, 0.0062], 4)
                parts.add(v, t, n, paint=c + (e - c) * K.smooth(0.1, 0.95, s)[:, None])
    return parts.mesh("lichen", materials)


def caps(seed=1, left=1.0, materials=(), color="#f0a02e"):
    """Funnel mushrooms in a cluster, for those who eat them. Eaten: cut feet."""
    rng = np.random.default_rng(seed)
    parts = K.Parts()
    c = np.array(K.col(color))
    sides = 20
    q = np.arange(sides) / sides * TAU
    # Height, radius, light: up the outside, over the wavy rim, down inside.
    outline = np.array(
        [
            (-0.05, 0.2, 0.6),
            (0.3, 0.2, 0.75),
            (0.62, 0.36, 0.82),
            (0.86, 0.78, 0.9),
            (0.94, 0.95, 1.0),
            (0.985, 1.0, 1.15),
            (1.0, 0.96, 1.2),
            (0.98, 0.88, 1.12),
            (0.9, 0.66, 0.98),
            (0.78, 0.36, 0.8),
            (0.68, 0.06, 0.6),
        ]
    )
    m = len(outline)
    i, j = np.meshgrid(np.arange(m - 1), np.arange(sides), indexing="ij")
    p, r = i * sides + j, i * sides + (j + 1) % sides
    tris = np.concatenate([np.stack([p, r, r + sides], -1).reshape(-1, 3), np.stack([p, r + sides, p + sides], -1).reshape(-1, 3)])
    for k in range(9):
        a = k * 2.4 + rng.normal(0, 0.2)
        foot = around(a, 0.13 * np.sqrt(k / 9) + (0.03 if k else 0))
        h, w = rng.uniform(0.11, 0.19) * (1.1 if k < 3 else 0.8), rng.uniform(0.055, 0.085) * (1.1 if k < 3 else 0.8)
        if k >= round(left * 9):
            v, t, n, _, _ = K.tube([foot - UP * 0.01, foot + UP * 0.028], [w * 0.26, w * 0.24], 8)
            parts.add(v, t, n, paint=K.col("#f1d9a6"))
            continue
        lean = around(a, 0.2) * h
        v = []
        for z, wide, _ in outline:
            wave = 1 + (0.13 * np.sin(q * 4 + k) + 0.07 * np.sin(q * 7 + 2 * k)) * K.smooth(0.6, 1.0, wide)
            v.append(foot + lean * z * z + np.stack([np.cos(q) * wide * w * wave, np.sin(q) * wide * w * wave, z * h + 0.012 * np.sin(q * 4 + k) * wide], 1))
        parts.add(np.concatenate(v), tris, None, paint=np.repeat(outline[:, 2:], sides, 0) * c)
    return parts.mesh("caps", materials)


def barrel(seed=1, left=1.0, materials=()):
    """Round ribbed cacti full of water, crowned with flowers. Eaten: shrunk, dull, without a flower."""
    rng = np.random.default_rng(seed)
    parts = K.Parts()
    green, pale = np.array(K.col("#4f9a4a")), np.array(K.col("#b7dc7c"))
    if left < 1:
        green, pale = np.array(K.col("#8a7a45")), np.array(K.col("#cdbb7d"))
    iv, it = K.ico(4)
    for at, r in (((0, 0, 0), 0.26), ((0.33, -0.1, 0), 0.17), ((-0.25, -0.22, 0), 0.13)):
        r = r * K.mix(0.72, 1.0, left)
        turn = np.arctan2(iv[:, 1], iv[:, 0])
        rib = np.cos(turn * 14) * K.smooth(0.12, 0.5, np.hypot(iv[:, 0], iv[:, 1]))
        high = K.mix(0.62, 0.96, left)
        dent = 1 - 0.16 * np.exp(-((iv[:, 0] ** 2 + iv[:, 1] ** 2) / 0.05)) * (iv[:, 2] > 0)
        p = iv * [1, 1, high] * r * ((1 + K.mix(0.13, 0.075, left) * rib) * dent)[:, None] + np.array(at) + UP * r * high * 0.78
        parts.add(p, it, None, paint=(green + (pale - green) * K.smooth(0.1, 1.0, rib)[:, None]) * (0.7 + 0.3 * K.smooth(-0.9, 0.5, iv[:, 2]))[:, None])
        k = int(210 * r / 0.26)
        a, z = rng.integers(0, 14, k) / 14 * TAU, rng.uniform(-0.45, 0.95, k)
        d = np.stack([np.cos(a) * np.sqrt(1 - z * z), np.sin(a) * np.sqrt(1 - z * z), z], 1)
        v, t, n, _, _ = K.leaves(
            np.array(at) + UP * r * high * 0.78 + d * [1, 1, high] * r * 1.06, d + rng.normal(0, 0.45, (k, 3)), np.roll(d, 1, 1), 0.07, 0.009, sharp=True
        )
        parts.add(v, t, n, paint=K.col("#fbf1cd"))
        if left > 0.5:
            for i in range(9 if r > 0.2 else 5):
                b = TAU * i / (9 if r > 0.2 else 5)
                q = np.array(at) + UP * r * high * 1.72 + around(b, r * 0.4, -r * 0.06)
                blossom(parts, q, unit(around(b, 0.5, 1.0)), 0.058, ("#ff7fae", "#ffb347")[int(at[0] > 0)], 7, seed=i, cup=0.9)
    return parts.mesh("barrel", materials)


def algae(seed=1, left=1.0, materials=(), radius=0.62):
    """Mat floating on the water: small lobed pads, beads of air. Eaten: a few strays."""
    rng = np.random.default_rng(seed)
    parts = K.Parts()
    whole = 210
    count = int(whole * K.mix(0.08, 1.0, left))
    for k in range(count):
        a = k * 2.4 + rng.normal(0, 0.3)
        r = radius * np.sqrt((k + 0.5) / whole) * (1 + 0.16 * np.sin(a * 3 + seed)) if left > 0.5 else radius * np.sqrt(rng.uniform(0, 1))
        at, w = around(a, r, 0.004 + 0.007 * rng.uniform()), rng.uniform(0.045, 0.082)
        m = 6
        q = np.arange(m) / m * TAU + rng.uniform(0, 1)
        d = np.stack([np.cos(q), np.sin(q), np.full(m, 0.06)], 1)
        v, t, n, s, _ = K.leaves(np.repeat(at[None], m, 0), d, np.repeat([UP], m, 0), w, w * 0.95, fold=0.05, curl=0.02, shape=0.62)
        c, e = np.array(K.col(("#1f7a4a", "#2d8f45", "#4fa53c")[k % 3])), np.array(K.col(("#6fce7a", "#a3dc62", "#d0e86e")[k % 3]))
        parts.add(v, t, unit(n * 0.5 + UP * 0.5), paint=c + (e - c) * K.smooth(0.2, 1.0, s)[:, None])
        if k % 6 == 0:
            ball(parts, at + around(a + 1, 0.03, 0.008), rng.uniform(0.01, 0.018), "#d9f7e6", 0.2, 1)
    return parts.mesh("algae", materials)


def star(seed=1, color="#ff7b4a", tip="#ffd0a0", size=0.13, materials=()):
    """Starfish: five plump arms, rows of pale beads."""
    rng = np.random.default_rng(seed)
    parts = K.Parts()
    c = np.array(K.col(color))
    n, m = 60, 7
    a = np.arange(n) / n * TAU
    arm = np.abs(np.cos(a * 2.5)) ** 2.4
    rim = size * (0.3 + 0.7 * arm) * (1 + 0.05 * np.sin(a * 2 + seed))
    rows = []
    for s in np.linspace(0, 1, m):
        r = rim * (1 - s**1.7)
        rows.append(np.stack([np.cos(a) * r, np.sin(a) * r, np.full(n, size * 0.26 * s**0.6) * (0.55 + 0.45 * (1 - arm) + 0.45 * s)], 1))
    v = np.concatenate(rows)
    i, j = np.meshgrid(np.arange(m - 1), np.arange(n), indexing="ij")
    p, q = i * n + j, i * n + (j + 1) % n
    parts.add(
        v,
        np.concatenate([np.stack([p, q, q + n], -1).reshape(-1, 3), np.stack([p, q + n, p + n], -1).reshape(-1, 3)]),
        None,
        paint=c * (0.72 + 0.4 * K.smooth(0, size * 0.26, v[:, 2]))[:, None],
    )
    for k in range(5):
        for i, s in enumerate(np.linspace(0.05, 0.86, 9)):
            b = k * TAU / 5 + rng.normal(0, 0.03)
            ball(parts, around(b, size * s, size * 0.25 * (1 - s**2.2) + 0.002), size * 0.05 * (1.15 - 0.6 * s), tip if i % 2 == 0 else color, 0.3, 1)
    return parts.mesh("star", materials)


def sea_fan(seed=1, color="#a83f8f", tip="#f7a8d0", size=0.75, materials=()):
    """Gorgonian: a flat lace of thin branches across the current."""
    rng = np.random.default_rng(seed)
    parts = K.Parts()
    c, e = np.array(K.col(color)), np.array(K.col(tip))

    def grow(p, a, length, r, level):
        q = p + np.array([np.sin(a) * length, 0.03 * rng.normal() * length, np.cos(a) * length])
        v, t, n, s, _ = K.tube(np.array([p, (p + q) / 2 + np.array([np.cos(a), 0, -np.sin(a)]) * length * rng.normal(0, 0.08), q]), [r, r * 0.86, r * 0.76], 5)
        parts.add(v, t, n, paint=c + (e - c) * K.smooth(0.2, 1.0, (level + s) / 6.5)[:, None])
        if level < 6:
            for way in (1, -1):
                b = a + way * rng.uniform(0.18, 0.36)
                if abs(b) < 1.35 and (level < 3 or rng.uniform() < 0.9):
                    grow(q, b, length * rng.uniform(0.76, 0.96), r * 0.78, level + 1)

    for a in (-0.62, 0.0, 0.58):
        grow(np.array([0, 0, -0.04]), a, size * 0.17, 0.02, 0)
    return parts.mesh("fan", materials)


def bones(seed=1, left=1.0, materials=()):
    """What a carcass leaves: spine, ribs and skull, half sunk in the ground. Eaten: a few pieces, and pale fungi that end the work."""
    rng = np.random.default_rng(seed)
    parts = K.Parts()
    ivory, shadow = np.array(K.col("#efe4c8")), np.array(K.col("#b7a582"))
    whole = left > 0.5

    def bone(path, radii, sides=8, knob=0.0):
        path = K.curve(path, 5)
        r = np.interp(np.linspace(0, 1, len(path)), np.linspace(0, 1, len(radii)), radii)
        r = r * (1 + knob * (np.exp(-np.linspace(0, 1, len(path)) * 9) + np.exp(-np.linspace(1, 0, len(path)) * 9)))
        v, t, n, s, _ = K.tube(path, r, sides)
        parts.add(v, t, n, paint=shadow + (ivory - shadow) * K.smooth(-0.02, 0.1, v[:, 2])[:, None])

    spine = K.curve([[-0.52, 0.03, 0.02], [-0.3, 0.0, 0.16], [0.0, 0.0, 0.21], [0.26, 0.02, 0.16], [0.4, 0.05, 0.08]], 6)
    for i, p in enumerate(spine[:: 1 if whole else 3]):
        d = unit(spine[min(i + 1, len(spine) - 1)] - p + 1e-6)
        iv, it = K.ico(2)
        parts.add(p + iv * [0.021, 0.028, 0.026], it, None, paint=ivory * 0.96)
        v, t, n, _, _ = K.leaves([p + UP * 0.012], [UP * 1.0 - d * 0.35], [np.cross(d, UP)], 0.07, 0.03, fold=0)
        parts.add(v, t, n, paint=ivory)
    for i, x in enumerate(np.linspace(-0.27, 0.2, 7)):
        k = int(np.argmin(np.abs(spine[:, 0] - x)))
        wide = 0.17 * np.sin(np.pi * (0.24 + 0.58 * i / 6)) ** 0.6
        for way in (1, -1):
            if not whole and rng.uniform() < 0.72:
                continue
            p = spine[k]
            bone(
                [p, p + [0.01, way * wide * 0.75, 0.02], p + [0.03, way * wide * 1.08, -0.1], p + [0.06, way * wide * 0.82, -0.21]],
                [0.013, 0.0125, 0.011, 0.007],
                6,
            )
    # Skull: a dome, a long muzzle, dark sockets, short horns.
    at, turn = np.array([0.62, -0.02, 0.075]), -0.5
    c, s = np.cos(turn), np.sin(turn)
    place = lambda q: at + np.asarray(q) @ np.array([[c, s, 0], [-s, c, 0], [0, 0, 1]])
    iv, it = K.ico(4)
    muzzle = K.smooth(-0.1, 1.0, iv[:, 0])
    p = iv * [0.095, 0.072, 0.068]
    p[:, 0] += muzzle * 0.105
    p[:, 1:] *= (1 - 0.5 * muzzle)[:, None]
    p[:, 2] -= muzzle * 0.014
    for way in (1, -1):
        d = np.linalg.norm(p - np.array([0.052, way * 0.055, 0.018]), axis=1)
        p = p - np.array([0, way, 0.1]) * (0.03 * np.exp(-((d / 0.024) ** 2)))[:, None]
    hollow = np.zeros(len(p))
    for way in (1, -1):
        hollow = np.maximum(hollow, np.exp(-((np.linalg.norm(p - np.array([0.052, way * 0.034, 0.014]), axis=1) / 0.021) ** 4)))
        hollow = np.maximum(hollow, np.exp(-((np.linalg.norm(p - np.array([0.187, way * 0.017, 0.006]), axis=1) / 0.014) ** 4)))
    parts.add(place(p), it, None, paint=ivory * (1 - 0.88 * hollow)[:, None])
    for way in (1, -1):
        bone([place([-0.03, way * 0.04, 0.05]), place([-0.09, way * 0.085, 0.1]), place([-0.12, way * 0.1, 0.17])], [0.017, 0.012, 0.003], 7)
    for a, b, r in (
        ((0.1, -0.36, 0.02), (0.37, -0.29, 0.025), 0.017),
        ((-0.42, -0.3, 0.02), (-0.18, -0.41, 0.025), 0.015),
        ((-0.1, 0.36, 0.02), (0.16, 0.39, 0.02), 0.015),
    ):
        if whole or a[0] > 0:
            bone([a, (np.array(a) + b) / 2 + UP * 0.012, b], [r, r * 0.72, r], 8, 0.75)
    if not whole:
        for k in range(15):
            a, r = rng.uniform(0, TAU), rng.uniform(0.08, 0.4)
            f, s = around(a, r) * [1.25, 0.7, 1], rng.uniform(0.6, 1.25)
            v, t, n, _, _ = K.tube([f, f + UP * 0.06 * s], [0.011 * s, 0.008 * s], 6)
            parts.add(v, t, n, paint=K.col("#efe6cf"))
            iv, it = K.ico(2)
            q = iv * [0.034, 0.034, 0.028] * s
            q[:, 2] = np.where(q[:, 2] < 0, q[:, 2] * 0.2, q[:, 2])
            parts.add(f + UP * 0.058 * s + q, it, None, paint=np.where(iv[:, 2:] < -0.05, K.col("#a98f6b"), K.col("#e3d3ad")))
    return parts.mesh("bones", materials)


# ------------------------------------------------------------------ what the player plants, and what grows behind the animals
def thicket(seed=1, materials=(), size=0.62):
    """Thorny cover where the prey hide: a dark leafy heart, arching canes with thorns, red berries."""
    rng = np.random.default_rng(seed)
    parts = K.Parts()
    centres = [np.array([0, 0, size * 0.42])] + [around(k * TAU / 6 + rng.uniform(-0.3, 0.3), size * 0.52, size * rng.uniform(0.22, 0.4)) for k in range(6)]
    F.clump_leaves(
        parts,
        centres,
        [size * 0.5] + [size * rng.uniform(0.34, 0.44) for _ in range(6)],
        0.088,
        0.85,
        seed,
        hang=0.2,
        low=-0.4,
        slot=LEAF,
        aspect=0.56,
        soft=0.5,
    )
    base, axis, normal, high = [], [], [], []
    for k in range(20):
        a, turn = k * 2.4 + rng.normal(0, 0.2), rng.uniform(-0.8, 0.8)
        foot, h = around(a, size * 0.3), size * rng.uniform(0.95, 1.5)
        end = around(a + turn, size * rng.uniform(1.0, 1.4), size * rng.uniform(0.1, 0.55))
        path = K.curve([foot, foot + UP * h * 0.72 + around(a, size * 0.15), (foot + end) / 2 + UP * h * 0.72, end], 7)
        trunk(parts, path[::3], np.linspace(0.017, 0.006, len(path[::3])), sides=5, lobes=0, slot=WOOD)
        tangent = unit(np.gradient(path, axis=0))

        def out(n, first):
            i = rng.integers(first, len(path) - 1, n)
            s, q = K.frame(tangent[i])
            b = rng.uniform(0, TAU, n)
            return i, np.cos(b)[:, None] * s + np.sin(b)[:, None] * q

        i, d = out(20, 5)
        v, t, n, _, _ = K.leaves(path[i], d + tangent[i] * 0.4, tangent[i], 0.06, 0.014, sharp=True)
        parts.add(v, t, n, paint=K.col("#c39a78"))
        i, d = out(26, 7)
        base.append(path[i])
        axis.append(d + tangent[i] * 0.6 + UP * 0.1)
        normal.append(UP * 0.8 + d * 0.5)
        high.append(path[i][:, 2] / size)
        i, d = out(3, 9)
        for q, e in zip(path[i], d):
            ball(parts, q + e * 0.03 - UP * 0.02, 0.021, "#d8322c", 0.5, 2)
    base, axis, normal, high = (np.concatenate(x) for x in (base, axis, normal, high))
    m = len(base)
    v, t, n, _, i = K.leaves(base, axis, normal, 0.082 * rng.uniform(0.8, 1.2, m), 0.045, fold=0.2, curl=0.2)
    parts.add(v, t, n, slot=LEAF, tone=rng.uniform(0, 1, m)[i], shade=1.0, rise=np.clip(high, 0, 1)[i])
    return parts.mesh("thicket", materials)


def herb(seed=1, materials=(), color="#8a5fe0"):
    """Herb that heals: silver cushion and violet spikes, easy to find in a meadow."""
    rng = np.random.default_rng(seed)
    parts = K.Parts()
    m = 90
    d = K.fibonacci(m * 2, seed, 0.5)
    d = d[d[:, 2] > 0.05]
    v, t, n, s, _ = K.leaves(d * 0.03 * [1, 1, 0.5], d * [1, 1, 1.15], UP + d * 0.3, rng.uniform(0.13, 0.21, len(d)), 0.024, fold=0.15, curl=0.25)
    c, e = np.array(K.col("#6f9a78")), np.array(K.col("#dfe9cf"))
    parts.add(v, t, n, paint=c + (e - c) * K.smooth(0.1, 1.0, s)[:, None])
    for k in range(17):
        a, r = k * 2.4, 0.17 * np.sqrt((k + 0.5) / 17)
        foot, top = around(a, r * 0.3), around(a, r * 1.35, rng.uniform(0.32, 0.45))
        stem(parts, foot, top, 0.0045, "#8fb08a")
        up = unit(top - foot)
        s1, s2 = (x[0] for x in K.frame(up[None]))
        q = np.arange(26) / 26
        turn = np.arange(26) * 2.4
        d = np.cos(turn)[:, None] * s1 + np.sin(turn)[:, None] * s2
        v, t, n, s, i = K.leaves(foot + (top - foot) * (0.55 + 0.5 * q)[:, None], d + up * 0.75, d, 0.034 * (1.15 - 0.6 * q), 0.021, fold=-0.15, curl=-0.1)
        c = np.array(K.col(color))
        parts.add(v, t, n, paint=c * (0.75 + 0.5 * s)[:, None] * (0.85 + 0.3 * q[i])[:, None])
    return parts.mesh("herb", materials)


def sapling(kind="broad", seed=1, materials=()):
    """Young shoot where an animal carried a seed. kinds: broad, needles."""
    rng = np.random.default_rng(seed)
    if kind == "needles":
        return F.conifer(seed, 0.55, 0.2, 5, [materials[1], materials[2]], bole=0.018, needle=0.12, start=0.12)
    parts = K.Parts()
    h = 0.42
    path = K.curve([[0, 0, -0.02], [0.012, 0.006, h * 0.5], [0.0, 0.02, h]], 6)
    trunk(parts, path[::3], np.linspace(0.013, 0.005, len(path[::3])), sides=6, lobes=0, slot=WOOD)
    base, axis, size = [], [], []
    m = 17
    for i in range(m):  # few and broad at the foot, close together at the top
        s = 0.2 + 0.8 * (i / (m - 1)) ** 0.8
        p, a = path[int(s * (len(path) - 1))], i * 2.4 + rng.normal(0, 0.15)
        base.append(p)
        axis.append(around(a, 1.0, K.mix(0.15, 1.5, s)))
        size.append(K.mix(0.17, 0.095, s) * rng.uniform(0.9, 1.1))
    size = np.array(size)
    v, t, n, s, i = K.leaves(base, axis, np.repeat([UP], m, 0), size, size * 0.62, fold=0.2, curl=0.42)
    parts.add(v, t, n, slot=LEAF, tone=rng.uniform(0, 1, m)[i], shade=0.7 + 0.3 * s, rise=np.linspace(0.3, 1.0, m)[i])
    return parts.mesh("sapling", materials)


# ------------------------------------------------------------------ wood, stones and the carpet of the ground
def dead_tree(seed=1, height=2.9, materials=()):
    """Silver snag: a broken top, bare forked limbs."""
    rng = np.random.default_rng(seed)
    parts = K.Parts()
    lean = around(rng.uniform(0, TAU), 0.22)
    path = [[0, 0, -0.1], [0, 0, 0.15], lean * 0.3 + UP * height * 0.42, lean * 0.7 + UP * height * 0.72, lean * 1.25 + UP * height]
    trunk(parts, path, [0.27, 0.19, 0.13, 0.085, 0.03], seed=seed, slot=WOOD)
    spine = K.curve(path, 8)

    def limb(p, d, length, r, level):
        q = p + unit(d) * length
        mid = (p + q) / 2 + rng.normal(0, length * 0.09, 3) - UP * length * 0.05
        trunk(parts, [p, mid, q], [r, r * 0.72, r * 0.3], sides=7, lobes=0, seed=seed, slot=WOOD)
        if level < 2:
            for way in (1, -1)[: 2 if level == 0 else 1]:
                side = unit(np.cross(d, UP + rng.normal(0, 0.3, 3)))
                at = p + (q - p) * rng.uniform(0.5, 0.78)
                limb(at, unit(d) + side * way * rng.uniform(0.5, 0.85) + UP * 0.35, length * rng.uniform(0.42, 0.62), r * 0.52, level + 1)

    for k in range(6):
        s = K.mix(0.4, 0.93, k / 5)
        a = k * 2.4 + rng.normal(0, 0.25)
        limb(spine[int(s * (len(spine) - 1))], around(a, 1.0, rng.uniform(0.35, 0.8)), height * K.mix(0.34, 0.16, k / 5), K.mix(0.062, 0.03, k / 5), 0)
    # Shelves of fungus on the shady side.
    for k in range(4):
        z, a = K.mix(0.3, 0.95, k / 3), 2.2 + 0.35 * k
        v, t = F.disc(np.array([0, 0, 0]), UP, 0.085 - 0.012 * k, 0.03, 14, (1.0, 0.8, 0.5))
        parts.add(v * [1, 1, 1] + around(a, 0.15, z), t, None, paint=K.col("#e0a86a"))
    return parts.mesh("dead_tree", materials)


def stump(seed=1, radius=0.24, materials=()):
    """Cut by time: rings, moss, a tuft of caps at its foot."""
    rng = np.random.default_rng(seed)
    parts = K.Parts()
    trunk(parts, [[0, 0, -0.08], [0, 0, 0.1], [0, 0, 0.3]], [radius * 1.7, radius * 1.12, radius], sides=22, lobes=6, flare=0.3, seed=seed, slot=WOOD)
    rings = (1.0, 0.93, 0.9, 0.76, 0.72, 0.56, 0.52, 0.34, 0.3, 0.14)
    v, t = F.disc(np.array([0, 0, 0.304]), UP, radius * 0.985, 0.006, 22, rings)
    c = np.array([K.col(x) for x in ("#6b4a32", "#6b4a32", "#e2bd86", "#e9c792", "#c08f5a", "#e6c48e", "#bd8a54", "#e2bd86", "#b98650", "#dcb47a")])
    parts.add(v, t, None, paint=np.concatenate([np.repeat(c, 22, 0), c[-1:]]))
    for k in range(7):
        a = -1.5 + rng.normal(0, 0.45)
        f, s = around(a, radius * 1.2 + rng.uniform(0, 0.09)), rng.uniform(0.6, 1.15)
        v, t, n, _, _ = K.tube([f, f + UP * 0.09 * s], [0.012 * s, 0.009 * s], 6)
        parts.add(v, t, n, paint=K.col("#f1dfb9"))
        iv, it = K.ico(2)
        q = iv * [0.042, 0.042, 0.036] * s
        q[:, 2] = np.where(q[:, 2] < 0, q[:, 2] * 0.2, q[:, 2])
        parts.add(f + UP * 0.088 * s + q, it, None, paint=np.where(iv[:, 2:] < -0.05, K.col("#e7cf9d"), K.col("#c9692f")))
    return parts.mesh("stump", materials)


def agave(seed=1, materials=(), size=0.5, color="#5b9a86", rim="#d8e6a2"):
    """Rosette of thick pointed leaves, for the dry lands."""
    rng = np.random.default_rng(seed)
    parts = K.Parts()
    n = 34
    s = np.arange(n) / n
    a = np.arange(n) * 2.4
    d = np.stack([np.cos(a), np.sin(a), K.mix(0.32, 2.6, s**1.3)], 1)
    length = size * K.mix(1.0, 0.62, s) * rng.uniform(0.92, 1.08, n)
    base = np.stack([np.cos(a), np.sin(a), np.zeros(n)], 1) * 0.05 * (1 - s)[:, None] + UP * (0.02 + 0.06 * s)[:, None]
    v, t, nn, share, i = K.leaves(base, d, UP - d * 0.3, length, length * 0.25, fold=0.3, curl=-0.1, shape=0.42)
    c, e = np.array(K.col(color)), np.array(K.col(rim))
    side = np.abs(np.tile([0, 1, -1, 1, -1, 0, 0], n))
    paint = c * (0.72 + 0.4 * s[i])[:, None]
    paint = paint + (e - paint) * (side * 0.55)[:, None]
    paint = np.where(share[:, None] > 0.99, np.array(K.col("#7b3f3a")), paint)
    parts.add(v, t, nn, paint=paint)
    return parts.mesh("agave", materials)


def pebbles(seed=1, materials=(), count=9, radius=0.3):
    """Handful of round stones (slot 0: the stone)."""
    rng = np.random.default_rng(seed)
    parts = K.Parts()
    for k in range(count):
        a, s = k * 2.4 + rng.normal(0, 0.3), rng.uniform(0.035, 0.1) * (1.25 if k < 2 else 1)
        p, t = F.rock_shape(seed * 7 + k, s, 11, (1.3, 1.0, 0.62), 2, 0.1)
        turn = rng.uniform(0, TAU)
        p = p @ np.array([[np.cos(turn), np.sin(turn), 0], [-np.sin(turn), np.cos(turn), 0], [0, 0, 1]])
        parts.add(p + around(a, radius * np.sqrt(k / count), s * 0.35), t, None, slot=0, shade=K.smooth(-0.05, 0.03, p[:, 2]))
    return parts.mesh("pebbles", materials)


def clover(seed=1, materials=(), radius=0.2):
    """Trefoils and their round flowers."""
    rng = np.random.default_rng(seed)
    parts = K.Parts()
    for k in range(34):
        a, r = k * 2.4 + rng.normal(0, 0.2), radius * np.sqrt((k + 0.5) / 34)
        foot, top = around(a, r * 0.75), around(a, r, rng.uniform(0.05, 0.1))
        stem(parts, foot, top, 0.0028, "#7fae4a")
        q = rng.uniform(0, TAU) + np.arange(3) * TAU / 3
        d = np.stack([np.cos(q), np.sin(q), np.full(3, 0.22)], 1)
        v, t, n, s, _ = K.leaves(np.repeat(top[None], 3, 0), d, np.repeat([UP], 3, 0), 0.044, 0.042, fold=0.12, curl=0.1, shape=0.68)
        c, e = np.array(K.col("#3f8f3c")) * rng.uniform(0.9, 1.15), np.array(K.col("#a6d565"))
        parts.add(v, t, unit(n * 0.6 + UP * 0.4), paint=c + (e - c) * (K.smooth(0.25, 0.6, s) * K.smooth(1.0, 0.7, s))[:, None])
    for k in range(5):
        top = around(k * 2.4 + 1, radius * rng.uniform(0.2, 0.85), rng.uniform(0.11, 0.16))
        stem(parts, top * [0.8, 0.8, 0], top, 0.0035, "#8ab95a")
        d = K.fibonacci(30, k, 0.3)
        v, t, n, s, _ = K.leaves(top + d * 0.008, d + UP * 0.25, np.cross(d, [0.3, 0.2, 1.0]), 0.028, 0.013, sharp=True)
        c, e = np.array(K.col("#e58fb4")), np.array(K.col("#fff4f7"))
        parts.add(v, t, n, paint=c + (e - c) * s[:, None])
    return parts.mesh("clover", materials)


def tiny_flowers(seed=1, color="#ffffff", heart="#f6c945", materials=(), radius=0.17):
    """Cushion of very small flowers."""
    rng = np.random.default_rng(seed)
    parts = K.Parts()
    d = K.fibonacci(110, seed, 0.5)
    d = d[d[:, 2] > 0.1]
    at = d * [radius * 0.85, radius * 0.85, 0.05]
    v, t, n, s, _ = K.leaves(at, d * [1, 1, 0.8], UP + d * 0.3, 0.05, 0.02, fold=0.15)
    c, e = np.array(K.col("#3f7f38")), np.array(K.col("#9ccb58"))
    parts.add(v, t, n, paint=c + (e - c) * s[:, None])
    for k in range(24):
        a, r = k * 2.4 + rng.normal(0, 0.25), radius * np.sqrt((k + 0.5) / 24)
        top = around(a, r, 0.075 + 0.045 * (1 - r / radius) + rng.uniform(0, 0.03))
        stem(parts, top * [0.85, 0.85, 0.3], top, 0.0025, "#6fa53f")
        blossom(parts, top, unit(UP + around(a, 0.35) + rng.normal(0, 0.15, 3)), rng.uniform(0.024, 0.032), color, 5, heart, seed=k, cup=0.18, inner=color)
    return parts.mesh("tiny_flowers", materials)


def litter(seed=1, materials=(), radius=0.34, colors=("#b5622a", "#d98f36", "#8f4a26", "#e0b04e", "#a5763a")):
    """Fallen leaves, lying as they fell."""
    rng = np.random.default_rng(seed)
    parts = K.Parts()
    m = 52
    a, r = rng.uniform(0, TAU, m), radius * np.sqrt(rng.uniform(0, 1, m))
    q = rng.uniform(0, TAU, m)
    d = np.stack([np.cos(q), np.sin(q), rng.normal(0.05, 0.16, m)], 1)
    base = np.stack([np.cos(a) * r, np.sin(a) * r, rng.uniform(0.006, 0.035, m)], 1)
    size = rng.uniform(0.07, 0.125, m)
    v, t, n, s, i = K.leaves(base, d, UP + rng.normal(0, 0.28, (m, 3)), size, size * 0.62, fold=0.2, curl=rng.uniform(-0.2, 0.45, m))
    c = np.array([K.col(x) for x in colors])[rng.integers(0, len(colors), m)][i]
    parts.add(v, t, n, paint=c * (0.75 + 0.4 * s)[:, None])
    return parts.mesh("litter", materials)


# ------------------------------------------------------------------ ice
def shard(seed, tall, wide, material):
    """Leaning prism of ice with a broken top, and smaller ones at its foot."""
    rng = np.random.default_rng(seed)
    parts = K.Parts()
    for k in range(4):
        h, r = tall * (1.0 if k == 0 else rng.uniform(0.35, 0.62)), wide * (1.0 if k == 0 else rng.uniform(0.45, 0.65))
        a = TAU * k / 3 + rng.uniform(0, 1)
        foot = around(a) * (0 if k == 0 else wide * 1.15)
        lean = np.array([rng.normal(0, 0.1), rng.normal(0, 0.1), 1.0]) + foot * 0.28
        n = 6
        w = np.arange(n) / n * TAU + rng.uniform(0, 1) + rng.normal(0, 0.12, n)
        ring = np.stack([np.cos(w), np.sin(w), np.zeros(n)], 1) * (r * rng.uniform(0.82, 1.1, n))[:, None]
        cut = 0.5 * r * (ring @ unit(rng.normal(0, 1, 3) * [1, 1, 0]))[:, None] / r
        rows = [
            foot + ring * 1.05 - [0, 0, 0.2],
            foot + ring * 0.98 + lean * h * 0.55,
            foot + ring * 0.74 + lean * h * 0.86 + cut * [0, 0, 1.2],
            foot + ring * 0.36 + lean * h + cut * [0, 0, 1.6],
        ]
        # Each face keeps its own vertices, so the edges stay sharp.
        for i in range(3):
            for j in range(n):
                q = np.array([rows[i][j], rows[i][(j + 1) % n], rows[i + 1][(j + 1) % n], rows[i + 1][j]])
                parts.add(q, [[0, 1, 2], [0, 2, 3]])
        top = np.concatenate([rows[3], rows[3].mean(0, keepdims=True) + [0, 0, 0.03]])
        parts.add(top, [[j, (j + 1) % n, n] for j in range(n)])
    return parts.mesh("shard", [material])


def ice_material(name="IceBlock", haze=False):
    """Blue in its depth, white where the snow holds."""
    b = K.Shader(name)
    p = b.local()
    v = b.noise(p, 2.2, detail=4.0)
    c = b.blend(b.smooth(0.3, 0.7, v), "#7fd0ec", "#e9f8ff")
    up = b.xyz(b.normal())[2]
    c = b.blend(b.smooth(0.35, 0.65, up + b.noise(p, 3.0, detail=3.0) * 0.4 - 0.2), c, "#f7fbff")
    return b.finish(b.surface(c, rough=0.12, spec=0.6, coat=0.5, soft=0.5, soft_radius=(0.15, 0.35, 0.5), normal=b.bump(v, 0.25, 0.05)), haze=haze)
