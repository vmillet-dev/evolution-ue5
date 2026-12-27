"""Evolution, 3D universe proposals: plants.

One language for everything that grows: toy-like volumes covered with small solid leaves (no transparent cards).
Attributes on the vertices, read by the materials: tone (random per leaf), shade (1 open, 0 hidden), rise (0 bottom, 1 top
of the plant), and for wood along / around.
"""

import numpy as np

import evo_kit as K
from evo_kit import TAU, unit

UP = np.array([0.0, 0.0, 1.0])


# ------------------------------------------------------------------ materials
def snow_cover(b, amount):
    """How much snow lies on what faces the sky."""
    up = b.xyz(b.normal())[2]
    return b.smooth(0.25, 0.6, up + b.noise(b.position(), 2.2, detail=3.0) * 0.6 - 0.35) * amount


def leaf_material(name, dark, mid, light, light_through=0.3, rough=0.55, warm=None, vary=0.5, snow=0.0, painted=False):
    """Leaves: colour from hidden and low (dark) to open and high (light), a shade of its own per leaf and per plant."""
    b = K.Shader(name)
    tone, shade, rise = b.value("tone"), b.value("shade"), b.value("rise")
    plant = b.value("vary", "INSTANCER")
    t = shade * 0.62 + rise * 0.3 + (tone - 0.5) * 0.34
    c = b.ramp(t, [(0.0, dark), (0.5, mid), (0.95, light)])
    if warm:
        c = b.blend(b.smooth(0.55, 1.0, plant * 0.7 + tone * 0.5) * 0.7, c, warm)
    c = b.hsv(c, h=0.5 + (plant - 0.5) * 0.05 * vary * 2 + (tone - 0.5) * 0.02, s=1.0, v=0.9 + (plant - 0.5) * 0.35 * vary + (tone - 0.5) * 0.22)
    normal = None
    if painted:
        # Leaves painted as dabs on smooth volumes: a texture, not a shape.
        p = b.local()
        q = b.vec("ADD", p, b.tint(b.noise(p, 5.0, color=True), 0.16))
        dab = b.cells(b.scale(q, (1.0, 1.0, 1.5)), 5.6)
        shade_ = b.xyz(b.cells(b.scale(q, (1.0, 1.0, 1.5)), 5.6, out="Color"))[0]
        edge = b.smooth(0.34, 0.62, dab)
        c = b.hsv(c, h=0.5 + (shade_ - 0.5) * 0.04, v=0.78 + shade_ * 0.5)
        c = b.blend(edge * 0.55, c, b.tint(c, 0.5))
        c = b.hsv(c, v=0.9 + b.noise(b.scale(p, (22.0, 22.0, 5.0)), 1.0, detail=3.0) * 0.22)
        normal = b.bump(1.0 - edge, 0.35, 0.05)
    if snow:
        c = b.blend(snow_cover(b, snow), c, "#f3f9fd")
    surface = b.surface(c, rough=rough, spec=0.25, normal=normal)
    if light_through:
        surface = b.over(light_through, surface, b.translucent(b.hsv(c, h=0.485, s=1.1, v=1.5)))
    return b.finish(surface)


def bark_material(name, dark, light, moss="#3f7030", moss_amount=0.5, streak=9.0, marks=None, foot=0.35, along=2):
    """Bark: grain with relief along an axis, moss climbing from the foot (foot: how much the height counts). marks: dark lenticels (birch)."""
    b = K.Shader(name)
    p = b.local()
    grain = b.noise(b.scale(p, [streak * (0.16 if i == along else 1.0) for i in range(3)]), 1.0, detail=3.0, rough=0.6, distort=0.6)
    fine = b.noise(p, 26.0, detail=2.0)
    c = b.ramp(grain * 0.75 + fine * 0.25, [(0.3, dark), (0.72, light)])
    height = grain * 0.8 + fine * 0.2
    if marks:
        m = b.smooth(0.62, 0.7, b.noise(b.scale(p, (3.0, 3.0, 17.0)), 1.0, detail=2.0, rough=0.6))
        c = b.blend(m, c, marks)
    if moss_amount:
        z = b.xyz(p)[2]
        n = b.xyz(b.normal())[2]
        m = b.smooth(0.45, 0.62, b.noise(p, 5.0, detail=3.0) + n * 0.25 + b.smooth(0.9, 0.0, z) * foot - 0.18) * moss_amount
        c = b.blend(m, c, b.blend(b.smooth(0.3, 0.7, fine), moss, "#86ad45"))
    c = b.tint(c, b.lerp(b.value("shade"), 0.55, 1.0))
    return b.finish(b.surface(c, rough=0.85, spec=0.15, normal=b.bump(height, 0.55, 0.03)))


def plain_material(name, rough=0.6, light_through=0.0, spec=0.3, vary=0.0, sheen=0.0, glow=0.0):
    """Colour painted on the vertices (attribute paint). glow: light of its own at night."""
    b = K.Shader(name)
    c = b.attr("paint")
    if vary:
        c = b.hsv(c, h=0.5 + (b.value("vary", "INSTANCER") - 0.5) * vary, s=1.0, v=0.92 + b.value("vary", "INSTANCER") * 0.16)
    s = b.surface(c, rough=rough, spec=spec, sheen=sheen, glow=b.blend(0.45, b.hsv(c, s=1.3, v=1.2), "#4aa8ff") if glow else None, glow_strength=glow)
    if light_through:
        s = b.over(light_through, s, b.translucent(b.hsv(c, s=1.05, v=1.35)))
    return b.finish(s)


# ------------------------------------------------------------------ wood
def trunk(parts, path, radii, sides=12, lobes=5, flare=0.35, slot=1, seed=0, shade=1.0):
    path = K.curve(path, 6)
    r = np.interp(np.linspace(0, 1, len(path)), np.linspace(0, 1, len(radii)), radii)
    v, t, n, along, around = K.tube(path, r, sides)
    if lobes:
        ph = np.random.default_rng(seed).uniform(0, TAU)
        k = 1 + flare * np.maximum(0, np.cos(around * TAU * lobes + ph)) * np.exp(-along * 13)
        centre = np.repeat(path, sides, 0)
        centre = np.concatenate([centre, path[:1], path[-1:]])
        v = centre + (v - centre) * k[:, None]
        n = K.vertex_normals(v, t)
    parts.add(v, t, n, slot=slot, shade=shade, along=along, around=around)


# ------------------------------------------------------------------ crowns
def clump_leaves(
    parts,
    centres,
    radii,
    size,
    density=1.0,
    seed=0,
    hang=0.45,
    squash=0.86,
    crown=None,
    soft=0.65,
    low=-0.75,
    slot=0,
    aspect=0.62,
    fold=0.2,
    stick=(0.92, 1.04),
    core=True,
    shape=0.52,
    rise_range=None,
    sharp=False,
):
    """Leaves shingled over round clumps, leaning outwards and down. Dark cores close the volume; creases between clumps are darker."""
    rng = np.random.default_rng(seed)
    centres, radii = np.asarray(centres, float), np.asarray(radii, float)
    crown = centres.mean(0) if crown is None else np.asarray(crown, float)
    axes = np.array([1.0, 1.0, squash])
    if density == 0:  # painted volumes: the clumps themselves, softly faceted
        low_z, high_z = (centres[:, 2] - radii).min(), (centres[:, 2] + radii).max()
        for i, (c, r) in enumerate(zip(centres, radii)):
            iv, it = K.ico(3)
            bulge = 1.0 + (K.fbm(iv + i * 3.1 + seed, 1.7, 2, seed) - 0.5) * 0.34
            p = c + iv * axes * (r * 1.06 * bulge)[:, None]
            gap = np.full(len(p), 9.0)
            for j, (cj, rj) in enumerate(zip(centres, radii)):
                if j != i:
                    gap = np.minimum(gap, np.linalg.norm((p - cj) / axes, axis=1) / rj - 1)
            parts.add(
                p,
                it,
                None,
                slot=slot,
                tone=0.5,
                shade=np.clip(0.3 + 0.7 * K.smooth(-0.05, 0.6, gap), 0, 1) * K.smooth(-1.0, 0.35, iv[:, 2]),
                rise=np.clip((p[:, 2] - low_z) / (high_z - low_z), 0, 1),
            )
        return
    low_z = (centres[:, 2] - radii * squash).min() if rise_range is None else rise_range[0]
    high_z = (centres[:, 2] + radii * squash).max() if rise_range is None else rise_range[1]
    for i, (c, r) in enumerate(zip(centres, radii)):
        n = max(12, int(density * 34.0 * r * r / (size * size)))
        d = K.fibonacci(n, seed * 31 + i, 0.55)
        d = d[d[:, 2] > low]
        k = rng.uniform(*stick, len(d))
        p = c + d * axes * (r * k)[:, None]
        # How far each leaf is from the other clumps: hidden ones go, those in the creases are shaded.
        gap = np.full(len(p), 9.0)
        for j, (cj, rj) in enumerate(zip(centres, radii)):
            if j != i:
                gap = np.minimum(gap, np.linalg.norm((p - cj) / axes, axis=1) / rj - 1)
        keep = gap > -0.1
        p, d, gap = p[keep], d[keep], gap[keep]
        if not len(p):
            continue
        out = unit(d * 0.7 + unit(p - crown) * 0.45)
        axis = unit(d * (1 - hang) * 0.75 + np.array([0, 0, -1.0]) * hang + rng.normal(0, 0.3, p.shape))
        s = size * rng.uniform(0.75, 1.25, len(p))
        v, t, nf, _, index = K.leaves(
            p - axis * s[:, None] * 0.35, axis, unit(d + rng.normal(0, 0.2, p.shape)), s, s * aspect, fold=fold, shape=shape, sharp=sharp
        )
        nrm = unit(nf * (1 - soft) + out[index] * soft)
        shade = np.clip(0.25 + 0.75 * K.smooth(-0.05, 0.55, gap), 0, 1) * K.smooth(-0.95, 0.35, d[:, 2])
        rise = np.clip((p[:, 2] - low_z) / max(high_z - low_z, 1e-6), 0, 1)
        parts.add(v, t, nrm, slot=slot, tone=rng.uniform(0, 1, len(p))[index], shade=shade[index], rise=rise[index])
        if core:
            iv, it = K.ico(2)
            parts.add(c + iv * axes * r * 0.86, it, iv, slot=slot, tone=0.3, shade=0.0, rise=0.1)


