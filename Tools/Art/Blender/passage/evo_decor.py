"""Evolution, from Blender to Unreal: any object, whatever its family, as its author sees it, with its materials and their pictures.

In the collection "Décor", an object and what hangs from it make one model. Nothing here knows what it is: a rock, a lamp and a coral go the same way, through
Blender's own exporter. The collections inside are only there to sort them.

A material tells Unreal a colour, how much of it shines, how rough and how metallic it is, its relief and its light: each one a value or a picture (CHANNELS). A
picture plugged as it is goes as it is. Unreal cannot work out anything else (noise, gradients, projections, mixes): Blender paints it on the object, in pictures of
its own. Whatever Blender knows how to draw arrives, and this file does not have to know how it was made.
"""

import os
import re
import traceback
import unicodedata

import bpy
import numpy as np

COLLECTION = "Décor"
CHANNELS = ("Base Color", "Alpha", "Specular IOR Level", "Roughness", "Metallic", "Normal", "Emission Color", "Emission Strength")
SURFACE = CHANNELS[2:5]  # red, green and blue of one picture
COLORS = ("Base Color", "Emission Color")
SHAPES = ("MESH", "CURVE", "SURFACE", "FONT", "META")
# What the material of the game leaves out, in words for whoever chose it.
LOST = {"Transmission Weight": "le verre", "Coat Weight": "le vernis", "Sheen Weight": "le velours", "Subsurface Weight": "la lumière sous la surface"}
LOST_SHADERS = {"BSDF_TRANSLUCENT": "la lumière à travers", "BSDF_TRANSPARENT": "la transparence", "BSDF_GLASS": "le verre", "BSDF_REFRACTION": "le verre"}


def plain(name):
    """A name that Unreal keeps as it is."""
    name = re.sub(r"\.(png|jpe?g|tga|tiff?|exr|hdr|webp|bmp)(?=$|\.\d+$)", "", name, flags=re.IGNORECASE)
    return re.sub(r"\W", "_", unicodedata.normalize("NFKD", name).encode("ascii", "ignore").decode())


def is_picture(x):
    return isinstance(x, bpy.types.Image)


# ---- what a material says


def end(m):
    return next((n for n in m.node_tree.nodes if n.type == "OUTPUT_MATERIAL" and n.is_active_output), None) if m and m.node_tree else None


def upstream(node, seen=None):
    """Every node this one depends on."""
    seen = [] if seen is None else seen
    for link in (link for s in node.inputs for link in s.links) if node else ():
        if link.from_node not in seen:
            seen.append(link.from_node)
            upstream(link.from_node, seen)
    return seen


def principled(m):
    """The shader that says what a material is made of. None: there is none, or several mixed together."""
    found = [n for n in upstream(end(m)) if n.type == "BSDF_PRINCIPLED"]
    return found[0] if len(found) == 1 else None


def picture(s):
    """The picture plugged as it is into an input: laid by the UVs of the object, repeated, its colours left alone. None: anything else."""
    n, data = s.links[0].from_node, s.name not in COLORS
    if s.name == "Normal":
        strength = n.inputs.get("Strength")
        if n.type != "NORMAL_MAP" or n.space != "TANGENT" or n.uv_map or strength.is_linked or strength.default_value != 1 or not n.inputs["Color"].is_linked:
            return None
        n = n.inputs["Color"].links[0].from_node
    alpha = s.name == "Alpha"
    if n.type != "TEX_IMAGE" or n.inputs["Vector"].is_linked or n.projection != "FLAT" or n.extension != "REPEAT" or not n.image or n.image.source not in ("FILE", "GENERATED"):
        return None
    if s.name != "Normal" and alpha != (s.links[0].from_socket.name == "Alpha"):
        return None
    return n.image if alpha or n.image.colorspace_settings.name == ("Non-Color" if data else "sRGB") else None


def value(s):
    v = s.default_value
    return [float(x) for x in v][:3] if hasattr(v, "__len__") else float(v)


def read(m):
    """The channels of a material. None: Blender has to paint them."""
    p = principled(m)
    if not p:
        return None
    said = {key: picture(p.inputs[key]) if p.inputs[key].is_linked else value(p.inputs[key]) for key in CHANNELS}
    holes, light = said["Alpha"], said["Emission Strength"]
    return None if None in said.values() or is_picture(light) or is_picture(holes) and holes != said["Base Color"] else said


