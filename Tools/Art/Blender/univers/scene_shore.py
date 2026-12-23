"""The reference scene of the proposals: a bay with trees, a meadow and a herd, seen like the game's camera does.

Runs inside Blender (mcp_run.py scene_shore.py OUT=... [STYLE=living|painted|wild] [LIGHT=day|gold|night|mist|winter] ...).
The same land, the same places and the same camera serve every art direction and every light, so images compare.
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

G = globals()
OUT, STYLE, LIGHT = G.get("OUT"), G.get("STYLE", "living"), G.get("LIGHT", "day")
WIDTH, HEIGHT, SAMPLES = G.get("WIDTH", 800), G.get("HEIGHT", 450), G.get("SAMPLES", 16)
DENSITY = G.get("DENSITY", 1.0)  # share of the grass (quick looks)
SAVE = G.get("SAVE")


# ------------------------------------------------------------------ the land
def lake(xy):
    """Signed distance to the shore: positive on land."""
    out = None
    for cx, cy, rx, ry in ((8.2, -1.0, 7.0, 5.6), (13.0, 7.5, 9.0, 6.0), (3.4, -8.2, 6.2, 4.4)):
        d = (np.hypot((xy[..., 0] - cx) / rx, (xy[..., 1] - cy) / ry) - 1) * min(rx, ry)
        out = d if out is None else K.smin(out, d, 2.2)
    return out + (K.fbm(xy, 0.32, 3, 4) - 0.5) * 1.7


def height(xy):
    xy = np.asarray(xy, float)
    s = lake(xy)
    sea = -2.1 * (1 - np.exp(np.minimum(s, 0) * 0.42))
    hills = K.smooth(0.5, 6.0, s) * ((K.fbm(xy, 0.16, 3, 8) - 0.35) * 2.0 + 0.25) + K.smooth(9.0, 24.0, xy[..., 1]) * K.smooth(6.0, -8.0, xy[..., 0]) * 2.2
    land = (
        0.11 * np.maximum(s, 0) ** 0.9 * K.smooth(3.5, 0.5, s)
        + 0.33 * K.smooth(0.6, 3.2, s)
        + np.maximum(hills, -0.1)
        + (K.fbm(xy, 1.1, 2, 12) - 0.5) * 0.12 * K.smooth(0.4, 1.5, s)
    )
    return np.where(s < 0, sea, land)


land = W.Land(height)
TREES = [
    ("broad", -7.9, -3.6, 1.2),
    ("broad", -11.4, 0.8, 1.35),
    ("broad", -5.7, 6.6, 1.12),
    ("blossom", -1.9, 5.4, 1.02),
    ("blossom", -9.6, 5.8, 0.92),
    ("willow", 3.3, 8.2, 1.05),
    ("conifer", -8.4, 10.6, 1.25),
    ("conifer", -11.6, 9.0, 1.1),
    ("conifer", -5.2, 12.4, 1.4),
    ("conifer", -2.4, 13.6, 1.15),
    ("birch", 0.6, 10.9, 1.12),
    ("birch", 2.0, 12.6, 1.0),
    ("broad", -14.5, 5.0, 1.25),
    ("conifer", -14.0, 12.5, 1.35),
    ("broad", -9.0, 15.5, 1.3),
    ("birch", -4.0, 9.6, 1.0),
    ("broad", 4.8, 14.5, 1.15),
    ("conifer", 1.6, 16.5, 1.3),
]
PATH = [(-6.4, -11.5), (-5.0, -7.0), (-3.3, -3.6), (-0.4, -0.6), (-1.2, 2.6), (-3.8, 4.4), (-6.6, 9.0), (-7.4, 14.0)]
SEEN = (-15, 13, -11, 24)

LIVING = dict(
    leaf=1.0,
    density=1.0,
    sharp=False,
    grass=1.0,
    flowers=1.0,
    small=1.0,
    palette={},
    broad=("#1c5a3c", "#4f9f35", "#b7db4c", "#e3d048"),
    conifer=("#123f3b", "#2f7a53", "#86bf62"),
    birch=("#3d7a35", "#8cbf3d", "#dbe667"),
    blossom=("#a8456f", "#f08db2", "#ffd9e4", "#fff0ea"),
    willow=("#2d6b45", "#79b04a", "#cfe17a"),
    tip="#c6dd5a",
)
STYLES = {
    "living": LIVING,
    # Same volumes as today, but painted: no leaves, a texture of dabs, fewer and wider blades.
    "painted": dict(
        LIVING, density=0.0, painted=True, grass=0.55, flowers=0.45, small=0.5, coat="painted", palette=dict(grass="#69b23c", grass_light="#a9d24e")
    ),
    "wild": dict(
        LIVING,
        leaf=0.52,
        density=0.82,
        grass=1.5,
        palette=dict(grass_dark="#33552f", grass="#5b7f3a", grass_light="#8b9d52", meadow="#a89f5c", soil="#5d4a36", path="#9c8464", sand="#cfbd95"),
        broad=("#1d3b24", "#43692e", "#8a9a4a", "#a8924a"),
        conifer=("#13291f", "#2c4d35", "#5f7a4b"),
        birch=("#3b5a2d", "#758f3f", "#b5b660"),
        blossom=("#8a5a68", "#cf9aa8", "#ecd5d6", "#f5ece6"),
        willow=("#33522f", "#6d8544", "#aeb56c"),
        tip="#a8a860",
        coat="fine",
    ),
}
SEASON = {"winter": dict(snow=0.92, ice=0.62, flowers=0.0)}.get(LIGHT, {})
NIGHT = LIGHT == "night"


def tree_models(style):
    bark = F.bark_material("Bark", "#4a3222", "#8d6a48")
    pine = F.bark_material("BarkPine", "#4b2f24", "#8a5b41", moss_amount=0.3)
    pale = F.bark_material("BarkBirch", "#cfcabb", "#f4f0e4", moss_amount=0.25, marks="#2c2a28", streak=4)
    painted, snow = style.get("painted", False), SEASON.get("snow", 0.0)
    leaf = {
        k: F.leaf_material("Leaf_" + k, *style[k][:3], warm=style[k][3] if len(style[k]) > 3 else None, painted=painted, snow=snow)
        for k in ("broad", "conifer", "birch", "blossom", "willow")
    }
    s, d = style["leaf"], style["density"]
    out = {
        "broad": [F.broad_tree(i, materials=[leaf["broad"], bark], leaf=0.23 * s, density=d) for i in (1, 7, 12)],
        "conifer": [
            F.conifer_painted(i, materials=[leaf["conifer"], pine])
            if painted
            else F.conifer(i, materials=[leaf["conifer"], pine], needle=0.27 * (0.55 + 0.45 * s), whorls=int(12 / (0.55 + 0.45 * s)))
            for i in (2, 5)
        ],
        "birch": [F.birch(i, materials=[leaf["birch"], pale], leaf=0.16 * s, stems=k, density=0.72 * d) for i, k in ((3, 2), (9, 3))],
        "blossom": [
            F.broad_tree(i, height=2.9, spread=1.15, clumps=6, leaf=0.19 * s, bole=0.12, materials=[leaf["blossom"], bark], density=d) for i in (4, 14)
        ],
        "willow": [F.willow(5, materials=[leaf["willow"], bark], density=0.9 * d)],
    }
    return {k: (K.library("tree_" + k, [K.bpy.data.objects.new(k, m) for m in v]), v) for k, v in out.items()}


def objects(meshes, name="m"):
    return [K.bpy.data.objects.new(name, m) for m in meshes]


def build(style):
    counts = {}
    rng = np.random.default_rng(5)
    tree_xy = np.array([t[1:3] for t in TREES])
    tree_r = np.array([1.35 * t[3] for t in TREES])
    far = W.spots((-26, 20, 15, 33), 2.5, 3)
    far = far[(height(far) > 0.3) & (np.abs(far[:, 0]) < 30)]
    far = far[W.apart(far, 1.0, [((t[1], t[2]), 1.0) for t in TREES])]
    everywhere = np.concatenate([tree_xy, far])
    snow = SEASON.get("snow", 0.0)
    options = dict(trees=(everywhere, np.concatenate([tree_r, np.full(len(far), 1.3)])), path=PATH, palette=style["palette"], snow=snow)
    layers = lambda xy: W.ground_layers(land, xy, **options)
    W.ground(land, layers)
    W.water(land, W.water_material(ice=SEASON.get("ice", 0.0)), step=0.09)

    # Trees.
    models = tree_models(style)
    for kind, (source, meshes) in models.items():
        mine = [i for i, t in enumerate(TREES) if t[0] == kind]
        xy = tree_xy[mine]
        size = np.array([TREES[i][3] for i in mine])
        extra = {"conifer": 0.5, "broad": 0.32, "birch": 0.18}.get(kind)
        if extra:
            r = np.random.default_rng(77).uniform(0, 1, len(far))
            low, high = {"conifer": (0, 0.5), "broad": (0.5, 0.82), "birch": (0.82, 1.0)}[kind]
            pick = (r >= low) & (r < high)
            xy = np.concatenate([xy, far[pick]])
            size = np.concatenate([size, rng.uniform(0.85, 1.35, pick.sum())])
        W.place(land, "trees_" + kind, source, xy, len(meshes), seed=len(kind), size=size, lean=0.1, sink=0.04)
        counts[kind] = [K.triangle_count(m) for m in meshes]

    # Bushes, ferns, stones, wood.
    paint = F.plain_material("Paint", light_through=0.25, vary=0.05, glow=0.34 if NIGHT else 0.0)
    solid = F.plain_material("Solid", light_through=0.0, rough=0.5, glow=1.6 if NIGHT else 0.0)
    stem_paint = F.plain_material("StemPaint", light_through=0.25, vary=0.05)
    leaf_bush = F.leaf_material("LeafBush", *style["broad"][:3], painted=style.get("painted", False), snow=snow)
    thick = 0.95 * style["density"]
    blooms_on = 0 if snow else 1
    bushes = [
        F.bush(1, 0.62, [leaf_bush, None, paint], leaf=0.13 * style["leaf"], density=thick),
        F.bush(2, 0.5, [leaf_bush, None, paint], leaf=0.12 * style["leaf"], flowers=26 * blooms_on, density=thick),
        F.bush(3, 0.72, [leaf_bush, None, paint], leaf=0.14 * style["leaf"], flowers=34 * blooms_on, flower_colors=("#fff3d6", "#ffe08a"), density=thick),
    ]
    source = K.library("bush", objects(bushes))
    p = W.spots(SEEN, 1.25, 11)
    g = layers(p)
    p = p[(g["lush"] > 0.35) & (g["trail"] < 0.05) & (g["h"] > 0.3)]
    p = W.keep(p, 0.05 + 0.5 * K.smooth(0.05, 0.6, layers(p)["shade"]), 2)
    p = p[W.apart(p, 0.42, [((t[1], t[2]), 0.35) for t in TREES])]
    W.place(land, "bushes", source, p, 3, 3, (0.75, 1.3), sink=0.03)
    counts["bush"] = [K.triangle_count(m) for m in bushes]

    rocks = [
        F.rock(i, 0.42, [F.rock_material(snow=snow)] if i == 1 else [K.bpy.data.materials["EVO_Rock"]], stretch=st, group=gr)
        for i, st, gr in ((1, (1.25, 1.0, 0.85), 3), (2, (1.0, 0.9, 1.2), 2), (3, (1.5, 1.0, 0.6), 1), (4, (1.1, 1.0, 0.8), 4))
    ]
    source = K.library("rock", objects(rocks))
    spots = np.array(
        [
            (1.55, 1.9),
            (2.35, 2.5),
            (0.9, 3.0),
            (-6.5, 1.5),
            (3.6, -2.6),
            (4.6, -1.6),
            (-3.1, -6.6),
            (6.3, 4.6),
            (-9.9, -6.4),
            (-0.9, 8.3),
            (5.3, 5.6),
            (-12.6, -4.0),
        ]
    )
    W.place(
        land,
        "rocks",
        source,
        spots,
        4,
        9,
        np.array([1.35, 0.95, 0.7, 1.0, 1.1, 0.75, 0.85, 1.3, 1.1, 0.9, 0.8, 1.2]),
        lean=0.5,
        pick=np.array([0, 1, 2, 3, 0, 2, 3, 1, 0, 3, 2, 1]),
    )
    pebbles = K.library(
        "pebble",
        objects(
            [
                F.rock(
                    20 + i,
                    0.075,
                    [K.bpy.data.materials.get("EVO_Pebble") or F.rock_material("EVO_Pebble", "#8a8378", "#d9d2c2", "#c9a98a", moss_amount=0.0, strata=0.2)],
                    stretch=(1.3, 1.0, 0.6),
                    group=1,
                    detail=2,
                )
                for i in range(4)
            ]
        ),
    )
    p = W.spots(SEEN, 0.3, 21)
    g = layers(p)
    p = W.keep(p, 0.42 * g["sand"] * (g["h"] > -0.35) * K.smooth(0.42, 0.6, g["n2"]) + 0.22 * g["trail"], 5)
    W.place(land, "pebbles", pebbles, p, 4, 6, (0.4, 1.7), wide=(0.8, 1.3))
    counts["rock"] = [K.triangle_count(m) for m in rocks]

    fern_leaf = F.leaf_material("LeafFern", "#235f35", "#5aa23a", "#b4d858", snow=snow)
    ferns = K.library("fern", objects([F.fern(i, materials=[fern_leaf]) for i in (1, 2)]))
    p = W.spots(SEEN, 0.75, 31)
    g = layers(p)
    p = W.keep(p, 0.62 * K.smooth(0.25, 0.7, g["shade"]) * (g["h"] > 0.3) * (g["trail"] < 0.1) * style["small"], 7)
    W.place(land, "ferns", ferns, p, 2, 8, (0.65, 1.15))
    logs = K.library(
        "log",
        objects([F.dead_log(1, materials=[F.bark_material("BarkLog", "#4a3627", "#8f7050", moss_amount=0.15 if snow else 0.9, foot=0.0, along=0), solid])]),
    )
    W.place(land, "logs", logs, [(-4.6, 2.2), (-10.6, 3.2), (-7.0, 11.8)], 1, 3, (0.9, 1.2), turn=[0.6, 2.2, 1.2], lean=1.0)
    caps = K.library("cap", objects([F.mushroom(1, "#d8432f", [solid]), F.mushroom(2, "#e39a3b", [solid], spots=False)]))
    p = W.spots(SEEN, 0.6, 41)
    g = layers(p)
    p = W.keep(p, 0.12 * K.smooth(0.3, 0.8, g["shade"]) * (g["h"] > 0.3) * style["small"], 9)
    W.place(land, "caps", caps, p, 2, 4, (0.9, 1.8))

    # Shore: reeds and lilies.
    reeds = K.library("reed", objects([F.reeds(i, [stem_paint]) for i in (1, 2, 3)]))
    p = W.spots(SEEN, 0.36, 51)
    h = height(p)
    p = W.keep(p, 0.85 * (h > -0.28) * (h < 0.02) * K.smooth(0.52, 0.66, K.fbm(p, 0.42, 2, 61)), 3)
    W.place(land, "reeds", reeds, p, 3, 5, (0.75, 1.2), water=True)
    if snow:
        style = dict(style, small=0.0)
    lilies = K.library("lily", objects([F.lily(i, [paint], c) for i, c in ((1, "#ffd3e6"), (2, "#ffffff"), (3, "#ffe9b0"))]))
    p = W.spots(SEEN, 0.62, 71)
    h = height(p)
    p = W.keep(p, 0.75 * (snow == 0) * (h > -1.0) * (h < -0.16) * K.smooth(0.55, 0.68, K.fbm(p, 0.33, 2, 81)), 4)
    W.place(land, "lilies", lilies, p, 3, 6, (0.8, 1.4), water=True)

    # Meadow: grass in three rings, then flowers by drifts.
    blades = F.grass_material(tip=style["tip"], snow=snow * 0.6)
    fine = style["grass"]
    tufts = K.library(
        "tuft",
        objects(
            [
                F.grass_clump(i, int(15 * min(fine, 1.4)), h, 0.085, 0.019 / fine**0.5, [blades], lean)
                for i, h, lean in ((1, 0.17, 0.35), (2, 0.21, 0.5), (3, 0.14, 0.3), (4, 0.29, 0.45))
            ]
        ),
    )
    eye = np.array([-2.6, -16.0])
    for ring, (near, far_, gap, grow) in enumerate(((0, 15.5, 0.135, 1.0), (15.5, 23, 0.19, 1.45), (23, 40, 0.3, 2.1))):
        p = W.spots((-19, 14, -11.5, 26), gap / DENSITY**0.5, 100 + ring)
        d = np.hypot(*(p - eye).T)
        p = p[(d >= near) & (d < far_)]
        g = layers(p)
        chance = np.clip(g["lush"] * 1.25, 0, 1) * (1 - 0.55 * g["shade"]) * (g["h"] > 0.07) * (0.42 if style.get("painted") else 1.0)
        if snow:
            chance = chance + 0.1 * (g["snow"] > 0.4) * (g["h"] > 0.2)
        ok = np.random.default_rng(200 + ring).uniform(0, 1, len(p)) < chance
        p, color, tall = p[ok], g["color"][ok], g["n2"][ok]
        pick = np.where(tall > 0.6, 3, np.random.default_rng(300 + ring).integers(0, 3, len(p)))
        W.place(land, "grass_%d" % ring, tufts, p, 4, 400 + ring, (0.75 * grow, 1.25 * grow), wide=(0.95, 1.35), pick=pick, ground=color)
        counts["grass_%d" % ring] = len(p)
    kinds = [
        ("daisy", "#ffffff"),
        ("poppy", "#f0452f"),
        ("spike", "#7a5be0"),
        ("bell", "#4f8df0"),
        ("tulip", "#f7b733"),
        ("umbel", "#ffffff"),
        ("poppy", "#ff8f3f"),
        ("spike", "#e05aa8"),
    ]
    blooms = K.library("bloom", objects([F.flower(k, i + 1, c, [paint]) for i, (k, c) in enumerate(kinds)]))
    p = W.spots((-16, 12, -11.5, 20), 0.21, 500)
    g = layers(p)
    drift = K.fbm(p, 0.28, 2, 90)
    chance = (
        0.62 * style["flowers"] * SEASON.get("flowers", 1.0) * g["lush"] * K.smooth(0.5, 0.64, K.fbm(p, 0.45, 3, 91)) * (1 - 0.8 * g["shade"]) * (g["h"] > 0.16)
    )
    ok = np.random.default_rng(501).uniform(0, 1, len(p)) < chance
    family = np.clip((K.smooth(0.25, 0.75, drift) * 8).astype(int), 0, 7)
    mixed = np.random.default_rng(502).uniform(0, 1, len(p)) < 0.22
    family = np.where(mixed, np.random.default_rng(503).integers(0, 8, len(p)), family)
    W.place(land, "flowers", blooms, p[ok], 8, 504, (0.85, 1.35), pick=family[ok])
    counts["flowers"] = int(ok.sum())
    if NIGHT:
        # Fireflies over the grass and glowing caps under the trees.
        b = K.Shader("Firefly")
        spark = b.finish(b.light("#e8ff8a", 26.0), haze=False)
        iv, it = K.ico(1)
        fly = K.library("fly", objects([K.make_mesh("fly", iv * 0.016, it, material=spark)]))
        q = W.spots((-13, 7, -9, 14), 0.95, 700)
        q = W.keep(q, 0.34 * (height(q) > -0.1), 8)
        r = np.random.default_rng(9)
        K.scatter(
            "fireflies",
            fly,
            land.at(q, 0) + np.array([0, 0, 1]) * r.uniform(0.25, 1.5, (len(q), 1)),
            np.tile([1, 0, 0, 0], (len(q), 1)),
            r.uniform(0.7, 1.5, len(q)),
        )
        q = W.spots(SEEN, 0.42, 43)
        g = layers(q)
        q = W.keep(q, 0.24 * K.smooth(0.3, 0.8, g["shade"]) * (g["h"] > 0.3), 12)
        W.place(land, "caps_night", K.library("capn", objects([F.mushroom(5, "#37d7ff", [solid]), F.mushroom(6, "#8f7bff", [solid])])), q, 2, 4, (1.0, 2.2))
    return counts


# The herd: species, place, heading (degrees), size, pose.
CAST = [
    ("soloudor", 0.35, -0.75, -28, 0.42, dict(graze=1.0, yaw=0.0)),
    ("soloudor", -1.75, -1.5, 18, 0.43, dict(yaw=0.45, alert=0.5)),
    ("soloudor", -3.6, -2.7, 60, 0.41, dict(step=0.2, yaw=-0.2)),
    ("soloudor", -5.3, -0.7, 150, 0.4, dict(graze=1.0, yaw=0.0)),
    ("soloudor", -2.75, -1.05, 20, 0.23, dict(yaw=0.45, alert=0.5)),
    ("soloudor", -3.3, 1.9, -60, 0.42, dict(step=0.2, yaw=-0.2)),
    ("lumedor", -3.6, 5.1, 14, 0.46, dict(yaw=0.2, alert=0.35)),
    ("lumedor", -6.7, 3.4, 40, 0.43, dict(yaw=-0.5)),
    ("naloubi", 4.4, -3.9, 160, 0.46, dict(yaw=0.4, twist=0.7)),
    ("pimulis", 1.2, 6.4, 200, 0.36, dict(yaw=0.3)),
    ("pimulis", 0.1, 7.1, 250, 0.36, dict(graze=1.0, yaw=0.0)),
]


def cast(list_, cache=None, step=0.05, look=None):
    cache = {} if cache is None else cache
    for name, x, y, heading, size, pose in list_:
        genes = dict(A.SPECIES[name])
        if look == "painted":
            genes.update(coat="painted")
        elif look == "fine":
            genes.update(coat_density=1.5, fine=0.62, pigment=min(1.0, genes.get("pigment", 0.5) + 0.12), natural=0.45)
        root = A.tile(name, genes, pose, cache, step=step)
        at = land.at([[x, y]])[0]
        h = height(np.array([[x, y]]))[0]
        if h < -0.1:
            at = land.on_water([[x, y]])[0] - [0, 0, 0.62 * size]
        n = land.normal(np.array([[x, y]]), 0.0 if h < -0.1 else 0.8)[0]
        root.location = at
        q = K.quats(n[None], np.array([math.radians(heading)]))[0]
        root.rotation_mode = "QUATERNION"
        root.rotation_quaternion = q
        root.scale = (size,) * 3
    return {k[0]: v[1] for k, v in cache.items()}


LIGHTS = {
    "day": dict(
        sun=(-0.62, 0.1, 0.74),
        color="#fff1d6",
        power=4.7,
        angle=1.4,
        zenith="#58b9d6",
        horizon="#d9f1ea",
        floor="#86a860",
        fill=0.95,
        haze=("#c9ebe8", 16, 0.012),
        exposure=0.18,
        glow="#fff2c8",
    ),
    "front": dict(
        sun=(-0.62, -0.42, 0.66),
        color="#fff1d6",
        power=4.5,
        angle=1.6,
        zenith="#58b9d6",
        horizon="#d9f1ea",
        floor="#86a860",
        fill=0.95,
        haze=("#c9ebe8", 9, 0.018),
        exposure=0.1,
        glow="#fff2c8",
    ),
    "gold": dict(
        sun=(-0.8, 0.26, 0.5),
        color="#ffc98a",
        power=6.2,
        angle=1.8,
        zenith="#7fb2d6",
        horizon="#ffe2bd",
        floor="#b59a68",
        fill=0.8,
        haze=("#ffdcae", 15, 0.012),
        exposure=0.12,
        glow="#ffbf78",
    ),
    "night": dict(
        sun=(-0.35, 0.3, 0.78),
        color="#a9c8ff",
        power=1.7,
        angle=1.2,
        zenith="#12305f",
        horizon="#3a7ba4",
        floor="#17323f",
        fill=0.8,
        haze=("#2a6289", 14, 0.018),
        exposure=0.3,
        glow="#7fa8ff",
    ),
    "winter": dict(
        sun=(-0.7, 0.3, 0.42),
        color="#ffe6cf",
        power=3.6,
        angle=2.0,
        zenith="#8cc0e0",
        horizon="#f1ece6",
        floor="#c9d6de",
        fill=0.95,
        haze=("#e3edf2", 13, 0.02),
        exposure=-0.05,
        glow="#ffd9b0",
    ),
    "mist": dict(
        sun=(-0.4, 0.5, 0.6),
        color="#eaf2ee",
        power=1.5,
        angle=12,
        zenith="#a9c6cc",
        horizon="#e4efec",
        floor="#8ea58d",
        fill=1.15,
        haze=("#dcebe8", 9, 0.075),
        exposure=0.05,
        glow="#ffffff",
    ),
}


def light(name):
    v = LIGHTS[name]
    d = K.unit(np.array(v["sun"], float))
    K.sun(d, v["color"], v["power"], v["angle"])
    K.sky(v["zenith"], v["horizon"], v["floor"], v["fill"], d, v["glow"], 0.25, stars=2.5 if name == "night" else 0.0)
    K.set_haze(*v["haze"])
    return v


started = time.time()
if G.get("BUILD", True):
    K.wipe()
    counts = build(STYLES[STYLE])
    if G.get("ANIMALS", True):
        counts["animals"] = cast(CAST, look=STYLES[STYLE].get("coat"), step=G.get("STEP", 0.05))
    v = light("front" if LIGHT == "day" and G.get("VIEW") == "close" else LIGHT)
    VIEWS = {
        "wide": ((-2.4, -14.2, 7.2), (-0.9, 0.8, 0.75), 33, None),
        "close": ((-0.3, -6.3, 2.35), (-1.75, -0.9, 0.62), 36, 5.6),
        "top": ((-2.0, -7.5, 24.0), (-1.2, 2.2, 0.0), 42, None),
    }
    eye, target, lens, blur = VIEWS[G.get("VIEW", "wide")]
    K.camera(np.array(eye), np.array(target), lens=lens, fstop=blur)
    K.setup(WIDTH, HEIGHT, SAMPLES, view="Khronos PBR Neutral", exposure=v["exposure"])
    built = time.time() - started
    if SAVE:
        K.save(SAVE)
    if OUT:
        K.render(OUT)
    result = dict(build=round(built, 1), total=round(time.time() - started, 1), counts=counts)
