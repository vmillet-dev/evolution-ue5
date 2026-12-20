# Evolution — creature pieces for the procedural skeleton, modelled by script in Blender (4.2+ / 5.x).
#
# The game assembles every animal from its body plan (EvoSkeleton::Build): beads along the spine, two-bone legs, a head.
# The pieces it draws, and the organs hung on its bones, are meshes; this file models the default ones and the gait rig:
#
#   collection "Export"   one object per piece, with custom properties read by creature_export.py:
#                         evo_slot     Segment | Limb | Head | Foot (skeleton pieces) or Part:<name> (an organ of the visual set)
#                         evo_visuals  visual sets that receive it ("Herbivore Carnivore": DA_Visuals_<name>)
#                         evo_extent   half size of the mesh box in Unreal units (50 50 50; organs drawn from their base: 50 50 100)
#                         evo_lods     0 for the small pieces drawn by the thousand (no automatic LODs in Unreal)
#   object "GaitRig"      armature walking on the spot, action "Walk": one cycle over frames 0..48 (see the doc)
#   collection "Preview"  a quadruped assembled from the pieces on a reference skeleton (bone names of the game)
#
# Conventions (Blender side, before export): X forward (snout, toes), Z up, Y left; a skeleton piece fills the box
# -0.5..0.5 m on every axis (limb: from its joint at -X to the next at +X); an organ drawn from its base stands on z = 0 up
# to z = 1 m inside -0.5..0.5 m in X and Y. Colour attribute "Col": R = skin (1, lineage colour) or keratin (0: hoof,
# claw, horn tip), G = occlusion (1 open, darker in the folds), B unused.
#
# Run (builds a fresh file, renders the previews to Saved/CreaturePieces and saves Tools/Art/Blender/creatures.blend):
#   blender --background --factory-startup --python Tools/Art/Blender/creature_pieces.py
# Through the Blender Lab MCP add-on (exec of this file) it builds the scene "Creatures" next to the open ones and
# writes it with its data to creatures.blend. Then export: creature_export.py (docs: Docs/Art/CREATURES.md).

import bpy, bmesh, math, os, random
import numpy as np
from mathutils import Vector, Matrix
from mathutils.bvhtree import BVHTree

try:
    _HERE = os.path.dirname(os.path.abspath(__file__))
    ROOT = os.path.abspath(os.path.join(_HERE, "..", "..", ".."))
except NameError:
    ROOT = os.environ.get("EVO_ROOT", r"C:\dev\evolution")
PREVIEWS = os.path.join(ROOT, "Saved", "CreaturePieces")
BLEND = os.path.join(ROOT, "Tools", "Art", "Blender", "creatures.blend")
RENDER = globals().get("CP_RENDER", True)
ONLY = globals().get("CP_ONLY", None)      # list of piece names to build (None: all)

BOTH = "Herbivore Carnivore"
SPHERE = (50, 50, 50)
CONE = (50, 50, 100)


# ---------------------------------------------------------------- scene
def fresh_scene():
    if bpy.app.background:
        bpy.ops.wm.read_factory_settings(use_empty=True)
        scene = bpy.context.scene
        scene.name = "Creatures"
    else:
        old = bpy.data.scenes.get("Creatures")
        if old:
            for ob in list(old.objects):
                bpy.data.objects.remove(ob, do_unlink=True)
            for col in list(old.collection.children_recursive):
                bpy.data.collections.remove(col)
            bpy.data.scenes.remove(old)
        scene = bpy.data.scenes.new("Creatures")
        bpy.context.window.scene = scene
    scene.unit_settings.system = 'METRIC'
    return scene


def collection(scene, name):
    col = bpy.data.collections.new(name)
    scene.collection.children.link(col)
    return col


# ---------------------------------------------------------------- mesh helpers
def evaluated_copy(obj, name):
    """A new mesh with the object's modifiers (or metaball tessellation) applied."""
    dg = bpy.context.evaluated_depsgraph_get()
    dg.update()
    return bpy.data.meshes.new_from_object(obj.evaluated_get(dg), preserve_all_data_layers=True, depsgraph=dg)


def metaball_mesh(scene, name, elements, resolution=0.025):
    """elements: (kind, (x, y, z), radius, (sx, sy, sz), negative, stiffness)."""
    mb = bpy.data.metaballs.new("MB_" + name)
    mb.resolution = resolution
    mb.render_resolution = resolution
    mb.threshold = 0.6
    for kind, co, radius, size, negative, stiffness in elements:
        el = mb.elements.new(type=kind)
        el.co = co
        el.radius = radius
        if kind in ('ELLIPSOID', 'CAPSULE', 'PLANE', 'CUBE'):
            el.size_x, el.size_y, el.size_z = size
        el.use_negative = negative
        el.stiffness = stiffness
    obj = bpy.data.objects.new("MB_" + name, mb)
    scene.collection.objects.link(obj)
    me = evaluated_copy(obj, name)
    bpy.data.objects.remove(obj, do_unlink=True)
    bpy.data.metaballs.remove(mb)
    return me


def ball(co, r, neg=False, stiff=2.0):
    return ('BALL', co, r, (1, 1, 1), neg, stiff)


def ellipsoid(co, r, size, neg=False, stiff=2.0):
    return ('ELLIPSOID', co, r, size, neg, stiff)


def capsule(co, r, length, neg=False, stiff=2.0):
    return ('CAPSULE', co, r, (length, 1, 1), neg, stiff)


def with_modifiers(scene, me, setup):
    """A copy of the mesh with the modifiers that setup(obj) adds applied (the input mesh is kept)."""
    obj = bpy.data.objects.new("tmp_" + me.name, me)
    scene.collection.objects.link(obj)
    setup(obj)
    out = evaluated_copy(obj, me.name)
    bpy.data.objects.remove(obj, do_unlink=True)
    return out


