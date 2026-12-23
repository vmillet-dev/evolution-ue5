"""One skin with every component in it (evo_skin.py), worn by very different animals: only its bones change.
CHECK=1 prints how far each stands from the skin made for that body alone, standing, walking, with its legs elsewhere, and the skins of
the other numbers of leg pairs. OUT=image.png draws the six animals of section 4 of Docs/Art/UNIVERS.md (PICK=[0, 2] some of them).
"""

import importlib
import math
import os
import sys

sys.path.insert(0, globals().get("HERE") or os.path.dirname(os.path.abspath(__file__)))
import numpy as np

import evo_kit as K
import evo_animals as A
import evo_skin as X

for module in (K, A, X):
    importlib.reload(module)

G = globals()
OUT, STEP, PICK, CHECK = G.get("OUT"), G.get("STEP", 0.045), G.get("PICK", range(6)), G.get("CHECK", 0)


def raised(elbow, wrist):
    """The front limbs off the ground: elbow from the shoulder, wrist from the elbow, in lengths of the leg."""

    def move(S):
        for L in S["legs"]:
            if L["pair"] == 0:
                leg = np.linalg.norm(L["hip"] - L["knee"]) + np.linalg.norm(L["knee"] - L["foot"])
                L["knee"] = L["hip"] + np.array(elbow) * [1, L["side"], 1] * leg
                L["foot"] = L["knee"] + np.array(wrist) * [1, L["side"], 1] * leg

    return move


genome = lambda **g: A.genome(**dict(dict(vision=0.4, heat=0.0, hunter=0), **g))
ANIMALS = [
    (
        "Coureur : sabots, cornes",
        genome(leglen=0.72, neck=0.45, tail=0.3, body=0.2, size=0.5),
        dict(front=dict(hoof=1), rear=dict(hoof=1), horns=0.75, ears=0.8),
        None,
        "#c79a63",
    ),
    (
        "Fouisseur : griffes, carapace",
        genome(leglen=0.2, neck=0.1, tail=0.35, body=0.45, size=0.4, insects=0.6),
        dict(
            front=dict(digits=3, length=1.0, thick=0.34, spread=0.4, claw=1.0),
            rear=dict(digits=3, length=0.7, thick=0.32, spread=0.4, claw=0.4),
            ears=0.25,
            shell=1,
        ),
        None,
        "#98946a",
    ),
    (
        "Grimpeur : mains à pouce",
        genome(leglen=0.5, neck=0.25, tail=0.75, body=0.2, size=0.4, vision=0.7),
        dict(
            front=dict(digits=5, length=1.9, thick=0.24, spread=0.3, curl=0.2, thumb=1, claw=0.12, axes=X.palm((0.95, 0, 0.3), (-0.3, 0, 0.95))),
            rear=dict(digits=4, length=1.0, thick=0.3, spread=0.34, claw=0.2),
            ears=0.45,
        ),
        raised((0.34, 0.1, -0.22), (0.46, 0.05, 0.22)),
        "#bd7358",
    ),
    (
        "Planeur : ailes",
        genome(leglen=0.62, neck=0.3, tail=0.45, body=0.15, size=0.35),
        dict(
            front=dict(digits=3, length=2.2, thick=0.22, spread=0.3, axes=X.palm((-0.3, 0.62, 0.72), (0.2, -1, 0.8))),
            rear=dict(digits=3, length=0.9, thick=0.26, claw=0.35),
            vane=1,
            ears=0.5,
        ),
        raised((-0.05, 0.42, 0.5), (-0.12, 0.55, 0.72)),
        "#7f96b4",
    ),
    (
        "Nageur : palmes, nageoires",
        genome(leglen=0.25, neck=0.08, tail=0.85, body=0.7, size=0.45),
        dict(
            front=dict(digits=5, length=2.4, thick=0.2, spread=0.32, web=0.9),
            rear=dict(digits=5, length=2.0, thick=0.2, spread=0.32, web=0.9),
            fins=1,
        ),
        None,
        "#5fa394",
    ),
    (
        "Cuirassé : plaques, dos bossu",
        genome(leglen=0.5, neck=0.3, tail=0.5, body=0.3, size=0.75, hump=0.8, browsing=0.6),
        dict(front=dict(digits=3, length=0.55, thick=0.42, claw=0.25), rear=dict(digits=3, length=0.55, thick=0.42, claw=0.25), plates=1, ears=0.35),
        None,
        "#8f7f96",
    ),
]
skin = X.make(X.rest(2), STEP)
print(f"SKIN 2 pairs: {len(skin['bones']['names'])} bones, {len(skin['t'])} triangles, {skin['most']} bones on a vertex before keeping {X.INFLUENCES}")


