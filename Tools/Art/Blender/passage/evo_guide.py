"""Evolution, from Blender to Unreal: the guide that all the pieces of an animal are modelled on (Tools/Art/Blender/animaux/gabarit.blend).

It holds a still body, its bones, and the collars: the rings of vertices where two pieces meet, with their places, their normals and their weights. Nobody edits a
collar alone: every piece that ends there takes its numbers, and that is what keeps the skin closed.

Lengths are in metres of Blender. X forward, Y left, Z up. The axes of a bone are given as rows: along it, to its left, up.
"""

import bpy
import numpy as np

COLLARS, BONES, SENSE = "Raccords", "Os", "sens"  # names in the file; the last one is the collar of what stands on a place for a sense, on any head
NORMAL, FAMILIES, SIZE = "normale", "familles", "taille"
SENSE_BONE = "sense"  # a place for a sense: its name goes on with its side (1 on the left, -1 on the right, 0 in the middle) and its number


def coordinates(m):
    v = np.empty(len(m.vertices) * 3, np.float32)
    m.vertices.foreach_get("co", v)
    return v.reshape(-1, 3).astype(float)


def weights(o, m, only=None):
    """Weights of the vertices of a mesh: names of the groups, and one row a vertex."""
    names = [g.name for g in o.vertex_groups]
    w = np.zeros((len(m.vertices), len(names)))
    for i in range(len(m.vertices)) if only is None else only:
        for g in m.vertices[i].groups:
            if g.group < len(names):
                w[i, g.group] = g.weight
    return names, w


def give_weights(o, names, w):
    """The other way round: groups of an object from one row a vertex."""
    for k, name in enumerate(names):
        g = o.vertex_groups.new(name=name)
        value, which = np.unique(np.round(w[:, k], 7), return_inverse=True)
        for j, x in enumerate(value):
            if x > 0:
                g.add(np.flatnonzero(which == j).tolist(), float(x), "REPLACE")


def bones_of(o):
    """Names, places, axes and sizes of the bones of an armature, at rest."""
    wide = lambda b: (b.length,) * 3 if b.name.startswith(SENSE_BONE) else b.get(SIZE, (0, 0, 0))  # a place for a sense is as wide as its bone is long
    out = [(b.name, b.head_local[:], (b.y_axis[:], (-b.x_axis)[:], b.z_axis[:]), wide(b)) for b in o.data.bones]
    names, place, axes, size = zip(*out)
    return dict(names=list(names), place=np.array(place, float), axes=np.array(axes, float), size=np.array([tuple(s) for s in size], float))


class Collar:
    """One ring of vertices, in order all around it."""

    def __init__(self, o):
        m = o.data
        self.name, self.families, self.v = o.name, o[FAMILIES].split(), coordinates(m)
        n = np.empty(len(self.v) * 3, np.float32)
        m.attributes[NORMAL].data.foreach_get("vector", n)
        self.n = n.reshape(-1, 3).astype(float)
        self.bones, self.w = weights(o, m)


class Guide:
    """What the file holds: collars, bones, and the length of the still body, from the tip of its tail to its nose. path: none when it is the open file."""

    def __init__(self, path=None):
        if path:
            with bpy.data.libraries.load(path, link=False) as (_, wanted):
                wanted.collections, wanted.objects = [COLLARS], [BONES]
            rings, rig = wanted.collections[0], wanted.objects[0]
        else:
            rings, rig = bpy.data.collections[COLLARS], bpy.data.objects[BONES]
        self.collars = [Collar(o) for o in rings.objects]
        self.bones, (self.tail, self.nose, self.radius) = bones_of(rig), rig[SIZE]
        self.families = {f for c in self.collars for f in c.families}
        self.sense = next(c for c in self.collars if c.name == SENSE)
        self.wide = float(self.bones["size"][self.bones["names"].index(self.sense.bones[0])][0])  # of the place it is drawn on
        if path:
            for o in [*rings.objects, rig]:
                bpy.data.objects.remove(o)
            bpy.data.collections.remove(rings)

    def of(self, family):
        return [c for c in self.collars if family in c.families]

    def place(self, v, t=None):
        """Where points stand on the still body: along it (0 tip of the tail, 1 nose) and around it (0.5 the back, 0 and 1 under the belly). On a limb, the
        second one goes on with the distance to the body. t: triangles; their corners are then given one by one, without a jump under the belly."""
        far = np.hypot(v[:, 1], v[:, 2])
        turn = np.arctan2(v[:, 1], v[:, 2])
        turn = turn + np.sign(turn) * np.maximum(0, far - self.radius) / self.radius
        out = np.stack([(v[:, 0] - self.tail) / (self.nose - self.tail), 0.5 + turn / (2 * np.pi)], 1)
        if t is None:
            return out
        out = out[t]
        out[:, :, 1] += (out[:, :, 1].max(1, keepdims=True) - out[:, :, 1] > 0.5) * 1.0
        return out