def lost(m):
    p = principled(m)
    out = [word for key, word in LOST.items() if p and (p.inputs[key].is_linked or p.inputs[key].default_value > 0.01)]
    if p and not p.inputs["Alpha"].is_linked and p.inputs["Alpha"].default_value < 0.99:
        out.append("la transparence")
    return list(dict.fromkeys(out + [LOST_SHADERS[n.type] for n in upstream(end(m)) if n.type in LOST_SHADERS]))


# ---- pictures


def pixels(image, size=None):
    """Rows of red, green, blue and alpha, 0..1, as a file holds them: a colour is that of the screen."""
    if size and tuple(image.size) != tuple(size):
        image = image.copy()
        image.scale(*size)
    a = np.empty(image.size[0] * image.size[1] * 4, np.float32)
    image.pixels.foreach_get(a)
    a = a.reshape(image.size[1], image.size[0], 4)
    if image.is_float and image.colorspace_settings.name != "Non-Color":
        c = np.clip(a[..., :3], 0, 1)
        a[..., :3] = np.where(c < 0.0031308, c * 12.92, 1.055 * c ** (1 / 2.4) - 0.055)
    return a


def keep(name, rows, data=True):
    i = bpy.data.images.new(name, rows.shape[1], rows.shape[0], alpha=True, is_data=data)
    i.pixels.foreach_set(rows.astype(np.float32).ravel())
    return i


class Pictures:
    """The pictures of a file, each one written once."""

    def __init__(self, folder, largest):
        self.folder, self.largest, self.made, self.names = folder, 2 ** int(np.log2(largest)), {}, {}

    def size(self, *images):
        """Side by side, the largest of these; brought to powers of two, without which Unreal draws a picture badly from afar, and down to what the game takes."""
        return [min(self.largest, 2 ** round(np.log2(max(i.size[k] for i in images)))) for k in (0, 1)]

    def write(self, name, kind, rows):
        """kind: Color, Surface, Relief or Light."""
        if name not in self.names:
            self.names[name] = "T_" + plain(name)
            while self.names[name].lower() in (x.lower() for x in self.made):
                self.names[name] += "_"  # Windows and Unreal make no difference between capitals and small letters
        name = self.names[name]
        if name not in self.made:
            i, path = keep(name, rows), os.path.join(self.folder, name + ".png")
            i.filepath_raw, i.file_format = path, "PNG"
            i.save()
            bpy.data.images.remove(i)
            self.made[name] = dict(name=name, file=path, kind=kind)
        return name

    def look(self, name, said, sides):
        """What Unreal is told of a material. sides: both sides of its faces are seen."""
        out = dict(sides=sides, cut=is_picture(said["Alpha"]), color=[1, 1, 1], light=[0, 0, 0], surface=[1, 1, 1], pictures={})
        if is_picture(said["Base Color"]):
            rows = pixels(said["Base Color"], self.size(said["Base Color"]))
            rows[..., 3] = rows[..., 3] if out["cut"] else 1
            out["pictures"]["BaseColorTexture"] = self.write(said["Base Color"].name, "Color", rows)
        else:
            out["color"] = said["Base Color"]
        some = [said[key] for key in SURFACE if is_picture(said[key])]
        if some:
            size = self.size(*some)
            rows = np.ones((size[1], size[0], 4), np.float32)
            for k, key in enumerate(SURFACE):
                rows[..., k] = pixels(said[key], size)[..., :3].mean(-1) if is_picture(said[key]) else said[key]
            out["pictures"]["SurfaceTexture"] = self.write(name + "_Surface", "Surface", rows)
        else:
            out["surface"] = [said[key] for key in SURFACE]
        if is_picture(said["Normal"]):
            rows = pixels(said["Normal"], self.size(said["Normal"]))
            rows[..., 1], rows[..., 3] = 1 - rows[..., 1], 1  # Unreal counts green the other way
            out["pictures"]["NormalTexture"] = self.write(said["Normal"].name, "Relief", rows)
        if said["Emission Strength"] > 0:
            tint = [1, 1, 1] if is_picture(said["Emission Color"]) else said["Emission Color"]
            out["light"] = [said["Emission Strength"] * x for x in tint]
            if is_picture(said["Emission Color"]):
                rows = pixels(said["Emission Color"], self.size(said["Emission Color"]))
                rows[..., 3] = 1
                out["pictures"]["EmissiveTexture"] = self.write(said["Emission Color"].name, "Light", rows)
        return out


