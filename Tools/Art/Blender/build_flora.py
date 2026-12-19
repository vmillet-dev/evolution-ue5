# Evolution — stylized flora and cloud models, built and exported from Blender.
#
# Run inside Blender (Scripting tab, or `blender -b -P Tools/Art/Blender/build_flora.py`). It rebuilds the
# objects of the "EvoFlora" collection, saves Tools/Art/Blender/flora.blend and writes one .evomesh file per
# object to Tools/Art/Meshes/. The content builder reads those files (EvoMeshTextureBuilder.cpp) when it
# regenerates the Meshes category:  .\Tools\BuildContent.ps1 "-Force -Only=Meshes"
#
# Conventions (same as the procedural meshes): Z up, about 100 units tall, origin at the foot.
# Colour attribute "EvoColor" (linear floats): R = leaf mask (1 takes the instance colour, 0 the trunk colour),
# G = ambient occlusion (1 open, 0 hidden), B = free, A = 1.
# To edit a model by hand: change it in flora.blend, keep the "EvoColor" attribute, then run
# export_all() from this file (or the whole script with REBUILD = False).

import bpy, bmesh, math, os, random
from mathutils import Vector, Matrix
from mathutils.bvhtree import BVHTree

REBUILD = True
HERE = os.path.dirname(os.path.abspath(bpy.data.filepath)) if bpy.data.filepath else None
ROOT = os.environ.get("EVO_ROOT", r"C:\dev\evolution")
BLEND_PATH = os.path.join(ROOT, "Tools", "Art", "Blender", "flora.blend")
EXPORT_DIR = os.path.join(ROOT, "Tools", "Art", "Meshes")
COLLECTION = "EvoFlora"


# ------------------------------------------------------------------------------------------------ helpers

def get_collection():
    col = bpy.data.collections.get(COLLECTION)
    if col is None:
        col = bpy.data.collections.new(COLLECTION)
        bpy.context.scene.collection.children.link(col)
    return col


def new_object(name, bm):
    old = bpy.data.objects.get(name)
    if old is not None:
        bpy.data.objects.remove(old, do_unlink=True)
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    get_collection().objects.link(obj)
    return obj


def apply_modifiers(obj):
    """Bakes the modifier stack into the mesh (no operator context needed)."""
    dg = bpy.context.evaluated_depsgraph_get()
    ev = obj.evaluated_get(dg)
    mesh = bpy.data.meshes.new_from_object(ev, preserve_all_data_layers=True, depsgraph=dg)
    old = obj.data
    obj.modifiers.clear()
    obj.data = mesh
    bpy.data.meshes.remove(old)


def shade(obj, smooth=True, sharp_angle=None):
    mesh = obj.data
    for p in mesh.polygons:
        p.use_smooth = smooth
    if smooth and sharp_angle is not None:
        mesh.set_sharp_from_angle(angle=math.radians(sharp_angle))


def set_colors(obj, fn):
    """fn(vertex_co, vertex_normal, poly_index) -> (r, g, b) per corner (linear floats)."""
    mesh = obj.data
    attr = mesh.color_attributes.get("EvoColor")
    if attr is None:
        attr = mesh.color_attributes.new("EvoColor", 'FLOAT_COLOR', 'CORNER')
    for poly in mesh.polygons:
        for li in poly.loop_indices:
            v = mesh.vertices[mesh.loops[li].vertex_index]
            r, g, b = fn(v.co, v.normal, poly.index)
            attr.data[li].color = (r, g, b, 1.0)
    mesh.color_attributes.active_color = attr


