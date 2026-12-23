"""Evolution, 3D universe proposals: ground, water and the rules that spread plants over them.

A Land is a height function on a small round planet: everything that stands on it goes through place(), which drops it on the
ground, bends it with the planet and tilts it a little with the slope.
"""

import numpy as np

import evo_kit as K
from evo_kit import TAU, smooth, unit


class Land:
    """height(xy) -> metres above the water (negative: under it). radius: of the planet, for the bend of the horizon."""

    def __init__(self, height, area=(-26, 26, -12, 34), step=0.16, radius=75.0, centre=(0.0, 4.0)):
        self.height, self.area, self.step, self.radius, self.centre = height, area, step, radius, np.array(centre)

    def drop(self, xy):
        d = np.asarray(xy, float) - self.centre
        return -(d**2).sum(-1) / (2 * self.radius)

    def slope(self, xy):
        e = 0.12
        xy = np.asarray(xy, float)
        dx = (self.height(xy + [e, 0]) - self.height(xy - [e, 0])) / (2 * e)
        dy = (self.height(xy + [0, e]) - self.height(xy - [0, e])) / (2 * e)
        return dx, dy

    def normal(self, xy, share=1.0):
        dx, dy = self.slope(xy)
        d = (np.asarray(xy, float) - self.centre) / self.radius
        return unit(np.stack([-dx * share + d[..., 0], -dy * share + d[..., 1], np.ones_like(dx)], -1))

    def at(self, xy, lift=0.0):
        xy = np.asarray(xy, float)
        return np.concatenate([xy, (self.height(xy) + self.drop(xy) + lift)[..., None]], -1)

    def on_water(self, xy, lift=0.0):
        xy = np.asarray(xy, float)
        return np.concatenate([xy, (self.drop(xy) + lift)[..., None]], -1)

    def grid(self, step=None):
        x0, x1, y0, y1 = self.area
        step = step or self.step
        x, y = np.meshgrid(np.arange(x0, x1 + step, step), np.arange(y0, y1 + step, step), indexing="ij")
        n, m = x.shape
        i = np.arange(n * m).reshape(n, m)
        quads = np.stack([i[:-1, :-1], i[1:, :-1], i[1:, 1:], i[:-1, 1:]], -1).reshape(-1, 4)
        return np.stack([x.ravel(), y.ravel()], 1), quads


def spots(area, spacing, seed=0, jitter=0.85):
    """Points of a shuffled grid: even, without rows."""
    rng = np.random.default_rng(seed)
    x0, x1, y0, y1 = area
    x, y = np.meshgrid(np.arange(x0, x1, spacing), np.arange(y0, y1, spacing * 0.87), indexing="ij")
    x = x + (np.arange(x.shape[1]) % 2)[None] * spacing * 0.5
    p = np.stack([x.ravel(), y.ravel()], 1)
    return p + rng.uniform(-0.5, 0.5, p.shape) * spacing * jitter


def keep(points, chance, seed=0):
    return points[np.random.default_rng(seed + 991).uniform(0, 1, len(points)) < chance]


def apart(points, sizes, taken=(), limit=None):
    """Thins points so that none is closer to another than the sum of their sizes. taken: (xy, size) already placed."""
    out, r = [np.asarray(t[0], float) for t in taken], [t[1] for t in taken]
    first = len(out)
    kept = []
    for i, p in enumerate(points):
        s = sizes[i] if np.ndim(sizes) else sizes
        if out and (np.hypot(*(np.array(out) - p).T) < np.array(r) + s).any():
            continue
        out.append(p)
        r.append(s)
        kept.append(i)
        if limit and len(out) - first >= limit:
            break
    return np.array(kept, int)


def place(land, name, sources, xy, count, seed=0, size=(0.8, 1.2), wide=(0.9, 1.1), lean=0.35, pick=None, sink=0.0, water=False, tilt=0.0, turn=None, **attrs):
    """Scatters the models of a library on the land. count: number of models in it. Returns the object (None if empty)."""
    xy = np.asarray(xy, float).reshape(-1, 2)
    if not len(xy):
        return None
    rng = np.random.default_rng(seed)
    n = len(xy)
    up = land.normal(xy, 0.0 if water else lean) + rng.normal(0, tilt, (n, 3)) if tilt else land.normal(xy, 0.0 if water else lean)
    s = rng.uniform(*size, n) if isinstance(size, tuple) else np.broadcast_to(np.asarray(size, float), (n,))
    w = rng.uniform(*wide, n)
    scale = np.stack([s * w, s * w, s], 1)
    p = land.on_water(xy, -sink) if water else land.at(xy, -sink)
    yaw = rng.uniform(0, TAU, n) if turn is None else np.asarray(turn, float)
    pick = rng.integers(0, count, n) if pick is None else pick
    return K.scatter(name, sources, p, K.quats(up, yaw), scale, pick, vary=rng.uniform(0, 1, n), **attrs)


