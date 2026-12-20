# Evolution — body plans sheet, step 1: builds one creature per body plan in Blender and renders it.
#
# The numbers mirror UEvoGenomeConfig::ComputeRawBodyPlan with the default FEvoBodyPlanTuning
# (Source/evolution/Genetics/EvoGenomeConfig.*): change both together. Shapes are a modelling reference
# (continuous body: segments swept along the spine, merged by a voxel remesh), not game assets.
#
# Run inside Blender: through the Blender Lab MCP add-on (exec of this file), or
#   blender --background --factory-startup --python Tools/Art/Blender/body_plans.py
# Builds the scene "BodyPlans" (the current scene is left alone), writes Saved/BodyPlans/<id>.png and
# Saved/BodyPlans/plans.json; then run  py Tools/Art/Concepts/body_plan_sheet.py  to compose the sheet.

import bpy, bmesh, math, json, os
from mathutils import Vector, Matrix, Color

ROOT = os.environ.get("EVO_ROOT", r"C:\dev\evolution")
OUT = os.path.join(ROOT, "Saved", "BodyPlans")
# Set BP_RENDER = False before running this file to build the scene without rendering (quick look in the viewport).
RENDER = globals().get("BP_RENDER", True)
SAMPLES = globals().get("BP_SAMPLES", 48)
ONLY = globals().get("BP_ONLY", None)          # list of plan ids to render (None: all)

# ---------------------------------------------------------------- body plan (mirror of the C++)
T = dict(trunk=(1.0, 5.0), neck=(0.15, 2.6), tail=(0.3, 3.2), tail_growth=0.25, leg=(0.35, 2.2), head=0.7, neck_raise=0.7,
         biped_raise=0.3, thinning=0.35, v_trunk=0.78, v_head=0.3, v_neck=0.16, v_tail=0.1, v_leg=0.05, mass_clamp=(0.6, 1.8),
         stride=0.45, extra_pair=0.07, leg_room=0.55, crowding=0.6, sag=0.06, sag_from=2.4, crawl_base=0.32, crawl_len=0.08,
         crawl_tail=0.03, crawl_max=0.7, bal_base=0.6, bal_tail=0.35, bal_neck=0.6, bal_speed=0.3, bal_grip=0.4,
         burrow_legless=1.1, burrow_len=0.08, burrow_leg=0.3, burrow_neck=0.25, burrow_pair=0.05,
         swim_und=0.5, swim_leg=0.08, und_trunk=0.6, und_tail=0.4, und_pair=0.15,
         coil_base=0.55, coil_len=0.12, biped_grip=0.8, grip_pair=0.07, tail_grip=0.04,
         leg_cost=0.35, pair_cost=0.06, crawl_cost=1.2, graze_allow=0.85, graze_gap=0.6, load_exp=1.0)
DEFAULT = dict(legs=2, body=0.2, neck=0.25, tail=0.4, leglen=0.5, tail_level=1, size=0.45)


def lerp(a, b, t):
    return a + (b - a) * t


