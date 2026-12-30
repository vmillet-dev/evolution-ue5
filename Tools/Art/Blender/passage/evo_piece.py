"""Evolution, from Blender to Unreal: one piece of an animal, read from its file, checked, then made ready for the game.

A piece is a mesh of the collection "Pièces": its skin, its locks and what is planted in it, told apart by their materials (MATTERS). Its name starts with its
family, which says at which collars it must end (evo_guide.py). It is modelled in its place on the still body; where it lies in the file does not matter.

`Piece` reads and checks: a piece that would open the skin of an animal is refused, in words that say where. `models` makes what Unreal draws:
- the locks folded on their roots. All the vertices of a lock stand on its root, with the bones and the frame of the skin there. Their true place is an offset in this
  frame, in texture coordinates; the material adds it. A body that stretches a piece four times never stretches its locks;
- the levels of detail: a lighter skin, that keeps the ring of its collars given for this level; fewer locks, and wider;
- the other versions of a trunk, for the short bodies that squeeze it, and the right side of what goes on both.

What a vertex holds: see `put`. Section 4 of Docs/Art/UNIVERS.md; Docs/Art/PASSAGE.md.
"""

import unicodedata

import bmesh
import bpy
import numpy as np
from mathutils.bvhtree import BVHTree

import evo_guide as G

PIECES = "Pièces"  # the collection of a file that holds them
SKIN, LOCK, HORN, EYE, VEIL, WET = range(6)
MATTERS = dict(peau=SKIN, meche=LOCK, corne=HORN, oeil=EYE, voile=VEIL, truffe=WET)  # names of the materials, without accents nor plurals
BOTH_SIDES = ("Limb", "End", "Cap")
VERSIONS = {"Trunk": (("", 1), ("_Half", 2), ("_Quarter", 4)), "Cap": (("", 1), ("_Half", 2), ("_Quarter", 4))}  # one lock out of so many
INFLUENCES = 8
CLOSE = 1e-4  # a vertex this near its place is at its place: a tenth of a millimetre

unit = lambda x: x / np.maximum(np.linalg.norm(x, axis=-1, keepdims=True), 1e-12)


# ------------------------------------------------------------------ small geometry
def spell(name):
    """A name as it is compared: without accents, plural nor number."""
    text = unicodedata.normalize("NFKD", name.replace("œ", "oe").replace("Œ", "oe")).encode("ascii", "ignore").decode().lower()
    return text.split(".")[0].strip().rstrip("s")


def edges(t):
    """Edges of triangles, each once, and how many triangles it belongs to."""
    return np.unique(np.sort(np.concatenate([t[:, [0, 1]], t[:, [1, 2]], t[:, [2, 0]]]), axis=1), axis=0, return_counts=True)


def loose(n, t):
    """Number of the loose part that each vertex belongs to."""
    label = np.arange(n)
    while True:
        low, new = label[t].min(1), label.copy()
        for k in range(3):
            np.minimum.at(new, t[:, k], low)
        new = new[new]
        if (new == label).all():
            return np.unique(label, return_inverse=True)[1]
        label = new


class Surface:
    """A skin to look up: its nearest point to any other, with the normal and the weights there."""

    def __init__(self, v, t, n, w):
        self.v, self.t, self.n, self.w, self.tree = v, t, n, w, BVHTree.FromPolygons(v.tolist(), t.tolist())

    def near(self, p, rest=None):
        """For each point: the nearest one of the skin, its normal, its weights, and how far above the skin the point is. rest: other places of the vertices, to be
        told where that nearest point would be there."""
        found = [self.tree.find_nearest(x) for x in p.tolist()]
        at, tri = np.array([f[0][:] for f in found]).reshape(-1, 3), self.t[[f[2] for f in found]].reshape(-1, 3)
        a, b, c = (self.v[tri[:, k]] for k in range(3))
        x, y, z = b - a, c - a, at - a
        xx, xy, yy, zx, zy = ((p * q).sum(1) for p, q in ((x, x), (x, y), (y, y), (z, x), (z, y)))
        area = np.maximum(xx * yy - xy * xy, 1e-20)
        s, r = (yy * zx - xy * zy) / area, (xx * zy - xy * zx) / area
        share = np.clip(np.stack([1 - s - r, s, r], 1), 0, 1)
        share /= share.sum(1, keepdims=True)
        there = lambda x: (x[tri] * share[:, :, None]).sum(1)
        n = unit(there(self.n))
        return at if rest is None else there(rest), n, there(self.w), ((p - at) * n).sum(1)