# ---- what Blender alone can work out


def bake(o, name, size, kind, plug=None):
    """Paints one thing on an object: a picture, or its value when it is the same all over. kind: a pass of Cycles. plug: gives, for each material of the object, the input
    to paint, as a light that nothing falls on."""
    image, back = bpy.data.images.new(f"{o.name}_{name.replace(' ', '')}", size, size, alpha=True, float_buffer=True, is_data=name not in COLORS), []
    for m in o.data.materials:
        t = m.node_tree
        node = t.nodes.new("ShaderNodeTexImage")
        node.image = image
        for n in t.nodes:
            n.select = n == node
        t.nodes.active = node
        if plug:
            s, light, out = plug(m), t.nodes.new("ShaderNodeEmission"), end(m)
            back.append((t, out.inputs["Surface"], out.inputs["Surface"].links[0].from_socket))
            if s.is_linked:
                t.links.new(s.links[0].from_socket, light.inputs["Color"])
            else:
                light.inputs["Color"].default_value = (*(value(s) if name in COLORS else [value(s)] * 3), 1)
            t.links.new(light.outputs[0], out.inputs["Surface"])
    # Every setting is said: those of the file are for its author's own pictures.
    bpy.ops.object.bake(
        type=kind, pass_filter={"COLOR"} if kind == "DIFFUSE" else set(), target="IMAGE_TEXTURES", save_mode="INTERNAL", use_clear=True, use_selected_to_active=False, use_cage=False,
        margin=max(8, size // 64), margin_type="EXTEND", normal_space="TANGENT", normal_r="POS_X", normal_g="POS_Y", normal_b="POS_Z",
    )  # fmt: skip
    for t, surface, was in back:
        t.links.new(was, surface)
    a = np.empty(size * size * 4, np.float32)
    image.pixels.foreach_get(a)
    a = a.reshape(-1, 4)
    a = a[a[:, 3] > 0.5, :3]
    if not len(a) or np.ptp(a, axis=0).max() > 0.004:
        return image
    mean = [float(x) for x in a.mean(0)]
    return mean if name in COLORS else mean[0] if name != "Normal" else image if abs(mean[0] - 0.5) + abs(mean[1] - 0.5) > 0.008 else [0.0, 0.0, 0.0]


def paint(o, detail, largest):
    """Paints on an object what its materials work out, and leaves it with one material. Returns its channels: pictures where something changes, values elsewhere."""
    scene, mesh = bpy.context.scene, o.data
    scene.render.engine, scene.cycles.samples, scene.cycles.device, scene.cycles.film_exposure = "CYCLES", 1, "CPU", 1
    scene.cycles.sample_clamp_direct = scene.cycles.sample_clamp_indirect = 0
    if not mesh.materials:
        mesh.materials.append(None)
    for k, m in enumerate(mesh.materials):
        # Its own copies: other objects may wear them. A slot left empty is the grey of Blender.
        mesh.materials[k] = m.copy() if end(m) and end(m).inputs["Surface"].is_linked else grey()
    for x in bpy.context.view_layer.objects:
        x.select_set(x == o)
    bpy.context.view_layer.objects.active = o
    # Fine enough for the size of the object, and for its smallest faces: their colours may come from their corners.
    metres = np.sqrt(sum(p.area for p in mesh.polygons) / 0.6) * np.cbrt(abs(o.matrix_world.determinant()))
    size = int(np.clip(2 ** np.ceil(np.log2(max(metres * detail, 8 * np.sqrt(len(mesh.polygons) / 0.6)))), 64, largest))
    mesh.uv_layers.active = mesh.uv_layers.new(name="Pictures", do_init=False)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.reveal()
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=np.radians(66), island_margin=3 / size, margin_method="ADD", scale_to_bounds=False)
    bpy.ops.object.mode_set(mode="OBJECT")

    shaders = {m: principled(m) for m in mesh.materials}
    said = {}
    if all(shaders.values()):
        for key in CHANNELS:
            inputs = [p.inputs[key] for p in shaders.values()]
            if any(s.is_linked for s in inputs):
                said[key] = bake(o, key, size, "NORMAL") if key == "Normal" else bake(o, key, size, "EMIT", lambda m: shaders[m].inputs[key])
            elif key != "Normal" and len({str(value(s)) for s in inputs}) > 1:
                said[key] = bake(o, key, size, "EMIT", lambda m: shaders[m].inputs[key])
            else:
                said[key] = value(inputs[0])
    else:
        # Something else than the usual shader: what Blender makes of it once drawn.
        said = {"Alpha": 1.0, "Specular IOR Level": 0.5, "Metallic": 0.0, "Emission Strength": 1.0}
        for key, kind in (("Base Color", "DIFFUSE"), ("Roughness", "ROUGHNESS"), ("Normal", "NORMAL"), ("Emission Color", "EMIT")):
            said[key] = bake(o, key, size, kind)
        if not is_picture(said["Emission Color"]) and max(said["Emission Color"]) < 0.002:
            said["Emission Strength"] = 0.0

    # A picture of holes goes with the colours; one of strength goes with the light.
    full = lambda key: pixels(said[key]) if is_picture(said[key]) else np.full((size, size, 4), 1.0, np.float32) * [*screen(said[key]), 1]
    if is_picture(said["Alpha"]):
        rows = full("Base Color")
        rows[..., 3] = pixels(said["Alpha"])[..., 0]
        said["Base Color"] = said["Alpha"] = keep(f"{o.name}_Holes", rows, False)
    if is_picture(said["Emission Strength"]):
        rows, power = full("Emission Color"), np.maximum(pixels(said["Emission Strength"])[..., :1], 0)
        rows[..., :3] *= power / max(power.max(), 1e-6)
        said["Emission Color"], said["Emission Strength"] = keep(f"{o.name}_Light", rows, False), float(power.max())
    for u in [u for u in mesh.uv_layers if u.name != "Pictures"]:
        mesh.uv_layers.remove(u)
    mesh.materials.clear()
    mesh.polygons.foreach_set("material_index", np.zeros(len(mesh.polygons), np.int32))
    mesh.materials.append(bpy.data.materials.new(o.name))
    return said


