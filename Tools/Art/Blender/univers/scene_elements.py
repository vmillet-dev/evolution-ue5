"""Catalogue of nature: every model, one transparent picture each; every food, full then eaten; a tree with leaves beside its painted version.

Runs inside Blender: mcp_run.py scene_elements.py OUT=folder [ONLY=["oak"]] [SIZE=360] (OUT=image.png for a single one), BOARD=food (LEFT=1 full, 0 eaten),
BOARD=distance OUT=image.png, or BOARD=all SAVE=file.blend: every model, every food and every animal side by side, to open in Blender.
"""

import importlib
import os
import sys
import time

sys.path.insert(0, globals().get("HERE") or os.path.dirname(os.path.abspath(__file__)))
import numpy as np

import evo_kit as K
import evo_animals as A
import evo_look as L
import evo_flora as F
import evo_food as M

for module in (K, A, F, M, L):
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
        lichen=F.rock_material("LichenRock", "#5e6468", "#a7aba2", "#c2a582", moss="#b9a23c", moss_light="#e6cf6a", moss_amount=0.7),
        crust=F.rock_material("CrustRock", "#6a7072", "#b3b5aa", "#c9ae8c", moss="#8d9f6a", moss_light="#e3e8bd", moss_amount=1.0),
        bare=F.rock_material("BareRock", "#6a7072", "#b3b5aa", "#c9ae8c", moss="#8d9f6a", moss_light="#e3e8bd", moss_amount=0.12),
        pebble=F.rock_material("Pebble", "#8a8378", "#d9d2c2", "#c9a98a", moss_amount=0.0, strata=0.2),
        silver=F.bark_material("BarkDead", "#6d665c", "#cfc7b6", moss_amount=0.25),
        cane=F.bark_material("BarkCane", "#5a3b2e", "#9a6b4a", moss_amount=0.0),
        shoot=leaf("shoot", "#3f8a35", "#86c43f", "#e2f07a"),
        thorny=leaf("thorny", "#0f3f2c", "#22683a", "#6fa548"),
        dry=leaf("dry", "#7a5a2e", "#c9a24a", "#f0dc8a"),
        ice=M.ice_material(),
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
        slim=lambda: F.conifer(5, 3.9, 0.56, 14, [m["conifer"], m["pine"]], needle=0.2),
        dead=lambda: M.dead_tree(2, materials=[m["paint"], None, m["silver"]]),
        stump=lambda: M.stump(1, materials=[m["solid"], None, m["log"]]),
        dry=lambda: F.bush(4, 0.42, [m["dry"]], leaf=0.09, clumps=4, density=0.6),
        thicket=lambda: M.thicket(1, [m["paint"], m["thorny"], m["cane"]]),
        agave=lambda: M.agave(1, solid),
        turf=lambda: M.turf(1, materials=paint),
        straw=lambda: M.turf(2, materials=paint, colors=("#a08a48", "#c9ae62", "#f0dc9a"), blades=330, height=0.3, seeds=9),
        clover=lambda: M.clover(1, paint),
        tiny=lambda: M.tiny_flowers(1, "#7fb2ff", materials=paint),
        litter=lambda: M.litter(1, paint),
        sapling=lambda: M.sapling("broad", 1, [m["paint"], m["shoot"], m["cane"]]),
        herb=lambda: M.herb(1, paint),
        pebbles=lambda: M.pebbles(1, [m["pebble"]]),
        lichened=lambda: F.rock(2, 0.42, [m["lichen"]], stretch=(1.2, 1.0, 1.0), group=3),
        ice=lambda: M.shard(1, 2.5, 0.62, m["ice"]),
        anemone=lambda: F.anemone(1, materials=solid),
        fan=lambda: M.sea_fan(1, materials=solid),
    )


