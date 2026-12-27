"""Evolution, 3D universe proposals: shared tools.

Meshes from arrays, materials written as expressions, seeded noise, scattering with geometry nodes, distance fields
turned into meshes, light rigs and rendering. Everything is seeded: the same call gives the same image.
Units: 1 = one metre of the scene (an adult animal is about 1.4 long).
"""

import math
import os

import bpy
import numpy as np
from mathutils import Vector

TAU = math.tau


# ------------------------------------------------------------------ colours
def srgb(text):
    """'#rrggbb' to linear RGB."""
    text = text.lstrip("#")
    c = np.array([int(text[i : i + 2], 16) for i in (0, 2, 4)]) / 255.0
    return tuple(float(v) for v in np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4))


def col(c):
    return srgb(c) if isinstance(c, str) else tuple(c)


def mix(a, b, t):
    return a + (b - a) * t


def smooth(lo, hi, x):
    t = np.clip((np.asarray(x, float) - lo) / (hi - lo if hi != lo else 1e-9), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def unit(v):
    v = np.asarray(v, float)
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9)


# ------------------------------------------------------------------ seeded noise
def _hash(ix, iy, iz, seed):
    h = (ix.astype(np.int64) * 374761393 + iy.astype(np.int64) * 668265263 + iz.astype(np.int64) * 2147483647 + seed * 1274126177) & 0xFFFFFFFF
    h = ((h ^ (h >> 13)) * 1274126177) & 0xFFFFFFFF
    h = ((h ^ (h >> 16)) * 2246822519) & 0xFFFFFFFF
    return ((h ^ (h >> 13)) & 0xFFFFFF) / float(0xFFFFFF)


def noise(p, scale=1.0, seed=0):
    """Value noise in [0, 1] at the points p (n, 2 or 3)."""
    p = np.asarray(p, float) * scale
    if p.shape[-1] == 2:
        p = np.concatenate([p, np.zeros(p.shape[:-1] + (1,))], axis=-1)
    i = np.floor(p)
    f = p - i
    f = f * f * f * (f * (f * 6 - 15) + 10)
    i = i.astype(np.int64)
    out = 0.0
    for dx in (0, 1):
        for dy in (0, 1):
            for dz in (0, 1):
                w = (f[..., 0] if dx else 1 - f[..., 0]) * (f[..., 1] if dy else 1 - f[..., 1]) * (f[..., 2] if dz else 1 - f[..., 2])
                out = out + w * _hash(i[..., 0] + dx, i[..., 1] + dy, i[..., 2] + dz, seed)
    return out


def fbm(p, scale=1.0, octaves=4, seed=0, gain=0.5):
    p = np.asarray(p, float)
    total, amp, norm = 0.0, 1.0, 0.0
    for o in range(octaves):
        total = total + amp * noise(p, scale * 2.03**o, seed + 17 * o)
        norm += amp
        amp *= gain
    return total / norm


# ------------------------------------------------------------------ scene content
def wipe():
    """Empties the file (objects, data and node groups), keeps the interface and the MCP server."""
    for blocks in (
        bpy.data.objects,
        bpy.data.meshes,
        bpy.data.curves,
        bpy.data.materials,
        bpy.data.node_groups,
        bpy.data.collections,
        bpy.data.lights,
        bpy.data.cameras,
        bpy.data.worlds,
        bpy.data.images,
    ):
        for block in list(blocks):
            if getattr(block, "users_fake", False) or block.name.startswith("Render Result") or block.name.startswith("Viewer"):
                continue
            try:
                blocks.remove(block)
            except (RuntimeError, TypeError, ReferenceError):
                pass


def collection(name, parent=None, linked=True):
    c = bpy.data.collections.get(name) or bpy.data.collections.new(name)
    if linked:
        top = parent or bpy.context.scene.collection
        if c.name not in top.children:
            top.children.link(c)
    return c


def add_object(name, data, where=None):
    o = bpy.data.objects.new(name, data)
    (where or bpy.context.scene.collection).objects.link(o)
    return o


def make_mesh(name, verts, tris=None, quads=None, normals=None, attrs=None, material=None, smooth_shading=True, uv=None):
    """Mesh from arrays. attrs: name -> (n,) floats or (n, 3|4) colours on the vertices. normals: custom, per vertex."""
    verts = np.asarray(verts, np.float32)
    tris = np.zeros((0, 3), np.int32) if tris is None else np.asarray(tris, np.int32).reshape(-1, 3)
    quads = np.zeros((0, 4), np.int32) if quads is None else np.asarray(quads, np.int32).reshape(-1, 4)
    m = bpy.data.meshes.new(name)
    m.vertices.add(len(verts))
    m.vertices.foreach_set("co", verts.ravel())
    loops = np.concatenate([tris.ravel(), quads.ravel()])
    m.loops.add(len(loops))
    m.loops.foreach_set("vertex_index", loops)
    m.polygons.add(len(tris) + len(quads))
    starts = np.concatenate([np.arange(len(tris)) * 3, len(tris) * 3 + np.arange(len(quads)) * 4])
    m.polygons.foreach_set("loop_start", starts.astype(np.int32))
    m.polygons.foreach_set("use_smooth", np.full(len(starts), smooth_shading))
    m.update(calc_edges=True)
    m.validate()
    for key, value in (attrs or {}).items():
        value = np.asarray(value, np.float32)
        if value.ndim == 1:
            m.attributes.new(key, "FLOAT", "POINT").data.foreach_set("value", value)
        else:
            if value.shape[1] == 3:
                value = np.concatenate([value, np.ones((len(value), 1), np.float32)], axis=1)
            m.attributes.new(key, "FLOAT_COLOR", "POINT").data.foreach_set("color", value.ravel())
    if uv is not None:
        layer = m.uv_layers.new(name="UVMap")
        layer.data.foreach_set("uv", np.asarray(uv, np.float32)[loops].ravel())
    if normals is not None:
        m.normals_split_custom_set_from_vertices(unit(normals).astype(np.float32))
    if material:
        m.materials.append(material)
    return m