def spread(p):
    """An order in which points cover a surface evenly, however few are kept: each one as far as can be from those before it."""
    order, far, k = np.empty(len(p), int), np.full(len(p), np.inf), 0
    for i in range(len(p)):
        order[i] = k
        far = np.minimum(far, ((p - p[k]) ** 2).sum(1))
        far[k] = -1
        k = int(far.argmax())
    return order


def slim(skin, bones, share, held=(), drop=(), gap=0.12):
    """A skin in fewer triangles that still follows its bones: vertices, triangles, normals, weights. The still body is straight: judged on its shape alone, its back
    would become a few triangles from one end to the other, that no spine could bend. So it is made lighter while its bones shake it, each one its own way by a
    third of its thickness, then laid straight again. It keeps more triangles than asked where it would leave the true skin by more than `gap`, in thicknesses of
    the body there. bones: axes and sizes, in the order of the weights. held, drop: see `lighten`."""
    axes, size = bones
    turn = 2.4 * np.arange(len(axes))[:, None]
    push = 0.33 * size[:, 1:2] * (np.cos(turn) * axes[:, 1] + np.sin(turn) * axes[:, 2])
    shaken = Surface(skin.v + skin.w @ push, skin.t, skin.n, skin.w)
    while True:
        v, t = lighten(shaken.v, skin.t, share, held, drop)
        middle = v[t].mean(1)
        at, _, w, _ = shaken.near(middle)
        if share >= 1 or (np.linalg.norm(middle - at, axis=1) <= gap * (w @ size[:, 1])).all():
            break
        share = min(1.0, share * 1.35)
    v, n, w, _ = shaken.near(v, skin.v)
    return v, t, n, w


def lighten(v, t, share, held=(), drop=(), strict=True):
    """The same surface in fewer triangles. held: vertices that stay where they are; drop: lists of vertices of its edge taken out first, one list after the other,
    their neighbours joining hands. strict: as closed as it was, or left as it is. Returns vertices and triangles."""
    b = bmesh.new()
    row = [b.verts.new(x) for x in v.tolist()]
    for f in t.tolist():
        b.faces.new([row[k] for k in f])
    held, goal = {row[k] for k in held}, max(4, int(len(t) * share))
    for gone in drop:
        held -= {row[k] for k in gone}
        bmesh.ops.dissolve_verts(b, verts=[row[k] for k in gone])
    bmesh.ops.triangulate(b, faces=[f for f in b.faces if len(f.verts) > 3])
    b.verts.index_update()
    held = [x.index for x in b.verts if x in held]
    m = bpy.data.meshes.new("light")
    b.to_mesh(m)
    b.free()
    o = bpy.data.objects.new("light", m)
    bpy.context.scene.collection.objects.link(o)
    v, t = seen(o)
    before = sides(t)
    if goal < len(t):
        free = o.vertex_groups.new(name="free")
        free.add(np.setdiff1d(np.arange(len(v)), held).tolist(), 1.0, "REPLACE")
        d = o.modifiers.new("light", "DECIMATE")
        d.vertex_group, d.use_collapse_triangulate = "free", True
        # Now and then, Blender folds two triangles onto each other: a little less, and it does not.
        for more in range(12):
            d.ratio = min(1.0, goal * (1 + 0.04 * more) / len(t))
            w, s = seen(o)
            if sides(s) == before or not strict:
                v, t = w, s
                break
    bpy.data.objects.remove(o)
    bpy.data.meshes.remove(m)
    return v, t


def seen(o):
    """Vertices and triangles of an object with its modifiers."""
    e = o.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh()
    e.calc_loop_triangles()
    t = np.empty(len(e.loop_triangles) * 3, np.int32)
    e.loop_triangles.foreach_get("vertices", t)
    return G.coordinates(e), t.reshape(-1, 3)


def sides(t):
    """What tells that a surface is as closed as another: edges that are open, edges that carry more than two triangles, triangles laid twice."""
    n = edges(t)[1]
    return int((n == 1).sum()), int((n > 2).sum()), len(t) - len(np.unique(np.sort(t, axis=1), axis=0))