def raw_plan(g):
    p = g["legs"]
    tl = g.get("tail_level", 1)
    biped = p == 1
    trunk = max(0.5, lerp(*T["trunk"], g["body"]))
    neck = lerp(*T["neck"], g["neck"])
    tail = lerp(*T["tail"], g["tail"]) * (1 + T["tail_growth"] * (tl - 1)) if tl > 0 else 0.0
    legmid = lerp(*T["leg"], 0.5)
    leg = max(0.05, lerp(*T["leg"], g["leglen"])) if p > 0 else 0.0
    rise = trunk * T["biped_raise"] if biped else 0.0
    head_h = leg + 0.5 + neck * T["neck_raise"] + rise
    mass = (T["v_trunk"] * trunk ** (1 - T["thinning"]) + T["v_head"] * T["head"] + T["v_neck"] * neck
            + T["v_tail"] * tail + T["v_leg"] * 2 * p * leg)
    gap = max(0.0, leg + 0.5 * rise - (neck + T["graze_allow"]))
    balance = min(1.0, max(0.5, T["bal_base"] + T["bal_tail"] * (tail - T["bal_neck"] * neck))) if biped else 1.0
    und = min(1.0, max(0.0, T["und_trunk"] * (trunk - T["trunk"][0]) / (T["trunk"][1] - T["trunk"][0])
                       + T["und_tail"] * tail / T["tail"][1] - T["und_pair"] * p))
    if p == 0:
        ground = min(T["crawl_max"], T["crawl_base"] + T["crawl_len"] * (trunk - 1) + T["crawl_tail"] * tail)
        burrow = T["burrow_legless"] + T["burrow_len"] * (trunk - 1)
        grip = T["coil_base"] + T["coil_len"] * (trunk - 1)
        cost = T["crawl_cost"]
    else:
        crowd = max(0.0, p * leg * T["leg_room"] / trunk - 1)
        ground = ((leg / legmid) ** T["stride"] * (1.0 if biped else max(0.3, 1 - T["extra_pair"] * (p - 2)))
                  / (1 + T["crowding"] * crowd) * max(0.3, 1 - T["sag"] * max(0.0, trunk - T["sag_from"]))
                  * (1 - T["bal_speed"] * (1 - balance)))
        burrow = max(0.2, 1 + T["burrow_pair"] * (p - 2)) / (1 + T["burrow_leg"] * max(0.0, leg - legmid) + T["burrow_neck"] * max(0.0, neck - 1))
        grip = T["biped_grip"] if biped else 1 + T["grip_pair"] * (p - 2)
        cost = max(0.3, 1 + T["leg_cost"] * (leg / legmid - 1)) * max(0.3, 1 + T["pair_cost"] * (p - 2))
    swim = max(0.3, 1 + T["swim_und"] * und - T["swim_leg"] * p * max(0.0, leg - legmid))
    grip = (grip + T["tail_grip"] * tail) * (1 - T["bal_grip"] * (1 - balance))
    load = math.sqrt(2 / max(2 if p == 0 else p, 1)) ** T["load_exp"]
    return dict(legs=p, trunk=trunk, neck=neck, tail=tail, leg=leg, head=T["head"], girth=trunk ** (-0.5 * T["thinning"]),
                hip=leg, head_height=head_h, length=trunk + neck + T["head"] + tail, mass=mass, stature=head_h,
                graze=1 / (1 + T["graze_gap"] * gap), balance=balance, undulation=und, ground=ground, burrow=burrow,
                swim=swim, grip=grip, cost=cost, load=load, biped=biped)


def body_plan(g):
    b = raw_plan(g)
    r = raw_plan(DEFAULT)
    for key in ("stature", "girth", "ground", "burrow", "swim", "grip", "cost", "load"):
        b[key] = b[key] / r[key]
    b["mass"] = min(T["mass_clamp"][1], max(T["mass_clamp"][0], b["mass"] / r["mass"]))
    return b


# ---------------------------------------------------------------- the plans of the sheet
# Genes: legs (Legs module), body (BodyLength), neck (NeckLength), tail (TailLength), leglen (Proportions),
# tail_level (Tail module), size (Size); extras: shell, claws, horns. Hue in [0, 1].
PLANS = [
    dict(id="01_quadrupede", name="Quadrupède fondateur", note="le corps de départ : toutes les valeurs relatives valent 1",
         g=dict(DEFAULT), hue=0.30),
    dict(id="02_serpent", name="Serpent", note="sans pattes, corps long : rampe lentement mais se cache, nage et s'enfouit",
         g=dict(legs=0, body=0.85, neck=0.1, tail=0.55, leglen=0.5, tail_level=1, size=0.35), hue=0.20),
    dict(id="03_bipede", name="Bipède coureur", note="une paire : se dresse et voit loin, la queue fait contrepoids",
         g=dict(legs=1, body=0.3, neck=0.35, tail=0.75, leglen=0.78, tail_level=2, size=0.4), hue=0.08),
    dict(id="04_long_cou", name="Brouteur à long cou", note="atteint les feuilles hautes et broute encore au sol, mais se voit de loin",
         g=dict(legs=2, body=0.3, neck=0.9, tail=0.35, leglen=0.85, tail_level=1, size=0.7), hue=0.12),
    dict(id="05_echassier", name="Échassier sans cou", note="longues pattes, cou court : rapide mais la bouche n'atteint plus l'herbe",
         g=dict(legs=2, body=0.2, neck=0.15, tail=0.3, leglen=0.95, tail_level=1, size=0.4), hue=0.55),
    dict(id="06_fouisseur", name="Hexapode fouisseur", note="trois paires courtes et griffues : creuse et grimpe, court moins vite",
         g=dict(legs=3, body=0.55, neck=0.08, tail=0.2, leglen=0.18, tail_level=1, size=0.35, claws=True), hue=0.05),
    dict(id="07_cuirasse", name="Octopode cuirassé", note="quatre paires portent la carapace sans trop ralentir, mais coûtent cher",
         g=dict(legs=4, body=0.72, neck=0.12, tail=0.3, leglen=0.3, tail_level=1, size=0.6, shell=True), hue=0.62),
    dict(id="08_grimpeur", name="Grimpeur à queue préhensile", note="petit et léger, longue queue de niveau 2 : tient aux branches",
         g=dict(legs=2, body=0.35, neck=0.25, tail=0.9, leglen=0.45, tail_level=2, size=0.15), hue=0.95),
    dict(id="09_nageur", name="Nageur ondulant", note="corps et queue longs, pattes courtes : ondule dans l'eau, sèche sur terre",
         g=dict(legs=2, body=0.75, neck=0.1, tail=0.85, leglen=0.22, tail_level=2, size=0.45), hue=0.47),
    dict(id="10_mille_pattes", name="Mille-pattes", note="tronc très long : la place pour quatre paires sans qu'elles se gênent",
         g=dict(legs=4, body=0.97, neck=0.05, tail=0.15, leglen=0.25, tail_level=1, size=0.25), hue=0.72),
]


