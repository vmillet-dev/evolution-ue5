"""Evolution, 3D universe proposals: where one animal is shown, always the same place: the shore of the planet (rive.blend) without its herd."""

import math
import os

import bpy
import numpy as np
from mathutils import Matrix, Vector

import evo_animals as A
import evo_kit as K
from evo_kit import unit

HERE = os.path.dirname(os.path.abspath(__file__))
SPOT, SUN = (-0.1, -1.25), (-0.62, -0.42, 0.66)
EYE = np.array([-1.75, -7.4, 1.75])  # where we stand


def shore(path=None):
    """Opens the shore and takes its herd away. Returns a function: height of the ground at these places."""
    bpy.ops.wm.open_mainfile(filepath=path or os.path.join(HERE, "rive.blend"))
    for o in list(bpy.data.objects):
        if o.name.split("_")[0].split(".")[0] in A.SPECIES:
            bpy.data.objects.remove(o)

    def ground(places):
        bpy.context.view_layer.update()
        land = bpy.data.objects["ground"].evaluated_get(bpy.context.evaluated_depsgraph_get())
        return np.array([land.ray_cast(Vector((x, y, 20)), Vector((0, 0, -1)))[1].z for x, y in places])

    return ground


def clear(p, reach=1.2):
    """Takes away the plants that hide a low animal from us. p: points of the animal."""
    way = unit((EYE - p.mean(0)) * [1, 1, 0])[:2]
    side, feet = np.array([-way[1], way[0]]), p[:: max(1, len(p) // 400), :2]
    for o in bpy.data.objects:
        if o.modifiers and o.name.split("_")[0] in ("grass", "flowers", "reeds", "ferns"):
            v = np.empty(len(o.data.vertices) * 3, np.float32)
            o.data.vertices.foreach_get("co", v)
            v = v.reshape(-1, 3)
            d = v[:, None, :2] - feet[None]
            ahead, across = d @ way, np.abs(d @ side)
            v[((across < 0.14) & (ahead > -0.12) & (ahead < reach)).any(1), 2] -= 60  # under the world
            o.data.vertices.foreach_set("co", v.ravel())
            o.data.update()


def points(root):
    """Points of an animal as it stands in the scene."""
    bpy.context.view_layer.update()
    out = []
    for o in root.children:
        v = np.empty(len(o.data.vertices) * 3, np.float32)
        o.data.vertices.foreach_get("co", v)
        m = np.array(o.matrix_world)
        out.append(v.reshape(-1, 3)[::5] @ m[:3, :3].T + m[:3, 3])
    return np.concatenate(out)


def show(root, ground, close=False, turn=-62, tall=1.85, fill=(0.86, 0.84), wide=738, high=600, samples=34, zoom=1.0):
    """Stands an animal at the spot, on the slope of the ground, and frames it. tall: the size it is given in the scene. close: its head alone. turn: its
    heading, 0 to the right."""
    a = math.radians(turn)
    root.location, root.scale = (0, 0, 0), (1, 1, 1)
    p = points(root)
    size = tall / max(np.ptp(p[:, 2]), 0.62 * np.ptp(p[:, :2], axis=0).max())
    # The slope under it, from the heights around its middle.
    r, at = 0.35 * np.ptp(p[:, 0]) * size, np.array(SPOT)
    x = np.array([math.cos(a), math.sin(a)])
    y = np.array([-x[1], x[0]])
    h = ground([at + x * r, at - x * r, at + y * 0.2, at - y * 0.2])
    front, left = unit(np.array([*x * 2 * r, h[0] - h[1]])), unit(np.array([*y * 0.4, h[2] - h[3]]))
    up = unit(np.cross(front, left))
    R = np.array([front, np.cross(up, front), up])  # rows: where its own axes point
    middle = (p.min(0) + p.max(0)) / 2 * [1, 1, 0] * size
    move = np.array([*at, h.mean() - 0.015]) - middle @ R
    m = np.eye(4)
    m[:3, :3], m[:3, 3] = R.T * size, move
    root.matrix_world = Matrix(m)
    p = p * size @ R + move
    skull = np.array(root["skull"]) * size @ R + move
    if np.ptp(p[:, 2]) < 0.55 * np.linalg.norm(np.ptp(p[:, :2], axis=0)):
        clear(p)
    s = root["scale_of_head"] * size
    for o in list(bpy.data.objects):
        if o.type == "LIGHT":
            if o.data.type == "SUN":
                o.rotation_euler, o.data.energy = Vector(SUN).to_track_quat("Z", "Y").to_euler(), 4.5
            elif o.name.startswith("Catch"):
                bpy.data.objects.remove(o)
    K.set_haze("#c9ebe8", 9, 0.016)
    d = bpy.data.lights.new("Catch", "AREA")  # a window of sky in the eyes
    d.size, d.energy, d.color = 1.0, 26, (1.0, 0.97, 0.92)
    o = K.add_object("Catch", d)
    o.location = skull + unit(EYE - skull) * 2.4 + np.array([-0.7, 0, 1.0])
    o.rotation_euler = (Vector(skull) - o.location).to_track_quat("-Z", "Y").to_euler()
    if close:
        aim = skull + np.array([0, 0, 0.3 * s]) + unit(np.cross(skull - EYE, A.UP)) * 0.12 * s
        eye = aim + unit(EYE - skull + [0, 0, -0.1]) * 4.0
        K.camera(eye, aim, 36 * 4.0 / (4.6 * s / zoom), focus=float(np.linalg.norm(eye - skull)) - 0.3 * s, fstop=2.0)
    else:  # what is near looks larger: centred and filled with what the camera really sees
        aim, lens = p.mean(0), 45
        eye = np.array([*EYE[:2], aim[2] + 0.55])
        aspect = wide / high
        for _ in range(4):
            f = unit(aim - eye)
            r = unit(np.cross(f, A.UP))
            u = np.cross(r, f)
            q = p - eye
            depth = q @ f
            x, y = (q @ r) / depth, (q @ u) / depth
            aim = aim + (r * (x.min() + x.max()) / 2 + u * (y.min() + y.max()) / 2) * np.linalg.norm(aim - eye)
            lens = min(36 * fill[0] / np.ptp(x), 36 * fill[1] / np.ptp(y) / aspect) * zoom
        K.camera(eye, aim, lens, focus=float(np.linalg.norm(eye - skull)), fstop=3.2)
    K.setup(wide, high, samples, view="Khronos PBR Neutral", exposure=0.12)
    c = bpy.context.scene.cycles
    c.max_bounces, c.diffuse_bounces, c.glossy_bounces, c.transmission_bounces, c.transparent_max_bounces = 8, 3, 3, 4, 24
