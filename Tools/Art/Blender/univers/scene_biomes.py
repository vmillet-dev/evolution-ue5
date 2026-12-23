"""The eight biomes of the game, one hexagonal cell each, cut out of the planet with the ground under it.

Runs inside Blender (mcp_run.py scene_biomes.py BIOME=forest OUT=...): ocean, coast, plain, forest, desert, tundra, ice, mountain.
BIOME=all SAVE=file.blend: the eight cells in one file, a scene each.
The background is transparent: the tile stands on any page.
"""

import importlib
import math
import os
import sys
import tempfile
import time

sys.path.insert(0, globals().get("HERE") or os.path.dirname(os.path.abspath(__file__)))
import numpy as np

import evo_kit as K
import evo_animals as A
import evo_flora as F
import evo_world as W

for module in (K, F, W, A):
    importlib.reload(module)
from evo_kit import TAU, fbm, smooth, unit

import bpy

G = globals()
BIOME, OUT, SAVE = G.get("BIOME", "forest"), G.get("OUT"), G.get("SAVE")
WIDTH, HEIGHT, SAMPLES, STEP = G.get("WIDTH", 900), G.get("HEIGHT", 760), G.get("SAMPLES", 14), G.get("STEP", 0.045)
SIZE = 4.6  # from the centre to a corner
APOTHEM = SIZE * math.cos(math.pi / 6)
EDGES = np.array([[math.cos(a), math.sin(a)] for a in np.radians(np.arange(6) * 60 + 30)])


def rim(xy):
    """Distance to the edge of the cell (positive inside)."""
    return APOTHEM - (np.asarray(xy, float) @ EDGES.T).max(-1)


def lattice(n=84):
    """Points and triangles of a hexagon, and its outline in order."""
    corners = np.array([[math.cos(a), math.sin(a)] for a in np.radians(np.arange(6) * 60)]) * SIZE
    pts, index = [np.zeros((1, 2))], [np.zeros(1, int)]
    count = 1
    for r in range(1, n + 1):
        ring = np.concatenate([corners[k] * r / n + (corners[(k + 1) % 6] - corners[k]) * np.arange(r)[:, None] / n for k in range(6)])
        pts.append(ring)
        index.append(count + np.arange(6 * r))
        count += 6 * r
    tris = []
    for r in range(1, n + 1):
        a, b = index[r - 1], index[r]
        for k in range(6):
            for j in range(r):
                o0, o1 = b[k * r + j], b[(k * r + j + 1) % (6 * r)]
                i0 = a[(k * (r - 1) + j) % max(1, 6 * (r - 1))]
                tris.append((o0, o1, i0))
                if j < r - 1:
                    tris.append((i0, o1, a[(k * (r - 1) + j + 1) % (6 * (r - 1))]))
    return np.concatenate(pts), np.array(tris), index[-1]


def spots(gap, seed, margin=0.2):
    p = W.spots((-SIZE, SIZE, -SIZE, SIZE), gap, seed)
    return p[rim(p) > margin]


def library(name, meshes):
    return K.library(name, [bpy.data.objects.new("m", m) for m in meshes])


def wall_material(kind):
    b = K.Shader("EVO_Wall")
    p = b.position()
    c = b.attr("paint")
    fine, mid = b.noise(p, 9.0, detail=4.0, rough=0.7), b.noise(b.scale(p, (1.0, 1.0, 2.6)), 1.7, detail=3.0)
    c = b.hsv(c, v=0.72 + fine * 0.34 + mid * 0.22)
    if kind == "ice":
        return b.finish(b.surface(c, rough=0.2, spec=0.5, coat=0.4, soft=0.35, soft_radius=(0.1, 0.25, 0.4), normal=b.bump(mid, 0.4, 0.08)), haze=False)
    pebble = b.cells(p, 3.4)
    who = b.xyz(b.cells(p, 3.4, out="Color"))
    stone = b.smooth(0.3, 0.24, pebble) * b.smooth(0.74, 0.82, who[0])
    c = b.blend(stone, c, b.blend(who[1], "#75695d", "#a99c8a"))
    return b.finish(b.surface(c, rough=0.92, spec=0.2, normal=b.bump(fine * 0.5 + stone * 0.9 + mid * 0.5, 0.6, 0.06)), haze=False)


def side_material():
    """Water cut like glass: clear at the top, deep below."""
    b = K.Shader("EVO_WaterSide")
    t = b.value("down")
    c = b.ramp(t, [(0.0, "#8ff0dc"), (0.35, "#2fc3b4"), (1.0, "#0a6f86")])
    veil = b.lerp(t, 0.06, 0.34)
    line = b.smooth(0.03, 0.0, t)
    geo = b.node("ShaderNodeNewGeometry")
    back = K.Sock(b, geo.outputs["Backfacing"])
    s = b.over(veil, b.clear(b.blend(t, "#e9fffb", "#7fd8d6")), b.light(c, 0.85))
    s = b.over(line * 0.8, s, b.light("#f4fffb", 0.9))
    s = b.over(b.facing(0.12) * 0.25, s, b.glossy("#dff7f5", 0.05))
    s = b.over(back, s, b.clear())
    return b.finish(b.over(b.ray("Is Shadow Ray"), s, b.clear()), haze=False)