def broad_tree(
    seed=1,
    height=3.4,
    spread=1.25,
    clumps=7,
    leaf=0.23,
    bole=0.15,
    lean=0.12,
    materials=(),
    crown_at=0.66,
    density=1.0,
    squash=0.86,
    aspect=0.74,
    flat=0.0,
    hang=0.4,
):
    """Round broadleaf tree: a flared bole, limbs, and a crown of several clumps."""
    rng = np.random.default_rng(seed)
    parts = K.Parts()
    top = np.array([rng.normal(0, lean), rng.normal(0, lean), height * crown_at])
    centres, radii = [top], [spread * 0.62]
    for i in range(clumps):
        a = TAU * i / clumps + rng.uniform(-0.3, 0.3)
        up = rng.uniform(-0.25, 0.75) * (1 - flat)
        reach = spread * rng.uniform(0.52, 0.72) * (1 - 0.45 * max(0, up))
        centres.append(top + np.array([np.cos(a) * reach, np.sin(a) * reach, up * spread * 0.62]))
        radii.append(spread * rng.uniform(0.38, 0.52))
    centres.append(top + np.array([rng.normal(0, 0.12), rng.normal(0, 0.12), spread * 0.55 * (1 - flat)]))
    radii.append(spread * 0.46)
    centres, radii = np.array(centres), np.array(radii)
    foot = np.zeros(3)
    knee = np.array([top[0] * 0.2 + rng.normal(0, 0.05), top[1] * 0.2 + rng.normal(0, 0.05), top[2] * 0.42])
    trunk(parts, [foot - UP * 0.1, foot + UP * 0.12, knee, top * np.array([0.8, 0.8, 0.88])], [bole * 1.9, bole * 1.25, bole * 0.95, bole * 0.55], seed=seed)
    for c, r in zip(centres[1:], radii[1:]):
        start = knee + (top - knee) * rng.uniform(0.15, 0.6)
        mid = (start + c) * 0.5 - UP * 0.06
        trunk(parts, [start, mid, c], [bole * 0.5, bole * 0.36, bole * 0.16], sides=7, lobes=0, seed=seed, shade=0.6)
    clump_leaves(parts, centres, radii, leaf, density, seed, squash=squash, crown=top, aspect=aspect, hang=hang)
    return parts.mesh("broad", materials)


def conifer(seed=1, height=3.6, spread=1.0, whorls=12, materials=(), bole=0.1, droop=0.3, needle=0.27, start=0.16):
    """Layered conifer: boughs of solid sprigs, lighter at the tips."""
    rng = np.random.default_rng(seed)
    parts = K.Parts()
    lean = np.array([rng.normal(0, 0.04), rng.normal(0, 0.04), 0]) * height
    trunk(
        parts,
        [[0, 0, -0.1], [0, 0, 0.1], lean * 0.4 + UP * height * 0.5, lean + UP * height * 0.98],
        [bole * 1.7, bole * 1.15, bole * 0.7, bole * 0.12],
        seed=seed,
        sides=9,
    )
    base, axis, normal, size, tone, shade, rise, out = [], [], [], [], [], [], [], []
    for w in range(whorls):
        s = w / (whorls - 1)
        z = height * (start + (0.97 - start) * s**0.93)
        reach = spread * ((1 - s) ** 0.82 * 0.95 + 0.08) * rng.uniform(0.9, 1.08)
        count = int(round(K.mix(11, 5, s)))
        turn = rng.uniform(0, TAU)
        for k in range(count):
            a = turn + TAU * k / count + rng.normal(0, 0.1)
            d = np.array([np.cos(a), np.sin(a), 0.0])
            side = np.array([-np.sin(a), np.cos(a), 0.0])
            r = reach * rng.uniform(0.86, 1.1)
            origin = lean * s + UP * z
            steps = max(3, int(round(r / needle * 1.75)))
            for i in range(steps):
                t = (i + 0.8) / steps
                p = origin + d * r * t + UP * (0.12 * r * t - droop * r * t**2 * (1.25 - 0.5 * s))
                slope = unit(d + UP * (0.12 - 2 * droop * t))
                for sgn in (-1, 1):
                    base.append(p)
                    axis.append(slope * 0.72 + side * sgn * 0.78 + rng.normal(0, 0.09, 3))
                    normal.append(UP + d * 0.35 + side * sgn * 0.25)
                    size.append(needle * K.mix(1.25, 0.72, t) * rng.uniform(0.85, 1.15) * K.mix(1.0, 0.75, s))
                    tone.append(rng.uniform())
                    shade.append(K.mix(0.12, 1.0, t**0.8))
                    rise.append(s)
                    out.append(d + UP * 0.75)
                base.append(p + UP * 0.015)
                axis.append(slope + rng.normal(0, 0.08, 3))
                normal.append(UP + d * 0.3)
                size.append(needle * K.mix(1.05, 0.85, t) * K.mix(1.0, 0.8, s))
                tone.append(rng.uniform())
                shade.append(K.mix(0.2, 1.0, t))
                rise.append(s)
                out.append(d + UP * 0.9)
    size = np.array(size)
    v, t, nf, _, index = K.leaves(np.array(base), np.array(axis), np.array(normal), size, size * 0.5, fold=0.16, curl=0.25, shape=0.4, sharp=True)
    nrm = unit(nf * 0.45 + unit(np.array(out))[index] * 0.55)
    parts.add(v, t, nrm, tone=np.array(tone)[index], shade=np.array(shade)[index], rise=np.array(rise)[index])
    # Dark heart: a cone closing the view between the boughs.
    rings = np.linspace(start * 0.9, 0.93, 6)
    path = np.array([lean * s + UP * height * s for s in rings])
    cv, ct, cn, _, _ = K.tube(path, [spread * 0.55 * (1 - s) ** 0.85 + 0.02 for s in np.linspace(0, 1, 6)], 9)
    parts.add(cv, ct, cn, tone=0.2, shade=0.0, rise=0.0)
    return parts.mesh("conifer", materials)


