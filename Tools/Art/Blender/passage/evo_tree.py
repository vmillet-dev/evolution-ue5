"""Evolution, from Blender to Unreal: a whole tree, read from its file and made ready for the game.

In the collection "Arbres", a tree is its wood, and under it (as its child) the places of its leaves: points on which Blender sets copies of one leaf. Change the
leaf, and the whole tree changes. A leaf starts at its origin and grows along X, its upper side towards Z. Unreal gets one model, that Nanite thins out from afar:
the tree as it is modelled, and under its leaves a hidden volume that closes the crown. Leaves whose cloud of points is called "... (feuilles libres)" hang free, the
curtain of a willow or the fronds of a palm: nothing closes the view between them.

The vertices hold what M_Foliage reads (Docs/Art/FLORE.md): red, 1 on what takes the colour of the plant; green, how open to the sky; blue, the tone of each leaf, 0 on
the volume, or the kind of wood (WOODS); alpha, how much the wind moves it. Section 8 of Docs/Art/UNIVERS.md.
"""

import bmesh
import bpy
import numpy as np
from mathutils.bvhtree import BVHTree

from evo_guide import coordinates
from evo_piece import lighten, spell, spread, unit

TREES = "Arbres"
WOODS = {"ecorce": 0.0, "ecorce claire": 0.5, "bois mort": 0.42, "tige": 1.0}  # names of the materials, as `spell` writes them
TILE = 0.4  # the painted texture covers this share of the height of a tree
MOSS = 0.17  # up to this share of its height, moss grows on the bark (M_Foliage)
FREE = "libre"  # in the name of the points of the leaves that hang free
FRUITS, PERCH = 8, 0.1  # places where fruit hangs, and how deep in the crown an animal stands, in heights of the tree
VOLUME, SINK = 130, 0.03  # triangles of the hidden volume, and how deep under the leaves it is, in heights of the tree: any less, and it shows between them


def arrays(o):
    """Vertices, triangles and normals of an object, as its modifiers make it."""
    e = o.evaluated_get(bpy.context.evaluated_depsgraph_get())
    m = e.to_mesh()
    m.calc_loop_triangles()
    t = np.empty(len(m.loop_triangles) * 3, np.int32)
    m.loop_triangles.foreach_get("vertices", t)
    n = np.empty(len(m.vertices) * 3, np.float32)
    m.vertex_normals.foreach_get("vector", n)
    slot = np.empty(len(m.loop_triangles), np.int32)
    m.loop_triangles.foreach_get("material_index", slot)
    out = coordinates(m), t.reshape(-1, 3), n.reshape(-1, 3).astype(float), slot
    e.to_mesh_clear()
    return out


def hull(p):
    """The planes around these points: a normal that looks outwards and a point for each."""
    b = bmesh.new()
    for x in p.tolist():
        b.verts.new(x)
    bmesh.ops.convex_hull(b, input=b.verts)
    n = np.array([f.normal[:] for f in b.faces])
    d = np.array([f.verts[0].co[:] for f in b.faces])
    b.free()
    return n * np.sign(((d - p.mean(0)) * n).sum(1))[:, None], d