def report(label, bodies, worn=skin, step=2):
    """Mean, 95 % and worst gaps over some bodies, how far the folded digits come out, and the share of the visible flesh that is inside out."""
    names, gaps, out, area = worn["bones"]["names"], [], [0.0], np.zeros(2)
    for S in bodies:
        g, every = X.gap(worn, S, step)
        gaps.append(g)
        for n, E in enumerate(S["ends"]):
            gone = [names.index(f"digit_{n}_{k}_{j}") for k in range(X.DIGITS) for j in (0, 1) if not E["digits"][k][4]]
            own = (worn["weights"][every] * np.isin(worn["which"][every], gone)).sum(1) > 0.5
            out.append(float(g[own].max()) if own.any() else 0.0)
        u, t = X.wear(worn, S), worn["t"][worn["material"] == X.FLESH]
        t = t[(t < worn["flesh"]).all(1)][::step]
        c, n = u[t].mean(1), np.cross(u[t[:, 1]] - u[t[:, 0]], u[t[:, 2]] - u[t[:, 0]])
        size = np.linalg.norm(n, axis=1)
        far, e = X.field(S, missing=False), n / np.maximum(size, 1e-12)[:, None] * 0.02 * S["radius"]
        seen = far(c) > -0.04 * S["radius"]
        area += size[seen].sum(), size[seen & (far(c + e) < far(c - e))].sum()
    g = np.concatenate(gaps)
    most = np.percentile(np.abs(g), 95)
    print(
        f"GAP {label:44s} mean {np.abs(g).mean():6.1%}  95 % under {most:6.1%}  out {g.max():6.1%}  in {-g.min():6.1%}"
        f"  folded digits out {max(out):.1%}  inside out {area[1] / area[0]:.2%}"
    )


if CHECK:
    for label, genes, parts, move, _ in ANIMALS:
        report(label, [X.body(genes, parts, move=move)])
    for label, genes, parts, move, _ in ANIMALS:
        if move is None:
            report("marche, 8 instants : " + label.split(" :")[0], [X.body(genes, parts, dict(step=k / 8)) for k in range(8)], step=5)

    label, genes, parts, _, _ = ANIMALS[3]
    flap = lambda a: raised((-0.05, 0.6 * math.cos(a), 0.6 * math.sin(a)), (-0.1, 0.7 * math.cos(a * 1.2), 0.7 * math.sin(a * 1.2)))
    report("ailes battues, 5 instants", [X.body(genes, parts, move=flap(a)) for a in np.radians([-50, -25, 0, 25, 50])])

    def elsewhere(front, rear):
        def move(S):
            for L in S["legs"]:
                for key in ("hip", "knee", "foot"):
                    L[key] = L[key] + np.array([(front if L["pair"] == 0 else rear) * S["trunk"], 0, 0])

        return move

    _, genes, parts, _, _ = ANIMALS[0]
    for front, rear in ((-0.2, 0), (0, 0.25), (-0.15, 0.2)):
        report(f"pattes déplacées de {front:+.2f} et {rear:+.2f}", [X.body(genes, parts, move=elsewhere(front, rear))])

    def bud(growth):
        def move(S):
            for L in S["legs"]:
                if L["pair"] == 0:
                    L["growth"] = growth
                    for key in ("knee", "foot"):
                        L[key] = L["hip"] + (L[key] - L["hip"]) * growth
                    for key in ("thigh", "shin", "ankle"):
                        L[key] *= growth

        return move

    for growth in (0.5, 0.2, 0.05):
        report(f"pattes avant à {growth * 100:.0f} % de leur taille", [X.body(genes, dict(parts, front={}), move=bud(growth))])
    for pairs in (0, 1, 3, 4):
        other = X.make(X.rest(pairs), STEP)
        feet = dict(front=dict(digits=3, length=0.8, thick=0.3), rear=dict(digits=3, length=0.8, thick=0.3))
        shapes = (dict(body=0.2, tail=0.4), dict(body=0.6, tail=0.8, neck=0.5, leglen=0.3), dict(body=0.4, tail=0.6, leglen=0.7))
        bodies = [X.body(genome(legs=pairs, **g), feet) for g in shapes]
        report(f"{pairs} paires, 3 corps ({len(other['bones']['names'])} os)", bodies, other)
