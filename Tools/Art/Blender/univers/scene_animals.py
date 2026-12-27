"""Boards of animals in the chosen look (evo_look.py). BOARD=family (every form in a meadow), genes (one body, one gene pushed at a time: GENE=, or LIST=1),
steps (from the bones of the game to the finished animal: STAGE=0..4), budget (the same animal, lighter and lighter: BUDGET=20000, none as chosen).
Runs inside Blender: mcp_run.py scene_animals.py BOARD=family OUT=... One animal on the shore, or its head: scene_look.py.
"""

import importlib
import math
import os
import sys
import time

sys.path.insert(0, globals().get("HERE") or os.path.dirname(os.path.abspath(__file__)))
import numpy as np

import evo_kit as K
import evo_animals as A
import evo_look as L
import evo_flora as F
import evo_world as W

for module in (K, F, W, A, L):
    importlib.reload(module)
from evo_kit import fbm, smooth, unit

import bpy

G = globals()
BOARD, OUT, SAVE = G.get("BOARD", "family"), G.get("OUT"), G.get("SAVE")
WIDTH, HEIGHT, SAMPLES, STEP = G.get("WIDTH", 1100), G.get("HEIGHT", 560), G.get("SAMPLES", 12), G.get("STEP", 0.015)
ONLY = G.get("ONLY")


def catcher():
    """Ground that only keeps the shadows: the board stands on any page."""
    v = np.array([[-90, -90, 0], [90, -90, 0], [90, 90, 0], [-90, 90, 0]], float)
    b = K.Shader("Catcher")
    o = K.add_object("catcher", K.make_mesh("catcher", v, quads=[[0, 1, 2, 3]], material=b.finish(b.surface("#c9d6c4", rough=1.0), haze=False)))
    o.is_shadow_catcher = True
    return o


def studio(sun=(0.45, -0.62, 0.74), power=3.9):
    d = unit(np.array(sun, float))
    K.sun(d, "#fff1d8", power, 4.0)
    K.sky("#9ad2dd", "#eef6f0", "#a7b58e", 1.0, d)
    K.set_haze("#ffffff", 100, 0.0, 0.0)


# ------------------------------------------------------------------ the family
# Species, place, heading (degrees from facing the camera, positive to its right), size, pose.
FAMILY = [
    ("lumedor", -5.6, 4.4, 38, 0.68, dict(yaw=-0.25, alert=0.2)),
    ("nivelou", -2.1, 4.7, 24, 0.72, dict(yaw=-0.2)),
    ("skarfang", 1.9, 4.6, -48, 0.7, dict(yaw=0.3)),
    ("dromar", 5.7, 4.1, -34, 0.68, dict(yaw=0.2, alert=0.2)),
    ("fenouko", -6.1, 0.9, 46, 0.72, dict(yaw=-0.3)),
    ("soloudor", -2.7, 1.1, 34, 0.74, dict(yaw=-0.3, alert=0.4)),
    ("cabrel", 1.0, 1.4, -30, 0.72, dict(yaw=0.3, alert=0.4)),
    ("kelbodor", 4.7, 0.9, -46, 0.7, dict(yaw=0.3)),
    ("sinuel", -4.6, -2.2, 40, 0.76, dict(yaw=-0.2, alert=0.7)),
    ("velkar", -1.3, -2.0, 26, 0.72, dict(yaw=-0.3, alert=0.3)),
    ("brioumi", 1.7, -1.9, -28, 0.7, dict(yaw=0.4)),
    ("volanel", 4.9, -2.3, -38, 0.7, dict(yaw=0.3, alert=0.3)),
]