def terrain(height, colors, layers=("#5b4130", "#7d5c40", "#9b7450", "#6b5a4d"), fringe=0.1, floor=-1.7, wall="soil", water=None, material=None):
    """The cell: its ground, the cut under it and, where it lies under water, the water with its sides."""
    land = W.Land(height, radius=1e7)
    xy, tris, edge = lattice()
    h = height(xy)
    g = colors(xy)
    attrs = {k: g.get(k, np.zeros(len(xy))) for k in ("sand", "rock", "trail", "wet", "depth", "snow")}
    K.add_object("ground", K.make_mesh("ground", land.at(xy), tris, attrs=dict(attrs, paint=g["color"]), material=material or W.ground_material()))
    top, n = h[edge], len(edge)
    rows = 26
    s = np.linspace(0, 1, rows)
    z = top[None] + (floor - top)[None] * s[:, None]
    ring = np.repeat(xy[edge][None], rows, 0)
    ragged = (fbm(np.concatenate([ring, z[..., None]], -1).reshape(-1, 3), 1.6, 3, 5).reshape(rows, n) - 0.5) * 0.22 * np.minimum(1, s * 5)[:, None]
    ring = ring * (1 - 0.1 * s[:, None, None] ** 2 + ragged[..., None] / SIZE)
    v = np.concatenate([ring, z[..., None]], -1).reshape(-1, 3)
    down = (top[None] - z).reshape(-1)
    c = [np.array(K.col(x)) for x in layers]
    bend = down + (fbm(v, 0.8, 3, 9) - 0.5) * 0.5
    paint = c[0] + (c[1] - c[0]) * smooth(0.2, 0.5, bend)[:, None]
    paint = paint + (c[2] - paint) * (smooth(0.75, 0.95, bend) * smooth(1.35, 1.1, bend))[:, None]
    paint = paint + (c[3] - paint) * smooth(1.2, 1.5, bend)[:, None]
    lip = smooth(fringe, fringe * 0.3, down + (K.noise(v, 7.0, 3) - 0.5) * fringe)
    paint = paint + (np.tile(g["color"][edge] * 0.8, (rows, 1)) - paint) * lip[:, None]
    i, j = np.meshgrid(np.arange(rows - 1), np.arange(n), indexing="ij")
    a, b = i * n + j, i * n + (j + 1) % n
    t = np.concatenate([np.stack([a, a + n, b + n], -1).reshape(-1, 3), np.stack([a, b + n, b], -1).reshape(-1, 3)])
    K.add_object("wall", K.make_mesh("wall", v, t, attrs=dict(paint=paint), material=wall_material(wall)))
    if water is not None:
        keep = tris[(h[tris] < 0.1).any(1)]
        used, index = np.unique(keep, return_inverse=True)
        K.add_object("water", K.make_mesh("water", land.on_water(xy[used]), index.reshape(-1, 3), attrs=dict(depth=np.maximum(-h[used], 0)), material=water))
        low = np.minimum(top, 0)
        rows = 12
        s = np.linspace(0, 1, rows)
        z = low[None] * s[:, None]
        ring = np.repeat(xy[edge][None], rows, 0) * 1.001
        v = np.concatenate([ring, z[..., None]], -1).reshape(-1, 3)
        i, j = np.meshgrid(np.arange(rows - 1), np.arange(n), indexing="ij")
        a, b = i * n + j, i * n + (j + 1) % n
        ok = ((low[j] < -0.01) | (low[(j + 1) % n] < -0.01)).ravel()
        t = np.concatenate([np.stack([a, a + n, b + n], -1).reshape(-1, 3)[ok], np.stack([a, b + n, b], -1).reshape(-1, 3)[ok]])
        K.add_object("water_side", K.make_mesh("water_side", v, t, attrs=dict(down=np.clip(-v[:, 2] / max(2.4, -low.min()), 0, 1)), material=side_material()))
    return land


def animal(land, name, x, y, heading, size=0.44, pose=None, under=None, tilt=0.6):
    root = A.tile(name, A.SPECIES[name], pose, CACHE, step=STEP)
    at = np.array([[x, y]])
    root.location = land.at(at)[0] if under is None else np.array([x, y, under])
    root.rotation_mode = "QUATERNION"
    root.rotation_quaternion = K.quats(land.normal(at, tilt if under is None else 0.0), np.array([math.radians(heading)]))[0]
    root.scale = (size,) * 3
    return root


def grass(land, colors, gap=0.12, seed=1, size=(0.75, 1.2), chance=1.0, tip="#c6dd5a", heights=(0.17, 0.21, 0.14, 0.29), snow=0.0, margin=0.04):
    blades = F.grass_material(tip=tip, snow=snow)
    source = library("tuft", [F.grass_clump(i + 1, 15, h, 0.085, 0.019, [blades], 0.4) for i, h in enumerate(heights)])
    p = spots(gap, seed, margin)
    g = colors(p)
    ok = np.random.default_rng(seed).uniform(0, 1, len(p)) < np.clip(g["lush"] * 1.25, 0, 1) * chance * (g["h"] > 0.05)
    W.place(land, "grass", source, p[ok], len(heights), seed, size, wide=(0.95, 1.35), ground=g["color"][ok])


def flowers(land, colors, kinds, gap=0.2, seed=2, share=0.5, size=(0.9, 1.35)):
    paint = bpy.data.materials.get("Paint") or F.plain_material("Paint", light_through=0.25, vary=0.05)
    source = library("bloom", [F.flower(k, i + 1, c, [paint]) for i, (k, c) in enumerate(kinds)])
    p = spots(gap, seed, 0.12)
    g = colors(p)
    kind = np.clip((smooth(0.25, 0.75, fbm(p, 0.4, 2, seed + 5)) * len(kinds)).astype(int), 0, len(kinds) - 1)
    mixed = np.random.default_rng(seed + 2).uniform(0, 1, len(p)) < 0.3
    kind = np.where(mixed, np.random.default_rng(seed + 3).integers(0, len(kinds), len(p)), kind)
    ok = np.random.default_rng(seed + 1).uniform(0, 1, len(p)) < share * g["lush"] * smooth(0.42, 0.6, fbm(p, 0.7, 2, seed + 8)) * (g["h"] > 0.08)
    W.place(land, "flowers", source, p[ok], len(kinds), seed, size, pick=kind[ok])