if OUT:
    from bpy_extras.object_utils import world_to_camera_view
    from mathutils import Vector
    import bpy

    K.wipe()

    def clay(name, colour, rough=0.6):
        m = K.Shader(name)
        return m.finish(m.surface(K.col(colour), rough=rough), haze=False)

    corners = np.array([[-90, -90, 0], [90, -90, 0], [90, 90, 0], [-90, 90, 0]], float)
    K.add_object("ground", K.make_mesh("ground", corners, quads=[[0, 1, 2, 3]], material=clay("ground", "#c3ccbd", 0.95)))
    horn, eye = clay("horn", "#cdbb93", 0.35), clay("eye", "#0f0c0a", 0.08)
    heading = X.turn((0, 0, 1), -G.get("TURN", 0.6))
    x, middles = 0.0, []
    for i in PICK:
        label, genes, parts, move, colour = ANIMALS[i]
        u = X.wear(skin, X.body(genes, parts, move=move))
        u = u @ heading.T
        low, high = u[:, 0].min(), u[:, 0].max()
        m = K.make_mesh(label, u + [x - low, -0.5 * (u[:, 1].min() + u[:, 1].max()), 0], skin["t"], normals=K.vertex_normals(u, skin["t"]))
        pale = "#%02x%02x%02x" % tuple(min(255, int(int(colour[k : k + 2], 16) * 1.12 + 26)) for k in (1, 3, 5))
        for a in (clay(f"flesh {i}", colour), horn, clay(f"veil {i}", pale, 0.5), eye):
            m.materials.append(a)
        m.polygons.foreach_set("material_index", skin["material"].astype(np.int32))
        K.add_object(label, m)
        middles.append((label, x + (high - low) * 0.5))
        x += high - low + G.get("GAP", 0.5)
    x -= G.get("GAP", 0.5)
    K.sky("#9cc4ea", "#e6eef2", "#8a9a7a", 0.9)
    K.sun((-0.5, -0.75, 0.8), "#fff2dc", 3.6, 2.0)
    wide, tall = G.get("WIDTH", 1500), G.get("HEIGHT", 480)
    eye_at = G.get("CAMERA", (x * 0.5, -26, 9.5))
    K.camera(eye_at, G.get("TARGET", (x * 0.5, 0, G.get("LEVEL", 0.62))), G.get("LENS", 36 * 27.5 / (x + 1.6)))
    scene = K.setup(wide, tall, G.get("SAMPLES", 12), look="AgX - Medium High Contrast", exposure=0.2)
    bpy.context.view_layer.update()
    for label, at in middles:
        print("LABEL", label, round(world_to_camera_view(scene, scene.camera, Vector((at, -0.9, 0)))[0], 4), sep="|")
    K.render(OUT)
result = OUT