def bake_ao(obj, rays=24, distance=60.0, strength=1.0, floor=0.25):
    """Rough ambient occlusion per vertex by ray casting against the object itself (and a ground plane at z=0)."""
    mesh = obj.data
    bvh = BVHTree.FromPolygons([v.co.copy() for v in mesh.vertices], [list(p.vertices) for p in mesh.polygons])
    rng = random.Random(7)
    dirs = []
    for i in range(rays):
        # Cosine-weighted hemisphere samples around +Z, rotated per vertex.
        u, v = (i + 0.5) / rays, rng.random()
        r, phi = math.sqrt(u), 2 * math.pi * v
        dirs.append(Vector((r * math.cos(phi), r * math.sin(phi), math.sqrt(max(0.0, 1 - u)))))
    ao = []
    for vert in mesh.vertices:
        n = vert.normal.normalized()
        rot = n.to_track_quat('Z', 'Y').to_matrix()
        origin = vert.co + n * 0.6
        hits = 0
        for d in dirs:
            w = rot @ d
            hit = bvh.ray_cast(origin, w, distance)
            if hit[0] is not None or (w.z < 0 and origin.z + w.z * distance < 0):
                hits += 1
        ao.append(max(floor, 1.0 - strength * hits / rays))
    return ao


def bm_cone_tier(bm, z, radius, height, sides, droop, twist, jitter, rng, under_lift=0.35):
    """One tier of a conifer: a soft cone with a scalloped, drooping rim and a hollow underside."""
    rim = []
    for i in range(sides):
        a = 2 * math.pi * i / sides + twist
        r = radius * (1 + rng.uniform(-jitter, jitter))
        dz = -droop * (0.5 + 0.5 * math.cos(i * math.pi)) if sides % 2 == 0 else -droop * rng.random()
        rim.append(bm.verts.new((r * math.cos(a), r * math.sin(a), z + dz)))
    # A ring two thirds up keeps the silhouette rounded instead of a sharp cone.
    mid = []
    for i in range(sides):
        a = 2 * math.pi * (i + 0.5) / sides + twist
        r = radius * 0.55 * (1 + rng.uniform(-jitter, jitter) * 0.6)
        mid.append(bm.verts.new((r * math.cos(a), r * math.sin(a), z + height * 0.42)))
    tip = bm.verts.new((rng.uniform(-1, 1) * radius * 0.04, rng.uniform(-1, 1) * radius * 0.04, z + height))
    under = bm.verts.new((0, 0, z + height * under_lift * 0.5))
    for i in range(sides):
        j = (i + 1) % sides
        bm.faces.new((rim[i], rim[j], mid[i]))
        bm.faces.new((mid[i], rim[j], mid[j]))
        bm.faces.new((mid[i], mid[j], tip))
        bm.faces.new((rim[j], rim[i], under))
    return rim


def bm_cylinder(bm, z0, z1, r0, r1, sides, rng=None, lean=(0.0, 0.0)):
    bottom, top = [], []
    for i in range(sides):
        a = 2 * math.pi * i / sides
        bottom.append(bm.verts.new((r0 * math.cos(a), r0 * math.sin(a), z0)))
        top.append(bm.verts.new((r1 * math.cos(a) + lean[0], r1 * math.sin(a) + lean[1], z1)))
    for i in range(sides):
        j = (i + 1) % sides
        bm.faces.new((bottom[i], bottom[j], top[j], top[i]))
    bm.faces.new(list(reversed(bottom)))
    bm.faces.new(top)


def blob_object(name, spheres, voxel, smooth_iterations, target_faces, seed):
    """Union of spheres (centre, radius) remeshed into one soft blob, then decimated to a low poly count."""
    bm = bmesh.new()
    for (c, r) in spheres:
        m = Matrix.Translation(Vector(c)) @ Matrix.Scale(r, 4)
        bmesh.ops.create_icosphere(bm, subdivisions=3, radius=1.0, matrix=m)
    obj = new_object(name, bm)
    rem = obj.modifiers.new("Remesh", 'REMESH')
    rem.mode = 'VOXEL'
    rem.voxel_size = voxel
    rem.use_smooth_shade = True
    sm = obj.modifiers.new("Smooth", 'SMOOTH')
    sm.iterations = smooth_iterations
    sm.factor = 0.6
    apply_modifiers(obj)
    ratio = min(1.0, target_faces / max(1, len(obj.data.polygons)))
    dec = obj.modifiers.new("Decimate", 'DECIMATE')
    dec.ratio = ratio
    apply_modifiers(obj)
    tri = obj.modifiers.new("Triangulate", 'TRIANGULATE')
    apply_modifiers(obj)
    return obj