def family():
    height = lambda xy: (fbm(xy, 0.14, 3, 8) - 0.5) * 1.1 + 0.4 + 1.5 * smooth(8, 22, xy[..., 1])
    land = W.Land(height, area=(-24, 24, -10, 34), step=0.2, radius=90)
    layers = lambda xy: W.ground_layers(land, xy, beach=0.001, palette=dict(grass="#6db544", grass_light="#aed653"))
    W.ground(land, layers)
    bark = F.bark_material("Bark", "#4a3222", "#8d6a48")
    leaf = {
        k: F.leaf_material("L" + k, *c)
        for k, c in dict(broad=("#1c5a3c", "#4f9f35", "#b7db4c"), conifer=("#123f3b", "#2f7a53", "#86bf62"), blossom=("#a8456f", "#f08db2", "#ffd9e4")).items()
    }
    objects = lambda ms: [bpy.data.objects.new("m", m) for m in ms]
    p = W.spots((-22, 22, 9.5, 30), 3.0, 4)
    r = np.random.default_rng(3).uniform(0, 1, len(p))
    for name, models, m in (
        ("conifer", [F.conifer(i, materials=[leaf["conifer"], bark]) for i in (2, 5)], r < 0.45),
        ("broad", [F.broad_tree(i, materials=[leaf["broad"], bark]) for i in (1, 7)], (r >= 0.45) & (r < 0.86)),
        ("blossom", [F.broad_tree(4, 2.9, 1.15, 6, 0.19, 0.12, materials=[leaf["blossom"], bark])], r >= 0.86),
    ):
        W.place(land, name, K.library(name, objects(models)), p[m], len(models), 5, (1.0, 1.5), lean=0.1)
    blades = F.grass_material()
    tufts = K.library("tuft", objects([F.grass_clump(i + 1, 15, h, 0.085, 0.02, [blades], 0.4) for i, h in enumerate((0.13, 0.16, 0.11, 0.21))]))
    feet = np.array([c[1:3] for c in FAMILY])
    for k, (area, gap, grow) in enumerate((((-13, 13, -7, 7.5), 0.15, 1.0), ((-20, 20, 7.5, 26), 0.32, 1.8))):
        q = W.spots(area, gap, 20 + k)
        g = layers(q)
        ok = np.random.default_rng(30 + k).uniform(0, 1, len(q)) < g["lush"] * 1.15
        W.place(land, "grass%d" % k, tufts, q[ok], 4, 40 + k, (0.75 * grow, 1.2 * grow), wide=(0.95, 1.35), ground=g["color"][ok])
    paint = F.plain_material("Paint", light_through=0.25, vary=0.05)
    kinds = [("daisy", "#ffffff"), ("poppy", "#f0452f"), ("spike", "#7a5be0"), ("bell", "#4f8df0"), ("tulip", "#f7b733"), ("spike", "#e05aa8")]
    blooms = K.library("bloom", objects([F.flower(k, i + 1, c, [paint]) for i, (k, c) in enumerate(kinds)]))
    q = W.spots((-14, 14, -7, 14), 0.24, 60)
    ok = np.random.default_rng(61).uniform(0, 1, len(q)) < 0.55 * smooth(0.52, 0.66, fbm(q, 0.4, 3, 91))
    ok &= np.linalg.norm(q[:, None] - feet[None], axis=2).min(1) > 1.0
    W.place(land, "flowers", blooms, q[ok], 6, 62, (0.8, 1.25), pick=np.clip((smooth(0.25, 0.75, fbm(q[ok], 0.3, 2, 90)) * 6).astype(int), 0, 5))
    facts = {}
    for name, x, y, heading, size, pose in FAMILY:
        if ONLY and name not in ONLY:
            continue
        root, f = L.build(name, A.SPECIES[name], pose, STEP)
        root.location = land.at([[x, y]])[0]
        root.rotation_mode = "QUATERNION"
        root.rotation_quaternion = K.quats(land.normal([[x, y]], 0.6), np.array([math.radians(heading)]))[0]
        root.scale = (size,) * 3
        facts[name] = f["tufts"]
    d = unit(np.array([-0.35, -0.62, 0.72]))
    K.sun(d, "#fff1d8", 4.4, 2.0)
    K.sky("#58b9d6", "#d9f1ea", "#86a860", 0.95, d, "#fff2c8", 0.25)
    K.set_haze("#cdeee9", 17, 0.02)
    K.camera((0.1, -15.6, 7.0), (0.05, 0.9, 1.05), lens=42, fstop=2.8, focus=16.0)
    K.setup(WIDTH, HEIGHT, SAMPLES, view="Khronos PBR Neutral", exposure=0.1)
    return facts


# ------------------------------------------------------------------ one gene at a time
FOUNDER = dict(hue=0.1, fur=0.35, pattern="plain", heat=0.3, vision=0.4, seed=3, tuft=0.5)
ONE_GENE = dict(
    founder={},
    fur=dict(fur=1.0),
    scales=dict(coat="scales", fur=0.0, heat=0.0, tuft=0),
    wet=dict(coat="smooth", fur=0.0, heat=0.0, fins=1, tuft=0),
    ears=dict(heat=1.0),
    eyes=dict(vision=1.0),
    hump=dict(hump=1.0),
    plates=dict(plates=0.8),
    horns=dict(horns=2),
    shell=dict(shell=2, coat="scales", fur=0.0, heat=0.0, tuft=0),
    beak=dict(seeds=1.0),
    snout=dict(insects=1.0),
    fangs=dict(hunter=1),
    glide=dict(membrane=2, climb=0.8, tail=0.7),
    legs=dict(legs=4, body=0.6, leglen=0.35),
    snake=dict(legs=0, body=0.8, tail=0.6, coat="scales", fur=0.0),
    spots=dict(pattern="spots"),
    stripes=dict(pattern="stripes"),
    patches=dict(pattern="patches"),
    pigment=dict(pigment=0.95),
)


