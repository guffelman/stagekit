import hashlib
from pathlib import Path

import bpy
import numpy as np

from .nodes import show

DARK = (0.03, 0.03, 0.035, 1)
CLOSE = (0.012, 0.03)
WIDE = (0.03, 0.09)


def ready_renderer(samples=16):
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.samples = samples
    scene.cycles.use_denoising = False
    preferences = bpy.context.preferences.addons["cycles"].preferences
    preferences.compute_device_type = {"Darwin": "METAL"}.get(bpy.app.build_platform.decode(), "NONE")
    preferences.get_devices()
    for device in preferences.devices:
        device.use = True
    scene.cycles.device = "GPU"
    settings = scene.render.bake
    settings.use_selected_to_active, settings.use_clear = True, False
    return settings


def unwrap(lows, angle=66, margin=0.0015, larger=None):
    bpy.ops.object.select_all(action="DESELECT")
    for low in lows:
        low.select_set(True)
        while low.data.uv_layers:
            low.data.uv_layers.remove(low.data.uv_layers[0])
        low.data.uv_layers.new(name="UVMap")
    bpy.context.view_layer.objects.active = lows[0]
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=np.radians(angle), island_margin=margin, area_weight=0.2, correct_aspect=True, scale_to_bounds=False)
    bpy.ops.object.mode_set(mode="OBJECT")
    if larger:
        for low in lows:
            enlarge(low, larger(low))
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.uv.select_all(action="SELECT")
        bpy.ops.uv.pack_islands(rotate=True, margin=margin)
        bpy.ops.object.mode_set(mode="OBJECT")


def enlarge(low, share):
    layer = low.data.uv_layers.active.data
    places = np.empty(len(layer) * 2, np.float32)
    layer.foreach_get("uv", places)
    layer.foreach_set("uv", places * share)


def picture(name, size, fill):
    image = bpy.data.images.new(name, size, size, alpha=True)
    image.generated_color = fill
    return image


def pixels_of(image):
    out = np.empty(image.size[0] * image.size[1] * 4, np.float32)
    image.pixels.foreach_get(out)
    return out.reshape(-1, 4)


def painted(pairs, target, kind, image, reach):
    target.image = image
    settings = bpy.context.scene.render.bake
    for high, low in pairs:
        for material in high.data.materials:
            show(material, kind)
        low.hide_render = False
        settings.cage_extrusion, settings.max_ray_distance = reach(low)
        bpy.ops.object.select_all(action="DESELECT")
        high.select_set(True)
        low.select_set(True)
        bpy.context.view_layer.objects.active = low
        bpy.ops.object.bake(type="EMIT")
        low.hide_render = True
        for material in high.data.materials:
            show(material, "color")
    return image


def finished(material, color, shine, is_cut):
    nodes, links = material.node_tree.nodes, material.node_tree.links
    shader = nodes["Principled BSDF"]
    base = nodes["target"]
    base.image = color
    links.new(base.outputs[0], shader.inputs["Base Color"])
    shader.inputs["Roughness"].default_value = 1
    shader.inputs["Specular IOR Level"].default_value = 0.5 if shine else 0
    if shine:
        extra = nodes.new("ShaderNodeTexImage")
        extra.image = shine
        links.new(extra.outputs[0], shader.inputs["Specular Tint"])
    if is_cut:
        cut = nodes.new("ShaderNodeMath")
        cut.operation = "GREATER_THAN"
        cut.inputs[1].default_value = 0.5
        links.new(base.outputs[1], cut.inputs[0])
        links.new(cut.outputs[0], shader.inputs["Alpha"])
    material.use_backface_culling = not is_cut


def shape_of(thing, with_uvs):
    points = np.empty(len(thing.data.vertices) * 3, np.float32)
    thing.data.vertices.foreach_get("co", points)
    out = np.round(points, 5).tobytes()
    if with_uvs:
        uvs = np.empty(len(thing.data.loops) * 2, np.float32)
        thing.data.uv_layers.active.data.foreach_get("uv", uvs)
        out += np.round(uvs, 5).tobytes()
    return out


def look_of(material):
    def value(socket):
        now = getattr(socket, "default_value", None)
        return tuple(now) if hasattr(now, "__len__") and not isinstance(now, str) else now
    return repr([(node.bl_idname, [value(socket) for socket in node.inputs]) for node in material.node_tree.nodes])


def key_of(pairs, *settings):
    key = hashlib.sha256(repr(settings).encode())
    for path in sorted(Path(__file__).parent.glob("*.*")):
        key.update(path.read_bytes())
    for high, low in pairs:
        key.update(" ".join(map(look_of, high.data.materials)).encode())
        key.update(shape_of(high, False) + shape_of(low, True))
    return key.hexdigest()[:20]


def kept(folder, key, name, size, fill, make):
    path = Path(folder) / f"{name} {key}.npy" if folder else None
    if path and path.exists():
        image = picture(name, size, fill)
        image.pixels.foreach_set(np.load(path).astype(np.float32).ravel() / 255)
        return image
    image = make(picture(name, size, fill))
    if path:
        path.parent.mkdir(parents=True, exist_ok=True)
        np.save(path, np.round(np.clip(pixels_of(image), 0, 1) * 255).astype(np.uint8))
    return image


def bake(pairs, name, size, kinds=("color",), margin=8, reach=lambda _: WIDE, folder=None):
    key = key_of(pairs, name, size, margin, [reach(low) for _, low in pairs])
    done = lambda kind, title, wide, fill: kept(folder, key, title, wide, fill, lambda image: painted(pairs, target, kind, image, reach))
    settings = ready_renderer()
    settings.margin = margin
    material = bpy.data.materials.new(name)
    material.use_nodes = True
    target = material.node_tree.nodes.new("ShaderNodeTexImage")
    target.name = "target"
    material.node_tree.nodes.active = target
    for _, low in pairs:
        low.hide_render = True
        low.data.materials.clear()
        low.data.materials.append(material)
    color = done("color", name, size, DARK)
    shine = done("shine", f"{name} shine", size // 2, (0, 0, 0, 1)) if "shine" in kinds else None
    if "alpha" in kinds:
        cut = pixels_of(done("alpha", f"{name} alpha", size, (0, 0, 0, 1)))
        mixed = pixels_of(color)
        mixed[:, 3] = cut[:, 0]
        color.alpha_mode = "CHANNEL_PACKED"
        color.pixels.foreach_set(mixed.ravel())
    for image in (color, shine):
        if image:
            image.update()
            image.pack()
    for _, low in pairs:
        low.hide_render = False
    finished(material, color, shine, "alpha" in kinds)
    return color
