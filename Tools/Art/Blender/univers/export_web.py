"""Animals and a tree as plain arrays for a page that turns them with a finger (three.js). MODEL=soloudor OUT=file.json [BUDGET=10000]

Positions are 16-bit in a box, normals and colours 8-bit, everything in base64: about one megabyte per animal, a quarter with a budget of triangles.
"""

import base64
import importlib
import json
import os
import sys

sys.path.insert(0, globals().get("HERE") or os.path.dirname(os.path.abspath(__file__)))
import numpy as np

import evo_kit as K
import evo_animals as A
import evo_flora as F

for module in (K, A, F):
    importlib.reload(module)
from evo_kit import smooth, unit

G = globals()
MODEL, OUT, STEP = G.get("MODEL", "soloudor"), G["OUT"], G.get("STEP", 0.06)
BUDGET = G.get("BUDGET")
POSES = dict(
    soloudor=dict(yaw=0.35, alert=0.4),
    skarfang=dict(yaw=0.3),
    naloubi=dict(yaw=0.35, twist=0.6),
    kelbodor=dict(yaw=0.35),
    volanel=dict(yaw=0.35, alert=0.4),
    nivelou=dict(yaw=0.3),
)


def text(a):
    return base64.b64encode(a.tobytes()).decode()


def to_srgb(c):
    c = np.clip(c, 0, 1)
    return np.where(c <= 0.0031308, c * 12.92, 1.055 * c ** (1 / 2.4) - 0.055)


def eye_color(p, iris, pupil):
    """The eye material of the images, on the vertices."""
    x, y, z = p.T
    d = np.hypot(y, z)
    hole = np.hypot(y * 2.6, z * 0.92) if pupil == "slit" else np.hypot(y * 0.85, z * 2.1) if pupil == "bar" else d * 1.12
    c = (iris * 1.35 + 0.05) + (iris * 0.55 - iris * 1.35 - 0.05) * smooth(0.3, 0.8, d)[:, None]
    c = c * (0.75 + 0.55 * K.fbm(np.stack([np.arctan2(z, y) * 5, d * 2, d * 0], 1), 1.0, 3)[:, None])
    c = c + (np.array(K.col("#07070a")) - c) * smooth(0.49, 0.44, hole)[:, None]
    c = c + (np.array(K.col("#1a1210")) - c) * smooth(0.7, 0.78, d)[:, None]
    c = c + (np.array(K.col("#e9ddcb")) - c) * smooth(0.84, 0.92, d)[:, None]
    c = c + (np.array(K.col("#c9b5a3")) - c) * smooth(0.1, 0.0, x)[:, None]
    return c + smooth(0.17, 0.13, np.linalg.norm(p - [0.8, 0.3, 0.44], axis=1))[:, None]


def animal(name):
    g = A.SPECIES[name]
    S = A.skeleton(g, POSES.get(name))
    v, t, n, cover = A.dress(S, STEP, BUDGET)
    kind = g.get("coat", "fur")
    color = A.paint(S, A.locate(S, v, n))
    out = [(v, t, n, color * (0.78 if kind in ("fur", "scales") else 1.0), "wet" if kind == "smooth" else "skin")]
    if cover:
        out.append((cover["v"], cover["t"], cover["n"], cover["c"], "scales" if kind == "scales" else "fur"))
    grown = A.organs(S, A.pigments(g.get("hue", 0.1), g.get("pigment", 0.5)))
    if grown.count:
        gv, gt, gn, ga = grown.arrays()
        out.append((gv, gt, gn, ga["paint"], "horn"))
    hunter = g.get("hunter", 0) > 0.5
    pupil = "slit" if hunter else "bar" if S["pairs"] >= 2 and kind in ("fur", "short") else "round"
    iv, it = K.ico(3 if BUDGET else 4)
    for c, r, look, up, sgn in A.eyes(S):
        axes = np.array([look, np.cross(up, look), up])
        out.append((c + iv * r @ axes, it, iv @ axes, eye_color(iv, A.pigments(g["hue"], 0.5)[3], pupil), "eye"))
    return out


def tree():
    parts = []
    real = K.make_mesh
    K.make_mesh = lambda name, v, t, **k: (
        parts.append((v, t, k["normals"], k["attrs"])) or type("M", (), dict(materials=[], polygons=type("P", (), dict(foreach_set=lambda *a: None))()))()
    )
    F.broad_tree(1, materials=[])
    K.make_mesh = real
    v, t, n, a = parts[0]
    stops = np.array([K.col(c) for c in ("#1c5a3c", "#4f9f35", "#b7db4c")])
    s = np.clip(a["shade"] * 0.62 + a["rise"] * 0.3 + (a["tone"] - 0.5) * 0.34, 0, 1)
    leaf = np.stack([np.interp(s, [0, 0.5, 0.95], stops[:, k]) for k in range(3)], 1) * (0.9 + (a["tone"] - 0.5) * 0.22)[:, None]
    wood = np.array(K.col("#6d4e36")) * (0.7 + 0.5 * K.fbm(v * [9, 9, 1.4], 1.0, 3)[:, None])
    bark = (a["around"] > 0) | (a["along"] > 0)
    return [(v, t, n, np.where(bark[:, None], wood, leaf), "fur")]


pieces = tree() if MODEL == "tree" else animal(MODEL)
low = np.min([p[0].min(0) for p in pieces], 0)
high = np.max([p[0].max(0) for p in pieces], 0)
size = float((high - low).max())
data = dict(
    name=MODEL,
    low=[round(float(x), 5) for x in low],
    size=round(size, 5),
    high=[round(float(x), 5) for x in high],
    triangles=int(sum(len(p[1]) for p in pieces)),
    parts=[],
)
for v, t, n, c, kind in pieces:
    q = np.clip((v - low) / size * 65535, 0, 65535).astype(np.uint16)
    wide = len(v) > 65535
    data["parts"].append(
        dict(
            kind=kind,
            wide=wide,
            p=text(q),
            n=text(np.clip(unit(n) * 127, -127, 127).astype(np.int8)),
            c=text((to_srgb(c) * 255).astype(np.uint8)),
            i=text(np.asarray(t).astype(np.uint32 if wide else np.uint16)),
        )
    )
with open(OUT, "w") as f:
    json.dump(data, f, separators=(",", ":"))
result = dict(model=MODEL, triangles=data["triangles"], kb=round(os.path.getsize(OUT) / 1024))
