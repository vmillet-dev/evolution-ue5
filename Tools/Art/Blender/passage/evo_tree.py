"""Evolution, from Blender to Unreal: a whole tree, read from its file and made ready for the game.

In the collection "Arbres", a tree is its wood, and under it (as its child) the places of its leaves: points on which Blender sets copies of one leaf. Change the
leaf, and the whole tree changes. A leaf starts at its origin and grows along X, its upper side towards Z. Only the full tree is modelled: this file makes the
others, seen from farther and farther, by keeping its first leaves, larger, over a hidden volume; the last one is that volume, on which the material paints leaves.

The vertices hold what M_Foliage reads (Docs/Art/FLORE.md): red, 1 on what takes the colour of the plant; green, how open to the sky; blue, the tone of each leaf, 0 on
the volume, or the kind of wood (WOODS); alpha, how much the wind moves it. Section 8 of Docs/Art/UNIVERS.md.
"""

import bmesh
import bpy
import numpy as np
from mathutils.bvhtree import BVHTree

from evo_guide import coordinates
from evo_piece import lighten, loose, spell, spread, unit

TREES = "Arbres"
WOODS = {"ecorce": 0.0, "ecorce claire": 0.5, "bois mort": 0.42, "tige": 1.0}  # names of the materials, as `spell` writes them
TILE = 0.4  # the painted texture covers this share of the height of a tree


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
        b = bmesh.new()
        for x in q.tolist():
            b.verts.new(x)
        bmesh.ops.convex_hull(b, input=b.verts)
        n = np.array([f.normal[:] for f in b.faces])
        d = np.array([f.verts[0].co[:] for f in b.faces])
        b.free()
        n = n * np.sign(((d - q.mean(0)) * n).sum(1))[:, None]
        own = (grid @ n.T - (d * n).sum(1)).max(1) + (6 * step if i < 0 else 0)
        h = np.maximum(melt - np.abs(field - own), 0) / melt
        field = np.minimum(field, own) - h**3 * melt / 6
    mesh = openvdb.FloatGrid(background=float(4 * step))
    mesh.copyFromArray(np.clip(field + sink, -4 * step, 4 * step).reshape(size).astype(np.float32))
    v, t, q = mesh.convertToPolygons(isovalue=0.0, adaptivity=0.0)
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
        self.wood, self.leaves, self.leaf = (v * size, t, n, kind), [], None
        for i in bpy.context.evaluated_depsgraph_get().object_instances:
            if i.is_instance and i.parent and i.parent.original.parent == o:
                self.leaf = self.leaf or i.instance_object.original
                self.leaves.append(np.array(i.matrix_world))
        if self.leaves:
            turn = np.diag([*size, 1]) @ home
            self.leaves = turn @ np.array(self.leaves)
            self.worn += [m for m in self.leaf.data.materials if m]
            v, t, n, _ = arrays(self.leaf)
            self.leaf = v, t, n
            if v[:, 0].min() < -0.05 * np.ptp(v[:, 0]) or np.ptp(v[:, 0]) < 1e-6:
                self.wrong.append("sa feuille ne part pas de son origine vers X")
        self.height = max(self.wood[0][:, 2].max(), self.leaves[:, 2, 3].max() if len(self.leaves) else 0)

    def models(self, levels):
        """levels: for each one, share of the leaves kept (leaves), how much larger (size), in two triangles (simple), share of the triangles of the wood (wood), triangles of
        the volume (volume), 1 when the material paints leaves on it instead of hiding it under true ones (painted)."""
        made, H = [], self.height
        if len(self.leaves):
            v, _, _ = self.leaf
            long = np.linalg.norm(self.leaves[:, :3, 0], axis=1) * v[:, 0].max()
            middle = self.leaves[:, :3, 3] + self.leaves[:, :3, 0] * v[:, 0].max() * 0.35
            leaf, order = float(np.median(long)), spread(middle)
            full = crown(middle, 0.02 * H, 4000)
            self.outside = BVHTree.FromPolygons(full[0].tolist(), full[1].tolist())
            # Which way the crown faces under each leaf, and away from the middle of the tree.
            face = unit(full[2][full[1][[self.outside.find_nearest(x)[2] for x in middle.tolist()], 0]] * 0.7 + unit(middle - middle.mean(0)) * 0.45)
            open_ = self.open(middle, face)
            low, high = middle[:, 2].min(), middle[:, 2].max()
            rise = lambda z: 0.62 + 0.38 * np.clip((z - low) / max(high - low, 1e-6), 0, 1)
            sway = lambda z: 0.55 + 0.45 * np.clip(z / H, 0, 1)
        for how in levels:
            parts = []
            v, t, n, kind = self.wood
            if how["wood"] < 1:
                old = BVHTree.FromPolygons(v.tolist(), t.tolist())
                w, s = lighten(v, t, how["wood"])
                near = [old.find_nearest(x)[2] for x in w.tolist()]
                v, t, n, kind = w, s, normals(w, s), kind[t[near, 0]]
            if len(t):
                parts.append(self.painted(v, t, n, lambda p, m: (0.0, self.open(p, m) if len(self.leaves) else 1.0, None, 0.0), kind))
            if len(self.leaves):
                if how["volume"]:
                    c, s, m = crown(middle, -0.25 * leaf if how["painted"] else 0.02 * H, how["volume"])
                    dark = 1.0 if how["painted"] else 0.55
                    parts.append(self.painted(c, s, m, lambda p, m: (1.0, np.clip(self.open(p, m) * rise(p[:, 2]) * dark, 0, 1), None, sway(p[:, 2])), 0 * c[:, 0]))
                if how["leaves"]:
                    kept = order[: int(np.ceil(len(order) * how["leaves"]))]
                    parts.append(self.crowned(kept, how, middle, face, open_, rise, sway))
            made.append({key: np.concatenate([p[key] for p in parts]) for key in ("v", "n", "tan", "uv", "color")})
            made[-1]["t"] = np.concatenate([p["t"] + s for p, s in zip(parts, np.cumsum([0] + [len(p["v"]) for p in parts]))])
            made[-1]["locks"] = int(np.ceil(len(self.leaves) * how["leaves"]))
        yield self.name, made, None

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
        key, back = np.unique(np.stack([t.ravel(), np.repeat(axis, 3)], 1), axis=0, return_inverse=True)
        of, axis = key.T
        p, n = v[of], n[of]
        uv = np.where((axis == 2)[:, None], p[:, :2] * [1, -1], np.stack([np.where(axis == 0, -p[:, 1], p[:, 0]), -p[:, 2]], 1)) / (TILE * self.height)
        red, green, _, alpha = look(p, n)
        color = np.stack([np.broadcast_to(np.asarray(x, float), (len(p),)) for x in (red, green, kind[of], alpha)], 1)
        return dict(v=p, t=back.reshape(-1, 3), n=n, tan=unit(np.cross([0.0, 1, 0.001], n)), uv=uv[:, None], color=color)

    def crowned(self, kept, how, middle, face, open_, rise, sway):
        """The leaves of a level, all of them turned towards the light like the crown they cover, a little like themselves."""
        v, t, n = self.leaf
        if how["simple"]:
            rows = [v[:, 0].argmin(), v[:, 1].argmax(), v[:, 0].argmax(), v[:, 1].argmin()]
            v, n, t = v[rows], n[rows], np.array([[0, 3, 2], [0, 2, 1]])
        M, k, m = self.leaves[kept], len(kept), len(v)
        long, wide = v[:, 0].max(), max(np.ptp(v[:, 1]), 1e-6)
        place = np.einsum("nij,mj->nmi", M[:, :3, :3], v) + M[:, None, :3, 3]
        place = middle[kept][:, None] + (place - middle[kept][:, None]) * how["size"]
        turned = unit(np.einsum("nij,mj->nmi", M[:, :3, :3], n))
        look = unit(turned * 0.35 + face[kept][:, None] * 0.65).reshape(-1, 3)
        place, along = place.reshape(-1, 3), np.tile(v[:, 0] / long, k)
        tone = np.modf(np.abs(np.sin(np.round(middle[kept], 4) @ [12.9898, 78.233, 37.719]) * 43758.5453))[0] * 0.98 + 0.02
        green = np.clip(np.repeat(open_[kept], m) * rise(place[:, 2]) * (0.7 + 0.3 * along), 0, 1)
        color = np.stack([np.ones(k * m), green, np.repeat(tone, m), np.repeat(sway(middle[kept][:, 2]), m)], 1)
        uv = np.stack([np.tile(0.5 + v[:, 1] / wide, k), along], 1)[:, None]
        t = (np.arange(k)[:, None, None] * m + t[None]).reshape(-1, 3)
        return dict(v=place, t=t, n=look, tan=unit(np.cross(look, np.repeat(M[:, :3, 0], m, 0))), uv=uv, color=color)