def meals(m):
    """name -> function(left) that makes what is seen of a food: a list of (mesh, place)."""
    paint, solid = [m["paint"]], [m["solid"]]
    tree, shrub = [m["paint"], m["broad"], m["bark"]], [m["paint"], m["shoot"], m["cane"]]
    here, high = np.zeros(3), np.array([0, 0, 0.62])

    def bough(left):
        parts = K.Parts()
        F.trunk(parts, [[-0.62, 0.1, 0.02], [-0.2, 0, 0.1], [0.3, 0.0, 0.08], [0.72, -0.05, -0.02]], [0.045, 0.036, 0.026, 0.012], sides=8, lobes=0)
        F.clump_leaves(parts, [[-0.42, 0.1, 0.2], [0.02, 0.14, 0.26], [0.46, 0.08, 0.17]], [0.24, 0.27, 0.22], 0.15, 0.95, 3, core=False, low=-0.5)
        out = [(parts.mesh("bough", [m["broad"], m["bark"]]), high)]
        return out + [
            (M.fruit(k, i + 1, left, tree), high + at)
            for i, (k, at) in enumerate((("round", (-0.36, -0.06, 0.05)), ("berries", (0.06, -0.1, 0.06)), ("pod", (0.44, -0.08, 0.03))))
        ]

    grass = lambda left, **o: M.turf(1, left, paint, **o)
    return dict(
        grass=lambda left: [(grass(left), here)],
        leaves=lambda left: [(M.browse(1, left, shrub), here)],
        fruit=bough,
        seeds=lambda left: [
            (M.grain(k, i + 1, left, paint), np.array([x, y, 0]))
            for i, (k, x, y) in enumerate((("ear", -0.32, 0), ("plume", 0.02, 0.16), ("panicle", 0.33, -0.03)))
        ],
        tubers=lambda left: [(M.tuber(1, left, [m["paint"], m["bush"]]), here)],
        mushrooms=lambda left: [(M.caps(1, left, solid), here)],
        lichen=lambda left: [(M.lichen(1, left, [m["paint"], m["crust"], m["bare"]]), here)],
        cacti=lambda left: [(M.barrel(1, left, solid), here)],
        algae=lambda left: [(M.algae(1, left, paint), here)],
        kelp=lambda left: [(F.kelp(1, 1.6 * (0.42 + 0.58 * left), paint, left=left), here)],
        insects=lambda left: [(grass(1.0, height=0.2), here)] + ([(M.insects(1, left, solid), here)] if left else []),
        carcass=lambda left: [(M.bones(1, left, solid), here)],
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
        K.render(OUT if OUT.endswith(".png") else os.path.join(OUT, name + ".png"))
        bpy.data.objects.remove(o)
        bpy.data.objects.remove(cam)
    return counts


def food():
    """Each food full, then eaten, seen from the same place."""
    m = materials()
    ground()
    studio(high=True)
    for name, make in meals(m).items():
        if ONLY and name not in ONLY:
            continue
        for left, state in ((1.0, "full"), (0.0, "eaten")):
            things = [K.add_object(name, mesh) for mesh, _ in make(left)]
            for o, (_, at) in zip(things, make(left)):
                o.location = at
            if left == 1.0:  # framed once, on the full one
                bpy.context.view_layer.update()
                c = np.concatenate([np.array([o.matrix_world @ v.co for v in o.data.vertices]) for o in things])
                look, mid = unit(np.array([0.0, -1.0, {"algae": 0.9, "fruit": 0.05}.get(name, 0.5)])), (c.min(0) + c.max(0)) / 2
                rise = unit(np.cross(look, [-1.0, 0, 0]))
                across, along = np.ptp(c[:, 0]), np.ptp(c @ rise)
                mid = mid + rise * ((c @ rise).min() + along / 2 - mid @ rise)
                cam = K.camera(mid + look * max(across, along / 0.86) * 110 / 36 * 1.3, mid, lens=110)
            if G.get("LEFT", left) == left:
                K.setup(SIZE, round(SIZE * 0.86), SAMPLES, view="Khronos PBR Neutral", exposure=0.05, transparent=True)
                K.render(OUT if OUT.endswith(".png") else os.path.join(OUT, f"{name}_{state}.png"))
            for o in things:
                bpy.data.objects.remove(o)
        bpy.data.objects.remove(cam)
    return list(meals(m))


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


# Rows of the file that holds everything, from the back to the front: gap between two models, then names in the scripts and in French.
ROWS = [
    (3.7, dict(oak="Chêne", cherry="Cerisier", birch="Bouleau", willow="Saule", fir="Sapin", slim="Sapin élancé", palm="Palmier", parasol="Arbre parasol")),
    (
        3.2,
        dict(
            dead="Arbre mort",
            mesa="Colonne de grès",
            ice="Bloc de glace",
            cactus="Cactus",
            pear="Figuier de Barbarie",
            rock="Rocher moussu",
            lichened="Rocher à lichen",
        ),
    ),
    (
        2.0,
        dict(
            log="Bois mort",
            stump="Souche",
            bush="Buisson fleuri",
            dry="Buisson sec",
            thicket="Fourré épineux",
            dwarf="Saule nain",
            heath="Bruyère",
            agave="Agave",
            fern="Fougère",
        ),
    ),
    (
        1.7,
        dict(
            reeds="Massettes",
            lily="Nénuphars",
            kelp="Laminaire",
            staghorn="Corail corne",
            plate="Corail table",
            brain="Corail cerveau",
            sponge="Éponge",
            anemone="Anémone",
            fan="Gorgone",
        ),
    ),
    (
        1.3,
        dict(
            turf="Herbe",
            straw="Herbe sèche",
            clover="Trèfle",
            tiny="Petites fleurs",
            litter="Feuilles mortes",
            sapling="Jeune pousse",
            herb="Herbe qui soigne",
            mushroom="Champignons",
            pebbles="Cailloux",
        ),
    ),
    (1.1, dict(daisy="Marguerite", poppy="Coquelicot", lupin="Lupin", bell="Campanule", tulip="Tulipe", cotton="Linaigrette")),
]
MEALS = dict(
    grass="Herbe",
    leaves="Feuilles à brouter",
    fruit="Fruits",
    seeds="Graines",
    tubers="Tubercules",
    mushrooms="Champignons à manger",
    lichen="Lichen",
    cacti="Cactus juteux",
    algae="Algues",
    kelp="Laminaires",
    insects="Insectes",
    carcass="Carcasse",
)


def everything():
    """All the models by size, the foods full and eaten, then all the animals at the same scale as in the scenes, each with its name."""
    studio()
    groups = {}
    for title in ("Modèles", "À manger", "Animaux"):
        groups[title] = bpy.data.collections.new(title)
        bpy.context.scene.collection.children.link(groups[title])
    m = materials()
    models, y = catalogue(m), 0.0
    for gap, row in ROWS:
        for i, (name, label) in enumerate(row.items()):
            o = K.add_object(label, models.pop(name)(), groups["Modèles"])
            o.location, o.show_name = ((i - (len(row) - 1) / 2) * gap, y, 0), True
        y -= 0.9 + gap * 0.72
    assert not models, "no place for %s" % ", ".join(models)
    foods = meals(m)
    assert set(foods) == set(MEALS)
    for i, (name, label) in enumerate(MEALS.items()):
        for k, (left, state) in enumerate(((1.0, ""), (0.0, " (mangé)"))):
            for mesh, at in foods[name](left):
                o = K.add_object(label + state, mesh, groups["À manger"])
                o.location, o.show_name = ((i % 6 - 2.5) * 3.4 + k * 1.5 + at[0], y - (i // 6) * 2.2 + at[1], at[2]), "." not in o.name
    y -= 4.6
    for i, (name, genes) in enumerate(A.SPECIES.items()):
        root, _ = L.build(name, genes, step=G.get("STEP", 0.015), where=groups["Animaux"])
        root.name, root.show_name, root.scale = name.capitalize(), True, (0.42,) * 3
        root.location = ((i % 5 - 2) * 3.6, y - 1.0 - i // 5 * 2.4, 0)
    K.camera((0, -58, 26), (0, -13.4, 0.4), lens=52)
    K.setup(1600, 900, SAMPLES, view="Khronos PBR Neutral", exposure=0.05)
    K.save(G["SAVE"])
    return dict(models=sum(len(row) for _, row in ROWS), foods=len(foods), animals=len(A.SPECIES))


started = time.time()
K.wipe()
result = dict(made=dict(distance=distance, all=everything, food=food).get(G.get("BOARD"), pictures)(), seconds=round(time.time() - started, 1))