# ------------------------------------------------------------------ ground
PALETTE = dict(
    grass_dark="#2c7a3e",
    grass="#5fae3c",
    grass_light="#a6d049",
    meadow="#c9d85a",
    soil="#80603f",
    path="#c79f6c",
    sand="#f0d9a2",
    sand_wet="#b9955f",
    litter="#8a6a3a",
    rock="#8b8f8d",
    sea_floor="#d9cf9d",
    sea_deep="#1f6f73",
    snow="#f2f8fb",
)


def ground_layers(land, xy, palette=None, trees=None, path=None, dryness=0.0, beach=0.55, rock_slope=0.75, snow=0.0, seed=3):
    """What the ground is made of at each point: a dict of masks, and its colour."""
    pal = {k: np.array(K.col(v)) for k, v in dict(PALETTE, **(palette or {})).items()}
    h = land.height(xy)
    dx, dy = land.slope(xy)
    steep = np.hypot(dx, dy)
    n1, n2, n3 = K.fbm(xy, 0.13, 3, seed), K.fbm(xy, 0.5, 3, seed + 5), K.noise(xy, 2.3, seed + 9)
    under = smooth(0.0, 0.05, -h)
    sand = smooth(beach, beach * 0.35, h + (n2 - 0.5) * beach * 0.7)
    rock = smooth(rock_slope, rock_slope * 1.45, steep + (n2 - 0.5) * 0.35) * (1 - under)
    shade = np.zeros(len(xy))
    if trees is not None and len(trees[0]):
        for p, r in zip(*trees):
            shade = np.maximum(shade, smooth(r * 1.15, r * 0.35, np.hypot(*(xy - p).T)))
    trail = np.zeros(len(xy))
    if path is not None:
        c = K.curve(np.concatenate([np.asarray(path, float), np.zeros((len(path), 1))], 1), 14)[:, :2]
        d = np.full(len(xy), 1e9)
        for q in c:
            d = np.minimum(d, np.hypot(*(xy - q).T))
        trail = smooth(0.62, 0.2, d + (n2 - 0.5) * 0.5) * (1 - under)
    lush = np.clip(0.9 - dryness + (n1 - 0.5) * 0.9, 0, 1) * (1 - sand) * (1 - rock) * (1 - trail * 0.95)
    c = pal["grass"] + (pal["grass_light"] - pal["grass"]) * smooth(0.4, 0.68, n1)[:, None]
    c = c + (pal["meadow"] - c) * (smooth(0.55, 0.75, n2) * 0.45 + dryness * 0.8).clip(0, 1)[:, None]
    c = c + (pal["grass_dark"] - c) * (smooth(0.5, 0.25, n1) * 0.55)[:, None]
    c = c + (pal["litter"] * 0.8 + pal["grass_dark"] * 0.4 - c) * (shade * 0.55)[:, None]
    c = c + (pal["path"] - c) * trail[:, None]
    c = c + (pal["rock"] - c) * rock[:, None]
    s = pal["sand"] * (0.94 + 0.12 * n3[:, None])
    c = c + (s - c) * sand[:, None]
    wet = smooth(0.13, 0.03, h) * (1 - rock)
    c = c + (pal["sand_wet"] - c) * (wet * (1 - under * 0.6))[:, None]
    floor = pal["sea_floor"] + (pal["sea_deep"] - pal["sea_floor"]) * smooth(0.15, 1.7, -h)[:, None]
    weed = smooth(0.52, 0.66, K.fbm(xy, 0.55, 3, seed + 21)) * smooth(0.18, 0.5, -h)
    floor = floor + (np.array(K.col("#2e7f58")) - floor) * (weed * 0.75)[:, None]
    c = c + (floor - c) * under[:, None]
    white = np.zeros(len(xy))
    if snow:
        white = (
            smooth(0.62, 0.48, steep + (n2 - 0.5) * 0.3) * smooth(0.02, 0.1, h) * smooth(1 - snow - 0.1, 1 - snow + 0.12, n1 * 0.45 + 0.55 * n2 + snow * 0.4)
        )
        c = c + (pal["snow"] - c) * white[:, None]
        lush = lush * (1 - white)
    return dict(
        h=h, steep=steep, sand=sand, rock=rock, shade=shade, trail=trail, lush=lush, wet=wet, depth=np.maximum(0, -h), snow=white, color=c, n1=n1, n2=n2
    )


