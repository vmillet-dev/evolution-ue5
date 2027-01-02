"""Evolution, from Blender to Unreal: makes the models of one file ready for the game. Launched by the command (Tools/Models.ps1), never by hand:

    blender --background --factory-startup FILE.blend --python passage.py -- request.json

It reads the file and never writes it. request.json: `kind` (pieces or guide for the animals, models for all the rest), `guide` (gabarit.blend), `closed` and `opened`
for the pieces, `detail` and `largest` (pictures of the models), `material`, `prefix`, `settings` (a mark of those that only Unreal reads) and `out`, the folder where it leaves
one file a model or a picture, and what it says: report.json, with what was made, what was refused and why.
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
import bpy

import animal
import evo_fbx
import evo_guide
import evo_model
import evo_piece
import evo_wear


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


def pieces(request, report):
    """name, what Unreal draws and bones of every piece of animal of the open file."""
    if request["kind"] == "guide":
        yield evo_piece.mannequin()
        return
    where = bpy.data.collections.get(evo_piece.PIECES)
    if not where:
        raise ValueError(f"le fichier n'a pas de collection « {evo_piece.PIECES} »")
    guide, cap, ordinary = evo_guide.Guide(request["guide"]), None, None
    for o in sorted((o for o in where.all_objects if o.type == "MESH"), key=lambda o: o.name):
        made = evo_piece.Piece(o, guide)
        if made.wrong:
            report["refused"].append(dict(name=o.name, reasons=made.wrong))
            continue
        ordinary = ordinary or animal.ordinary()
        if made.family == "Trunk" and request["closed"]:
            cap = cap or closing(request, report)
        versions = list(made.models(ordinary, request["closed"], cap, request["opened"]))
        if made.wrong:  # one of them could not be made: none goes
            report["refused"].append(dict(name=o.name, reasons=made.wrong))
            continue
        yield from versions


def models(request, report):
    """The same for everything else: the objects as they are, their materials and their pictures."""
    made = evo_model.Models(request["out"], request["detail"], request["largest"])
    worn = made.wardrobe
    report["refused"], report["remarks"] = made.refused, worn.remarks
    report["folder"] = evo_wear.plain(os.path.splitext(os.path.basename(bpy.data.filepath))[0])
    report["pictures"] = [dict(x, md5=md5(x["file"])) for x in worn.pictures.made.values()]
    report["materials"] = [dict(x, md5=hashlib.md5(json.dumps(x, sort_keys=True).encode()).hexdigest()) for x in worn.looks.values()]
    # Files that are not in this one: they may change on their own.
    others = worn.files | {os.path.normpath(bpy.path.abspath(x.filepath)) for x in bpy.data.libraries}
    report["files"] = [dict(file=x, md5=md5(x)) for x in sorted(others) if os.path.isfile(x)]
    for name, model in made.made.items():
        yield evo_wear.plain(name), [model], None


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


def run(request):
    report = dict(models=[], pictures=[], materials=[], files=[], folder="", refused=[], remarks=[], error="")
    settle()
    material = bpy.data.materials.get(request["material"]) or bpy.data.materials.new(request["material"])
    try:
        for name, levels, bones in (models if request["kind"] == "models" else pieces)(request, report):
            name = request["prefix"] + name.replace(".", "_")
            path = os.path.join(request["out"], name + ".fbx")
            evo_fbx.write(path, name, levels, bones, material, request["settings"])
            said = [dict(triangles=len(x["t"]), vertices=len(x["v"]), locks=x.get("locks", 0), leaves=x.get("leaves", [0, 0])) for x in levels]
            report["models"].append(dict(name=name, file=path, md5=md5(path), levels=said, materials=sorted(m.name for m in levels[0].get("worn", ()) if m)))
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
