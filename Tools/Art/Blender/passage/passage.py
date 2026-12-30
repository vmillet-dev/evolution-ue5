"""Evolution, from Blender to Unreal: makes the models of one file ready for the game. Launched by the command (Tools/Models.ps1), never by hand:

    blender --background --factory-startup FILE.blend --python passage.py -- request.json

It reads the file and never writes it. request.json: `kind` (pieces, trees or guide), `guide` (gabarit.blend, for the pieces), `levels`, `material`, `prefix`,
`settings` (a mark of those that only Unreal reads) and `out`, the folder where it leaves one FBX a model and what it says: report.json, with the models made and
those refused, and why.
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

import evo_fbx
import evo_guide
import evo_piece
import evo_tree


def models(request, refused):
    """name, levels of detail and bones of every model of the open file."""
    kind = request["kind"]
    if kind == "guide":
        yield evo_piece.mannequin()
        return
    where = bpy.data.collections.get({"pieces": evo_piece.PIECES, "trees": evo_tree.TREES}[kind])
    if not where:
        raise ValueError(f"le fichier n'a pas de collection « {evo_piece.PIECES if kind == 'pieces' else evo_tree.TREES} »")
    guide = evo_guide.Guide(request["guide"]) if kind == "pieces" else None
    # What hangs from a tree is its leaves.
    for o in sorted((o for o in where.all_objects if o.type == "MESH" and (guide or not o.parent)), key=lambda o: o.name):
        made = evo_piece.Piece(o, guide) if guide else evo_tree.Tree(o)
        if made.wrong:
            refused.append(dict(name=o.name, reasons=made.wrong))
        else:
            yield from made.models(request["levels"])


def settle():
    """The file as if whoever works on it had hidden nothing: Blender does not work out what is out of sight. Nothing is saved."""
    layers = [bpy.context.view_layer.layer_collection]
    for layer in layers:
        layer.exclude = layer.hide_viewport = False
        layers.extend(layer.children)
    for x in [*bpy.data.objects, *bpy.data.collections]:
        x.hide_viewport = False
    for o in bpy.context.view_layer.objects:
        o.hide_set(False)
    bpy.context.view_layer.update()


def run(request):
    report = dict(models=[], refused=[], error="")
    settle()
    material = bpy.data.materials.get(request["material"]) or bpy.data.materials.new(request["material"])
    try:
        for name, levels, bones in models(request, report["refused"]):
            name = request["prefix"] + name.replace(".", "_")
            path = os.path.join(request["out"], name + ".fbx")
            evo_fbx.write(path, name, levels, bones, material, request["settings"])
            with open(path, "rb") as f:
                md5 = hashlib.md5(f.read()).hexdigest()
            size = [dict(triangles=len(x["t"]), vertices=len(x["v"]), locks=x.get("locks", 0)) for x in levels]
            report["models"].append(dict(name=name, file=path, md5=md5, levels=size, reach=evo_piece.reach(levels[0]) if bones else 0))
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
