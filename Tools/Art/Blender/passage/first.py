"""Evolution: the first version of the files that hold the models of the game, made once from the sketches of the overhaul (../univers). Where a file exists, nothing is
done: from then on it is the source, and whoever works on it in Blender is never overwritten.

    blender --background --factory-startup --python first.py -- [name ...]       names: gabarit, troncs, queues, tetes, membres, pieds, bouchons, sens, chene; all by default

These pieces are placeholders: they carry the measures and the tools of the next steps, not the look of the game. Their skin is lighter than that of the sketches.
"""

import itertools
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, "..", "univers")]
import bpy
import numpy as np

import evo_flora as F
import evo_guide as G
import evo_kit as K
import evo_look as LK
import evo_piece as E
import evo_pieces as P
import evo_skin as X
from evo_kit import unit

ANIMALS, TREES = (os.path.normpath(os.path.join(HERE, "..", d)) for d in ("animaux", "arbres"))
FILES = dict(troncs="trunk", queues="tail", tetes="head", membres="limb", pieds="end", bouchons="cap", sens="sense")
SHARE = 0.25  # of the triangles of the sketches
NOTE = """Ce fichier est la source des modèles du jeu : aucun script ne le réécrit.

Après une retouche : enregistrer, puis lancer  .\\Tools\\Models.ps1  depuis la racine du projet. C'est tout.

{}
Le guide complet : Docs/Art/PASSAGE.md
"""
PIECE_NOTE = """- Une pièce = un objet de la collection « Pièces ». Son nom commence par sa famille : Trunk_, Tail_, Head_, Limb_, End_ (main ou pied), Cap_ (bouchon), Sense_ (oreille).
  Une copie renommée donne une pièce de plus dans Unreal.
- On peut ranger les pièces où l'on veut dans la scène. En mode Édition, ne pas bouger le bord ouvert : c'est le raccord avec la pièce voisine.
- Une mèche est une petite forme plantée dans la peau. On peut la tirer, la copier, la supprimer. Son pied doit toucher la peau.
- Les matières disent ce qu'est chaque face : Peau, Mèches, Corne, Œil, Voile, Truffe.
- Un membre, un pied, un bouchon et une oreille ne se font que du côté gauche : la commande fait le droit.
- Une tête a huit places pour ses sens : les os « sense_1_0 » à « sense_1_7 », posés sur sa peau du côté gauche, l'axe vers le dehors. Déplacer un os déplace la place,
  l'allonger l'agrandit. La commande ouvre la peau là où une oreille se pose.
"""
GUIDE_NOTE = """Le gabarit : le corps de repos, ses os et ses raccords. Toutes les pièces sont faites dessus, et toutes en dépendent : ne pas y toucher.
"""
TREE_NOTE = """- Un arbre = son bois, dans la collection « Arbres », et sous lui les places de ses feuilles : un point par feuille.
- Retoucher la feuille (collection « Feuilles ») change tout l'arbre. Elle part de son origine, vers X, sa face du dessus vers Z.
- Déplacer, copier ou supprimer un point déplace, ajoute ou retire une feuille.
- La commande fait elle-même les versions plus légères, vues de loin.
"""


def start(note):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    text = bpy.data.texts.new("LISEZ-MOI")
    text.write(NOTE.format(note))


