"""Catalogue of the models, one transparent picture each, and the comparison of a tree with leaves and its painted version.

Runs inside Blender: mcp_run.py scene_elements.py OUT=folder [ONLY=["oak"]] [SIZE=360], or BOARD=distance OUT=image.png,
or BOARD=all SAVE=file.blend: every model and every animal side by side, to open in Blender.
"""

import importlib
import os
import sys
import time

sys.path.insert(0, globals().get("HERE") or os.path.dirname(os.path.abspath(__file__)))
import numpy as np

import evo_kit as K
import evo_animals as A
import evo_flora as F

for module in (K, A, F):
    importlib.reload(module)
from evo_kit import unit

import bpy

G = globals()
OUT, ONLY, SIZE, SAMPLES = G.get("OUT"), G.get("ONLY"), G.get("SIZE", 360), G.get("SAMPLES", 14)


def materials():
    leaf = lambda name, *c, **o: F.leaf_material("L_" + name, *c, **o)
    return dict(
        bark=F.bark_material("Bark", "#4a3222", "#8d6a48"),
        pine=F.bark_material("BarkPine", "#4b2f24", "#8a5b41", moss_amount=0.3),
        pale=F.bark_material("BarkPale", "#cfcabb", "#f4f0e4", moss_amount=0.25, marks="#2c2a28", streak=4),
        palm=F.bark_material("BarkPalm", "#6b4a33", "#b08a62", moss_amount=0.0, streak=5),
        log=F.bark_material("BarkLog", "#4a3627", "#8f7050", moss_amount=0.9, foot=0.0, along=0),
        broad=leaf("broad", "#1c5a3c", "#4f9f35", "#b7db4c"),
        conifer=leaf("conifer", "#123f3b", "#2f7a53", "#86bf62"),
        birch=leaf("birch", "#3d7a35", "#8cbf3d", "#dbe667"),
        pink=leaf("pink", "#a8456f", "#f08db2", "#ffd9e4"),
        willow=leaf("willow", "#2d6b45", "#79b04a", "#cfe17a"),
        frond=leaf("frond", "#1f6b3f", "#58a83f", "#c5dc55"),
        flat=leaf("flat", "#2f6b34", "#7fb23c", "#dbe35a"),
        bush=leaf("bush", "#246a3c", "#63ad3c", "#c8e05c"),
        fern=leaf("fern", "#235f35", "#5aa23a", "#b4d858"),
        dwarf=leaf("dwarf", "#7a3a24", "#d9722f", "#ffc45a"),
        heath=leaf("heath", "#6b2f4f", "#c25a86", "#f3b0c8"),
        painted=leaf("painted", "#1c5a3c", "#4f9f35", "#b7db4c", painted=True),
        paint=F.plain_material("Paint", light_through=0.25),
        solid=F.plain_material("Solid", rough=0.5),
        rock=F.rock_material(),
        red=F.rock_material("RedRock", "#a24a2c", "#e08a52", "#f2b877", moss_amount=0.0, strata=1.3),
    )


def catalogue(m):
    """name -> function that makes the mesh."""
    paint, solid = [m["paint"]], [m["solid"]]
    return dict(
        oak=lambda: F.broad_tree(1, materials=[m["broad"], m["bark"]]),
        cherry=lambda: F.broad_tree(4, 2.9, 1.15, 6, 0.19, 0.12, materials=[m["pink"], m["bark"]]),
        fir=lambda: F.conifer(2, materials=[m["conifer"], m["pine"]]),
        birch=lambda: F.birch(3, materials=[m["birch"], m["pale"]]),
        willow=lambda: F.willow(5, materials=[m["willow"], m["bark"]]),
        palm=lambda: F.palm(6, materials=[m["frond"], m["palm"]]),
        parasol=lambda: F.broad_tree(12, 3.3, 1.75, 8, 0.2, 0.15, materials=[m["flat"], m["bark"]], flat=0.85, squash=0.42, crown_at=0.86),
        bush=lambda: F.bush(3, 0.72, [m["bush"], None, m["paint"]], leaf=0.14, flowers=34),
        dwarf=lambda: F.bush(6, 0.42, [m["dwarf"]], leaf=0.09),
        heath=lambda: F.bush(8, 0.36, [m["heath"]], leaf=0.07),
        fern=lambda: F.fern(1, materials=[m["fern"]]),
        mushroom=lambda: F.mushroom(1, "#d8432f", solid),
        log=lambda: F.dead_log(1, 1.5, 0.15, [m["log"], m["solid"]]),
        reeds=lambda: F.reeds(1, paint),
        lily=lambda: F.lily(1, paint),
        daisy=lambda: F.flower("daisy", 1, "#ffffff", paint),
        poppy=lambda: F.flower("poppy", 2, "#f0452f", paint),
        lupin=lambda: F.flower("spike", 3, "#7a5be0", paint),
        bell=lambda: F.flower("bell", 4, "#4f8df0", paint),
        tulip=lambda: F.flower("tulip", 5, "#f7b733", paint),
        cotton=lambda: F.flower("cotton", 1, "#ffffff", paint),
        rock=lambda: F.rock(1, 0.42, [m["rock"]], stretch=(1.25, 1.0, 0.85), group=3),
        mesa=lambda: F.mesa(3, 2.9, 0.62, [m["red"]], 0.62),
        cactus=lambda: F.cactus(1, solid),
        pear=lambda: F.pear_cactus(3, solid),
        staghorn=lambda: F.coral_branch(1, materials=solid),
        brain=lambda: F.coral_brain(2, materials=solid),
        plate=lambda: F.coral_plate(3, materials=solid),
        sponge=lambda: F.sponge(5, "#8a62e0", solid),
        kelp=lambda: F.kelp(1, 1.6, paint),
    )