def conifer_painted(seed=1, height=3.6, spread=1.0, skirts=7, materials=(), bole=0.1):
    """Conifer in stacked skirts with a scalloped hem: few triangles, a painted texture does the rest."""
    rng = np.random.default_rng(seed)
    parts = K.Parts()
    trunk(
        parts, [[0, 0, -0.1], [0, 0, 0.1], [0, 0, height * 0.5], [0, 0, height * 0.95]], [bole * 1.7, bole * 1.15, bole * 0.7, bole * 0.15], seed=seed, sides=9
    )
    n = 48
    for w in range(skirts):
        s = w / (skirts - 1)
        z = height * K.mix(0.16, 0.86, s)
        r = spread * (1 - s) ** 0.85 * 0.98 + 0.12
        h = height * K.mix(0.3, 0.17, s)
        a = np.arange(n) / n * TAU + rng.uniform(0, 1)
        hem = 1 + 0.13 * np.cos(a * 8 + w) * (1 - 0.3 * s)
        rows = []
        # From the tip to the scalloped hem, then back under it.
        for t, wide, fall in ((0.0, 0.02, 0.0), (0.3, 0.35, 0.26), (0.62, 0.66, 0.58), (1.0, None, 1.0), (1.0, 0.7, 0.8)):
            rad = r * (hem if wide is None else np.full(n, wide))
            dip = 0.25 * h * (hem - 1) if wide is None else 0.0
            rows.append(np.stack([np.cos(a) * rad, np.sin(a) * rad, np.full(n, z + h - h * fall) - dip], 1))
        v = np.concatenate(rows)
        i, j = np.meshgrid(np.arange(4), np.arange(n), indexing="ij")
        p0, p1 = i * n + j, i * n + (j + 1) % n
        tris = np.concatenate([np.stack([p0, p0 + n, p1 + n], -1).reshape(-1, 3), np.stack([p0, p1 + n, p1], -1).reshape(-1, 3)])
        shade = np.repeat([0.45, 0.7, 0.9, 1.0, 0.05], n)
        parts.add(v, tris, None, tone=0.5, shade=shade, rise=0.15 + 0.7 * s)
    return parts.mesh("conifer", materials)


def birch(seed=1, height=3.5, stems=2, materials=(), leaf=0.16, density=0.72):
    rng = np.random.default_rng(seed)
    parts = K.Parts()
    centres, radii = [], []
    for k in range(stems):
        a = TAU * k / max(stems, 1) + rng.uniform(0, 1)
        foot = np.array([np.cos(a), np.sin(a), 0]) * (0.13 if stems > 1 else 0)
        h = height * rng.uniform(0.86, 1.05)
        tip = foot * 3.2 + UP * h * 0.9 + np.array([rng.normal(0, 0.1), rng.normal(0, 0.1), 0])
        trunk(
            parts,
            [foot - UP * 0.1, foot + UP * 0.2, (foot + tip) * 0.5 + rng.normal(0, 0.04, 3), tip],
            [0.105, 0.08, 0.06, 0.02],
            sides=9,
            lobes=4,
            flare=0.25,
            seed=seed + k,
        )
        for s in np.linspace(0.46, 1.0, 6):
            r = 0.52 * np.sin(np.pi * (0.22 + 0.62 * s)) * rng.uniform(0.85, 1.1)
            b = rng.uniform(0, TAU)
            centres.append(foot + (tip - foot) * s + np.array([np.cos(b), np.sin(b), 0]) * 0.24 * (1.15 - s))
            radii.append(r)
    clump_leaves(parts, centres, radii, leaf, density, seed, hang=0.72, squash=1.12, soft=0.6, aspect=0.7, stick=(0.75, 1.1))
    return parts.mesh("birch", materials)


def willow(seed=1, height=3.3, spread=1.45, materials=(), density=0.9):
    """Weeping tree of the banks: a dome and curtains of leaves."""
    rng = np.random.default_rng(seed)
    parts = K.Parts()
    top = np.array([0.1, 0.0, height * 0.74])
    trunk(parts, [[0, 0, -0.1], [0.02, 0, 0.15], [0.16, 0.05, height * 0.36], top], [0.34, 0.24, 0.17, 0.1], seed=seed)
    centres = [top] + [
        top + np.array([np.cos(a) * spread * 0.5, np.sin(a) * spread * 0.5, rng.uniform(-0.12, 0.14)]) for a in np.linspace(0, TAU, 6, endpoint=False)
    ]
    radii = [spread * 0.56] + [spread * rng.uniform(0.4, 0.5) for _ in range(6)]
    clump_leaves(parts, centres, radii, 0.15, density, seed, hang=0.65, squash=0.62, aspect=0.36, crown=top)
    base, axis, normal, size, shade, out = [], [], [], [], [], []
    for a in np.linspace(0, TAU, 58, endpoint=False) + rng.normal(0, 0.05, 58):
        reach = spread * rng.uniform(0.6, 0.98)
        d = np.array([np.cos(a), np.sin(a), 0])
        side = np.array([-np.sin(a), np.cos(a), 0])
        p = top + d * reach + UP * rng.uniform(-0.3, 0.05)
        fall = rng.uniform(0.75, 1.5) * min(1.0, reach / spread + 0.15)
        steps = int(fall / 0.075)
        for i in range(steps):
            t = i / steps
            q = p + d * 0.12 * np.sin(t * 2) - UP * fall * t
            if q[2] < 0.18:
                break
            for sgn in (-1, 1):
                base.append(q)
                axis.append(-UP * 0.9 + side * sgn * 0.45 + d * rng.uniform(-0.1, 0.3))
                normal.append(d + side * sgn * 0.3)
                size.append(0.125 * rng.uniform(0.8, 1.2) * K.mix(1.0, 0.7, t))
                shade.append(K.mix(0.55, 1.0, t))
                out.append(d + UP * 0.35)
    size = np.array(size)
    v, t, nf, _, index = K.leaves(np.array(base), np.array(axis), np.array(normal), size, size * 0.34, fold=0.15, sharp=True)
    parts.add(v, t, unit(nf * 0.4 + unit(np.array(out))[index] * 0.6), tone=rng.uniform(0, 1, len(size))[index], shade=np.array(shade)[index], rise=0.45)
    return parts.mesh("willow", materials)


def frond(parts, origin, direction, length, leaflets=14, leaflet=0.3, droop=0.9, rise=0.55, slot=0, width=0.18, seed=0, tone=0.5, up=UP, taper=1.6):
    """Arching frond (palm, fern): a rib and two rows of solid leaflets."""
    rng = np.random.default_rng(seed)
    d = unit(np.asarray(direction, float))
    side = unit(np.cross(up, d))
    ts = np.linspace(0, 1, leaflets + 2)
    path = np.array([origin + d * length * t * (1 - 0.18 * t) + up * length * (rise * t - droop * t * t) for t in ts])
    rv, rt, rn, al, ar = K.tube(path, np.linspace(0.035, 0.008, len(path)) * length, 5)
    parts.add(rv, rt, rn, slot=slot, tone=0.9, shade=0.8, rise=0.6)
    tangent = unit(np.gradient(path, axis=0))
    base, axis, normal, size = [], [], [], []
    for i in range(1, leaflets + 2):
        t = ts[i]
        s = leaflet * length * np.sin(np.pi * min(0.97, 0.16 + 0.8 * t)) ** 0.7 * (1.0 if t < 1 else 0.6)
        for sgn in (-1, 1):
            base.append(path[i])
            axis.append(tangent[i] * K.mix(0.55, 1.3, t**taper) + side * sgn - up * 0.12)
            normal.append(np.cross(tangent[i], side) * -1 + side * sgn * 0.25)
            size.append(s * rng.uniform(0.9, 1.1))
    size = np.array(size)
    normal = np.array(normal)
    normal = np.where((normal @ up)[:, None] < 0, -normal, normal)
    v, t, nf, share, index = K.leaves(np.array(base), np.array(axis), normal, size, size * width * 2, fold=0.18, curl=0.22, shape=0.35, sharp=True)
    parts.add(
        v,
        t,
        unit(nf * 0.6 + up * 0.4),
        slot=slot,
        tone=np.clip(tone + rng.uniform(-0.3, 0.3, len(size)), 0, 1)[index],
        shade=0.55 + 0.45 * share,
        rise=0.5 + 0.4 * share,
    )


