"""portrait.py -- sortie.png [angles...] : la tete et son pelage en studio, avec les matieres de la planche. Options NU=1 (sans meches), SOL (graine)."""
import sys
sys.path.insert(0, "C:/dev/evolution/.claude/worktrees/lot-v2/Saved/A2/tete")
import math, bpy, numpy as np, forme as F, assemble as Z, pelage as G, evo_kit as K, evo_look as LK, evo_piece as E, evo_pieces as P
from evo_kit import unit
from mathutils import Matrix, Vector
out, *more = sys.argv[sys.argv.index("--") + 1:]
S = P.dummy(F.NAME); s = S["s"]; made = Z.skin(S); coat = G.grow(S, made)
bpy.ops.wm.read_factory_settings(use_empty=True)
S["genes"] = LK.A.SPECIES["soloudor"]
def hide():
    v, t, n = made["v"], made["t"], made["n"]; B = LK.where(S, v, n); paint = LK.natural(S, B) * (0.72 + 0.28 * G.bald(made["q"]))[:, None]; zero = np.zeros(len(v))
    b = K.Shader("Mouille"); wet = b.finish(b.surface(tuple(LK.col("#17100e")), rough=0.25, spec=0.5, coat=0.5, coat_rough=0.1), haze=False); fur = LK.coat_material("fur")
    me = K.make_mesh("peau", v, t, normals=n, material=fur, attrs=dict(paint=paint, u=zero, w=zero, who=zero)); me.materials.append(wet); me.polygons.foreach_set("material_index", (made["matter"] == E.WET).astype(np.int32)); K.add_object("peau", me)
    c = LK.natural(S, coat["B"]); rng = np.random.default_rng(5); k = len(c); who, l, u = coat["who"], coat["along"], coat["across"]
    tone = (0.42 + 0.78 * K.smooth(0.02, 0.6, l)) * np.exp(rng.normal(0, 0.09, k))[who] * (1 - 0.28 * u * u)
    K.add_object("meches", K.make_mesh("meches", coat["v"], coat["t"], normals=coat["n"], material=fur, attrs=dict(paint=np.clip(c[who] * tone[:, None], 0.002, 1), u=u, w=l, who=rng.uniform(0.02, 1, k)[who])))
hide()
iris = LK.palette(S["genes"])["eye"]; glass = LK.eye_material(iris * 0.62, iris * 0.34); iv, it = K.ico(4); dome = iv * (1 + 0.1 * LK.smooth(0.55, 0.95, iv[:, :1]))
for k, (e, r, ahead, up, _) in enumerate(LK.eyes(S)):
    o = K.add_object(f"oeil{k}", K.make_mesh(f"oeil{k}", dome, it, normals=K.vertex_normals(dome, it), material=glass)); side = np.cross(up, ahead); o.matrix_world = Matrix([[ahead[i] * r, side[i] * r, up[i] * r, e[i]] for i in range(3)] + [[0, 0, 0, 1]])
wd = bpy.data.worlds.new("Sky"); bg = wd.node_tree.nodes["Background"]; bg.inputs[0].default_value = (0.62, 0.74, 0.86, 1); bg.inputs[1].default_value = 0.75; bpy.context.scene.world = wd
K.sun(unit(np.array([0.45, 0.8, 1.0])), (1.0, 0.96, 0.9), 3.4, 2.0); d = bpy.data.lights.new("Catch", "AREA"); d.size, d.energy = 1.2, 20; lamp = K.add_object("Catch", d)
K.setup(760, 680, 28, view="Standard"); c = S["skull"]; mid = c + np.array([0.3, 0, -0.05]) * s
views = ((40, 0.16, mid, 2.5), (90, 0.0, mid, 2.5), (6, 0.1, c + np.array([0.5, 0, 0.0]) * s, 1.5), (62, 0.5, c + np.array([0.15, 0.1, 0.1]) * s, 1.5)); paths = []
for k, (turn, high, aim, wide) in enumerate(views):
    a = math.radians(turn); way = unit(np.array([math.cos(a), math.sin(a), high])); cam = K.camera((aim + way * 7).tolist(), aim.tolist(), 36 * 7 / (wide * s)); lamp.location = (c + way * 2.6 + np.array([0, 0, 1.4])).tolist(); lamp.rotation_euler = (Vector(c.tolist()) - lamp.location).to_track_quat("-Z", "Y").to_euler()
    p = out.replace(".png", f"_{k}.png"); K.render(p); paths.append(p); bpy.data.objects.remove(cam)
pix = []
for p in paths:
    im = bpy.data.images.load(p); y = np.empty(len(im.pixels), np.float32); im.pixels.foreach_get(y); pix.append(y.reshape(im.size[1], im.size[0], 4))
full = np.concatenate([np.concatenate(pix[2:], 1), np.concatenate(pix[:2], 1)], 0); im = bpy.data.images.new("tout", full.shape[1], full.shape[0]); im.pixels.foreach_set(full.ravel()); im.filepath_raw, im.file_format = out, "PNG"; im.save()
