"""Evolution, from Blender to Unreal: one piece of an animal, read from its file, checked, then made ready for the game.

A piece is a mesh of the collection "Pièces": its skin, its locks and what is planted in it, told apart by their materials (MATTERS). Its name starts with its
family, which says at which collars it must end (evo_guide.py). It is modelled in its place on the still body; where it lies in the file does not matter.

`Piece` reads and checks: a piece that would open the skin of an animal is refused, in words that say where. `models` makes what Unreal draws, one model each, that
Nanite thins out from afar:
- its locks whole, where they are, held by the bones of the skin under their root. The still body is not an animal: the bones of an ordinary one squeeze its trunk
  two to three times shorter, and make its tail half as thick. Every lock is drawn the other way round beforehand, and those bones give it back its shape;
- a margin under the neighbour at each collar. Nanite thins out each piece on its own: without it, a line would open between two of them;
- the other versions of a trunk, with fewer locks, for the short bodies that squeeze it; the same with its empty places closed beforehand, so that an ordinary animal
  has nothing more to draw there; and the right side of what goes on both;
- a head again, its skin open where an ear comes, and sewn to the collar that all of them share. Its shape stays free: a place for a sense is a bone laid on its skin.

What a vertex holds: see `put`. Section 4 of Docs/Art/UNIVERS.md; Docs/Art/PASSAGE.md.
"""

import copy
import unicodedata

import bmesh
import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from mathutils.kdtree import KDTree

import evo_guide as G