def join_into(target, others):
    bm = bmesh.new()
    bm.from_mesh(target.data)
    for o in others:
        bm.from_mesh(o.data)
        bpy.data.objects.remove(o, do_unlink=True)
    bm.to_mesh(target.data)
    bm.free()


# ------------------------------------------------------------------------------------------------ models
#
# Style: simple shapes read from orbit (a cone stack, a ball of leaves), but each one detailed enough to look
# natural up close: hanging branch tips, lumps, forked trunks, facets on rocks. Every model stays under ~600
# triangles; the content builder adds lighter LODs.

def paint(obj, leaf_of_vertex, ao, top_light=0.2, extra=None):
    """EvoColor per corner: R = leaf mask, G = occlusion x a little more light on top."""
    mesh = obj.data
    attr = mesh.color_attributes.get("EvoColor") or mesh.color_attributes.new("EvoColor", 'FLOAT_COLOR', 'CORNER')
    for poly in mesh.polygons:
        for li in poly.loop_indices:
            vi = mesh.loops[li].vertex_index
            v = mesh.vertices[vi]
            g = ao[vi] * ((1 - top_light) + top_light * max(0.0, v.normal.z))
            if extra:
                g *= extra(v.co)
            attr.data[li].color = (leaf_of_vertex(vi, v.co), min(1.0, g), 0.0, 1.0)
    mesh.color_attributes.active_color = attr


def bm_conifer_tier(bm, z, radius, height, points, droop, twist, rng, tip=(0.0, 0.0)):
    """One tier of a conifer: branch tips hang out of a soft cone, notches between them, hollow underneath."""
    n = points * 2
    rim, mid, inner = [], [], []
    for i in range(n):
        a = twist + math.pi * i / points + rng.uniform(-0.07, 0.07)
        if i % 2 == 0:
            r, dz, rm = radius * rng.uniform(0.9, 1.1), -droop * rng.uniform(0.75, 1.3), radius * 0.5
        else:
            r, dz, rm = radius * rng.uniform(0.62, 0.72), droop * 0.25, radius * 0.4
        rim.append(bm.verts.new((r * math.cos(a), r * math.sin(a), z + dz)))
        mid.append(bm.verts.new((rm * math.cos(a), rm * math.sin(a), z + height * 0.38)))
        inner.append(bm.verts.new((radius * 0.3 * math.cos(a), radius * 0.3 * math.sin(a), z + height * 0.06)))
    top = bm.verts.new((tip[0], tip[1], z + height))
    under = bm.verts.new((0.0, 0.0, z + height * 0.16))
    for i in range(n):
        j = (i + 1) % n
        bm.faces.new((rim[i], rim[j], mid[j], mid[i]))
        bm.faces.new((mid[i], mid[j], top))
        bm.faces.new((rim[j], rim[i], inner[i], inner[j]))
        bm.faces.new((inner[j], inner[i], under))


def bm_tube(bm, points, radii, sides, cap_bottom=True, cap_top=True):
    """A tube along a polyline (trunks, branches): one ring per point, oriented along the path."""
    rings = []
    for k, (p, r) in enumerate(zip(points, radii)):
        p = Vector(p)
        d = (Vector(points[min(k + 1, len(points) - 1)]) - Vector(points[max(k - 1, 0)])).normalized()
        q = d.to_track_quat('Z', 'Y')
        ring = []
        for i in range(sides):
            a = 2 * math.pi * i / sides
            ring.append(bm.verts.new(p + q @ Vector((r * math.cos(a), r * math.sin(a), 0))))
        rings.append(ring)
    for k in range(len(rings) - 1):
        for i in range(sides):
            j = (i + 1) % sides
            bm.faces.new((rings[k][i], rings[k][j], rings[k + 1][j], rings[k + 1][i]))
    if cap_bottom:
        bm.faces.new(list(reversed(rings[0])))
    if cap_top:
        bm.faces.new(rings[-1])


def finish_bm(bm):
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    bmesh.ops.triangulate(bm, faces=bm.faces[:])


