"""The eight biomes at the height of the animals: open land up to the horizon, with the plants, the food, the ground, the light and the animals of each.

Runs inside Blender (mcp_run.py scene_close.py BIOME=forest OUT=...): forest, plain, desert, coast, ocean, tundra, ice, mountain.
SAVE=file.blend keeps the scene. DENSITY (grass) and STEP (animals) make quick looks. Everything is sown for the view: fine near us, coarser far away,
nothing behind.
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
import evo_food as M
import evo_world as W

for module in (K, F, M, W, A, L):
    importlib.reload(module)
from evo_kit import TAU, fbm, smooth, unit

import bpy

G = globals()
BIOME, OUT, SAVE = G.get("BIOME", "forest"), G.get("OUT"), G.get("SAVE")
WIDTH, HEIGHT, SAMPLES, STEP, DENSITY = G.get("WIDTH", 1280), G.get("HEIGHT", 720), G.get("SAMPLES", 32), G.get("STEP", 0.015), G.get("DENSITY", 1.0)
CACHE, VIEW = {}, {}


# ------------------------------------------------------------------ the view, and what is sown for it
def stand(eye, target, lens=31, blur=7.0, focus=None):
    """Where we stand. eye, target: seen from the ground of the scene."""
    eye, target = np.array(eye, float), np.array(target, float)
    VIEW.update(eye=eye[:2], way=math.atan2(*(target - eye)[1::-1]), half=math.atan(18 / lens))
    K.camera(eye, target, lens=lens, fstop=blur, focus=focus)


def seen(p, margin=0.12, near=1.3):
    d = np.asarray(p, float) - VIEW["eye"]
    a = np.abs((np.arctan2(d[:, 1], d[:, 0]) - VIEW["way"] + np.pi) % TAU - np.pi)
    return (a < VIEW["half"] + margin) | (np.hypot(*d.T) < near)


def spots(gap, seed, near=0.0, far=30.0, margin=0.12):
    """Even points in what we see, between two distances."""
    x, y = VIEW["eye"]
    p = W.spots((x - far, x + far, y - 1, y + far), gap, seed)
    d = np.hypot(*(p - VIEW["eye"]).T)
    return p[(d >= near) & (d < far) & seen(p, margin)]


def library(name, meshes):
    return K.library(name, [bpy.data.objects.new("m", m) for m in meshes])


def sow(land, name, meshes, xy, seed=1, size=(0.8, 1.2), **options):
    xy = np.asarray(xy, float).reshape(-1, 2)
    return W.place(land, name, library(name, meshes), xy, len(meshes), seed, size, **options)


def set_down(land, name, meshes, places, seed=1, **options):
    """Models at chosen places: x, y, size, which one (first when not told)."""
    at = np.array([(p + (0,))[:4] if len(p) < 4 else p for p in places], float)
    return sow(land, name, meshes, at[:, :2], seed, at[:, 2], pick=at[:, 3].astype(int), **options)


NEAR = ((0.0, 6.5, 0.1, 0.92), (6.5, 12.0, 0.14, 1.25), (12.0, 20.0, 0.22, 1.8), (20.0, 32.0, 0.36, 2.5))


def meadow(land, layers, heights=(0.17, 0.21, 0.14, 0.29), tip="#c6dd5a", chance=1.0, rings=NEAR, lean=0.42, snow=0.0, shade=0.5, name="grass"):
    """Grass that takes the colour of the ground, in rings around us. chance: a share, or a function of the place."""
    blades = F.grass_material("EVO_Grass_" + name, tip=tip, snow=snow)
    tufts = library(name, [F.grass_clump(i + 1, 15, h, 0.085, 0.019, [blades], lean) for i, h in enumerate(heights)])
    for k, (near, far, gap, grow) in enumerate(rings):
        p = spots(gap / DENSITY**0.5, 100 + k, near, far)
        g = layers(p)
        c = np.clip(g["lush"] * 1.25, 0, 1) * (1 - shade * g["shade"]) * (g["h"] > 0.05) * (chance(p) if callable(chance) else chance)
        ok = np.random.default_rng(200 + k).uniform(0, 1, len(p)) < c
        W.place(land, "%s_%d" % (name, k), tufts, p[ok], len(heights), 300 + k, (0.75 * grow, 1.25 * grow), wide=(0.95, 1.35), ground=g["color"][ok])


def drifts(land, layers, kinds, gap=0.17, share=0.55, size=(0.9, 1.4), far=17.0, seed=500, patch=0.42, name="bloom", glow=0.0):
    """Flowers by families, in drifts."""
    paint = F.plain_material("Paint_" + name, light_through=0.25, vary=0.05, glow=glow)
    blooms = library(name, [F.flower(k, i + 1, c, [paint]) for i, (k, c) in enumerate(kinds)])
    p = spots(gap, seed, 0.6, far)
    g, n = layers(p), len(kinds)
    ok = np.random.default_rng(seed + 1).uniform(0, 1, len(p)) < share * g["lush"] * smooth(0.45, 0.6, fbm(p, patch, 3, seed + 91)) * (1 - 0.6 * g["shade"]) * (
        g["h"] > 0.08
    )
    family = np.clip((smooth(0.25, 0.75, fbm(p, 0.24, 2, seed + 90)) * n).astype(int), 0, n - 1)
    mixed = np.random.default_rng(seed + 2).uniform(0, 1, len(p)) < 0.25
    family = np.where(mixed, np.random.default_rng(seed + 3).integers(0, n, len(p)), family)
    W.place(land, name, blooms, p[ok], n, seed + 4, size, pick=family[ok])


def herd(land, animals, under=None):
    """Species, place, heading (0: to the right, 90: away from us), size, pose."""
    for name, x, y, heading, size, pose in animals:
        root, at = L.tile(name, A.SPECIES[name], pose, CACHE, step=STEP), np.array([[x, y]])
        h = land.height(at)[0]
        swims = under is None and h < -0.1
        root.location = np.array([x, y, under]) if under is not None else land.on_water(at)[0] - [0, 0, 0.62 * size] if swims else land.at(at)[0]
        root.rotation_mode = "QUATERNION"
        root.rotation_quaternion = K.quats(land.normal(at, 0.0 if swims or under is not None else 0.7), np.array([math.radians(heading)]))[0]
        root.scale = (size,) * 3


def air(sun, color, power, zenith, horizon, floor, haze, angle=1.5, fill=0.95, exposure=0.12, glow="#fff2c8"):
    d = unit(np.array(sun, float))
    K.sun(d, color, power, angle)
    K.sky(zenith, horizon, floor, fill, d, glow, 0.25)
    K.set_haze(*haze)
    s = K.setup(WIDTH, HEIGHT, SAMPLES, view="Khronos PBR Neutral", exposure=exposure)
    s.cycles.transparent_max_bounces = 16


def clouds(places, seed=1, shade="#cfe2ee"):
    """Soft clouds far away: x, y, height, size."""
    b = K.Shader("Cloud")
    up = b.xyz(b.normal())[2]
    c = b.blend(b.smooth(-0.5, 0.6, up), shade, "#ffffff")
    body = b.over(0.45, b.diffuse(c), b.light(c, 1.0))
    m = b.finish(b.over(b.smooth(0.12, 0.85, b.facing(0.35)) * 0.6, body, b.clear()))
    at = np.array(places, float)
    turn = np.zeros((len(at), 4))
    turn[:, 0] = 1
    K.scatter("clouds", library("cloud", [W.cloud("cloud", seed + i, 3.4, 9, m) for i in (0, 1, 4)]), at[:, :3], turn, at[:, 3], np.arange(len(at)) % 3)


def stuff():
    """Materials shared by several biomes."""
    leaf = lambda name, *c, **o: F.leaf_material("L_" + name, *c, **o)
    return dict(
        paint=F.plain_material("Paint", light_through=0.25, vary=0.05),
        solid=F.plain_material("Solid", rough=0.5),
        bark=F.bark_material("Bark", "#4a3222", "#8d6a48", moss_amount=0.75),
        pine=F.bark_material("BarkPine", "#4b2f24", "#8a5b41", moss_amount=0.4),
        pale=F.bark_material("BarkBirch", "#cfcabb", "#f4f0e4", moss_amount=0.25, marks="#2c2a28", streak=4),
        log=F.bark_material("BarkLog", "#4a3627", "#8f7050", moss_amount=0.9, foot=0.0, along=0),
        silver=F.bark_material("BarkDead", "#6d665c", "#cfc7b6", moss_amount=0.25),
        cane=F.bark_material("BarkCane", "#5a3b2e", "#9a6b4a", moss_amount=0.0),
        broad=leaf("broad", "#1c5a3c", "#4f9f35", "#b7db4c", warm="#e3d048"),
        conifer=leaf("conifer", "#123f3b", "#2f7a53", "#86bf62"),
        birch=leaf("birch", "#3d7a35", "#8cbf3d", "#dbe667"),
        blossom=leaf("blossom", "#a8456f", "#f08db2", "#ffd9e4"),
        flat=leaf("flat", "#2f6b34", "#7fb23c", "#dbe35a"),
        bush=leaf("bush", "#246a3c", "#63ad3c", "#c8e05c"),
        fern=leaf("fern", "#235f35", "#5aa23a", "#b4d858"),
        shoot=leaf("shoot", "#3f8a35", "#86c43f", "#e2f07a"),
        thorny=leaf("thorny", "#0f3f2c", "#22683a", "#6fa548"),
        dry=leaf("dry", "#7a5a2e", "#c9a24a", "#f0dc8a"),
        willow=leaf("dwarf", "#7a3a24", "#d9722f", "#ffc45a"),
        heath=leaf("heath", "#6b2f4f", "#c25a86", "#f3b0c8"),
        rock=F.rock_material(),
        pebble=F.rock_material("Pebble", "#8a8378", "#d9d2c2", "#c9a98a", moss_amount=0.0, strata=0.2),
    )


SHAPES = ((1.25, 1.0, 0.85), (1.0, 0.9, 1.2), (1.5, 1.0, 0.6), (1.1, 1.0, 0.8))
stones = lambda material, radius=0.42, detail=4: [F.rock(i + 1, radius, [material], stretch=s, group=1 + (i % 3), detail=detail) for i, s in enumerate(SHAPES)]


# ------------------------------------------------------------------ the biomes
def forest():
    stand((0.15, -8.6, 1.5), (0.1, 0.0, 1.22), 30, 5.6, 6.0)
    m = stuff()
    road = [(-0.9, -11.0), (0.1, -7.0), (-0.5, -3.4), (0.9, 0.6), (-0.2, 5.2), (1.6, 11.0), (0.4, 19.0)]
    line = K.curve(np.concatenate([np.array(road), np.zeros((len(road), 1))], 1), 10)[:, :2]
    aside = lambda p: np.min([np.hypot(*(p - q).T) for q in line], 0)
    height = lambda xy: 0.35 + (fbm(xy, 0.17, 3, 2) - 0.5) * 1.5 + (fbm(xy, 1.3, 2, 4) - 0.5) * 0.12
    trees = [
        ("broad", -3.5, -2.1, 1.75),
        ("broad", 4.3, -0.7, 1.8),
        ("birch", -2.7, 0.9, 1.35),
        ("blossom", 3.2, 1.7, 1.3),
        ("broad", -5.6, 3.6, 1.9),
        ("broad", 5.4, 5.2, 1.8),
        ("conifer", -3.1, 6.2, 1.7),
        ("blossom", -1.9, 10.2, 1.4),
        ("conifer", 3.4, 8.8, 1.8),
        ("birch", 7.6, 1.6, 1.5),
        ("conifer", -8.4, 0.6, 1.8),
    ]
    far = spots(2.5, 3, 15.0, 34.0)
    far = far[(aside(far) > 1.5)]
    kinds = np.random.default_rng(5).choice(["broad", "conifer", "birch", "blossom"], len(far), p=[0.42, 0.36, 0.15, 0.07])
    trees += [(k, *p, s) for k, p, s in zip(kinds, far, np.random.default_rng(6).uniform(1.35, 2.0, len(far)))]
    where = (np.array([t[1:3] for t in trees]), np.array([1.25 * t[3] for t in trees]))
    base = W.Land(height, area=(-24, 24, -11, 28))
    layers = lambda xy: W.ground_layers(base, xy, trees=where, path=road, beach=0.01, palette=dict(litter="#9a6f3a"))
    W.ground(base, layers)
    models = dict(
        broad=[F.broad_tree(i, 3.4, 1.25, materials=[m["broad"], m["bark"]]) for i in (1, 7, 12)],
        conifer=[F.conifer(i, 3.6, 0.95, materials=[m["conifer"], m["pine"]]) for i in (2, 5)],
        birch=[F.birch(3, 3.3, materials=[m["birch"], m["pale"]])],
        blossom=[F.broad_tree(4, 2.9, 1.15, 6, 0.19, 0.12, materials=[m["blossom"], m["bark"]])],
    )
    for k, meshes in models.items():
        mine = [t for t in trees if t[0] == k]
        sow(base, "tree_" + k, meshes, [t[1:3] for t in mine], 4, np.array([t[3] for t in mine]), lean=0.05, sink=0.05)
    # Fruit under the crowns we can see.
    hang = [
        (x + math.cos(a) * r * s, y + math.sin(a) * r * s, z * s)
        for x, y, s, z in ((-3.5, -2.1, 1.75, 1.62), (4.3, -0.7, 1.8, 1.6))
        for a, r in ((-1.2, 0.62), (-0.3, 0.72), (-1.9, 0.75), (-2.6, 0.7), (0.5, 0.75))
    ]
    hang = np.array(hang)
    hang[:, 2] += base.at(hang[:, :2])[:, 2]
    fruits = library("fruit", [M.fruit(k, i + 1, 1.0, [m["paint"], m["broad"], m["bark"]]) for i, k in enumerate(("round", "berries"))])
    K.scatter("fruits", fruits, hang, np.tile([1.0, 0, 0, 0], (len(hang), 1)), np.full(len(hang), 1.5), np.arange(len(hang)) // 5)
    p = spots(0.62, 31, 0.8, 17)
    g = layers(p)
    sow(
        base,
        "ferns",
        [F.fern(i, materials=[m["fern"]]) for i in (1, 2)],
        W.keep(p, 0.62 * smooth(0.25, 0.8, g["shade"]) * (aside(p) > 0.75), 7),
        8,
        (0.8, 1.45),
    )
    set_down(
        base,
        "ferns_near",
        [F.fern(i, materials=[m["fern"]]) for i in (3, 4)],
        [(2.05, -4.75, 1.35), (-2.45, -4.4, 1.35, 1), (2.75, -4.2, 1.2, 1), (-3.0, -3.7, 1.4), (3.2, -2.2, 1.4, 1)],
    )
    p = spots(0.46, 41, 0.8, 11)
    g = layers(p)
    capped = [F.mushroom(1, "#d8432f", [m["solid"]]), F.mushroom(2, "#e39a3b", [m["solid"]], spots=False), M.caps(1, 1.0, [m["solid"]])]
    sow(base, "caps", capped, W.keep(p, 0.2 * smooth(0.3, 0.8, g["shade"]) * (aside(p) > 0.6), 9), 4, (1.2, 2.2))
    set_down(base, "caps_near", capped, [(1.3, -5.05, 2.4), (1.62, -4.7, 1.7), (-1.45, -4.7, 1.8, 2), (-1.15, -4.95, 1.3, 2), (0.98, -4.6, 1.6, 1)], lean=0.6)
    set_down(base, "log", [F.dead_log(1, 2.3, 0.2, [m["log"], m["solid"]])], [(-1.95, -3.35, 1.0)], turn=[0.35], lean=1.0)
    set_down(base, "stump", [M.stump(1, 0.27, [m["solid"], None, m["log"]])], [(2.3, -2.9, 1.15)])
    p = spots(0.52, 51, 0.6, 12)
    g = layers(p)
    sow(base, "litter", [M.litter(i, [m["paint"]]) for i in (1, 2, 3)], W.keep(p, 0.6 * smooth(0.1, 0.5, g["shade"]), 3), 5, (0.7, 1.1), lean=1.0, sink=-0.01)
    set_down(
        base,
        "browse",
        [M.browse(i, 1.0, [m["paint"], m["shoot"], m["cane"]]) for i in (1, 2)],
        [(-1.75, -0.6, 1.25), (2.2, -0.7, 1.15, 1), (3.1, 3.6, 1.4), (-3.4, 3.3, 1.4, 1), (-6.2, -0.6, 1.3)],
    )
    p = spots(1.3, 61, 2.0, 14)
    young = [M.sapling("broad", 1, [m["paint"], m["shoot"], m["cane"]]), M.sapling("needles", 2, [None, m["conifer"], m["pine"]])]
    sow(base, "saplings", young, W.keep(p, 0.3 * (aside(p) > 0.7), 5), 6, (0.8, 1.3))
    set_down(base, "thicket", [M.thicket(1, [m["paint"], m["thorny"], m["cane"]])], [(5.3, 0.6, 1.25), (-5.9, 6.4, 1.4)])
    set_down(base, "rocks", stones(m["rock"]), [(1.9, 1.0, 1.0), (-4.4, 0.6, 1.3, 1), (3.4, -4.2, 0.8, 2), (-0.9, 7.0, 1.2, 3)], lean=0.4)
    p = spots(0.6, 71, 0.6, 9)
    sow(base, "clover", [M.clover(i, [m["paint"]]) for i in (1, 2)], W.keep(p, 0.35 * layers(p)["lush"], 6), 7, (0.8, 1.2))
    meadow(base, layers, chance=0.75, shade=0.62)
    drifts(base, layers, [("bell", "#6d8df5"), ("spike", "#a86be8"), ("daisy", "#ffffff"), ("bell", "#8a7bff")], share=0.5, patch=0.62)
    herd(
        base,
        [
            ("volanel", 0.55, -3.1, -58, 0.62, dict(yaw=0.4, alert=0.4)),
            ("pimulis", -0.95, -0.5, -22, 0.58, dict(yaw=0.3)),
            ("pimulis", -0.1, 0.5, -40, 0.34, dict(yaw=0.3)),
            ("lumedor", 1.5, 3.6, 215, 0.66, dict(yaw=0.2, alert=0.35)),
        ],
    )
    air((-0.5, 0.18, 0.72), "#ffeec2", 7.4, "#8fd0cf", "#eef6d6", "#5f8a4a", ("#dcecc0", 8, 0.034), exposure=0.42, fill=1.25)


def plain():
    stand((0.0, -8.8, 1.62), (0.35, 0.0, 1.02), 31, 7.0, 6.6)
    m = stuff()
    height = lambda xy: 0.35 + (fbm(xy, 0.11, 3, 12) - 0.5) * (0.9 + 4.2 * smooth(6.0, 24.0, xy[..., 1])) + (fbm(xy, 0.9, 2, 4) - 0.5) * 0.12
    base = W.Land(height, area=(-30, 30, -11, 36), step=0.18)
    trees = [(-5.2, 7.4, 1.9), (9.6, 13.5, 2.0), (-12.8, 18.0, 2.1), (3.2, 22.0, 1.9), (16.5, 23.0, 2.1), (-5.6, 26.0, 2.0)]
    where = (np.array([t[:2] for t in trees]), np.array([1.9 * t[2] for t in trees]))
    road = [(3.4, -11.0), (1.9, -6.6), (0.6, -3.0), (-1.6, 0.4), (-2.2, 4.6), (0.8, 9.0), (4.4, 14.0)]
    layers = lambda xy: W.ground_layers(base, xy, trees=where, path=road, beach=0.01, palette=dict(meadow="#d9dc62"))
    W.ground(base, layers)
    crown = [F.broad_tree(i, 3.3, 1.75, 8, 0.2, 0.15, materials=[m["flat"], m["bark"]], flat=0.85, squash=0.42, crown_at=0.86) for i in (12, 15)]
    set_down(base, "trees", crown, [(*t, i % 2) for i, t in enumerate(trees)], lean=0.0, sink=0.06)
    p = spots(2.6, 33, 20.0, 36.0)
    sow(
        base,
        "woods",
        [F.broad_tree(i, materials=[m["broad"], m["bark"]]) for i in (1, 7)],
        W.keep(p, 0.5 * (fbm(p, 0.12, 2, 8) > 0.55), 3),
        4,
        (1.3, 1.9),
        lean=0.05,
    )
    # A field of grain: three grasses with seeds, golden.
    field = lambda p: smooth(3.6, 1.7, np.hypot((p[:, 0] - 5.4) * 0.8, p[:, 1] - 1.6) + (fbm(p, 0.6, 2, 5) - 0.5) * 2.2)
    grains = [M.grain(k, i + 1, 1.0, [m["paint"]]) for i, k in enumerate(("ear", "ear", "plume", "panicle"))]
    p = spots(0.3, 44, 1.0, 16)
    sow(base, "grain", grains, W.keep(p, np.maximum(field(p) * 0.95, 0.008), 2), 5, (0.95, 1.5))
    bushes = [
        F.bush(2, 0.5, [m["bush"], None, m["paint"]], flowers=26),
        F.bush(3, 0.6, [m["bush"], None, m["paint"]], flowers=30, flower_colors=("#fff3d6", "#ffe08a")),
    ]
    set_down(base, "bushes", bushes, [(-3.9, -1.7, 1.25), (6.2, 6.4, 1.6, 1), (-7.4, 3.0, 1.7, 1), (2.6, 10.5, 1.7), (-2.7, 11.5, 1.5, 1), (8.6, 8.6, 1.6)])
    set_down(base, "thicket", [M.thicket(1, [m["paint"], m["thorny"], m["cane"]])], [(-4.6, 2.2, 1.3), (8.0, 4.4, 1.4)])
    set_down(
        base,
        "herbs",
        [M.herb(i, [m["paint"]]) for i in (1, 2)],
        [(-1.75, -4.9, 1.3), (-2.25, -4.4, 1.1, 1), (-1.35, -4.4, 1.0), (3.2, -3.6, 1.0, 1), (-3.2, -3.2, 1.2)],
    )
    set_down(base, "tubers", [M.tuber(1, 1.0, [m["paint"], m["bush"]])], [(1.95, -4.6, 1.1), (2.7, -4.0, 1.0), (-0.6, 1.6, 1.1)])
    set_down(base, "rocks", stones(m["rock"]), [(-2.6, -2.9, 0.75), (3.6, 4.8, 1.2, 1), (-7.0, 9.5, 1.6, 3)], lean=0.4)
    p = spots(0.5, 71, 0.6, 9)
    g = layers(p)
    small = [
        M.clover(1, [m["paint"]]),
        M.tiny_flowers(1, "#7fb2ff", materials=[m["paint"]]),
        M.tiny_flowers(2, "#ffffff", materials=[m["paint"]]),
        M.tiny_flowers(3, "#ff9cc4", materials=[m["paint"]]),
    ]
    sow(base, "carpet", small, W.keep(p, 0.42 * g["lush"], 6), 7, (0.8, 1.3))
    meadow(base, layers, (0.21, 0.27, 0.18, 0.4), chance=lambda p: 1 - 0.75 * field(p))
    kinds = [
        ("poppy", "#f0452f"),
        ("daisy", "#ffffff"),
        ("spike", "#7a5be0"),
        ("tulip", "#f7b733"),
        ("bell", "#4f8df0"),
        ("spike", "#e05aa8"),
        ("umbel", "#ffffff"),
    ]
    drifts(base, layers, kinds, share=0.42, far=20, patch=0.5)
    herd(
        base,
        [
            ("soloudor", 0.75, -3.1, -36, 0.64, dict(yaw=0.4, alert=0.5)),
            ("soloudor", 2.35, -0.9, 162, 0.62, dict(graze=1.0)),
            ("soloudor", -0.45, -3.9, -12, 0.36, dict(yaw=0.4, alert=0.5)),
            ("soloudor", -1.5, -0.4, 14, 0.62, dict(step=0.2, yaw=-0.2)),
            ("soloudor", 0.6, 4.6, 200, 0.62, dict(graze=1.0)),
            ("soloudor", 2.4, 6.2, 20, 0.62, dict(step=0.2, yaw=-0.2)),
            ("lumedor", -3.4, 5.6, 28, 0.7, dict(yaw=0.2, alert=0.35)),
            ("brioumi", 3.15, -2.5, 200, 0.52, dict(yaw=0.4, alert=0.3)),
        ],
    )
    clouds([(-13, 48, 10.0, 1.3), (5, 58, 12.0, 1.7), (18, 52, 9.5, 1.3), (-28, 60, 12.5, 1.6), (31, 62, 13.0, 1.8)])
    air((-0.62, -0.42, 0.66), "#fff1d6", 4.7, "#4fb2dc", "#d9f1ea", "#86a860", ("#cdebe6", 16, 0.014), exposure=0.12)


def desert():
    stand((0.1, -8.8, 1.62), (0.35, 0.0, 1.22), 30, 7.0, 6.6)
    m = stuff()

    def height(xy):
        x, y = xy[..., 0], xy[..., 1]
        w = x * 0.42 + y * 0.86 + 1.4 * np.sin(x * 0.27 + 1)
        ridge = np.abs(((w * 0.125 + 0.34) % 1.0) - 0.62)
        return 0.3 + 1.9 * smooth(0.62, 0.0, ridge) ** 1.4 * smooth(0.5, 9.0, y) + (fbm(xy, 0.4, 2, 3) - 0.5) * 0.3

    base = W.Land(height, area=(-32, 32, -11, 38), step=0.17)

    def layers(xy):
        g = W.ground_layers(base, xy, beach=30.0, palette=dict(sand="#f2c988", sand_wet="#e3b06c"))
        n = fbm(xy, 0.35, 3, 7)
        g["color"] = g["color"] + (np.array(K.col("#e08f56")) - g["color"]) * (smooth(0.42, 0.7, n) * 0.6)[:, None]
        g["lush"] = smooth(0.56, 0.7, fbm(xy, 0.5, 2, 21)) * 0.6
        return g

    W.ground(base, layers)
    red = F.rock_material("RedRock", "#a24a2c", "#e08a52", "#f2b877", moss_amount=0.0, strata=1.3)
    pillars = [F.mesa(3, 2.9, 0.62, [red], 0.62), F.mesa(5, 1.55, 0.78, [red], 0.8), F.mesa(8, 0.75, 0.6, [red], 0.9), F.mesa(11, 2.2, 1.15, [red], 0.86)]
    tall = [
        (-6.4, 9.5, 1.9),
        (-9.6, 12.0, 2.4, 3),
        (-3.6, 14.5, 2.0, 1),
        (7.4, 11.5, 2.0),
        (10.4, 14.0, 2.6, 3),
        (4.4, 18.5, 2.6, 3),
        (-0.4, 23.0, 3.2),
        (-15.0, 20.0, 3.6, 3),
        (17.0, 22.0, 3.8, 3),
        (8.8, 24.0, 3.4),
        (-8.5, 26.0, 4.0, 3),
        (2.4, 9.0, 1.3, 2),
        (-4.9, 7.6, 1.5, 2),
        (6.0, 8.2, 1.3, 2),
    ]
    set_down(base, "mesas", pillars, tall, lean=0.0, sink=0.1)
    spiny = F.plain_material("Spiny", rough=0.55)
    set_down(
        base,
        "saguaros",
        [F.cactus(1, [spiny]), F.cactus(2, [spiny]), F.cactus(5, [spiny])],
        [(-3.1, -0.6, 1.5), (4.5, 1.6, 1.6, 1), (-5.2, 3.4, 1.5, 2), (2.0, 5.2, 1.35), (8.2, 5.6, 1.6, 2), (-1.6, 7.6, 1.4, 1), (-8.6, 6.4, 1.7)],
        lean=0.1,
    )
    set_down(
        base,
        "pears",
        [F.pear_cactus(i, [spiny]) for i in (3, 6)],
        [(3.3, -3.6, 1.45), (-2.4, 3.0, 1.3, 1), (5.9, -1.2, 1.5, 1), (-4.6, -2.6, 1.3), (0.4, 9.4, 1.4)],
        lean=0.2,
    )
    set_down(
        base, "barrels", [M.barrel(i, 1.0, [spiny]) for i in (1, 2)], [(-2.0, -4.1, 1.25), (2.6, -1.4, 1.1, 1), (-3.9, 0.9, 1.3), (5.0, 3.6, 1.2, 1)], lean=0.3
    )
    set_down(
        base,
        "agaves",
        [M.agave(1, [spiny]), M.agave(2, [spiny], color="#7a9a5b", rim="#f0dc8a")],
        [(1.95, -4.7, 1.05), (-3.2, -3.0, 1.15, 1), (0.3, 1.9, 1.1), (4.3, -4.6, 0.9, 1), (6.6, 1.0, 1.2), (-6.8, 0.6, 1.3, 1)],
        lean=0.3,
    )
    set_down(
        base,
        "scrub",
        [F.bush(i, 0.42, [m["dry"]], leaf=0.09, clumps=4, density=0.6) for i in (4, 5)],
        [(-2.9, -4.6, 0.9), (3.2, 2.6, 1.3, 1), (-2.2, 5.0, 1.4), (6.2, -3.0, 1.1, 1), (-5.8, -1.0, 1.2), (1.2, 7.2, 1.4, 1), (7.4, 3.2, 1.2)],
    )
    set_down(base, "snag", [M.dead_tree(2, materials=[m["paint"], None, m["silver"]])], [(-6.0, 1.9, 1.15), (9.6, 7.8, 1.3)], lean=0.1)
    set_down(base, "bones", [M.bones(1, 1.0, [m["solid"]])], [(-1.0, -3.75, 1.2)], turn=[0.25], lean=1.0)
    set_down(base, "rocks", stones(red, 0.4), [(2.0, -4.0, 0.6), (-2.7, -1.9, 0.9, 1), (4.0, -0.3, 1.0, 2), (-1.0, 3.6, 1.2, 3), (6.9, 5.0, 1.5)], lean=0.4)
    gravel = F.rock_material("Gravel", "#9c6a4a", "#e3b98c", "#f0cfa0", moss_amount=0.0, strata=0.3)
    p = spots(0.32, 22, 0.6, 14)
    sow(
        base,
        "gravel",
        [F.rock(20 + i, 0.07, [gravel], stretch=(1.3, 1, 0.6), detail=2) for i in range(4)],
        W.keep(p, 0.2 * smooth(0.4, 0.6, fbm(p, 0.7, 2, 8)), 3),
        5,
        (0.4, 1.9),
    )
    meadow(base, layers, (0.24, 0.3, 0.2, 0.34), tip="#f0dc8a", chance=0.55, rings=((0.0, 8.0, 0.2, 1.0), (8.0, 17.0, 0.34, 1.5)))
    herd(
        base,
        [
            ("dromar", 0.75, -2.3, -128, 0.68, dict(yaw=0.3, alert=0.3)),
            ("dromar", 1.9, -3.2, -112, 0.38, dict(yaw=0.3, alert=0.3)),
            ("dromar", -0.9, 0.9, 12, 0.66, dict(step=0.2, yaw=-0.2)),
            ("skarfang", 3.4, 6.4, 200, 0.6, dict(yaw=0.2)),
        ],
    )
    clouds([(-20, 56, 17.0, 1.2), (14, 60, 19.0, 1.3)], shade="#f3ddd0")
    air((-0.6, -0.4, 0.6), "#ffe4b8", 5.2, "#3fa9d8", "#ffe6c8", "#d9a56a", ("#fbdcbb", 14, 0.014), exposure=0.02, glow="#ffdca0")


def coast():
    stand((-0.9, -8.8, 2.15), (0.5, 0.0, 0.85), 30, 7.0, 6.4)
    m = stuff()

    def shore(xy):
        x, y = xy[..., 0], xy[..., 1]
        out = -0.45 - 0.62 * x - 0.4 * (y - 1.0) + (fbm(xy, 0.3, 3, 5) - 0.5) * 1.6
        for cx, cy, r in ((9.0, 18.0, 4.6), (-1.0, 26.0, 6.5), (21.0, 26.0, 6.0)):
            out = np.maximum(out, (1 - np.hypot(x - cx, (y - cy) * 1.4) / r) * 5.0 + (fbm(xy, 0.5, 2, 9) - 0.5) * 0.9)
        return out

    def height(xy):
        s = shore(xy)
        land = (
            0.13 * np.maximum(s, 0) ** 1.12
            + 0.45 * smooth(1.9, 4.2, s)
            + 3.1 * smooth(0.0, 5.2, s) ** 1.3 * (xy[..., 1] > 11)
            + (fbm(xy, 0.9, 2, 4) - 0.5) * 0.12 * smooth(0.5, 1.8, s)
        )
        return np.where(s > 0, land, -2.3 * (1 - np.exp(np.minimum(s, 0) * 0.36)))

    base = W.Land(height, area=(-26, 36, -11, 40), step=0.17)
    layers = lambda xy: W.ground_layers(base, xy, beach=0.46, rock_slope=1.5, palette=dict(sand="#f8e4b4", sea_floor="#efe0ae", sea_deep="#3f9f98"))
    W.ground(base, layers)
    W.water(base, W.water_material(reach=2.0, wave=0.6), step=0.13)
    trunk_, frond = F.bark_material("BarkPalm", "#6b4a33", "#b08a62", moss_amount=0.0, streak=5), F.leaf_material("L_palm", "#1f6b3f", "#58a83f", "#c5dc55")
    palms = [F.palm(i, h, [frond, trunk_]) for i, h in ((6, 3.7), (9, 3.1), (11, 3.4), (3, 3.5))]
    grove = [
        (-4.1, -1.6, 1.25),
        (-5.7, 0.9, 1.4, 1),
        (-4.6, 2.6, 1.25, 2),
        (-6.9, 3.6, 1.45, 3),
        (-4.9, 5.6, 1.35),
        (-8.6, 1.4, 1.5, 2),
        (-8.0, 7.6, 1.4, 1),
        (8.6, 17.4, 1.2),
        (10.4, 17.0, 1.1, 1),
        (7.4, 18.6, 1.0, 2),
        (9.6, 19.0, 1.2, 3),
        (-1.2, 25.0, 1.3, 3),
        (-3.4, 25.8, 1.2),
        (1.2, 26.4, 1.1, 1),
        (-0.2, 24.4, 1.0, 2),
        (20.0, 25.4, 1.2, 2),
        (22.0, 26.0, 1.3),
    ]
    set_down(base, "palms", palms, grove, lean=0.1, sink=0.05)
    hibiscus = [
        F.bush(2, 0.55, [m["bush"], None, m["paint"]], flowers=30, flower_colors=("#ff4f6e", "#ff8aa0")),
        F.bush(3, 0.6, [m["bush"], None, m["paint"]], flowers=28, flower_colors=("#ffb347", "#ffe08a")),
    ]
    set_down(base, "hibiscus", hibiscus, [(-3.7, -4.2, 1.2), (-4.9, -2.6, 1.5, 1), (-4.2, 0.8, 1.2), (-5.8, 3.2, 1.6, 1), (-6.8, -0.4, 1.6)])
    wet = F.rock_material("CoastRock", "#6f7478", "#b9b9ae", "#d0b58f", moss_amount=0.5)
    set_down(
        base,
        "rocks",
        stones(wet),
        [(4.6, 1.4, 1.5), (5.7, 2.6, 2.3, 1), (4.2, 2.8, 1.1, 3), (0.9, 4.4, 1.3, 2), (8.6, 7.0, 2.8, 3), (-1.0, 9.0, 2.4, 1)],
        water=True,
        sink=0.12,
    )
    set_down(base, "rocks_dry", stones(wet), [(-3.1, -1.9, 0.75, 2), (-1.4, 0.4, 0.6, 3), (1.35, -4.75, 0.4, 3)], lean=0.4)
    set_down(
        base,
        "drift",
        [F.dead_log(3, 1.9, 0.13, [F.bark_material("BarkDrift", "#9c8c78", "#e3d9c6", moss_amount=0.0, foot=0.0, along=0), m["solid"]])],
        [(-2.6, -3.6, 1.0)],
        turn=[0.6],
        lean=1.0,
    )
    stars = [M.star(1, materials=[m["solid"]]), M.star(2, "#f05a7a", "#ffd9e0", 0.11, [m["solid"]]), M.star(3, "#f7b84a", "#fff0c0", 0.12, [m["solid"]])]
    p = spots(0.42, 9, 1.4, 11)
    h = height(p)
    sow(base, "stars", stars, W.keep(p, 0.26 * (np.abs(h - 0.05) < 0.13), 3), 4, (0.8, 1.35), lean=1.0)
    set_down(base, "stars_near", stars, [(-0.35, -4.95, 1.3), (0.45, -4.6, 1.15, 1), (-1.1, -4.5, 1.1, 2)], lean=1.0)
    p = spots(0.34, 23, 1.0, 12)
    g = layers(p)
    sow(
        base,
        "pebbles",
        [F.rock(20 + i, 0.07, [m["pebble"]], stretch=(1.3, 1, 0.6), detail=2) for i in range(4)],
        W.keep(p, 0.34 * g["sand"] * smooth(0.45, 0.62, fbm(p, 0.6, 2, 8)), 3),
        5,
        (0.4, 1.5),
    )
    p = spots(0.7, 12, 4.0, 17)
    h = height(p)
    reef = [
        F.coral_branch(1, materials=[m["solid"]], size=0.5),
        F.coral_brain(2, size=0.24, materials=[m["solid"]]),
        F.coral_branch(4, "#c77be0", "#f6dcff", 0.45, [m["solid"]]),
        F.coral_plate(3, size=0.45, materials=[m["solid"]]),
    ]
    sow(base, "reef", reef, W.keep(p, 0.5 * (h < -0.75) * (h > -1.9), 5), 6, (0.9, 1.6))
    meadow(base, layers, (0.2, 0.26, 0.17, 0.33), chance=0.95, rings=(*NEAR, (32.0, 44.0, 0.5, 3.4)))
    p = spots(1.7, 81, 20.0, 40.0)
    sow(base, "island_bushes", hibiscus, W.keep(p, 0.75 * (height(p) > 0.55), 3), 8, (1.3, 2.4))
    drifts(base, layers, [("poppy", "#ff8f3f"), ("daisy", "#ffffff"), ("spike", "#e05aa8"), ("poppy", "#ffd23f")], share=0.4)
    herd(
        base,
        [
            ("kelbodor", -0.55, -2.9, -24, 0.7, dict(yaw=0.4)),
            ("kelbodor", -1.95, -2.7, -8, 0.36, dict(yaw=0.4)),
            ("naloubi", 3.3, -0.9, 165, 0.7, dict(yaw=0.4, twist=0.7, swim=1.0)),
            ("kelbodor", -2.9, 0.9, 20, 0.62, dict(yaw=0.4)),
        ],
    )
    clouds([(6, 58, 9.0, 1.5), (-16, 54, 10.5, 1.5), (25, 60, 10.5, 1.7), (-3, 66, 13.5, 1.3)])
    air((-0.55, -0.4, 0.72), "#fff3da", 4.9, "#38a9dc", "#d6f3f0", "#d9c79a", ("#c9ecee", 18, 0.012), exposure=0.08)


def ocean():
    stand((0.0, -8.2, -2.75), (0.3, 0.0, -3.0), 30, 9.0, 6.0)
    m = stuff()
    mounds = (
        (-3.6, 0.2, 2.6, 1.5),
        (4.0, 1.4, 2.8, 1.8),
        (0.4, 5.8, 3.2, 1.3),
        (-6.8, 6.0, 3.6, 2.4),
        (7.8, 7.0, 3.6, 2.2),
        (-1.8, -5.4, 1.5, 0.35),
        (2.7, -5.2, 1.6, 0.45),
    )
    height = lambda xy: -4.35 + sum(h * smooth(r, 0.2, np.hypot(xy[..., 0] - x, xy[..., 1] - y)) for x, y, r, h in mounds) + (fbm(xy, 0.4, 3, 5) - 0.5) * 0.8
    base = W.Land(height, area=(-22, 22, -10, 26), step=0.14)

    def layers(xy):
        g = W.ground_layers(base, xy, palette=dict(sea_floor="#f7e6b4", sea_deep="#e6d6a0"))
        sand = np.array(K.col("#f8e8ba")) * (0.86 + 0.24 * fbm(xy, 0.9, 3, 8)[:, None])
        g["color"] = sand + (np.array(K.col("#8fc7a0")) - sand) * (smooth(0.5, 0.66, fbm(xy, 0.5, 2, 9)) * 0.5)[:, None]
        g["depth"] = np.full(len(xy), 0.4)  # nets of light everywhere
        return g

    W.ground(base, layers)
    solid, soft = F.plain_material("Reef", rough=0.45, vary=0.1), F.plain_material("Soft", rough=0.5, light_through=0.35)
    corals = [
        F.coral_branch(1, "#ff7f6b", "#ffe3cf", 0.75, [solid]),
        F.coral_brain(2, materials=[solid]),
        F.coral_plate(3, materials=[solid]),
        F.coral_branch(4, "#c77be0", "#f6dcff", 0.6, [solid]),
        F.sponge(5, "#8a62e0", [solid]),
        F.coral_plate(8, "#ff9b72", "#ffe0c8", 0.4, [solid]),
        F.sponge(7, "#f5c23e", [solid]),
        F.coral_brain(9, "#9fe0b8", "#3f8f74", 0.22, [solid]),
        F.coral_branch(6, "#5fc9e8", "#eafcff", 0.55, [solid]),
    ]
    p = spots(0.6, 3, 1.6, 20)
    rise = height(p) + 4.35
    sow(base, "corals", corals, W.keep(p, 0.12 + 0.75 * smooth(0.35, 1.0, rise), 4), 5, (0.9, 1.7), lean=0.5)
    set_down(
        base,
        "corals_near",
        corals,
        [
            (-1.9, -5.4, 1.2),
            (-2.6, -4.9, 1.3, 3),
            (2.6, -5.3, 1.25, 2),
            (3.4, -4.8, 1.4, 4),
            (2.0, -5.9, 0.8, 7),
            (-1.2, -5.9, 0.75, 6),
            (4.0, -5.4, 1.1),
            (-3.3, -5.3, 1.2, 8),
        ],
    )
    set_down(
        base,
        "fans",
        [M.sea_fan(1, materials=[solid]), M.sea_fan(2, "#e8792f", "#ffe0a0", 0.7, [solid])],
        [(-3.0, -3.0, 1.9), (3.3, -2.9, 1.8, 1), (4.9, 0.4, 2.2), (-5.0, 1.0, 2.3, 1), (0.9, 4.8, 2.0)],
        turn=[0.3, -0.2, 0.5, -0.4, 0.1],
    )
    p = spots(0.62, 13, 1.4, 14)
    sow(
        base,
        "anemones",
        [F.anemone(1, materials=[soft]), F.anemone(2, "#7ff0d0", "#fdf7c0", [soft]), F.anemone(3, "#ffc25f", "#fff6df", [soft])],
        W.keep(p, 0.3, 6),
        7,
        (1.0, 2.0),
    )
    p = spots(0.55, 17, 6.0, 24)
    forest_ = smooth(0.5, 0.62, fbm(p, 0.16, 2, 6)) * (np.abs(p[:, 0] - 0.5) > 2.6)
    sow(base, "kelp", [F.kelp(i, 1.7, [soft]) for i in (1, 2, 3)], W.keep(p, 0.6 * forest_, 5), 8, (1.6, 2.7), lean=0.0)
    set_down(
        base,
        "kelp_near",
        [F.kelp(i, 1.7, [soft]) for i in (4, 5)],
        [(-4.5, -3.4, 1.6), (-4.9, -2.7, 1.9, 1), (5.2, -3.2, 1.7), (5.6, -2.4, 2.0, 1), (-5.4, -3.5, 1.8)],
        lean=0.0,
    )
    stone = F.rock_material("SeaRock", "#4c6468", "#8fa79c", "#a99f7c", moss="#4f9a6a", moss_light="#9fd48a")
    set_down(base, "rocks", stones(stone), [(-2.0, -2.0, 1.4), (2.3, -1.2, 1.1, 2), (5.4, 3.4, 2.4, 1), (-5.8, 4.0, 2.6), (0.6, 7.6, 2.2, 3)], lean=0.4)
    p = spots(0.7, 19, 1.4, 10)
    stars = [M.star(1, materials=[m["solid"]]), M.star(2, "#f05a7a", "#ffd9e0", 0.12, [m["solid"]])]
    sow(base, "stars", stars, W.keep(p, 0.16, 2), 4, (0.9, 1.5), lean=1.0)
    r = np.random.default_rng(4)
    school = library(
        "fish",
        [
            F.fish(materials=[solid]),
            F.fish("#4fb4ff", "#ffe45e", materials=[solid]),
            F.fish("#ff6fa0", "#ffffff", 0.12, [solid]),
            F.fish("#f7f7f2", "#2f3f5f", 0.15, [solid]),
        ],
    )
    for k, (cx, cy, cz, n, a, kind) in enumerate(
        (
            (-2.6, -1.6, -2.1, 22, 0.25, 0),
            (2.9, 0.4, -1.75, 26, 2.9, 1),
            (0.6, 4.2, -2.2, 24, 0.1, 2),
            (-5.6, 5.6, -1.4, 20, -0.3, 3),
            (1.7, -4.7, -3.15, 7, 2.5, 0),
            (5.8, 5.4, -2.4, 18, 3.3, 0),
        )
    ):
        q = np.array([cx, cy, cz]) + r.normal(0, 1, (n, 3)) * [0.85, 0.5, 0.3]
        yaw = a + r.normal(0, 0.22, n)
        K.scatter(
            "school%d" % k, school, q, np.stack([np.cos(yaw / 2), np.zeros(n), np.zeros(n), np.sin(yaw / 2)], 1), r.uniform(0.7, 1.15, n), np.full(n, kind)
        )
    herd(base, [("corallin", 0.25, -3.0, 16, 0.74, dict(yaw=0.45, twist=0.9, swim=1.0))], under=-3.05)
    herd(base, [("naloubi", 2.3, 2.6, 190, 0.85, dict(yaw=0.4, twist=0.7, swim=1.0))], under=-1.9)
    # Shafts of light: pale sheets that fade towards the bottom.
    b = K.Shader("Shaft")
    s = b.value("fade")
    shaft = b.finish(b.over(s * 0.2, b.clear(), b.light("#d9fff0", 1.0)), haze=False)
    for k, (x, y, w) in enumerate(
        ((-4.6, 3.0, 0.7), (-2.2, 5.0, 0.45), (0.9, 2.6, 0.6), (3.0, 6.0, 0.9), (5.4, 4.0, 0.5), (-7.0, 7.0, 1.0), (1.9, 8.0, 0.6), (-0.6, 8.6, 0.8))
    ):
        n = 12
        z, t = np.linspace(1.5, -4.2, n), np.linspace(0, 1, n)
        left, right = x + 1.5 * t - w * (0.5 + 0.35 * t), x + 1.5 * t + w * (0.5 + 0.35 * t)
        v = np.concatenate([np.stack([side, np.full(n, y), z], 1) for side in (left, (left + right) / 2, right)])
        i = np.arange(n - 1)
        quads = np.concatenate([np.stack([i + c, i + 1 + c, i + 1 + n + c, i + n + c], 1) for c in (0, n)])
        fade = np.concatenate([np.zeros(n), (1 - t) ** 1.2, np.zeros(n)])
        K.add_object("shaft%d" % k, K.make_mesh("shaft", v, quads=quads, attrs=dict(fade=fade), material=shaft)).visible_shadow = False
    iv, it = K.ico(2)
    q = np.array([1.35, -3.9, -2.9]) + r.uniform(-1, 1, (30, 3)) * [0.16, 0.16, 0.9]
    bubble = K.Shader("Bubble")
    glass = bubble.finish(bubble.over(0.35, bubble.clear(), bubble.light("#e9fffb", 0.9)), haze=False)
    K.scatter("bubbles", library("bubble", [K.make_mesh("b", iv * 0.03, it, material=glass)]), q, np.tile([1, 0, 0, 0], (30, 1)), r.uniform(0.5, 1.5, 30))
    air((-0.25, -0.15, 0.95), "#e2fff4", 4.6, "#9ff2e6", "#38b3bf", "#e6d9a8", ("#2fa9b8", 4.6, 0.062), fill=1.15, exposure=0.2, glow="#d8fff4")


def tundra():
    stand((0.0, -8.8, 1.55), (0.3, 0.0, 1.02), 31, 7.0, 6.6)
    m = stuff()
    pools = ((3.9, -1.9, 1.5), (-3.4, 3.4, 1.9), (2.4, 7.6, 2.6))

    def height(xy):
        x, y = xy[..., 0], xy[..., 1]
        h = 0.42 + (fbm(xy, 0.2, 3, 31) - 0.5) * 0.9 + (fbm(xy, 1.0, 2, 5) - 0.5) * 0.18
        for cx, cy, r in pools:
            h = h - 1.05 * smooth(r, r * 0.35, np.hypot(x - cx, (y - cy) * 1.25) + (fbm(xy, 0.8, 2, 9) - 0.5) * 0.9)
        return h + smooth(13.0, 32.0, y) * (4.0 + 17.0 * fbm(xy, 0.09, 4, 17) ** 1.6)

    base = W.Land(height, area=(-32, 32, -11, 40), step=0.17)

    def layers(xy):
        g = W.ground_layers(
            base,
            xy,
            beach=0.05,
            snow=0.0,
            rock_slope=0.9,
            palette=dict(
                grass="#8f9a4a",
                grass_light="#c2b052",
                meadow="#c9793f",
                grass_dark="#5c7a4c",
                sand="#8f7a55",
                sand_wet="#5f5038",
                sea_floor="#6f6a4a",
                sea_deep="#24484c",
            ),
        )
        red = smooth(0.48, 0.62, fbm(xy, 0.5, 3, 41)) * (g["h"] > 0.05)
        g["color"] = g["color"] + (np.array(K.col("#b4472f")) - g["color"]) * (red * 0.75)[:, None]
        white = (
            np.maximum(smooth(0.6, 0.66, fbm(xy, 0.42, 3, 77)), smooth(2.2, 3.4, g["h"] + (g["n2"] - 0.5) * 1.6))
            * smooth(0.95, 0.5, g["steep"])
            * (g["h"] > 0.12)
        )
        g["snow"] = white
        g["color"] = g["color"] + (np.array(K.col("#f2f8fb")) - g["color"]) * white[:, None]
        g["lush"] = g["lush"] * (1 - white)
        return g

    W.ground(base, layers)
    W.water(
        base,
        W.water_material(
            reach=1.1, shallow="#a9c9b4", middle="#4f8f92", deep="#1f5a68", abyss="#163f50", wave=0.25, laces=0.0, foam="#cfe0d8", edge_width=0.02
        ),
        step=0.1,
    )
    lichened = F.rock_material("LichenRock", "#5e6468", "#a7aba2", "#c2a582", moss="#b9a23c", moss_light="#e6cf6a", moss_amount=0.75)
    set_down(
        base,
        "rocks",
        stones(lichened),
        [
            (-2.75, -2.7, 1.35),
            (2.4, 0.9, 1.7, 1),
            (-5.9, 1.6, 2.0, 3),
            (1.75, -5.4, 0.62, 2),
            (5.8, 1.9, 1.9),
            (-1.2, 5.4, 1.6, 2),
            (7.6, 6.8, 2.6, 1),
            (-3.3, -5.0, 0.7, 3),
        ],
        lean=0.4,
    )
    crust = F.rock_material("CrustRock", "#6a7072", "#b3b5aa", "#c9ae8c", moss="#8d9f6a", moss_light="#e3e8bd", moss_amount=1.0)
    feed = [M.lichen(i, 1.0, [m["paint"], crust, crust]) for i in (1, 2)]
    set_down(base, "lichen_near", feed, [(-1.55, -4.75, 1.2), (1.35, -4.85, 1.1, 1), (-2.4, -4.0, 1.2, 1)])
    p = spots(1.0, 27, 4.0, 14)
    sow(base, "lichen", feed, W.keep(p, 0.16 * layers(p)["lush"], 4), 5, (0.9, 1.5))
    low = [
        F.bush(6, 0.42, [m["willow"]], leaf=0.09),
        F.bush(8, 0.36, [m["heath"]], leaf=0.07),
        F.bush(9, 0.4, [m["willow"]], leaf=0.085),
        F.bush(10, 0.34, [F.leaf_material("L_moss", "#5f6b2a", "#a3a83c", "#dfd76a")], leaf=0.06),
    ]
    p = spots(0.78, 11, 1.8, 24)
    g = layers(p)
    p = W.keep(p, 0.62 * g["lush"] * (g["h"] > 0.14) * smooth(0.36, 0.54, fbm(p, 0.4, 2, 12)), 4)
    sow(base, "low", low, p[np.hypot(*(p - [0.4, -3.3]).T) > 1.15], 6, (0.65, 1.25), wide=(1.0, 1.5))
    pines = [F.conifer(i, 3.9, 0.56, 14, [m["conifer"], m["pine"]], needle=0.2) for i in (2, 5)]
    set_down(
        base,
        "pines",
        pines,
        [
            (-6.8, 5.2, 1.5),
            (-4.6, 8.4, 1.3, 1),
            (6.4, 9.4, 1.5),
            (9.4, 6.4, 1.6, 1),
            (-9.4, 9.6, 1.7),
            (0.4, 12.4, 1.3, 1),
            (4.0, 13.6, 1.4),
            (-7.0, 13.6, 1.5, 1),
            (12.4, 13.0, 1.7),
            (-2.6, 15.6, 1.4),
        ],
        lean=0.05,
    )
    set_down(base, "snag", [M.dead_tree(4, materials=[m["paint"], None, m["silver"]])], [(4.9, 4.4, 1.15)], lean=0.1)
    meadow(base, layers, (0.14, 0.18, 0.11, 0.24), tip="#ead27a", chance=0.95)
    drifts(base, layers, [("cotton", "#ffffff"), ("bell", "#b58cf0"), ("cotton", "#ffffff"), ("daisy", "#fff3c9")], share=0.32, size=(1.0, 1.5), patch=0.7)
    herd(
        base,
        [
            ("mousselin", 0.7, -3.3, -40, 0.7, dict(yaw=0.35, alert=0.4)),
            ("mousselin", -0.55, -3.7, -20, 0.38, dict(yaw=0.35, alert=0.4)),
            ("mousselin", -0.8, 0.2, 25, 0.66, dict(graze=1.0)),
            ("mousselin", 0.9, 3.6, 190, 0.66, dict(yaw=0.35, alert=0.4)),
            ("mousselin", -1.6, 7.4, 10, 0.66, dict(graze=1.0)),
        ],
    )
    clouds([(-16, 58, 15.0, 1.6), (8, 62, 17.5, 1.9), (26, 60, 14.0, 1.5)], shade="#d9d9e6")
    air((-0.72, -0.3, 0.44), "#ffe0ba", 5.4, "#5fa9da", "#fbe6d2", "#9a8f5c", ("#e3e6ea", 15, 0.017), exposure=0.12, glow="#ffcf96")


def ice():
    stand((0.0, -8.8, 1.7), (0.35, 0.0, 1.16), 30, 7.0, 6.6)
    m = stuff()

    def shore(xy):
        x, y = xy[..., 0], xy[..., 1]
        return 2.9 - 0.95 * x + 0.2 * (y - 1.0) + (fbm(xy, 0.4, 3, 15) - 0.5) * 2.4

    def height(xy):
        s = shore(xy)
        snow = (
            0.18
            + 0.28 * smooth(0, 0.35, s)
            + (fbm(xy, 0.22, 3, 3) - 0.35) * 1.1 * smooth(0.2, 2.4, s)
            + smooth(12.0, 32.0, xy[..., 1]) * 5.0 * fbm(xy, 0.1, 4, 8) ** 1.3
        )
        return np.where(s > 0, snow, -1.9 * (1 - np.exp(np.minimum(s, 0) * 0.8)))

    base = W.Land(height, area=(-32, 32, -11, 38), step=0.17)

    def layers(xy):
        g = W.ground_layers(base, xy, beach=0.02, palette=dict(sea_floor="#a9cfd6", sea_deep="#3f8fa8", sand="#e6f5fb", sand_wet="#bfe3f0"))
        on, blue = smooth(-0.02, 0.05, g["h"]), smooth(0.5, 0.72, fbm(xy, 0.4, 3, 6)) * 0.55
        snow = np.array(K.col("#f3f9fd")) + (np.array(K.col("#a3d8ee")) - K.col("#f3f9fd")) * np.maximum(blue, smooth(0.6, 1.3, g["steep"]) * 0.8)[:, None]
        g["color"] = g["color"] + (snow - g["color"]) * on[:, None]
        g.update(snow=on, rock=g["rock"] * 0, trail=g["trail"] * 0, sand=g["sand"] * 0, lush=g["lush"] * 0, wet=g["wet"] * 0)
        return g

    W.ground(base, layers)
    W.water(base, W.water_material(reach=1.6, shallow="#c8f3f2", middle="#4fc6cf", deep="#12839e", abyss="#0a567c", ice=0.55), step=0.11)
    block = M.ice_material(haze=True)
    towers = [
        M.shard(1, 2.5, 0.62, block),
        F.rock(32, 0.9, [block], stretch=(1.5, 1.0, 0.9), sink=0.15, planes=9, bevel=0.03),
        M.shard(4, 1.35, 0.42, block),
        M.shard(7, 2.0, 0.55, block),
    ]
    set_down(
        base,
        "seracs",
        towers,
        [
            (-4.5, 1.6, 1.5),
            (-6.4, 4.4, 1.9, 3),
            (-3.2, 5.4, 1.4, 2),
            (-5.6, 8.0, 2.3),
            (-1.0, 9.6, 2.0, 1),
            (2.2, 11.4, 2.3),
            (-9.6, 6.6, 2.4, 3),
            (-10.8, 12.6, 3.2),
            (-5.0, 14.6, 3.0, 3),
            (5.4, 16.4, 3.0),
            (0.6, 18.4, 3.4, 3),
            (-15.0, 18.0, 4.0),
            (9.8, 20.0, 3.6, 3),
            (-3.9, -1.0, 1.0, 1),
            (-4.9, -2.6, 1.2, 2),
        ],
        lean=0.0,
    )
    bergs = [F.rock(34, 0.6, [block], stretch=(1.3, 1.0, 1.0), sink=0.35), F.rock(37, 0.7, [block], stretch=(1.6, 1.0, 1.3), sink=0.3, planes=10, bevel=0.03)]
    set_down(base, "bergs", bergs, [(4.9, 0.8, 1.0), (6.7, 4.0, 1.7, 1), (4.6, -3.0, 0.62), (9.8, 8.0, 2.4, 1), (7.0, -0.4, 0.9), (5.4, 7.2, 1.2)], water=True)
    set_down(
        base,
        "blocks",
        [F.rock(40 + i, 0.3, [block], stretch=(1.4, 1.0, 0.8), planes=8, bevel=0.02) for i in range(3)],
        [(-2.2, -5.4, 0.8), (1.9, -5.9, 0.55, 1), (-1.4, -2.3, 0.8, 2), (2.6, -4.6, 0.7), (-2.6, 1.4, 1.2, 1), (1.6, 3.0, 1.0, 2), (0.2, 5.6, 1.4)],
        lean=0.6,
    )
    # Dark rocks that come through: the only place where something grows.
    crust = F.rock_material("CrustRock", "#4f565a", "#8d918c", "#a98f72", moss="#8d9f6a", moss_light="#e3e8bd", moss_amount=0.95)
    set_down(base, "rocks", stones(crust), [(-2.95, -3.9, 0.95), (-3.7, -4.6, 1.2, 1), (3.0, 1.6, 1.0, 3)], lean=0.4)
    set_down(base, "lichen", [M.lichen(1, 1.0, [m["paint"], crust, crust])], [(-1.95, -4.3, 1.05), (-2.7, -5.2, 0.9), (2.4, 0.9, 1.0)])
    herd(
        base,
        [
            ("nivelou", 0.75, -2.9, -42, 0.7, dict(yaw=0.4, alert=0.3)),
            ("nivelou", -0.6, -3.5, -20, 0.37, dict(yaw=0.4, alert=0.3)),
            ("nivelou", -1.2, 1.0, 18, 0.68, dict(yaw=0.4, alert=0.3)),
            ("nivelou", 0.9, 4.4, 195, 0.68, dict(yaw=0.4, alert=0.3)),
        ],
    )
    clouds([(-12, 58, 14.0, 1.3), (18, 60, 16.0, 1.5)], shade="#c9d9ea")
    air((-0.72, -0.12, 0.42), "#ffe9d0", 4.6, "#4f9fd8", "#e6f1f6", "#cfe2ec", ("#d6e8f2", 13, 0.02), exposure=-0.04, glow="#ffe0b8")


def mountain():
    stand((0.0, -8.8, 1.62), (0.2, 0.0, 1.62), 29, 7.0, 6.6)
    m = stuff()
    peaks = ((-9.5, 17.0, 10.0, 8.8), (9.6, 20.0, 11.5, 9.4), (0.4, 31.0, 13.0, 11.0), (-21.0, 26.0, 13.0, 11.0), (22.0, 28.0, 12.0, 11.0))

    def height(xy):
        x, y = xy[..., 0], xy[..., 1]
        rough = (fbm(xy, 0.28, 5, 8) - 0.5) * 5.2
        h = 0.4 + (fbm(xy, 0.2, 3, 6) - 0.5) * 0.8 + (fbm(xy, 1.1, 2, 4) - 0.5) * 0.12
        for cx, cy, top, r in peaks:
            h = h + top * smooth(r, 0.0, np.hypot(x - cx, y - cy) + rough) ** 1.35
        crag = 1 - np.abs(fbm(xy, 0.5, 4, 3) - 0.5) * 3.4
        h = h + np.maximum(crag, 0) ** 1.5 * smooth(1.4, 4.0, h) * 1.1
        h = h - 1.35 * smooth(3.0, 1.0, np.hypot(x - 3.4, (y - 5.2) * 1.2) + (fbm(xy, 0.6, 2, 5) - 0.5) * 1.0)  # a tarn
        # A ledge above the meadow.
        return h + 1.05 * smooth(1.75, 1.05, np.hypot(x + 3.2, y + 0.4) + (fbm(xy, 1.0, 2, 19) - 0.5) * 0.7)

    base = W.Land(height, area=(-32, 32, -11, 42), step=0.16)

    def layers(xy):
        g = W.ground_layers(
            base,
            xy,
            beach=0.04,
            rock_slope=0.72,
            palette=dict(rock="#8e8f92", grass="#69a844", sand="#a9a593", sand_wet="#7d7a6a", sea_floor="#8fa08c", sea_deep="#1f6f73"),
        )
        h = g["h"]
        g["color"] = g["color"] * (1 + 0.1 * np.sin(h * 5 + fbm(xy, 0.6, 2, 9) * 5) * g["rock"])[:, None]
        white = smooth(4.2, 5.8, h + (g["n2"] - 0.5) * 2.6) * smooth(3.2, 1.5, g["steep"])
        g["snow"] = white
        g["rock"] = g["rock"] * (1 - white)
        g["color"] = g["color"] + (np.array(K.col("#f4f9fc")) - g["color"]) * white[:, None]
        g["lush"] = g["lush"] * (1 - white) * smooth(4.0, 2.4, h)
        return g

    W.ground(base, layers)
    W.water(base, W.water_material(reach=1.2, wave=0.25, laces=0.0, edge_width=0.03), step=0.1)
    grey = F.rock_material("Grey", "#5c6065", "#a9aaa8", "#b6a48e", moss_amount=0.6)
    set_down(
        base,
        "rocks",
        stones(grey),
        [
            (3.1, -3.4, 1.15),
            (-1.6, -4.9, 0.7, 2),
            (4.9, -0.6, 1.9, 1),
            (1.7, 1.6, 1.2, 3),
            (-5.6, -2.6, 1.7),
            (6.2, 3.8, 2.0, 3),
            (1.2, 3.4, 0.8, 2),
            (2.2, -5.9, 0.5, 3),
            (-0.9, 7.0, 1.8, 1),
        ],
        lean=0.4,
    )
    p = spots(1.05, 5, 9.0, 34)
    g = layers(p)
    p = W.keep(p, 0.75 * (g["steep"] < 1.1) * (g["h"] < 3.6) * (g["h"] > 0.3) * smooth(0.44, 0.58, fbm(p, 0.22, 2, 13)) * (np.abs(p[:, 0] - 1.8) > 2.2), 4)
    sow(base, "pines", [F.conifer(i, 2.6, 0.7, 10, [m["conifer"], m["pine"]], needle=0.21) for i in (2, 5)], p, 5, (1.0, 1.7), lean=0.05)
    set_down(
        base,
        "pines_near",
        [F.conifer(i, 3.0, 0.8, 11, [m["conifer"], m["pine"]], needle=0.22) for i in (2, 5)],
        [(-6.0, 1.9, 1.5), (-7.4, 3.6, 1.7, 1), (7.4, 1.4, 1.6), (6.6, 6.6, 1.5, 1), (-4.6, 5.0, 1.4)],
        lean=0.0,
    )
    set_down(base, "snag", [M.dead_tree(6, materials=[m["paint"], None, m["silver"]])], [(5.6, 1.6, 1.1)], lean=0.1)
    low = [F.bush(8, 0.36, [m["heath"]], leaf=0.07), F.bush(9, 0.4, [m["bush"]], leaf=0.085)]
    p = spots(1.0, 15, 2.6, 15)
    g = layers(p)
    sow(base, "heath", low, W.keep(p, 0.2 * g["lush"], 4), 6, (0.7, 1.2), wide=(1.0, 1.4))
    p = spots(0.52, 71, 0.6, 9)
    small = [
        M.tiny_flowers(1, "#3f6ff0", materials=[m["paint"]]),
        M.tiny_flowers(2, "#ffffff", materials=[m["paint"]]),
        M.tiny_flowers(3, "#ff8ab8", materials=[m["paint"]]),
        M.clover(1, [m["paint"]]),
    ]
    sow(base, "carpet", small, W.keep(p, 0.45 * layers(p)["lush"], 6), 7, (0.8, 1.3))
    p = spots(0.36, 23, 1.0, 12)
    g = layers(p)
    sow(
        base,
        "pebbles",
        [F.rock(20 + i, 0.07, [m["pebble"]], stretch=(1.3, 1, 0.6), detail=2) for i in range(4)],
        W.keep(p, 0.12 + 0.3 * g["rock"], 3),
        5,
        (0.4, 1.7),
    )
    meadow(base, layers, (0.14, 0.18, 0.11, 0.24))
    drifts(base, layers, [("bell", "#4f7df0"), ("daisy", "#ffffff"), ("poppy", "#ffb02e"), ("spike", "#c46be0")], share=0.45, size=(0.9, 1.35), patch=0.55)
    herd(
        base,
        [
            ("cabrel", -3.05, -0.55, -30, 0.7, dict(yaw=0.4, alert=0.5)),
            ("cabrel", 1.05, -3.2, -40, 0.7, dict(yaw=0.4, alert=0.5)),
            ("cabrel", 0.0, -4.1, -20, 0.37, dict(yaw=0.4, alert=0.5)),
            ("cabrel", 1.4, -0.4, 165, 0.66, dict(graze=1.0)),
        ],
    )
    clouds([(-15, 44, 8.0, 1.1), (6, 50, 9.5, 1.3), (20, 46, 11.0, 1.2), (-4, 60, 17.0, 1.6)])
    air((-0.6, -0.4, 0.68), "#fff2da", 4.8, "#2f93d4", "#d6eef4", "#86a860", ("#cbe4f0", 18, 0.012), exposure=0.08)


BIOMES = dict(forest=forest, plain=plain, desert=desert, coast=coast, ocean=ocean, tundra=tundra, ice=ice, mountain=mountain)
started = time.time()
K.wipe()
BIOMES[BIOME]()
built = time.time() - started
if SAVE:
    K.save(SAVE)
if OUT:
    K.render(OUT)
result = dict(biome=BIOME, build=round(built, 1), total=round(time.time() - started, 1))