def spread(value, n):
    """A value per vertex: a number, a colour, or one of them for each of the n vertices."""
    value = np.asarray(value, float)
    if value.ndim == 0 or (value.ndim == 1 and len(value) == n):
        return np.broadcast_to(value, (n,)).copy()
    return np.broadcast_to(value, (n, value.shape[-1])).copy()


class Parts:
    """Gathers pieces (vertices, triangles, normals, attributes, material slot) into one mesh. Missing attributes are 0."""

    def __init__(self):
        self.v, self.t, self.n, self.a, self.m, self.count = [], [], [], [], [], 0

    def add(self, verts, tris, normals=None, slot=0, **attrs):
        verts = np.asarray(verts, float)
        tris = np.asarray(tris, int).reshape(-1, 3)
        self.v.append(verts)
        self.t.append(tris + self.count)
        self.n.append(vertex_normals(verts, tris) if normals is None else np.asarray(normals, float))
        self.a.append({k: spread(v, len(verts)) for k, v in attrs.items()})
        self.m.append(np.full(len(tris), slot))
        self.count += len(verts)

    def triangles(self):
        return sum(len(t) for t in self.t)

    def arrays(self):
        shapes = {k: v.shape[1:] for a in self.a for k, v in a.items()}
        attrs = {k: np.concatenate([a[k] if k in a else np.zeros((len(v),) + shape) for a, v in zip(self.a, self.v)]) for k, shape in shapes.items()}
        return np.concatenate(self.v), np.concatenate(self.t), np.concatenate(self.n), attrs

    def mesh(self, name, materials=(), smooth_shading=True):
        v, t, n, attrs = self.arrays()
        m = make_mesh(name, v, t, normals=n, attrs=attrs, smooth_shading=smooth_shading)
        for material in materials if isinstance(materials, (list, tuple)) else [materials]:
            m.materials.append(material)
        slots = np.concatenate(self.m)
        if slots.any():
            m.polygons.foreach_set("material_index", slots.astype(np.int32))
        return m


def vertex_normals(verts, tris):
    a, b, c = verts[tris[:, 0]], verts[tris[:, 1]], verts[tris[:, 2]]
    face = np.cross(b - a, c - a)
    out = np.zeros_like(verts)
    for k in range(3):
        np.add.at(out, tris[:, k], face)
    return unit(out)


def frame(normal):
    """Two unit vectors perpendicular to each normal."""
    normal = unit(normal)
    ref = np.where(np.abs(normal[..., 2:3]) < 0.95, np.array([0.0, 0.0, 1.0]), np.array([1.0, 0.0, 0.0]))
    a = unit(np.cross(ref, normal))
    return a, np.cross(normal, a)


def quats(normal, yaw):
    """Rotations (w, x, y, z) taking +Z to normal, then turning by yaw around it."""
    normal = unit(normal)
    a, b = frame(normal)
    c, s = np.cos(yaw)[:, None], np.sin(yaw)[:, None]
    x = a * c + b * s
    y = np.cross(normal, x)
    m = np.stack([x, y, normal], axis=2)
    out = np.zeros((len(m), 4))
    tr = m[:, 0, 0] + m[:, 1, 1] + m[:, 2, 2]
    out[:, 0] = np.sqrt(np.maximum(0, 1 + tr)) / 2
    out[:, 1] = np.sqrt(np.maximum(0, 1 + m[:, 0, 0] - m[:, 1, 1] - m[:, 2, 2])) / 2 * np.sign(m[:, 2, 1] - m[:, 1, 2] + 1e-12)
    out[:, 2] = np.sqrt(np.maximum(0, 1 - m[:, 0, 0] + m[:, 1, 1] - m[:, 2, 2])) / 2 * np.sign(m[:, 0, 2] - m[:, 2, 0] + 1e-12)
    out[:, 3] = np.sqrt(np.maximum(0, 1 - m[:, 0, 0] - m[:, 1, 1] + m[:, 2, 2])) / 2 * np.sign(m[:, 1, 0] - m[:, 0, 1] + 1e-12)
    return unit(out)


# ------------------------------------------------------------------ pieces of geometry
def tube(path, radii, sides=10, caps=True, twist=0.0):
    """Swept tube. Returns vertices, triangles, normals, and per vertex (share of the length, angle in turns)."""
    path, radii = np.asarray(path, float), np.asarray(radii, float)
    n = len(path)
    tangent = unit(np.gradient(path, axis=0))
    side = frame(tangent[:1])[0][0]
    rings, normals, along, around = [], [], [], []
    length = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(path, axis=0), axis=1))])
    ang = np.arange(sides) / sides * TAU
    for i in range(n):
        side = unit(side - tangent[i] * np.dot(side, tangent[i]))
        up = np.cross(tangent[i], side)
        a = ang + twist * length[i]
        d = np.cos(a)[:, None] * side + np.sin(a)[:, None] * up
        rings.append(path[i] + d * radii[i])
        normals.append(d)
        along.append(np.full(sides, length[i] / max(length[-1], 1e-9)))
        around.append(ang / TAU)
    v, nrm = np.concatenate(rings), np.concatenate(normals)
    along, around = np.concatenate(along), np.concatenate(around)
    i, j = np.meshgrid(np.arange(n - 1), np.arange(sides), indexing="ij")
    a, b = i * sides + j, i * sides + (j + 1) % sides
    c, d = a + sides, b + sides
    tris = np.concatenate([np.stack([a, b, d], -1).reshape(-1, 3), np.stack([a, d, c], -1).reshape(-1, 3)])
    if caps:
        for end, sign in ((0, -1), (n - 1, 1)):
            k = len(v)
            v = np.concatenate([v, path[end : end + 1]])
            nrm = np.concatenate([nrm, sign * tangent[end : end + 1]])
            along, around = np.append(along, along[end * sides]), np.append(around, 0)
            r = end * sides + np.arange(sides)
            r2 = end * sides + (np.arange(sides) + 1) % sides
            tris = np.concatenate([tris, np.stack([np.full(sides, k), r2 if sign < 0 else r, r if sign < 0 else r2], -1)])
    return v, tris, nrm, along, around