# ---------------------------------------------------------------- geometry helpers
def new_mesh_object(name, bm, collection, material=None):
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    collection.objects.link(obj)
    if material:
        mesh.materials.append(material)
    return obj


def sphere_bm(center, radii, rotation=None, segments=24, rings=14):
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=segments, v_segments=rings, radius=1.0)
    m = Matrix.Diagonal((radii[0], radii[1], radii[2], 1.0))
    if rotation is not None:
        m = rotation.to_matrix().to_4x4() @ m
    m = Matrix.Translation(center) @ m
    bmesh.ops.transform(bm, matrix=m, verts=bm.verts)
    return bm


def tube_curve(name, points, radii, collection):
    """A swept tube along a smooth spline: per-point radius gives the taper (bevel of radius 1)."""
    curve = bpy.data.curves.new(name, "CURVE")
    curve.dimensions = "3D"
    curve.bevel_depth = 1.0
    curve.bevel_resolution = 6
    curve.resolution_u = 10
    curve.use_fill_caps = True
    spline = curve.splines.new("NURBS")
    spline.points.add(len(points) - 1)
    for point, co, radius in zip(spline.points, points, radii):
        point.co = (co[0], co[1], co[2], 1.0)
        point.radius = radius
    spline.order_u = min(4, len(points))
    spline.use_endpoint_u = True
    obj = bpy.data.objects.new(name, curve)
    collection.objects.link(obj)
    return obj


def to_mesh_copy(obj):
    depsgraph = bpy.context.evaluated_depsgraph_get()
    evaluated = obj.evaluated_get(depsgraph)
    mesh = bpy.data.meshes.new_from_object(evaluated)
    mesh.transform(obj.matrix_world)
    return mesh


def material(name, rgb, roughness=0.55):
    mat = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    mat.use_nodes = True
    bsdf = next((n for n in mat.node_tree.nodes if n.type == "BSDF_PRINCIPLED"), None)
    if bsdf is None:
        bsdf = mat.node_tree.nodes.new("ShaderNodeBsdfPrincipled")
        output = next((n for n in mat.node_tree.nodes if n.type == "OUTPUT_MATERIAL"), None) or mat.node_tree.nodes.new("ShaderNodeOutputMaterial")
        mat.node_tree.links.new(bsdf.outputs["BSDF"], output.inputs["Surface"])
    bsdf.inputs["Base Color"].default_value = (rgb[0], rgb[1], rgb[2], 1.0)
    bsdf.inputs["Roughness"].default_value = roughness
    if "Sheen Weight" in bsdf.inputs:
        bsdf.inputs["Sheen Weight"].default_value = 0.25
    return mat


def hsv(h, s, v):
    c = Color()
    c.hsv = (h % 1.0, s, v)
    return (c.r, c.g, c.b)