def conifer(name, tiers, trunk_top, trunk_radius, points, droop, seed):
    rng = random.Random(seed)
    bm = bmesh.new()
    bm_tube(bm, [(0, 0, -6), (0, 0, trunk_top * 0.5), (0.5, 0.3, trunk_top)], [trunk_radius * 1.25, trunk_radius, trunk_radius * 0.7], 7)
    twist = rng.uniform(0, 1)
    for k, (z, r, h) in enumerate(tiers):
        lean = (rng.uniform(-1, 1) * r * 0.04, rng.uniform(-1, 1) * r * 0.04)
        bm_conifer_tier(bm, z, r, h, points if k < len(tiers) - 2 else max(5, points - 2), droop * (r / tiers[0][1]) ** 0.5, twist, rng, tip=lean)
        twist += 0.9 + rng.uniform(-0.2, 0.2)
    finish_bm(bm)
    obj = new_object(name, bm)
    shade(obj, True, sharp_angle=55)
    ao = bake_ao(obj, distance=45, strength=1.15)
    trunk_r2 = (trunk_radius * 1.4) ** 2
    paint(obj, lambda vi, co: 0.0 if (co.x * co.x + co.y * co.y < trunk_r2 and co.z < trunk_top + 1) else 1.0, ao,
          extra=lambda co: 0.78 + 0.22 * min(1.0, max(0.0, co.z / 90)))
    return obj


def build_pine():
    # A full spruce: six tiers of hanging branches.
    tiers = [(12, 34, 30), (25, 29.5, 28), (38, 25, 26), (51, 20, 25), (63, 15, 24), (74, 10, 26)]
    return conifer("TreePine", tiers, trunk_top=20, trunk_radius=4.6, points=8, droop=4.5, seed=11)


def build_fir():
    # A slender fir of cold forests and mountains: eight narrow tiers.
    tiers = [(14, 24, 22), (24, 21.5, 21), (34, 19, 20), (44, 16, 19), (54, 13.5, 18), (63, 11, 17), (72, 8, 16), (80, 5.5, 20)]
    return conifer("TreeFir", tiers, trunk_top=20, trunk_radius=3.8, points=7, droop=3.5, seed=29)


def leafy_tree(name, crown_spheres, branches, trunk, voxel, target_faces, seed):
    crown = blob_object(name, crown_spheres, voxel=voxel, smooth_iterations=2, target_faces=target_faces, seed=seed)
    crown_verts = len(crown.data.vertices)
    bm = bmesh.new()
    bm_tube(bm, trunk[0], trunk[1], 7)
    for path, radii in branches:
        bm_tube(bm, path, radii, 5, cap_bottom=False)
    finish_bm(bm)
    wood = new_object(name + "_Wood", bm)
    join_into(crown, [wood])
    shade(crown, True, sharp_angle=60)
    ao = bake_ao(crown, distance=55, strength=1.0)
    paint(crown, lambda vi, co: 1.0 if vi < crown_verts else 0.0, ao)
    return crown


def build_round_tree():
    # A round broadleaf: a core of leaves with lumps all around (cauliflower look) on a forked trunk.
    rng = random.Random(23)
    spheres = [((0, 0, 64), 25)]
    for i in range(14):
        a = i * 2.39996 + rng.uniform(-0.2, 0.2)
        h = rng.uniform(-0.6, 0.85)
        rr = math.sqrt(max(0.0, 1 - h * h))
        spheres.append(((math.cos(a) * rr * 23, math.sin(a) * rr * 23, 64 + h * 21), rng.uniform(10, 16)))
    trunk = ([(0, 0, -6), (0.5, 0, 14), (1.5, 0.5, 34), (2, 1, 46)], [6.5, 4.8, 3.8, 3.0])
    branches = [([(1.5, 0.5, 30), (9, 4, 42), (14, 7, 52)], [2.6, 2.0, 1.4]),
                ([(1.5, 0.5, 33), (-7, -5, 45), (-12, -8, 54)], [2.4, 1.8, 1.3]),
                ([(2, 1, 40), (3, -9, 52)], [2.0, 1.3])]
    return leafy_tree("TreeRound", spheres, branches, trunk, voxel=2.3, target_faces=220, seed=1)


