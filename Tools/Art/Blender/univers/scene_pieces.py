"""Animals put together from a library of pieces with standard collars (evo_pieces.py).
CHECK=100 puts that many animals together at random (SEED), in any posture, and looks for openings; then it measures how close the skin stands to
each body, watches a pair of legs grow, and spoils a few pieces, which must be refused.
OUT=image.png draws the animals of section 4 of Docs/Art/UNIVERS.md in their skin, or with a colour per piece (BY=piece); PICK=[0, 2] some of them.
BOARD=growth: the same animal while its middle pair of legs grows.
"""

import importlib
import os
import sys
import time

sys.path.insert(0, globals().get("HERE") or os.path.dirname(os.path.abspath(__file__)))
import numpy as np

import evo_kit as K
import evo_animals as A
import evo_skin as X
import evo_pieces as P

for module in (K, A, X, P):
    importlib.reload(module)

G = globals()
OUT, CHECK, PICK = G.get("OUT"), G.get("CHECK", 0), G.get("PICK", range(6))
genome = lambda **g: A.genome(**dict(dict(vision=0.4, heat=0.0, hunter=0), **g))

HANDS = {0: dict(curl=0.2, axes=X.palm((0.95, 0, 0.3), (-0.3, 0, 0.95)))}
ANIMALS = [
    dict(
        name="Coureur : deux paires, sabots",
        genes=genome(leglen=0.72, neck=0.45, tail=0.3, body=0.2, size=0.5, hue=0.07),
        wears=dict(head="grazer", tail="whip", limbs="slender", ends="hoof", horn="lyre", horns=0.75, ears=0.8),
    ),
    dict(
        name="Grimpeur : deux mains, deux pieds",
        genes=genome(leglen=0.5, neck=0.25, tail=0.75, body=0.2, size=0.4, vision=0.7, hue=0.95),
        wears=dict(head="round", tail="whip", ends=("hand", "paw"), hold=HANDS, move=X.raised((0.34, 0.1, -0.22), (0.46, 0.05, 0.22)), ears=0.45),
    ),
    dict(
        name="Cuirassé : trois paires, massue",
        genes=genome(legs=3, leglen=0.4, neck=0.15, tail=0.6, body=0.5, size=0.6, hue=0.3),
        wears=dict(head="seed", trunk="knobs", tail="club", limbs="stout", ends="talon"),
    ),
    dict(
        name="Nageur : palmes, nageoires",
        genes=genome(leglen=0.25, neck=0.08, tail=0.85, body=0.7, size=0.45, hue=0.5),
        wears=dict(head="hunter", tail="paddle", ends="fin", fins=1),
    ),
    dict(
        name="Rampant : quatre paires",
        genes=genome(legs=4, leglen=0.3, neck=0.1, tail=0.5, body=0.8, size=0.35, hue=0.13),
        wears=dict(head="digger", trunk="folds", tail="stout", limbs="plain", ends="paw", ears=0.3),
    ),
    dict(
        name="Sans pattes",
        genes=genome(legs=0, neck=0.3, tail=0.8, body=0.7, size=0.45, hue=0.7),
        wears=dict(head="hunter", trunk="ridge", tail="whip", horn="spike", horns=0.3),
    ),
]
GROWTH = (0.04, 0.2, 0.5, 1)
if G.get("BOARD") == "growth":
    body = genome(legs=3, leglen=0.55, neck=0.4, tail=0.4, body=0.45, size=0.5, hue=0.07)
    ANIMALS = [dict(name=f"{g:.0%}", genes=body, wears=dict(head="grazer", ends="hoof", ears=0.5, move=X.bud(g, 1) if g < 1 else None)) for g in GROWTH]
    PICK = range(len(GROWTH))
started = time.time()
pieces, refused = P.library()
models = {k: p for k, p in pieces.items() if not k[0].endswith("organs")}
print(f"LIBRARY {len(models)} pieces of flesh in {time.time() - started:.0f} s, {len(refused)} refused: {refused or 'none'}")
for family in P.FAMILIES:
    own = {label: p for (f, label), p in models.items() if f == family}
    if own:
        print(
            f"  {family:6s} {len(own)} models, {max(len(p['bones']) for p in own.values()):3d} bones at most: "
            + ", ".join(f"{k} {len(p['t'])}" for k, p in own.items())
        )