def process(scene, me, voxel=None, smooth=0, faces=None):
    """Voxel remesh (even topology), smoothing and decimation to about `faces` triangles. Consumes `me`."""
    def remesh(obj):
        if voxel:
            m = obj.modifiers.new("Remesh", 'REMESH')
            m.mode = 'VOXEL'
            m.voxel_size = voxel
            m.adaptivity = 0.0
        if smooth:
            m = obj.modifiers.new("Smooth", 'SMOOTH')
            m.factor = 0.5
            m.iterations = smooth
    out = with_modifiers(scene, me, remesh)
    bpy.data.meshes.remove(me)
    tris = sum(len(p.vertices) - 2 for p in out.polygons)
    if faces and tris > faces:
        def decimate(obj):
            m = obj.modifiers.new("Decimate", 'DECIMATE')
            m.ratio = faces / tris
            m.use_collapse_triangulate = True
        out2 = with_modifiers(scene, out, decimate)
        bpy.data.meshes.remove(out)
        out = out2
    return out


def tube(name, center, radius, rings, sides, flat=1.0, close=True):
    """A tube along center(s) (s in 0..1) with radius(s, angle); flat squeezes Y. Ends closed by a fan."""
    bm = bmesh.new()
    loops = []
    prev_t = None
    for i in range(rings + 1):
        s = i / rings
        c = Vector(center(s))
        c2 = Vector(center(min(1.0, s + 1e-3))) if s < 1 else c
        c1 = Vector(center(max(0.0, s - 1e-3))) if s > 0 else c
        t = (c2 - c1).normalized()
        # Parallel transport of the frame (no twist): start with Y as the side axis.
        if prev_t is None:
            side = Vector((0, 1, 0)) if abs(t.y) < 0.9 else Vector((1, 0, 0))
            side = side - t * side.dot(t)
        else:
            side = prev_side - t * prev_side.dot(t)
        side.normalize()
        up = t.cross(side).normalized()
        prev_t, prev_side = t, side
        loop = []
        for j in range(sides):
            a = 2 * math.pi * j / sides
            r = radius(s, a)
            p = c + side * (math.sin(a) * r * flat) + up * (math.cos(a) * r)
            loop.append(bm.verts.new(p))
        loops.append(loop)
    for i in range(rings):
        for j in range(sides):
            a, b = loops[i][j], loops[i][(j + 1) % sides]
            c, d = loops[i + 1][(j + 1) % sides], loops[i + 1][j]
            bm.faces.new((a, b, c, d))
    if close:
        for loop, flip in ((loops[0], True), (loops[-1], False)):
            cen = bm.verts.new(sum((v.co for v in loop), Vector()) / len(loop))
            for j in range(sides):
                v1, v2 = loop[j], loop[(j + 1) % sides]
                bm.faces.new((cen, v2, v1) if flip else (cen, v1, v2))
    # Rings of radius 0 (closed ends) collapse onto their centre: weld them, or the end shows a hole.
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
    bmesh.ops.dissolve_degenerate(bm, edges=bm.edges, dist=1e-6)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    return me


def fit_box(me, lo=(-0.5, -0.5, -0.5), hi=(0.5, 0.5, 0.5), axes="xyz"):
    """Stretches the mesh so its bounds match the box on the given axes (the size convention of the game)."""
    xs = [v.co for v in me.vertices]
    for k, axis in enumerate("xyz"):
        if axis not in axes:
            continue
        a = min(p[k] for p in xs)
        b = max(p[k] for p in xs)
        scale = (hi[k] - lo[k]) / max(b - a, 1e-6)
        for v in me.vertices:
            v.co[k] = lo[k] + (v.co[k] - a) * scale


def paint(me, skin=lambda p: 1.0, ao=True, ao_distance=0.25, rays=24):
    """Colour attribute Col: R skin / keratin, G occlusion by ray casts over the hemisphere of each vertex."""
    attr = me.color_attributes.get("Col") or me.color_attributes.new("Col", 'FLOAT_COLOR', 'POINT')
    occlusion = [1.0] * len(me.vertices)
    if ao:
        bm = bmesh.new()
        bm.from_mesh(me)
        tree = BVHTree.FromBMesh(bm)
        bm.free()
        rng = random.Random(7)
        dirs = []
        for _ in range(rays):
            z = rng.random()
            phi = rng.random() * 2 * math.pi
            r = math.sqrt(1 - z * z)
            dirs.append(Vector((r * math.cos(phi), r * math.sin(phi), z)))
        me.calc_loop_triangles()
        normals = [v.normal.copy() for v in me.vertices]
        for i, v in enumerate(me.vertices):
            n = normals[i]
            basis = n.to_track_quat('Z', 'Y').to_matrix()
            hits = 0
            for d in dirs:
                w = basis @ d
                loc, _, _, dist = tree.ray_cast(v.co + n * 0.004, w, ao_distance)
                if loc is not None:
                    hits += 1.0 - dist / ao_distance
            occlusion[i] = max(0.35, 1.0 - 1.4 * hits / rays)
    for i, v in enumerate(me.vertices):
        attr.data[i].color = (max(0.0, min(1.0, skin(v.co))), occlusion[i], 0.0, 1.0)


def finish(scene, col, me, name, slot, visuals=BOTH, extent=SPHERE, loc=(0, 0, 0), lods=True):
    for p in me.polygons:
        p.use_smooth = True
    obj = bpy.data.objects.new(name, me)
    col.objects.link(obj)
    obj.location = loc
    obj["evo_slot"] = slot
    obj["evo_visuals"] = visuals
    obj["evo_extent"] = " ".join(str(e) for e in extent)
    obj["evo_lods"] = 1 if lods else 0
    obj.data.materials.append(skin_material())
    return obj


