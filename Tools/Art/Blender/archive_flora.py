# Evolution — optional: gathers the generated flora models into a Blender file (archive, retouching by hand).
#
# The models are generated inside Unreal from DA_FloraRecipes (Content/Art) by EvoFloraGenerator.cpp: Blender is not part
# of the pipeline. Every generation writes one OBJ per model to Saved/FloraModels; this script imports them into
# Tools/Art/Blender/flora.blend, one object per model, laid out on a grid (one row per species).
#   blender -b -P Tools/Art/Blender/archive_flora.py      (or run it from Blender's Scripting tab)
#
# To replace a model by a hand-made one: edit it in flora.blend, export it as FBX (Z up, forward -Y... or import the
# OBJ back), import the FBX into Unreal next to the generated meshes and pick it in DA_Flora (Mesh / Variants of the
# flora type). Keep the vertex colour channels of the convention (EvoFloraGenerator.h): R instance colour mask,
# G occlusion, B colour of the other parts, A wind weight (the OBJ archive drops A: paint it again if needed).

import bpy, glob, os

ROOT = os.environ.get("EVO_ROOT", r"C:\dev\evolution")
SOURCE = os.path.join(ROOT, "Saved", "FloraModels")
BLEND_PATH = os.path.join(ROOT, "Tools", "Art", "Blender", "flora.blend")
COLLECTION = "EvoFlora"


def preview_material():
    """Leaf green or bark / pale bark / stem from the colour channels, darkened by the occlusion."""
    mat = bpy.data.materials.get("EvoPreview") or bpy.data.materials.new("EvoPreview")
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    attr = nt.nodes.new("ShaderNodeVertexColor")
    sep = nt.nodes.new("ShaderNodeSeparateColor")
    pale = nt.nodes.new("ShaderNodeMix"); pale.data_type = 'RGBA'
    pale.inputs[6].default_value = (0.20, 0.11, 0.05, 1)
    pale.inputs[7].default_value = (0.70, 0.66, 0.58, 1)
    stem = nt.nodes.new("ShaderNodeMix"); stem.data_type = 'RGBA'
    stem.inputs[7].default_value = (0.12, 0.30, 0.06, 1)
    leaf = nt.nodes.new("ShaderNodeMix"); leaf.data_type = 'RGBA'
    leaf.inputs[7].default_value = (0.08, 0.40, 0.03, 1)
    b_pale = nt.nodes.new("ShaderNodeMapRange"); b_pale.inputs[1].default_value = 0.25; b_pale.inputs[2].default_value = 0.5
    b_stem = nt.nodes.new("ShaderNodeMapRange"); b_stem.inputs[1].default_value = 0.75; b_stem.inputs[2].default_value = 1.0
    ao = nt.nodes.new("ShaderNodeMix"); ao.data_type = 'RGBA'; ao.blend_type = 'MULTIPLY'; ao.inputs[0].default_value = 1.0
    nt.links.new(attr.outputs["Color"], sep.inputs[0])
    nt.links.new(sep.outputs[2], b_pale.inputs[0]); nt.links.new(b_pale.outputs[0], pale.inputs[0])
    nt.links.new(sep.outputs[2], b_stem.inputs[0]); nt.links.new(b_stem.outputs[0], stem.inputs[0])
    nt.links.new(pale.outputs[2], stem.inputs[6])
    nt.links.new(sep.outputs[0], leaf.inputs[0]); nt.links.new(stem.outputs[2], leaf.inputs[6])
    nt.links.new(leaf.outputs[2], ao.inputs[6]); nt.links.new(sep.outputs[1], ao.inputs[7])
    nt.links.new(ao.outputs[2], bsdf.inputs["Base Color"])
    bsdf.inputs["Roughness"].default_value = 0.8
    nt.links.new(bsdf.outputs[0], out.inputs[0])
    return mat


def archive():
    col = bpy.data.collections.get(COLLECTION)
    if col is None:
        col = bpy.data.collections.new(COLLECTION)
        bpy.context.scene.collection.children.link(col)
    for obj in list(col.objects):
        bpy.data.objects.remove(obj, do_unlink=True)
    mat = preview_material()
    rows = {}
    for path in sorted(glob.glob(os.path.join(SOURCE, "*.obj"))):
        before = set(bpy.data.objects)
        bpy.ops.wm.obj_import(filepath=path, up_axis='Z', forward_axis='Y', import_vertex_groups=False)
        for obj in set(bpy.data.objects) - before:
            for c in obj.users_collection:
                c.objects.unlink(obj)
            col.objects.link(obj)
            obj.name = os.path.splitext(os.path.basename(path))[0]
            obj.data.materials.clear()
            obj.data.materials.append(mat)
            rows.setdefault(obj.name[3:].split("_")[0], []).append(obj)
    for y, species in enumerate(sorted(rows)):
        for x, obj in enumerate(sorted(rows[species], key=lambda o: o.name)):
            obj.location = (x * 160, y * 160, 0)
    bpy.ops.wm.save_as_mainfile(filepath=BLEND_PATH, copy=True)
    return {"models": sum(len(v) for v in rows.values()), "species": len(rows), "blend": BLEND_PATH}


result = archive()
print(result)