def curve(points, steps=8):
    """Catmull-Rom curve through the points."""
    p = np.asarray(points, float)
    p = np.concatenate([2 * p[:1] - p[1:2], p, 2 * p[-1:] - p[-2:-1]])
    out = []
    for i in range(1, len(p) - 2):
        t = np.linspace(0, 1, steps, endpoint=False)[:, None]
        a, b, c, d = p[i - 1], p[i], p[i + 1], p[i + 2]
        out.append(0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t**2 + (3 * b - a - 3 * c + d) * t**3))
    out.append(p[-2:-1])
    return np.concatenate(out)


def leaves(base, axis, normal, length, width, fold=0.22, curl=0.18, shape=0.5, sharp=False):
    """Solid folded leaves, no transparency needed. fold lifts the sides, curl drops the tip. shape: where they are widest.
    Rounded: 7 vertices, 6 triangles each; sharp: 5 vertices, 4 triangles (needles, distant plants).
    Returns vertices, triangles, normals of their upper side, share along the leaf, index of the leaf."""
    base, axis, normal = np.asarray(base, float), unit(axis), np.asarray(normal, float)
    n = len(base)
    normal = unit(normal - axis * np.sum(normal * axis, -1, keepdims=True))
    side = np.cross(axis, normal)
    length, width, fold, curl = (np.broadcast_to(x, (n,))[:, None] for x in (length, width, fold, curl))
    rib = base + axis * length * (shape + 0.06) - normal * curl * length * 0.12
    tip = base + axis * length - normal * curl * length
    lift = normal * fold * width
    if sharp:
        mid = base + axis * length * shape
        v = np.stack([base, mid + side * width * 0.5 + lift, mid - side * width * 0.5 + lift, rib, tip], 1)
        faces = [[0, 1, 3], [0, 3, 2], [1, 4, 3], [3, 4, 2]]
        lean, share = [0, 1, -1, 0, 0], [0.0, shape, shape, shape + 0.06, 1.0]
    else:
        lo, hi = shape - 0.24, shape + 0.2
        low, high = base + axis * length * lo, base + axis * length * hi - normal * curl * length * 0.35
        v = np.stack(
            [
                base,
                low + side * width * 0.4 + lift * 0.8,
                low - side * width * 0.4 + lift * 0.8,
                high + side * width * 0.46 + lift,
                high - side * width * 0.46 + lift,
                rib,
                tip,
            ],
            1,
        )
        faces = [[0, 1, 5], [0, 5, 2], [1, 3, 5], [5, 4, 2], [3, 6, 5], [5, 6, 4]]
        lean, share = [0, 1, -1, 1, -1, 0, 0], [0.0, lo, lo, hi, hi, shape + 0.06, 1.0]
    k = len(share)
    tris = (np.arange(n)[:, None, None] * k + np.array(faces)[None]).reshape(-1, 3)
    nrm = np.stack([unit(normal + side * 0.45 * l) for l in lean], 1)
    return v.reshape(-1, 3), tris, nrm.reshape(-1, 3), np.tile(np.array(share, float), n), np.repeat(np.arange(n), k)


def blades(base, up, lean, height, width, segments=3):
    """Curved blades of grass: a tapering strip bending towards lean. Returns vertices, triangles, normals, height share, index."""
    base, up, lean = np.asarray(base, float), unit(up), np.asarray(lean, float)
    n = len(base)
    height, width = np.broadcast_to(height, (n,))[:, None], np.broadcast_to(width, (n,))[:, None]
    side = unit(np.cross(up, lean + 1e-6))
    rows, share = [], []
    for s in range(segments):
        t = s / segments
        c = base + up * height * (t - 0.18 * t * t) + lean * height * t * t
        w = width * 0.5 * (1 - 0.55 * t**1.5)
        rows += [c + side * w, c - side * w]
        share += [t, t]
    rows.append(base + up * height * 0.82 + lean * height)
    share.append(1.0)
    k = 2 * segments + 1
    v = np.stack(rows, 1).reshape(-1, 3)
    faces = []
    for s in range(segments - 1):
        a = 2 * s
        faces += [[a, a + 1, a + 3], [a, a + 3, a + 2]]
    faces.append([2 * segments - 2, 2 * segments - 1, 2 * segments])
    tris = (np.arange(n)[:, None, None] * k + np.array(faces)[None]).reshape(-1, 3)
    face = unit(np.cross(side, up))
    nrm = np.repeat(unit(up * 0.8 + face * 0.35)[:, None], k, 1).reshape(-1, 3)
    return v, tris, nrm, np.tile(share, n), np.repeat(np.arange(n), k)


_ICO = {}