def build_broad_tree():
    # A wide, flat crowned tree (oak / acacia look) for plains and forest edges: three clumps on spreading limbs.
    rng = random.Random(41)
    spheres = []
    for cx, cy, cz, r in [(0, 0, 66, 20), (22, 6, 60, 17), (-20, -8, 60, 17), (6, -20, 61, 15), (-6, 20, 62, 15)]:
        spheres.append(((cx, cy, cz), r))
        for k in range(3):
            a = rng.uniform(0, 2 * math.pi)
            spheres.append(((cx + math.cos(a) * r * 0.7, cy + math.sin(a) * r * 0.7, cz + rng.uniform(-2, 7)), r * rng.uniform(0.45, 0.6)))
    trunk = ([(0, 0, -6), (0, 0, 16), (1, 0, 34), (1, 0.5, 48)], [7.0, 5.2, 4.2, 3.2])
    branches = [([(1, 0, 32), (12, 3, 44), (20, 6, 54)], [3.0, 2.2, 1.5]),
                ([(1, 0, 34), (-11, -5, 46), (-18, -8, 55)], [2.8, 2.1, 1.4]),
                ([(1, 0, 38), (4, -12, 50), (6, -18, 56)], [2.4, 1.7, 1.2]),
                ([(1, 0.5, 42), (-3, 12, 52), (-5, 18, 58)], [2.2, 1.6, 1.1])]
    obj = leafy_tree("TreeBroad", spheres, branches, trunk, voxel=2.4, target_faces=240, seed=4)
    return obj


def build_palm():
    # Coconut palm: a bent trunk of stacked rings and nine arching fronds with serrated leaflets.
    rng = random.Random(17)
    bm = bmesh.new()
    rings = 9
    path, radii = [], []
    for k in range(rings + 1):
        t = k / rings
        path.append((22 * t * t, 0.0, -4 + 78 * t))
        radii.append(5.2 * (1 - 0.35 * t))
    # Stacked rings: each segment flares at its base.
    for k in range(rings):
        p0, p1 = Vector(path[k]), Vector(path[k + 1])
        bm_tube(bm, [p0, p0.lerp(p1, 0.25), p1], [radii[k] * 1.12, radii[k], radii[k + 1] * 0.98], 7, cap_bottom=(k == 0), cap_top=False)
    crown = Vector(path[-1])
    leaf_start = len(bm.verts)
    for f in range(9):
        a = f * 2 * math.pi / 9 + rng.uniform(-0.15, 0.15)
        d = Vector((math.cos(a), math.sin(a), 0))
        side = Vector((-d.y, d.x, 0))
        length = rng.uniform(40, 50)
        lift = rng.uniform(0.25, 0.55)
        segs = 7
        left, mid, right = [], [], []
        for k in range(segs + 1):
            t = k / segs
            # Arch up then droop down.
            pos = crown + d * (length * t) + Vector((0, 0, length * (lift * t - (lift + 0.55) * t * t)))
            w = 9.0 * math.sin(math.pi * min(1.0, t * 1.15)) * (1.15 if k % 2 else 0.8) + 0.6
            mid.append(bm.verts.new(pos + Vector((0, 0, 1.6 * (1 - t)))))
            left.append(bm.verts.new(pos + side * w - Vector((0, 0, w * 0.35))))
            right.append(bm.verts.new(pos - side * w - Vector((0, 0, w * 0.35))))
        for k in range(segs):
            for (e0, e1) in ((left, mid), (mid, right)):
                bm.faces.new((e0[k], e0[k + 1], e1[k + 1], e1[k]))
    # Fronds are thin: give them a back side.
    leaf_faces = [f for f in bm.faces if all(v.index >= leaf_start for v in f.verts)] if False else None
    bm.verts.ensure_lookup_table()
    fronds = [f for f in bm.faces if min(v.index for v in f.verts) >= leaf_start]
    dup = bmesh.ops.duplicate(bm, geom=fronds)
    back = [g for g in dup["geom"] if isinstance(g, bmesh.types.BMFace)]
    bmesh.ops.reverse_faces(bm, faces=back)
    # Coconuts.
    for k in range(4):
        a = k * math.pi / 2 + 0.4
        bmesh.ops.create_icosphere(bm, subdivisions=1, radius=3.4, matrix=Matrix.Translation(crown + Vector((math.cos(a) * 4, math.sin(a) * 4, -3))))
    bmesh.ops.triangulate(bm, faces=bm.faces[:])
    obj = new_object("PalmTree", bm)
    shade(obj, True, sharp_angle=60)
    ao = bake_ao(obj, distance=40, strength=0.8, floor=0.35)
    mesh = obj.data
    leaf = [1.0 if v.index >= leaf_start else 0.0 for v in mesh.vertices]
    # Coconuts (last vertices) are wood coloured.
    paint(obj, lambda vi, co: 0.0 if (co - crown).length < 9 and co.z < crown.z else leaf[vi], ao, top_light=0.1)
    return obj


