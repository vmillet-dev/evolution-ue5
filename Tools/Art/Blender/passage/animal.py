"""Evolution, from Blender to Unreal: an animal at rest, made of the pieces of ../animaux side by side, to set beside the same one in Unreal.

    blender --background --factory-startup --python animal.py -- OUT=folder [WHO=quadruped] [IMAGE=1] [WIDTH=900 HEIGHT=640 SAMPLES=48]
                                                                                 [FILES_FROM=folder]   other files than those of the project

It leaves in OUT what the tests of Evolution.Modeles read: animal.json (the models worn, their bones, the camera and the sun) and, for each of them, where every
vertex must stand (<number>.bin: positions, then those of the locks once unfolded, in the units and axes of Unreal). IMAGE=1 also draws it, in blender.png.

The bones are those of evo_skin.py and evo_pieces.py (../univers), the reference the game will follow: the lengths of its genes, a place on the trunk for each limb.
"""

import json
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, "..", "univers")]
import bpy
import numpy as np

import evo_animals as A
import evo_guide as G
import evo_kit as K
import evo_look as LK
import evo_piece as E
import evo_pieces as P
import evo_skin as X
from evo_kit import unit

ANIMALS = os.path.normpath(os.path.join(HERE, "..", "animaux"))
FILES = dict(Trunk="troncs", Tail="queues", Head="tetes", Limb="membres", End="pieds", Cap="bouchons")
FULL = dict(skin=1, locks=1, wide=1, long=1, outline=False, simple=False)
F = np.array([1.0, -1, 1])  # Unreal counts Y to the right
leg = lambda at, **more: dict(at=at, **more)
WHO = dict(
    quadruped=dict(
        genes=A.genome(body=0.32, neck=0.42, tail=0.55, leglen=0.55, size=0.5, fur=0.45),
        wears=dict(head="grazer", ends="paw", pairs=[leg(0.34, end="paw", claw=0.5), leg(-0.34, end="paw", claw=0.5)]),
    ),
    mosaic=dict(
        genes=A.genome(body=0.6, neck=0.2, tail=0.5, leglen=0.45, size=0.5, fur=0.45),
        wears=dict(
            head="climber",
            trunk="ridge",
            tail="stout",
            pairs=[
                dict(at=0.43, free=((0.34, 0.12, -0.2), (0.44, 0.02, 0.2)), end="five", limb="slender", curl=0.25, thumb=1),
                leg(0.28, end="three", claw=1),
                leg(0.05, end="hoof"),
                leg(-0.28, end="two", growth=0.35, claw=0.6),
                leg(-0.41, limb="stout", end="four", claw=0.8),
            ],
        ),
    ),
)


def worn(who):
    """The body, and what it wears: for each piece, its name, its version, its side, and what its bones do to it (places of the still body to places of this one)."""
    a = WHO[who]
    wears = dict(a["wears"])
    plan, head, trunk, tail = wears["pairs"], wears["head"], wears.get("trunk", "plain"), wears.get("tail", "plain")
    hold = {i: {k: p[k] for k in ("claw", "thumb", "web", "curl", "axes") if k in p} for i, p in enumerate(plan)}
    S = X.body(
        dict(a["genes"], legs=sum(not p.get("free") for p in plan)), {}, a.get("pose"), lambda S: P.pairs_of(S, plan), head=head,
        ends={i: P.ENDS[p.get("end", "paw")] | hold[i] for i, p in enumerate(plan)},
    )  # fmt: skip
    places = P.sit(S)
    B, spine = X.bones(S), X.spine(P.dummy())
    at = {n: i for i, n in enumerate(B["names"])}
    out = []

    def put(name, k=0, side=1, n=0):
        def move(bone, place, axes, size):
            """The bone of a piece on this body: its place, its axes, its scale. place, axes, size: those it has in the piece, already on its side."""
            new, shift = P.renamed(bone, k, n), np.array([P.PITCH * k * P.GAP, 0, 0])
            if bone.startswith("spine"):
                j = int(new[6:])
                old, size = spine["place"][j], spine["size"][j]
            else:
                old = place + shift
            i = at[new]
            ratio, to = B["size"][i] / size, B["axes"][i]
            return B["place"][i] + (axes @ (place + shift - old) * ratio) @ to, to, ratio

        out.append((name, side, move))

    squeeze = np.mean([B["size"][at[f"spine_{X.TAIL + i}"]][0] / (B["size"][at[f"spine_{X.TAIL + i}"]][1:].mean() / P.R * P.GAP) for i in range(2, X.TRUNK - 2)])
    version = "" if squeeze > 0.7 else "_Half" if squeeze > 0.35 else "_Quarter"
    put(f"Trunk_{trunk.capitalize()}{version}"), put(f"Tail_{tail.capitalize()}"), put(f"Head_{head.capitalize()}")
    for n, L in enumerate(S["limbs"]):
        spot, p, letter = (places[L["pair"]], L["side"], n), plan[L["pair"]], "_L" if L["side"] > 0 else "_R"
        put(f"Limb_{p.get('limb', 'plain').capitalize()}{letter}", *spot), put(f"End_{p.get('end', 'paw').capitalize()}{letter}", *spot)
    for k in range(P.PLACES):
        for side in (1, -1):
            if k not in places.values():
                put(f"Cap_Plain{version}{'_L' if side > 0 else '_R'}", k, side)
    return S, out