def crown(p, sink, triangles):
    """The closed volume that leaves at these places draw, pushed in by `sink`. The leaves are gathered in clumps. Each clump is filled up to its outermost leaves, melts
    into its neighbours, and a heart fills what is left between them: whatever gaps the leaves leave, no sky shows through."""
    import openvdb

    k = int(np.clip(len(p) / 90, 1, 12))
    middle = p[spread(p)[:k]]
    for _ in range(20):
        mine = ((p[:, None] - middle[None]) ** 2).sum(2).argmin(1)
        middle = np.array([p[mine == i].mean(0) if (mine == i).any() else middle[i] for i in range(k)])
    low, high = p.min(0), p.max(0)
    step = float((high - low).max()) / 44
    low = low - 4 * step - max(0, -sink)
    size = np.ceil((high + 4 * step + max(0, -sink) - low) / step).astype(int) + 1
    grid = np.stack(np.meshgrid(*[low[i] + np.arange(size[i]) * step for i in range(3)], indexing="ij"), -1).reshape(-1, 3)
    field, melt = np.full(len(grid), 1e3), 8 * step
    for i in range(-1, k):  # the first one is the whole crown, deep inside
        q = p if i < 0 else p[mine == i]
        if len(q) < 4:
            continue
        n, d = hull(q)
        own = (grid @ n.T - (d * n).sum(1)).max(1) + (6 * step if i < 0 else 0)
        h = np.maximum(melt - np.abs(field - own), 0) / melt
        field = np.minimum(field, own) - h**3 * melt / 6
    mesh = openvdb.FloatGrid(background=float(4 * step))
    mesh.copyFromArray(np.clip(field + sink, -4 * step, 4 * step).reshape(size).astype(np.float32))
    v, t, q = mesh.convertToPolygons(isovalue=0.0, adaptivity=0.0)
    if not len(t) + len(q) and sink > 1e-3:  # the leaves are closer to the trunk than that: half as deep
        return crown(p, sink / 2, triangles)
    q = np.asarray(q, int).reshape(-1, 4)
    v, t = np.asarray(v, float) * step + low, np.concatenate([np.asarray(t, int).reshape(-1, 3), q[:, [0, 1, 2]], q[:, [0, 2, 3]]])
    if (v[t[:, 0]] * np.cross(v[t[:, 1]], v[t[:, 2]])).sum() < 0:
        t = t[:, ::-1]
    v, t = lighten(v, t, min(1, triangles / len(t)), strict=False)
    return v, t, normals(v, t)


def normals(v, t):
    out, face = np.zeros_like(v), np.cross(v[t[:, 1]] - v[t[:, 0]], v[t[:, 2]] - v[t[:, 0]])
    for k in range(3):
        np.add.at(out, t[:, k], face)
    # Between two faces folded onto each other there is none: away from the middle, then.
    return unit(np.where(np.linalg.norm(out, axis=1, keepdims=True) > 1e-9, out, v - v.mean(0)))