_MAT = {}


def socket(sockets, identifier):
    return next(x for x in sockets if x.identifier == identifier)


def skin_material():
    """Preview material: vertex skin mask and occlusion over a neutral lineage colour (the game uses M_CreatureSkin)."""
    if "skin" in _MAT:
        return _MAT["skin"]
    mat = bpy.data.materials.new("CreatureSkin")
    if bpy.app.version < (5, 0, 0):
        mat.use_nodes = True
    nodes, links = mat.node_tree.nodes, mat.node_tree.links
    bsdf = next((n for n in nodes if n.type == 'BSDF_PRINCIPLED'), None)
    if bsdf is None:
        bsdf = nodes.new("ShaderNodeBsdfPrincipled")
        output = next((n for n in nodes if n.type == "OUTPUT_MATERIAL"), None) or nodes.new("ShaderNodeOutputMaterial")
        links.new(bsdf.outputs["BSDF"], output.inputs["Surface"])
    attr = nodes.new('ShaderNodeVertexColor')
    attr.layer_name = "Col"
    sep = nodes.new('ShaderNodeSeparateColor')
    mix = nodes.new('ShaderNodeMix')
    mix.data_type = 'RGBA'
    socket(mix.inputs, "A_Color").default_value = (0.16, 0.12, 0.09, 1)      # keratin
    socket(mix.inputs, "B_Color").default_value = (0.72, 0.6, 0.42, 1)       # lineage colour
    occ = nodes.new('ShaderNodeMix')
    occ.data_type = 'RGBA'
    occ.blend_type = 'MULTIPLY'
    socket(occ.inputs, "Factor_Float").default_value = 1.0
    links.new(attr.outputs[0], sep.inputs[0])
    links.new(sep.outputs[0], socket(mix.inputs, "Factor_Float"))
    links.new(socket(mix.outputs, "Result_Color"), socket(occ.inputs, "A_Color"))
    gray = nodes.new('ShaderNodeCombineColor')
    links.new(sep.outputs[1], gray.inputs[0])
    links.new(sep.outputs[1], gray.inputs[1])
    links.new(sep.outputs[1], gray.inputs[2])
    links.new(gray.outputs[0], socket(occ.inputs, "B_Color"))
    links.new(socket(occ.outputs, "Result_Color"), bsdf.inputs['Base Color'])
    bsdf.inputs['Roughness'].default_value = 0.6
    _MAT["skin"] = mat
    return mat


def smoothstep(a, b, x):
    t = max(0.0, min(1.0, (x - a) / (b - a)))
    return t * t * (3 - 2 * t)


# ---------------------------------------------------------------- signed distance shapes (numpy)
# Organic pieces are smooth unions of ellipsoids and capsules, carved by smooth differences, meshed by casting a ray from a
# centre through every vertex of a dense icosphere (the outermost crossing): clean topology, no floating blobs.
def _rot(yaw=0.0, pitch=0.0):
    cy, sy, cp, sp = math.cos(yaw), math.sin(yaw), math.cos(pitch), math.sin(pitch)
    rz = np.array([[cy, -sy, 0], [sy, cy, 0], [0, 0, 1]])
    ry = np.array([[cp, 0, sp], [0, 1, 0], [-sp, 0, cp]])
    return rz @ ry


def E(c, r, pitch=0.0, yaw=0.0):
    """Ellipsoid centre c, radii r, tilted by pitch (about Y, positive: front down) and yaw."""
    c, r, m = np.array(c, float), np.array(r, float), _rot(yaw, pitch).T
    def d(p):
        q = (p - c) @ m.T
        k0 = np.linalg.norm(q / r, axis=1)
        k1 = np.linalg.norm(q / (r * r), axis=1)
        return k0 * (k0 - 1.0) / np.maximum(k1, 1e-9)
    return d


def C(a, b, r):
    """Capsule from a to b; r may be a pair (radius at a, at b)."""
    a, b = np.array(a, float), np.array(b, float)
    ra, rb = (r, r) if not isinstance(r, tuple) else r
    ab = b - a
    def d(p):
        t = np.clip(((p - a) @ ab) / (ab @ ab), 0.0, 1.0)
        return np.linalg.norm(p - (a + t[:, None] * ab), axis=1) - (ra + (rb - ra) * t)
    return d


def U(k, *shapes):
    """Smooth union (polynomial smooth min of width k)."""
    def d(p):
        out = shapes[0](p)
        for sh in shapes[1:]:
            b = sh(p)
            h = np.maximum(k - np.abs(out - b), 0.0) / k
            out = np.minimum(out, b) - h * h * k * 0.25
        return out
    return d


def S(k, base, *cuts):
    """Smooth difference: base minus the cuts."""
    def d(p):
        out = base(p)
        for sh in cuts:
            b = -sh(p)
            h = np.maximum(k - np.abs(out - b), 0.0) / k
            out = np.maximum(out, b) + h * h * k * 0.25
        return out
    return d


def floor_at(z, base, k=0.03):
    """Cuts everything below z with a softened edge (flat soles)."""
    return S(k, base, lambda p: p[:, 2] - z)


def sdf_mesh(name, sdf, center=(0, 0, 0), subdivisions=6, reach=1.2):
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=subdivisions, radius=1.0)
    dirs = np.array([v.co[:] for v in bm.verts])
    dirs /= np.linalg.norm(dirs, axis=1)[:, None]
    c = np.array(center, float)
    t = np.full(len(dirs), reach)
    for _ in range(90):                       # march in from outside
        d = sdf(c + dirs * t[:, None])
        step = np.where(d > 0.0005, np.maximum(d * 0.8, 0.002), 0.0)
        t = np.maximum(t - step, 0.0)
        if not step.any():
            break
    lo, hi = np.maximum(t - 0.01, 0.0), t + 0.01   # refine the crossing
    for _ in range(12):
        mid = 0.5 * (lo + hi)
        inside = sdf(c + dirs * mid[:, None]) < 0
        hi = np.where(inside, hi, mid)
        lo = np.where(inside, mid, lo)
    pts = c + dirs * (0.5 * (lo + hi))[:, None]
    for v, q in zip(bm.verts, pts):
        v.co = q
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    return me