def ico(subdivisions=2):
    """Unit icosphere: vertices, triangles."""
    if subdivisions not in _ICO:
        g = (1 + 5**0.5) / 2
        v = unit(
            np.array(
                [[-1, g, 0], [1, g, 0], [-1, -g, 0], [1, -g, 0], [0, -1, g], [0, 1, g], [0, -1, -g], [0, 1, -g], [g, 0, -1], [g, 0, 1], [-g, 0, -1], [-g, 0, 1]]
            )
        )
        t = np.array(
            [
                [0, 11, 5],
                [0, 5, 1],
                [0, 1, 7],
                [0, 7, 10],
                [0, 10, 11],
                [1, 5, 9],
                [5, 11, 4],
                [11, 10, 2],
                [10, 7, 6],
                [7, 1, 8],
                [3, 9, 4],
                [3, 4, 2],
                [3, 2, 6],
                [3, 6, 8],
                [3, 8, 9],
                [4, 9, 5],
                [2, 4, 11],
                [6, 2, 10],
                [8, 6, 7],
                [9, 8, 1],
            ]
        )
        for _ in range(subdivisions):
            e = np.sort(np.concatenate([t[:, [0, 1]], t[:, [1, 2]], t[:, [2, 0]]]), axis=1)
            keys, inv = np.unique(e, axis=0, return_inverse=True)
            inv = inv.reshape(3, -1) + len(v)
            v = np.concatenate([v, unit(v[keys[:, 0]] + v[keys[:, 1]])])
            a, b, c = inv
            t = np.concatenate([np.stack([t[:, 0], a, c], 1), np.stack([t[:, 1], b, a], 1), np.stack([t[:, 2], c, b], 1), np.stack([a, b, c], 1)])
        _ICO[subdivisions] = (v, t)
    return _ICO[subdivisions]


def fibonacci(n, seed=0, jitter=0.35):
    """n directions spread evenly over the sphere, slightly shuffled."""
    rng = np.random.default_rng(seed)
    i = np.arange(n) + 0.5
    z = 1 - 2 * i / n
    a = i * math.pi * (3 - 5**0.5) + rng.uniform(0, TAU)
    r = np.sqrt(np.maximum(0, 1 - z * z))
    d = np.stack([r * np.cos(a), r * np.sin(a), z], 1)
    return unit(d + rng.normal(0, jitter * 2 / math.sqrt(n), (n, 3)))