def load(names, folder=ANIMALS):
    """Those pieces as the command makes them, nearest level only: name -> (level, bones)."""
    bpy.ops.wm.read_factory_settings(use_empty=True)
    guide, out = G.Guide(os.path.join(folder, "gabarit.blend")), {}
    wanted = {"_".join(n.split("_")[:2]) for n in names}
    for family, file in FILES.items():
        mine = sorted(n for n in wanted if n.startswith(family + "_"))
        if mine:
            with bpy.data.libraries.load(os.path.join(folder, file + ".blend"), link=False) as (_, to):
                to.objects = mine
            for o in to.objects:
                bpy.context.scene.collection.objects.link(o)
                if o.parent:
                    bpy.context.scene.collection.objects.link(o.parent)
            bpy.context.view_layer.update()
            for o in to.objects:
                piece = E.Piece(o, guide)
                assert not piece.wrong, piece.wrong
                sizes = [piece.rig["size"][piece.rig["names"].index(b)] for b in piece.bones[0]]
                out.update({name: (levels[0], (*bones, sizes)) for name, levels, bones in piece.models([FULL])})
    return out


def stand(level, bones, move, size):
    """The vertices of a model on these bones: where they are, where those of the locks go once unfolded, and the normals. size: that of the locks."""
    place, axes, ratio = (np.array(x) for x in zip(*(move(*b) for b in zip(*bones))))
    own = level["uv"][:, 2, 1:] == 1
    # Two directions that lie in the skin: the bones move them as they move the skin itself, and its normal is square to both.
    flat = np.where(own, level["n"], np.cross(level["n"], level["tan"]))
    v, t, b = (np.zeros_like(level["v"]) for _ in range(3))
    for j in range(level["which"].shape[1]):
        k, w = level["which"][:, j], level["w"][:, j, None]
        moved = lambda x: np.einsum("ni,nij->nj", np.einsum("nij,nj->ni", bones[2][k], x) * ratio[k], axes[k])
        v += w * (moved(level["v"] - bones[1][k]) + place[k])
        t += w * moved(level["tan"])
        b += w * moved(flat)
    t, n = unit(t), unit(np.cross(t, b))
    frame = np.stack([t, np.cross(n, t), n], 1)
    off = np.concatenate([level["uv"][:, 1], level["uv"][:, 2, :1]], 1) / 100 * size * own
    look = level["uv"][:, 3] * own
    d = (look**2).sum(1, keepdims=True)
    look = np.concatenate([2 * look, 1 - d], 1) / (1 + d)
    back = lambda x: np.einsum("ni,nij->nj", x, frame)
    return v, v + back(off), unit(back(look)), dict(zip(bones[0], zip(place, axes, ratio)))


# ------------------------------------------------------------------ the picture
def material():
    """What M_CreatureHide shows, for the same data: the two pictures must only differ by the way they are lit."""
    b = K.Shader("Hide")
    data, seen = b.attr("data"), b.attr("seen")
    matter, along, tone = b.xyz(data)
    across = b.value("across")
    is_ = lambda k: b.math("COMPARE", matter, k / 5, 0.05)
    coat, pale = "#8d5a34", "#e9cfa4"
    lock = b.blend(b.smooth(0.02, 0.85, along), b.tint(coat_rgb(b, coat), 0.42), pale)
    lock = b.tint(lock, (0.82 + tone * 0.3) * (1.0 - across * across * 0.28))
    skin = b.blend(tone, b.tint(coat_rgb(b, coat), 0.8), b.tint(coat_rgb(b, coat), 0.35))
    x, y, _ = b.xyz(seen)
    r = b.math("SQRT", x * x + y * y)
    eye = b.blend(b.smooth(0.4, 0.44, r), "#030303", b.blend(b.smooth(0.72, 0.78, r), "#8a5a22", "#1a100c"))
    c = skin
    for k, x in ((E.LOCK, lock), (E.HORN, "#33251d"), (E.EYE, eye), (E.VEIL, "#a86b48"), (E.WET, "#1a1210")):
        c = b.blend(is_(k), c, x)
    shiny = b.math("MAXIMUM", is_(E.EYE), is_(E.WET))
    return b.finish(b.surface(c, rough=b.lerp(shiny, 0.75, 0.2), spec=0.3), haze=False)


