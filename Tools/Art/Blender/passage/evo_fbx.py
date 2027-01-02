"""Evolution, from Blender to Unreal: writes one model as an FBX file, with Blender's own exporter.

Three things are put right in its file:
- Blender only knows how to compute tangents, and a lock, all of one colour, has a single place in its texture coordinates: ours are written in their place;
- it holds the hour and numbers drawn at random: they are taken out, so that the same model always gives the same file, byte for byte. Unreal keeps the MD5 of the
  file it read: that is how an unchanged model is left alone;
- it says three times where a bone stands when it is bound to the skin, rounded each time. Far from the origin they differ by a micron: Unreal would trust none of
  them, and bind the skin anew. One is left, with its exact inverse.
"""

import array
import os

import bpy
import numpy as np
from mathutils import Matrix, Vector

import io_scene_fbx.encode_bin as binary
import io_scene_fbx.parse_fbx as reader

ROOT, CM = "root", 100.0  # the still bone from which all the others hang; the file is written in centimetres


def skeleton(bones):
    """An armature whose bones all hang from a still root, which is the armature itself. bones: names, places, and axes (rows: along the bone, left, up)."""
    data = bpy.data.armatures.new(ROOT)
    o = bpy.data.objects.new(ROOT, data)
    bpy.context.scene.collection.objects.link(o)
    bpy.context.view_layer.objects.active = o
    bpy.ops.object.mode_set(mode="EDIT")
    for key, place, axes in zip(*bones):
        b = data.edit_bones.new(key)
        b.head = Vector(place) * CM
        b.tail = b.head + Vector(axes[0]) * 64  # long: rounding does not turn it
        b.align_roll(Vector(axes[2]))
    bpy.ops.object.mode_set(mode="OBJECT")
    return o


def mesh(name, level, material):
    """A mesh from arrays, one row a vertex: v, n, t, uv (n, sets, 2), and color (n, 4) when it has some. worn, slot: its materials, None for this one, and that of each
    triangle."""
    v, t = np.asarray(level["v"] * CM, np.float32), np.asarray(level["t"], np.int32)
    m = bpy.data.meshes.new(name)
    m.vertices.add(len(v))
    m.vertices.foreach_set("co", v.ravel())
    m.loops.add(t.size)
    m.loops.foreach_set("vertex_index", t.ravel())
    m.polygons.add(len(t))
    m.polygons.foreach_set("loop_start", np.arange(len(t), dtype=np.int32) * 3)
    m.update(calc_edges=True)
    m.attributes.new("custom_normal", "FLOAT_VECTOR", "POINT").data.foreach_set("vector", np.asarray(level["n"], np.float32).ravel())
    for k in range(level["uv"].shape[1]):
        # Unreal turns V upside down.
        uv = level["uv"][:, k] * [1, -1] + [0, 1]
        m.uv_layers.new(name=f"UV{k}").data.foreach_set("uv", uv[t.ravel()].astype(np.float32).ravel())
    if "color" in level:
        # Unreal cuts colours down to bytes: a quarter of a step more, and each one falls on its own.
        color = (np.round(np.clip(level["color"], 0, 1) * 255) + 0.25) / 255
        m.color_attributes.new("Color", "FLOAT_COLOR", "POINT").data.foreach_set("color", np.minimum(color, 1).astype(np.float32).ravel())
    for x in level.get("worn", [None]):
        m.materials.append(x or material)
    if "slot" in level:
        m.polygons.foreach_set("material_index", np.asarray(level["slot"], np.int32))
    return m