def palm(seed=1, height=3.6, materials=()):
    rng = np.random.default_rng(seed)
    parts = K.Parts()
    a = rng.uniform(0, TAU)
    lean = np.array([np.cos(a), np.sin(a), 0]) * rng.uniform(0.35, 0.8)
    path = [np.array([0, 0, -0.1]), lean * 0.1 + UP * height * 0.18, lean * 0.45 + UP * height * 0.55, lean + UP * height * 0.88]
    n = 26
    curve = K.curve(path, 9)
    r = 0.105 * (1 - 0.38 * np.linspace(0, 1, len(curve))) * (1 + 0.09 * np.sin(np.linspace(0, n * 1.6, len(curve)) * 2)) + 0.05 * np.exp(
        -np.linspace(0, 1, len(curve)) * 14
    )
    v, t, nn, al, ar = K.tube(curve, r, 10)
    parts.add(v, t, nn, slot=1, shade=0.95, along=al, around=ar)
    top = path[-1]
    for k in range(12):
        b = TAU * k / 12 + rng.normal(0, 0.12)
        ring = k % 2
        frond(
            parts,
            top,
            [np.cos(b), np.sin(b), 0],
            rng.uniform(1.25, 1.55) * (0.9 if ring else 1.0),
            13,
            0.3,
            droop=0.95 if ring == 0 else 0.62,
            rise=0.42 if ring == 0 else 0.72,
            seed=seed * 50 + k,
            width=0.1,
            tone=0.6 if ring else 0.35,
        )
    for k in range(4):
        b = TAU * k / 4 + 0.4
        iv, it = K.ico(2)
        parts.add(top + np.array([np.cos(b) * 0.12, np.sin(b) * 0.12, -0.1]) + iv * 0.085, it, iv, slot=1, shade=0.8)
    return parts.mesh("palm", materials)


def bush(seed=1, size=0.6, materials=(), leaf=0.12, clumps=5, flowers=0, flower_colors=("#f7a8c4", "#fbe3ee"), squash=0.82, density=0.95):
    """Low rounded bush; flowers: number of blossoms on it (slot 2)."""
    rng = np.random.default_rng(seed)
    parts = K.Parts()
    centres = [np.array([0, 0, size * 0.42])]
    radii = [size * 0.56]
    for i in range(clumps):
        a = TAU * i / clumps + rng.uniform(-0.3, 0.3)
        centres.append(np.array([np.cos(a) * size * 0.52, np.sin(a) * size * 0.52, size * rng.uniform(0.22, 0.42)]))
        radii.append(size * rng.uniform(0.33, 0.47))
    clump_leaves(parts, centres, radii, leaf, density, seed, hang=0.3, squash=squash, low=-0.35)
    for i in range(flowers):
        c = rng.integers(len(centres))
        d = unit(rng.normal(0, 1, 3) + UP * 1.1)
        p = centres[c] + d * np.array([1, 1, squash]) * radii[c] * 1.06
        if any(np.linalg.norm((p - centres[j]) / np.array([1, 1, squash])) < radii[j] * 0.98 for j in range(len(centres)) if j != c):
            continue
        blossom(parts, p, d, rng.uniform(0.06, 0.09), flower_colors[rng.integers(len(flower_colors))], slot=2, seed=seed * 97 + i)
    return parts.mesh("bush", materials)


# ------------------------------------------------------------------ flowers and small plants (slot with attribute paint)
def blossom(parts, centre, normal, size, color, petals=5, heart="#f6c945", slot=0, seed=0, cup=0.25, inner=None):
    """Open flower: solid petals around a heart."""
    rng = np.random.default_rng(seed)
    n = unit(np.asarray(normal, float))
    a, b = K.frame(n[None])
    a, b = a[0], b[0]
    ang = np.arange(petals) / petals * TAU + rng.uniform(0, TAU)
    d = np.cos(ang)[:, None] * a + np.sin(ang)[:, None] * b
    v, t, nf, share, _ = K.leaves(
        np.repeat(centre[None], petals, 0),
        d + n * cup,
        np.repeat(n[None], petals, 0) - d * cup,
        size,
        size * min(0.95, 3.6 / petals),
        fold=0.1,
        curl=0.12,
        shape=0.58,
    )
    c = np.array(K.col(color))
    tip = np.array(K.col(inner)) if inner else c * 0.75
    paint = tip + (c - tip) * K.smooth(0.0, 0.6, share)[:, None]
    parts.add(v, t, unit(nf * 0.5 + n * 0.5), slot=slot, paint=paint)
    iv, it = K.ico(1)
    parts.add(centre + n * size * 0.06 + iv * size * 0.24, it, iv, slot=slot, paint=K.col(heart))


def stem(parts, foot, top, radius, color, slot=0, bend=0.0):
    mid = (np.asarray(foot) + np.asarray(top)) * 0.5 + np.array([bend, bend * 0.5, 0])
    path = K.curve([foot, mid, top], 3)
    v, t, n, _, _ = K.tube(path, np.linspace(radius, radius * 0.7, len(path)), 5)
    parts.add(v, t, n, slot=slot, paint=K.col(color))


GREEN, GREEN_LIGHT = "#4d8b2f", "#86b944"


def ground_leaves(parts, foot, count, length, width, color, seed=0, lift=0.8, slot=0, tip=None):
    rng = np.random.default_rng(seed)
    a = np.arange(count) / count * TAU + rng.uniform(-0.3, 0.3, count)
    d = np.stack([np.cos(a), np.sin(a), np.full(count, lift)], 1)
    v, t, nf, share, _ = K.leaves(
        np.repeat(np.asarray(foot, float)[None], count, 0),
        d,
        np.stack([-np.cos(a) * lift, -np.sin(a) * lift, np.ones(count)], 1),
        length * rng.uniform(0.75, 1.2, count),
        width,
        fold=0.22,
        curl=0.35,
    )
    c, e = np.array(K.col(color)), np.array(K.col(tip or GREEN_LIGHT))
    parts.add(v, t, unit(nf * 0.6 + UP * 0.4), slot=slot, paint=c * 0.55 + (e - c * 0.55) * share[:, None])


def flower(kind, seed=1, color="#ffffff", materials=()):
    """Small flowering plants. kinds: daisy, poppy, bell, spike, tulip, umbel, sun."""
    rng = np.random.default_rng(seed)
    parts = K.Parts()
    heads = {"daisy": 4, "poppy": 3, "bell": 3, "spike": 3, "tulip": 3, "umbel": 2, "sun": 1, "cotton": 4}[kind]
    ground_leaves(parts, [0, 0, 0], 7, 0.16, 0.05, GREEN, seed)
    for k in range(heads):
        a = rng.uniform(0, TAU)
        r = rng.uniform(0.02, 0.09) if heads > 1 else 0
        foot = np.array([np.cos(a) * r, np.sin(a) * r, 0])
        h = rng.uniform(0.2, 0.32) * {"daisy": 0.85, "poppy": 1.05, "bell": 1.0, "spike": 1.35, "tulip": 0.95, "umbel": 1.45, "sun": 2.1, "cotton": 0.9}[kind]
        top = foot * 2.0 + np.array([rng.normal(0, 0.02), rng.normal(0, 0.02), h])
        tilt = unit(UP + rng.normal(0, 0.28, 3) + foot * 3)
        stem(parts, foot, top, 0.007 if kind != "sun" else 0.014, GREEN, bend=rng.normal(0, 0.02))
        if kind == "daisy":
            blossom(parts, top, tilt, 0.055, color, 9, "#f4bd2e", seed=seed * 7 + k, cup=0.12, inner=color)
        elif kind == "poppy":
            blossom(parts, top, tilt, 0.07, color, 5, "#2a1a22", seed=seed * 7 + k, cup=0.55)
        elif kind == "sun":
            blossom(parts, top, unit(tilt + np.array([0.6, -0.3, 0])), 0.15, color, 15, "#6b3d17", seed=seed * 7 + k, cup=0.1)
            for q in (0.35, 0.6):
                ground_leaves(parts, foot + (top - foot) * q, 3, 0.17, 0.1, GREEN, seed + int(q * 10), 0.2)
        elif kind == "cotton":
            d = K.fibonacci(16, seed + k, 0.4)
            v, t, nf, _, _ = K.leaves(np.repeat(top[None], 16, 0), d, np.cross(d, [0.3, 0.2, 1.0]), 0.05, 0.03, fold=0.1, curl=0.3)
            parts.add(v, t, unit(nf * 0.3 + d[np.repeat(np.arange(16), 7)] * 0.7), paint=K.col(color))
        elif kind == "tulip":
            c = np.array(K.col(color))
            a6 = np.arange(6) / 6 * TAU
            d = np.stack([np.cos(a6) * 0.32, np.sin(a6) * 0.32, np.ones(6)], 1)
            v, t, nf, share, _ = K.leaves(
                np.repeat(top[None], 6, 0), d, np.stack([np.cos(a6), np.sin(a6), np.full(6, 0.1)], 1), 0.095, 0.075, fold=-0.25, curl=-0.1
            )
            parts.add(v, t, nf, paint=c * (0.65 + 0.4 * share[:, None]))
        elif kind == "umbel":
            for q in range(9):
                b = TAU * q / 9
                p = top + np.array([np.cos(b) * 0.06, np.sin(b) * 0.06, 0.03 + 0.012 * (q % 3)]) * (0.35 if q == 0 else 1)
                stem(parts, top, p, 0.003, GREEN_LIGHT)
                blossom(parts, p, UP, 0.03, color, 5, "#f7efc0", seed=q, cup=0.2)
        else:
            n = 13 if kind == "spike" else 5
            for q in range(n):
                s = q / n
                b = q * 2.4 + k
                d = np.array([np.cos(b), np.sin(b), 0.15 if kind == "spike" else -0.7])
                p = foot + (top - foot) * (0.42 + 0.58 * s if kind == "spike" else 0.6 + 0.4 * s) + d * 0.014
                c = np.array(K.col(color)) * K.mix(0.85, 1.12, s)
                blossom(
                    parts, p, d, 0.03 * K.mix(1.15, 0.55, s) if kind == "spike" else 0.042, c, 5, "#efe6ff", seed=q + k, cup=0.8 if kind == "spike" else 1.3
                )
    return parts.mesh("flower_" + kind, materials)


