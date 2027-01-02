"""apercu.py -- sortie.png [pas] [tete] : la forme seule, en terre, sous quatre angles (trois quarts comme la planche, profil, face, trois quarts haut)."""
import math
import sys

import bpy
import numpy as np

sys.path.insert(0, "C:/dev/evolution/.claude/worktrees/lot-v2/Saved/A2/tete")
import forme as F
import evo_kit as K
import evo_look as LK
import evo_pieces as P
from evo_kit import smin, unit

out, *more = sys.argv[sys.argv.index("--") + 1 :]
step = float(more[0]) if more else 0.012
name = more[1] if len(more) > 1 else F.NAME
bpy.ops.wm.read_factory_settings(use_empty=True)
S = P.dummy(name)
body = lambda p: smin(P.tube(p), LK.head_distance(S, p), S["neck_k"])
c = S["skull"]
low, high = c + np.array([-0.75, -0.6, -0.75]) * S["s"] * 1.25, c + np.array([1.5, 0.6, 0.8]) * S["s"] * 1.1
v, t = LK.solid(body, low, high, step)
n = K.vertex_normals(v, t)
print("FORME", len(t), "triangles")
iris = LK.palette(LK.A.SPECIES["soloudor"])["eye"]
glass = LK.eye_material(iris * 0.62, iris * 0.34)
iv, it = K.ico(4)
dome = iv * (1 + 0.1 * LK.smooth(0.55, 0.95, iv[:, :1]))
b = K.Shader("Terre")
clay = b.finish(b.surface(tuple(LK.col("#c98b5e")), rough=0.55, spec=0.3, soft=0.08, soft_radius=(0.05, 0.03, 0.02)), haze=False)
S["genes"] = LK.A.SPECIES["soloudor"]
B = LK.where(S, v, n)
paint = LK.natural(S, B)
if name == F.NAME:
    q = LK.to_head(S, v)
    wet = LK.smooth(0.016, 0.004, F.nose(q) - np.maximum(F.head(q), -0.02)) * (q[:, 0] > 1.1)
    paint = LK.mixed(paint, LK.col("#17100e"), LK.smooth(0.3, 0.7, wet))
zero = np.zeros(len(v))
mat = LK.coat_material("fur") if "terre" not in more else clay
objects = [K.add_object("peau", K.make_mesh("peau", v, t, normals=n, material=mat, attrs=dict(paint=paint, u=zero, w=zero, who=zero)))]
from mathutils import Matrix

for k, (e, r, ahead, up, _) in enumerate(LK.eyes(S)):
    o = K.add_object(f"oeil{k}", K.make_mesh(f"oeil{k}", dome, it, normals=K.vertex_normals(dome, it), material=glass))
    side = np.cross(up, ahead)
    o.matrix_world = Matrix([[ahead[i] * r, side[i] * r, up[i] * r, e[i]] for i in range(3)] + [[0, 0, 0, 1]])
    objects.append(o)
aim = c + np.array([0.42, 0, -0.05]) * S["s"]
w = bpy.data.worlds.new("Sky")
w.node_tree.nodes["Background"].inputs[0].default_value = (0.62, 0.74, 0.86, 1)
w.node_tree.nodes["Background"].inputs[1].default_value = 0.75
bpy.context.scene.world = w
K.sun(unit(np.array([0.45, 0.8, 1.0])), (1.0, 0.96, 0.9), 3.2, 2.0)
d = bpy.data.lights.new("Catch", "AREA")
d.size, d.energy = 1.2, 20
o = K.add_object("Catch", d)
K.setup(620, 560, 24, view="Standard")
bpy.context.scene.cycles.device = "GPU"
prefs = bpy.context.preferences.addons["cycles"].preferences
for kind in ("OPTIX", "CUDA", "HIP"):
    try:
        prefs.compute_device_type = kind
        break
    except TypeError:
        pass
prefs.get_devices()
for x in prefs.devices:
    x.use = True
paths = []
for k, (turn, high_, zoom) in enumerate(((38, 0.16, 1.0), (90, 0.0, 1.0), (4, 0.05, 1.15), (52, 0.8, 1.0))):
    a = math.radians(turn)
    way = unit(np.array([math.cos(a), math.sin(a), high_]))
    eye = aim + way * 7.0
    cam = K.camera(eye.tolist(), aim.tolist(), 36 * 7.0 / (2.35 * S["s"] / zoom))
    o.location = (c + way * 2.6 + np.array([0, 0, 1.4])).tolist()
    from mathutils import Vector

    o.rotation_euler = (Vector(c.tolist()) - o.location).to_track_quat("-Z", "Y").to_euler()
    path = out.replace(".png", f"_{k}.png")
    K.render(path)
    paths.append(path)
    bpy.data.objects.remove(cam)
# Une seule image de deux sur deux.
pix = []
for path in paths:
    im = bpy.data.images.load(path)
    x = np.empty(len(im.pixels), np.float32)
    im.pixels.foreach_get(x)
    pix.append(x.reshape(im.size[1], im.size[0], 4))
full = np.concatenate([np.concatenate(pix[2:], 1), np.concatenate(pix[:2], 1)], 0)
im = bpy.data.images.new("tout", full.shape[1], full.shape[0])
im.pixels.foreach_set(full.ravel())
im.filepath_raw, im.file_format = out, "PNG"
im.save()
print("APERCU", out)
