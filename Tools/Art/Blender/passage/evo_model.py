"""Evolution, from Blender to Unreal: any still model, made ready for the game. A tree, a flower and a stone go the same way: nothing here knows what it is.

In the collection "Décor" or "Arbres", an object and what hangs from it make one model; the collections inside are only there to sort them. A face comes as it looks in
Blender, with its pictures, or in the colours of the game when its material has the name of one of them (evo_wear.py).

Leaves are points under the object, called "... (feuilles)", on which Blender sets copies of one leaf: change the leaf, and the whole plant changes. It starts at its
origin and grows along X, its upper side towards Z. Unreal gets one model, that Nanite thins out from afar: the plant as it is modelled, and under its leaves a hidden
volume that closes the crown. Leaves of "... (feuilles libres)" hang free, the curtain of a willow or the fronds of a palm: nothing closes the view between them.

The vertices hold what M_Foliage reads (Docs/Art/FLORE.md): red, 1 on a leaf; green, how open to the sky; blue, the tone of each leaf, 0 on the volume, or the kind of
wood (BARK); alpha, how much the wind moves it. Section 8 of Docs/Art/UNIVERS.md.
"""

import traceback

import bmesh
import bpy
import numpy as np
from mathutils.bvhtree import BVHTree

from evo_guide import coordinates
from evo_piece import lighten, loose, spell, spread, unit
from evo_wear import BARK, Wardrobe, is_game, plain, rim

COLLECTIONS = ("decor", "decors", "arbres")
SHAPES = ("MESH", "CURVE", "SURFACE", "FONT", "META")
LEAF, FREE = "feuille", "libre"  # in the name of the points of the leaves, and of those that hang free
TILE = 0.4  # the painted texture covers this share of the height of a tree
MOSS = 0.17  # up to this share of its height, moss grows on the bark (M_Foliage)
FRUITS, PERCH = 8, 0.1  # places where fruit hangs, and how deep in the crown an animal stands, in heights of the tree
VOLUME, SINK = 130, 0.03  # triangles of the hidden volume, and how deep under the leaves it is, in heights of the tree: any less, and it shows between them
SUPPLE = 0.3  # a plant without a crown gives in to the wind as much as it can from this height, in metres
SHEET = 0.1  # above this share of its height, an open edge is that of a sheet, a leaf or a petal: below, that of a stone that nobody closed underneath


def faces(m, place):
    """Vertices, triangles and normals of a mesh brought to that place, its picture coordinates, and the slot of each triangle. A vertex is there once for each normal or
    place in a picture that its faces give it."""
    m.calc_loop_triangles()
    t, slot = np.empty(len(m.loop_triangles) * 3, np.int32), np.empty(len(m.loop_triangles), np.int32)
    m.loop_triangles.foreach_get("loops", t)
    m.loop_triangles.foreach_get("material_index", slot)
    at, n, uv = np.empty(len(m.loops), np.int32), np.empty(len(m.loops) * 3, np.float32), np.zeros(len(m.loops) * 2, np.float32)
    m.loops.foreach_get("vertex_index", at)
    m.corner_normals.foreach_get("vector", n)
    if m.uv_layers.active:
        m.uv_layers.active.data.foreach_get("uv", uv)
    rows, t = np.unique(np.column_stack([at, n.reshape(-1, 3), uv.reshape(-1, 2)])[t], axis=0, return_inverse=True)
    v, t, n, uv = coordinates(m)[rows[:, 0].astype(int)], t.reshape(-1, 3), rows[:, 1:4], rows[:, 4:]
    if not np.array_equal(place, np.eye(4)):
        v, n = v @ place[:3, :3].T + place[:3, 3], unit(n @ np.linalg.inv(place[:3, :3]))
        t = t if np.linalg.det(place[:3, :3]) > 0 else t[:, ::-1]
    return v, t, n, uv, slot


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


def tone(p):
    """A number of its own for what stands at each of these places. Never 0: that is the hidden volume."""
    return np.modf(np.abs(np.sin(np.round(p, 4) @ [12.9898, 78.233, 37.719]) * 43758.5453))[0] * 0.98 + 0.02