def grass_clump(seed=1, count=16, height=0.22, radius=0.07, width=0.016, materials=(), lean=0.35):
    """Tuft of solid blades; colour comes from the ground under it (material grass)."""
    rng = np.random.default_rng(seed)
    a, r = rng.uniform(0, TAU, count), radius * np.sqrt(rng.uniform(0, 1, count))
    foot = np.stack([np.cos(a) * r, np.sin(a) * r, np.zeros(count) - 0.01], 1)
    bend = np.stack([np.cos(a), np.sin(a), np.zeros(count)], 1) * (lean * rng.uniform(0.4, 1.4, count))[:, None] + rng.normal(0, 0.12, (count, 3)) * [1, 1, 0]
    h = height * rng.uniform(0.55, 1.2, count)
    v, t, n, share, index = K.blades(foot, UP + rng.normal(0, 0.05, (count, 3)), bend, h, width * rng.uniform(0.8, 1.3, count))
    return K.make_mesh("grass", v, t, normals=n, attrs=dict(share=share, tone=rng.uniform(0, 1, count)[index]), material=materials[0] if materials else None)


def grass_material(name="EVO_Grass", tip="#c6dd5a", light_through=0.35, snow=0.0):
    """Blades take the colour of the ground they stand on (instance attribute ground), lighter at the tip."""
    b = K.Shader(name)
    ground = b.attr("ground", "INSTANCER")
    share, tone = b.value("share"), b.value("tone")
    c = b.blend(b.smooth(0.0, 0.8, share), b.tint(ground, 0.62), b.tint(ground, 1.3))
    c = b.blend(b.smooth(0.55, 1.0, share) * 0.42, c, tip)
    c = b.hsv(c, h=0.5 + (tone - 0.5) * 0.025, v=0.86 + tone * 0.3)
    if snow:
        c = b.blend(b.smooth(0.35, 0.8, share) * snow, c, "#eef6fb")
    s = b.surface(c, rough=0.6, spec=0.2)
    return b.finish(b.over(light_through, s, b.translucent(b.tint(c, 1.35))))


def fern(seed=1, size=0.45, materials=()):
    rng = np.random.default_rng(seed)
    parts = K.Parts()
    n = 8
    for k in range(n):
        a = TAU * k / n + rng.normal(0, 0.12)
        frond(
            parts,
            np.array([0, 0, 0.02]),
            [np.cos(a), np.sin(a), 0],
            size * rng.uniform(0.85, 1.15),
            11,
            0.3,
            droop=0.85,
            rise=0.95,
            seed=seed * 20 + k,
            width=0.16,
            tone=0.55,
        )
    return parts.mesh("fern", materials)