def ground():
    b = K.Shader("Catcher")
    v = np.array([[-90, -90, 0], [90, -90, 0], [90, 90, 0], [-90, 90, 0]], float)
    o = K.add_object("catcher", K.make_mesh("catcher", v, quads=[[0, 1, 2, 3]], material=b.finish(b.surface("#c9d6c4", rough=1.0), haze=False)))
    o.is_shadow_catcher = True


def studio(high=False):
    d = unit(np.array([-0.32, -0.38, 0.95]) if high else np.array([-0.55, -0.6, 0.78]))
    K.sun(d, "#fff1d8", 4.2, 4.0)
    K.sky("#9ad2dd", "#eef6f0", "#a7b58e", 1.0, d)
    K.set_haze("#ffffff", 100, 0.0, 0.0)


def pictures():
    m = materials()
    ground()
    studio(high=True)
    counts = {}
    for name, make in catalogue(m).items():
        if ONLY and name not in ONLY:
            continue
        mesh = make()
        counts[name] = K.triangle_count(mesh)
        o = K.add_object(name, mesh)
        o.rotation_euler[2] = {"log": 0.75}.get(name, 0.0)
        c = np.array([v.co[:] for v in mesh.vertices])
        low, high = c.min(0), c.max(0)
        low[2] = max(low[2], 0)
        mid, reach = (low + high) / 2, np.linalg.norm(high - low) * 0.5
        look = unit(np.array([0.0, -1.0, 0.42]))
        cam = K.camera(mid + look * reach * 5.9, mid, lens=110)
        K.setup(SIZE, SIZE, SAMPLES, view="Khronos PBR Neutral", exposure=0.05, transparent=True)
        K.render(os.path.join(OUT, name + ".png"))
        bpy.data.objects.remove(o)
        bpy.data.objects.remove(cam)
    return counts


def distance():
    """The same trees with leaves (left of each pair) and painted (right), near, half way and far."""
    m = materials()
    ground()
    studio()
    x = 0.0
    for k, s in enumerate((1.0, 0.36, 0.13)):
        for i, make in enumerate(
            (lambda: F.broad_tree(1, materials=[m["broad"], m["bark"]]), lambda: F.broad_tree(1, materials=[m["painted"], m["bark"]], density=0.0))
        ):
            o = K.add_object("t%d%d" % (k, i), make())
            o.scale = (s,) * 3
            x += 1.75 * s
            o.location = (x, 0, 0)
            x += 1.75 * s
        x += 0.55
    K.camera((x / 2, -26.0, 7.2), (x / 2, 0, 1.55), lens=80)
    K.setup(G.get("WIDTH", 1400), G.get("HEIGHT", 520), SAMPLES, view="Khronos PBR Neutral", exposure=0.05, transparent=True)
    K.render(OUT)
    return dict(width=x)


def everything():
    """All the models, then all the animals, in rows."""
    m = materials()
    studio()
    for i, (name, make) in enumerate(catalogue(m).items()):
        K.add_object(name, make()).location = (i % 6 * 5.2, i // 6 * -5.0, 0)
    for i, (name, genes) in enumerate(A.SPECIES.items()):
        root, _ = A.build(name, genes, step=G.get("STEP", 0.045))
        root.location = (i % 5 * 6.5, -31.0 - i // 5 * 5.0, 0)
    K.camera((13, -82, 32), (13, -19, 0), lens=48)
    K.setup(1600, 900, SAMPLES, view="Khronos PBR Neutral", exposure=0.05)
    K.save(G["SAVE"])
    return dict(models=len(catalogue(m)), animals=len(A.SPECIES))


started = time.time()
K.wipe()
result = dict(dict(distance=distance, all=everything).get(G.get("BOARD"), pictures)(), seconds=round(time.time() - started, 1))