# ---------------------------------------------------------------- skeleton pieces
def build_segment(scene, col):
    """Body bead: round section, flat-sided profile along X (|x|^4), so overlapping beads leave no rings."""
    def center(s):
        return (-0.5 + s, 0, 0)

    def radius(s, a):
        t = abs(2 * s - 1)
        return 0.5 * max(0.0, 1 - t ** 4) ** 0.25
    rings = 12
    # Rings packed towards the ends where the profile turns.
    me = tube("CreatureSegment", lambda s: center(0.5 - 0.5 * math.cos(math.pi * s)), lambda s, a: radius(0.5 - 0.5 * math.cos(math.pi * s), a), rings, 14, close=True)
    paint(me, ao=False)
    return finish(scene, col, me, "CreatureSegment", "Segment", lods=False)


def build_limb(scene, col):
    """Limb bone from its joint (-X, radius 0.5) to the next (+X): muscle swell in the upper third, slim lower end."""
    def radius(s, a):
        base = 0.5 * (1 - 0.42 * s) * (1 + 0.1 * math.sin(math.pi * min(1.0, s * 1.6)))
        # Front of the limb a little rounder than the back (a = 0 is up, the tendon side).
        base *= 1 + 0.04 * math.cos(a)
        cap = max(0.0, 1 - abs(2 * s - 1) ** 6) ** (1 / 6)
        return base * max(cap, 0.0)
    me = tube("CreatureLimb", lambda s: (-0.5 + (0.5 - 0.5 * math.cos(math.pi * s)), 0, 0), lambda s, a: radius(0.5 - 0.5 * math.cos(math.pi * s), a), 16, 12)
    fit_box(me, axes="x")
    paint(me, ao=False)
    return finish(scene, col, me, "CreatureLimb", "Limb", lods=False)


def build_hoof(scene, col):
    """Herbivore foot: pastern flaring into a two-toed hoof with a flat sole (keratin below the coronet)."""
    shape = U(0.1,
              C((-0.06, 0, 0.55), (0.02, 0, 0.02), (0.2, 0.17)),       # pastern
              E((0.08, 0, -0.2), (0.34, 0.31, 0.24)))                    # hoof
    shape = S(0.03, floor_at(-0.36, shape), E((0.42, 0, -0.2), (0.16, 0.025, 0.24)))   # cleft between the toes
    me = sdf_mesh("CreatureHoof", shape, center=(0.03, 0, 0.0))
    me = process(scene, me, smooth=1, faces=800)
    fit_box(me)
    paint(me, skin=lambda p: smoothstep(-0.1, 0.02, p.z))
    return finish(scene, col, me, "CreatureHoof", "Foot", visuals="Herbivore")


def build_paw(scene, col):
    """Carnivore foot: round pad under the wrist, four toes and dark claw tips."""
    parts = [E((-0.1, 0, 0.0), (0.36, 0.33, 0.22)), C((-0.16, 0, 0.12), (-0.22, 0, 0.6), (0.24, 0.2))]
    for y, x in ((-0.26, 0.2), (-0.09, 0.28), (0.09, 0.28), (0.26, 0.2)):
        parts.append(E((x, y, -0.13), (0.15, 0.1, 0.11)))
        parts.append(E((x + 0.15, y, -0.15), (0.09, 0.035, 0.05), pitch=0.5))
    shape = floor_at(-0.24, U(0.05, *parts))
    me = sdf_mesh("CreaturePaw", shape, center=(-0.02, 0, 0.0))
    me = process(scene, me, smooth=1, faces=1000)
    fit_box(me)
    paint(me, skin=lambda p: 1.0 - smoothstep(0.36, 0.44, p.x))
    return finish(scene, col, me, "CreaturePaw", "Foot", visuals="Carnivore")


def build_head_grazer(scene, col):
    """Herbivore head: rounded cranium, long muzzle tilted down to a soft nose, cheeks, brows, nostrils, mouth line."""
    shape = U(0.09,
              E((-0.18, 0, 0.06), (0.3, 0.27, 0.26)),                 # cranium
              E((0.17, 0, -0.06), (0.33, 0.165, 0.17), pitch=0.2),    # muzzle
              E((0.42, 0, -0.12), (0.1, 0.13, 0.11)),                  # nose pad
              E((-0.03, 0, -0.14), (0.27, 0.2, 0.13)),                 # jaw
              E((-0.06, 0.13, -0.06), (0.15, 0.1, 0.12)),              # cheeks
              E((-0.06, -0.13, -0.06), (0.15, 0.1, 0.12)))
    shape = U(0.05, shape, E((0.02, 0.15, 0.13), (0.12, 0.08, 0.06)), E((0.02, -0.15, 0.13), (0.12, 0.08, 0.06)))   # brows
    shape = S(0.02, shape,
              E((0.52, 0.06, -0.06), (0.03, 0.022, 0.03)), E((0.52, -0.06, -0.06), (0.03, 0.022, 0.03)),        # nostrils
              E((0.4, 0, -0.205), (0.2, 0.22, 0.011), pitch=0.12),                                               # mouth
              E((0.05, 0.25, 0.06), (0.07, 0.05, 0.055)), E((0.05, -0.25, 0.06), (0.07, 0.05, 0.055)))          # eye sockets
    me = sdf_mesh("CreatureHeadGrazer", shape, center=(0.0, 0, -0.02))
    me = process(scene, me, smooth=1, faces=2400)
    fit_box(me)
    paint(me, skin=lambda p: 1.0 - 0.55 * smoothstep(0.42, 0.5, p.x), ao_distance=0.3)
    return finish(scene, col, me, "CreatureHeadGrazer", "Head", visuals="Herbivore")