def reeds(seed=1, materials=(), count=9):
    rng = np.random.default_rng(seed)
    parts = K.Parts()
    a, r = rng.uniform(0, TAU, 22), 0.12 * np.sqrt(rng.uniform(0, 1, 22))
    foot = np.stack([np.cos(a) * r, np.sin(a) * r, np.full(22, -0.15)], 1)
    v, t, n, share, index = K.blades(
        foot,
        np.repeat(UP[None], 22, 0),
        np.stack([np.cos(a), np.sin(a), np.zeros(22)], 1) * rng.uniform(0.1, 0.4, 22)[:, None],
        rng.uniform(0.55, 0.95, 22),
        0.028,
    )
    c0, c1 = np.array(K.col("#3f7a35")), np.array(K.col("#a9c45a"))
    parts.add(v, t, n, paint=c0 + (c1 - c0) * share[:, None])
    for k in range(count // 2):
        b = rng.uniform(0, TAU)
        f = np.array([np.cos(b) * 0.07, np.sin(b) * 0.07, -0.15])
        top = f * [1.8, 1.8, 0] + UP * rng.uniform(0.65, 0.95)
        stem(parts, f, top, 0.008, "#7a9a48")
        head = K.curve([top - UP * 0.02, top + UP * 0.07, top + UP * 0.16], 3)
        hv, ht, hn, _, _ = K.tube(head, [0.012, 0.024, 0.026, 0.026, 0.025, 0.018, 0.006], 7)
        parts.add(hv, ht, hn, paint=K.col("#7b4a24"))
    return parts.mesh("reeds", materials)


def lily(seed=1, materials=(), flower_color="#ffd3e6"):
    """Water lilies: notched pads and a flower."""
    rng = np.random.default_rng(seed)
    parts = K.Parts()
    for k in range(5):
        a, r = rng.uniform(0, TAU), (0.0 if k == 0 else rng.uniform(0.16, 0.34))
        c = np.array([np.cos(a) * r, np.sin(a) * r, 0.006 + 0.004 * k])
        rad = rng.uniform(0.08, 0.14)
        cut = rng.uniform(0, TAU)
        ang = cut + np.linspace(0.28, TAU - 0.28, 16)
        rim = c + np.stack([np.cos(ang) * rad, np.sin(ang) * rad, 0.006 + 0.004 * np.sin(ang * 5)], 1)
        v = np.concatenate([c[None], rim])
        t = np.stack([np.zeros(15, int), np.arange(1, 16), np.arange(2, 17)], 1)
        g = np.array(K.col("#4f9a3c")) * rng.uniform(0.8, 1.15)
        paint = np.concatenate([[np.array(K.col("#9cc65a"))], np.repeat(g[None], 16, 0)])
        parts.add(v, t, np.repeat(UP[None], 17, 0), paint=paint)
        if k == 1:
            blossom(parts, c + UP * 0.02, UP, 0.075, flower_color, 9, "#f8cf4a", seed=seed, cup=0.7, inner="#ff9cc4")
            blossom(parts, c + UP * 0.025, UP, 0.05, flower_color, 7, "#f8cf4a", seed=seed + 1, cup=1.2)
    return parts.mesh("lily", materials)


def mushroom(seed=1, color="#d8432f", materials=(), spots=True):
    """Group of caps, with raised pale warts."""
    rng = np.random.default_rng(seed)
    parts = K.Parts()
    iv, it = K.ico(3)
    size = np.array([0.068, 0.068, 0.06])
    for k in range(4):
        a, r = rng.uniform(0, TAU), (0 if k == 0 else rng.uniform(0.06, 0.11))
        s = 1.0 if k == 0 else rng.uniform(0.4, 0.7)
        f = np.array([np.cos(a) * r, np.sin(a) * r, 0])
        path = np.array([f - UP * 0.01, f + UP * 0.04 * s, f + UP * 0.1 * s])
        v, t, n, _, _ = K.tube(path, np.array([0.024, 0.017, 0.015]) * s, 8)
        parts.add(v, t, n, paint=K.col("#f3e7cf"))
        cap = iv * size * s
        cap[:, 2] = np.where(cap[:, 2] < 0, cap[:, 2] * 0.18, cap[:, 2])
        paint = np.repeat(np.array(K.col(color))[None], len(iv), 0)
        paint[iv[:, 2] < -0.05] = K.col("#ead9b8")
        parts.add(f + UP * 0.1 * s + cap, it, None, paint=paint)
        if spots:
            d = K.fibonacci(30, seed + k, 0.7)
            for q in d[d[:, 2] > 0.16]:
                at, up = f + UP * 0.1 * s + q * size * s, unit(q / size)
                parts.add(*disc(at - up * 0.002 * s, up, 0.0105 * s * rng.uniform(0.6, 1.25), 0.006 * s, 7), None, paint=K.col("#fff6e6"))
    return parts.mesh("mushroom", materials)


def disc(at, up, radius, rise=0.0, sides=8, rings=(1.0, 0.7)):
    """Low dome (rise) or flat disc facing up. Returns vertices and triangles."""
    s, q = K.frame(np.asarray(up, float)[None])
    a = np.arange(sides) / sides * TAU
    ring = np.cos(a)[:, None] * s + np.sin(a)[:, None] * q
    v = np.concatenate([at + ring * radius * r + up * rise * (1 - r * r) for r in rings] + [(at + up * rise)[None]])
    n, k = len(rings), np.arange(sides)
    m = (k + 1) % sides
    t = [np.stack([i * sides + k, i * sides + m, (i + 1) * sides + m], 1) for i in range(n - 1)] + [
        np.stack([i * sides + k, (i + 1) * sides + m, (i + 1) * sides + k], 1) for i in range(n - 1)
    ]
    return v, np.concatenate(t + [np.stack([(n - 1) * sides + k, (n - 1) * sides + m, np.full(sides, n * sides)], 1)])


# ------------------------------------------------------------------ stones
def rock_shape(seed=1, radius=0.4, planes=13, stretch=(1.2, 1.0, 0.8), detail=4, bevel=0.06, rough=0.05):
    """Stone cut by planes, with worn edges."""
    rng = np.random.default_rng(seed)
    v, t = K.ico(detail)
    d = K.fibonacci(planes, seed, 1.3)
    dist = rng.uniform(0.62, 1.0, planes)
    with np.errstate(divide="ignore"):
        cut = np.where(v @ d.T > 1e-3, dist / np.maximum(v @ d.T, 1e-3), 9.0)
    r = np.sort(cut, 1)
    a, b2 = r[:, 0], r[:, 1]
    k = bevel * 4
    h = np.maximum(k - (b2 - a), 0) / k
    rad = np.minimum(a - h * h * k * 0.25, 1.25)
    p = v * rad[:, None] * np.asarray(stretch) * radius
    p = p + v * ((K.fbm(p / radius, 2.2, 3, seed) - 0.5) * rough * 2 * radius)[:, None]
    return p, t


def rock(seed=1, radius=0.4, materials=(), stretch=(1.2, 1.0, 0.8), sink=0.3, group=1, detail=4, planes=13, bevel=0.06):
    rng = np.random.default_rng(seed)
    parts = K.Parts()
    for k in range(group):
        s = 1.0 if k == 0 else rng.uniform(0.35, 0.6)
        a = rng.uniform(0, TAU)
        p, t = rock_shape(seed * 13 + k, radius * s, planes, stretch, detail if k == 0 else 3, bevel)
        c = np.array([np.cos(a), np.sin(a), 0]) * (0 if k == 0 else radius * rng.uniform(0.9, 1.3))
        c[2] = -p[:, 2].min() - radius * s * sink * 2 * stretch[2] * 0.5
        parts.add(p + c, t, None, shade=K.smooth(-0.1, 0.25 * radius, p[:, 2] + c[2]))
    return parts.mesh("rock", materials)


def mesa(seed=1, height=2.2, radius=0.75, materials=(), waist=0.72):
    """Sandstone pillar: ledges of hard layers over softer ones, a flat cap."""
    rng = np.random.default_rng(seed)
    n, m = 64, 60
    a = np.arange(n) / n * TAU
    z = np.linspace(-0.25, height, m)
    s = np.clip(z / height, 0, 1)
    layers = np.cumsum(rng.uniform(0.07, 0.24, 60))
    hard = rng.uniform(-1, 1, 61)[np.searchsorted(layers, z + 0.25)]
    hard = np.convolve(np.pad(hard, 1, mode="edge"), [0.2, 0.6, 0.2], "valid")
    body = 1.25 - (1.25 - waist) * np.sin(np.pi * np.clip(s * 0.62 + 0.02, 0, 1)) + 0.3 * K.smooth(0.8, 0.95, s) * (waist < 0.7)
    ring = np.stack([np.cos(a), np.sin(a)], 1)
    rows = []
    for k in range(m):
        q = np.concatenate([ring * 1.5, np.full((n, 1), z[k] * 0.5)], 1)
        crag = (K.fbm(q + seed, 1.1, 3, seed) - 0.5) * 0.75 + (K.fbm(q + seed, 4.0, 2, seed + 1) - 0.5) * 0.16
        r = radius * (body[k] + 0.09 * hard[k] + crag)
        rows.append(np.concatenate([ring * r[:, None], np.full((n, 1), z[k])], 1))
    top = rows[-1].copy()
    top[:, :2] *= 0.86
    top[:, 2] += 0.05
    v = np.concatenate(rows + [top, [[0, 0, height + 0.07]]])
    i, j = np.meshgrid(np.arange(m), np.arange(n), indexing="ij")
    p0, p1 = i * n + j, i * n + (j + 1) % n
    tris = np.concatenate(
        [
            np.stack([p0, p1, p1 + n], -1).reshape(-1, 3),
            np.stack([p0, p1 + n, p0 + n], -1).reshape(-1, 3),
            np.stack([m * n + np.arange(n), m * n + (np.arange(n) + 1) % n, np.full(n, (m + 1) * n)], 1),
        ]
    )
    parts = K.Parts()
    parts.add(v, tris, None, shade=K.smooth(-0.1, 0.4, v[:, 2]))
    return parts.mesh("mesa", materials)


def rock_material(
    name="EVO_Rock", dark="#5e6468", light="#a7aba2", warm="#c2a582", moss="#2f5a26", moss_light="#9dbb4c", moss_amount=0.95, strata=0.5, snow=0.0
):
    """Stone: strata and grain with relief, worn light edges, moss and lichen on what faces the sky."""
    b = K.Shader(name)
    p = b.local()
    big = b.noise(p, 2.4, detail=4.0, rough=0.6)
    fine = b.noise(p, 16.0, detail=3.0, rough=0.65)
    x, y, z = b.xyz(p)
    layer = b.noise(b.join(x * 0.6, y * 0.6, z * 9.0 + big * 3.0), 1.0, detail=2.0)
    c = b.ramp(big * 0.55 + fine * 0.25 + layer * 0.2 * strata * 2, [(0.32, dark), (0.62, light)])
    c = b.blend(b.smooth(0.5, 0.7, b.noise(p, 1.3, detail=2.0)) * 0.4, c, warm)
    edge = b.smooth(0.505, 0.56, b.pointiness())
    c = b.blend(edge * 0.55, c, "#d9d8cc")
    crease = b.smooth(0.495, 0.45, b.pointiness())
    c = b.blend(crease * 0.6, c, b.tint(c, 0.45))
    up = b.xyz(b.normal())[2]
    height = fine * 0.5 + layer * 0.5 * strata
    if moss_amount:
        lichen = b.smooth(0.3, 0.22, b.cells(b.vec("ADD", p, b.tint(b.noise(p, 7.0, color=True), 0.12)), 5.5)) * b.smooth(0.52, 0.6, b.noise(p, 2.0))
        c = b.blend(lichen * 0.45, c, "#d7cf8a")
        # Cushions: rounded tufts, dark between them, over a ragged patch.
        m = b.smooth(0.46, 0.58, up * 0.55 + b.noise(p, 3.4, detail=5.0, rough=0.62) * 0.75 - 0.24) * moss_amount
        tuft = b.smooth(0.52, 0.06, b.cells(b.vec("ADD", p, b.tint(b.noise(p, 11.0, color=True), 0.07)), 17.0))
        c = b.blend(m, c, b.blend(tuft * 0.75 + b.noise(p, 5.0, detail=2.0) * 0.25, moss, moss_light))
        height = height + m * (tuft * 1.5 + 0.4)
    if snow:
        m = b.smooth(0.35, 0.6, up + b.noise(p, 3.0, detail=3.0) * 0.5 - 0.25) * snow
        c = b.blend(m, c, "#eef6fb")
    c = b.tint(c, b.lerp(b.value("shade"), 0.55, 1.0))
    return b.finish(b.surface(c, rough=0.82, spec=0.25, normal=b.bump(height, 0.5, 0.03)))


def dead_log(seed=1, length=1.4, radius=0.13, materials=()):
    """Fallen trunk, moss from the bark material (slot 0), pale rings where it broke (slot 1: painted colours)."""
    rng = np.random.default_rng(seed)
    parts = K.Parts()
    a = np.array([-length / 2, 0, radius * 0.75])
    b = np.array([length / 2, rng.normal(0, 0.08), radius * 0.7])
    trunk(parts, [a, (a + b) / 2 + [0, 0.05, 0.02], b], [radius * 1.05, radius, radius * 0.85], sides=12, lobes=0, seed=seed, slot=0)
    for s, h in ((0.3, 0.3), (0.68, 0.22)):
        p = a + (b - a) * s
        trunk(parts, [p, p + [0.05, 0.1, h * 0.6], p + [0.1, 0.16, h]], [0.05, 0.04, 0.02], sides=7, lobes=0, slot=0)
    middle = (a + b) / 2 + [0, 0.05, 0.02]
    for end, r in ((a, radius * 1.05), (b, radius * 0.85)):
        out = unit(end - middle)
        rings = (1.0, 0.92, 0.9, 0.72, 0.68, 0.48, 0.44, 0.2, 0.14)
        v, t = disc(end + out * 0.004, out, r * 0.95, 0.0, 14, rings)
        c = np.array([K.col(x) for x in ("#6b4a32", "#6b4a32", "#e2bd86", "#e9c792", "#c08f5a", "#e2bd86", "#b98650", "#dcb47a", "#a8743f")])
        parts.add(v, t, None, slot=min(1, len(materials) - 1), paint=np.concatenate([np.repeat(c, 14, 0), c[-1:]]))
    return parts.mesh("log", materials)


def cactus(seed=1, materials=(), height=(1.2, 1.7), flower_color="#ff7fae"):
    """Ribbed column with arms and flowers."""
    parts = K.Parts()
    rng = np.random.default_rng(seed)
    green, pale = np.array(K.col("#3f8a4c")), np.array(K.col("#9ccf7d"))

    def column(path, r):
        path = K.curve(path, 6)
        n = len(path)
        v, t, _, _, around = K.tube(path, r * np.sqrt(np.clip(1 - np.linspace(-0.2, 1, n) ** 8, 0.05, 1)), 24)
        c = np.concatenate([np.repeat(path, 24, 0), path[:1], path[-1:]])
        rib = np.cos(around * TAU * 8)
        v = c + (v - c) * (1 + 0.12 * rib)[:, None]
        parts.add(v, t, None, paint=green + (pale - green) * K.smooth(0.2, 1.0, rib)[:, None])
        blossom(parts, path[-1] + UP * 0.02, UP, r * 0.8, flower_color, 7, seed=seed, cup=0.8)
        # Spines along the ribs.
        k = 90
        i, a = rng.integers(1, n - 1, k), rng.integers(0, 8, k) / 8 * TAU
        tangent = unit(np.gradient(path, axis=0))[i]
        s, q = K.frame(tangent)
        d = np.cos(a)[:, None] * s + np.sin(a)[:, None] * q
        sv, st, sn, _, _ = K.leaves(path[i] + d * r * 1.05, d + rng.normal(0, 0.4, (k, 3)), tangent, 0.07, 0.009, sharp=True)
        parts.add(sv, st, sn, paint=K.col("#f4ecd0"))

    h = rng.uniform(*height)
    column([[0, 0, -0.1], [0, 0, h * 0.5], [0, 0, h]], 0.17)
    for s, z in ((1, 0.45), (-1, 0.62))[: 1 + (seed % 2)]:
        column([[s * 0.1, 0, h * z], [s * 0.38, 0, h * z + 0.05], [s * 0.42, 0, h * z + 0.45]], 0.1)
    return parts.mesh("cactus", materials)


def pear_cactus(seed=1, materials=()):
    """Prickly pear: flat pads carrying each other, spines in quincunx, fruits on the last ones."""
    parts = K.Parts()
    rng = np.random.default_rng(seed)
    iv, it = K.ico(2)
    fv, ft = K.ico(1)
    x, z = np.meshgrid(np.linspace(-0.72, 0.72, 5), np.linspace(-0.75, 0.75, 6))
    x = x + 0.18 * (np.arange(6)[:, None] % 2) - 0.09
    x, z = x.ravel(), z.ravel()
    inside = x * x + z * z < 0.72
    x, z = x[inside][:, None], z[inside][:, None]
    deep = np.sqrt(1 - x * x - z * z)

    def pad(at, up, size, level):
        up = unit(up)
        side = unit(np.cross(up, [rng.normal(0, 0.4), 1.0, 0.1]))
        flat = np.cross(side, up)
        place = lambda a, b, c: at + up * size * (c * 0.95 + 0.9) + side * a * size * 0.72 + flat * b * size * 0.17
        c = np.array(K.col("#4f9a55")) * (0.78 + 0.16 * level)
        rim = K.smooth(0.55, 0.05, np.abs(iv[:, 1:2]))
        parts.add(place(iv[:, 0:1], iv[:, 1:2], iv[:, 2:3]), it, None, paint=c + (np.array(K.col("#a9d47c")) - c) * rim * 0.5)
        for way in (1, -1):
            p = place(x, way * deep, z)
            v, t, n, _, _ = K.leaves(
                p, np.repeat((flat * way)[None], len(p), 0) + rng.normal(0, 0.35, (len(p), 3)), np.repeat(side[None], len(p), 0), 0.05, 0.012, sharp=True
            )
            parts.add(v, t, n, paint=K.col("#f6efd2"))
        if level < 2:
            for k in range(2 if level == 0 else rng.integers(1, 3)):
                a = rng.uniform(-0.8, 0.8)
                pad(at + up * size * 1.7 + side * size * a * 0.45, up + side * a, size * 0.74, level + 1)
        else:
            for a in (-0.5, 0.0, 0.5):
                q = at + up * size * (1.82 - abs(a) * 0.35) + side * size * a
                parts.add(q + fv * np.array([0.045, 0.045, 0.065]), ft, None, paint=K.col("#d8405a"))

    for k in range(3):
        a = TAU * k / 3 + rng.uniform(0, 1)
        pad(np.array([np.cos(a) * 0.14, np.sin(a) * 0.14, -0.05]), UP + np.array([np.cos(a), np.sin(a), 0]) * 0.35, 0.2, 0)
    return parts.mesh("pear", materials)


# ------------------------------------------------------------------ sea floor
def coral_branch(seed=1, color="#ff8a73", tip="#ffe3cf", size=0.55, materials=()):
    """Staghorn coral: thin arms forking towards the light, pale and rounded at the ends."""
    rng = np.random.default_rng(seed)
    parts = K.Parts()
    c, e = np.array(K.col(color)), np.array(K.col(tip))

    def arm(p, d, length, r, level):
        d = unit(d)
        q = p + d * length
        path = K.curve([p, (p + q) / 2 + rng.normal(0, length * 0.06, 3), q], 2)
        radii = np.linspace(r, r * 0.76, len(path))
        if level == 2:
            path, radii = np.concatenate([path, [q + d * r * 0.5]]), np.append(radii, r * 0.4)
        v, t, n, a, _ = K.tube(path, radii, 7)
        parts.add(v, t, n, paint=c + (e - c) * K.smooth(0.5, 1.0, (level + a) / 3)[:, None])
        if level < 2:
            turn = rng.uniform(0, TAU)
            side = unit(np.cross(d, [np.cos(turn), np.sin(turn), 0.3]))
            for way in (1, -1):
                arm(q - d * r * 0.5, d + side * way * rng.uniform(0.4, 0.72) + UP * 0.3, length * rng.uniform(0.7, 0.9), r * 0.78, level + 1)

    for k in range(7):
        a = TAU * (k + rng.uniform(-0.25, 0.25)) / 7
        out = np.array([np.cos(a), np.sin(a), 0])
        arm(out * size * 0.05 - UP * 0.05, out * rng.uniform(0.35, 0.95) + UP * 0.8, size * rng.uniform(0.3, 0.42), size * 0.052, 0)
    return parts.mesh("coral", materials)


def coral_brain(seed=1, color="#e7a6d8", groove="#9b4f8f", size=0.3, materials=()):
    v, t = K.ico(4)
    m = np.sin(K.fbm(v, 3.2, 2, seed) * 46)
    p = v * (1 + 0.05 * m[:, None]) * np.array([1, 1, 0.75]) * size
    c, g = np.array(K.col(color)), np.array(K.col(groove))
    parts = K.Parts()
    parts.add(p, t, None, paint=g + (c - g) * K.smooth(-0.5, 0.5, m)[:, None])
    return parts.mesh("brain", materials)


def coral_plate(seed=1, color="#f6c24f", rim="#fff0bf", size=0.5, materials=()):
    """Table coral: wavy plates in tiers."""
    rng = np.random.default_rng(seed)
    parts = K.Parts()
    c, e = np.array(K.col(color)), np.array(K.col(rim))
    for k in range(3):
        r = size * (1 - 0.24 * k)
        n, m = 40, 7
        a = np.arange(n) / n * TAU
        ph = rng.uniform(0, TAU)
        rows = []
        for s in np.linspace(0.06, 1, m):
            wave = 1 + 0.12 * np.sin(a * 5 + ph) * s
            rows.append(
                np.stack([np.cos(a) * r * s * wave, np.sin(a) * r * s * wave, np.full(n, 0.12 + 0.17 * k + 0.13 * s**2) + 0.03 * np.sin(a * 7 + ph) * s], 1)
            )
        v = np.concatenate(rows) + np.array([rng.normal(0, 0.05), rng.normal(0, 0.05), 0])
        i, j = np.meshgrid(np.arange(m - 1), np.arange(n), indexing="ij")
        p0, p1 = i * n + j, i * n + (j + 1) % n
        tris = np.concatenate([np.stack([p0, p1, p1 + n], -1).reshape(-1, 3), np.stack([p0, p1 + n, p0 + n], -1).reshape(-1, 3)])
        s = np.repeat(np.linspace(0.06, 1, m), n)
        paint = c * 0.8 + (e - c * 0.8) * K.smooth(0.75, 1.0, s)[:, None]
        parts.add(v, tris, None, paint=paint)
        parts.add(v - UP * 0.02, tris[:, ::-1], None, paint=paint * 0.6)
    sv, st, sn, _, _ = K.tube([[0, 0, -0.1], [0, 0, 0.55]], [size * 0.2, size * 0.1], 8)
    parts.add(sv, st, sn, paint=c * 0.5)
    return parts.mesh("plate", materials)


def sponge(seed=1, color="#9a6be0", materials=()):
    """Cluster of fluted tubes, open at the top."""
    rng = np.random.default_rng(seed)
    parts = K.Parts()
    c = np.array(K.col(color))
    sides = 15
    a = np.arange(sides) / sides * TAU
    # Share of the height, radius, light: up the outside, over the lip, down inside.
    outline = np.array(
        [
            (0, 0.6, 0.5),
            (0.25, 0.82, 0.68),
            (0.55, 0.98, 0.85),
            (0.86, 1.05, 1.0),
            (0.97, 1.16, 1.25),
            (1.0, 1.06, 1.35),
            (0.97, 0.84, 0.9),
            (0.86, 0.72, 0.42),
            (0.6, 0.66, 0.14),
        ]
    )
    m = len(outline)
    i, j = np.meshgrid(np.arange(m - 1), np.arange(sides), indexing="ij")
    p, q = i * sides + j, i * sides + (j + 1) % sides
    tris = np.concatenate([np.stack([p, q, q + sides], -1).reshape(-1, 3), np.stack([p, q + sides, p + sides], -1).reshape(-1, 3)])
    for k in range(7):
        turn, r = TAU * k / 7 + rng.uniform(0, 0.6), (0.02 if k == 0 else rng.uniform(0.09, 0.17))
        out = np.array([np.cos(turn), np.sin(turn), 0])
        up = unit(UP + out * rng.uniform(0.1, 0.45))
        h, w = rng.uniform(0.2, 0.5) * (1.15 if k == 0 else 1), rng.uniform(0.045, 0.07)
        s, u = K.frame(up[None])
        ring = np.cos(a)[:, None] * s + np.sin(a)[:, None] * u
        flute = 1 + 0.09 * np.cos(a * 5 + rng.uniform(0, TAU))[:, None]
        v = np.concatenate([out * r - UP * 0.05 + up * h * z + ring * w * width * flute for z, width, _ in outline])
        parts.add(v, tris, None, paint=np.repeat(outline[:, 2:3], sides, 0) * c)
    return parts.mesh("sponge", materials)


def anemone(seed=1, color="#ff9fc0", tip="#fff3d8", materials=()):
    """Crown of soft tentacles."""
    rng = np.random.default_rng(seed)
    parts = K.Parts()
    c, e = np.array(K.col(color)), np.array(K.col(tip))
    d = K.fibonacci(64, seed, 0.3)
    for q in d[d[:, 2] > 0.12]:
        foot = q * np.array([0.09, 0.09, 0.04]) + UP * 0.07
        h = rng.uniform(0.12, 0.19)
        path = K.curve([foot, foot + q * h * 0.55, foot + q * h * 0.85 + UP * h * 0.3 + rng.normal(0, 0.02, 3)], 3)
        v, t, n, a, _ = K.tube(path, np.linspace(0.017, 0.012, len(path)), 6)
        parts.add(v, t, n, paint=c + (e - c) * K.smooth(0.55, 0.95, a)[:, None])
    v, t, n, _, _ = K.tube([[0, 0, -0.03], [0, 0, 0.05], [0, 0, 0.1]], [0.07, 0.08, 0.1], 14)
    parts.add(v, t, n, paint=c * 0.6)
    return parts.mesh("anemone", materials)


def kelp(seed=1, height=1.7, materials=(), left=1.0):
    """Waving ribbons with floats. left: what the grazers have not taken; the rest is short and pale."""
    rng = np.random.default_rng(seed)
    parts = K.Parts()
    c, e = np.array(K.col("#4c6b25")), np.array(K.col("#b9b542"))
    if left < 1:
        c, e = c + (np.array(K.col("#7d7a4a")) - c) * (1 - left), e + (np.array(K.col("#c9c08a")) - e) * (1 - left)
    for k in range(4):
        a = rng.uniform(0, TAU)
        foot = np.array([np.cos(a) * 0.1, np.sin(a) * 0.1, -0.05])
        h = height * rng.uniform(0.6, 1.05)
        s = np.linspace(0, 1, 12)
        path = foot + np.stack([0.14 * np.sin(s * 5 + a) * s, 0.14 * np.cos(s * 4 + a) * s, s * h], 1)
        v, t, n, _, _ = K.tube(path, np.full(12, 0.012), 5)
        parts.add(v, t, n, paint=c)
        base = path[1:]
        d = np.stack([np.cos(a + np.arange(11) * 2.4), np.sin(a + np.arange(11) * 2.4), np.full(11, 0.55)], 1)
        v, t, n, share, _ = K.leaves(base, d, UP + d * -0.4 + rng.normal(0, 0.1, (11, 3)), 0.34 * (1 - 0.4 * s[1:]), 0.085, fold=0.1, curl=-0.1)
        parts.add(v, t, n, paint=c + (e - c) * share[:, None])
    return parts.mesh("kelp", materials)


def fish(color="#ffb02e", band="#ffffff", size=0.16, materials=()):
    """Small reef fish."""
    parts = K.Parts()
    iv, it = K.ico(3)
    c, w = np.array(K.col(color)), np.array(K.col(band))
    x = iv[:, 0]
    body = iv * np.array([1.0, 0.28, 0.52]) * size
    stripe = K.smooth(0.16, 0.08, np.abs(x - 0.25)) + K.smooth(0.16, 0.08, np.abs(x + 0.35))
    paint = c + (w - c) * np.clip(stripe, 0, 1)[:, None]
    paint[np.linalg.norm(np.abs(iv) - unit(np.array([0.78, 0.5, 0.22])), axis=1) < 0.16] = 0.01
    parts.add(body, it, None, paint=paint)
    for d, at, L in (([-1, 0, 0.55], [-0.9, 0, 0], 0.6), ([-1, 0, -0.55], [-0.9, 0, 0], 0.6), ([-0.5, 0, 1], [0.1, 0, 0.42], 0.5)):
        v, t, n, _, _ = K.leaves([np.array(at) * size], [d], [[0, 1, 0]], L * size, L * size * 0.6, fold=0, curl=0)
        parts.add(v, t, n, paint=c * 0.85)
    return parts.mesh("fish", materials)


def starfish(seed=1, color="#ff7b4a", size=0.12, materials=()):
    parts = K.Parts()
    a = np.arange(10) / 10 * TAU
    r = np.where(np.arange(10) % 2 == 0, 1.0, 0.42) * size
    rim = np.stack([np.cos(a) * r, np.sin(a) * r, np.full(10, 0.005)], 1)
    v = np.concatenate([[[0, 0, size * 0.28]], rim])
    t = np.stack([np.zeros(10, int), 1 + np.arange(10), 1 + (np.arange(10) + 1) % 10], 1)
    c = np.array(K.col(color))
    parts.add(v, t, None, paint=np.concatenate([[c * 1.2], np.repeat(c[None] * 0.85, 10, 0)]))
    return parts.mesh("star", materials)
