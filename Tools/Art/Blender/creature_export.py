# Evolution — exports the creature pieces and gaits of creatures.blend for Unreal (Blender 4.2+ / 5.x).
#
# Writes Tools/Art/Creatures:
#   Meshes/<name>.obj   every mesh object of the collection "Export" (modifiers applied, its own rotation and scale, not its
#                       location), triangulated, in Unreal space: centimetres, X forward, Y right, Z up; "v x y z r g b"
#                       carries the colour attribute "Col" (linear), "vn" the smooth normals.
#   Gaits/<name>.json   the action of every armature with a "stride" property (the gait rig): one cycle sampled per frame.
#   manifest.json       what the Unreal import does with them (custom properties evo_slot, evo_visuals, evo_extent, evo_lods).
# Then in Unreal: DA_CreatureArt > Import From Blender (or .\Tools\BuildContent.ps1 "-Force -Only=Creatures").
#
#   blender --background Tools/Art/Blender/creatures.blend --python Tools/Art/Blender/creature_export.py
# or run it from Blender's Scripting tab with creatures.blend open (docs: Docs/Art/CREATURES.md).

import bpy, json, math, os

try:
    ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
except NameError:
    ROOT = os.environ.get("EVO_ROOT", r"C:\dev\evolution")
OUT = os.path.join(ROOT, "Tools", "Art", "Creatures")
SCENE = globals().get("CE_SCENE", "Creatures")

# Gait curves read from the rig's pose channels (see creature_pieces.py, build_gait_rig): name -> (bone, channel, index, scale).
GAIT_CHANNELS = {
    "FootForward": ("foot", "location", 1, "stride"),     # strides (-0.5 .. 0.5)
    "FootLift": ("foot", "location", 2, None),           # leg lengths
    "BodyBob": ("trunk", "location", 2, None),           # leg lengths
    "BodyRoll": ("trunk", "rotation_euler", 1, "deg"),   # degrees, positive: back to the right
    "HeadPitch": ("head", "rotation_euler", 0, "deg"),   # degrees, positive: up
    "TailYaw": ("tail", "rotation_euler", 2, "tail_swing"),  # in units of the visual set's TailSwing, positive: right
}


def visuals_of(ob):
    return [v for v in str(ob.get("evo_visuals", "")).replace(",", " ").split() if v]


def export_mesh(ob, path):
    dg = bpy.context.evaluated_depsgraph_get()
    me = bpy.data.meshes.new_from_object(ob.evaluated_get(dg), preserve_all_data_layers=True, depsgraph=dg)
    basis = ob.matrix_basis.copy()
    basis.translation = (0, 0, 0)
    me.transform(basis)
    me.calc_loop_triangles()
    colors = me.color_attributes.get("Col")
    if hasattr(me, "corner_normals"):
        corner_normals = [n.vector.copy() for n in me.corner_normals]
    else:
        me.calc_normals_split()
        corner_normals = [l.normal.copy() for l in me.loops]
    lines = ["# Evolution creature piece %s (Unreal space: cm, X forward, Y right, Z up; v x y z r g b)" % ob.name]
    for i, v in enumerate(me.vertices):
        if colors is not None and colors.domain == 'POINT':
            c = colors.data[i].color
        else:
            c = (1.0, 1.0, 1.0, 1.0)
        lines.append("v %.4f %.4f %.4f %.4f %.4f %.4f" % (v.co.x * 100, -v.co.y * 100, v.co.z * 100, c[0], c[1], c[2]))
    for n in corner_normals:
        lines.append("vn %.4f %.4f %.4f" % (n.x, -n.y, n.z))
    for tri in me.loop_triangles:
        a, b, c = tri.vertices
        la, lb, lc = tri.loops
        # Mirroring Y flips the winding: write the corners in reverse order.
        lines.append("f %d//%d %d//%d %d//%d" % (a + 1, la + 1, c + 1, lc + 1, b + 1, lb + 1))
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines) + "\n")
    tris = len(me.loop_triangles)
    bpy.data.meshes.remove(me)
    return tris


def export_gait(scene, rig, path):
    action = rig.animation_data.action if rig.animation_data else None
    frames = int(rig.get("frames", 48))
    stride = float(rig.get("stride", 0.9))
    swing = float(rig.get("tail_swing", 0.35))
    curves = {name: [] for name in GAIT_CHANNELS}
    keep = scene.frame_current
    lifted = 0
    for f in range(frames + 1):
        scene.frame_set(f)
        x = f / frames
        for name, (bone, channel, index, unit) in GAIT_CHANNELS.items():
            pb = rig.pose.bones.get(bone)
            value = getattr(pb, channel)[index] if pb else 0.0
            if unit == "stride":
                value /= max(stride, 1e-4)
            elif unit == "deg":
                value = math.degrees(value)
            elif unit == "tail_swing":
                value /= max(swing, 1e-4)
            curves[name].append([round(x, 5), round(value, 5)])
        if f < frames and curves["FootLift"][-1][1] > 1e-3:
            lifted += 1
    scene.frame_set(keep)
    measured = 1.0 - lifted / frames
    stance = float(rig.get("stance", measured))
    if abs(stance - measured) > 1.5 / frames:
        print("WARNING: the rig's stance property (%.3f) does not match the frames where the foot is down (%.3f): planted feet "
              "will slip in the game. Update the 'stance' custom property of the rig." % (stance, measured))
    data = {"version": 1, "name": action.name if action else rig.name, "frames": frames, "stance": round(stance, 4), "curves": curves}
    # One curve per line: readable diffs.
    text = "{\n" + ",\n".join(' "%s": %s' % (k, json.dumps(v)) for k, v in data.items() if k != "curves")
    text += ',\n "curves": {\n' + ",\n".join('  "%s": %s' % (k, json.dumps(v)) for k, v in curves.items()) + "\n }\n}\n"
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    return data


def main():
    scene = bpy.data.scenes.get(SCENE) or bpy.context.scene
    export = bpy.data.collections.get("Export")
    os.makedirs(os.path.join(OUT, "Meshes"), exist_ok=True)
    os.makedirs(os.path.join(OUT, "Gaits"), exist_ok=True)
    manifest = {"version": 1, "meshes": [], "gaits": []}
    for ob in sorted(export.all_objects if export else [], key=lambda o: o.name):
        if ob.type != 'MESH' or not ob.get("evo_slot"):
            continue
        rel = "Meshes/%s.obj" % ob.name
        tris = export_mesh(ob, os.path.join(OUT, rel))
        extent = [float(e) for e in str(ob.get("evo_extent", "50 50 50")).split()]
        manifest["meshes"].append({"name": ob.name, "file": rel, "slot": ob["evo_slot"], "visuals": visuals_of(ob), "extent": extent,
                                   "lods": bool(ob.get("evo_lods", True))})
        print("mesh", ob.name, tris, "triangles ->", ob["evo_slot"], visuals_of(ob))
    for rig in scene.objects:
        if rig.type != 'ARMATURE' or "stride" not in rig:
            continue
        name = rig.animation_data.action.name if rig.animation_data and rig.animation_data.action else rig.name
        rel = "Gaits/%s.json" % name
        data = export_gait(scene, rig, os.path.join(OUT, rel))
        manifest["gaits"].append({"name": name, "file": rel, "visuals": visuals_of(rig)})
        print("gait", name, "stance", data["stance"], "->", visuals_of(rig))
    with open(os.path.join(OUT, "manifest.json"), "w", encoding="utf-8", newline="\n") as f:
        json.dump(manifest, f, indent=1)
    print("exported to", OUT)


main()