def grey():
    m = bpy.data.materials.new("Vide")
    if not m.node_tree or not principled(m):
        m.use_nodes = True
    return m


def screen(color):
    """A colour as a picture holds it."""
    c = np.clip(np.asarray(color, float), 0, 1)
    return np.where(c < 0.0031308, c * 12.92, 1.055 * c ** (1 / 2.4) - 0.055)


# ---- objects


def realize(o):
    """Copies that Geometry Nodes scatter become true shapes: an exporter loses them without a word."""
    for g in (m.node_group for m in o.modifiers if m.type == "NODES" and m.node_group):
        for s in [s for n in g.nodes if n.type == "GROUP_OUTPUT" and n.is_active_output for s in n.inputs if s.type == "GEOMETRY" and s.is_linked]:
            was, real = s.links[0].from_socket, g.nodes.new("GeometryNodeRealizeInstances")
            g.links.new(was, real.inputs[0])
            g.links.new(real.outputs[0], s)


def closed(mesh):
    """A shape without any opening: nobody sees the inside of its faces."""
    edges = np.empty(len(mesh.loops), np.int32)
    mesh.loops.foreach_get("edge_index", edges)
    return bool((np.bincount(edges, minlength=len(mesh.edges)) == 2).all())


class Decor:
    """Every object of the open file. detail: pixels a metre of what Blender paints. largest: side of the largest picture."""

    def __init__(self, folder, detail, largest):
        # A tree that keeps its own pictures comes as it was, in the collection of the trees.
        named = {plain(c.name).lower(): c for c in bpy.data.collections}
        where = next((named[name] for name in ("decor", "decors", "arbres") if name in named), None)
        if not where:
            raise ValueError(f"le fichier n'a pas de collection « {COLLECTION} »")
        layer = bpy.context.view_layer
        if where not in bpy.context.scene.collection.children_recursive:
            bpy.context.scene.collection.children.link(where)  # it was in another scene
            layer.update()
        self.models, self.looks, self.refused, self.remarks, self.files = [], {}, [], [], set()
        self.pictures = Pictures(folder, largest)
        inside = set(where.all_objects)
        # An object and what hangs from it. Empties, lights and cameras alone are only there to work.
        families = {o: [x for x in (o, *o.children_recursive) if x.type in SHAPES] for o in sorted((o for o in inside if o.parent not in inside), key=lambda o: o.name)}
        families = {o: shapes for o, shapes in families.items() if shapes}
        for o in layer.objects:
            o.select_set(False)
        for x in (x for shapes in families.values() for x in shapes):
            realize(x)
            x.select_set(True)
            layer.objects.active = x
        if families:
            # Modifiers applied, curves and texts made into faces.
            bpy.ops.object.convert(target="MESH")
        for o, family in families.items():
            wrong = self.wrong(family)
            try:
                for x in family if not wrong else ():
                    self.dress(o, x, detail)
            except Exception as why:
                # One that Blender cannot work out does not hold back the others.
                traceback.print_exc()
                wrong = [f"Blender s'est arrêté sur lui : {why}"]
            if wrong:
                self.refused.append(dict(name=o.name, reasons=wrong))
            else:
                self.models.append(o)

    def wrong(self, family):
        """Why it cannot go, in words for whoever made it."""
        out = [] if any(x.type == "MESH" and len(x.data.polygons) for x in family) else ["il n'a aucune face"]
        for m in {s.material for x in family for s in x.material_slots if s.material}:
            for i in {n.image for n in upstream(end(m)) if n.type == "TEX_IMAGE" and n.image and n.image.source == "FILE"}:
                path = os.path.normpath(bpy.path.abspath(i.filepath, library=i.library))
                if not i.size[0]:
                    out.append(f"l'image « {i.name} » de la matière « {m.name} » est introuvable, ou ne se lit pas : {path}")
                elif not i.packed_file:
                    self.files.add(path)
        return sorted(out)

    def dress(self, o, x, detail):
        """Leaves a shape with materials that Unreal can take, and writes down what they say."""
        if x.type != "MESH" or not len(x.data.polygons):
            return
        if x.data.users > 1:
            x.data = x.data.copy()
        for s in x.material_slots:
            m, s.link = s.material, "DATA"
            s.material = m
        # Those that its faces wear: a slot may be there for nothing, or missing.
        index = np.empty(len(x.data.polygons), np.int32)
        x.data.polygons.foreach_get("material_index", index)
        slots = [x.data.materials[k] if k < len(x.data.materials) else None for k in np.unique(index)]
        worn = sorted({m for m in slots if m}, key=lambda m: m.name)
        for m in worn:
            if lost(m):
                self.remarks.append(f"{o.name} : Unreal ne montre pas {' ni '.join(lost(m))} de la matière « {m.name} »")
        said = {m: read(m) for m in worn}
        sides = not closed(x.data)
        both = {m: sides and not m.use_backface_culling for m in worn}
        if None in slots or None in said.values():
            painted = paint(x, detail, self.pictures.largest)
            said, both = {x.data.materials[0]: painted}, {x.data.materials[0]: sides and (any(both.values()) or not both)}
        else:
            # The one Blender draws with.
            for u in [u.name for u in x.data.uv_layers if not u.active_render]:
                x.data.uv_layers.remove(x.data.uv_layers[u])
        for m, channels in said.items():
            if m not in self.looks:
                self.looks[m] = self.pictures.look(m.name, channels, both[m])
            self.looks[m]["sides"] |= both[m]

    def write(self, folder, prefix, note):
        """One file a model: its shape and the names of its materials. Their pictures go on their own. note: what else the model depends on."""
        for m, look in self.looks.items():
            m.name = "M_" + plain(m.name)
            look["name"] = plain(m.name)
            if m.node_tree:
                m.node_tree.nodes.clear()
        for o in self.models:
            place = o.matrix_world.copy()
            place.translation = 0, 0, 0
            o.matrix_world = place
            family = {o, *o.children_recursive}
            for x in bpy.context.view_layer.objects:
                x.select_set(x in family)
            name = prefix + plain(o.name)
            path = os.path.join(folder, name + ".glb")
            bpy.ops.export_scene.gltf(
                filepath=path, export_format="GLB", use_selection=True, export_animations=False, export_skins=False, export_morph=False, export_image_format="NONE",
                export_vertex_color="NONE", export_copyright=note,
            )  # fmt: skip
            count, worn = 0, set()
            for x in (x for x in family if x.type == "MESH"):
                x.data.calc_loop_triangles()
                count += len(x.data.loop_triangles)
                worn |= {self.looks[m]["name"] for m in x.data.materials if m in self.looks}
            yield name, path, count, sorted(worn)