# ---------------------------------------------------------------- one creature
def build_creature(plan, collection, origin):
    g = plan["g"]
    b = body_plan(g)
    rb = raw_plan(g)
    scale = lerp(0.75, 1.45, g.get("size", 0.45))           # the renderer's size range
    r = 0.5 * rb["girth"]                                    # trunk radius in girths
    legless = rb["legs"] == 0
    body_rgb = hsv(plan["hue"], 0.62, 0.62)
    skin = material("BP_Skin_" + plan["id"], body_rgb)
    dark = material("BP_Dark_" + plan["id"], hsv(plan["hue"], 0.35, 0.42), 0.7)
    white = material("BP_EyeWhite", (0.95, 0.95, 0.93), 0.3)
    black = material("BP_Pupil", (0.02, 0.02, 0.025), 0.2)
    parts = []                                               # meshes merged into one continuous skin
    extras = []                                              # eyes, shell, claws: separate objects

    trunk, neck, tail, leg = rb["trunk"], rb["neck"], rb["tail"], rb["leg"]
    if legless:
        # The whole body lies on the ground and undulates sideways; the head is lifted a little.
        total = trunk + tail
        n = 28
        pts, rad = [], []
        for i in range(n + 1):
            s = i / n                                        # 0 tail tip .. 1 neck base
            x = -tail + s * total
            wave = 0.55 * math.sin(2.0 * math.pi * x / 2.6) * (0.4 + 0.6 * min(1.0, (total - (x + tail)) / total + 0.3))
            prof = r * (0.12 + 0.88 * min(1.0, (x + tail) / max(tail, 0.4))) if x < 0 else r * (1.0 - 0.1 * (x / trunk))
            pts.append(Vector((x * 0.82, wave, prof * 0.95)))
            rad.append(max(0.04, prof))
        neck_base = pts[-1]
        tip = neck_base + Vector((0.25 + neck * 0.9, 0.0, 0.25 + neck * 0.6))
        parts.append(tube_curve("trunk", pts + [tip], rad + [r * 0.7], collection))
        head_center = tip + Vector((T["head"] * 0.35, 0, 0.05))
        head_dir = Vector((1, 0, -0.1)).normalized()
        hip_z = r
    else:
        hip_z = leg + r * 0.85
        pitch = math.radians(28 if rb["biped"] else 0)
        axis = Vector((math.cos(pitch), 0, math.sin(pitch)))
        center = Vector((0, 0, hip_z + (trunk * 0.12 if rb["biped"] else 0)))
        back = center - axis * trunk * 0.5
        front = center + axis * trunk * 0.5
        # Spine: tail tip -> trunk -> neck base, one smooth swept tube.
        pts, rad = [], []
        if tail > 0:
            nt = 8
            for i in range(nt):
                s = i / nt                                   # 0 tail tip .. 1 tail root
                bend = math.radians(-18 + 30 * (1 - s)) if g.get("tail_level", 1) < 2 else math.radians(-25 + 75 * (1 - s) ** 1.5)
                d = tail * (1 - s)
                pts.append(back + Vector((-d * math.cos(bend) * 0.95, 0, d * math.sin(bend) * 0.6 - d * 0.12)))
                rad.append(max(0.035, r * (0.1 + 0.55 * s)))
        nt = 7
        for i in range(nt + 1):
            s = i / nt
            pts.append(back.lerp(front, s))
            rad.append(r * (0.72 + 0.28 * math.sin(math.pi * (0.15 + 0.7 * s))))
        raise_angle = math.radians(42 + 18 * min(1.0, neck / 2.0))
        ndir = Vector((math.cos(raise_angle), 0, math.sin(raise_angle)))
        neck_tip = front + ndir * max(neck, 0.15) + Vector((0.1, 0, 0))
        steps = max(2, int(neck / 0.35) + 1)
        for i in range(1, steps + 1):
            s = i / steps
            pts.append(front.lerp(neck_tip, s))
            rad.append(r * (0.62 - 0.22 * s) if neck > 0.3 else r * 0.65)
        parts.append(tube_curve("spine", pts, rad, collection))
        head_center = neck_tip + Vector((T["head"] * 0.32, 0, 0.02))
        head_dir = Vector((1, 0, -0.25)).normalized()

        # Legs: pairs spread along the trunk (a biped stands under its hips).
        p = rb["legs"]
        thick = 0.1 + 0.07 * math.sqrt(b["mass"] * 2.0 / p)     # heavier load per leg: thicker legs
        for k in range(p):
            u = 0.5 if p == 1 else 0.82 - 0.64 * k / (p - 1)
            hip = back.lerp(front, u if p > 1 else 0.42)
            for side in (1, -1):
                top = hip + Vector((0, side * r * 0.62, -r * 0.35))
                foot = Vector((top.x + 0.06, side * (r * 0.7 + 0.05 * leg), 0.06))
                knee = top.lerp(foot, 0.5) + Vector((0.12 * (1 if k % 2 == 0 else -1) * min(1, leg), side * 0.03, 0))
                parts.append(tube_curve("leg", [top, knee, foot], [thick * 1.15, thick * 0.9, thick * 0.75], collection))
                parts_foot = sphere_bm(foot + Vector((0.05, 0, -0.01)), (thick * 1.5, thick * 1.15, thick * 0.6))
                parts.append(new_mesh_object("foot", parts_foot, collection))
                if g.get("claws"):
                    for c in (-1, 0, 1):
                        cl = bmesh.new()
                        bmesh.ops.create_cone(cl, cap_ends=True, segments=8, radius1=0.035, radius2=0.0, depth=0.16)
                        rot = Matrix.Rotation(math.radians(80), 4, "Y")
                        bmesh.ops.transform(cl, matrix=Matrix.Translation(foot + Vector((thick * 1.4, c * thick * 0.7, -0.02))) @ rot, verts=cl.verts)
                        extras.append(new_mesh_object("claw", cl, collection, dark))

    # Head: an ellipsoid with a short snout.
    rot = head_dir.to_track_quat("X", "Z")
    hl = max(T["head"], r * 1.9)                             # the head is never thinner than the neck
    parts.append(new_mesh_object("head", sphere_bm(head_center, (hl * 0.55, hl * 0.42, hl * 0.4), rot), collection))
    parts.append(new_mesh_object("snout", sphere_bm(head_center + rot @ Vector((hl * 0.42, 0, -hl * 0.08)), (hl * 0.3, hl * 0.25, hl * 0.22), rot), collection))
    for side in (1, -1):
        eye_c = head_center + rot @ Vector((hl * 0.22, side * hl * 0.3, hl * 0.14))
        extras.append(new_mesh_object("eye", sphere_bm(eye_c, (0.1, 0.1, 0.1), None, 16, 10), collection, white))
        extras.append(new_mesh_object("pupil", sphere_bm(eye_c + rot @ Vector((0.05, side * 0.045, 0.01)), (0.06, 0.06, 0.065), None, 12, 8), collection, black))

    if g.get("shell") and not legless:
        dome = sphere_bm(Vector((0, 0, hip_z + r * 0.15)), (trunk * 0.55, r * 1.25, r * 1.0))
        bmesh.ops.delete(dome, geom=[v for v in dome.verts if v.co.z < hip_z - r * 0.1], context="VERTS")
        extras.append(new_mesh_object("shell", dome, collection, dark))

    # Merge the body parts into one continuous skin.
    bm = bmesh.new()
    for obj in parts:
        mesh = to_mesh_copy(obj)
        bm.from_mesh(mesh)
        bpy.data.meshes.remove(mesh)
        data = obj.data
        bpy.data.objects.remove(obj)
        if isinstance(data, bpy.types.Curve):
            bpy.data.curves.remove(data)
        elif isinstance(data, bpy.types.Mesh):
            bpy.data.meshes.remove(data)
    body = new_mesh_object("BP_" + plan["id"], bm, collection, skin)
    remesh = body.modifiers.new("Remesh", "REMESH")
    remesh.mode = "VOXEL"
    remesh.voxel_size = 0.035
    smooth = body.modifiers.new("Smooth", "CORRECTIVE_SMOOTH")
    smooth.factor = 0.6
    smooth.iterations = 6
    smooth.use_only_smooth = True
    mesh = to_mesh_copy(body)
    old = body.data
    body.modifiers.clear()
    body.data = mesh
    bpy.data.meshes.remove(old)
    mesh.materials.clear()
    mesh.materials.append(skin)
    mesh.shade_smooth()

    # Place the creature: scaled by its size gene, at its slot of the row.
    root = bpy.data.objects.new("BodyPlan_" + plan["id"], None)
    collection.objects.link(root)
    for obj in [body] + extras:
        obj.parent = root
    for obj in extras:
        obj.data.shade_smooth()
    root.scale = (scale, scale, scale)
    root.location = origin
    plan["plan"] = b
    plan["scale"] = scale
    return root