def build_bush():
    rng = random.Random(9)
    spheres = [((0, 0, 20), 20)]
    for i in range(9):
        a = i * 2.39996
        spheres.append(((math.cos(a) * 18, math.sin(a) * 18, rng.uniform(10, 26)), rng.uniform(9, 14)))
    obj = blob_object("Bush", spheres, voxel=2.3, smooth_iterations=2, target_faces=150, seed=2)
    for v in obj.data.vertices:
        if v.co.z < 0:
            v.co.z = v.co.z * 0.3
    obj.data.update()
    shade(obj, True, sharp_angle=70)
    ao = bake_ao(obj, distance=40, strength=1.1)
    paint(obj, lambda vi, co: 1.0, ao, top_light=0.18)
    return obj


def build_rock():
    # A boulder with flat fractures (planes cut through a lumpy shape) and a smaller stone at its foot.
    rng = random.Random(5)
    bm = bmesh.new()
    def boulder(center, radii, cuts, seed):
        r = random.Random(seed)
        geom = bmesh.ops.create_icosphere(bm, subdivisions=3, radius=1.0, matrix=Matrix.Translation(center) @ Matrix.Diagonal((radii[0], radii[1], radii[2], 1)))
        verts = geom["verts"]
        for v in verts:
            d = (v.co - Vector(center))
            n = d.normalized()
            v.co = Vector(center) + d * (1 + 0.12 * math.sin(n.x * 4.3 + n.y * 2.1 + seed) * math.cos(n.z * 3.7 - n.x * 1.3) + r.uniform(-0.03, 0.03))
        for _ in range(cuts):
            n = Vector((r.uniform(-1, 1), r.uniform(-1, 1), r.uniform(-0.2, 1))).normalized()
            co = Vector(center) + Vector((n.x * radii[0], n.y * radii[1], n.z * radii[2])) * r.uniform(0.72, 0.86)
            g = [e for e in bm.verts[:] + bm.edges[:] + bm.faces[:]]
            res = bmesh.ops.bisect_plane(bm, geom=g, plane_co=co, plane_no=n, clear_outer=True)
            bmesh.ops.holes_fill(bm, edges=[e for e in bm.edges if e.is_boundary], sides=0)
    boulder((0, 0, 26), (58, 46, 40), 7, 1)
    # Flat bottom.
    g = [e for e in bm.verts[:] + bm.edges[:] + bm.faces[:]]
    bmesh.ops.bisect_plane(bm, geom=g, plane_co=(0, 0, 0), plane_no=(0, 0, -1), clear_outer=True)
    bmesh.ops.holes_fill(bm, edges=[e for e in bm.edges if e.is_boundary], sides=0)
    small = bmesh.new()
    bm2 = bm
    boulder_count = len(bm.verts)
    bmesh.ops.create_icosphere(bm, subdivisions=2, radius=1.0, matrix=Matrix.Translation((50, 26, 8)) @ Matrix.Diagonal((22, 17, 13, 1)))
    bmesh.ops.dissolve_limit(bm, angle_limit=math.radians(4), verts=bm.verts[:], edges=bm.edges[:])
    finish_bm(bm)
    obj = new_object("Rock", bm)
    dec = obj.modifiers.new("Decimate", 'DECIMATE')
    dec.ratio = min(1.0, 320 / max(1, len(obj.data.polygons)))
    apply_modifiers(obj)
    tri = obj.modifiers.new("Triangulate", 'TRIANGULATE')
    apply_modifiers(obj)
    shade(obj, True, sharp_angle=32)
    ao = bake_ao(obj, distance=40, strength=0.8, floor=0.4)
    paint(obj, lambda vi, co: 1.0, ao, top_light=0.15)
    return obj


