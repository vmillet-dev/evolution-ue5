"""fil.py -- demi.npz sortie.png : le maillage en fil, sous trois angles, lignes gardees en couleur."""
import sys
sys.path.insert(0, "C:/dev/evolution/.claude/worktrees/lot-v2/Saved/A2/tete")
import math, bpy, numpy as np, forme as F, evo_kit as K, evo_look as LK, evo_pieces as P
from evo_kit import unit
src, out = sys.argv[sys.argv.index("--") + 1:][:2]
d = np.load(src); v, t = d["v"], d["t"]; line = d["line"] if "line" in d else np.zeros((0, 3), int)
bpy.ops.wm.read_factory_settings(use_empty=True); S = P.dummy(F.NAME); s = S["s"]
n = K.vertex_normals(v, t)
b = K.Shader("Peau"); skin = b.finish(b.surface(tuple(LK.col("#c98b5e")), rough=0.6, spec=0.2), haze=False)
o = K.add_object("peau", K.make_mesh("peau", v, t, normals=n, material=skin))
b = K.Shader("Fil"); ink = b.finish(b.surface(tuple(LK.col("#3a1f12")), rough=1, spec=0), haze=False)
w = K.add_object("fil", K.make_mesh("fil", v + n * 2e-4, t, material=ink)); x = w.modifiers.new("fil", "WIREFRAME"); x.thickness = 0.0011; x.use_replace = True; x.use_even_offset = False
for on, c in ((1, "#2060ff"), (2, "#ff2020"), (4, "#20c040"), (8, "#c020ff"), (16, "#ffcc00"), (32, "#101010")):
    e = line[line[:, 2] == on][:, :2]
    if not len(e): continue
    b = K.Shader(f"L{on}"); mat = b.finish(b.surface(tuple(LK.col(c)), rough=1, spec=0), haze=False)
    cu = bpy.data.curves.new(f"l{on}", "CURVE"); cu.dimensions = "3D"; cu.bevel_depth = 0.0016
    for a, z in e:
        sp = cu.splines.new("POLY"); sp.points.add(1); sp.points[0].co = (*(v[a] + n[a] * 6e-4), 1); sp.points[1].co = (*(v[z] + n[z] * 6e-4), 1)
    cu.materials.append(mat); K.add_object(f"l{on}", cu)
iv, it = K.ico(4)
for c, r, look, up, side in LK.eyes(S)[:1]:
    b = K.Shader("Oeil"); K.add_object("oeil", K.make_mesh("oeil", iv * r + c, it, normals=iv, material=b.finish(b.surface(tuple(LK.col("#e8e8e8")), rough=0.3, spec=0.5), haze=False)))
wd = bpy.data.worlds.new("Sky"); wd.node_tree.nodes["Background"].inputs[0].default_value = (0.62, 0.74, 0.86, 1); bpy.context.scene.world = wd
K.sun(unit(np.array([0.45, 0.8, 1.0])), (1, 1, 1), 2.6, 2.0); K.setup(1000, 800, 16, view="Standard")
c = S["skull"]; views = ((90, 0.05, c + np.array([0.35, 0, -0.05]) * s, 2.3), (48, 0.1, LK.eyes(S)[0][0], 0.62), (40, -0.05, c + np.array([1.05, 0.05, -0.25]) * s, 0.7))
paths = []
for k, (turn, high, aim, wide) in enumerate(views):
    a = math.radians(turn); way = unit(np.array([math.cos(a), math.sin(a), high])); cam = K.camera((aim + way * 7).tolist(), aim.tolist(), 36 * 7 / (wide * s)); p = out.replace(".png", f"_{k}.png"); K.render(p); paths.append(p); bpy.data.objects.remove(cam)
pix = []
for p in paths:
    im = bpy.data.images.load(p); y = np.empty(len(im.pixels), np.float32); im.pixels.foreach_get(y); pix.append(y.reshape(im.size[1], im.size[0], 4))
full = np.concatenate(pix, 1); im = bpy.data.images.new("tout", full.shape[1], full.shape[0]); im.pixels.foreach_set(full.ravel()); im.filepath_raw, im.file_format = out, "PNG"; im.save()