# ---------------------------------------------------------------- scene, lights, renders
def main():
    os.makedirs(OUT, exist_ok=True)
    scene = bpy.data.scenes.get("BodyPlans")
    if scene:
        for obj in list(scene.collection.all_objects):
            bpy.data.objects.remove(obj, do_unlink=True)
    else:
        scene = bpy.data.scenes.new("BodyPlans")
    collection = scene.collection

    world = bpy.data.worlds.get("BP_World") or bpy.data.worlds.new("BP_World")
    world.use_nodes = True
    nodes = world.node_tree.nodes
    bg = next((n for n in nodes if n.type == "BACKGROUND"), None)
    if bg is None:
        bg = nodes.new("ShaderNodeBackground")
        output = next((n for n in nodes if n.type == "OUTPUT_WORLD"), None) or nodes.new("ShaderNodeOutputWorld")
        world.node_tree.links.new(bg.outputs["Background"], output.inputs["Surface"])
    bg.inputs["Color"].default_value = (0.78, 0.86, 0.88, 1.0)
    bg.inputs["Strength"].default_value = 0.55
    scene.world = world

    sun_data = bpy.data.lights.new("BP_Sun", "SUN")
    sun_data.energy = 3.6
    sun_data.angle = math.radians(8)
    sun = bpy.data.objects.new("BP_Sun", sun_data)
    sun.rotation_euler = (math.radians(32), math.radians(-8), math.radians(-38))
    collection.objects.link(sun)

    ground_bm = bmesh.new()
    bmesh.ops.create_grid(ground_bm, x_segments=1, y_segments=1, size=200)
    ground = new_mesh_object("BP_Ground", ground_bm, collection, material("BP_Ground", (0.72, 0.84, 0.6), 0.9))
    ground.is_shadow_catcher = True

    roots = []
    for index, plan in enumerate(PLANS):
        roots.append(build_creature(plan, collection, Vector((index * 9.0, 0, 0))))
    bpy.context.view_layer.update()
    scene.view_layers[0].update()

    cam_data = bpy.data.cameras.new("BP_Camera")
    cam_data.type = "ORTHO"
    cam_data.ortho_scale = 11.5                # same scale for every tile: sizes compare
    cam = bpy.data.objects.new("BP_Camera", cam_data)
    collection.objects.link(cam)
    scene.camera = cam

    scene.render.engine = "CYCLES"
    scene.cycles.samples = SAMPLES
    scene.cycles.use_denoising = True
    scene.render.film_transparent = True
    scene.render.resolution_x = 1000
    scene.render.resolution_y = 600
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA"
    scene.view_settings.view_transform = "Standard"

    for index, (plan, root) in enumerate(zip(PLANS, roots)):
        for other in roots:
            hidden = other is not root
            other.hide_render = hidden
            for child in other.children:
                child.hide_render = hidden
        corners = [child.matrix_world @ Vector(c) for child in root.children for c in child.bound_box]
        low = Vector((min(c.x for c in corners), min(c.y for c in corners), 0.0))
        high = Vector((max(c.x for c in corners), max(c.y for c in corners), max(c.z for c in corners)))
        target = (low + high) * 0.5 + Vector((0, 0, 0.15))
        view = Vector((math.cos(math.radians(-58)) * math.cos(math.radians(16)), math.sin(math.radians(-58)) * math.cos(math.radians(16)), math.sin(math.radians(16))))
        cam.location = target + view * 30.0
        cam.rotation_euler = (-view).to_track_quat("-Z", "Y").to_euler()
        scene.render.filepath = os.path.join(OUT, plan["id"] + ".png")
        if RENDER and (ONLY is None or plan["id"] in ONLY):
            bpy.ops.render.render(write_still=True, scene=scene.name)
    for other in roots:
        other.hide_render = False
        for child in other.children:
            child.hide_render = False

    with open(os.path.join(OUT, "plans.json"), "w", encoding="utf-8") as f:
        json.dump([{k: v for k, v in plan.items()} for plan in PLANS], f, ensure_ascii=False, indent=1)
    return [plan["id"] for plan in PLANS]


result = {"rendered": main(), "out": OUT}