def stones(land, places, material, seed=3, shapes=((1.25, 1.0, 0.85), (1.0, 0.9, 1.2), (1.5, 1.0, 0.6)), radius=0.42):
    source = library("rock", [F.rock(i + 1, radius, [material], stretch=s, group=1 + (i % 2) * 2) for i, s in enumerate(shapes)])
    xy = np.array([p[:2] for p in places], float)
    W.place(land, "rocks", source, xy, len(shapes), seed, np.array([p[2] for p in places], float), lean=0.4, pick=np.arange(len(xy)) % len(shapes))


# ------------------------------------------------------------------ the biomes
def forest():
    height = lambda xy: 0.32 + (fbm(xy, 0.35, 3, 2) - 0.5) * 0.7 + (fbm(xy, 1.6, 2, 4) - 0.5) * 0.1
    trees = [
        ("broad", -2.3, 1.4, 1.0),
        ("conifer", 0.6, 2.7, 1.12),
        ("broad", 2.5, 1.5, 0.95),
        ("conifer", -0.7, 3.2, 0.95),
        ("birch", -3.1, -0.5, 0.92),
        ("blossom", 3.05, -0.55, 0.82),
        ("conifer", -2.2, 3.1, 0.9),
        ("birch", 1.7, 3.1, 0.9),
    ]
    where = (np.array([t[1:3] for t in trees]), np.array([1.3 * t[3] for t in trees]))
    colors = lambda xy: W.ground_layers(land0, xy, trees=where, path=[(-0.6, -4.6), (0.3, -2.2), (0.1, 0.3), (0.9, 4.2)], beach=0.01)
    land0 = W.Land(height, radius=1e7)
    land = terrain(height, colors)
    bark, pine = F.bark_material("Bark", "#4a3222", "#8d6a48"), F.bark_material("BarkPine", "#4b2f24", "#8a5b41", moss_amount=0.4)
    pale = F.bark_material("BarkBirch", "#cfcabb", "#f4f0e4", moss_amount=0.25, marks="#2c2a28", streak=4)
    leaf = {
        k: F.leaf_material("L" + k, *c)
        for k, c in dict(
            broad=("#1c5a3c", "#4f9f35", "#b7db4c"),
            conifer=("#123f3b", "#2f7a53", "#86bf62"),
            birch=("#3d7a35", "#8cbf3d", "#dbe667"),
            blossom=("#a8456f", "#f08db2", "#ffd9e4"),
        ).items()
    }
    models = dict(
        broad=[F.broad_tree(i, 3.1, 1.15, materials=[leaf["broad"], bark]) for i in (1, 7)],
        conifer=[F.conifer(i, 3.6, 0.95, materials=[leaf["conifer"], pine]) for i in (2, 5)],
        birch=[F.birch(3, 3.3, materials=[leaf["birch"], pale])],
        blossom=[F.broad_tree(4, 2.9, 1.1, 6, 0.19, 0.12, materials=[leaf["blossom"], bark])],
    )
    for k, m in models.items():
        mine = [t for t in trees if t[0] == k]
        W.place(land, k, library(k, m), [t[1:3] for t in mine], len(m), 4, np.array([t[3] for t in mine]), lean=0.1, sink=0.04)
    leafy = F.leaf_material("LFern", "#235f35", "#5aa23a", "#b4d858")
    p = spots(0.62, 31, 0.3)
    g = colors(p)
    W.place(
        land,
        "ferns",
        library("fern", [F.fern(i, materials=[leafy]) for i in (1, 2)]),
        W.keep(p, 0.7 * smooth(0.2, 0.7, g["shade"]) * (g["trail"] < 0.1), 7),
        2,
        8,
        (0.65, 1.1),
    )
    solid = F.plain_material("Solid", rough=0.5)
    p = spots(0.5, 41, 0.3)
    g = colors(p)
    W.place(
        land,
        "caps",
        library("cap", [F.mushroom(1, "#d8432f", [solid]), F.mushroom(2, "#e39a3b", [solid], spots=False)]),
        W.keep(p, 0.3 * smooth(0.2, 0.6, g["shade"]) * (g["trail"] < 0.1), 9),
        2,
        4,
        (1.2, 2.4),
    )
    W.place(
        land,
        "log",
        library("log", [F.dead_log(1, 1.5, 0.15, [F.bark_material("BarkLog", "#4a3627", "#8f7050", moss_amount=0.9, foot=0.0, along=0), solid])]),
        [(-1.75, -1.75)],
        1,
        3,
        (1.0, 1.01),
        turn=[0.5],
        lean=1.0,
    )
    stones(land, [(1.9, -1.9, 1.0), (-3.5, 1.4, 0.7), (2.4, -2.5, 0.6)], F.rock_material())
    grass(land, colors, 0.125, chance=0.85)
    flowers(land, colors, [("bell", "#6d8df5"), ("daisy", "#ffffff"), ("spike", "#b06be0")], share=0.4)
    animal(land, "volanel", 0.55, -0.75, -55, 0.55, dict(yaw=0.5, alert=0.4))
    animal(land, "pimulis", 1.0, 1.0, -130, 0.42, dict(yaw=0.3))