def coat_rgb(b, c):
    n = b.node("ShaderNodeRGB")
    n.outputs[0].default_value = (*LK.col(c), 1)
    return b.out(n)


def view(points, wide, high):
    """Camera and sun, the same for both pictures."""
    low, up = points.min(0), points.max(0)
    aim = (low + up) / 2
    way = unit(np.array([0.62, 1.0, 0.24]))
    lens = 62.0
    far = 1.12 * np.linalg.norm((up - low)[[0, 2]] * [1, 1]) * lens / 36
    return dict(eye=(aim + way * far).tolist(), aim=aim.tolist(), lens=lens, width=wide, height=high, sun=unit(np.array([0.35, 0.75, 0.95])).tolist())


def draw(path, parts, V, samples):
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o)
    paint = material()
    for i, (level, true, look) in enumerate(parts):
        c = level["color"]
        m = K.make_mesh(f"part{i}", true, level["t"], normals=look, material=paint,
                        attrs=dict(data=c[:, :3], across=c[:, 3], seen=np.concatenate([level["uv"][:, 3], 0 * c[:, :1]], 1)))  # fmt: skip
        K.add_object(f"part{i}", m)
    floor = K.make_mesh("floor", [[-60, -60, 0], [60, -60, 0], [60, 60, 0], [-60, 60, 0]], quads=[[0, 1, 2, 3]])
    b = K.Shader("Floor")
    floor.materials.append(b.finish(b.surface((0.42, 0.45, 0.42), rough=1.0, spec=0.0), haze=False))
    K.add_object("floor", floor)
    K.camera(V["eye"], V["aim"], V["lens"])
    K.sun(V["sun"], (1.0, 1.0, 1.0), 3.2, 1.0)
    w = bpy.data.worlds.new("Sky")
    w.node_tree.nodes["Background"].inputs[0].default_value = (0.62, 0.74, 0.86, 1)
    bpy.context.scene.world = w
    K.setup(V["width"], V["height"], samples, view="Standard")
    K.render(path)


def main(OUT, WHO="quadruped", IMAGE=0, WIDTH=900, HEIGHT=640, SAMPLES=48, FILES_FROM=ANIMALS):
    os.makedirs(OUT, exist_ok=True)
    S, wears = worn(WHO)
    models = load({name for name, *_ in wears}, FILES_FROM)
    parts, said = [], []
    for i, (name, side, move) in enumerate(wears):
        level, bones = models[name]
        size = S["s"] / P.HEAD if name.startswith("Head") else S["radius"] / P.R
        v, true, look, pose = stand(level, bones, move, size)
        parts.append((level, true, look))
        np.concatenate([v * 100 * F, true * 100 * F]).astype(np.float32).tofile(os.path.join(OUT, f"{i}.bin"))
        said.append(dict(mesh="SK_" + name, locks=float(size), vertices=len(v), bones=[
            dict(name=b, at=(at * 100 * F).tolist(), x=(ax[0] * F).tolist(), y=(-ax[1] * F).tolist(), z=(ax[2] * F).tolist(), scale=r.tolist()) for b, (at, ax, r) in pose.items()
        ]))  # fmt: skip
    V = view(np.concatenate([p[1] for p in parts]), WIDTH, HEIGHT)
    with open(os.path.join(OUT, "animal.json"), "w", encoding="utf-8") as f:
        json.dump(dict(who=WHO, parts=said, view=dict(V, eye=(np.array(V["eye"]) * 100 * F).tolist(), aim=(np.array(V["aim"]) * 100 * F).tolist(), sun=(np.array(V["sun"]) * F).tolist())), f, indent=1)
    if IMAGE:
        draw(os.path.join(OUT, "blender.png"), parts, V, SAMPLES)
    print(f"ANIMAL {WHO}: {len(parts)} models, {sum(p[0]['locks'] for p in parts)} locks, {sum(len(p[0]['t']) for p in parts)} triangles")


if __name__ == "__main__":
    args = dict(a.split("=", 1) for a in sys.argv[sys.argv.index("--") + 1 :])
    main(**{k: int(v) if v.isdigit() else v for k, v in args.items()})
