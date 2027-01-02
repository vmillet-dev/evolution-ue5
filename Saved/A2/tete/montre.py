"""montre.py -- sortie.png [pose] : la peau assemblee, en couleurs de la planche, sous quatre angles. pose : "repos", "bouche" (ouverte), "yeux" (fermes)."""
import sys
sys.path.insert(0, "C:/dev/evolution/.claude/worktrees/lot-v2/Saved/A2/tete")
import math, bpy, numpy as np, forme as F, assemble as Z, maille as M, evo_kit as K, evo_look as LK, evo_piece as E, evo_pieces as P
from evo_kit import unit
from mathutils import Matrix, Vector
out, pose = (sys.argv[sys.argv.index("--") + 1:] + ["repos"])[:2]
S = P.dummy(F.NAME); s = S["s"]; made = Z.skin(S)
print("PEAU", M.report(made["v"], made["t"]))
bpy.ops.wm.read_factory_settings(use_empty=True)
B = made["bones"]; turns = {}
if pose in ("bouche", "tout"): turns["jaw"] = ((0, 1, 0), 24)
if pose in ("yeux", "tout"):
    for side in (1, -1):
        c, r, aside, up, look = F.eye_frame(side); axis = np.cross(up, look)
        turns[f"lid_{side}_0"], turns[f"lid_{side}_1"] = (axis, 64), (axis, -18)
v = Z.moved(made, B, turns) if turns else made["v"]; t = made["t"]
n = K.vertex_normals(v, t) if turns else made["n"]
S["genes"] = LK.A.SPECIES["soloudor"]
paint = LK.natural(S, LK.where(S, made["v"], made["n"]))
q = made["q"]
bpy.context.scene.render.engine = "CYCLES"
b = K.Shader("Mouille"); wet = b.finish(b.surface(tuple(LK.col("#17100e")), rough=0.22, spec=0.5, coat=0.6, coat_rough=0.08), haze=False)
zero = np.zeros(len(v)); mats = [LK.coat_material("fur"), wet]
me = K.make_mesh("peau", v, t, normals=n, material=mats[0], attrs=dict(paint=paint, u=zero, w=zero, who=zero)); me.materials.append(mats[1])
me.polygons.foreach_set("material_index", (made["matter"] == E.WET).astype(np.int32)); K.add_object("peau", me)
iris = LK.palette(S["genes"])["eye"]; glass = LK.eye_material(iris * 0.62, iris * 0.34); iv, it = K.ico(4)
dome = iv * (1 + 0.1 * LK.smooth(0.55, 0.95, iv[:, :1]))
for k, (e, r, ahead, up, _) in enumerate(LK.eyes(S)):
    o = K.add_object(f"oeil{k}", K.make_mesh(f"oeil{k}", dome, it, normals=K.vertex_normals(dome, it), material=glass)); side = np.cross(up, ahead)
    o.matrix_world = Matrix([[ahead[i] * r, side[i] * r, up[i] * r, e[i]] for i in range(3)] + [[0, 0, 0, 1]])
wd = bpy.data.worlds.new("Sky"); bg = wd.node_tree.nodes["Background"]; bg.inputs[0].default_value = (0.62, 0.74, 0.86, 1); bg.inputs[1].default_value = 0.75; bpy.context.scene.world = wd
K.sun(unit(np.array([0.45, 0.8, 1.0])), (1.0, 0.96, 0.9), 3.2, 2.0)
d = bpy.data.lights.new("Catch", "AREA"); d.size, d.energy = 1.2, 20; lamp = K.add_object("Catch", d)
K.setup(760, 680, 24, view="Standard")
c = S["skull"]; mid = c + np.array([0.42, 0, -0.05]) * s; face = c + np.array([0.75, 0.1, -0.12]) * s
views = ((38, 0.16, mid, 2.2), (90, 0.0, mid, 2.2), (6, 0.02, c + np.array([0.6, 0, -0.1]) * s, 1.25), (46, 0.02, face, 1.15))
paths = []
for k, (turn, high, aim, wide) in enumerate(views):
    a = math.radians(turn); way = unit(np.array([math.cos(a), math.sin(a), high])); cam = K.camera((aim + way * 7).tolist(), aim.tolist(), 36 * 7 / (wide * s))
    lamp.location = (c + way * 2.6 + np.array([0, 0, 1.4])).tolist(); lamp.rotation_euler = (Vector(c.tolist()) - lamp.location).to_track_quat("-Z", "Y").to_euler()
    p = out.replace(".png", f"_{k}.png"); K.render(p); paths.append(p); bpy.data.objects.remove(cam)
pix = []
for p in paths:
    im = bpy.data.images.load(p); y = np.empty(len(im.pixels), np.float32); im.pixels.foreach_get(y); pix.append(y.reshape(im.size[1], im.size[0], 4))
full = np.concatenate([np.concatenate(pix[2:], 1), np.concatenate(pix[:2], 1)], 0); im = bpy.data.images.new("tout", full.shape[1], full.shape[0]); im.pixels.foreach_set(full.ravel()); im.filepath_raw, im.file_format = out, "PNG"; im.save()
