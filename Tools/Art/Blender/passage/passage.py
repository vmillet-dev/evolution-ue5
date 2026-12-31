"""Evolution, from Blender to Unreal: makes the models of one file ready for the game. Launched by the command (Tools/Models.ps1), never by hand:

    blender --background --factory-startup FILE.blend --python passage.py -- request.json

It reads the file and never writes it. request.json: `kind` (pieces, trees, guide, or decor for all the rest), `guide` (gabarit.blend) and `closed` for the pieces,
`material`, `detail` and `largest` (pictures of the decor), `prefix`, `settings` (a mark of those that only Unreal reads) and `out`, the folder where it leaves one
file a model or a picture, and what it says: report.json, with what was made, what was refused and why.
"""

import hashlib
import json
import os
import sys
import time
import traceback

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import addon_utils

addon_utils.enable("io_scene_fbx")
addon_utils.enable("io_scene_gltf2")
import bpy

import animal
import evo_decor
import evo_fbx
import evo_guide
import evo_piece
import evo_tree


def md5(path):
    with open(path, "rb") as f:
        return hashlib.md5(f.read()).hexdigest()


def closing(request, report):
    """The cap that closes the empty places of a trunk beforehand. Its file is another one: the trunks are made again when it changes."""
    folder = os.path.dirname(request["guide"])
    cap = animal.read([animal.CAP], folder, evo_guide.Guide(request["guide"]))[animal.CAP]
    if cap.wrong:
        raise ValueError(f"le bouchon {animal.CAP}, qui ferme d'avance leurs places vides, est refusé : {cap.wrong[0]}")
    path = os.path.normpath(os.path.join(folder, animal.FILES["Cap"] + ".blend"))
    report["files"].append(dict(file=path, md5=md5(path)))
    return cap


def models(request, report):
    """name, what Unreal draws and bones of every piece of animal or tree of the open file."""
    kind = request["kind"]
    if kind == "guide":
        yield evo_piece.mannequin()
        return
    where = bpy.data.collections.get({"pieces": evo_piece.PIECES, "trees": evo_tree.TREES}[kind])
    if not where:
        raise ValueError(f"le fichier n'a pas de collection « {evo_piece.PIECES if kind == 'pieces' else evo_tree.TREES} »")
    guide, cap, ordinary = evo_guide.Guide(request["guide"]) if kind == "pieces" else None, None, None
    # What hangs from a tree is its leaves.
    for o in sorted((o for o in where.all_objects if o.type == "MESH" and (guide or not o.parent)), key=lambda o: o.name):
        made = evo_piece.Piece(o, guide) if guide else evo_tree.Tree(o)
        if made.wrong:
            report["refused"].append(dict(name=o.name, reasons=made.wrong))
        elif guide:
            ordinary = ordinary or animal.ordinary()
            if made.family == "Trunk" and request["closed"]:
                cap = cap or closing(request, report)
            yield from made.models(ordinary, request["closed"], cap)
        else:
            if any(n.type == "TEX_IMAGE" for m in made.worn for n in evo_decor.upstream(evo_decor.end(m))):
                report["remarks"].append(f"{o.name} : ce dossier donne aux arbres les couleurs du jeu, pas leurs images. Pour les garder, ranger l'arbre dans « decors » (guide, « Un arbre »)")
            yield made.name, [made.model()], None


def settle():
    """The file as if whoever works on it had hidden nor locked nothing: Blender does not work out what is out of sight. Nothing is saved."""
    layers = [bpy.context.view_layer.layer_collection]
    for layer in layers:
        layer.exclude = layer.hide_viewport = False
        layers.extend(layer.children)
    for x in [*bpy.data.objects, *bpy.data.collections]:
        x.hide_viewport = x.hide_select = False
    for o in bpy.context.view_layer.objects:
        o.hide_set(False)
    bpy.context.view_layer.update()


def built(request, report):
    """Pieces of animals and trees."""
    material = bpy.data.materials.get(request["material"]) or bpy.data.materials.new(request["material"])
    for name, levels, bones in models(request, report):
        name = request["prefix"] + name.replace(".", "_")
        path = os.path.join(request["out"], name + ".fbx")
        evo_fbx.write(path, name, levels, bones, material, request["settings"])
        yield name, path, [dict(triangles=len(x["t"]), vertices=len(x["v"]), locks=x.get("locks", 0), leaves=x.get("leaves", [0, 0])) for x in levels], {}


def decor(request, report):
    """Everything else: the objects as they are, their materials and their pictures."""
    made = evo_decor.Decor(request["out"], request["detail"], request["largest"])
    for name, path, triangles, worn in made.write(request["out"], request["prefix"], request["settings"]):
        yield name, path, [dict(triangles=triangles)], dict(materials=worn)
    report["refused"], report["remarks"] = made.refused, made.remarks
    report["folder"] = evo_decor.plain(os.path.splitext(os.path.basename(bpy.data.filepath))[0])
    report["pictures"] = [dict(x, md5=md5(x["file"])) for x in made.pictures.made.values()]
    report["materials"] = [dict(x, md5=hashlib.md5(json.dumps(x, sort_keys=True).encode()).hexdigest()) for x in made.looks.values()]
    # Files that are not in this one: they may change on their own.
    others = made.files | {os.path.normpath(bpy.path.abspath(x.filepath)) for x in bpy.data.libraries}
    report["files"] = [dict(file=x, md5=md5(x)) for x in sorted(others) if os.path.isfile(x)]


def run(request):
    report = dict(models=[], pictures=[], materials=[], files=[], folder="", refused=[], remarks=[], error="")
    settle()
    try:
        for name, path, levels, more in (decor if request["kind"] == "decor" else built)(request, report):
            report["models"].append(dict(name=name, file=path, md5=md5(path), levels=levels, **more))
    except Exception as wrong:
        traceback.print_exc()
        report["error"] = str(wrong) or type(wrong).__name__
    with open(os.path.join(request["out"], "report.json"), "w", encoding="utf-8") as f:
        json.dump(report, f, ensure_ascii=False, indent=1)
    return report


if __name__ == "__main__":
    start = time.time()
    with open(sys.argv[sys.argv.index("--") + 1], encoding="utf-8-sig") as f:
        report = run(json.load(f))
    print(f"PASSAGE {len(report['models'])} models, {len(report['refused'])} refused, {time.time() - start:.1f} s {report['error']}")