def plain():
    height = lambda xy: 0.3 + (fbm(xy, 0.3, 3, 12) - 0.5) * 1.1 + 0.3 * smooth(3.5, 0.5, np.hypot(xy[..., 0] + 1.8, xy[..., 1] - 1.6))
    land0 = W.Land(height, radius=1e7)
    colors = lambda xy: W.ground_layers(
        land0, xy, path=[(4.4, -1.6), (1.8, -1.4), (-0.5, -0.6), (-2.6, -2.4), (-4.0, -2.9)], beach=0.01, palette=dict(meadow="#d9dc62")
    )
    land = terrain(height, colors, layers=("#64452f", "#8a6442", "#b08a5a", "#7a6552"))
    bark = F.bark_material("Bark", "#4a3222", "#8d6a48")
    crown = F.leaf_material("LFlat", "#2f6b34", "#7fb23c", "#dbe35a")
    W.place(
        land,
        "tree",
        library("flat", [F.broad_tree(12, 3.3, 1.75, 8, 0.2, 0.15, materials=[crown, bark], flat=0.85, squash=0.42, crown_at=0.86)]),
        [(-1.8, 1.7)],
        1,
        3,
        (1.0, 1.01),
        lean=0.0,
        sink=0.05,
    )
    bush = F.leaf_material("LBush", "#246a3c", "#63ad3c", "#c8e05c")
    paint = F.plain_material("Paint", light_through=0.25, vary=0.05)
    W.place(
        land,
        "bushes",
        library(
            "bush", [F.bush(2, 0.5, [bush, None, paint], flowers=26), F.bush(3, 0.6, [bush, None, paint], flowers=30, flower_colors=("#fff3d6", "#ffe08a"))]
        ),
        [(2.7, 1.9), (-3.2, 0.2), (0.6, 3.1), (3.4, 0.4)],
        2,
        5,
        (0.8, 1.2),
    )
    stones(land, [(2.1, 2.6, 0.9), (-2.9, -0.9, 0.55)], F.rock_material())
    grass(land, colors, 0.115, heights=(0.2, 0.26, 0.17, 0.38))
    flowers(
        land,
        colors,
        [
            ("poppy", "#f0452f"),
            ("daisy", "#ffffff"),
            ("spike", "#7a5be0"),
            ("tulip", "#f7b733"),
            ("bell", "#4f8df0"),
            ("spike", "#e05aa8"),
            ("umbel", "#ffffff"),
        ],
        0.19,
        share=0.55,
    )
    animal(land, "soloudor", 0.75, -0.5, -35, 0.46, dict(yaw=0.4, alert=0.5))
    animal(land, "soloudor", 1.9, 0.85, 160, 0.45, dict(graze=1.0))
    animal(land, "soloudor", -0.55, -1.55, -10, 0.25, dict(yaw=0.4, alert=0.5))


def desert():
    def height(xy):
        w = xy[..., 0] * 0.55 + xy[..., 1] * 0.8 + 0.9 * np.sin(xy[..., 0] * 0.5 + 1)
        ridge = np.abs(((w * 0.32 + 0.22) % 1.0) - 0.62)
        return 0.35 + 0.95 * smooth(0.62, 0.0, ridge) * smooth(5.0, 1.5, np.hypot(xy[..., 0] + 1.2, xy[..., 1] - 1.4)) + (fbm(xy, 0.5, 2, 3) - 0.5) * 0.25

    land0 = W.Land(height, radius=1e7)

    def colors(xy):
        g = W.ground_layers(land0, xy, beach=9.0, palette=dict(sand="#f2c988", sand_wet="#e3b06c"))
        n = fbm(xy, 0.6, 3, 7)
        g["color"] = g["color"] + (np.array(K.col("#e08f56")) - g["color"]) * (smooth(0.45, 0.72, n) * 0.55)[:, None]
        g["lush"] = smooth(0.6, 0.72, fbm(xy, 0.55, 2, 21)) * 0.5
        return g

    land = terrain(height, colors, layers=("#d99b5c", "#e8b878", "#b96a42", "#8f4f38"), fringe=0.2)
    red = F.rock_material("RedRock", "#a24a2c", "#e08a52", "#f2b877", moss_amount=0.0, strata=1.3)
    parts = [F.mesa(3, 2.9, 0.62, [red], 0.62), F.mesa(5, 1.55, 0.78, [red], 0.8), F.mesa(8, 0.75, 0.6, [red], 0.9)]
    W.place(
        land,
        "mesa",
        library("mesa", parts),
        [(-2.15, 2.3), (-0.75, 2.75), (-3.2, 1.2), (2.9, 1.9), (0.5, 3.2)],
        3,
        5,
        np.array([1.0, 0.95, 1.0, 1.0, 0.8]),
        lean=0.0,
        pick=np.array([0, 1, 2, 2, 2]),
    )
    spiny = F.plain_material("Spiny", rough=0.55)
    W.place(
        land,
        "cacti",
        library("cactus", [F.cactus(1, [spiny]), F.cactus(2, [spiny]), F.pear_cactus(3, [spiny])]),
        [(2.3, 0.6), (-1.5, -0.4), (0.9, 2.2), (3.1, -0.7), (-2.9, -1.3), (1.5, -2.6)],
        3,
        6,
        np.array([1.05, 0.7, 0.8, 1.2, 1.15, 0.95]),
        lean=0.1,
        pick=np.array([0, 1, 1, 2, 2, 2]),
    )
    dry = F.leaf_material("Dry", "#7a5a2e", "#c9a24a", "#f0dc8a")
    W.place(
        land,
        "shrub",
        library("shrub", [F.bush(4, 0.42, [dry], leaf=0.09, clumps=4, density=0.6)]),
        [(0.1, -2.9), (-3.4, -0.2), (1.9, 1.7), (3.3, 0.9)],
        1,
        7,
        (0.7, 1.2),
    )
    grass(land, colors, 0.22, tip="#f0dc8a", heights=(0.24, 0.3, 0.2, 0.34), chance=0.7)
    pebble = F.rock_material("Pebble", "#9c6a4a", "#e3b98c", "#f0cfa0", moss_amount=0.0, strata=0.3)
    p = W.keep(spots(0.3, 22), 0.16, 3)
    W.place(land, "pebbles", library("pebble", [F.rock(20 + i, 0.07, [pebble], stretch=(1.3, 1, 0.6), detail=2) for i in range(3)]), p, 3, 5, (0.4, 1.8))
    animal(land, "dromar", 0.75, -0.75, -58, 0.46, dict(yaw=0.3, alert=0.3))