def build_head_hunter(scene, col):
    """Carnivore head: broad skull, short deep muzzle, jaw muscles, brow ridges, dark nose."""
    shape = U(0.09,
              E((-0.14, 0, 0.05), (0.32, 0.3, 0.27)),                  # skull
              E((0.19, 0, -0.04), (0.27, 0.18, 0.15), pitch=0.1),      # muzzle
              E((0.42, 0, -0.01), (0.07, 0.09, 0.06)),                 # nose
              E((-0.06, 0.17, -0.08), (0.18, 0.12, 0.15)),             # jaw muscles
              E((-0.06, -0.17, -0.08), (0.18, 0.12, 0.15)),
              E((0.14, 0, -0.17), (0.3, 0.15, 0.085)))                 # lower jaw
    shape = U(0.05, shape, E((0.08, 0.15, 0.14), (0.13, 0.09, 0.06)), E((0.08, -0.15, 0.14), (0.13, 0.09, 0.06)))   # brows
    shape = S(0.02, shape,
              E((0.47, 0.04, 0.01), (0.025, 0.02, 0.022)), E((0.47, -0.04, 0.01), (0.025, 0.02, 0.022)),
              E((0.3, 0, -0.12), (0.26, 0.26, 0.011), pitch=0.05),
              E((0.1, 0.27, 0.06), (0.07, 0.05, 0.055)), E((0.1, -0.27, 0.06), (0.07, 0.05, 0.055)))
    me = sdf_mesh("CreatureHeadHunter", shape, center=(0.0, 0, -0.02))
    me = process(scene, me, smooth=1, faces=2400)
    fit_box(me)
    paint(me, skin=lambda p: 1.0 - 0.8 * smoothstep(0.38, 0.46, p.x) * smoothstep(-0.15, -0.05, p.z), ao_distance=0.3)
    return finish(scene, col, me, "CreatureHeadHunter", "Head", visuals="Carnivore")


# ---------------------------------------------------------------- organs (drawn from their base unless noted)
def build_horn(scene, col):
    """Horn curving back and out from its base, ringed near the skull; pale base, dark tip."""
    def center(s):
        return (-0.38 * s * s, 0.0, 0.98 * s)

    def radius(s, a):
        r = 0.48 * (1 - s) ** 0.85 + 0.012
        return r * (1 + 0.06 * math.sin(s * 46) * (1 - s) ** 2)
    me = tube("CreatureHorn", center, radius, 28, 12)
    fit_box(me, lo=(-0.5, -0.5, 0.0), hi=(0.5, 0.5, 1.0), axes="z")
    paint(me, skin=lambda p: 0.7 * (1 - smoothstep(0.15, 0.8, p.z)), ao=False)
    return finish(scene, col, me, "CreatureHorn", "Part:Horns", extent=CONE)


def build_claw(scene, col):
    """Hooked claw: flattened sides, bending forward to a sharp point."""
    def center(s):
        return (0.42 * s ** 1.6, 0.0, 0.95 * math.sin(s * 1.35) / math.sin(1.35))

    def radius(s, a):
        return 0.5 * (1 - s) ** 0.9 + 0.01
    me = tube("CreatureClaw", center, radius, 22, 10, flat=0.7)
    fit_box(me, lo=(-0.5, -0.5, 0.0), hi=(0.5, 0.5, 1.0), axes="z")
    paint(me, skin=lambda p: 0.0, ao=False)
    return finish(scene, col, me, "CreatureClaw", "Part:Claws", extent=CONE)


def build_ear(scene, col):
    """Leaf-shaped ear cupped towards the front, thick at the base."""
    bm = bmesh.new()
    rows, cols = 14, 10
    grid = []
    for i in range(rows + 1):
        s = i / rows
        width = 0.5 * math.sin(math.pi * min(1.0, 0.12 + 0.88 * s) ** 0.85) * (1 - 0.15 * s)
        row = []
        for j in range(cols + 1):
            u = j / cols * 2 - 1
            x = -0.22 * (1 - u * u) * math.sin(math.pi * s) ** 0.6       # cup
            row.append((x, u * width, s))
        grid.append(row)
    thickness = lambda s: 0.1 * (1 - 0.7 * s) + 0.02
    front = [[bm.verts.new(Vector(p) + Vector((thickness(p[2]) * 0.5, 0, 0))) for p in row] for row in grid]
    back = [[bm.verts.new(Vector(p) - Vector((thickness(p[2]) * 0.5, 0, 0))) for p in row] for row in grid]
    for i in range(rows):
        for j in range(cols):
            bm.faces.new((front[i][j], front[i][j + 1], front[i + 1][j + 1], front[i + 1][j]))
            bm.faces.new((back[i][j], back[i + 1][j], back[i + 1][j + 1], back[i][j + 1]))
    for i in range(rows):
        for j in (0, cols):
            bm.faces.new((front[i][j], front[i + 1][j], back[i + 1][j], back[i][j]))
    for j in range(cols):
        bm.faces.new((front[0][j], back[0][j], back[0][j + 1], front[0][j + 1]))
        bm.faces.new((front[rows][j], front[rows][j + 1], back[rows][j + 1], back[rows][j]))
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new("CreatureEar")
    bm.to_mesh(me)
    bm.free()
    me2 = with_modifiers(scene, me, lambda obj: setattr(obj.modifiers.new("Sub", 'SUBSURF'), "levels", 1))
    bpy.data.meshes.remove(me)
    fit_box(me2, lo=(-0.5, -0.5, 0.0), hi=(0.5, 0.5, 1.0), axes="yz")
    paint(me2, skin=lambda p: 1.0, ao_distance=0.3)
    return finish(scene, col, me2, "CreatureEar", "Part:Ear", extent=CONE)