def ground_material(name="EVO_Ground", caustics=1.0, grain=1.0):
    """The painted colour, then what the eye finds closer: soil and crumbs, sand ripples, cracks of the rock, light nets under water."""
    b = K.Shader(name)
    p = b.position()
    c = b.attr("paint")
    sand, rock, trail, wet, depth, white = (b.value(k) for k in ("sand", "rock", "trail", "wet", "depth", "snow"))
    fine, mid = b.noise(p, 22.0, detail=3.0, rough=0.7), b.noise(p, 4.5, detail=4.0, rough=0.6)
    c = b.hsv(c, h=0.5 + (mid - 0.5) * 0.05, s=1.0, v=0.72 + fine * 0.32 * grain + mid * 0.24)
    x, y, z = b.xyz(p)
    # Sand: wind ripples and shell bits.
    ripple = b.math("SINE", x * 9.0 + y * 17.0 + b.noise(p, 1.1, detail=2.0) * 16.0) * 0.5 + 0.5
    shells = b.smooth(0.1, 0.05, b.cells(p, 6.0)) * b.smooth(0.72, 0.9, b.xyz(b.cells(p, 6.0, out="Color"))[0]) * sand
    c = b.blend(shells * 0.8, c, "#fff4e2")
    # Trails and bare soil: pebbles.
    stones = b.smooth(0.26, 0.2, b.cells(p, 7.5)) * b.smooth(0.55, 0.75, b.xyz(b.cells(p, 7.5, out="Color"))[1]) * trail
    c = b.blend(stones, c, b.blend(b.xyz(b.cells(p, 7.5, out="Color"))[2], "#8f8577", "#d8cdb8"))
    # Rock: cracks and layers.
    bent = b.vec("ADD", p, b.tint(b.noise(p, 0.9, detail=3.0, color=True), 1.5))
    crack = (
        b.smooth(0.045, 0.0, b.cells(b.scale(bent, (1.0, 1.0, 0.45)), 1.25, feature="DISTANCE_TO_EDGE"))
        * b.smooth(0.42, 0.6, b.noise(p, 1.7, detail=2.0))
        * rock
    )
    layer = b.noise(b.vec("ADD", b.join(x * 0.5, y * 0.5, z * 4.2), b.tint(b.noise(p, 1.1, detail=2.0, color=True), 1.6)), 1.0, detail=4.0, rough=0.65)
    c = b.blend(rock * b.smooth(0.42, 0.6, layer) * 0.45, c, "#b9b7aa")
    c = b.blend(crack * 0.7, c, "#4b4a45")
    height = (fine * 0.35 + mid * 0.5) * (1.0 - sand) + ripple * sand * 0.28 * (1.0 - wet) + stones * 0.9 - crack * 1.2 + layer * rock * 0.8
    # Under water: nets of light on the bottom, fading with depth.
    if caustics:
        warp = b.vec("ADD", p, b.tint(b.noise(p, 1.6, detail=2.0, color=True), 0.55))
        net = b.smooth(0.11, 0.0, b.cells(b.scale(warp, (1, 1, 0.1)), 2.5, feature="DISTANCE_TO_EDGE"))
        net2 = b.smooth(0.14, 0.0, b.cells(b.scale(warp, (1, 1, 0.1)), 4.1, feature="DISTANCE_TO_EDGE"))
        k = b.smooth(0.02, 0.16, depth) * b.smooth(1.7, 0.35, depth) * caustics
        c = b.blend((net * 0.65 + net2 * 0.35) * k * 0.75, c, "#fbffe9", "ADD")
    sparkle = b.smooth(0.045, 0.0, b.cells(p, 40.0)) * white
    c = b.blend(sparkle * 0.6, c, "#ffffff", "ADD")
    rough = b.lerp(wet * b.smooth(0.12, 0.0, depth), 0.9, 0.25)
    return b.finish(b.surface(c, rough=rough, spec=0.3, normal=b.bump(height, 0.5 * grain, 0.045)))


def ground(land, layers=None, material=None, **options):
    """Ground mesh with its layers on the vertices."""
    xy, quads = land.grid()
    layers = layers(xy) if callable(layers) else ground_layers(land, xy, **options)
    attrs = {k: layers[k] for k in ("sand", "rock", "trail", "wet", "depth", "snow")}
    m = K.make_mesh("ground", land.at(xy), quads=quads, attrs=dict(attrs, paint=layers["color"]), material=material or ground_material())
    return K.add_object("ground", m)