# ------------------------------------------------------------------ reading and checking
def where(p):
    """A place in words, for somebody who looks at the piece in Blender."""
    return f"x {p[0]:.2f}, y {p[1]:.2f}, z {p[2]:.2f}"


count = lambda n, one, many: f"{n} {one if n == 1 else many}"


class Piece:
    """A piece as it is in its file. `wrong` says, in words, all that forbids it to go to the game."""

    def __init__(self, o, guide):
        self.name, self.guide, self.wrong, self.both = o.name, guide, [], False
        self.family = o.name.split("_")[0]
        if self.family not in guide.families:
            return self.refuse(f"famille « {self.family} » inconnue : le nom d'une pièce commence par {', '.join(sorted(guide.families))}")
        self.both = self.family in BOTH_SIDES
        rig = next((m.object for m in o.modifiers if m.type == "ARMATURE" and m.object), None)
        if not rig:
            return self.refuse("elle n'a pas de squelette (modificateur Armature)")
        self.read(o, rig)
        if not self.wrong:
            self.check_skin()
        if not self.wrong:
            self.check_bones()
        if not self.wrong:
            self.plant()

    def refuse(self, reason):
        self.wrong.append(reason)

    def read(self, o, rig):
        """Its arrays: what the modifiers make of it, at rest, in the frame of its armature. Its own place in the file is left out."""
        hidden = [m for m in o.modifiers if m.type == "ARMATURE" and m.show_viewport]
        for m in hidden:
            m.show_viewport = False
        graph = bpy.context.evaluated_depsgraph_get()
        m = bpy.data.meshes.new_from_object(o.evaluated_get(graph), preserve_all_data_layers=True, depsgraph=graph)
        for x in hidden:
            x.show_viewport = True
        turn = np.array((rig.matrix_world.inverted() @ o.matrix_world).to_3x3())
        self.turned = np.abs(turn - np.eye(3)).max() > 1e-5
        m.calc_loop_triangles()
        size = len(m.loop_triangles)
        t, loops, slot = np.empty(size * 3, np.int32), np.empty(size * 3, np.int32), np.empty(size, np.int32)
        m.loop_triangles.foreach_get("vertices", t), m.loop_triangles.foreach_get("loops", loops), m.loop_triangles.foreach_get("material_index", slot)
        n = np.empty(len(m.loops) * 3, np.float32)
        m.corner_normals.foreach_get("vector", n)
        self.v, self.t, self.loops = G.coordinates(m) @ turn.T, t.reshape(-1, 3), loops.reshape(-1, 3)
        self.n = unit(n.reshape(-1, 3).astype(float) @ np.linalg.inv(turn))
        names = [x.name if x else "" for x in m.materials] or [""]
        unknown = sorted({names[min(k, len(names) - 1)] for k in np.unique(slot)} - {x for x in names if spell(x) in MATTERS})
        if unknown:
            self.refuse(f"matière inconnue : {', '.join('« ' + (x or 'aucune') + ' »' for x in unknown)}. Attendu : Peau, Mèches, Corne, Œil, Voile ou Truffe")
        else:
            self.matter = np.array([MATTERS.get(spell(x), -1) for x in names])[np.minimum(slot, len(names) - 1)]
            self.groups, self.w = G.weights(o, m, np.unique(self.t[self.matter != LOCK]))
        self.rig = G.bones_of(rig)
        bpy.data.meshes.remove(m)

    def check_skin(self):
        """The skin ends at the collars of its family and nowhere else."""
        skin = self.t[self.matter == SKIN]
        if not len(skin):
            return self.refuse("elle n'a pas de peau")
        e, n = edges(skin)
        if (n > 2).any():
            self.refuse(f"{count(int((n > 2).sum()), 'arête porte', 'arêtes portent')} plus de deux faces, vers {where(self.v[e[n > 2][0]].mean(0))}")
        used, back = np.unique(skin, return_inverse=True)
        apart = loose(len(used), back.reshape(-1, 3))
        if apart.max():
            alone = used[apart == np.bincount(apart).argmin()]
            self.refuse(f"sa peau est en {apart.max() + 1} morceaux séparés, le plus petit vers {where(self.v[alone[0]])}")
        rim = np.unique(e[n == 1])
        left, self.rings = set(rim.tolist()), []
        for c in self.guide.of(self.family):
            far = np.linalg.norm(self.v[rim][:, None] - c.v[None], axis=2) if len(rim) else np.full((1, len(c.v)), 9.0)
            nearest, gap = far.argmin(0), far.min(0)
            off = gap > CLOSE
            if off.any():
                k = int(np.where(off, gap, 0).argmax())
                # Its own vertices, moved or not, are not reported a second time as holes.
                left -= {int(i) for i in rim[(far.min(1) < 0.15)]} if len(rim) else set()
                shape = " L'objet est tourné ou agrandi dans Blender : appliquer sa rotation et son échelle (Ctrl+A)." if self.turned else ""
                self.refuse(
                    f"raccord « {c.name} » : {count(int(off.sum()), 'sommet', 'sommets')} sur {len(off)} {'n’est pas à sa place' if off.sum() == 1 else 'ne sont pas à leur place'}"
                    f", le plus loin de {gap[k] * 100:.2f} cm, vers {where(c.v[k])}.{shape}"
                )
                continue
            mine = rim[nearest]
            left -= set(mine.tolist())
            self.rings.append((c, mine))
        if left:
            stray = np.array(sorted(left))
            close = [c.name for c, _ in self.rings if (np.linalg.norm(self.v[stray][:, None] - c.v[None], axis=2).min(1) < 0.03).any()]
            holes = len(np.unique(loose(len(self.v), e[n == 1][:, [0, 1, 1]])[stray]))
            self.refuse(
                (f"raccord « {close[0]} » : des sommets de trop sur son bord" if close else f"la peau est ouverte ailleurs qu'à ses raccords : {count(holes, 'trou', 'trous')}")
                + f", {count(len(stray), 'sommet', 'sommets')}, vers {where(self.v[stray[0]])}"
            )

    def check_bones(self):
        """Eight bones a vertex at most, all of them known, and those of the collars at their place."""
        body, guide, rig = np.unique(self.t[self.matter != LOCK]), self.guide.bones, self.rig
        used = self.w[body] > 1e-6
        lost = [g for k, g in enumerate(self.groups) if used[:, k].any() and g not in rig["names"]]
        if lost:
            self.refuse(f"des sommets suivent un os que son squelette n'a pas : {', '.join(lost)}")
        strange = [b for b in rig["names"] if b not in guide["names"]]
        if strange:
            self.refuse(f"os inconnu du gabarit : {', '.join(strange)}")
        for number, one, many in ((INFLUENCES + 1, "sommet suit", "sommets suivent"), (0, "sommet ne suit aucun os", "sommets ne suivent aucun os")):
            of = body[(used.sum(1) >= number) if number else (used.sum(1) == 0)]
            if len(of):
                self.refuse(f"{count(len(of), one, many)}{' plus de huit os' if number else ''}, vers {where(self.v[of[0]])}")
        for c, _ in self.rings:
            for b in c.bones:
                if b not in rig["names"]:
                    self.refuse(f"raccord « {c.name} » : il manque l'os {b}")
                    continue
                i, j = rig["names"].index(b), guide["names"].index(b)
                if np.abs(rig["place"][i] - guide["place"][j]).max() > CLOSE or np.abs(rig["axes"][i] - guide["axes"][j]).max() > 1e-3:
                    self.refuse(f"raccord « {c.name} » : l'os {b} a bougé")

    # -------------------------------------------------------------- the skin and what stands on it
    def plant(self):
        """Splits the piece: its skin, with the exact numbers of its collars; its locks, each with its root; the rest, planted as it is."""
        guide = self.guide.bones
        # Always in the order of the guide: rounded in the same order, the weights of both sides of a collar stay the same.
        keep = [b for b in guide["names"] if b in self.rig["names"]]
        at = [self.rig["names"].index(b) for b in keep]
        self.bones, self.sizes = (keep, self.rig["place"][at].copy(), self.rig["axes"][at].copy()), self.rig["size"][at]
        full = np.zeros((len(self.v), len(keep)))
        for k, g in enumerate(self.groups):
            if g in keep:
                full[:, keep.index(g)] += self.w[:, k]
        full /= np.maximum(full.sum(1, keepdims=True), 1e-9)

        v, t, n, w, old = self.cut(self.matter == SKIN, full)
        self.collars = []
        for c, mine in self.rings:
            row = np.array([np.flatnonzero(old == i)[0] for i in mine])
            if (n[row] * c.n).sum(1).mean() < 0:
                return self.refuse("ses faces sont à l'envers (Mesh > Normals > Recalculate Outside)")
            v[row], n[row], w[row] = c.v, c.n, 0
            for k, b in enumerate(c.bones):
                w[row, keep.index(b)] = c.w[:, k]
                j = guide["names"].index(b)
                self.bones[1][keep.index(b)], self.bones[2][keep.index(b)] = guide["place"][j], guide["axes"][j]
            self.collars.append((c, row))
        self.skin = Surface(v, t, n, w)
        self.planted = [(k, *self.cut(self.matter == k, full)[:4]) for k in (HORN, EYE, VEIL, WET) if (self.matter == k).any()]
        self.locks = self.root(*self.cut(self.matter == LOCK, full)[:3]) if (self.matter == LOCK).any() else None

    def cut(self, faces, full):
        """Some of the triangles on their own: vertices, triangles, normals (a vertex with a sharp edge is split), weights, and which vertex of the piece each one was."""
        t, n = self.t[faces], self.n[self.loops[faces]]
        key = np.concatenate([t.reshape(-1, 1), np.round(n.reshape(-1, 3) * 2000)], 1)
        if (faces == (self.matter == SKIN)).all():
            key = key[:, :1]  # the skin never opens: one normal a vertex
        _, first, back = np.unique(key, axis=0, return_index=True, return_inverse=True)
        old, mean = t.ravel()[first], np.zeros((len(first), 3))
        np.add.at(mean, back.ravel(), n.reshape(-1, 3))
        return self.v[old].copy(), back.reshape(-1, 3), unit(mean), full[old].copy(), old

    def root(self, v, t, n):
        """The root of each lock: the point of the skin under its foot, which is its end that goes into the skin (the broader one when both do)."""
        who = loose(len(v), t)
        size = who.max() + 1
        order = np.argsort(who, kind="stable")
        start = np.searchsorted(who[order], np.arange(size))
        most = lambda x: np.maximum.reduceat(x[order], start)
        mean = lambda x, w: np.stack([np.bincount(who, x[:, k] * w, size) for k in range(x.shape[1])], 1) / np.maximum(np.bincount(who, w, size), 1e-12)[:, None]
        _, _, _, high = self.skin.near(v)
        # Its long axis: from its farthest vertex to the one farthest from that one.
        a = mean(v, np.ones(len(v)))
        for _ in range(2):
            far = np.linalg.norm(v - a[who], axis=1)
            a, b = v[order][[s + int(np.argmax(far[order][s:e])) for s, e in zip(start, [*start[1:], len(v)])]], a
        long = np.maximum(np.linalg.norm(b - a, axis=1), 1e-9)
        s = ((v - a[who]) * (b - a)[who]).sum(1) / long[who] ** 2
        ends = []
        for near in (s < 0.2, s > 0.8):
            w = near * 1.0
            ends.append((mean(v, w), mean(high[:, None], w)[:, 0] / long - 0.05 * np.bincount(who, w, size)))
        first = ends[0][1] <= ends[1][1]
        foot, tip = (np.where(first[:, None], ends[i][0], ends[1 - i][0]) for i in (0, 1))
        low = -most(-high)
        lost = low > 0.03
        if lost.any():
            k = int(np.flatnonzero(lost)[0])
            self.refuse(f"{count(int(lost.sum()), 'mèche ne touche', 'mèches ne touchent')} pas la peau, vers {where(foot[k])}")
        at, normal, w, _ = self.skin.near(foot)
        way = tip - at
        long = np.maximum(np.linalg.norm(way, axis=1), 1e-9)
        side = unit(np.cross(way, normal))
        off = v - at[who]
        along = np.clip((off * way[who]).sum(1) / long[who] ** 2, 0, 1)
        across = (off * side[who]).sum(1)
        across /= np.maximum(most(np.abs(across)), 1e-9)[who]
        return dict(v=v, t=t, n=n, who=who, at=at, normal=normal, w=w, side=side, along=along, across=across, squeeze=np.ones(3))

    # -------------------------------------------------------------- what Unreal draws
    def models(self, levels):
        """Every model made from this piece: name, levels of detail, bones. levels: for each one, share of the triangles of the skin (skin) and of the locks (locks),
        how much wider and longer they get (wide, long), only those of the outline (outline), in two triangles each (simple)."""
        for suffix, one_in in VERSIONS.get(self.family, (("", 1),)):
            order, made = None, []
            if self.locks:
                order = spread(self.locks["at"] / [one_in, 1, 1])
                order = order[: int(np.ceil(len(order) / one_in))]
            for k, level in enumerate(levels):
                made.append(self.level(k, level, order))
            yield self.name + suffix + ("_L" if self.both else ""), made, self.bones
            if self.both:
                yield self.name + suffix + "_R", [mirrored(x) for x in made], mirrored_bones(self.bones)

    def lighter_skin(self, k, share):
        """The skin of a level, with the ring that its collars keep there, and the bones and normals of the full one."""
        s = self.skin
        if share >= 1 and not k:
            return s.v, s.t, s.n, s.w
        held = np.concatenate([row for _, row in self.collars])
        drop = [np.concatenate([row[c.level == j] for c, row in self.collars]) for j in range(k)]
        v, t, n, w = slim(s, (self.bones[2], self.sizes), share, held, drop, 0.12 * k)
        for c, row in self.collars:
            stay = row[c.level >= k]
            mine = np.linalg.norm(v[:, None] - s.v[stay][None], axis=2) if len(v) * len(stay) < 4e6 else None
            mine = mine.argmin(0) if mine is not None else np.array([np.linalg.norm(v - x, axis=1).argmin() for x in s.v[stay]])
            v[mine], n[mine], w[mine] = s.v[stay], s.n[stay], s.w[stay]
        return v, t, n, w

    def level(self, k, how, order):
        parts, guide = [], self.guide
        v, t, n, w = self.lighter_skin(k, how["skin"])
        # Where the coat grows, and whether the locks that are gone are to be painted.
        coat = np.zeros(len(v))
        if self.locks:
            gap = np.array([d for _, _, d in map(self.nearest_root().find, v.tolist())])
            reach = 1.3 * np.median(np.array([self.nearest_root().find_n(x, 5)[-1][2] for x in self.locks["at"][:: max(1, len(self.locks["at"]) // 400)].tolist()]))
            coat = np.clip(2 - gap / reach, 0, 1)
        painted = float(how["locks"] < 1 and (how["outline"] or how["locks"] == 0))
        parts.append(put(guide, SKIN, v, t, n, w, tone=coat, along=painted))
        for matter, v, t, n, w in self.planted:
            if how["skin"] < 1:
                full = Surface(v, t, n, w)
                v, t = lighten(v, t, max(how["skin"], min(1, 60 * len(np.unique(loose(len(v), t))) / len(t))))
                _, n, w, _ = full.near(v)
            parts.append(put(guide, matter, v, t, n, w, inside=self.gaze(v) if matter == EYE else None))
        if self.locks and how["locks"] > 0:
            parts.append(self.folded(self.chosen(how, order), how))
        return join(parts)

    def nearest_root(self):
        if not hasattr(self, "roots"):
            from mathutils.kdtree import KDTree

            self.roots = KDTree(len(self.locks["at"]))
            for i, x in enumerate(self.locks["at"].tolist()):
                self.roots.insert(x, i)
            self.roots.balance()
        return self.roots

    def gaze(self, v):
        """Vertices of an eye seen from in front: across and up, 1 at its edge. The bone of an eye stands at its centre and looks where it looks."""
        names, place, axes = self.bones
        eyes = [i for i, b in enumerate(names) if b.startswith("eye")]
        far = np.stack([np.linalg.norm(v - place[i], axis=1) for i in eyes], 1)
        mine = np.array(eyes)[far.argmin(1)]
        seen = np.einsum("nij,nj->ni", axes[mine], v - place[mine])
        return seen[:, 1:] / np.linalg.norm(seen, axis=1).max()

    def chosen(self, how, order):
        """Which locks a level keeps."""
        if how["outline"]:
            # Those that draw an animal from afar: neck, back and tail.
            names, w, n = np.array(self.bones[0]), self.locks["w"], self.locks["normal"]
            spine = np.array([int(b[6:]) if b.startswith("spine_") else -1 for b in names])[w.argmax(1)]
            ends = [int(b[6:]) for c in self.guide.collars if c.name in ("croupe", "nuque") for b in c.bones]
            on = (spine >= 0) & ((spine <= min(ends)) | (spine >= max(ends) - 3) | (n[:, 2] > 0.6))
            order = order[on[order]]
        return order[: int(np.ceil(len(order) * how["locks"]))]

    def folded(self, kept, how):
        """Locks on their roots."""
        L = self.locks
        rank = np.full(len(L["at"]), -1)
        rank[kept] = np.arange(len(kept))
        v, n, who, along, across, t = L["v"], L["n"], L["who"], L["along"], L["across"], L["t"]
        if how["simple"]:
            v, n, who, along, across, t = kites(v, n, who, along, across)
        at, normal, side = L["at"], L["normal"], L["side"]
        off = v - at[who]
        # Wider and longer around its root: across it, then all the rest.
        a = (off * side[who]).sum(1, keepdims=True) * side[who]
        off = a * how["wide"] + (off - a) * how["long"]
        used, back = np.unique(t[rank[who[t[:, 0]]] >= 0], return_inverse=True)
        root = who[used]
        # Drawn from its place: one lock more or less changes nothing for the others.
        tone = np.modf(np.abs(np.sin(np.round(at, 4) @ [12.9898, 78.233, 37.719]) * 43758.5453))[0]
        return put(self.guide, LOCK, at[root], back.reshape(-1, 3), normal[root], L["w"][root], off=off[used], own=n[used], along=along[used], across=across[used], tone=tone[root])


def kites(v, n, who, along, across):
    """Every lock in two triangles that fold on its ridge: foot, left, right, tip."""
    size = who.max() + 1
    order = np.lexsort((along, who))
    start = np.searchsorted(who[order], np.arange(size))
    end = np.append(start[1:], len(who)) - 1
    middle = np.lexsort((np.abs(across) + 9 * (along > 0.25), who))
    foot, tip = middle[np.searchsorted(who[middle], np.arange(size))], order[end]
    sides = np.lexsort((across, who))
    first = np.searchsorted(who[sides], np.arange(size))
    left, right = sides[first], sides[np.append(first[1:], len(who)) - 1]
    rows = np.stack([foot, left, right, tip], 1).ravel()
    k = np.arange(size)[:, None] * 4
    t = np.concatenate([k + [0, 1, 3], k + [0, 3, 2]])
    a, b, c = (v[rows[t[:, i]]] for i in range(3))
    flip = (np.cross(b - a, c - a) * n[rows[t]].sum(1)).sum(1) < 0
    t[flip] = t[flip][:, [0, 2, 1]]
    return v[rows], n[rows], who[rows], along[rows], across[rows], t


# ------------------------------------------------------------------ what a vertex holds
def put(guide, matter, v, t, n, w, off=None, own=None, along=0.0, across=0.0, tone=0.0, inside=None):
    """One part of a model, as Unreal gets it. Every vertex holds, besides its bones, the normal and the tangent of the skin (along the body, to the nose). A lock holds the
    binormal where the normal goes: bones stretch both directions without error, as they lie in the skin, and the material draws the normal from them. Unreal moves a normal
    like a place, and on a thin tail the locks would stand up. Then:
    - UV0: its place on the still body (Guide.place); that of its root for a lock, so that a lock has one colour;
    - UV1 and the first half of UV2: the way from its root to its true place, in centimetres, along the tangent, the binormal and the normal. Zero for the skin;
      an eye has there its own drawing instead: UV3, across and up from the middle of the pupil;
    - the second half of UV2: 1 for a lock, 0 for what is already at its place;
    - UV3: which way it looks in that same frame, as x / (1 + z), y / (1 + z). Zero for the skin;
    - colour: red, its matter in steps of a fifth; green, 0 at the root of a lock and 1 at its tip, or 1 on a skin whose locks are to be painted; blue, a number drawn
      for each lock, or how much of a coat covers the skin; alpha, 0 in the middle of a lock and 1 at its edges."""
    size, x = len(v), np.array([1.0, 0, 0])
    tangent = x - n * n[:, :1]
    tangent = unit(np.where(np.linalg.norm(tangent, axis=1, keepdims=True) > 1e-3, tangent, [0.0, 0, 1]))
    tangent = unit(tangent - n * (tangent * n).sum(1, keepdims=True))
    frame = np.stack([tangent, np.cross(n, tangent), n], 1)
    uv = np.zeros((size, 4, 2))
    if off is None:
        # A vertex under the belly is there twice, once at each end of the turn.
        corner = guide.place(v, t)
        key, back = np.unique(np.concatenate([t.reshape(-1, 1), np.round(corner[:, :, 1].reshape(-1, 1) - guide.place(v)[t.ravel(), 1:])], 1), axis=0, return_inverse=True)
        of, back = key[:, 0].astype(int), back.reshape(-1, 3)
        v, t, n, w, tangent, uv = v[of], back, n[of], w[of], tangent[of], uv[of]
        uv[:, 0] = guide.place(v) + np.stack([0 * key[:, 1], key[:, 1]], 1)
        along, across, tone = (np.broadcast_to(a, (size,))[of] for a in (along, across, tone))
        size = len(v)
        if inside is not None:
            uv[:, 3] = inside[of]
    else:
        uv[:, 0] = guide.place(v)
        local, look = (np.einsum("nij,nj->ni", frame, x) for x in (off * 100, unit(own)))
        uv[:, 1], uv[:, 2, 0], uv[:, 2, 1] = local[:, :2], local[:, 2], 1
        uv[:, 3] = look[:, :2] / np.maximum(1 + look[:, 2:], 0.1)
        n = frame[:, 1]
    color = np.stack([np.full(size, matter / 5), *(np.broadcast_to(np.abs(a), (size,)) for a in (along, tone, across))], 1)
    # The eight heaviest bones of each vertex.
    which = np.argsort(-w, axis=1, kind="stable")[:, :INFLUENCES]
    w = np.take_along_axis(w, which, 1)
    w = np.where(w > 1e-4, w, 0)
    return dict(v=v, t=t, n=n, tan=tangent, uv=uv, color=color, which=which, w=w / w.sum(1, keepdims=True))


def join(parts):
    shift = np.cumsum([0] + [len(p["v"]) for p in parts])
    wide = max(p["w"].shape[1] for p in parts)
    pad = lambda x: np.pad(x, ((0, 0), (0, wide - x.shape[1])))
    out = {key: np.concatenate([pad(p[key]) if key in ("which", "w") else p[key] for p in parts]) for key in ("v", "n", "tan", "uv", "color", "which", "w")}
    out["t"] = np.concatenate([p["t"] + s for p, s in zip(parts, shift)])
    out["locks"] = sum(int(len(np.unique(p["color"][:, 2]))) for p in parts if len(p["v"]) and p["uv"][0, 2, 1] == 1)
    return out


def reach(level):
    """How far from the skin the locks of a model go, in centimetres."""
    own = level["uv"][:, 2, 1] == 1
    return round(float(np.linalg.norm(np.concatenate([level["uv"][own, 1], level["uv"][own, 2, :1]], 1), axis=1).max()), 1) if own.any() else 0.0


def mannequin():
    """The still body of the open guide, with all the bones an animal may have: what Unreal takes the skeleton of all the pieces from."""
    guide, o = G.Guide(), bpy.data.objects["Mannequin"]
    m = o.data
    m.calc_loop_triangles()
    t = np.array([x.vertices[:] for x in m.loop_triangles])
    n = np.array([x.vector[:] for x in m.vertex_normals])
    names, w = G.weights(o, m)
    bones = guide.bones
    w = w[:, [names.index(b) for b in bones["names"]]]
    return "Mannequin", [join([put(guide, SKIN, G.coordinates(m), t, n, w)])], (bones["names"], bones["place"], bones["axes"])


def mirrored(level):
    """The same model for the other side."""
    turn = np.array([1.0, -1, 1])
    out = dict(level, v=level["v"] * turn, n=level["n"] * turn, tan=level["tan"] * turn, t=level["t"][:, ::-1], uv=level["uv"].copy())
    # The binormal keeps turning the same way round the normal: seen in the mirror it points the other way, and what is counted along it changes sign.
    own = level["uv"][:, 2, 1] == 1
    out["n"][own] *= -1
    out["uv"][:, 0, 1] = 1 - out["uv"][:, 0, 1]
    out["uv"][own, 1, 1] *= -1
    out["uv"][own, 3, 1] *= -1
    return out


def mirrored_bones(bones):
    names, place, axes = bones
    return names, place * [1, -1, 1], axes * [1, -1, 1] * np.array([[1], [-1], [1]])