class Tree:
    def __init__(self, o):
        self.name, self.wrong, self.worn = o.name, [], [m for m in o.data.materials if m]
        home = np.array(o.matrix_world.inverted())
        v, t, n, slot = arrays(o)
        names = [spell(m.name) if m else "" for m in o.data.materials] or [""]
        strange = [o.data.materials[k].name if k < len(o.data.materials) and o.data.materials[k] else "aucune" for k in np.unique(slot) if names[min(k, len(names) - 1)] not in WOODS]
        if strange:
            self.wrong.append(f"matière inconnue : « {strange[0]} ». Attendu : Écorce, Écorce claire, Bois mort ou Tige")
            return
        kind = np.zeros(len(v))
        kind[t.ravel()] = np.repeat([WOODS[names[min(k, len(names) - 1)]] for k in slot], 3)
        size = np.array(o.matrix_world.to_scale())
        self.wood, self.leaves, self.leaf, self.free = (v * size, t, n, kind), [], None, []
        for i in bpy.context.evaluated_depsgraph_get().object_instances:
            if i.is_instance and i.parent and i.parent.original.parent == o:
                self.leaf = self.leaf or i.instance_object.original
                self.leaves.append(np.array(i.matrix_world))
                self.free.append(FREE in spell(i.parent.original.name))
        if self.leaves:
            turn = np.diag([*size, 1]) @ home
            self.leaves = turn @ np.array(self.leaves)
            self.worn += [m for m in self.leaf.data.materials if m]
            v, t, n, _ = arrays(self.leaf)
            self.leaf = v, t, n
            if v[:, 0].min() < -0.05 * np.ptp(v[:, 0]) or np.ptp(v[:, 0]) < 1e-6:
                self.wrong.append("sa feuille ne part pas de son origine vers X")
        self.height = max(self.wood[0][:, 2].max(), self.leaves[:, 2, 3].max() if len(self.leaves) else 0)

    def model(self):
        """The whole tree, for evo_fbx.write."""
        parts, H = [], self.height
        v, t, n, kind = self.wood
        if len(self.leaves):
            leaf, _, _ = self.leaf
            middle = self.leaves[:, :3, 3] + self.leaves[:, :3, 0] * leaf[:, 0].max() * 0.35
            free = np.array(self.free)
            closed = middle if free.all() else middle[~free]
            full = crown(closed, 0.02 * H, 4000)
            self.outside = BVHTree.FromPolygons(full[0].tolist(), full[1].tolist())
            # Which way the crown faces under each leaf, and away from the middle of the tree.
            face = unit(full[2][full[1][[self.outside.find_nearest(x)[2] for x in middle.tolist()], 0]] * 0.7 + unit(middle - middle.mean(0)) * 0.45)
            face[free] = unit(self.leaves[free, :3, 2])  # a free leaf looks where it is turned
            low, high = middle[:, 2].min(), middle[:, 2].max()
            rise = lambda z: 0.62 + 0.38 * np.clip((z - low) / max(high - low, 1e-6), 0, 1)
            sway = lambda z: 0.55 + 0.45 * np.clip(z / H, 0, 1)
            if not free.all():
                c, s, m = crown(closed, SINK * H, VOLUME)
                parts.append(self.painted(c, s, m, lambda p, m: (1.0, np.clip(self.open(p, m) * rise(p[:, 2]) * 0.55, 0, 1), None, sway(p[:, 2])), 0 * c[:, 0]))
            parts.append(self.crowned(middle, face, rise, sway))
        if len(t):
            parts.append(self.painted(v, t, n, lambda p, m: (0.0, self.open(p, m) if len(self.leaves) else 1.0, None, 0.0), kind))
        made = {key: np.concatenate([p[key] for p in parts]) for key in ("v", "n", "tan", "uv", "color")}
        made["t"] = np.concatenate([p["t"] + s for p, s in zip(parts, np.cumsum([0] + [len(p["v"]) for p in parts]))])
        made["leaves"] = [len(self.leaves), sum(self.free)]
        made["places"] = self.places()
        return made

    def places(self):
        """What the game hangs or stands in the tree, as sockets of the model: Perch, near the top of the crown, for an animal that climbs, and Fruit_1, Fruit_2..."""
        H, bare = self.height, not len(self.leaves)
        palm = not bare and all(self.free)  # everything is at the heart of its crown, where its fronds start
        tips = self.wood[0] if bare else self.leaves[:, :3, 3] + (0 if palm else self.leaves[:, :3, 0] * self.leaf[0][:, 0].max())
        high = tips[tips[:, 2].argmax()]
        near = tips[(np.linalg.norm(tips[:, :2] - high[:2], axis=1) < 0.2 * H) & (tips[:, 2] > high[2] - 0.15 * H)]
        out = {"Perch": [*near[:, :2].mean(0), high[2] - (0 if palm else PERCH * H)]}
        if bare:
            return out  # dead wood bears none
        # From the ends of the outermost leaves, on the sides of the crown, far from each other, and a little out of the leaves that would hide it.
        n, d = hull(tips)
        far = tips @ n.T - (d * n).sum(1)
        away = n[far.argmax(1)]
        low, high = np.quantile(tips[:, 2], (0.3, 0.9))
        side = (far.max(1) > -0.06 * H) & (away[:, 2] < 0.6) & (tips[:, 2] > low) & (tips[:, 2] < high)
        p = (tips + 0.02 * H * away)[side] if side.sum() >= FRUITS and not palm else tips
        out.update({f"Fruit_{k + 1}": x.tolist() for k, x in enumerate(p[spread(p)[:FRUITS]])})
        return out

    def open(self, p, n):
        """How open to the sky these places are, 0..1: rays sent out against the crown and the ground."""
        rng = np.random.default_rng(7)
        u, turn = (np.arange(24) + 0.5) / 24, rng.uniform(0, 2 * np.pi, 24)
        local = np.stack([np.sqrt(u) * np.cos(turn), np.sqrt(u) * np.sin(turn), np.sqrt(1 - u)], 1)
        a = unit(np.cross(np.where(np.abs(n[:, 2:3]) < 0.95, [0.0, 0, 1], [1.0, 0, 0]), n))
        b, reach = np.cross(n, a), 0.45 * self.height
        hits = np.zeros(len(p))
        for x, y, z in local:
            way = a * x + b * y + n * z
            for i, (s, d) in enumerate(zip((p + n * 0.012 * self.height).tolist(), way.tolist())):
                hits[i] += self.outside.ray_cast(s, d, reach)[0] is not None or (d[2] < 0 and s[2] + d[2] * reach < 0)
        return np.maximum(0.3, 1 - 1.15 * hits / len(local))

    def painted(self, v, t, n, look, kind):
        """Wood or volume: the painted texture seen along the main axis of each face, so that its strokes keep their size and the grain of the bark stands upright."""
        face = np.abs(np.cross(v[t[:, 1]] - v[t[:, 0]], v[t[:, 2]] - v[t[:, 0]]))
        axis = np.where(face[:, 2] > face[:, :2].max(1), 2, np.where(face[:, 0] > face[:, 1], 0, 1))
        axis[(axis == 2) & (v[t][:, :, 2].mean(1) > MOSS * self.height)] = 3
        key, back = np.unique(np.stack([t.ravel(), np.repeat(axis, 3)], 1), axis=0, return_inverse=True)
        of, axis = key.T
        p, n = v[of], n[of]
        uv = np.where((axis > 1)[:, None], p[:, :2] * [1, -1], np.stack([np.where(axis == 0, -p[:, 1], p[:, 0]), -p[:, 2]], 1)) / (TILE * self.height)
        # M_Foliage reads V as a height, and grows moss at the foot. What lies flat higher up, the back of a limb, is some whole turns of the texture away from it.
        uv[axis == 3, 1] -= 9
        red, green, _, alpha = look(p, n)
        color = np.stack([np.broadcast_to(np.asarray(x, float), (len(p),)) for x in (red, green, kind[of], alpha)], 1)
        return dict(v=p, t=back.reshape(-1, 3), n=n, tan=unit(np.cross([0.0, 1, 0.001], n)), uv=uv[:, None], color=color)

    def crowned(self, middle, face, rise, sway):
        """The leaves, all of them turned towards the light like the crown they cover, a little like themselves."""
        v, t, n = self.leaf
        M, k, m = self.leaves, len(self.leaves), len(v)
        long, wide = v[:, 0].max(), max(np.ptp(v[:, 1]), 1e-6)
        place = (np.einsum("nij,mj->nmi", M[:, :3, :3], v) + M[:, None, :3, 3]).reshape(-1, 3)
        turned = unit(np.einsum("nij,mj->nmi", M[:, :3, :3], n))
        look = unit(turned * 0.35 + face[:, None] * 0.65).reshape(-1, 3)
        along = np.tile(v[:, 0] / long, k)
        tone = np.modf(np.abs(np.sin(np.round(middle, 4) @ [12.9898, 78.233, 37.719]) * 43758.5453))[0] * 0.98 + 0.02
        green = np.clip(np.repeat(self.open(middle, face), m) * rise(place[:, 2]) * (0.7 + 0.3 * along), 0, 1)
        color = np.stack([np.ones(k * m), green, np.repeat(tone, m), np.repeat(sway(middle[:, 2]), m)], 1)
        uv = np.stack([np.tile(0.5 + v[:, 1] / wide, k), along], 1)[:, None]
        t = (np.arange(k)[:, None, None] * m + t[None]).reshape(-1, 3)
        return dict(v=place, t=t, n=look, tan=unit(np.cross(look, np.repeat(M[:, :3, 0], m, 0))), uv=uv, color=color)