PIECES = "Pièces"  # the collection of a file that holds them
SKIN, LOCK, HORN, EYE, VEIL, WET = range(6)
MATTERS = dict(peau=SKIN, meche=LOCK, corne=HORN, oeil=EYE, voile=VEIL, truffe=WET)  # names of the materials, without accents nor plurals
BOTH_SIDES = ("Limb", "End", "Cap", "Sense")
# Of a trunk, for bodies long and short: one lock out of so many, and how much of its length these bodies leave it (None: what an ordinary one does).
VERSIONS = dict.fromkeys(("Trunk", "Cap"), (("", 1, 0.85), ("_Half", 2, 0.5), ("_Quarter", 4, None)))
FLANK = "flanc"  # the collars of a trunk for a limb: « flanc 1 gauche », from the rear
MARGIN, DEPTH = 0.06, 0.05  # how far a skin goes on under its neighbour, and how much lower it ends (share of that)
OPENING, GRAIN = 1.2, 0.2  # how far around the collar of a sense the skin of a head is taken away, to be sewn to it, and how fine it is made there first (shares of its size)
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
        keep = [b for b in guide["names"] if b in self.rig["names"] and not (self.family == "Head" and b.startswith(G.SENSE_BONE))]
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
        self.places = self.find_places() if self.family == "Head" else {}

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
        off = v - at[who]
        along = np.clip((off * way[who]).sum(1) / long[who] ** 2, 0, 1)
        across = np.abs((off * unit(np.cross(way, normal))[who]).sum(1))
        across /= np.maximum(most(across), 1e-9)[who]
        return dict(v=v, t=t, n=n, who=who, at=at, w=w, along=along, across=across)

    # -------------------------------------------------------------- the places for a sense on a head
    def find_places(self):
        """Where a sense may stand on this head: for each place, its middle, its axes and its size. The file has a bone for each of them, laid on the skin of the left side.
        The right side mirrors it, and a single one in the middle stands above it, or under the head. Each sinks until its collar lies on the skin."""
        out, ring = {}, place_ring(self.guide.sense, self.guide)
        for name, at, axes, size in zip(*(self.rig[k] for k in ("names", "place", "axes", "size"))):
            if not name.startswith(f"{G.SENSE_BONE}_1_"):
                continue
            k, size = name.split("_")[2], size[0]
            far = np.linalg.norm(self.skin.near(at[None])[0][0] - at)
            if far > 0.06:
                self.refuse(f"la place « {name} » est à {far * 100:.0f} cm de la peau : poser son os dessus, vers {where(at)}")
                continue
            for side in (1, -1, 0):
                turn = np.array([1, side or 1, 1])
                c, F = at * turn, axes * turn * np.array([[1], [side or 1], [1]])
                if not side:
                    up = 1 if axes[0][2] > 0 else -1
                    hit = self.skin.tree.ray_cast((at[0], 0, 3 * up), (0, 0, -up))
                    if hit[0] is None:
                        continue
                    c = np.array(hit[0])
                    x = unit(self.skin.near(c[None])[1][0] * [1, 0, 1])
                    y = unit(np.cross([1.0, 0, 0], x))
                    F = np.array([x, y, np.cross(x, y)])
                for _ in range(3):
                    high = self.skin.near(c + ring[0] @ F * size)[3]
                    c = c - F[0] * high.mean()
                if side == 1 and np.abs(high).max() > 0.4 * size:
                    self.refuse(f"la place « {name} » est sur une arête : son raccord s'écarte de la peau de {np.abs(high).max() * 100:.1f} cm, vers {where(at)}")
                out[f"{G.SENSE_BONE}_{side}_{k}"] = c, F, size
        return out

    def open(self, used):
        """The same head with its skin open at these places on both sides ("0": one of each pair), and sewn to the collar where the piece of a sense goes on from it."""
        out, names = copy.copy(self), [f"{G.SENSE_BONE}_{side}_{k}" for k in used for side in (1, -1)]
        # A bone more for each.
        was = self.bones[0]
        keep = [b for b in self.guide.bones["names"] if b in was or b in names]
        of = np.array([was.index(b) if b in was else -1 for b in keep])
        more = [self.places.get(b) for b in keep]
        out.bones = keep, *(np.array([m[j] if m else self.bones[j + 1][i] for i, m in zip(of, more)]) for j in (0, 1))
        out.sizes = np.array([[m[2]] * 3 if m else self.sizes[i] for i, m in zip(of, more)])
        wide = lambda w: np.where(of >= 0, w[:, of], 0.0)
        v, t = finer(self.skin.v, self.skin.t, [(self.places[name][0], self.places[name][2]) for name in names])
        _, n, w, _ = self.skin.near(v[len(self.skin.v) :])
        n, w, out.collars = np.concatenate([self.skin.n, n]), wide(np.concatenate([self.skin.w, w])), list(self.collars)
        out.planted = [(*x[:4], wide(x[4])) for x in self.planted]
        gone = np.zeros(len(self.locks["at"]) if self.locks else 0, bool)
        ring, normal = place_ring(self.guide.sense, self.guide)
        for name in names:
            c, F, size = self.places[name]
            t, loop, angle = hole(v, t, n, c, F, size)
            row = np.arange(len(ring)) + len(v)
            # Both edges go round the same way: a triangle each time one of them gets ahead.
            spin = np.arctan2(ring[:, 2], ring[:, 1])
            first = int(np.argmin(np.abs(np.angle(np.exp(1j * (spin - angle[0]))))))
            row, spin = np.roll(row, -first), np.roll(spin, -first)
            a, b = np.append(angle, angle[0] + 2 * np.pi), np.unwrap(np.append(spin, spin[0]))
            b += 2 * np.pi * np.round((angle[0] - b[0]) / (2 * np.pi))
            i, j, sewn = 0, 0, []
            while i < len(loop) or j < len(row):
                if j == len(row) or (i < len(loop) and a[i + 1] <= b[j + 1]):
                    sewn.append((loop[i], loop[(i + 1) % len(loop)], row[j % len(row)]))
                    i += 1
                else:
                    sewn.append((loop[i % len(loop)], row[(j + 1) % len(row)], row[j]))
                    j += 1
            v, n, t = np.concatenate([v, c + ring @ F * size]), np.concatenate([n, normal @ F]), np.concatenate([t, sewn])
            w = np.concatenate([w, np.tile(np.array([b == name for b in keep], float), (len(ring), 1))])
            collar = copy.copy(self.guide.sense)
            collar.v, collar.n, collar.bones, collar.w = v[-len(ring) :], n[-len(ring) :], [name], np.ones((len(ring), 1))
            out.collars.append((collar, np.arange(len(v) - len(ring), len(v))))
            if self.locks:
                q = (self.locks["at"] - c) @ F.T / size
                gone |= (np.hypot(q[:, 1], q[:, 2]) < OPENING) & (np.abs(q[:, 0]) < 1.5)
        e, count = edges(t)
        if set(e[count == 1].ravel().tolist()) != {k for _, row in out.collars for k in row.tolist()}:
            raise ValueError("deux places s'y touchent : les écarter, ou raccourcir leurs os")
        used_, back = np.unique(t, return_inverse=True)
        out.skin = Surface(v[used_], back.reshape(-1, 3), n[used_], w[used_])
        out.collars = [(c, np.searchsorted(used_, row)) for c, row in out.collars]
        if self.locks:
            out.locks = dict(self.locks, w=wide(self.locks["w"]), gone=gone)
        return out

    # -------------------------------------------------------------- what Unreal draws
    def models(self, ordinary, closed=(), cap=None, opened=()):
        """Every model made from this piece: name, what it holds, bones. ordinary: what the bones of an ordinary body do to a piece (animal.py). closed: places in use of the
        trunks whose empty ones are to be closed with this cap, such as "16". opened: places for a sense in use of the heads to open there, such as "0"."""
        again = (closed if cap else ()) if self.family == "Trunk" else opened if self.places else ()
        for places in (None, *again):
            try:
                piece = self if places is None else self.shut(cap, places) if self.family == "Trunk" else self.open(places)
            except ValueError as why:
                self.refuse(f"ouverte aux places « {places} » : {why}")
                continue
            for suffix, one_in, squeeze in VERSIONS.get(self.family, (("", 1, None),)):
                kept = None
                if piece.locks:
                    kept = spread(piece.locks["at"] / [one_in, 1, 1])
                    kept = kept[: int(np.ceil(len(kept) / one_in))]
                    if "gone" in piece.locks:
                        kept = kept[~piece.locks["gone"][kept]]
                name, made = self.name + suffix + (f"_At{places}" if places else ""), piece.model(kept, piece.stretch(ordinary[self.family], squeeze))
                if self.places:
                    made["places"] = {name_: (c, F, size / self.guide.wide) for name_, (c, F, size) in self.places.items()}
                made["sizes"] = piece.sizes
                yield name + ("_L" if self.both else ""), [made], piece.bones
                if self.both:
                    yield name + "_R", [mirrored(made)], mirrored_bones(piece.bones)

    def stretch(self, ordinary, squeeze):
        """What the bones of an ordinary body do to the shapes around them, one matrix a bone. squeeze: how much of its length it leaves a trunk, if not that of an ordinary one."""
        out = []
        for name, place, axes, size in zip(*self.bones, self.sizes):
            along, *thick = ordinary(name, place, axes, size)
            if squeeze and name.startswith("spine"):
                along = squeeze
            out.append(axes.T @ np.diag(np.maximum([along, *thick], 0.1)) @ axes)
        return np.array(out)

    def model(self, kept, stretch):
        """The skin, its margins, what is planted in it, and those of the locks that are kept."""
        s, guide = self.skin, self.guide
        parts = [put(guide, SKIN, s.v, s.t, s.n, s.w, tone=self.coat(s.v))]
        for collar, row in self.collars:
            v, t, n, w = self.margin(collar, row)
            parts.append(put(guide, SKIN, v, t, n, w, tone=self.coat(v[: len(row)])[np.arange(len(v)) % len(row)]))
        for matter, v, t, n, w in self.planted:
            parts.append(put(guide, matter, v, t, n, w, inside=self.gaze(v) if matter == EYE else None))
        if self.locks:
            parts.append(self.whole(kept, stretch))
        return join(parts)

    def coat(self, v):
        """How much the locks cover some points of the skin: all of it among them, nothing a little farther than from one to the next."""
        if not self.locks:
            return np.zeros(len(v))
        roots = self.locks["at"]
        near = KDTree(len(roots))
        for i, x in enumerate(roots.tolist()):
            near.insert(x, i)
        near.balance()
        reach = 1.3 * np.median([near.find_n(x, 5)[-1][2] for x in roots[:: max(1, len(roots) // 400)].tolist()])
        return np.clip(2 - np.array([near.find(x)[2] for x in v.tolist()]) / reach, 0, 1)

    def margin(self, collar, row):
        """A strip that goes on from a collar, under the skin of whatever piece comes there: vertices, triangles, normals, weights. Those of the collar come first."""
        s, size = self.skin, len(row)
        ring, normal = collar.v, collar.n
        # Square to the collar, along the skin, and away from the piece.
        out = unit(np.cross(np.roll(ring, -1, 0) - np.roll(ring, 1, 0), normal))
        touch = np.setdiff1d(s.t[np.isin(s.t, row).any(1)], row)
        near = s.v[touch][np.linalg.norm(s.v[touch][:, None] - ring[None], axis=2).argmin(0)]
        out *= -np.sign(((near - ring) * out).sum())
        far = min(MARGIN, 0.25 * np.linalg.norm(ring - ring.mean(0), axis=1).mean())
        # That of an ear goes straight down, like a root: around it, the skin of a head falls away more or less.
        ahead, low = (0.2, 1.0) if collar.name == G.SENSE else (1.0, DEPTH)
        v, n, w = np.concatenate([ring, ring + (out * ahead - normal * low) * far]), np.tile(normal, (2, 1)), np.tile(s.w[row], (2, 1))
        a = np.arange(size)
        b = (a + 1) % size
        t = np.concatenate([np.stack([a, b, b + size], 1), np.stack([a, b + size, a + size], 1)])
        flip = (np.cross(v[t[:, 1]] - v[t[:, 0]], v[t[:, 2]] - v[t[:, 0]]) * n[t].sum(1)).sum(1) < 0
        t[flip] = t[flip][:, ::-1]
        return v, t, n, w

    def gaze(self, v):
        """Vertices of an eye seen from in front: across and up, 1 at its edge. The bone of an eye stands at its centre and looks where it looks."""
        names, place, axes = self.bones
        eyes = [i for i, b in enumerate(names) if b.startswith("eye")]
        far = np.stack([np.linalg.norm(v - place[i], axis=1) for i in eyes], 1)
        mine = np.array(eyes)[far.argmin(1)]
        seen = np.einsum("nij,nj->ni", axes[mine], v - place[mine])
        return seen[:, 1:] / np.linalg.norm(seen, axis=1).max()

    def whole(self, kept, stretch):
        """Some of the locks, in the shape that the bones under their root will undo."""
        L = self.locks
        of = L["who"][L["t"][:, 0]]
        used, back = np.unique(L["t"][np.isin(of, kept)], return_inverse=True)
        root = L["who"][used]
        undo = np.linalg.inv(np.einsum("lb,bij->lij", L["w"], stretch))[root]
        shape = lambda x: np.einsum("nij,nj->ni", undo, x[used])
        # Drawn from its place: one lock more or less changes nothing for the others.
        tone = np.modf(np.abs(np.sin(np.round(L["at"], 4) @ [12.9898, 78.233, 37.719]) * 43758.5453))[0]
        off = L["v"] - L["at"][L["who"]]
        return put(self.guide, LOCK, L["at"][root] + shape(off), back.reshape(-1, 3), unit(shape(L["n"])), L["w"][root],
                   along=L["along"][used], across=L["across"][used], tone=tone[root], root=L["at"][root], off=off[used])  # fmt: skip

    def shut(self, cap, places):
        """The same trunk with its places for a limb closed by this cap, but for those given, from the rear: two open edges less for each, and nothing more to draw there."""
        out, first, number = copy.copy(self), cap.collars[0][0], lambda bone: int(bone.split("_")[1])
        parts, out.collars, out.planted, size = [], [], list(self.planted), len(self.skin.v)
        v, t, n, w = [self.skin.v], [self.skin.t], [self.skin.n], [self.skin.w]
        for collar, row in self.collars:
            kind, *spot = collar.name.split()
            if kind != FLANK or str(int(spot[0]) - 1) in places:
                out.collars.append((collar, row))
                continue
            # The cap is modelled at the first place on the left: from there, along the trunk, and to the other side.
            side = -1 if spot[1] == "droit" else 1
            turn = np.array([1, side, 1])
            shift, step = collar.v[0] - first.v[0] * turn, number(collar.bones[0]) - number(first.bones[0])
            follow = [self.bones[0].index(f"spine_{number(b) + step}") for b in cap.bones[0]]
            weights = lambda x: np.stack([x[:, follow.index(k)] if k in follow else np.zeros(len(x)) for k in range(len(self.bones[0]))], 1)
            onto = np.arange(len(cap.skin.v)) + size
            onto[cap.collars[0][1]] = row
            size += len(cap.skin.v)
            v, t, n, w = v + [cap.skin.v * turn + shift], t + [onto[cap.skin.t][:, ::side]], n + [cap.skin.n * turn], w + [weights(cap.skin.w)]
            out.planted += [(matter, a * turn + shift, b[:, ::side], c * turn, weights(d)) for matter, a, b, c, d in cap.planted]
            if cap.locks:
                L = cap.locks
                parts.append(dict(L, v=L["v"] * turn + shift, at=L["at"] * turn + shift, n=L["n"] * turn, t=L["t"][:, ::side], w=weights(L["w"])))
        # What is left of the ring of a cap is held by nothing.
        t = np.concatenate(t)
        used, back = np.unique(t, return_inverse=True)
        v, n, w = (np.concatenate(x)[used] for x in (v, n, w))
        out.skin = Surface(v, back.reshape(-1, 3), n, w)
        out.collars = [(collar, np.searchsorted(used, row)) for collar, row in out.collars]
        parts = [x for x in (self.locks, *parts) if x]
        if parts:
            vertices, locks = (np.cumsum([0] + [len(x[k]) for x in parts]) for k in ("v", "at"))
            out.locks = {k: np.concatenate([x[k] for x in parts]) for k in ("v", "n", "at", "w", "along", "across")}
            out.locks["t"] = np.concatenate([x["t"] + k for x, k in zip(parts, vertices)])
            out.locks["who"] = np.concatenate([x["who"] + k for x, k in zip(parts, locks)])
        return out


def place_ring(collar, guide):
    """The collar of a sense in the frame of its place, one unit wide, and its normals, in the order that goes round from the first axis to the second."""
    i = guide.bones["names"].index(collar.bones[0])
    F = guide.bones["axes"][i]
    return (collar.v - guide.bones["place"][i]) @ F.T / guide.wide, collar.n @ F.T


def finer(v, t, spots):
    """The same surface in smaller triangles around some spots (middle and size). Its vertices keep their numbers, the new ones come after them, and its open edges do not change."""
    b = bmesh.new()
    row = [b.verts.new(x) for x in v.tolist()]
    for f in t.tolist():
        b.faces.new([row[k] for k in f])
    spots = [(Vector(c), size) for c, size in spots]
    for _ in range(8):
        long = []
        for e in b.edges:
            if len(e.link_faces) == 2:
                far, middle = e.calc_length(), (e.verts[0].co + e.verts[1].co) / 2
                if any(far > GRAIN * size and (middle - c).length < 1.6 * size + far / 2 for c, size in spots):
                    long.append(e)
        if not long:
            break
        bmesh.ops.subdivide_edges(b, edges=long, cuts=1)
        bmesh.ops.triangulate(b, faces=[f for f in b.faces if len(f.verts) > 3])
    b.verts.index_update()
    v, t = np.array([x.co[:] for x in b.verts]), np.array([[x.index for x in f.verts] for f in b.faces])
    b.free()
    return v, t


def hole(v, t, n, c, F, size):
    """Takes away the skin around a place of a head: the triangles that are left, and the vertices of the edge of the hole in order, each with its angle around the place."""
    q = (v - c) @ F.T / size
    near, before = np.hypot(q[:, 1], q[:, 2]), edges(t)
    for wider in np.linspace(OPENING, 1.3 * OPENING, 7):
        gone = ((near < wider) & (np.abs(q[:, 0]) < 1.5) & (n @ F[0] > 0))[t].any(1)
        if not gone.any():
            continue
        # A fold may come back under the place: only the skin that holds together there goes.
        part = loose(len(v), t[gone])
        heart = part[t[gone][np.argmin(np.linalg.norm(v[t[gone]].mean(1) - c, axis=1))][0]]
        gone[gone] = part[t[gone][:, 0]] == heart
        e, count = edges(t[~gone])
        rim = e[(count == 1) & np.isin(e @ [len(v), 1], before[0][before[1] == 2] @ [len(v), 1])]
        if len(rim) and (np.unique(rim, return_counts=True)[1] == 2).all():
            beside = {}
            for a, b in rim.tolist():
                beside.setdefault(a, []).append(b), beside.setdefault(b, []).append(a)
            loop = [int(rim[0][0])]
            while len(loop) < 2 or loop[-1] != loop[0]:
                loop.append(next((x for x in beside[loop[-1]] if x not in loop[-2:-1]), loop[0]))
            loop = np.array(loop[:-1])
            angle = np.unwrap(np.arctan2(q[loop, 2], q[loop, 1]))
            if len(loop) == len(rim) and abs(angle[-1] - angle[0]) > np.pi:
                if angle[-1] < angle[0]:
                    loop = loop[::-1]
                    angle = np.unwrap(np.arctan2(q[loop, 2], q[loop, 1]))
                return t[~gone], loop, np.maximum.accumulate(angle)
    raise ValueError(f"la peau ne s'ouvre pas vers {where(c)}, trop près d'une autre place, d'un œil ou de la bouche : y déplacer l'os « {G.SENSE_BONE} », ou le raccourcir")


# ------------------------------------------------------------------ what a vertex holds
def put(guide, matter, v, t, n, w, along=0.0, across=0.0, tone=0.0, inside=None, root=None, off=None):
    """One part of a model, as Unreal gets it. Every vertex holds, besides its bones, its normal and the tangent of the skin (along the body, to the nose). The rest is in
    its texture coordinates, as Nanite keeps no colour of a model with bones:
    - UV0: its place on the still body (Guide.place); that of its root for a lock, so that a lock has one colour;
    - UV1: its matter in steps of a fifth; for a lock, 0 at its root and 1 at its tip;
    - UV2: a number drawn for each lock, or how much of a coat covers the skin; for a lock, 0 in its middle and 1 at its edges;
    - UV3: for an eye, its own drawing: across and up from the middle of the pupil, 1 at its edge.
    root, off: where a lock stands, and the way from there to each of its vertices as it was modelled. Unreal does not get them: they tell what becomes of it."""
    size, x = len(v), np.array([1.0, 0, 0])
    if root is None:
        # A vertex under the belly is there twice, once at each end of the turn.
        corner = guide.place(v, t)
        key, back = np.unique(np.concatenate([t.reshape(-1, 1), np.round(corner[:, :, 1].reshape(-1, 1) - guide.place(v)[t.ravel(), 1:])], 1), axis=0, return_inverse=True)
        of, t = key[:, 0].astype(int), back.reshape(-1, 3)
        v, n, w = v[of], n[of], w[of]
        along, across, tone = (np.broadcast_to(a, (size,))[of] for a in (along, across, tone))
        place, size = guide.place(v) + np.stack([0 * key[:, 1], key[:, 1]], 1), len(v)
    else:
        place = guide.place(root)
    uv = np.zeros((size, 4, 2))
    uv[:, 0], uv[:, 1, 0], uv[:, 1, 1], uv[:, 2, 0], uv[:, 2, 1] = place, matter / 5, along, tone, across
    if inside is not None:
        uv[:, 3] = inside[of]
    tangent = x - n * n[:, :1]
    tangent = unit(np.where(np.linalg.norm(tangent, axis=1, keepdims=True) > 1e-3, tangent, [0.0, 0, 1]))
    tangent = unit(tangent - n * (tangent * n).sum(1, keepdims=True))
    # The eight heaviest bones of each vertex.
    which = np.argsort(-w, axis=1, kind="stable")[:, :INFLUENCES]
    w = np.take_along_axis(w, which, 1)
    w = np.where(w > 1e-4, w, 0)
    own = dict(root=v, off=0 * v, locks=0) if root is None else dict(root=root, off=off, locks=len(np.unique(root, axis=0)))
    return dict(v=v, t=t, n=n, tan=tangent, uv=uv, which=which, w=w / w.sum(1, keepdims=True), **own)


def join(parts):
    shift = np.cumsum([0] + [len(p["v"]) for p in parts])
    wide = max(p["w"].shape[1] for p in parts)
    pad = lambda x: np.pad(x, ((0, 0), (0, wide - x.shape[1])))
    out = {key: np.concatenate([pad(p[key]) if key in ("which", "w") else p[key] for p in parts]) for key in ("v", "n", "tan", "uv", "which", "w", "root", "off")}
    out["t"], out["locks"] = np.concatenate([p["t"] + s for p, s in zip(parts, shift)]), sum(p["locks"] for p in parts)
    return out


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
    return "Mannequin", [put(guide, SKIN, G.coordinates(m), t, n, w)], (bones["names"], bones["place"], bones["axes"])


def mirrored(made):
    """The same model for the other side."""
    turn = np.array([1.0, -1, 1])
    out = dict(made, **{key: made[key] * turn for key in ("v", "n", "tan", "root", "off")}, t=made["t"][:, ::-1], uv=made["uv"].copy())
    out["uv"][:, 0, 1] = 1 - out["uv"][:, 0, 1]
    return out


def mirrored_bones(bones):
    names, place, axes = bones
    return names, place * [1, -1, 1], axes * [1, -1, 1] * np.array([[1], [-1], [1]])