def draw(rng, legs):
    """An animal at random: genes, pieces of each family, posture."""
    pick = lambda x: list(x)[rng.integers(len(x))]
    u = lambda a, b: float(rng.uniform(a, b))
    genes = genome(legs=legs, body=u(0, 1), neck=u(0, 1), tail=u(0.05, 1), leglen=u(0, 1), size=u(0.1, 0.9), hump=u(0, 0.8))
    pose = dict(step=u(0, 1), graze=u(0, 1) * rng.integers(2), alert=u(0, 1) * rng.integers(2), yaw=u(-0.6, 0.6), curl=u(-0.4, 0.4), twist=u(-0.6, 0.6))
    wears = dict(head=pick(P.HEADS), trunk=pick(P.TRUNKS), tail=pick(P.TAILS), horn=pick(P.HORNS))
    return P.animal(pieces, genes, limbs=[pick(P.LIMBS) for _ in range(4)], ends=[pick(P.ENDS) for _ in range(4)], pose=pose, **wears)


if CHECK:
    many = 1
    for family in ("trunk", "tail", "head"):
        many *= len(P.FAMILIES[family])
    print(f"ANIMALS possible with four limbs, without horns nor proportions: {many * (len(P.LIMBS) * len(P.ENDS)) ** 2}")
    rng, found = np.random.default_rng(G.get("SEED", 1)), {k: [] for k in range(5)}
    for i in range(CHECK):
        found[i % 5].append(P.joints(draw(rng, i % 5)[1]))
    for legs, r in found.items():
        if r:
            worst = {k: max(x[k] for x in r) for k in ("open", "gap", "angle")}
            across, elsewhere = (np.mean([x[k] for x in r]) for k in ("across", "elsewhere"))
            print(
                f"JOINTS {legs} pairs, {len(r)} animals: {worst['open']} open edges, widest gap {worst['gap']:.1e} girths, normals {worst['angle']:.1e} degrees"
                f" apart; the surface folds by {across:.1f} degrees across the collars, {elsewhere:.1f} elsewhere"
            )

    # Plain pieces against the skin made for each body alone, as scene_skin.py does for the skin in one piece. A pit is not an opening: it shows here,
    # as skin that is inside out.
    def cover(label, animals, only=lambda part: True):
        gaps, turned = [], np.zeros(2)
        for S, worn in animals:
            far, r = X.field(S, missing=False), S["radius"]
            for part in worn:
                if part["rim"] and only(part):
                    gaps.append(far(part["v"][::7]) / r)
                    v, t = part["v"], part["t"][::7]
                    c, n = v[t].mean(1), np.cross(v[t[:, 1]] - v[t[:, 0]], v[t[:, 2]] - v[t[:, 0]])
                    size, seen = np.linalg.norm(n, axis=1), far(c) > -0.04 * r
                    e = n / np.maximum(size, 1e-12)[:, None] * 0.02 * r
                    turned += size[seen].sum(), size[seen & (far(c + e) < far(c - e))].sum()
        g = np.abs(np.concatenate(gaps))
        print(
            f"COVER {label}: {g.mean():.1%} of the radius of the body from the skin made for it alone, 95 % under {np.percentile(g, 95):.1%},"
            f" inside out {turned[1] / turned[0]:.2%}"
        )

    def plain(legs):
        u = rng.uniform
        genes = genome(legs=legs, body=u(0, 1), neck=u(0, 1), tail=u(0.05, 1), leglen=u(0, 1), size=u(0.1, 0.9))
        return P.animal(pieces, genes, pose=dict(step=u(0, 1)))

    for legs in range(5):
        cover(f"{legs} pairs", [plain(legs) for _ in range(max(CHECK // 20, 3))])
    for g in (0.6, 0.35, 0.15, 0.04):
        S, worn = P.animal(pieces, genome(legs=3, leglen=0.55, neck=0.4, body=0.45), move=X.bud(g, 1))
        cover(
            f"legs grown to {g:.0%}, alone",
            [(S, worn)],
            lambda part: any(key[0] in ("flank", "ankle") and key[1] in (1, 2) for key in part["rim"].values()) and part["family"] != "trunk",
        )
    # Spoilt pieces: they must not get through.
    given = P.collars()

    def spoilt(label, family, change):
        p = P.make(family, "plain" if family != "end" else "paw")
        edge = P.rim(p["t"])
        change(p, edge)
        print(f"SPOILT {label}: {P.lock(p, family, given) or 'NOT SEEN'}")

    def nudge(p, edge):
        p["v"][edge[3]] += 0.002

    def cut(p, edge):
        p["t"] = p["t"][1:] if not np.isin(p["t"][0], edge).any() else p["t"][~np.isin(p["t"], edge).any(1)]

    def short(p, edge):
        p["t"] = p["t"][p["v"][p["t"]][:, :, 0].mean(1) < P.RUMP - 0.1]

    spoilt("one vertex of a collar moved by 0.002 girth", "limb", nudge)
    spoilt("a hole in the skin", "end", cut)
    spoilt("a tail that stops before its collar", "tail", short)

if OUT:
    import bpy
    from bpy_extras.object_utils import world_to_camera_view
    from mathutils import Vector

    K.wipe()
    FAMILY = dict(trunk="#d9b36c", cap="#a3563f", tail="#7d6bb0", head="#5f9e6e", limb="#4f86b8", end="#d9783f")

    def clay(name, colour, rough=0.6):
        m = K.Shader(name)
        return m.finish(m.surface(m.attr("paint") if colour is None else K.col(colour), rough=rough), haze=False)

    def coat(part, genes):
        """Colour of the skin from the place on the dummy and on the body, never from the piece: it goes through the collars."""
        coat_, dark, belly, _ = A.pigments(genes["hue"], 0.5)
        x, y, z = part["rest"].T
        far = np.hypot(y, z)
        under = K.smooth(-0.25, -0.75, z / np.maximum(far, 1e-6)) * K.smooth(0.95, 0.6, far)
        f1, _, name = A.cells(part["v"] + (K.fbm(part["v"], 3.0, 2, 9)[:, None] - 0.5) * 0.12, 4.2, 3)
        spots = K.smooth(0.36, 0.28, f1 + 0.16 * (name - 0.5)) * (1 - under)
        c = coat_ + (dark - coat_) * (0.3 * K.smooth(0.2, 0.9, part["n"][:, 2]) * (1 - spots) + 0.8 * spots)[:, None]
        return np.clip(c + (belly - c) * under[:, None], 0, 1)

    corners = np.array([[-90, -90, 0], [90, -90, 0], [90, 90, 0], [-90, 90, 0]], float)
    K.add_object("ground", K.make_mesh("ground", corners, quads=[[0, 1, 2, 3]], material=clay("ground", "#c3ccbd", 0.95)))
    flesh, others = clay("flesh", None), [clay("horn", "#cdbb93", 0.35), clay("veil", "#e6d5c3", 0.5), clay("eye", "#0f0c0a", 0.08)]
    heading, x, middles = X.turn((0, 0, 1), -G.get("TURN", 0.6)), 0.0, []
    for i in PICK:
        a = ANIMALS[i]
        S, worn = P.animal(pieces, a["genes"], **a["wears"])
        print("JOINTS", a["name"], P.joints(worn))
        v, start = np.concatenate([p["v"] for p in worn]) @ heading.T, np.cumsum([0] + [len(p["v"]) for p in worn])
        plain = [np.tile(K.col(FAMILY.get(p["family"], "#cccccc"))[:3], (len(p["v"]), 1)) for p in worn]
        paint = np.concatenate(plain if G.get("BY") == "piece" else [coat(p, a["genes"]) for p in worn])
        low, high = v[:, 0].min(), v[:, 0].max()
        t = np.concatenate([p["t"] + k for p, k in zip(worn, start)])
        # The pieces lie side by side in one object, not welded.
        m = K.make_mesh(
            a["name"],
            v + [x - low, -0.5 * (v[:, 1].min() + v[:, 1].max()), 0],
            t,
            normals=np.concatenate([p["n"] for p in worn]) @ heading.T,
            attrs=dict(paint=paint),
        )
        for material in (flesh, *others):
            m.materials.append(material)
        m.polygons.foreach_set("material_index", np.concatenate([np.full(len(p["t"]), p["material"]) for p in worn]).astype(np.int32))
        K.add_object(a["name"], m)
        middles.append((a["name"], x + (high - low) * 0.5))
        x += high - low + G.get("GAP", 0.5)
    x -= G.get("GAP", 0.5)
    K.sky("#9cc4ea", "#e6eef2", "#8a9a7a", 0.9)
    K.sun((-0.5, -0.75, 0.8), "#fff2dc", 3.6, 2.0)
    wide, tall = G.get("WIDTH", 1500), G.get("HEIGHT", 480)
    K.camera(G.get("CAMERA", (x * 0.5, -26, 9.5)), G.get("TARGET", (x * 0.5, 0, G.get("LEVEL", 0.62))), G.get("LENS", 36 * 27.5 / (x + 1.6)))
    scene = K.setup(wide, tall, G.get("SAMPLES", 12), look="AgX - Medium High Contrast", exposure=0.2)
    bpy.context.view_layer.update()
    for name, at in middles:
        print("LABEL", name, round(world_to_camera_view(scene, scene.camera, Vector((at, -0.9, 0)))[0], 4), sep="|")
    K.render(OUT)
result = OUT