def side_view(wide, height=1.05, turn=-32):
    studio()
    K.camera((0.0, -17.0, 4.6), (0.1, 0, height), lens=36 * 17 / wide)
    K.setup(WIDTH, HEIGHT, SAMPLES, view="Khronos PBR Neutral", exposure=0.05, transparent=True)


def middle(root, turn=-32):
    """Turns an animal and brings its middle over the origin."""
    a = root.rotation_euler[2] = math.radians(turn)
    mesh = root.children[0].data
    x = np.empty(len(mesh.vertices) * 3, np.float32)
    mesh.vertices.foreach_get("co", x)
    x = x.reshape(-1, 3)[::20, :2] @ np.array([[math.cos(a), math.sin(a)], [-math.sin(a), math.cos(a)]])
    root.location = (*(-(x.min(0) + x.max(0)) / 2), 0)
    return float(np.ptp(x[:, 0]))


def genes():
    catcher()
    name = G.get("GENE", "founder")
    root, f = L.build(name, A.genome(**dict(FOUNDER, **ONE_GENE[name])), dict(yaw=0.35, alert=0.25), STEP)
    wide = middle(root)
    side_view(max(5.2, wide * 1.12), 1.15)
    return {name: f}


# ------------------------------------------------------------------ from the bones to the animal
def bones(S, bone, joint):
    """What the game computes: joints, bones and the rings of the body."""
    parts, dots = K.Parts(), K.Parts()
    iv, it = K.ico(2)
    P, R = S["points"], S["radii"]
    parts.add(*K.tube(P, np.full(len(P), 0.045), 8)[:3])
    for i in range(0, len(P), 2):
        dots.add(P[i] + iv * 0.075, it, iv)
    ring = np.linspace(0, K.TAU, 33)
    for i in range(1, len(P) - 1, 3):
        s, u = K.frame(unit(P[i + 1] - P[i - 1])[None])
        parts.add(*K.tube(P[i] + (np.cos(ring)[:, None] * s + np.sin(ring)[:, None] * u) * R[i], np.full(33, 0.015), 6, caps=False)[:3])
    for limb in S["limbs"]:
        parts.add(*K.tube(limb["path"], [0.05] * 4, 8)[:3])
        for q in limb["path"]:
            dots.add(q + iv * 0.085, it, iv)
    for a in range(3):
        w = np.zeros((33, 3))
        w[:, a], w[:, (a + 1) % 3] = np.cos(ring), np.sin(ring)
        parts.add(*K.tube(S["skull"] + (w * [0.62, 0.45, 0.45] * S["s"]) @ S["axes"], np.full(33, 0.015), 6, caps=False)[:3])
    return [K.add_object("bones", parts.mesh("bones", [bone])), K.add_object("joints", dots.mesh("joints", [joint]))]


def steps():
    """0 bones, 1 one skin, 2 colours of the lineage, 3 its pattern, 4 coat and organs."""
    catcher()
    stage, name = G.get("STAGE", 4), G.get("NAME", "soloudor")
    g, pose = dict(A.SPECIES[name], pattern=G.get("PATTERN", A.SPECIES[name]["pattern"])), dict(yaw=0.4, alert=0.4)
    plain = lambda n, c, rough: (lambda b: b.finish(b.surface(c, rough=rough, spec=0.3), haze=False))(K.Shader(n))
    root = bpy.data.objects.new(name, None)
    bpy.context.scene.collection.objects.link(root)
    if stage == 4:
        root, _ = L.build(name, g, pose, STEP)
    else:
        S = L.bones(g if stage == 3 else dict(g, pattern="plain"), pose)
        if stage == 0:
            objects = bones(S, plain("Bone", "#f3efe4", 0.55), plain("Joint", "#19a5a0", 0.4))
        else:
            v, t = L.skin(S, STEP)
            n = K.vertex_normals(v, t)
            coat = L.Coat(S)
            coat.add(v, t, n, L.natural(S, L.where(S, v, n)))
            objects = [K.add_object("skin", coat.mesh("skin", plain("Clay", "#d9d2c4", 0.8) if stage == 1 else L.coat_material("fur")))]
            objects += L.place_eyes(name, S)
        for o in objects:
            o.parent = root
    middle(root)
    side_view(5.2, 1.15)
    return stage


# ------------------------------------------------------------------ the same animal, as light as the game may need it
def budget():
    catcher()
    root, f = L.build("a", A.SPECIES[G.get("NAME", "soloudor")], dict(yaw=0.35, alert=0.3), STEP, budget=G.get("BUDGET"))
    middle(root)
    side_view(5.2, 1.15)
    return f


if G.get("LIST"):
    print("GENES", " ".join(ONE_GENE))
started = time.time()
K.wipe()
facts = dict(family=family, genes=genes, steps=steps, budget=budget)[BOARD]()
if SAVE:
    K.save(SAVE)
if OUT:
    K.render(OUT)
result = dict(facts=facts, total=round(time.time() - started, 1))