def coast():
    shore = lambda xy: xy[..., 1] * 0.75 + xy[..., 0] * -0.55 + 0.55 + (fbm(xy, 0.4, 2, 5) - 0.5) * 1.5
    height = lambda xy: np.where(
        shore(xy) > 0,
        0.13 * np.maximum(shore(xy), 0) ** 1.15 + 0.35 * smooth(1.0, 2.6, shore(xy)) + (fbm(xy, 1.2, 2, 4) - 0.5) * 0.08 * smooth(0.5, 1.5, shore(xy)),
        -1.55 * (1 - np.exp(np.minimum(shore(xy), 0) * 0.55)),
    )
    land0 = W.Land(height, radius=1e7)
    colors = lambda xy: W.ground_layers(land0, xy, beach=0.42, palette=dict(sand="#f6e0ac"))
    land = terrain(height, colors, layers=("#d9b980", "#e9cf9c", "#b99062", "#7d6650"), fringe=0.22, water=W.water_material(reach=1.7), floor=-2.3)
    frond, ring = F.leaf_material("LPalm", "#1f6b3f", "#58a83f", "#c5dc55"), F.bark_material("BarkPalm", "#6b4a33", "#b08a62", moss_amount=0.0, streak=5)
    W.place(
        land,
        "palms",
        library("palm", [F.palm(6, 3.5, [frond, ring]), F.palm(9, 2.9, [frond, ring])]),
        [(-2.6, 1.5), (-1.7, 2.6), (0.8, 3.2), (-3.5, 0.4)],
        2,
        5,
        np.array([1.0, 1.05, 0.95, 0.85]),
        lean=0.1,
        sink=0.05,
    )
    bush = F.leaf_material("LBush", "#246a3c", "#63ad3c", "#c8e05c")
    paint = F.plain_material("Paint", light_through=0.25, vary=0.05)
    W.place(
        land,
        "bushes",
        library("bush", [F.bush(2, 0.55, [bush, None, paint], flowers=30, flower_colors=("#ff6f91", "#ffb3c7"))]),
        [(-2.9, 2.5), (-0.4, 3.3), (-3.6, 1.4)],
        1,
        5,
        (0.8, 1.15),
    )
    stones(
        land,
        [(1.6, 1.2, 0.75), (2.3, 1.9, 0.55), (-1.6, -2.4, 0.7), (-2.1, -1.9, 0.5)],
        F.rock_material("CoastRock", "#6f7478", "#b9b9ae", "#d0b58f", moss_amount=0.5),
    )
    solid = F.plain_material("Solid", rough=0.5)
    p = W.keep(spots(0.42, 9), 0.0 + 0.3 * (np.abs(height(spots(0.42, 9)) - 0.06) < 0.09), 3)
    W.place(land, "stars", library("star", [F.starfish(1, "#ff7b4a", materials=[solid]), F.starfish(2, "#f7c04a", 0.09, [solid])]), p, 2, 4, (0.7, 1.2))
    under = spots(0.55, 12)
    h = height(under)
    W.place(
        land,
        "reef",
        library(
            "reef",
            [
                F.coral_branch(1, materials=[solid], size=0.4),
                F.coral_brain(2, size=0.17, materials=[solid]),
                F.coral_branch(4, "#c77be0", "#f6dcff", 0.36, [solid]),
            ],
        ),
        W.keep(under, 0.35 * (h < -0.55) * (h > -1.4), 5),
        3,
        6,
        (0.7, 1.2),
    )
    grass(land, colors, 0.13, chance=0.9, heights=(0.2, 0.26, 0.17, 0.33))
    flowers(land, colors, [("poppy", "#ff8f3f"), ("daisy", "#ffffff"), ("spike", "#e05aa8")], share=0.5)
    animal(land, "kelbodor", 0.05, 0.35, -28, 0.44, dict(yaw=0.4))
    animal(land, "kelbodor", -1.9, -0.55, -5, 0.22, dict(yaw=0.4))


