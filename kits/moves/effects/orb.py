import random
from math import pi, radians, sin, sqrt

import bmesh
import bpy
from mathutils import Matrix, Vector

FRAMES, SIZE, TILES = 24, 512, 620


def linked(tree, kind, **values):
    node = tree.nodes.new(kind)
    for name, value in values.items():
        node.inputs[name].default_value = value
    return node


def maths(tree, kind, first, second):
    node = tree.nodes.new("ShaderNodeMath")
    node.operation = kind
    for at, value in enumerate((first, second)):
        if isinstance(value, (int, float)):
            node.inputs[at].default_value = value
        else:
            tree.links.new(value, node.inputs[at])
    return node.outputs[0]


def arcs(tree, scale, thin):
    spot = tree.nodes.new("ShaderNodeTexCoord").outputs["Object"]
    bend = linked(tree, "ShaderNodeTexNoise", Scale=scale * 1.3, Detail=4.0)
    bend.noise_dimensions = "4D"
    tree.links.new(spot, bend.inputs["Vector"])
    shift = tree.nodes.new("ShaderNodeVectorMath")
    shift.operation = "MULTIPLY_ADD"
    shift.inputs[1].default_value = (0.55, 0.55, 0.55)
    tree.links.new(bend.outputs["Color"], shift.inputs[0])
    tree.links.new(spot, shift.inputs[2])
    web = linked(tree, "ShaderNodeTexVoronoi", Scale=scale)
    web.voronoi_dimensions, web.feature = "3D", "DISTANCE_TO_EDGE"
    tree.links.new(shift.outputs["Vector"], web.inputs["Vector"])
    line = maths(tree, "SUBTRACT", 1.0, maths(tree, "DIVIDE", web.outputs["Distance"], thin))
    return maths(tree, "MAXIMUM", line, 0.0), bend


def eaten(tree, amount, seed):
    noise = linked(tree, "ShaderNodeTexNoise", Scale=2.2, Detail=5.0)
    noise.noise_dimensions = "4D"
    noise.inputs["W"].default_value = seed
    tree.links.new(tree.nodes.new("ShaderNodeTexCoord").outputs["Object"], noise.inputs["Vector"])
    left = maths(tree, "MULTIPLY", maths(tree, "SUBTRACT", noise.outputs["Fac"], amount.outputs[0]), 9.0)
    return maths(tree, "MINIMUM", maths(tree, "MAXIMUM", left, 0.0), 1.0)


def tile_mesh():
    mesh, build = bpy.data.meshes.new("Tile"), bmesh.new()
    bmesh.ops.create_cube(build, size=1)
    uvs = build.loops.layers.uv.new("uv")
    for face in build.faces:
        for loop, uv in zip(face.loops, ((0, 0), (1, 0), (1, 1), (0, 1))):
            loop[uvs].uv = uv
    build.to_mesh(mesh)
    return mesh


def tile_look():
    look = bpy.data.materials.new("Tile")
    look.use_nodes = True
    tree = look.node_tree
    tree.nodes.clear()
    split = tree.nodes.new("ShaderNodeSeparateXYZ")
    tree.links.new(tree.nodes.new("ShaderNodeTexCoord").outputs["UV"], split.inputs[0])
    sides = [maths(tree, "ABSOLUTE", maths(tree, "SUBTRACT", split.outputs[axis], 0.5), 0.0) for axis in (0, 1)]
    away = maths(tree, "MAXIMUM", *sides)
    info = tree.nodes.new("ShaderNodeObjectInfo")
    heat = tree.nodes.new("ShaderNodeSeparateColor")
    tree.links.new(info.outputs["Color"], heat.inputs[0])
    edge = maths(tree, "GREATER_THAN", away, 0.44)
    lit = maths(tree, "MULTIPLY", edge, maths(tree, "ADD", heat.outputs[0], 0.30))
    glow = maths(tree, "ADD", lit, maths(tree, "MULTIPLY", heat.outputs[0], 0.22))
    ring = maths(tree, "GREATER_THAN", maths(tree, "SINE", maths(tree, "MULTIPLY", away, 38.0), 0.0), 0.62)
    gap = maths(tree, "GREATER_THAN", maths(tree, "ADD", sides[1], split.outputs[0]), 0.62)
    rune = maths(tree, "MULTIPLY", maths(tree, "MULTIPLY", ring, gap), heat.outputs[1])
    rune = maths(tree, "MULTIPLY", rune, maths(tree, "LESS_THAN", away, 0.36))
    join = tree.nodes.new("ShaderNodeCombineColor")
    tree.links.new(glow, join.inputs[0])
    tree.links.new(rune, join.inputs[1])
    light, out = linked(tree, "ShaderNodeEmission", Strength=1.0), tree.nodes.new("ShaderNodeOutputMaterial")
    tree.links.new(join.outputs[0], light.inputs["Color"])
    tree.links.new(light.outputs[0], out.inputs["Surface"])
    return look