# ------------------------------------------------------------------ water
def water_material(
    name="EVO_Water",
    shallow="#b4f5e0",
    middle="#2cc4ac",
    deep="#0c7f80",
    abyss="#07596a",
    clear=0.3,
    foam="#f4fffb",
    wave=0.55,
    reach=1.9,
    sky="#c9f1ef",
    ice=0.0,
    laces=1.0,
    edge_width=0.055,
):
    """Clear water: the bottom shows through the shallows and sinks into jade then teal with depth; foam laces at the shore."""
    b = K.Shader(name)
    p = b.position()
    depth = b.value("depth")
    d = depth / reach
    c = b.ramp(d, [(0.0, shallow), (0.22, middle), (0.6, deep), (1.0, abyss)])
    # How much of the bottom the water hides.
    veil = b.clamp(clear * 0.35 + b.math("POWER", b.smooth(-0.05, 0.95, d), 0.62) * 0.92)
    warp = b.noise(p, 1.4, detail=2.0)
    ripples = b.noise(b.scale(p, (1.0, 2.3, 1.0)), 2.4, detail=3.0, rough=0.55, distort=0.8)
    small = b.noise(p, 9.0, detail=2.0)
    normal = b.bump(ripples * 0.8 + small * 0.2, wave * 0.5, 0.06)
    # Foam: a bright edge, then laces parallel to the shore.
    edge = b.smooth(edge_width, edge_width * 0.27, depth + (small - 0.5) * edge_width)
    lace = b.math("SINE", depth * 34.0 + warp * 9.0) * 0.5 + 0.5
    lace = b.smooth(0.82, 0.97, lace) * b.smooth(0.42, 0.06, depth) * b.smooth(0.42, 0.62, b.noise(p, 3.2, detail=3.0))
    froth = b.clamp(edge * 0.9 + lace * 0.8 * laces)
    body = b.over(0.45, b.diffuse(c, normal), b.light(c, 0.55))
    seen = b.over(veil, b.clear(b.blend(b.smooth(0.0, 0.5, d), "#f2fffb", "#9fe6d6")), body)
    shine = b.over(b.math("MULTIPLY", b.facing(0.22, normal), 0.75, clamp=True), seen, b.glossy(sky, 0.06, normal))
    foamy = b.over(froth, shine, b.over(0.35, b.diffuse(foam), b.light(foam, 0.7)))
    if ice:
        plates = b.cells(b.vec("ADD", p, b.tint(b.noise(p, 1.2, color=True), 0.5)), 0.85, feature="DISTANCE_TO_EDGE")
        sheet = b.smooth(0.03, 0.07, plates) * b.smooth(1 - ice, 1 - ice + 0.12, b.noise(p, 0.35, detail=3.0) * 0.5 + b.smooth(1.4, 0.0, depth) * 0.75)
        frozen = b.surface(
            b.blend(b.noise(p, 3.0, detail=4.0), "#bfe6f2", "#f4fbff"), rough=0.32, spec=0.5, normal=b.bump(b.noise(p, 6.0, detail=3.0), 0.2, 0.02)
        )
        foamy = b.over(sheet, foamy, frozen)
    return b.finish(b.over(b.ray("Is Shadow Ray"), foamy, b.clear()))


def water(land, material=None, step=0.14, margin=0.12):
    """Water sheet, cut where the ground rises above it. Its depth is on the vertices."""
    xy, quads = land.grid(step)
    h = land.height(xy)
    quads = quads[(h[quads] < margin).any(1)]
    used, index = np.unique(quads, return_inverse=True)
    m = K.make_mesh(
        "water", land.on_water(xy[used]), quads=index.reshape(-1, 4), attrs=dict(depth=np.maximum(-h[used], 0)), material=material or water_material()
    )
    return K.add_object("water", m)


# ------------------------------------------------------------------ air
def cloud(name="cloud", seed=1, size=2.0, puffs=9, material=None, flat=0.55, detail=0.13):
    """Soft cumulus: a smooth union of balls, flat underneath."""
    rng = np.random.default_rng(seed)
    c = np.stack([rng.normal(0, 0.62, puffs) * size, rng.normal(0, 0.3, puffs) * size, np.abs(rng.normal(0.12, 0.16, puffs)) * size], 1)
    r = size * rng.uniform(0.3, 0.56, puffs) * (1 - 0.35 * np.abs(c[:, 0]) / size)
    r = np.maximum(r, size * 0.16)

    def field(p):
        d = np.full(len(p), 1e9)
        for q, s in zip(c, r):
            d = K.smin(d, np.linalg.norm(p - q, axis=1) - s, size * 0.16)
        d = d - (K.fbm(p, 2.6 / size * 2, 3, seed) - 0.5) * size * 0.16
        return np.maximum(d, -(p[:, 2] + size * 0.16) * flat * 1.4)

    low, high = (c - r[:, None]).min(0) - size * 0.2, (c + r[:, None]).max(0) + size * 0.2
    v, t = K.mesh_field(field, low, high, size * detail * 0.5)
    m = K.make_mesh(name, v, t, material=material)
    return m