def ocean():
    height = lambda xy: -2.25 + 1.15 * smooth(2.8, 0.3, np.hypot(xy[..., 0] + 1.6, xy[..., 1] - 1.3)) + (fbm(xy, 0.5, 3, 5) - 0.5) * 0.7
    land0 = W.Land(height, radius=1e7)

    def colors(xy):
        g = W.ground_layers(land0, xy, palette=dict(sea_floor="#f7e6b4", sea_deep="#e6d6a0"))
        n = fbm(xy, 0.9, 3, 8)
        sand = np.array(K.col("#f8e8ba")) * (0.86 + 0.24 * n[:, None])
        g["color"] = sand + (np.array(K.col("#a8d3a4")) - sand) * (smooth(0.55, 0.7, fbm(xy, 0.6, 2, 9)) * 0.4)[:, None]
        g["depth"] = np.full(len(xy), 0.4)  # light nets all over the reef
        return g

    land = terrain(
        height,
        colors,
        layers=("#cdb07a", "#b08d5e", "#8a6c50", "#5f5148"),
        fringe=0.12,
        water=W.water_material(reach=26.0, clear=0.12, wave=0.45, laces=0.0, shallow="#a6f5e4", middle="#5fdccb"),
        floor=-3.5,
    )
    solid = F.plain_material("Solid", rough=0.45)
    soft = F.plain_material("Soft", rough=0.5, light_through=0.35)
    models = [
        F.coral_branch(1, "#ff7f6b", "#ffe3cf", 0.75, [solid]),
        F.coral_brain(2, materials=[solid]),
        F.coral_plate(3, materials=[solid]),
        F.coral_branch(4, "#c77be0", "#f6dcff", 0.6, [solid]),
        F.sponge(5, "#8a62e0", [solid]),
        F.coral_plate(8, "#ff9b72", "#ffe0c8", 0.4, [solid]),
        F.sponge(7, "#f5c23e", [solid]),
        F.coral_brain(9, "#9fe0b8", "#3f8f74", 0.22, [solid]),
    ]
    p = spots(0.62, 3, 0.35)
    h = height(p)
    p = W.keep(p, 0.25 + 0.7 * smooth(-1.9, -1.4, h), 4)
    W.place(land, "corals", library("coral", models), p, 8, 5, (0.75, 1.35), lean=0.5)
    W.place(
        land,
        "anemones",
        library("anemone", [F.anemone(1, materials=[soft]), F.anemone(2, "#7ff0d0", "#fdf7c0", [soft])]),
        W.keep(spots(0.7, 13, 0.3), 0.45, 6),
        2,
        7,
        (0.8, 1.6),
    )
    W.place(
        land,
        "kelp",
        library("kelp", [F.kelp(i, 1.6, [soft]) for i in (1, 2, 3)]),
        [(2.9, 0.9), (3.3, 0.1), (2.6, 1.7), (3.0, -0.8), (-3.6, -0.3), (-3.3, -1.1), (2.2, 2.4), (3.6, 0.8)],
        3,
        8,
        (0.85, 1.2),
        lean=0.0,
    )
    stones(
        land,
        [(0.9, -1.9, 0.8), (-2.6, -2.0, 0.6), (1.6, 2.2, 1.0)],
        F.rock_material("SeaRock", "#4c6468", "#8fa79c", "#a99f7c", moss="#4f9a6a", moss_light="#9fd48a"),
    )
    W.place(
        land,
        "stars",
        library("star", [F.starfish(1, "#ff7b4a", materials=[solid]), F.starfish(2, "#f05a7a", 0.1, [solid])]),
        W.keep(spots(0.9, 19, 0.3), 0.35, 2),
        2,
        4,
        (0.8, 1.4),
    )
    r = np.random.default_rng(4)
    school = library("fish", [F.fish(materials=[solid]), F.fish("#4fb4ff", "#ffe45e", materials=[solid]), F.fish("#ff6fa0", "#ffffff", 0.12, [solid])])
    for k, (cx, cy, cz, n, a) in enumerate(((-1.5, -0.4, -0.75, 13, 0.4), (1.9, 1.0, -1.1, 11, 2.7), (-2.3, 2.0, -0.6, 8, -0.4))):
        q = np.array([cx, cy, cz]) + r.normal(0, 1, (n, 3)) * [0.55, 0.4, 0.2]
        yaw = a + r.normal(0, 0.25, n)
        K.scatter("school%d" % k, school, q, np.stack([np.cos(yaw / 2), np.zeros(n), np.zeros(n), np.sin(yaw / 2)], 1), r.uniform(0.7, 1.1, n), np.full(n, k))
    animal(land, "corallin", 0.85, -1.25, -18, 0.47, dict(yaw=0.4, twist=0.8), under=-1.15)
    bubbles = K.Shader("Bubble")
    m = bubbles.finish(bubbles.over(0.35, bubbles.clear(), bubbles.light("#e9fffb", 0.9)), haze=False)
    iv, it = K.ico(2)
    q = np.array([2.35, -1.35, -0.8]) + r.uniform(-1, 1, (26, 3)) * [0.2, 0.2, 0.75]
    K.scatter("bubbles", library("bubble", [K.make_mesh("b", iv * 0.035, it, material=m)]), q, np.tile([1, 0, 0, 0], (26, 1)), r.uniform(0.5, 1.5, 26))