def save(path):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    bpy.ops.wm.save_as_mainfile(filepath=path, compress=True)
    print("FIRST", path, os.path.getsize(path) // 1024, "Ko")


def collection(name, hidden=False):
    c = bpy.data.collections.new(name)
    bpy.context.scene.collection.children.link(c)
    c.hide_viewport = hidden
    return c


# ------------------------------------------------------------------ bones
def rig(name, names, place, axes, size, where):
    data = bpy.data.armatures.new(name)
    o = bpy.data.objects.new(name, data)
    where.objects.link(o)
    bpy.context.view_layer.objects.active = o
    bpy.ops.object.mode_set(mode="EDIT")
    for key, p, a, s in zip(names, place, axes, size):
        b = data.edit_bones.new(key)
        b.head = p
        b.tail = b.head + type(b.head)(a[0] * float(np.clip(s[0], 0.03, 0.4)))
        b.align_roll(type(b.head)(a[2]))
    bpy.ops.object.mode_set(mode="OBJECT")
    for key, s in zip(names, size):
        data.bones[key][G.SIZE] = [float(x) for x in s]
    o.show_in_front = True
    return o


def slim(skin, bones, share, held=(), drop=(), gap=0.12):
    """A skin in fewer triangles that still follows its bones: vertices, triangles, normals, weights. The still body is straight: judged on its shape alone, its back
    would become a few triangles from one end to the other, that no spine could bend. So it is made lighter while its bones shake it, each one its own way by a
    third of its thickness, then laid straight again. It keeps more triangles than asked where it would leave the true skin by more than `gap`, in thicknesses of
    the body there. bones: axes and sizes, in the order of the weights. held, drop: see `evo_piece.lighten`."""
    axes, size = bones
    turn = 2.4 * np.arange(len(axes))[:, None]
    push = 0.33 * size[:, 1:2] * (np.cos(turn) * axes[:, 1] + np.sin(turn) * axes[:, 2])
    shaken = E.Surface(skin.v + skin.w @ push, skin.t, skin.n, skin.w)
    while True:
        v, t = E.lighten(shaken.v, skin.t, share, held, drop)
        middle = v[t].mean(1)
        at, _, w, _ = shaken.near(middle)
        if share >= 1 or (np.linalg.norm(middle - at, axis=1) <= gap * (w @ size[:, 1])).all():
            break
        share = min(1.0, share * 1.35)
    v, n, w, _ = shaken.near(v, skin.v)
    return v, t, n, w


# ------------------------------------------------------------------ collars
def around(t):
    """Vertices of each open edge of a surface, in order."""
    e, n = E.edges(t)
    near, out = {}, []
    for a, b in e[n == 1].tolist():
        near.setdefault(a, []).append(b), near.setdefault(b, []).append(a)
    while near:
        ring = [min(near)]
        while True:
            more = [b for b in near.pop(ring[-1]) if b in near]
            if not more:
                break
            ring.append(more[0])
        out.append(np.array(ring))
    return out


def rings():
    """The collars of the sketches, one vertex out of two."""
    trunk, cap, limb = P.make("trunk", "plain"), P.make("cap", "plain"), P.make("limb", "plain")
    out = {}
    for name, p, mine in (
        ("croupe", trunk, lambda v: v[:, 0].max() < P.RUMP + 0.1),
        ("nuque", trunk, lambda v: v[:, 0].min() > P.NAPE - 0.1),
        ("flanc", cap, lambda v: True),
        ("cheville", limb, lambda v: v[:, 2].max() < -0.8),
    ):
        ring = next(r for r in around(p["t"]) if mine(p["v"][r]))
        ring = ring[::2] if len(ring) > 40 else ring
        w = np.zeros((len(ring), len(p["bones"])))
        np.add.at(w, (np.arange(len(ring))[:, None], p["which"][ring]), p["w"][ring])
        on = w.sum(0) > 0
        out[name] = p["v"][ring], p["n"][ring], np.array(p["bones"])[on].tolist(), w[:, on]
    v, n = P.sense_ring(*X.senses(P.dummy())["sense_1_0"])
    out["sens"] = v, n, ["sense_1_0"], np.ones((len(v), 1))
    return out


def guide():
    """gabarit.blend"""
    start(GUIDE_NOTE)
    S = P.dummy(fins=1, shell=1, plates=1, vane=1)
    B = X.bones(S)
    nose = float(S["skull"][0] + 1.3 * P.HEAD)
    o = rig(G.BONES, B["names"], B["place"], B["axes"], B["size"], bpy.context.scene.collection)
    o[G.SIZE] = (float(-P.TAIL), nose, float(P.R))
    where = collection(G.COLLARS)

    def ring(name, families, v, n, bones, w):
        m = bpy.data.meshes.new(name)
        m.from_pydata(v.tolist(), [(i, (i + 1) % len(v)) for i in range(len(v))], [])
        m.attributes.new(G.NORMAL, "FLOAT_VECTOR", "POINT").data.foreach_set("vector", n.astype(np.float32).ravel())
        r = bpy.data.objects.new(name, m)
        r[G.FAMILIES] = families
        where.objects.link(r)
        G.give_weights(r, bones, w)

    of = rings()
    ring("croupe", "Trunk Tail", *of["croupe"])
    ring("nuque", "Trunk Head", *of["nuque"])
    ring("cheville", "Limb End", *of["cheville"])
    ring(G.SENSE, "Sense", *of["sens"])
    v, n, bones, w = of["flanc"]
    for k in range(P.PLACES):
        for side, word in ((1, "gauche"), (-1, "droit")):
            families = "Trunk Limb Cap" if (k, side) == (0, 1) else "Trunk"
            ring(f"flanc {k + 1} {word}", families, P.moved(v, k, side), n * [1, side, 1], [P.renamed(b, k, 0) for b in bones], w)
    # The still body itself, to see where a piece goes.
    S = P.dummy()
    v, t, _ = P.surface(X.field(S), (-P.TAIL - 0.4, -1.4, -1.8), (nose + 0.5, 2.1, 1.4))
    W = X.flesh(S, X.bones(S), v, t)
    here = X.bones(S)
    v, t, _, w = slim(E.Surface(v, t, K.vertex_normals(v, t), W), (here["axes"], here["size"]), 9000 / len(t))
    m = K.make_mesh("Mannequin", v, t)
    body = K.add_object("Mannequin", m)
    w = np.stack([w[:, here["names"].index(b)] for b in B["names"]], 1)
    G.give_weights(body, B["names"], trimmed(w))
    body.modifiers.new("Os", "ARMATURE").object = o
    save(os.path.join(ANIMALS, "gabarit.blend"))


def trimmed(w):
    """Eight bones at most, and none that weighs nothing."""
    low = np.sort(w, axis=1)[:, -E.INFLUENCES :][:, :1]
    w = np.where((w >= low) & (w > 2e-3), w, 0)
    return w / w.sum(1, keepdims=True)


# ------------------------------------------------------------------ pieces
def paints():
    """Materials to see what one does; those of the game are in Unreal. They multiply the colours painted on the vertices."""
    out = []
    for name, rough in (("Peau", 0.75), ("Mèches", 0.7), ("Corne", 0.5), ("Œil", 0.15), ("Voile", 0.5), ("Truffe", 0.3)):
        m = bpy.data.materials.new(name)
        shader = next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
        paint = m.node_tree.nodes.new("ShaderNodeVertexColor")
        paint.layer_name = "Couleur"
        m.node_tree.links.new(paint.outputs[0], shader.inputs["Base Color"])
        shader.inputs["Roughness"].default_value = rough
        out.append(m)
    return out


def planted(family, label, S):
    """What stands on the flesh of a sketch: vertices, triangles, matter, bone, colour."""
    out = []
    if family == "head":
        parts, C = K.Parts(), LK.palette(S["genes"])
        LK.head_organs(parts, dict(S, look=dict(S["look"], ear=None)), C)  # its ears are pieces of their own
        for v, t, a, slot in zip(parts.v, parts.t, parts.a, parts.m):
            matter = {0: E.HORN, 1: E.VEIL, 2: E.WET, 3: E.VEIL}[int(slot[0])]
            out.append((v, t - t.min(), matter, "skull" if matter == E.VEIL else "muzzle", a["paint"]))
        v, t = K.ico(3)
        for c, r, look, up, side in LK.eyes(S):
            seen = np.linalg.norm(v[:, 1:], axis=1)
            color = np.where((seen < 0.42)[:, None], [0.004] * 3, np.where((seen < 0.74)[:, None], LK.col("#8a5a22"), LK.col("#241712")))
            color = np.where((v[:, :1] > 0), color, LK.col("#241712"))
            out.append((c + v * r @ np.array([look, np.cross(up, look), up]), t, E.EYE, f"eye_{side}", color))
    return out


def lay(skin, F, at, wide, taken):
    """Lays a place for a sense on the skin of a head, as near as can be: where its collar lies flat, out of the folds and away from the other places. Its middle, axes and size."""
    best = 9, at, F, wide
    for share, far, turn in itertools.product((1, 0.8, 0.6, 0.45, 0.33), (0, 0.4, 0.8, 1.2, 1.7), np.arange(8) * np.pi / 4):
        size, c = wide * share, at + (F[1] * np.cos(turn) + F[2] * np.sin(turn)) * far * wide
        hit = skin.tree.ray_cast((c + F[0] * 0.6).tolist(), (-F[0]).tolist())[0]
        if hit is None or any(np.linalg.norm(np.array(hit) - d) < 1.3 * (size + r) for d, r in taken):
            continue
        x = skin.near(np.array(hit)[None])[1][0]
        z = unit(F[2] - x * (F[2] @ x))
        turned = np.array([x, np.cross(z, x), z])
        bumps = np.ptp(skin.near(P.sense_ring(np.array(hit), turned, size)[0])[3]) / size
        best = min(best, (max(bumps, 0.3) + 0.15 * far + 0.5 * (1 - share), np.array(hit), turned, size), key=lambda one: one[0])
    return best[1:]


def piece(family, label, p, organs, mats, where, bones_in, shift, given):
    """One piece of the sketches as an object that anybody can edit. given: the vertices of all the collars of the guide."""
    S = P.dummy(label if family == "head" else "grazer", label if family == "end" else "paw")
    names, rest = list(p["bones"]), {k: list(x) for k, x in p["rest"].items()}
    full = np.zeros((len(p["v"]), len(names)))
    np.add.at(full, (np.arange(len(full))[:, None], p["which"]), p["w"])
    part = E.loose(len(p["v"]), p["t"])  # the sketches leave a bubble or two inside
    used, t = np.unique(p["t"][part[p["t"][:, 0]] == np.bincount(part).argmax()], return_inverse=True)
    skin, p = E.Surface(p["v"][used], t.reshape(-1, 3), p["n"][used], full[used]), dict(p, v=p["v"][used])
    edge = np.concatenate(around(skin.t))
    away = np.linalg.norm(p["v"][edge][:, None] - given[None], axis=2).min(1) > E.CLOSE
    v, t, _, w = slim(skin, (np.array(rest["axes"]), np.array(rest["size"])), 1 if family == "sense" else SHARE, edge, [edge[away]], 0.04)
    B = LK.where(S, v, K.vertex_normals(v, t))
    brown, pale = LK.col("#8d5a34"), LK.col("#e9cfa4")
    rows = [(v, t, E.SKIN, trimmed(w), np.tile(brown * 0.6, (len(v), 1)))]
    if "roots" in p and len(p["roots"]["a"]):
        r = p["roots"]
        S["limbs"] = [dict(S["limbs"][0], toes=S["limbs"][0]["feet"])] if family == "limb" else []
        way, long, wide, more = LK.coat_rules(S)[1](r["B"], r["a"])
        lv, lt, _, across, along, who = LK.locks(r["v"] - r["n"] * 0.012, way, r["n"], long, wide, seed=2, detail=0, **more)
        root = np.zeros((len(r["a"]), len(names)))
        np.add.at(root, (np.arange(len(root))[:, None], r["which"]), r["w"])
        tone = np.exp(np.random.default_rng(52).normal(0, 0.09, len(r["a"])))[who] * (1 - 0.28 * across * across)
        rows.append((lv, lt, E.LOCK, trimmed(root)[who], (brown * 0.45 + (pale - brown * 0.45) * K.smooth(0.05, 0.9, along)[:, None] * 0.6) * tone[:, None]))
    for q in organs:
        for b in q["bones"]:
            if b not in names:
                names.append(b)
                for k in rest:
                    rest[k].append(q["rest"][k][q["bones"].index(b)])
    if family == "head":  # its eyes, and the places for a sense on its own skin: those of the right mirror them
        all_, taken = X.bones(S), [(c, r) for c, r, *_ in LK.eyes(S)]
        for i, name in enumerate(all_["names"]):
            if name.startswith(("eye", "sense_1")):
                names.append(name)
                for k in rest:
                    rest[k].append(all_[k][i])
                if name.startswith("sense"):
                    rest["place"][-1], rest["axes"][-1], wide = lay(skin, all_["axes"][i], all_["place"][i], all_["size"][i][0], taken)
                    rest["size"][-1] = np.full(3, wide)
                    taken.append((rest["place"][-1], wide))
    size = len(names)
    for q in organs:
        w = np.zeros((len(q["v"]), size))
        np.add.at(w, (np.arange(len(w))[:, None], np.array([names.index(b) for b in q["bones"]])[q["which"]]), q["w"])
        horn = q["material"] == X.HORN
        rows.append((q["v"], q["t"], E.HORN if horn else E.VEIL, w, np.tile(LK.col("#3a2a20" if horn else "#b5764f"), (len(w), 1))))
    if family == "sense":  # its hollow shows another skin, laid on its own
        front, back = np.unique(p["hollow"], return_inverse=True)
        edge_ = np.isin(front, np.concatenate(around(p["hollow"])))
        rows.append((p["v"][front] + p["n"][front] * np.where(edge_, 2e-4, 2e-3)[:, None], back.reshape(-1, 3), E.VEIL, full[front], np.tile(LK.col("#dba68c"), (len(front), 1))))
    for v, t, matter, bone, color in planted(family, label, S):
        w = np.zeros((len(v), size))
        w[:, names.index(bone)] = 1
        rows.append((v, t, matter, w, np.broadcast_to(np.asarray(color, float), (len(v), 3))))
    count = np.cumsum([0] + [len(r[0]) for r in rows])
    name = f"{family.capitalize()}_{label.capitalize()}"
    m = K.make_mesh(name, np.concatenate([r[0] for r in rows]), np.concatenate([r[1] + c for r, c in zip(rows, count)]), attrs=dict(Couleur=np.concatenate([r[4] for r in rows])))
    for x in mats:
        m.materials.append(x)
    m.polygons.foreach_set("material_index", np.concatenate([np.full(len(r[1]), r[2]) for r in rows]).astype(np.int32))
    m.color_attributes.active_color = m.color_attributes["Couleur"]
    o = bpy.data.objects.new(name, m)
    where.objects.link(o)
    G.give_weights(o, names, np.concatenate([np.pad(r[3], ((0, 0), (0, size - r[3].shape[1]))) for r in rows]))
    b = rig(name + " (os)", names, np.array(rest["place"]), np.array(rest["axes"]), np.array(rest["size"]), bones_in)
    o.modifiers.new("Os", "ARMATURE").object = b
    o.parent = b
    b.location = shift
    print(f"  {name}: {len(rows[0][1])} triangles of skin, {len(rows[1][1]) // 10 if len(rows) > 1 and rows[1][2] == E.LOCK else 0} locks, {len(names)} bones")
    return np.ptp(G.coordinates(m)[:, 1])


def pieces(file, family):
    start(PIECE_NOTE)
    mats, where, bones = paints(), collection(E.PIECES), collection("Os")
    made, refused = P.library({family: P.FAMILIES[family]})
    assert not refused, refused
    given = np.concatenate([c.v for c in G.Guide(os.path.join(ANIMALS, "gabarit.blend")).of(family.capitalize())])
    at = 0.0
    for label in P.FAMILIES[family]:
        organs = made.get(("end organs", label), []) if family == "end" else []
        wide = piece(family, label, made[family, label], organs, mats, where, bones, (0, at, 0), given)
        at += wide + 0.35
    for layer in bpy.context.view_layer.layer_collection.children:
        if layer.name == "Os":
            layer.hide_viewport = True  # the eye in the outliner shows the bones
    save(os.path.join(ANIMALS, file + ".blend"))


# ------------------------------------------------------------------ a tree
def leaf_places():
    """Sets a copy of the leaf on every point, turned and sized as the point says."""
    t = bpy.data.node_groups.new("Feuilles", "GeometryNodeTree")
    t.interface.new_socket("Geometry", in_out="INPUT", socket_type="NodeSocketGeometry")
    t.interface.new_socket("Feuille", in_out="INPUT", socket_type="NodeSocketObject")
    t.interface.new_socket("Geometry", in_out="OUTPUT", socket_type="NodeSocketGeometry")
    a, z = t.nodes.new("NodeGroupInput"), t.nodes.new("NodeGroupOutput")
    leaf, put = t.nodes.new("GeometryNodeObjectInfo"), t.nodes.new("GeometryNodeInstanceOnPoints")
    leaf.inputs["As Instance"].default_value = True

    def named(kind, name):
        n = t.nodes.new("GeometryNodeInputNamedAttribute")
        n.data_type = kind
        n.inputs["Name"].default_value = name
        return next(o for o in n.outputs if o.enabled and o.name == "Attribute")

    for x, y in (
        (a.outputs["Geometry"], put.inputs["Points"]),
        (a.outputs["Feuille"], leaf.inputs["Object"]),
        (leaf.outputs["Geometry"], put.inputs["Instance"]),
        (named("QUATERNION", "tourne"), put.inputs["Rotation"]),
        (named("FLOAT", "taille"), put.inputs["Scale"]),
        (put.outputs["Instances"], z.inputs["Geometry"]),
    ):
        t.links.new(x, y)
    return t


def oak():
    """chene.blend, from the oak of the sketches: its wood, its leaf, and where each leaf stands."""
    start(TREE_NOTE)
    caught, real = [], K.leaves
    F.K.leaves = lambda *a, **o: caught.append((a, o)) or real(*a, **o)
    mesh = F.broad_tree(1, materials=[bpy.data.materials.new("x"), bpy.data.materials.new("y")])
    F.K.leaves = real
    leaves = [np.concatenate([np.asarray(c[0][k], float) for c in caught]) for k in range(4)]
    options = caught[0][1]
    aspect = float(caught[0][0][4][0] / caught[0][0][3][0])
    # Its wood.
    t = np.array([p.vertices[:] for p in mesh.polygons if p.material_index == 1])
    used, back = np.unique(t, return_inverse=True)
    bark = bpy.data.materials.new("Écorce")
    next(n for n in bark.node_tree.nodes if n.type == "BSDF_PRINCIPLED").inputs["Base Color"].default_value = (*LK.col("#6b4c33"), 1)
    where = collection("Arbres")
    tree = bpy.data.objects.new("Oak", K.make_mesh("Oak", G.coordinates(mesh)[used], back.reshape(-1, 3), material=bark))
    where.objects.link(tree)
    # Its leaf, a metre long, beside it.
    green = bpy.data.materials.new("Feuille")
    next(n for n in green.node_tree.nodes if n.type == "BSDF_PRINCIPLED").inputs["Base Color"].default_value = (*LK.col("#5f9f3a"), 1)
    v, t, _, _, _ = K.leaves(np.zeros((1, 3)), np.array([[1.0, 0, 0]]), np.array([[0, 0, 1.0]]), 1.0, aspect, **options)
    leaf = bpy.data.objects.new("Feuille de chêne", K.make_mesh("Feuille de chêne", v, t, material=green))
    collection("Feuilles").objects.link(leaf)
    leaf.location = (2.6, 0, 1.2)
    # Where the leaves stand.
    base, axis, normal, size = leaves[0], unit(leaves[1]), leaves[2], leaves[3]
    normal = unit(normal - axis * (normal * axis).sum(1, keepdims=True))
    from mathutils import Matrix

    turn = np.array([Matrix(np.stack([a, np.cross(n, a), n], 1).tolist()).to_quaternion()[:] for a, n in zip(axis, normal)])
    m = bpy.data.meshes.new("Oak (feuilles)")
    m.from_pydata(base.tolist(), [], [])
    m.attributes.new("tourne", "QUATERNION", "POINT").data.foreach_set("value", turn.astype(np.float32).ravel())
    m.attributes.new("taille", "FLOAT", "POINT").data.foreach_set("value", size.astype(np.float32))
    places = bpy.data.objects.new("Oak (feuilles)", m)
    where.objects.link(places)
    places.parent = tree
    mod = places.modifiers.new("Feuilles", "NODES")
    mod.node_group = leaf_places()
    key = next(i.identifier for i in mod.node_group.interface.items_tree if i.name == "Feuille")
    try:
        getattr(mod.properties.inputs, key).value = leaf  # Blender 5.3
    except AttributeError:
        mod[key] = leaf
    print(f"  Oak: {len(base)} leaves, {len(tree.data.polygons)} triangles of wood")
    save(os.path.join(TREES, "chene.blend"))


def main(names):
    for name in names or ["gabarit", *FILES, "chene"]:
        path = os.path.join(TREES if name == "chene" else ANIMALS, name + ".blend")
        if os.path.exists(path):
            print("FIRST", path, "existe déjà : il n'est pas réécrit")
        elif name == "gabarit":
            guide()
        elif name == "chene":
            oak()
        else:
            pieces(name, FILES[name])


if __name__ == "__main__":
    main(sys.argv[sys.argv.index("--") + 1 :] if "--" in sys.argv else [])