class Model:
    """An object and what hangs from it. shapes: meshes, already dressed. leaves: an object, its place, and whether it hangs free, for each of them."""

    def __init__(self, o, shapes, leaves):
        self.name, self.wrong, self.wood, self.bare, self.leaf = o.name, [], [], [], None
        # Turned and stretched as it is seen, on its own origin.
        stand, home = np.array(o.matrix_world, float), np.array(o.matrix_world.inverted(), float)
        stand[:3, 3] = 0
        turn, edge = stand @ home, [0]
        for x in shapes:
            place = turn @ np.array(x.matrix_world, float)
            v, t, n, uv, slot = faces(x.data, place)
            edge += (coordinates(x.data)[rim(x.data)] @ place[2, :3] + place[2, 3]).tolist()
            worn = list(x.data.materials)
            bark = np.array([BARK.get(spell(m.name), -1) if is_game(m) else -1 for m in worn])[slot]
            if (bark >= 0).any():
                kind = np.zeros(len(v))
                kind[t[bark >= 0].ravel()] = np.repeat(bark[bark >= 0], 3)
                self.wood.append((v, t[bark >= 0], n, kind))
            self.bare += [(v, t[(slot == k) & (bark < 0)], n, uv, worn[k]) for k in np.unique(slot[bark < 0])]
        self.leaves, self.free = np.array([turn @ place for _, place, _ in leaves]), np.array([free for *_, free in leaves])
        if leaves:
            x = leaves[0][0]
            v, t, n, uv, slot = faces(x.data, np.eye(4))
            self.leaf = v, t, n, uv, x.data.materials[slot[0]] if x.data.materials else None
            if v[:, 0].min() < -0.05 * np.ptp(v[:, 0]) or np.ptp(v[:, 0]) < 1e-6:
                self.wrong.append("sa feuille ne part pas de son origine vers X")
        self.height = max([v[:, 2].max() for v, *_ in self.wood + self.bare] + [self.leaves[:, 2, 3].max() if leaves else 0])
        # The wind moves what has leaves or petals. A stone, closed all around, stands still.
        self.supple = max(edge) > SHEET * self.height

    def model(self):
        """The whole of it, for evo_fbx.write."""
        parts, H = [], self.height
        sway = lambda z: np.clip(z / SUPPLE, 0, 1) ** 1.2 * self.supple
        if self.leaf:
            middle = self.leaves[:, :3, 3] + self.leaves[:, :3, 0] * self.leaf[0][:, 0].max() * 0.35
            free = self.free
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
                own, worn = self.leaf[3:]
                if worn and not is_game(worn):  # under leaves with colours of their own, that of the middle of one
                    parts[-1].update(worn=worn, uv=np.tile(own[((own - own.mean(0)) ** 2).sum(1).argmin()] * [1, -1] + [0, 1], (len(parts[-1]["v"]), 1))[:, None])
            parts.append(self.crowned(middle, face, rise, sway))
        elif self.bare:
            v, t = (np.concatenate(x) for x in zip(*[(v[t].reshape(-1, 3), np.arange(t.size).reshape(-1, 3)) for v, t, *_ in self.bare]))
            self.outside = BVHTree.FromPolygons(v.tolist(), np.arange(len(v)).reshape(-1, 3).tolist())
        for v, t, n, kind in self.wood:
            parts.append(self.painted(v, t, n, lambda p, m: (0.0, self.open(p, m) if self.leaf else 1.0, None, 0.0), kind))
        parts += [self.seen(*x, sway) for x in self.bare]
        made = {key: np.concatenate([p[key] for p in parts]) for key in ("v", "n", "color")}
        made["t"] = np.concatenate([p["t"] + s for p, s in zip(parts, np.cumsum([0] + [len(p["v"]) for p in parts]))])
        # The colours of the game, then the materials that come from Blender.
        made["worn"] = list(dict.fromkeys(p.get("worn") for p in parts))
        made["slot"] = np.repeat([made["worn"].index(p.get("worn")) for p in parts], [len(p["t"]) for p in parts])
        own = made["worn"] != [None]
        made["uv"] = np.concatenate([np.pad(p["uv"], ((0, 0), (0, 1 + own - p["uv"].shape[1]), (0, 0))) for p in parts])
        if not own:
            made["tan"] = np.concatenate([p["tan"] for p in parts])  # with a relief, Unreal works them out from the coordinates of the picture
        made["leaves"] = [len(self.leaves), int(self.free.sum())]
        made["places"] = self.places() if self.leaf or self.wood else {}
        return made

    def seen(self, v, t, n, uv, m, sway):
        """Faces as they are: in the colours of their material, or leaves of the game, each loose one with a tone of its own."""
        used, t = np.unique(t, return_inverse=True)
        v, t, n, uv, game = v[used], t.reshape(-1, 3), n[used], uv[used], is_game(m)
        blue = np.ones(len(v))
        if game:
            _, piece = np.unique(loose(len(v), t), return_inverse=True)
            blue = tone(np.stack([np.bincount(piece, x) / np.bincount(piece) for x in v.T], 1))[piece]
        color = np.stack([np.full(len(v), float(game)), self.open(v, n), blue, sway(v[:, 2])], 1)
        return dict(v=v, t=t, n=n, tan=unit(np.cross([0.0, 1, 0.001], n)), uv=(uv if game else uv * [1, -1] + [0, 1])[:, None], color=color, worn=None if game else m)

    def places(self):
        """What the game hangs or stands in the tree, as sockets of the model: Perch, near the top of the crown, for an animal that climbs, and Fruit_1, Fruit_2..."""
        H, bare = self.height, not self.leaf
        palm = not bare and self.free.all()  # everything is at the heart of its crown, where its fronds start
        tips = np.concatenate([v for v, *_ in self.wood]) if bare else self.leaves[:, :3, 3] + (0 if palm else self.leaves[:, :3, 0] * self.leaf[0][:, 0].max())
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
        v, t, n, own, worn = self.leaf
        M, k, m = self.leaves, len(self.leaves), len(v)
        long, wide = v[:, 0].max(), max(np.ptp(v[:, 1]), 1e-6)
        place = (np.einsum("nij,mj->nmi", M[:, :3, :3], v) + M[:, None, :3, 3]).reshape(-1, 3)
        turned = unit(np.einsum("nij,mj->nmi", M[:, :3, :3], n))
        look = unit(turned * 0.35 + face[:, None] * 0.65).reshape(-1, 3)
        along = np.tile(v[:, 0] / long, k)
        green = np.clip(np.repeat(self.open(middle, face), m) * rise(place[:, 2]) * (0.7 + 0.3 * along), 0, 1)
        color = np.stack([np.ones(k * m), green, np.repeat(tone(middle), m), np.repeat(sway(middle[:, 2]), m)], 1)
        uv = np.stack([np.tile(0.5 + v[:, 1] / wide, k), along], 1)[:, None]
        if worn := None if is_game(worn) else worn:
            uv = np.concatenate([np.tile(own * [1, -1] + [0, 1], (k, 1))[:, None], uv], 1)  # its picture first
        t = (np.arange(k)[:, None, None] * m + t[None]).reshape(-1, 3)
        return dict(v=place, t=t, n=look, tan=unit(np.cross(look, np.repeat(M[:, :3, 0], m, 0))), uv=uv, color=color, worn=worn)