def tundra():
    height = lambda xy: 0.3 + (fbm(xy, 0.32, 3, 31) - 0.5) * 1.2 + (fbm(xy, 1.4, 2, 5) - 0.5) * 0.14
    land0 = W.Land(height, radius=1e7)

    def colors(xy):
        g = W.ground_layers(land0, xy, beach=0.01, snow=0.0, palette=dict(grass="#8f9a4a", grass_light="#c2b052", meadow="#c9793f", grass_dark="#5c7a4c"))
        n = fbm(xy, 0.8, 3, 77)
        red = smooth(0.52, 0.66, fbm(xy, 0.7, 3, 41))
        g["color"] = g["color"] + (np.array(K.col("#b4472f")) - g["color"]) * (red * 0.7)[:, None]
        white = smooth(0.56, 0.63, n) * smooth(0.8, 0.4, g["steep"])
        g["snow"] = white
        g["color"] = g["color"] + (np.array(K.col("#f2f8fb")) - g["color"]) * white[:, None]
        g["lush"] = g["lush"] * (1 - white)
        return g

    land = terrain(height, colors, layers=("#4b3a33", "#6b5a52", "#8fa3ad", "#7d99a8"))
    lichen = F.rock_material("Lichen", "#5e6468", "#a7aba2", "#c2a582", moss="#b9a23c", moss_light="#e6cf6a", moss_amount=0.7)
    stones(land, [(-2.2, 1.7, 1.45), (2.3, 1.4, 1.0), (-0.7, 2.7, 0.9), (-3.3, -0.8, 0.8), (2.9, -1.3, 0.7), (0.4, -2.9, 0.6)], lichen)
    pine, bark = F.leaf_material("LPine", "#123f3b", "#33705a", "#8fb06a"), F.bark_material("BarkPine", "#4b2f24", "#8a5b41", moss_amount=0.3)
    W.place(
        land,
        "pines",
        library("pine", [F.conifer(i, 2.6, 0.62, 10, [pine, bark], needle=0.2) for i in (2, 5)]),
        [(-3.0, 2.2), (1.5, 2.9), (3.3, 0.8), (-1.6, 3.0)],
        2,
        5,
        np.array([1.0, 0.8, 0.7, 0.65]),
        lean=0.1,
    )
    willow = F.leaf_material("LWillow", "#7a3a24", "#d9722f", "#ffc45a")
    W.place(
        land,
        "willows",
        library("dwarf", [F.bush(6, 0.42, [willow], leaf=0.09), F.bush(8, 0.36, [F.leaf_material("LHeath", "#6b2f4f", "#c25a86", "#f3b0c8")], leaf=0.07)]),
        W.keep(spots(0.85, 11, 0.4), 0.42, 4),
        2,
        6,
        (0.6, 1.1),
        wide=(1.0, 1.5),
    )
    grass(land, colors, 0.14, tip="#ead27a", heights=(0.13, 0.17, 0.1, 0.2), chance=0.9)
    flowers(land, colors, [("cotton", "#ffffff"), ("bell", "#b58cf0"), ("daisy", "#fff3c9")], 0.2, share=0.75, size=(0.8, 1.2))
    animal(land, "mousselin", 0.5, -0.9, -38, 0.44, dict(yaw=0.35, alert=0.4))
    animal(land, "mousselin", -1.0, -1.7, 10, 0.24, dict(yaw=0.35, alert=0.4))


def shard(seed, tall, wide, material):
    """Leaning prism of ice with a broken top, and smaller ones at its foot."""
    rng = np.random.default_rng(seed)
    parts = K.Parts()
    for k in range(4):
        h, r = tall * (1.0 if k == 0 else rng.uniform(0.35, 0.62)), wide * (1.0 if k == 0 else rng.uniform(0.45, 0.65))
        a = TAU * k / 3 + rng.uniform(0, 1)
        foot = np.array([math.cos(a), math.sin(a), 0]) * (0 if k == 0 else wide * 1.15)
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


def ice():
    shore = lambda xy: xy[..., 1] * 0.8 + xy[..., 0] * 0.5 + 1.1 + (fbm(xy, 0.45, 2, 15) - 0.5) * 1.6
    height = lambda xy: np.where(
        shore(xy) > 0,
        0.16 + 0.24 * smooth(0, 0.35, shore(xy)) + (fbm(xy, 0.4, 3, 3) - 0.3) * 0.75 * smooth(0.2, 2.0, shore(xy)),
        -1.6 * (1 - np.exp(np.minimum(shore(xy), 0) * 0.9)),
    )
    land0 = W.Land(height, radius=1e7)

    def colors(xy):
        g = W.ground_layers(land0, xy, beach=0.02, palette=dict(sea_floor="#a9cfd6", sea_deep="#3f8fa8", sand="#e6f5fb", sand_wet="#bfe3f0"))
        on = smooth(-0.02, 0.05, g["h"])
        blue = smooth(0.45, 0.7, fbm(xy, 0.7, 3, 6)) * 0.5
        snow = np.array(K.col("#f3f9fd")) + (np.array(K.col("#a9dcf0")) - K.col("#f3f9fd")) * blue[:, None]
        g["color"] = g["color"] + (snow - g["color"]) * on[:, None]
        g.update(snow=on, rock=g["rock"] * 0, trail=g["trail"] * 0, sand=g["sand"] * 0, lush=g["lush"] * 0, wet=g["wet"] * 0)
        return g

    land = terrain(
        height,
        colors,
        layers=("#d5edf7", "#a5d8ee", "#6fbfe0", "#4a9cc9"),
        wall="ice",
        water=W.water_material(reach=1.6, shallow="#c8f3f2", middle="#4fc6cf", deep="#12839e", abyss="#0a567c", ice=0.75),
        floor=-2.3,
    )
    b = K.Shader("IceBlock")
    p = b.local()
    v = b.noise(p, 2.2, detail=4.0)
    c = b.blend(b.smooth(0.3, 0.7, v), "#7fd0ec", "#e9f8ff")
    up = b.xyz(b.normal())[2]
    c = b.blend(b.smooth(0.35, 0.65, up + b.noise(p, 3.0, detail=3.0) * 0.4 - 0.2), c, "#f7fbff")
    block = b.finish(b.surface(c, rough=0.12, spec=0.6, coat=0.5, soft=0.5, soft_radius=(0.15, 0.35, 0.5), normal=b.bump(v, 0.25, 0.05)), haze=False)
    shapes = [shard(1, 2.5, 0.62, block), F.rock(32, 0.9, [block], stretch=(1.5, 1.0, 0.9), sink=0.15, planes=9, bevel=0.03), shard(4, 1.35, 0.42, block)]
    W.place(
        land,
        "seracs",
        library("serac", shapes),
        [(-1.9, 2.4), (-0.3, 2.95), (2.0, 2.4), (3.15, 1.1), (-3.0, 1.2), (0.6, 2.7)],
        3,
        5,
        np.array([1.0, 0.8, 0.85, 0.95, 0.85, 0.8]),
        lean=0.0,
        pick=np.array([0, 1, 1, 2, 2, 2]),
    )
    W.place(
        land,
        "bergs",
        library("berg", [F.rock(34, 0.6, [block], stretch=(1.3, 1.0, 1.0), sink=0.35)]),
        [(-2.6, -1.9), (-1.2, -3.1)],
        1,
        6,
        (0.7, 1.15),
        water=True,
    )
    animal(land, "nivelou", 0.95, 0.35, -48, 0.42, dict(yaw=0.4, alert=0.3))
    animal(land, "nivelou", 2.35, -0.45, -90, 0.22, dict(yaw=0.4, alert=0.3))


