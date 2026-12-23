"""Boards of animals. BOARD=family (every form in a meadow), genes (one body, one gene pushed at a time), steps (from the bones of
the game to the finished animal; STAGE=0..4 for one step alone), heads (portraits). Runs inside Blender: mcp_run.py scene_animals.py BOARD=family OUT=...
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
import evo_flora as F
import evo_world as W

for module in (K, F, W, A):
    importlib.reload(module)
from evo_kit import fbm, smooth, unit

import bpy
from mathutils import Vector

G = globals()
BOARD, OUT, SAVE = G.get("BOARD", "family"), G.get("OUT"), G.get("SAVE")
WIDTH, HEIGHT, SAMPLES, STEP = G.get("WIDTH", 1100), G.get("HEIGHT", 560), G.get("SAMPLES", 12), G.get("STEP", 0.05)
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
    ("lumedor", -5.5, 4.3, 38, 0.72, dict(yaw=-0.25, alert=0.2)),
    ("nivelou", -1.9, 4.6, 24, 0.74, dict(yaw=-0.2)),
    ("skarfang", 2.3, 4.5, -48, 0.74, dict(yaw=0.3)),
    ("dromar", 5.9, 3.9, -34, 0.7, dict(yaw=0.2, alert=0.2)),
    ("fenouko", -5.9, 0.7, 46, 0.7, dict(yaw=-0.3)),
    ("soloudor", -2.5, 1.0, 34, 0.7, dict(yaw=-0.3, alert=0.4)),
    ("cabrel", 1.1, 1.2, -30, 0.7, dict(yaw=0.3, alert=0.4)),
    ("kelbodor", 4.6, 0.7, -46, 0.68, dict(yaw=0.3)),
    ("sinuel", -4.3, -2.3, 40, 0.72, dict(yaw=-0.2, alert=0.6)),
    ("volanel", -0.9, -2.1, 26, 0.74, dict(yaw=-0.3, alert=0.4)),
    ("brioumi", 2.0, -2.2, -28, 0.66, dict(yaw=0.4)),
    ("pimulis", 4.9, -2.4, -36, 0.6, dict(yaw=0.3, alert=0.3)),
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
        root, f = A.build(name, A.SPECIES[name], pose, STEP)
        root.location = land.at([[x, y]])[0]
        root.rotation_mode = "QUATERNION"
        root.rotation_quaternion = K.quats(land.normal([[x, y]], 0.6), np.array([math.radians(heading)]))[0]
        root.scale = (size,) * 3
        facts[name] = [f["skin"], f["coat"], f["organs"]]
    d = unit(np.array([-0.35, -0.62, 0.72]))
    K.sun(d, "#fff1d8", 4.4, 2.0)
    K.sky("#58b9d6", "#d9f1ea", "#86a860", 0.95, d, "#fff2c8", 0.25)
    K.set_haze("#cdeee9", 17, 0.02)
    K.camera((0.1, -15.6, 7.0), (0.05, 0.9, 1.05), lens=42, fstop=2.8, focus=16.0)
    K.setup(WIDTH, HEIGHT, SAMPLES, view="Khronos PBR Neutral", exposure=0.1)
    return facts


# ------------------------------------------------------------------ one gene at a time
FOUNDER = dict(hue=0.1, fur=0.3, pattern="plain", heat=0.3, vision=0.4, seed=3, socks=0)
ONE_GENE = [
    ("founder", {}),
    ("fur", dict(fur=1.0, mane=0.4)),
    ("scales", dict(coat="scales", fur=0.0, heat=0.0)),
    ("wet", dict(coat="smooth", fur=0.0, heat=0.0, fins=1)),
    ("ears", dict(heat=1.0)),
    ("eyes", dict(vision=1.0)),
    ("hump", dict(hump=1.0)),
    ("plates", dict(plates=0.9)),
    ("horns", dict(horns=2)),
    ("shell", dict(shell=2, coat="scales", fur=0.0, heat=0.0)),
    ("beak", dict(seeds=1.0)),
    ("snout", dict(insects=1.0)),
    ("spots", dict(pattern="spots")),
    ("stripes", dict(pattern="stripes", bands=1)),
    ("patches", dict(pattern="patches")),
    ("pigment", dict(pigment=0.98, pattern="speckles")),
]


def genes():
    catcher()
    name = G.get("GENE", "founder")
    root, f = A.build(name, A.genome(**dict(FOUNDER, **dict(ONE_GENE)[name])), dict(yaw=0.35, alert=0.25), STEP)
    root.rotation_euler[2] = math.radians(-32)
    studio()
    K.camera((0.0, -17.0, 5.6), (0.28, 0, 1.12), lens=92)
    K.setup(WIDTH, HEIGHT, SAMPLES, view="Khronos PBR Neutral", exposure=0.05, transparent=True)
    return {name: f}


# ------------------------------------------------------------------ from the bones to the animal
def bones(g, pose, bone, joint):
    """What the game computes today: joints, bones and the rings of the body."""
    S = A.skeleton(g, pose)
    parts, dots = K.Parts(), K.Parts()
    iv, it = K.ico(2)
    P, R = S["points"], S["radii"]
    v, t, n, _, _ = K.tube(P, np.full(len(P), 0.06), 8)
    parts.add(v, t, n)
    for i in range(0, len(P), 2):
        dots.add(P[i] + iv * 0.095, it, iv)
    for i in range(1, len(P) - 1, 3):
        s, u = K.frame(unit(P[i + 1] - P[i - 1])[None])
        a = np.linspace(0, K.TAU, 33)
        v, t, n, _, _ = K.tube(P[i] + (np.cos(a)[:, None] * s + np.sin(a)[:, None] * u) * R[i], np.full(33, 0.02), 6, caps=False)
        parts.add(v, t, n)
    for L in S["legs"]:
        v, t, n, _, _ = K.tube(np.array([L["hip"], L["knee"], L["foot"]]), [0.065] * 3, 8)
        parts.add(v, t, n)
        for q in (L["hip"], L["knee"], L["foot"]):
            dots.add(q + iv * 0.12, it, iv)
    for a in range(3):
        c = np.linspace(0, K.TAU, 41)
        w = np.zeros((41, 3))
        w[:, a], w[:, (a + 1) % 3] = np.cos(c), np.sin(c)
        v, t, n, _, _ = K.tube(S["skull"] + (w * S["head"]) @ S["axes"], np.full(41, 0.02), 6, caps=False)
        parts.add(v, t, n)
    root = bpy.data.objects.new("bones", None)
    bpy.context.scene.collection.objects.link(root)
    for o in (K.add_object("bones_", parts.mesh("bones", [bone])), K.add_object("joints_", dots.mesh("joints", [joint]))):
        o.parent = root
    return root


def steps():
    catcher()
    g = dict(A.SPECIES[G.get("NAME", "soloudor")])
    pose = dict(yaw=0.4, alert=0.4)
    facts = {}
    b = K.Shader("Bone")
    bone = b.finish(b.surface("#f3efe4", rough=0.55, spec=0.3), haze=False)
    b = K.Shader("Joint")
    joint = b.finish(b.surface("#19a5a0", rough=0.4, spec=0.4), haze=False)
    b = K.Shader("Clay")
    clay = b.finish(b.surface("#d9d2c4", rough=0.8, spec=0.2), haze=False)
    gap, only = 4.6, G.get("STAGE")

    def at(root, k):
        root.location = (k * gap - 2 * gap if only is None else 0.0, 0, 0)
        root.rotation_euler[2] = math.radians(-34)

    # 1. The bones. 2. One skin. 3. Colours of the lineage. 4. Its pattern. 5. The coat and the organs.
    if only in (None, 0):
        at(bones(g, pose, bone, joint), 0)
    bare = dict(g, coat="painted", horns=0, tuft=0, antennae=0)
    for k, genes_ in enumerate((dict(bare, pattern="plain", mask=0, socks=0), dict(bare, pattern="plain"), bare, g), 1):
        if only not in (None, k):
            continue
        root, f = A.build("step%d" % k, genes_, pose, STEP)
        if k == 1:
            for o in root.children:
                o.data.materials.clear()
                o.data.materials.append(clay)
        at(root, k)
        facts["step%d" % k] = f
    studio()
    if only is None:
        K.camera((0.0, -34.0, 8.2), (0.1, 0, 1.22), lens=52)
    else:
        K.camera((0.0, -17.0, 5.6), (0.2, 0, 1.2), lens=86)
    K.setup(WIDTH, HEIGHT, SAMPLES, view="Khronos PBR Neutral", exposure=0.05, transparent=True)
    return facts


# ------------------------------------------------------------------ portraits
def heads():
    name = G.get("NAME", "soloudor")
    g = A.SPECIES[name]
    S = A.skeleton(g, dict(alert=0.2))
    root, f = A.build(name, g, dict(alert=0.2), G.get("STEP", 0.03))
    k = 1.0 / S["head"][2]
    a = math.radians(-52)
    c = S["skull"]
    root.scale = (k,) * 3
    root.rotation_euler[2] = a
    spot = Vector((c[0] * math.cos(a) - c[1] * math.sin(a), c[0] * math.sin(a) + c[1] * math.cos(a), c[2])) * k
    root.location = -spot
    studio((-0.35, -0.75, 0.62), 3.7)
    K.camera((0.0, -15.0, 1.5), (0.12, 0, -0.35), lens=88)
    K.setup(WIDTH, HEIGHT, SAMPLES, view="Khronos PBR Neutral", exposure=0.08, transparent=True)
    return {name: f}


# ------------------------------------------------------------------ the same animal, as light as the game needs it
def budget():
    """Left of each pair the full model, right the light one; close, then at the size the player usually sees."""
    catcher()
    g, facts, x = A.SPECIES[G.get("NAME", "soloudor")], {}, 0.0
    for k, s in enumerate((1.0, 0.3)):
        for light in (None, G.get("BUDGET", 10000)):
            root, f = A.build("a%d%s" % (k, light), g, dict(yaw=0.35, alert=0.3), STEP, budget=light)
            f["total"] = f["skin"] + f["coat"] + f["organs"] + f["eyes"]
            facts["light" if light else "full"] = f
            x += 2.3 * s
            root.location, root.scale, root.rotation_euler[2] = (x, 0, 0), (s,) * 3, math.radians(-32)
            x += 2.3 * s
    studio()
    K.camera((x / 2, -34.0, 9.0), (x / 2, 0, 1.15), lens=88)
    K.setup(WIDTH, HEIGHT, SAMPLES, view="Khronos PBR Neutral", exposure=0.05, transparent=True)
    return facts


started = time.time()
K.wipe()
facts = dict(family=family, genes=genes, steps=steps, heads=heads, budget=budget)[BOARD]()
if SAVE:
    K.save(SAVE)
if OUT:
    K.render(OUT)
result = dict(facts=facts, total=round(time.time() - started, 1))