def realize(o):
    """Copies that Geometry Nodes scatter become true shapes."""
    for g in (m.node_group for m in o.modifiers if m.type == "NODES" and m.node_group):
        for s in [s for n in g.nodes if n.type == "GROUP_OUTPUT" and n.is_active_output for s in n.inputs if s.type == "GEOMETRY" and s.is_linked]:
            was, real = s.links[0].from_socket, g.nodes.new("GeometryNodeRealizeInstances")
            g.links.new(was, real.inputs[0])
            g.links.new(real.outputs[0], s)


class Models:
    """Every model of the open file: self.made, name -> what evo_fbx.write takes. folder, detail, largest: see Wardrobe."""

    def __init__(self, folder, detail, largest):
        named = {plain(c.name).lower(): c for c in bpy.data.collections}
        where = next((named[name] for name in COLLECTIONS if name in named), None)
        if not where:
            raise ValueError("le fichier n'a pas de collection « Décor »")
        layer = bpy.context.view_layer
        if where not in bpy.context.scene.collection.children_recursive:
            bpy.context.scene.collection.children.link(where)  # it was in another scene
            layer.update()
        self.made, self.refused, self.wardrobe = {}, [], Wardrobe(folder, detail, largest)
        # An object and what hangs from it.
        inside = set(where.all_objects)
        families = {o: [o, *o.children_recursive] for o in sorted((o for o in inside if o.parent not in inside), key=lambda o: o.name)}
        root, leaves, points = {x: o for o, family in families.items() for x in family}, {o: [] for o in families}, set()
        for i in bpy.context.evaluated_depsgraph_get().object_instances:
            x = i.parent.original if i.is_instance and i.parent else None
            if x in root and LEAF in spell(x.name):
                points.add(x)
                leaves[root[x]].append((i.instance_object.original, np.array(i.matrix_world), FREE in spell(x.name)))
        shapes = {o: [x for x in family if x.type in SHAPES and x not in points] for o, family in families.items()}
        # Modifiers applied, curves and texts made into faces.
        for o in layer.objects:
            o.select_set(False)
        for x in (x for family in shapes.values() for x in family):
            realize(x)
            x.select_set(True)
            layer.objects.active = x
        if any(shapes.values()):
            bpy.ops.object.convert(target="MESH")
        done = set()
        for o, family in shapes.items():
            if not family:
                continue  # empties, lights and cameras alone are only there to work
            family = [x for x in family if x.type == "MESH" and len(x.data.polygons)]
            worn = family + sorted({x for x, *_ in leaves[o]} - done, key=lambda x: x.name)
            wrong = self.wardrobe.wrong(worn) if family else ["il n'a aucune face"]
            try:
                if not wrong:
                    for x in worn:
                        self.wardrobe.dress(o.name, x)
                    done.update(worn)
                    model = Model(o, family, leaves[o])
                    wrong = model.wrong
                    self.made[o.name] = model.model() if not wrong else None
            except Exception as why:
                # One that Blender cannot work out does not hold back the others.
                traceback.print_exc()
                wrong = [f"Blender s'est arrêté sur lui : {why}"]
            if wrong:
                self.made.pop(o.name, None)
                self.refused.append(dict(name=o.name, reasons=wrong))
        self.wardrobe.name()