def mesh_field(field, low, high, step, block=64):
    """Distance field to mesh: field(points) -> distance (negative inside). Returns vertices, triangles."""
    import openvdb

    low, high = np.asarray(low, float), np.asarray(high, float)
    size = np.ceil((high - low) / step).astype(int) + 1
    axes = [low[k] + np.arange(size[k]) * step for k in range(3)]
    out = np.empty(size, np.float32)
    for i in range(0, size[0], block):
        g = np.stack(np.meshgrid(axes[0][i : i + block], axes[1], axes[2], indexing="ij"), -1)
        out[i : i + block] = field(g.reshape(-1, 3)).reshape(g.shape[:3])
    grid = openvdb.FloatGrid(background=float(step * 4))
    grid.copyFromArray(np.clip(out, -step * 4, step * 4))
    points, tris, quads = grid.convertToPolygons(isovalue=0.0, adaptivity=0.0)
    points = np.asarray(points, float) * step + low
    quads = np.asarray(quads, int).reshape(-1, 4)
    tris = np.concatenate([np.asarray(tris, int).reshape(-1, 3), quads[:, [0, 1, 2]], quads[:, [0, 2, 3]]])[:, ::-1]
    n = vertex_normals(points, tris)
    # Outward side: the field grows along the normal.
    probe = np.arange(0, len(points), max(1, len(points) // 200))
    if np.mean(field(points[probe] + n[probe] * step) - field(points[probe] - n[probe] * step)) < 0:
        tris = tris[:, ::-1]
    return points, tris


def decimate(verts, tris, target):
    """Same surface in about target triangles (edge collapse)."""
    if len(tris) <= target:
        return verts, tris
    o = bpy.data.objects.new("decimate", make_mesh("decimate", verts, tris))
    bpy.context.scene.collection.objects.link(o)
    o.modifiers.new("d", "DECIMATE").ratio = target / len(tris)
    m = o.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh()
    m.calc_loop_triangles()
    v, t = np.empty(len(m.vertices) * 3), np.empty(len(m.loop_triangles) * 3, np.int32)
    m.vertices.foreach_get("co", v)
    m.loop_triangles.foreach_get("vertices", t)
    bpy.data.meshes.remove(o.data)
    return v.reshape(-1, 3), t.reshape(-1, 3)


def smin(a, b, k):
    """Smooth union of two distances over the width k."""
    h = np.maximum(k - np.abs(a - b), 0.0) / np.maximum(k, 1e-6)
    return np.minimum(a, b) - h * h * h * k / 6.0


# ------------------------------------------------------------------ scattering
def _scatter_tree():
    name = "EVO_Scatter"
    if name in bpy.data.node_groups:
        return bpy.data.node_groups[name]
    t = bpy.data.node_groups.new(name, "GeometryNodeTree")
    t.interface.new_socket("Geometry", in_out="INPUT", socket_type="NodeSocketGeometry")
    t.interface.new_socket("Sources", in_out="INPUT", socket_type="NodeSocketCollection")
    t.interface.new_socket("Geometry", in_out="OUTPUT", socket_type="NodeSocketGeometry")
    nodes, links = t.nodes, t.links
    gin, gout = nodes.new("NodeGroupInput"), nodes.new("NodeGroupOutput")
    info = nodes.new("GeometryNodeCollectionInfo")
    info.inputs["Separate Children"].default_value = True
    info.inputs["Reset Children"].default_value = True
    inst = nodes.new("GeometryNodeInstanceOnPoints")
    inst.inputs["Pick Instance"].default_value = True

    def named(kind, attribute):
        n = nodes.new("GeometryNodeInputNamedAttribute")
        n.data_type = kind
        n.inputs["Name"].default_value = attribute
        return next(o for o in n.outputs if o.enabled and o.name == "Attribute")

    links.new(gin.outputs["Geometry"], inst.inputs["Points"])
    links.new(gin.outputs["Sources"], info.inputs["Collection"])
    links.new(info.outputs[0], inst.inputs["Instance"])
    links.new(named("INT", "pick"), inst.inputs["Instance Index"])
    links.new(named("QUATERNION", "turn"), inst.inputs["Rotation"])
    links.new(named("FLOAT_VECTOR", "size"), inst.inputs["Scale"])
    links.new(inst.outputs["Instances"], gout.inputs["Geometry"])
    return t


def library(name, objects):
    """Unlinked collection of source models, in the order given."""
    c = collection("SRC_" + name, linked=False)
    for i, o in enumerate(objects):
        o.name = "{}_{:02d}".format(name, i)
        for user in list(o.users_collection):
            user.objects.unlink(o)
        c.objects.link(o)
    return c


def scatter(name, sources, points, turns, sizes, pick=None, where=None, **attrs):
    """Instances of the models of a library at the points. attrs reach the material (Attribute node, type Instancer)."""
    points = np.asarray(points, np.float32).reshape(-1, 3)
    n = len(points)
    m = bpy.data.meshes.new(name)
    m.vertices.add(n)
    m.vertices.foreach_set("co", points.ravel())
    sizes = np.asarray(sizes, np.float32)
    if sizes.ndim < 2:
        sizes = np.repeat(np.broadcast_to(sizes, (n,))[:, None], 3, 1)
    pick = np.zeros(n, np.int32) if pick is None else np.asarray(pick, np.int32)
    m.attributes.new("pick", "INT", "POINT").data.foreach_set("value", pick)
    m.attributes.new("turn", "QUATERNION", "POINT").data.foreach_set("value", np.asarray(turns, np.float32).ravel())
    m.attributes.new("size", "FLOAT_VECTOR", "POINT").data.foreach_set("vector", sizes.astype(np.float32).ravel())
    for key, value in attrs.items():
        value = np.asarray(value, np.float32)
        if value.ndim == 1:
            m.attributes.new(key, "FLOAT", "POINT").data.foreach_set("value", value)
        else:
            m.attributes.new(key, "FLOAT_COLOR", "POINT").data.foreach_set("color", np.concatenate([value[:, :3], np.ones((n, 1), np.float32)], 1).ravel())
    o = add_object(name, m, where)
    mod = o.modifiers.new("Scatter", "NODES")
    mod.node_group = _scatter_tree()
    key = next(i.identifier for i in mod.node_group.interface.items_tree if i.name == "Sources")
    try:
        getattr(mod.properties.inputs, key).value = sources  # Blender 5.3
    except AttributeError:
        mod[key] = sources
    return o


# ------------------------------------------------------------------ materials written as expressions
class Sock:
    """A node output with arithmetic."""

    __slots__ = ("b", "s")

    def __init__(self, b, s):
        self.b, self.s = b, s

    def __add__(self, o):
        return self.b.math("ADD", self, o)

    def __radd__(self, o):
        return self.b.math("ADD", o, self)

    def __sub__(self, o):
        return self.b.math("SUBTRACT", self, o)

    def __rsub__(self, o):
        return self.b.math("SUBTRACT", o, self)

    def __mul__(self, o):
        return self.b.math("MULTIPLY", self, o)

    def __rmul__(self, o):
        return self.b.math("MULTIPLY", o, self)

    def __truediv__(self, o):
        return self.b.math("DIVIDE", self, o)

    def __pow__(self, o):
        return self.b.math("POWER", self, o)


class Shader:
    """Builds a material: every method adds a node and returns its output."""

    def __init__(self, name, tree=None):
        self.material = None
        if tree is None:
            old = bpy.data.materials.get(name)
            if old:
                bpy.data.materials.remove(old)
            self.material = bpy.data.materials.new(name)
            self.material.use_nodes = True
            tree = self.material.node_tree
            tree.nodes.clear()
        self.t = tree

    # -- plumbing
    def node(self, kind, **props):
        n = self.t.nodes.new(kind)
        for k, v in props.items():
            setattr(n, k, v)
        return n

    def plug(self, value, socket):
        if value is None:
            return
        if isinstance(value, Sock):
            self.t.links.new(value.s, socket)
        elif isinstance(value, str):
            socket.default_value = col(value) + (1.0,)
        elif np.ndim(value) == 1 and socket.type == "RGBA":
            socket.default_value = tuple(value)[:3] + (1.0,)
        else:
            socket.default_value = value

    def out(self, node, index=0):
        return Sock(self, node.outputs[index])

    # -- values
    def math(self, op, a, b=None, c=None, clamp=False):
        n = self.node("ShaderNodeMath", operation=op, use_clamp=clamp)
        for v, s in zip((a, b, c), n.inputs):
            self.plug(v, s)
        return self.out(n)

    def clamp(self, a):
        return self.math("ADD", a, 0.0, clamp=True)

    def smooth(self, lo, hi, x):
        n = self.node("ShaderNodeMapRange", interpolation_type="SMOOTHSTEP", clamp=True)
        for v, key in ((x, "Value"), (lo, "From Min"), (hi, "From Max")):
            self.plug(v, n.inputs[key])
        return self.out(n)

    def lerp(self, t, a, b):
        n = self.node("ShaderNodeMix", data_type="FLOAT")
        self.plug(t, n.inputs[0])
        self.plug(a, n.inputs[2])
        self.plug(b, n.inputs[3])
        return self.out(n, 0)

    def blend(self, t, a, b, mode="MIX"):
        n = self.node("ShaderNodeMix", data_type="RGBA", blend_type=mode)
        self.plug(t, n.inputs[0])
        self.plug(a, n.inputs[6])
        self.plug(b, n.inputs[7])
        return self.out(n, 2)

    def tint(self, color, k):
        """Colour times a value."""
        return self.vec("SCALE", color, k)

    def ramp(self, t, stops, mode="LINEAR"):
        n = self.node("ShaderNodeValToRGB")
        r = n.color_ramp
        r.interpolation = mode
        while len(r.elements) > 1:
            r.elements.remove(r.elements[-1])
        for i, (p, c) in enumerate(stops):
            e = r.elements[0] if i == 0 else r.elements.new(p)
            e.position = p
            e.color = col(c) + (1.0,)
        self.plug(t, n.inputs[0])
        return self.out(n)

    def hsv(self, color, h=0.5, s=1.0, v=1.0):
        n = self.node("ShaderNodeHueSaturation")
        for value, key in ((h, "Hue"), (s, "Saturation"), (v, "Value"), (color, "Color")):
            self.plug(value, n.inputs[key])
        return self.out(n)

    # -- vectors
    def vec(self, op, a, b=None):
        n = self.node("ShaderNodeVectorMath", operation=op)
        self.plug(a, n.inputs[0])
        if op == "SCALE":
            self.plug(b, n.inputs["Scale"])
        elif b is not None:
            self.plug(b, n.inputs[1])
        return self.out(n, 1 if op in ("DOT_PRODUCT", "LENGTH", "DISTANCE") else 0)

    def xyz(self, v):
        n = self.node("ShaderNodeSeparateXYZ")
        self.plug(v, n.inputs[0])
        return self.out(n, 0), self.out(n, 1), self.out(n, 2)

    def join(self, x, y, z):
        n = self.node("ShaderNodeCombineXYZ")
        for v, s in zip((x, y, z), n.inputs):
            self.plug(v, s)
        return self.out(n)

    def scale(self, v, s):
        return self.vec("MULTIPLY", v, s if np.ndim(s) else (s, s, s))

    # -- inputs
    def attr(self, name, kind="GEOMETRY", factor=False):
        n = self.node("ShaderNodeAttribute", attribute_type=kind, attribute_name=name)
        return self.out(n, 2 if factor else 0)

    def value(self, name, kind="GEOMETRY"):
        return self.attr(name, kind, True)

    def position(self):
        return self.out(self.node("ShaderNodeNewGeometry"), 0)

    def normal(self):
        return self.out(self.node("ShaderNodeNewGeometry"), 1)

    def pointiness(self):
        n = self.node("ShaderNodeNewGeometry")
        return Sock(self, n.outputs["Pointiness"])

    def local(self):
        n = self.node("ShaderNodeTexCoord")
        return Sock(self, n.outputs["Object"])

    def random(self):
        n = self.node("ShaderNodeObjectInfo")
        return Sock(self, n.outputs["Random"])

    def facing(self, blend=0.5, normal=None):
        n = self.node("ShaderNodeLayerWeight")
        n.inputs[0].default_value = blend
        self.plug(normal, n.inputs["Normal"])
        return self.out(n, 1)

    # -- textures
    def noise(self, v, scale=1.0, detail=2.0, rough=0.5, distort=0.0, color=False):
        n = self.node("ShaderNodeTexNoise")
        self.plug(v, n.inputs["Vector"])
        for value, key in ((scale, "Scale"), (detail, "Detail"), (rough, "Roughness"), (distort, "Distortion")):
            self.plug(value, n.inputs[key])
        return self.out(n, 1 if color else 0)

    def cells(self, v, scale=1.0, feature="F1", out="Distance", random=1.0, metric="EUCLIDEAN"):
        n = self.node("ShaderNodeTexVoronoi", feature=feature)
        if feature not in ("DISTANCE_TO_EDGE", "N_SPHERE_RADIUS"):
            n.distance = metric
        self.plug(v, n.inputs["Vector"])
        n.inputs["Scale"].default_value = scale
        n.inputs["Randomness"].default_value = random
        return Sock(self, n.outputs[out])

    # -- surface
    def bump(self, height, strength=0.4, distance=0.02, normal=None):
        n = self.node("ShaderNodeBump")
        n.inputs["Strength"].default_value = strength
        n.inputs["Distance"].default_value = distance
        self.plug(height, n.inputs["Height"])
        self.plug(normal, n.inputs["Normal"])
        return self.out(n)

    def surface(
        self,
        color,
        rough=0.7,
        spec=0.3,
        normal=None,
        glow=None,
        glow_strength=0.0,
        sheen=0.0,
        sheen_tint=None,
        coat=0.0,
        coat_rough=0.1,
        soft=0.0,
        soft_radius=(0.05, 0.03, 0.02),
    ):
        n = self.node("ShaderNodeBsdfPrincipled")
        for value, key in (
            (color, "Base Color"),
            (rough, "Roughness"),
            (spec, "Specular IOR Level"),
            (normal, "Normal"),
            (glow, "Emission Color"),
            (glow_strength, "Emission Strength"),
            (sheen, "Sheen Weight"),
            (sheen_tint, "Sheen Tint"),
            (coat, "Coat Weight"),
            (coat_rough, "Coat Roughness"),
            (soft, "Subsurface Weight"),
        ):
            self.plug(value, n.inputs[key])
        if soft:
            n.inputs["Subsurface Radius"].default_value = soft_radius
            n.inputs["Subsurface Scale"].default_value = 1.0
        return self.out(n)

    def translucent(self, color, normal=None):
        n = self.node("ShaderNodeBsdfTranslucent")
        self.plug(color, n.inputs[0])
        self.plug(normal, n.inputs[1])
        return self.out(n)

    def diffuse(self, color, normal=None):
        n = self.node("ShaderNodeBsdfDiffuse")
        self.plug(color, n.inputs[0])
        self.plug(normal, n.inputs["Normal"])
        return self.out(n)

    def glossy(self, color, rough=0.1, normal=None):
        n = self.node("ShaderNodeBsdfAnisotropic")
        self.plug(color, n.inputs[0])
        self.plug(rough, n.inputs["Roughness"])
        self.plug(normal, n.inputs["Normal"])
        return self.out(n)

    def clear(self, color=(1, 1, 1)):
        n = self.node("ShaderNodeBsdfTransparent")
        self.plug(color, n.inputs[0])
        return self.out(n)

    def light(self, color, strength=1.0):
        n = self.node("ShaderNodeEmission")
        self.plug(color, n.inputs[0])
        self.plug(strength, n.inputs[1])
        return self.out(n)

    def over(self, t, a, b):
        """Shader a, covered by shader b where t is 1."""
        n = self.node("ShaderNodeMixShader")
        self.plug(t, n.inputs[0])
        self.plug(a, n.inputs[1])
        self.plug(b, n.inputs[2])
        return self.out(n)

    def ray(self, name):
        n = self.node("ShaderNodeLightPath")
        return Sock(self, n.outputs[name])

    def finish(self, shader, haze=True):
        o = self.node("ShaderNodeOutputMaterial")
        if haze:
            g = self.node("ShaderNodeGroup")
            g.node_tree = haze_group()
            self.plug(shader, g.inputs[0])
            shader = self.out(g)
        self.t.links.new(shader.s, o.inputs["Surface"])
        return self.material


def haze_group():
    """Air between the camera and everything: colour, start, density, strength are shared by all materials (set_haze)."""
    name = "EVO_Haze"
    if name in bpy.data.node_groups:
        return bpy.data.node_groups[name]
    t = bpy.data.node_groups.new(name, "ShaderNodeTree")
    t.interface.new_socket("Shader", in_out="INPUT", socket_type="NodeSocketShader")
    t.interface.new_socket("Shader", in_out="OUTPUT", socket_type="NodeSocketShader")
    b = Shader(name, t)
    gin, gout = b.node("NodeGroupInput"), b.node("NodeGroupOutput")
    cam = b.node("ShaderNodeCameraData")
    vals = {}
    for key, v in (("start", 20.0), ("density", 0.0), ("strength", 0.0)):
        n = b.node("ShaderNodeValue", name=key, label=key)
        n.outputs[0].default_value = v
        vals[key] = b.out(n)
    color = b.node("ShaderNodeRGB", name="color", label="color")
    color.outputs[0].default_value = (0.5, 0.75, 0.8, 1)
    d = b.math("MAXIMUM", Sock(b, cam.outputs["View Distance"]) - vals["start"], 0.0)
    fac = (1.0 - b.math("EXPONENT", d * vals["density"] * -1.0)) * vals["strength"] * b.ray("Is Camera Ray")
    n = b.over(fac, b.out(gin), b.light(b.out(color), 1.0))
    t.links.new(n.s, gout.inputs[0])
    return t


def set_haze(color, start, density, strength=1.0):
    nodes = haze_group().nodes
    nodes["color"].outputs[0].default_value = col(color) + (1.0,)
    for key, v in (("start", start), ("density", density), ("strength", strength)):
        nodes[key].outputs[0].default_value = v


# ------------------------------------------------------------------ light, camera, rendering
def sky(zenith, horizon, ground, strength=1.0, sun_dir=None, glow=None, glow_size=0.3, camera_zenith=None, camera_horizon=None, stars=0.0, halo=None):
    """Gradient sky with a soft glow around the sun. camera_*: colours seen directly, when they differ from the light they give."""
    world = bpy.data.worlds.new("EVO_Sky")
    world.use_nodes = True
    b = Shader("EVO_Sky", world.node_tree)
    b.t.nodes.clear()
    coord = b.node("ShaderNodeTexCoord")
    direction = Sock(b, coord.outputs["Generated"])
    z = b.xyz(direction)[2]

    def gradient(zen, hor):
        return b.blend(b.smooth(-0.1, 0.45, z), hor, zen)

    c = b.blend(b.smooth(0.0, -0.12, z), gradient(zenith, horizon), ground)
    c = b.blend(b.ray("Is Camera Ray"), c, gradient(camera_zenith or zenith, camera_horizon or horizon))
    if sun_dir is not None and glow is not None:
        d = b.vec("DOT_PRODUCT", direction, tuple(unit(sun_dir)))
        c = b.blend(b.math("POWER", b.smooth(math.cos(glow_size * 3), 1.0, d), 2.0), c, glow, "ADD")
    if stars:
        s = b.cells(direction, 95.0, out="Distance")
        r = b.xyz(b.cells(direction, 95.0, out="Color"))[0]
        c = b.blend(b.smooth(0.055, 0.0, s) * b.smooth(0.78, 1.0, r) * b.ray("Is Camera Ray"), c, (stars, stars, stars * 1.1), "ADD")
    if halo:
        # Air around a planet seen from space: (direction of its centre, its angular radius, direction of the sun).
        centre, size, light = halo
        a = b.math("ARCCOSINE", b.vec("DOT_PRODUCT", direction, tuple(centre)))
        out_ = b.math("MAXIMUM", (a - size) / size, 0.0)
        side = b.smooth(-0.9, 0.7, b.vec("DOT_PRODUCT", direction, tuple(unit(np.asarray(light) - np.asarray(centre) * np.dot(light, centre)))))
        glow_ = (b.math("EXPONENT", out_ * -15.0) * 0.85 + b.math("EXPONENT", out_ * -3.4) * 0.3) * (side * 0.8 + 0.2) * b.ray("Is Camera Ray")
        c = b.blend(b.clamp(glow_), c, b.blend(b.math("EXPONENT", out_ * -9.0), "#2fb1c6", "#c8f8f8"))
    bg = b.node("ShaderNodeBackground")
    b.plug(c, bg.inputs[0])
    bg.inputs[1].default_value = strength
    out = b.node("ShaderNodeOutputWorld")
    b.t.links.new(bg.outputs[0], out.inputs[0])
    bpy.context.scene.world = world
    return world


def sun(direction, color, strength=3.5, angle=1.5, name="Sun"):
    """Sun shining from direction (pointing towards the sun)."""
    data = bpy.data.lights.new(name, "SUN")
    data.energy, data.color, data.angle = strength, col(color), math.radians(angle)
    o = add_object(name, data)
    o.rotation_euler = Vector(direction).normalized().to_track_quat("Z", "Y").to_euler()
    return o


def camera(eye, target, lens=50.0, focus=None, fstop=None, name="Camera"):
    data = bpy.data.cameras.new(name)
    data.lens = lens
    data.clip_end = 2000
    o = add_object(name, data)
    o.location = eye
    o.rotation_euler = (Vector(target) - Vector(eye)).to_track_quat("-Z", "Y").to_euler()
    if fstop:
        data.dof.use_dof = True
        data.dof.aperture_fstop = fstop
        data.dof.focus_distance = focus or (Vector(target) - Vector(eye)).length
    bpy.context.scene.camera = o
    return o


def setup(width=960, height=540, samples=32, view="AgX", look="None", exposure=0.0, noise_level=0.03, transparent=False):
    s = bpy.context.scene
    s.render.engine = "CYCLES"
    s.cycles.device = "CPU"
    s.cycles.samples = samples
    s.cycles.use_adaptive_sampling = True
    s.cycles.adaptive_threshold = noise_level
    s.cycles.adaptive_min_samples = min(12, samples)
    s.cycles.use_denoising = True
    s.cycles.denoiser = "OPENIMAGEDENOISE"
    s.cycles.denoising_input_passes = "RGB_ALBEDO_NORMAL"
    s.cycles.max_bounces, s.cycles.diffuse_bounces, s.cycles.glossy_bounces = 6, 2, 2
    s.cycles.transmission_bounces, s.cycles.transparent_max_bounces = 3, 8
    s.cycles.caustics_reflective = s.cycles.caustics_refractive = False
    s.cycles.sample_clamp_indirect = 4.0
    s.render.use_persistent_data = False
    s.render.resolution_x, s.render.resolution_y, s.render.resolution_percentage = width, height, 100
    s.render.film_transparent = transparent
    s.render.image_settings.file_format = "PNG"
    s.render.image_settings.color_mode = "RGBA" if transparent else "RGB"
    s.view_settings.view_transform = view
    s.view_settings.look = look
    s.view_settings.exposure = exposure
    return s


def render(path):
    s, path = bpy.context.scene, os.path.abspath(path)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    s.render.filepath = path
    bpy.ops.render.render(write_still=True)
    return path


def show_camera():
    """The file opens on what the camera sees, with its materials (only without interface: never touches an open Blender)."""
    for screen in bpy.data.screens if bpy.app.background else ():
        for area in screen.areas:
            if area.type == "VIEW_3D":
                space = area.spaces.active
                space.region_3d.view_perspective = "CAMERA"
                space.shading.type = "MATERIAL"
                space.shading.use_scene_world = space.shading.use_scene_lights = True
                for name in ("floor", "axis_x", "axis_y", "cursor", "relationship_lines"):
                    setattr(space.overlay, "show_" + name, False)


SHELF = "Modèles semés"


def shelve():
    """Shows the models behind the copies in the outliner: in rows behind the camera, unticked. Tick the collection to see and edit them."""
    scene, sources = bpy.context.scene, [c for c in bpy.data.collections if c.name.startswith("SRC_")]
    if not sources:
        return
    shelf = bpy.data.collections.get(SHELF) or collection(SHELF)
    for row, c in enumerate(sources):
        if c.name not in shelf.children:
            shelf.children.link(c)
        x = 0.0
        for o in c.objects:
            v = np.empty(len(o.data.vertices) * 3)
            o.data.vertices.foreach_get("co", v)
            side = v[0::3]
            o.location = (x - side.min(), -40.0 - 5.0 * row, 0.0)
            x += np.ptp(side) + 0.6
    scene.view_layers[0].layer_collection.children[SHELF].exclude = True


def save(path, tidy=True):
    """Copy of the scene in a file. tidy: the models behind the copies are put away in their collection."""
    if tidy:
        shelve()
    show_camera()
    path = os.path.abspath(path)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    bpy.ops.wm.save_as_mainfile(filepath=path, copy=True, compress=True)
    return path


def triangle_count(mesh):
    return sum(len(p.vertices) - 2 for p in mesh.polygons)