def build_antenna(scene, col):
    """Sensor stalk bending forward, ending in a club."""
    def center(s):
        return (0.3 * s * s, 0.0, s)

    def radius(s, a):
        stalk = 0.28 * (1 - 0.4 * s) * (1 - smoothstep(0.6, 0.8, s))
        club = 0.5 * math.sqrt(max(0.0, 1.0 - ((s - 0.8) / 0.2) ** 2)) if s > 0.6 else 0.0
        return max(stalk, club, 0.0)
    ease = lambda u: math.sin(u * math.pi / 2)        # rings packed towards the round club
    me = tube("CreatureAntenna", lambda u: center(ease(u)), lambda u, a: radius(ease(u), a), 36, 10)
    fit_box(me, lo=(-0.5, -0.5, 0.0), hi=(0.5, 0.5, 1.0), axes="z")
    paint(me, skin=lambda p: 1.0, ao=False)
    return finish(scene, col, me, "CreatureAntenna", "Part:Sensors", extent=CONE)


def build_shell(scene, col):
    """Domed shell: scutes separated by grooves (Voronoi cells on the dome), a rim, tucked underside."""
    centers = [np.array((0, 0, 1.0))]
    for ring, count, lat in ((1, 6, 0.6), (2, 10, 0.22)):
        for k in range(count):
            a = 2 * math.pi * (k + 0.5 * ring) / count
            v = np.array((math.cos(a) * math.cos(lat * math.pi / 2), math.sin(a) * math.cos(lat * math.pi / 2), math.sin(lat * math.pi / 2)))
            centers.append(v / np.linalg.norm(v))
    centers = np.array(centers)
    dome = E((0, 0, 0), (0.5, 0.46, 0.32))
    def shape(p):
        d = dome(p)
        n = p / np.maximum(np.linalg.norm(p, axis=1)[:, None], 1e-9)
        dist = np.sort(np.linalg.norm(n[:, None, :] - centers[None, :, :], axis=2), axis=1)
        edge = dist[:, 1] - dist[:, 0]
        groove = 0.016 * (1 - np.clip(edge / 0.1, 0, 1)) ** 2 * (n[:, 2] > -0.05)
        rim = -0.02 * np.exp(-((n[:, 2] + 0.02) / 0.06) ** 2)
        tuck = np.where(n[:, 2] < -0.08, 0.1 * (-n[:, 2] - 0.08), 0.0)
        return d + groove + rim + tuck
    me = sdf_mesh("CreatureShell", shape)
    me = process(scene, me, smooth=1, faces=2600)
    fit_box(me)
    paint(me, skin=lambda p: 1.0, ao_distance=0.1)
    return finish(scene, col, me, "CreatureShell", "Part:Shell")


def build_fin(scene, col):
    """Fin blade in the XZ plane (Z from root to tip), swept back, thin rays, thick at the root."""
    bm = bmesh.new()
    rows, cols = 16, 12
    top, bottom = [], []
    for i in range(rows + 1):
        s = i / rows
        chord = 0.95 * (1 - s) ** 0.6 * (0.4 + 0.6 * math.sin(math.pi * (0.25 + 0.75 * s)))
        sweep = -0.3 * s * s
        rt, rb = [], []
        for j in range(cols + 1):
            u = j / cols
            x = sweep + (0.5 - u) * chord * 0.9
            thick = 0.5 * (1 - s) ** 1.5 * (4 * u * (1 - u)) ** 0.5 + 0.015
            ray = 0.2 * thick * (0.5 + 0.5 * math.cos(u * 6 * math.pi)) * smoothstep(0.0, 0.15, s) * math.sin(math.pi * u)
            z = -0.5 + s
            rt.append(bm.verts.new((x, thick + ray, z)))
            rb.append(bm.verts.new((x, -thick - ray, z)))
        top.append(rt)
        bottom.append(rb)
    for i in range(rows):
        for j in range(cols):
            bm.faces.new((top[i][j], top[i + 1][j], top[i + 1][j + 1], top[i][j + 1]))
            bm.faces.new((bottom[i][j], bottom[i][j + 1], bottom[i + 1][j + 1], bottom[i + 1][j]))
    for i in range(rows):
        for j in (0, cols):
            bm.faces.new((top[i][j], bottom[i][j], bottom[i + 1][j], top[i + 1][j]))
    for j in range(cols):
        bm.faces.new((top[0][j], top[0][j + 1], bottom[0][j + 1], bottom[0][j]))
        bm.faces.new((top[rows][j], bottom[rows][j], bottom[rows][j + 1], top[rows][j + 1]))
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-4)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new("CreatureFin")
    bm.to_mesh(me)
    bm.free()
    fit_box(me)
    paint(me, skin=lambda p: 1.0, ao=False)
    return finish(scene, col, me, "CreatureFin", "Part:Fins")