def build_cloud():
    spheres = [((0, 0, 0), 40), ((30, 6, -6), 28), ((-30, -4, -8), 27), ((8, -16, 12), 26), ((-10, 14, 10), 24)]
    obj = blob_object("CloudPuff", spheres, voxel=3.0, smooth_iterations=8, target_faces=420, seed=3)
    # Centre it and fit it in a 100 unit sphere, the bottom a little flatter.
    mesh = obj.data
    center = sum((v.co for v in mesh.vertices), Vector()) / len(mesh.vertices)
    for v in mesh.vertices:
        v.co -= center
    extent = max(v.co.length for v in mesh.vertices)
    for v in mesh.vertices:
        v.co *= 50.0 / extent
        if v.co.z < -12:
            v.co.z = -12 + (v.co.z + 12) * 0.5
    mesh.update()
    shade(obj, True)
    attr = mesh.color_attributes.new("EvoColor", 'FLOAT_COLOR', 'CORNER')
    for poly in mesh.polygons:
        for li in poly.loop_indices:
            attr.data[li].color = (1.0, 1.0, 0.0, 1.0)
    mesh.color_attributes.active_color = attr
    return obj


# ------------------------------------------------------------------------------------------------ export

def export_object(obj, path):
    """Triangles as text: one corner per line 'x y z nx ny nz r g b a' (Blender axes; corner normals)."""
    dg = bpy.context.evaluated_depsgraph_get()
    ev = obj.evaluated_get(dg)
    mesh = ev.to_mesh()
    mesh.calc_loop_triangles()
    normals = mesh.corner_normals
    attr = mesh.color_attributes.get("EvoColor")
    lines = ["# EvoMesh 1: %s (Blender Z up, right handed; triangles, one corner per line: position normal colour)" % obj.name]
    for tri in mesh.loop_triangles:
        for li in tri.loops:
            co = obj.matrix_world @ mesh.vertices[mesh.loops[li].vertex_index].co
            n = (obj.matrix_world.to_3x3() @ normals[li].vector).normalized()
            c = attr.data[li].color if attr is not None else (1, 1, 1, 1)
            lines.append("%.3f %.3f %.3f %.4f %.4f %.4f %.3f %.3f %.3f %.3f" % (co.x, co.y, co.z, n.x, n.y, n.z, c[0], c[1], c[2], c[3]))
    ev.to_mesh_clear()
    with open(path, "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")
    return (len(lines) - 1) // 3


def export_all():
    os.makedirs(EXPORT_DIR, exist_ok=True)
    report = {}
    for obj in get_collection().objects:
        if obj.type == 'MESH':
            report[obj.name] = export_object(obj, os.path.join(EXPORT_DIR, obj.name + ".evomesh"))
    return report


def layout():
    """Spreads the models in a row for viewing."""
    x = 0
    for obj in sorted(get_collection().objects, key=lambda o: o.name):
        obj.location = (x, 0, 0)
        x += 140
    # Export uses world positions: models are exported back at the origin.


def build_all():
    for obj in list(get_collection().objects):
        bpy.data.objects.remove(obj, do_unlink=True)
    return [build_pine().name, build_fir().name, build_round_tree().name, build_broad_tree().name, build_palm().name,
            build_bush().name, build_rock().name, build_cloud().name]


if __name__ == "__main__" or True:
    built = build_all() if REBUILD else []
    for obj in get_collection().objects:
        obj.location = (0, 0, 0)
    exported = export_all()
    layout()
    try:
        bpy.ops.wm.save_as_mainfile(filepath=BLEND_PATH, copy=True)
    except Exception as ex:  # the socket add-on may run without a window
        print("save failed:", ex)
    result = {"built": built, "exported": exported, "blend": BLEND_PATH}
    print(result)