def put_right(path, levels, note):
    """Rewrites a file: see above. levels: name of a mesh -> (normals, tangents), one row a vertex; no tangents: Unreal works them out. note: see `write`."""
    (_, _, _, elements), version = reader.parse(path, use_namedtuple=False)
    add = {
        "B": "bool", "C": "char", "Z": "int8", "Y": "int16", "I": "int32", "L": "int64", "F": "float32", "D": "float64", "R": "bytes", "S": "string",
        "i": "int32_array", "l": "int64_array", "f": "float32_array", "d": "float64_array", "b": "bool_array", "c": "byte_array",
    }  # fmt: skip
    numbers = {}

    def number(x):
        """Identifiers in the order of the file, instead of those drawn by Python. 0 is the scene."""
        return x if x == 0 else numbers.setdefault(x, 1000 + len(numbers))

    def put(parent, row):
        key, props, kinds, children = row
        e = binary.FBXElem(key)
        parent.elems.append(e)
        if key in (b"Year", b"Month", b"Day", b"Hour", b"Minute", b"Second", b"Millisecond"):
            props = [1]
        if key == b"Comment":
            props = [note.encode()]
        if key == b"Deformer" and props[2] == b"Cluster":
            link = next(c for c in children if c[0] == b"TransformLink")
            back = np.linalg.inv(np.array(link[1][0]).reshape(4, 4))
            children = [(c[0], [array.array("d", back.ravel())], *c[2:]) if c[0] == b"Transform" else c for c in children]
        for p, kind in zip(props, map(chr, kinds)):
            getattr(e, "add_" + add[kind])(number(p) if kind == "L" else p)
        for child in children:
            if child[0] != b"Pose" and child[1][:1] != [b"Original|ApplicationNativeFile"]:
                put(e, child)
        if key == b"Geometry" and levels[name := props[1].split(b"\0")[0].decode()][1] is not None:
            layer(e, *levels[name])
        return e

    def layer(geometry, n, t):
        b = np.cross(n, t)
        for kind, one, many, rows, number in (("Binormal", b"Binormals", 102, b, 0), ("Tangent", b"Tangents", 102, t, 0)):
            e = binary.FBXElem(b"LayerElement" + kind.encode())
            e.add_int32(number)
            for key, call, value in (
                (b"Version", "int32", many),
                (b"Name", "string", b""),
                (b"MappingInformationType", "string", b"ByVertice"),
                (b"ReferenceInformationType", "string", b"Direct"),
                (one, "float64_array", array.array("d", np.asarray(rows, float).ravel())),
            ):
                child = binary.FBXElem(key)
                getattr(child, "add_" + call)(value)
                e.elems.append(child)
            at = next(i for i, x in enumerate(geometry.elems) if x.id == b"Layer")
            geometry.elems.insert(at, e)
            entry = binary.FBXElem(b"LayerElement")
            for key, call, value in ((b"Type", "string", b"LayerElement" + kind.encode()), (b"TypedIndex", "int32", 0)):
                child = binary.FBXElem(key)
                getattr(child, "add_" + call)(value)
                entry.elems.append(child)
            geometry.elems[at + 1].elems.append(entry)

    root = binary.FBXElem(b"")
    for row in elements:
        put(root, row)
    binary.write(path, root, version)


def write(path, name, levels, bones=None, material=None, note=""):
    """One model: its levels of detail, nearest first, and its bones. levels: see `mesh`, with which and w (bones and weights of each vertex), and places (its sockets: where each
    one is, and for a model with bones its axes and its size). note: what else the
    asset depends on. It is written in the file: when it changes, the file does, and Unreal imports the model again."""
    scene = bpy.context.scene
    scene.unit_settings.system, scene.unit_settings.scale_length = "METRIC", 1 / CM
    material = material or bpy.data.materials.new("Default")
    made, rig = [], skeleton(bones) if bones else None
    # Unreal does not see the sockets of a mesh that stands in a group of levels.
    alone = len(levels) == 1 and "places" in levels[0]
    names = [name] if alone else [f"{name}_LOD{k}" for k in range(len(levels))]
    group = None if alone else bpy.data.objects.new(name, None)
    if group:
        group["fbx_type"] = "LodGroup"
        scene.collection.objects.link(group)
        made.append(group)
    for key, level in zip(names, levels):
        o = bpy.data.objects.new(key, mesh(key, level, material))
        scene.collection.objects.link(o)
        o.parent = group
        made.append(o)
        for key, place in level.get("places", {}).items():  # Unreal makes a socket of what hangs from a mesh, or from its root, under such a name
            e = bpy.data.objects.new("SOCKET_" + key, None)
            scene.collection.objects.link(e)
            if rig:
                place, axes, size = place
                e.rotation_euler, e.scale = Matrix(np.array(axes).T.tolist()).to_euler(), (size,) * 3
            e.parent, e.location = rig or o, Vector(place) * CM
            made.append(e)
        if rig:
            for b, key in enumerate(bones[0]):
                g = o.vertex_groups.new(name=key)
                for j in range(level["which"].shape[1]):
                    of = np.flatnonzero((level["which"][:, j] == b) & (level["w"][:, j] > 0))
                    for value in np.unique(level["w"][of, j]):
                        g.add(of[level["w"][of, j] == value].tolist(), float(value), "ADD")
            o.modifiers.new("bones", "ARMATURE").object = rig
    if rig:
        made.append(rig)
    bpy.context.view_layer.update()
    for o in bpy.context.view_layer.objects:
        o.select_set(o in made)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    bpy.ops.export_scene.fbx(
        filepath=path, use_selection=True, object_types={"EMPTY", "ARMATURE", "MESH"}, use_mesh_modifiers=False, bake_anim=False, use_custom_props=False,
        # The axes of Unreal, and those of our bones: nothing is left to turn nor to scale on the way.
        axis_forward="Y", axis_up="Z", primary_bone_axis="X", secondary_bone_axis="-Y", apply_scale_options="FBX_SCALE_NONE", add_leaf_bones=False,
        mesh_smooth_type="FACE", use_tspace=False, colors_type="LINEAR", path_mode="STRIP",
    )  # fmt: skip
    put_right(path, {key: (level["n"], level.get("tan")) for key, level in zip(names, levels)}, note)
    for o in made:
        data = o.data
        bpy.data.objects.remove(o)
        if data:
            (bpy.data.meshes if isinstance(data, bpy.types.Mesh) else bpy.data.armatures).remove(data)