def mountain():
    def height(xy):
        r = np.hypot(xy[..., 0] + 0.5, xy[..., 1] - 1.5)
        peak = 4.3 * smooth(3.4, 0.0, r + (fbm(xy, 0.6, 4, 8) - 0.5) * 2.4) ** 1.25
        ridge = 1 - np.abs(fbm(xy, 0.75, 4, 3) - 0.5) * 3.4
        return 0.25 + peak + np.maximum(ridge, 0) ** 1.5 * smooth(3.8, 1.2, r) * 0.55 + (fbm(xy, 0.4, 2, 6) - 0.5) * 0.35

    land0 = W.Land(height, radius=1e7)

    def colors(xy):
        g = W.ground_layers(land0, xy, beach=0.01, rock_slope=0.62, palette=dict(rock="#8e8f92", grass="#69a844"))
        h = g["h"]
        band = np.sin(h * 9 + fbm(xy, 0.9, 2, 9) * 5)
        g["color"] = g["color"] * (1 + 0.1 * band * g["rock"])[:, None]
        white = smooth(2.0, 2.7, h + (g["n2"] - 0.5) * 1.6) * smooth(3.4, 1.7, g["steep"])
        g["snow"] = white
        g["rock"] = g["rock"] * (1 - white)
        g["color"] = g["color"] + (np.array(K.col("#f4f9fc")) - g["color"]) * white[:, None]
        g["lush"] = g["lush"] * (1 - white) * smooth(2.4, 1.4, h)
        return g

    land = terrain(height, colors, layers=("#5a4a40", "#77716c", "#9b958c", "#5f5c5b"))
    pine, bark = F.leaf_material("LPine", "#123f3b", "#2f7a53", "#86bf62"), F.bark_material("BarkPine", "#4b2f24", "#8a5b41", moss_amount=0.3)
    p = spots(0.62, 5, 0.45)
    g = colors(p)
    p = W.keep(p, 0.75 * (g["steep"] < 0.9) * (g["h"] < 1.9) * smooth(0.45, 0.6, fbm(p, 0.5, 2, 13)) * (p[:, 1] > -1.6), 4)
    W.place(land, "pines", library("pine", [F.conifer(i, 2.1, 0.55, 9, [pine, bark], needle=0.2) for i in (2, 5)]), p, 2, 5, (0.55, 1.1), lean=0.05)
    stones(
        land,
        [(2.6, -0.9, 0.9), (-2.7, -1.5, 0.8), (1.7, -2.4, 0.6), (-1.2, -2.6, 0.5), (3.3, 0.5, 0.7)],
        F.rock_material("Grey", "#5c6065", "#a9aaa8", "#b6a48e", moss_amount=0.6),
    )
    grass(land, colors, 0.125, heights=(0.14, 0.18, 0.11, 0.22))
    flowers(land, colors, [("bell", "#4f7df0"), ("daisy", "#ffffff"), ("poppy", "#ffb02e")], 0.2, share=0.6, size=(0.7, 1.1))
    animal(land, "cabrel", 0.75, -1.75, -40, 0.42, dict(yaw=0.4, alert=0.5))
    animal(land, "cabrel", -1.55, -1.05, 200, 0.4, dict(graze=1.0))


BIOMES = dict(forest=forest, plain=plain, desert=desert, coast=coast, ocean=ocean, tundra=tundra, ice=ice, mountain=mountain)
CACHE = {}
LABELS = dict(forest="Forêt", plain="Plaine", desert="Désert", coast="Côte", ocean="Océan", tundra="Toundra", ice="Glace", mountain="Montagne")


def tile(name):
    """One cell alone in the file, with its light and its camera."""
    CACHE.clear()
    K.wipe()
    BIOMES[name]()
    d = unit(np.array([-0.62, -0.5, 0.78]))
    K.sun(d, "#fff1d8", 4.4, 1.8)
    K.sky("#7cc7dc", "#e6f4ee", "#8c9a78", 1.0, d)
    K.set_haze("#ffffff", 100, 0.0, 0.0)
    low = {"ocean": -1.2, "coast": -0.35, "ice": -0.1}.get(name, 0.35)
    K.camera((0.0, -17.6, 11.4), (0.0, 0.1, 0.62 + low * 0.35 + (0.7 if name == "mountain" else 0.0)), lens=58)
    s = K.setup(WIDTH, HEIGHT, SAMPLES, view="Khronos PBR Neutral", exposure=0.1, transparent=True)
    s.cycles.transparent_max_bounces = 16


def gather(path):
    """The eight cells in one file, a scene each (list at the top right of Blender's window)."""
    with tempfile.TemporaryDirectory() as folder:
        for name in BIOMES:
            tile(name)
            K.save(os.path.join(folder, name + ".blend"))
        K.wipe()
        blank = bpy.context.scene
        for name in BIOMES:
            with bpy.data.libraries.load(os.path.join(folder, name + ".blend")) as (source, target):
                target.scenes = source.scenes
            target.scenes[0].name = LABELS[name]
    bpy.context.window.scene = bpy.data.scenes[LABELS["forest"]]
    bpy.data.scenes.remove(blank)
    K.save(path, tidy=False)


started = time.time()
if BIOME == "all":
    gather(SAVE)
else:
    tile(BIOME)
    if SAVE:
        K.save(SAVE)
    if OUT:
        K.render(OUT)
result = dict(biome=BIOME, total=round(time.time() - started, 1))
