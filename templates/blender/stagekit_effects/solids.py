import math

import bpy
import numpy as np
from mathutils import Vector

GAME_LIGHT, GLOW = 0.385, 0.62


def smooth(points, count):
    points = np.array(points, float)
    along = np.linspace(0, len(points) - 1, count)
    first = np.clip(along.astype(int), 0, len(points) - 2)
    t = (along - first)[:, None]
    p0, p1 = points[np.maximum(first - 1, 0)], points[first]
    p2, p3 = points[first + 1], points[np.minimum(first + 2, len(points) - 1)]
    return 0.5 * (2 * p1 + (p2 - p0) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t ** 2 + (3 * p1 - p0 - 3 * p2 + p3) * t ** 3)


class Shape:
    def __init__(self):
        self.verts, self.faces, self.uvs = [], [], []

    def grid(self, spots, box):
        rows, columns = spots.shape[:2]
        base, (left, low, right, top) = len(self.verts), box
        self.verts += [tuple(spot) for spot in spots.reshape(-1, 3)]
        for r in range(rows - 1):
            for c in range(columns - 1):
                corners = [(r, c), (r + 1, c), (r + 1, c + 1), (r, c + 1)]
                self.faces.append([base + i * columns + j for i, j in corners])
                self.uvs.append([(left + (right - left) * i / (rows - 1), low + (top - low) * j / (columns - 1)) for i, j in corners])

    def build(self, name, look, sharp):
        mesh = bpy.data.meshes.new(name)
        mesh.from_pydata(self.verts, [], self.faces)
        layer = mesh.uv_layers.new(name="uv")
        layer.data.foreach_set("uv", np.array([uv for face in self.uvs for uv in face]).ravel())
        mesh.materials.append(look)
        thing = bpy.data.objects.new(name, mesh)
        bpy.context.collection.objects.link(thing)
        bpy.context.view_layer.objects.active = thing
        thing.select_set(True)
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.mesh.select_all(action="SELECT")
        bpy.ops.mesh.remove_doubles(threshold=0.00002)
        bpy.ops.mesh.normals_make_consistent(inside=False)
        bpy.ops.object.mode_set(mode="OBJECT")
        bpy.ops.object.shade_smooth_by_angle(angle=math.radians(sharp))
        for modifier in list(thing.modifiers):
            bpy.ops.object.modifier_apply(modifier=modifier.name)
        thing.select_set(False)
        return thing


def turned(profile, count, around, squash=1.0, twist=None):
    line = smooth(profile, count) if count else np.array(profile, float)
    angles = np.linspace(0, 2 * math.pi, around + 1)
    rows = []
    for x, r in line:
        grown = r + (twist(x, angles) if twist else 0)
        rows.append(np.stack([np.full(around + 1, x), np.sin(angles) * grown, np.cos(angles) * grown * squash], 1))
    return np.array(rows)


def swept(path, count, around, flat):
    line = smooth(path, count)
    way = np.gradient(line[:, :2], axis=0)
    way /= np.linalg.norm(way, axis=1)[:, None]
    angles = np.linspace(0, 2 * math.pi, around + 1)
    rows = []
    for (x, y, r), (dx, dy) in zip(line, way):
        ridge = r * (1 + 0.30 * np.maximum(0, np.cos(angles)) ** 6)
        side, up = np.cos(angles) * ridge, np.sin(angles) * r * flat
        rows.append(np.stack([x + dy * side, y - dx * side, up], 1))
    return np.array(rows)


def data_picture(name, pixels):
    image = bpy.data.images.new(name, pixels.shape[1], pixels.shape[0], alpha=True)
    image.colorspace_settings.name = "Non-Color"
    image.pixels = pixels.astype(np.float32).ravel()
    image.pack()
    return image


class Look:
    def __init__(self, name):
        self.made = bpy.data.materials.new(name)
        self.made.use_nodes = True
        self.nodes, self.links = self.made.node_tree.nodes, self.made.node_tree.links
        self.main = self.nodes["Principled BSDF"]
        self.spot = self.node("ShaderNodeTexCoord").outputs["Object"]
        self.uv = self.node("ShaderNodeTexCoord").outputs["UV"]

    def node(self, kind, inputs=None, **settings):
        node = self.nodes.new(kind)
        for key, value in settings.items():
            setattr(node, key, value)
        for key, value in (inputs or {}).items():
            if isinstance(value, bpy.types.NodeSocket):
                self.links.new(value, node.inputs[key])
            else:
                node.inputs[key].default_value = value
        return node

    def noise(self, stretch, scale, detail=6):
        moved = self.node("ShaderNodeMapping", {"Vector": self.spot, "Scale": stretch}).outputs[0]
        return self.node("ShaderNodeTexNoise", {"Vector": moved, "Scale": scale, "Detail": detail}).outputs["Fac"]

    def ramp(self, value, *stops):
        node = self.node("ShaderNodeValToRGB", {"Fac": value})
        while len(node.color_ramp.elements) < len(stops):
            node.color_ramp.elements.new(0.5)
        for element, (at, color) in zip(node.color_ramp.elements, stops):
            element.position, element.color = at, (*color, 1) if isinstance(color, tuple) else (color, color, color, 1)
        return node.outputs["Color"]

    def math(self, how, a, b):
        return self.node("ShaderNodeMath", {0: a, 1: b}, operation=how).outputs[0]

    def mix(self, share, a, b, how="MIX"):
        node = self.node("ShaderNodeMix", data_type="RGBA", blend_type=how)
        for socket, value in ((node.inputs[0], share), (node.inputs[6], a), (node.inputs[7], b)):
            if isinstance(value, bpy.types.NodeSocket):
                self.links.new(value, socket)
            else:
                socket.default_value = value
        return node.outputs[2]

    def finish(self, **inputs):
        for name, value in inputs.items():
            socket = self.main.inputs[name.replace("_", " ")]
            if isinstance(value, bpy.types.NodeSocket):
                self.links.new(value, socket)
            else:
                socket.default_value = value

    def bump(self, height, strength, distance=0.002, normal=None):
        node = self.node("ShaderNodeBump", {"Height": height, "Strength": strength, "Distance": distance})
        if normal:
            self.links.new(normal, node.inputs["Normal"])
        return node.outputs[0]


