"""The whole planet, seen from orbit or from the height where the player spends most of the time.

Same rules as the game: relief and sea level, temperature from latitude and altitude, humidity, tree cover; every plant follows
them. Runs inside Blender (mcp_run.py scene_planet.py SAVE=... [VIEW=orbit|mid|low] [SEED=n]).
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
from evo_kit import smooth, unit

import bpy
from mathutils import Matrix

G = globals()
OUT, SAVE, VIEW, SEED = G.get("OUT"), G.get("SAVE"), G.get("VIEW", "orbit"), G.get("SEED", 11)
WIDTH, HEIGHT, SAMPLES = G.get("WIDTH", 960), G.get("HEIGHT", 540), G.get("SAMPLES", 14)
FILL = G.get("FILL", 1.0)
DETAIL = G.get("DETAIL", 8)  # subdivisions of the ground (7: four times lighter)
R = 60.0  # planet radius in metres, as in the game (6 000 units)
RELIEF = 6.5
EYE = unit(np.array(G.get("EYE", (0.55, -0.78, 0.3)), float))


def elevation(d):
    """Height over the sea, in shares of the relief (-1..1)."""
    warp = np.stack([K.fbm(d, 1.7, 3, SEED + 40 + i) - 0.5 for i in range(3)], -1)
    q = d + warp * 0.6
    land = K.fbm(q, 1.25, 5, SEED, gain=0.5) - 0.485
    chain = smooth(0.09, 0.0, np.abs(K.fbm(d + warp * 0.3, 1.15, 3, SEED + 7) - 0.5)) * smooth(0.03, 0.13, land)
    e = land * 1.75 + chain * (0.42 + 0.5 * (K.fbm(q, 5.0, 3, SEED + 8) - 0.35))
    e = e + (K.fbm(d, 6.0, 3, SEED + 3) - 0.5) * 0.13 * smooth(0.0, 0.12, e) + (K.fbm(d, 17.0, 2, SEED + 4) - 0.5) * 0.05 * smooth(0.0, 0.1, e)
    # Flat shores, soft shelves under water.
    return np.where(e > 0, np.maximum(e, 0) ** 1.22, -(np.abs(e) ** 0.95) * 0.75)


def climate(d, e):
    """Temperature (degrees) and humidity (0..1)."""
    t = 33 - 54 * np.abs(d[:, 2]) ** 1.8 - 26 * np.maximum(e, 0) + (K.fbm(d, 2.2, 3, SEED + 21) - 0.5) * 14
    h = np.clip(0.58 + (K.fbm(d, 1.5, 4, SEED + 31) - 0.5) * 2.1 + smooth(0.16, 0.0, e) * 0.2, 0, 1)
    return t, h


def layers(d):
    e = elevation(d)
    t, h = climate(d, e)
    eps = 0.012
    a, b = K.frame(d)
    steep = np.hypot(elevation(unit(d + a * eps)) - e, elevation(unit(d + b * eps)) - e) / eps * RELIEF / R
    n1, n2 = K.fbm(d, 7.0, 3, SEED + 51), K.fbm(d, 24.0, 3, SEED + 52)
    trees = smooth(0.46, 0.66, h + (n1 - 0.5) * 0.5) * smooth(-9, 1, t) * smooth(0.012, 0.03, e) * smooth(0.7, 0.45, e) * smooth(0.75, 0.45, steep)
    desert = smooth(0.4, 0.24, h + (n1 - 0.5) * 0.12) * smooth(13, 20, t)
    snow = smooth(-3.0, -8.0, t + (n1 - 0.5) * 9 + steep * 7) * (e > 0)
    rock = smooth(0.5, 0.72, steep + (n2 - 0.5) * 0.3) + smooth(0.55, 0.75, e + (n2 - 0.5) * 0.25)
    c = lambda x: np.array(K.col(x))
    lush = smooth(0.3, 0.6, h)[:, None]
    col = c("#b9c257") + (c("#5fae3f") - c("#b9c257")) * lush
    col = col + (c("#a8d14c") - col) * (smooth(0.5, 0.72, n1) * 0.6)[:, None]
    col = col + (c("#2f7d46") - col) * (trees * 0.62)[:, None]
    col = col + (c("#9aa36b") - col) * (smooth(6, -2, t) * 0.75)[:, None]
    col = col + (c("#e6b976") - col) * desert[:, None]
    col = col + (c("#cf8f55") - col) * (desert * smooth(0.55, 0.7, n1) * 0.6)[:, None]
    col = col + (c("#8d8f8a") - col) * np.clip(rock, 0, 1)[:, None]
    col = col + (c("#b98f63") - col) * (np.clip(rock, 0, 1) * desert * 0.9)[:, None]
    sand = smooth(0.03, 0.012, e + (n2 - 0.5) * 0.02)
    col = col + (c("#f1dba6") - col) * sand[:, None]
    col = col + (c("#f4f9fc") - col) * snow[:, None]
    under = smooth(0.0, -0.01, e)
    floor = c("#dccf9c") + (c("#2b8f8c") - c("#dccf9c")) * smooth(-0.02, -0.4, e)[:, None]
    reef = smooth(0.56, 0.66, n1) * smooth(-0.3, -0.12, e) * smooth(14, 20, t)
    floor = floor + (c("#d98a7a") - floor) * (reef * 0.5 * smooth(0.45, 0.65, n2))[:, None]
    col = col + (floor - col) * under[:, None]
    return dict(e=e, t=t, h=h, steep=steep, trees=trees, desert=desert, snow=snow, rock=np.clip(rock, 0, 1), sand=sand, color=col, n1=n1, n2=n2)


def radius(e):
    return R + e * RELIEF


def ground_shader():
    b = K.Shader("EVO_Planet")
    p = b.position()
    c = b.attr("paint")
    near = 1.0 if VIEW != "orbit" else 0.35
    fine, mid = b.noise(p, 2.4 * (1 + near), detail=4.0, rough=0.7), b.noise(p, 0.55, detail=4.0, rough=0.6)
    c = b.hsv(c, h=0.5 + (mid - 0.5) * 0.05, v=0.74 + fine * 0.3 + mid * 0.24)
    rock = b.value("rock")
    x, y, z = b.xyz(p)
    layer = b.noise(b.vec("ADD", b.scale(p, 0.35), b.tint(b.noise(p, 0.5, color=True), 2.2)), 1.0, detail=4.0, rough=0.7)
    crack = b.smooth(0.47, 0.4, layer) * rock
    c = b.blend(b.smooth(0.5, 0.62, layer) * rock * 0.5, c, "#c9c8bd")
    c = b.blend(crack * 0.55, c, b.tint(c, 0.45))
    depth = b.value("depth")
    net = b.smooth(0.12, 0.0, b.cells(b.vec("ADD", p, b.tint(b.noise(p, 0.8, color=True), 1.1)), 1.15, feature="DISTANCE_TO_EDGE"))
    c = b.blend(net * b.smooth(0.0, 0.1, depth) * b.smooth(1.5, 0.3, depth) * (0.4 if VIEW == "low" else 0.0), c, "#fbffe9", "ADD")
    height = fine * 0.5 + mid - crack
    return b.finish(b.surface(c, rough=0.9, spec=0.25, normal=b.bump(height, 0.55, 0.25)))


def sphere(name, v, t, lift, attrs, material):
    return K.add_object(name, K.make_mesh(name, v * lift[:, None], t, attrs=attrs, material=material))


def points(n, seed):
    return K.fibonacci(n, seed, 0.9)


def stand(name, source, d, count, size, seed, wide=(0.9, 1.15), sink=0.05, pick=None, **attrs):
    if not len(d):
        return 0
    r = np.random.default_rng(seed)
    e = elevation(d)
    s = r.uniform(*size, len(d))
    w = r.uniform(*wide, len(d)) * s
    p = d * (radius(e) - sink)[:, None]
    K.scatter(
        name,
        source,
        p,
        K.quats(d, r.uniform(0, K.TAU, len(d))),
        np.stack([w, w, s], 1),
        r.integers(0, count, len(d)) if pick is None else pick,
        vary=r.uniform(0, 1, len(d)),
        **attrs,
    )
    return len(d)


def objects(meshes):
    return [bpy.data.objects.new("m", m) for m in meshes]


def build(front):
    """front: only what the camera can see is planted (direction, cosine)."""
    v, t = K.ico(DETAIL)
    L = layers(v)
    sphere("planet", v, t, radius(L["e"]), dict(paint=L["color"], rock=L["rock"], depth=np.maximum(-L["e"], 0) * 2.6), ground_shader())
    w, t = K.ico(DETAIL - 1)
    e = elevation(w)
    water = W.water_material(
        "EVO_Sea", reach=0.95, wave=0.3, clear=1.05, shallow="#7ff5da", middle="#12cdb8", deep="#0099a6", abyss="#006f90", laces=0.0, edge_width=0.045
    )
    sphere("sea", w, t, np.full(len(w), R), dict(depth=np.maximum(-e, 0) * 2.6), water)

    counts = {}
    small = VIEW != "orbit"
    k = 0.72 if small else 1.0
    bark = F.bark_material("Bark", "#4a3222", "#8d6a48", moss_amount=0.2)
    pale = F.bark_material("BarkPale", "#cfcabb", "#f4f0e4", moss_amount=0.1, marks="#2c2a28", streak=4)
    leaf = {
        n: F.leaf_material("P_" + n, *c)
        for n, c in dict(
            broad=("#1d6340", "#54a838", "#bfe052"),
            warm=("#7a5a1e", "#d9a437", "#ffe27a"),
            pine=("#123f3b", "#2f7a53", "#86bf62"),
            birch=("#3d7a35", "#8cbf3d", "#dbe667"),
            pink=("#a8456f", "#f08db2", "#ffd9e4"),
            palm=("#1f6b3f", "#58a83f", "#c5dc55"),
            fir=("#1b4a52", "#3f7f7d", "#a5cdb8"),
        ).items()
    }
    size = 0.32 if small else 0.42
    broad = [F.broad_tree(i, height=2.7, spread=1.15, clumps=5, leaf=size * k, materials=[leaf["broad"], bark], density=0.9) for i in (1, 7)] + [
        F.broad_tree(12, height=2.5, spread=1.1, clumps=5, leaf=size * k, materials=[leaf["warm"], bark], density=0.9)
    ]
    pink = [F.broad_tree(4, height=2.4, spread=1.05, clumps=5, leaf=size * k * 0.9, materials=[leaf["pink"], bark], density=0.9)]
    pine = [F.conifer(i, height=3.1, whorls=8, needle=0.42 * k + 0.05, materials=[leaf[m], bark]) for i, m in ((2, "pine"), (5, "pine"), (8, "fir"))]
    birch = [F.birch(3, height=2.9, materials=[leaf["birch"], pale], leaf=size * 0.75 * k)]
    palm = [F.palm(6, height=2.9, materials=[leaf["palm"], bark]), F.palm(9, height=2.5, materials=[leaf["palm"], bark])]
    # Trees: as many as the cover asks.
    n = int(30000 * FILL)
    d = points(n, 71)
    d = d[d @ front[0] > front[1]]
    q = layers(d)
    r = np.random.default_rng(5).uniform(0, 1, len(d))
    grove = K.fbm(d, 5.0, 3, SEED + 61)
    has = r < np.clip(q["trees"] * 1.05 + 0.035 * smooth(0.35, 0.5, q["h"]) * (q["e"] > 0.02) * (q["t"] > 2) * (1 - q["rock"]), 0, 1)
    cold, hot = q["t"] < 9 + (grove - 0.5) * 16, q["t"] > 24 + (grove - 0.5) * 10
    pinks = (~cold) & (~hot) & (grove > 0.7)
    birches = (~cold) & (~hot) & (grove < 0.36)
    palms = has & hot & (q["e"] < 0.12)
    palms |= (r < 0.3) & hot & (q["e"] > 0.008) & (q["e"] < 0.045) & (q["h"] > 0.35)
    for name, models, mask, scale in (
        ("pine", pine, has & cold, (0.5, 0.98)),
        ("pink", pink, has & pinks, (0.52, 0.85)),
        ("birch", birch, has & birches, (0.52, 0.85)),
        ("palm", palm, palms, (0.6, 0.95)),
        ("broad", broad, has & ~cold & ~pinks & ~birches & ~palms, (0.5, 0.98)),
    ):
        source = K.library(name, objects(models))
        pick = (
            np.where(np.random.default_rng(6).uniform(0, 1, mask.sum()) < 0.13, 2, np.random.default_rng(7).integers(0, 2, mask.sum()))
            if name == "broad"
            else None
        )
        counts[name] = stand("t_" + name, source, d[mask], len(models), scale, len(name), pick=pick)
    # Middle layer: bushes, stones, cacti, so that open land is never empty.
    leafy = F.leaf_material("P_bush", "#246a3c", "#63ad3c", "#c8e05c")
    dry = F.leaf_material("P_dry", "#6d6a2e", "#a8a045", "#e2d67a")
    paint = F.plain_material("P_paint", light_through=0.25, vary=0.06)
    d = points(int(24000 * FILL), 81)
    d = d[d @ front[0] > front[1]]
    q = layers(d)
    r = np.random.default_rng(15).uniform(0, 1, len(d))
    drift = K.fbm(d, 16.0, 2, SEED + 71)
    open_ = (q["e"] > 0.02) & (q["snow"] < 0.3)
    bush = [
        F.bush(1, 0.75, [leafy, None, paint], leaf=0.24),
        F.bush(2, 0.7, [leafy, None, paint], leaf=0.24, flowers=14),
        F.bush(3, 0.65, [dry, None, paint], leaf=0.22),
    ]
    m = open_ & (r < 0.55 * smooth(0.48, 0.62, drift) * (1 - q["desert"] * 0.8) * (1 - q["rock"]))
    counts["bush"] = stand(
        "m_bush",
        K.library("pbush", objects(bush)),
        d[m],
        3,
        (0.6, 1.25),
        21,
        pick=np.where(q["h"][m] < 0.36, 2, np.random.default_rng(3).integers(0, 2, m.sum())),
    )
    stone = [
        F.rock(i, 0.6, [bpy.data.materials.get("EVO_Rock") or F.rock_material(moss_amount=0.5)], stretch=s, detail=3)
        for i, s in ((1, (1.25, 1.0, 0.9)), (2, (1.0, 0.9, 1.25)), (3, (1.5, 1.0, 0.7)))
    ]
    m = (q["e"] > 0.005) & (r > 0.955 - 0.28 * q["rock"] * (1 - q["snow"]) - 0.05 * q["desert"] + 0.02 * q["snow"])
    counts["stone"] = stand("m_stone", K.library("pstone", objects(stone)), d[m], 3, (0.35, 1.25), 22, sink=0.1)
    spiny = F.plain_material("P_cactus", rough=0.6)
    cactus = [F.cactus(i, [spiny]) for i in (1, 2)]
    m = open_ & (q["desert"] > 0.5) & (r < 0.1)
    counts["cactus"] = stand("m_cactus", K.library("pcactus", objects(cactus)), d[m], 2, (0.8, 1.4), 23)
    # Flower drifts and tall grass: patches of colour that read from above.
    grass = F.grass_material(tip="#d2e567")
    tuft = [F.grass_clump(i, 14, 0.42, 0.24, 0.055, [grass], 0.5) for i in (1, 2)]
    if small:
        d2 = points(int(170000 * FILL), 91)
        d2 = d2[d2 @ front[0] > front[2]]
        q2 = layers(d2)
        r2 = np.random.default_rng(16).uniform(0, 1, len(d2))
        m = (q2["e"] > 0.022) & (q2["snow"] < 0.3) & (r2 < 0.95 * smooth(0.26, 0.5, q2["h"]) * (1 - q2["rock"]) * (1 - q2["desert"]))
        counts["tuft"] = stand("g_tuft", K.library("ptuft", objects(tuft)), d2[m], 2, (0.55, 1.25), 24, wide=(1.0, 1.6), ground=q2["color"][m])
        blooms = [
            F.flower(k, i, c, [paint])
            for i, (k, c) in enumerate(
                (("daisy", "#ffffff"), ("poppy", "#f0452f"), ("spike", "#7a5be0"), ("bell", "#4f8df0"), ("tulip", "#f7b733"), ("spike", "#e05aa8"))
            )
        ]
        field = K.fbm(d2, 13.0, 2, SEED + 81)
        kind = np.clip((smooth(0.3, 0.7, K.fbm(d2, 6.0, 2, SEED + 82)) * 6).astype(int), 0, 5)
        m = (
            (q2["e"] > 0.022)
            & (q2["snow"] < 0.2)
            & (r2 > 1 - 0.62 * smooth(0.55, 0.66, field) * smooth(0.36, 0.5, q2["h"]) * (1 - q2["trees"] * 0.8) * (1 - q2["rock"]))
        )
        counts["flowers"] = stand("g_flower", K.library("pflower", objects(blooms)), d2[m], 6, (1.7, 2.9), 25, wide=(1.2, 1.7), pick=kind[m])
    return counts


def clouds(front, seed=3, count=26):
    """Small soft clouds that leave most of the ground free, and their shadows."""
    b = K.Shader("P_cloud")
    n = b.normal()
    up = b.vec("DOT_PRODUCT", n, b.vec("NORMALIZE", b.position()))
    c = b.blend(b.smooth(-0.6, 0.5, up), "#c3dcea", "#ffffff")
    soft = b.over(0.4, b.diffuse(c), b.translucent("#ffffff"))
    soft = b.over(0.32, soft, b.light(c, 1.0))
    edge = b.smooth(0.05, 0.75, b.facing(0.35))
    m = b.finish(b.over(edge * 0.75, soft, b.clear()))
    models = [W.cloud("cloud", i, 3.4, 9, m) for i in (1, 2, 5)]
    d = K.fibonacci(count * 3, seed, 1.5)
    keep = K.fbm(d, 1.8, 2, 5) > 0.5
    d = d[keep][:count]
    r = np.random.default_rng(seed)
    K.scatter(
        "clouds",
        K.library("cloud", objects(models)),
        d * (R + 10.5 + r.uniform(-1, 1.5, (len(d), 1))),
        K.quats(d, r.uniform(0, K.TAU, len(d))),
        r.uniform(0.55, 1.25, len(d)),
        r.integers(0, 3, len(d)),
    )


def maps(first, path, n=150):
    """Contact sheet of 18 seeds without rendering: colours of the ground facing the camera."""
    global SEED
    y, x = np.mgrid[1 : -1 : n * 1j, -1 : 1 : n * 1j]
    disc = x**2 + y**2 < 0.97
    z = np.sqrt(np.maximum(0, 1 - x**2 - y**2))
    f = EYE
    s = unit(np.cross([0, 0, 1.0], f))
    d = (x[..., None] * s + y[..., None] * np.cross(f, s) + z[..., None] * f)[disc]
    sheet = np.zeros((n * 3, n * 6, 4), np.float32)
    sheet[..., 3] = 1
    for i in range(18):
        SEED = first + i
        L = layers(d)
        c = L["color"] * (1 - 0.35 * L["trees"][:, None])
        sea = np.array(K.col("#2cc4ac")) + (np.array(K.col("#07596a")) - K.col("#2cc4ac")) * smooth(0, -0.4, L["e"])[:, None]
        c = np.where(L["e"][:, None] < 0, sea, c) * (0.55 + 0.45 * z[disc][:, None])
        row, col = (i // 6) * n, (i % 6) * n
        picture = np.zeros((n, n, 3))
        picture[disc] = np.clip(c, 0, 1) ** (1 / 2.2)
        sheet[row : row + n, col : col + n, :3] = picture
    image = bpy.data.images.new("maps", n * 6, n * 3)
    image.pixels.foreach_set(sheet[::-1].ravel())
    image.filepath_raw, image.file_format = path, "PNG"
    image.save()


def main():
    started = time.time()
    K.wipe()
    VIEWS = {"orbit": (3.75, 36, 0.0), "mid": (2.2, 36, 0.0), "low": (1.26, 32, 0.32)}
    dist, lens, tip = VIEWS[VIEW]
    cos_limit = {"orbit": 0.12, "mid": 0.4, "low": 0.72}[VIEW]
    counts = build((EYE, cos_limit, cos_limit))
    side = unit(np.cross([0, 0, 1.0], EYE))
    up = np.cross(EYE, side)
    sun_dir = unit(EYE * 0.62 - side * 0.72 + up * 0.46) if VIEW == "orbit" else unit(EYE * 0.66 - side * 0.68 + up * 0.32)
    clouds((EYE, cos_limit), count={"orbit": 30, "mid": 26, "low": 22}[VIEW])
    K.sun(sun_dir, "#fff0d4", 4.6, 1.2)
    halo = (tuple(-EYE), math.asin(1.0 / dist), sun_dir) if VIEW == "orbit" else None
    K.sky(
        "#2f8fae" if VIEW == "orbit" else "#6cc0d4",
        "#bfe5e4",
        "#3f7f86",
        0.75,
        sun_dir,
        camera_zenith="#0b3f52",
        camera_horizon="#12718a",
        stars=1.6 if VIEW == "orbit" else 0.0,
        halo=halo,
    )
    K.set_haze("#a9ecec", R * dist - R * 0.85, 0.0035 if VIEW == "orbit" else 0.007, 0.8)
    eye = EYE * R * dist
    target = up * R * tip * 0.5
    cam = K.camera(eye, target, lens=lens)
    f = unit(target - eye)
    s = unit(np.cross(f, up))
    u = np.cross(s, f)
    cam.matrix_world = Matrix([[s[i], u[i], -f[i], eye[i]] for i in range(3)] + [[0, 0, 0, 1]])
    K.setup(WIDTH, HEIGHT, SAMPLES, view="Khronos PBR Neutral", exposure=0.12)
    if SAVE:
        K.save(SAVE)
    if OUT:
        K.render(OUT)
    return dict(counts=counts, total=round(time.time() - started, 1))


if G.get("MAPS"):
    maps(G["MAPS"], OUT)
    result = dict(maps=OUT)
else:
    result = main()