def build_plate(scene, col):
    """Dorsal plate: a pointed leaf of bone standing on its base, thin across."""
    bm = bmesh.new()
    rows, cols = 12, 10
    left, right = [], []
    for i in range(rows + 1):
        s = i / rows
        width = 0.5 * math.sin(math.pi * (0.2 + 0.8 * s)) ** 0.7 * (1 - s) ** 0.35
        rl, rr = [], []
        for j in range(cols + 1):
            u = j / cols * 2 - 1
            x = u * width - 0.12 * s * s
            thick = 0.5 * (1 - s) ** 1.2 * (1 - u * u) ** 0.5 + 0.02
            rl.append(bm.verts.new((x, thick, s)))
            rr.append(bm.verts.new((x, -thick, s)))
        left.append(rl)
        right.append(rr)
    for i in range(rows):
        for j in range(cols):
            bm.faces.new((left[i][j], left[i][j + 1], left[i + 1][j + 1], left[i + 1][j]))
            bm.faces.new((right[i][j], right[i + 1][j], right[i + 1][j + 1], right[i][j + 1]))
    for i in range(rows):
        for j in (0, cols):
            bm.faces.new((left[i][j], left[i + 1][j], right[i + 1][j], right[i][j]))
    for j in range(cols):
        bm.faces.new((left[0][j], right[0][j], right[0][j + 1], left[0][j + 1]))
        bm.faces.new((left[rows][j], left[rows][j + 1], right[rows][j + 1], right[rows][j]))
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-4)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new("CreaturePlate")
    bm.to_mesh(me)
    bm.free()
    fit_box(me, lo=(-0.5, -0.5, 0.0), hi=(0.5, 0.5, 1.0), axes="xz")
    paint(me, skin=lambda p: 1.0 - 0.6 * smoothstep(0.4, 1.0, p.z), ao=False)
    return finish(scene, col, me, "CreaturePlate", "Part:Plates", extent=CONE)


BUILDERS = [
    ("CreatureSegment", build_segment), ("CreatureLimb", build_limb), ("CreatureHoof", build_hoof), ("CreaturePaw", build_paw),
    ("CreatureHeadGrazer", build_head_grazer), ("CreatureHeadHunter", build_head_hunter), ("CreatureHorn", build_horn),
    ("CreatureClaw", build_claw), ("CreatureEar", build_ear), ("CreatureAntenna", build_antenna), ("CreatureShell", build_shell),
    ("CreatureFin", build_fin), ("CreaturePlate", build_plate),
]


# ---------------------------------------------------------------- gait rig
# Mirror of the built-in gait of EvoSkeleton::Build (FEvoSkeletonLook defaults): change both together.
GAIT = dict(stance=0.6, stride=0.9, step_height=0.22, bob=0.03, tail_swing=0.35, frames=48)


def default_curves(c):
    """Values of the built-in gait at cycle c (0..1): foot forward (strides), lift (leg lengths), bob (leg lengths),
    roll and head pitch (degrees), tail yaw (in TailSwing units)."""
    s = GAIT["stance"]
    if c < s:
        forward, lift = 0.5 - c / s, 0.0
    else:
        f = (c - s) / (1 - s)
        forward = -0.5 + f * f * (3 - 2 * f)
        lift = GAIT["step_height"] * math.sin(math.pi * f)
    bob = GAIT["bob"] * abs(math.sin(4 * math.pi * c))
    roll = 0.0
    pitch = -2.0 * math.sin(4 * math.pi * c + 0.6)     # head nods twice per cycle, against the bob
    tail = math.sin(2 * math.pi * c)
    return forward, lift, bob, roll, pitch, tail


def build_gait_rig(scene, col):
    """Armature walking on the spot: trunk (bob, roll), head (pitch), tail (yaw), one leg (two bones) whose foot follows
    the bone 'foot' (forward / lift). Legs: 1 m; stride and tail swing are custom properties of the rig."""
    arm = bpy.data.armatures.new("GaitRig")
    rig = bpy.data.objects.new("GaitRig", arm)
    col.objects.link(rig)
    rig["stride"] = GAIT["stride"]
    rig["tail_swing"] = GAIT["tail_swing"]
    rig["frames"] = GAIT["frames"]
    rig["evo_visuals"] = BOTH
    rig["stance"] = GAIT["stance"]       # share of the cycle the foot stays down: keep it in step with the FootLift keys
    view_layer = bpy.context.view_layer
    view_layer.objects.active = rig
    rig.select_set(True)
    bpy.ops.object.mode_set(mode='EDIT')
    eb = arm.edit_bones
    trunk = eb.new("trunk"); trunk.head = (-0.6, 0, 1.15); trunk.tail = (0.6, 0, 1.15)
    neck = eb.new("neck"); neck.head = (0.6, 0, 1.2); neck.tail = (0.95, 0, 1.6); neck.parent = trunk
    head = eb.new("head"); head.head = (0.95, 0, 1.6); head.tail = (1.35, 0, 1.5); head.parent = neck; head.use_connect = True
    tail = eb.new("tail"); tail.head = (-0.6, 0, 1.2); tail.tail = (-1.5, 0, 1.0); tail.parent = trunk
    upper = eb.new("leg_upper"); upper.head = (0.0, -0.25, 1.0); upper.tail = (0.05, -0.25, 0.5); upper.parent = trunk
    lower = eb.new("leg_lower"); lower.head = (0.05, -0.25, 0.5); lower.tail = (0.0, -0.25, 0.0); lower.parent = upper; lower.use_connect = True
    foot = eb.new("foot"); foot.head = (0.0, -0.25, 0.0); foot.tail = (0.2, -0.25, 0.0)
    pole = eb.new("knee_pole"); pole.head = (1.0, -0.25, 0.5); pole.tail = (1.1, -0.25, 0.5)
    bpy.ops.object.mode_set(mode='POSE')
    ik = rig.pose.bones["leg_lower"].constraints.new('IK')
    ik.target = rig
    ik.subtarget = "foot"
    ik.pole_target = rig
    ik.pole_subtarget = "knee_pole"
    ik.pole_angle = math.radians(-90)
    ik.chain_count = 2
    for pb in rig.pose.bones:
        pb.rotation_mode = 'XYZ'
    action = bpy.data.actions.new("Walk")
    rig.animation_data_create()
    rig.animation_data.action = action
    frames = GAIT["frames"]
    pb = rig.pose.bones
    for f in range(frames + 1):
        c = f / frames
        forward, lift, bob, roll, pitch, tail_yaw = default_curves(c)
        # Pose channels in each bone's rest frame (bones point along their local Y; Z up for these bones):
        # foot location Y = forward, Z = lift; trunk location Z = bob, rotation Y = roll (positive: back to the right);
        # head rotation X = pitch (positive: up); tail rotation Z = yaw (positive: to the right).
        pb["foot"].location = (0.0, forward * GAIT["stride"], lift)
        pb["trunk"].location = (0.0, 0.0, bob)
        pb["trunk"].rotation_euler = (0.0, math.radians(roll), 0.0)
        pb["head"].rotation_euler = (math.radians(pitch), 0.0, 0.0)
        pb["tail"].rotation_euler = (0.0, 0.0, tail_yaw * GAIT["tail_swing"])
        for name, path in (("foot", "location"), ("trunk", "location"), ("trunk", "rotation_euler"), ("head", "rotation_euler"), ("tail", "rotation_euler")):
            pb[name].keyframe_insert(path, frame=f, group=name)
    bpy.ops.object.mode_set(mode='OBJECT')
    scene.frame_start, scene.frame_end = 0, frames - 1
    scene.render.fps = 24
    # Simple capsules on the bones so the walk reads in the viewport.
    for name, r in (("trunk", 0.32), ("neck", 0.12), ("head", 0.16), ("tail", 0.08), ("leg_upper", 0.09), ("leg_lower", 0.06)):
        bone = arm.bones[name]
        me = tube("Gait_" + name, lambda s: (0, s * bone.length, 0), lambda s, a: r * max(0.0, 1 - abs(2 * s - 1) ** 4) ** 0.25, 10, 10)
        ob = bpy.data.objects.new("Gait_" + name, me)
        col.objects.link(ob)
        ob.parent = rig
        ob.parent_type = 'BONE'
        ob.parent_bone = name
        ob.matrix_parent_inverse = Matrix.Translation((0, -bone.length, 0))
        for p in me.polygons:
            p.use_smooth = True
    ground = bpy.data.meshes.new("Gait_ground")
    bm = bmesh.new()
    bmesh.ops.create_grid(bm, x_segments=1, y_segments=1, size=1.5)
    bm.to_mesh(ground)
    bm.free()
    col.objects.link(bpy.data.objects.new("Gait_ground", ground))
    return rig