def tiles():
    mesh = tile_mesh()
    mesh.materials.append(tile_look())
    made = []
    for at in range(TILES):
        high = 1 - 2 * (at + 0.5) / TILES
        turn = at * pi * (3 - sqrt(5))
        out = Vector((sqrt(1 - high * high) * sin(turn + pi / 2), sqrt(1 - high * high) * sin(turn), high))
        tile = bpy.data.objects.new(f"Tile{at}", mesh)
        bpy.context.collection.objects.link(tile)
        patch = 0.5 + 0.25 * (sin(out.x * 4.1 + 1.3) + sin(out.y * 3.7 + out.z * 4.6))
        made.append({"tile": tile, "out": out, "size": random.uniform(0.085, 0.165), "goes": 0.05 + 0.55 * patch + random.uniform(-0.1, 0.12),
                     "axis": Vector((random.gauss(0, 1), random.gauss(0, 1), random.gauss(0, 1))).normalized(),
                     "rune": random.random() < 0.34, "speed": random.uniform(0.25, 0.75), "roll": random.choice((0, pi / 2, pi, pi * 1.5))})
    return made


def pose_tiles(made, share):
    for one in made:
        free = max(share - one["goes"], 0) / 0.42
        heat = max(1 - abs(share - one["goes"]) / 0.13, 0)
        size = one["size"] * max(1 - free, 0) ** 0.7
        spot = one["out"] * (0.92 + one["speed"] * free * 0.42) + Vector((0, 0, 0.16 * free * free))
        facing = one["out"].to_track_quat("Z", "Y").to_matrix().to_4x4()
        spin = Matrix.Rotation(free * 3.2, 4, one["axis"]) @ facing @ Matrix.Rotation(one["roll"], 4, "Z")
        one["tile"].matrix_world = Matrix.Translation(spot) @ spin @ Matrix.Diagonal((size, size, size * 0.6, 1))
        one["tile"].hide_render = size < 0.004
        one["tile"].color = (heat, (0.75 + 0.25 * heat) if one["rune"] else 0, 0, 1)


def shell(name, radius, scale, thin, seed):
    bpy.ops.mesh.primitive_uv_sphere_add(radius=radius, segments=96, ring_count=48)
    made = bpy.context.object
    made.name = name
    bpy.ops.object.shade_smooth()
    look = bpy.data.materials.new(name)
    look.use_nodes, look.surface_render_method = True, "BLENDED"
    look.use_backface_culling = False
    tree = look.node_tree
    tree.nodes.clear()
    gone = tree.nodes.new("ShaderNodeValue")
    web, bend = arcs(tree, scale, thin)
    edge = linked(tree, "ShaderNodeLayerWeight", Blend=0.28)
    rim = maths(tree, "MULTIPLY", maths(tree, "POWER", edge.outputs["Facing"], 2.6), 0.55)
    level = maths(tree, "MULTIPLY", maths(tree, "ADD", web, rim), eaten(tree, gone, seed))
    light = linked(tree, "ShaderNodeEmission", Color=(0, 0, 1, 1), Strength=1.0)
    mix, clear = tree.nodes.new("ShaderNodeMixShader"), tree.nodes.new("ShaderNodeBsdfTransparent")
    out = tree.nodes.new("ShaderNodeOutputMaterial")
    tree.links.new(level, mix.inputs[0])
    tree.links.new(clear.outputs[0], mix.inputs[1])
    tree.links.new(light.outputs[0], mix.inputs[2])
    tree.links.new(mix.outputs[0], out.inputs["Surface"])
    made.data.materials.append(look)
    return made, gone, bend


def rendered(folder):
    random.seed(5)
    scene = bpy.context.scene
    shells = [shell("outer", 0.86, 1.9, 0.05, 1.0), shell("inner", 0.55, 2.6, 0.07, 5.0)]
    skin = tiles()
    bpy.ops.object.camera_add(location=(0, -6, 0), rotation=(radians(90), 0, 0))
    scene.camera = bpy.context.object
    scene.camera.data.type, scene.camera.data.ortho_scale = "ORTHO", 2.9
    scene.render.engine = "BLENDER_EEVEE"
    scene.eevee.taa_render_samples = 24
    scene.render.resolution_x = scene.render.resolution_y = SIZE
    scene.render.film_transparent = True
    scene.view_settings.view_transform = "Standard"
    scene.render.image_settings.file_format, scene.render.image_settings.color_mode = "PNG", "RGBA"
    for at in range(FRAMES):
        share = at / (FRAMES - 1)
        for side, (made, gone, bend) in zip((1, -1), shells):
            made.rotation_euler = (0.3 * share, 0.2, side * (0.4 + 1.1 * share))
            gone.outputs[0].default_value = 0.12 + 0.62 * share ** 1.4
            bend.inputs["W"].default_value = share * 1.6
        pose_tiles(skin, share)
        scene.render.filepath = str(folder / f"{at:02d}.png")
        bpy.ops.render.render(write_still=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