def worn(look):
    edge = look.node("ShaderNodeNewGeometry").outputs["Pointiness"]
    return look.ramp(edge, (0.50, 0.0), (0.56, 1.0))


def lights():
    scene = bpy.context.scene
    world = bpy.data.worlds.new("world")
    scene.world, world.use_nodes = world, True
    nodes, links = world.node_tree.nodes, world.node_tree.links
    way = nodes.new("ShaderNodeSeparateXYZ")
    links.new(nodes.new("ShaderNodeTexCoord").outputs["Generated"], way.inputs[0])
    size = nodes.new("ShaderNodeMath")
    size.operation = "ABSOLUTE"
    links.new(way.outputs[2], size.inputs[0])
    ramp = nodes.new("ShaderNodeValToRGB")
    links.new(size.outputs[0], ramp.inputs[0])
    for at, color in ((0.0, (0.10, 0.09, 0.15)), (0.45, (0.34, 0.33, 0.44)), (0.78, (1.25, 1.25, 1.35)), (0.93, (0.42, 0.42, 0.52)), (1.0, (0.36, 0.35, 0.46))):
        element = ramp.color_ramp.elements[-int(at)] if at in (0.0, 1.0) else ramp.color_ramp.elements.new(at)
        element.position, element.color = at, (*color, 1)
    links.new(ramp.outputs[0], nodes["Background"].inputs[0])
    nodes["Background"].inputs[1].default_value = 1.0
    for up in (1, -1):
        for y, power in ((0.7, 3.5), (-0.5, 2.0)):
            lamp = bpy.data.objects.new("lamp", bpy.data.lights.new("lamp", "AREA"))
            lamp.data.energy, lamp.data.size, lamp.data.size_y, lamp.data.shape = power, 1.4, 0.35, "RECTANGLE"
            lamp.location = (0.45, y, up * 0.9)
            lamp.rotation_euler = Vector((0, -y, -up * 0.9)).to_track_quat("-Z", "Y").to_euler()
            scene.collection.objects.link(lamp)


def exposed(colors):
    colors = np.clip(colors, 0, 1)
    glow = np.clip((colors[..., 1:].mean(-1) - colors[..., 0]) * 3 - 0.4, 0, 1)[..., None]
    return colors ** 1.5 * GAME_LIGHT * (1 - glow) + colors * GLOW * glow


def baked(thing, look, size):
    scene = bpy.context.scene
    image = bpy.data.images.new(thing.name, *size)
    target = look.node("ShaderNodeTexImage", image=image)
    look.nodes.active = target
    bpy.ops.object.select_all(action="DESELECT")
    thing.select_set(True)
    bpy.context.view_layer.objects.active = thing
    scene.render.bake.margin = 10
    bpy.ops.object.bake(type="COMBINED")
    pixels = np.array(image.pixels[:]).reshape(size[1], size[0], 4)
    pixels[..., :3] = exposed(pixels[..., :3])
    image.pixels = pixels.astype(np.float32).ravel()
    image.pack()
    done = bpy.data.materials.new(thing.name + "_done")
    done.use_nodes = True
    node = done.node_tree.nodes.new("ShaderNodeTexImage")
    node.image = image
    done.node_tree.links.new(node.outputs["Color"], done.node_tree.nodes["Principled BSDF"].inputs["Base Color"])
    return done


def preview(path, spot, scale, size=(1500, 560)):
    scene = bpy.context.scene
    camera = bpy.data.objects.new("camera", bpy.data.cameras.new("camera"))
    camera.data.type, camera.data.ortho_scale, camera.location = "ORTHO", scale, spot
    scene.collection.objects.link(camera)
    scene.camera = camera
    scene.render.resolution_x, scene.render.resolution_y = size
    scene.render.filepath = str(path)
    bpy.ops.render.render(write_still=True)


def sized(part, look, long, broad):
    thing = part.copy()
    thing.data = part.data.copy()
    thing.data.materials.clear()
    thing.data.materials.append(look)
    for vert in thing.data.vertices:
        vert.co.x, vert.co.y, vert.co.z = vert.co.x * long, vert.co.y * broad, vert.co.z * broad
    bpy.context.collection.objects.link(thing)
    return thing


def use_gpu():
    cycles = bpy.context.preferences.addons["cycles"].preferences
    for kind, *_ in cycles.get_device_types(bpy.context):
        if kind == "NONE":
            continue
        cycles.compute_device_type = kind
        cycles.get_devices()
        found = [device for device in cycles.devices if device.type == kind]
        for device in found:
            device.use = True
        if found:
            bpy.context.scene.cycles.device = "GPU"
            return


def started():
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    use_gpu()
    scene.cycles.samples = 96
    scene.view_settings.view_transform = "Standard"
    lights()