# ---------------------------------------------------------------- previews
def render_previews(scene, objects):
    os.makedirs(PREVIEWS, exist_ok=True)
    world = bpy.data.worlds.new("CreaturesWorld")
    world.use_nodes = True
    bg = next((n for n in world.node_tree.nodes if n.type == "BACKGROUND"), None)
    if bg is None:
        bg = world.node_tree.nodes.new("ShaderNodeBackground")
        out = next((n for n in world.node_tree.nodes if n.type == "OUTPUT_WORLD"), None) or world.node_tree.nodes.new("ShaderNodeOutputWorld")
        world.node_tree.links.new(bg.outputs["Background"], out.inputs["Surface"])
    bg.inputs["Color"].default_value = (0.8, 0.86, 0.9, 1.0)
    bg.inputs["Strength"].default_value = 0.7
    scene.world = world
    sun_data = bpy.data.lights.new("PreviewSun", "SUN")
    sun_data.energy = 3.2
    sun = bpy.data.objects.new("PreviewSun", sun_data)
    sun.rotation_euler = (math.radians(40), math.radians(10), math.radians(-30))
    scene.collection.objects.link(sun)
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 24
    scene.cycles.use_denoising = True
    scene.render.resolution_x = scene.render.resolution_y = 400
    scene.view_settings.view_transform = "Standard"
    cam_data = bpy.data.cameras.new("PreviewCamera")
    cam_data.type = 'ORTHO'
    cam = bpy.data.objects.new("PreviewCamera", cam_data)
    scene.collection.objects.link(cam)
    scene.camera = cam
    keep = {cam.name, sun.name}
    for ob in objects:
        for other in scene.objects:
            other.hide_render = other.name not in keep and other is not ob
        center = ob.matrix_world @ (sum((Vector(b) for b in ob.bound_box), Vector()) / 8)
        cam.location = center + Vector((1.7, -2.4, 1.2))
        cam.rotation_euler = (center - cam.location).to_track_quat('-Z', 'Y').to_euler()
        cam_data.ortho_scale = 1.5 if ob["evo_extent"].endswith("50") else 1.7
        scene.render.filepath = os.path.join(PREVIEWS, ob.name + ".png")
        bpy.ops.render.render(write_still=True)
    for other in scene.objects:
        other.hide_render = False


def main():
    scene = fresh_scene()
    export = collection(scene, "Export")
    rigs = collection(scene, "Gait")
    built = []
    for i, (name, fn) in enumerate(BUILDERS):
        if ONLY and name not in ONLY:
            continue
        ob = fn(scene, export)
        ob.location = ((i % 5) * 1.5, -(i // 5) * 1.5, 0)
        built.append(ob)
        print("built", name, len(ob.data.vertices), "vertices", sum(len(p.vertices) - 2 for p in ob.data.polygons), "triangles")
    if not ONLY:
        rig = build_gait_rig(scene, rigs)
        rig.location = (0, 4, 0)
        for ob in rigs.objects:
            if ob.parent is None and ob is not rig:
                ob.location = rig.location
    if RENDER:
        render_previews(scene, built)
    if not ONLY:
        os.makedirs(os.path.dirname(BLEND), exist_ok=True)
        if bpy.app.background:
            bpy.ops.wm.save_as_mainfile(filepath=BLEND)
        else:
            bpy.data.libraries.write(BLEND, {scene}, fake_user=True)
        print("saved", BLEND)


main()
