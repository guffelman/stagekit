import bisect, math, bpy

EXPORTED = {'TEX_IMAGE', 'UVMAP', 'TEX_COORD', 'MAPPING', 'RGB', 'REROUTE', 'VERTEX_COLOR', 'ATTRIBUTE'}
COLOR_INPUTS = {'BSDF_PRINCIPLED': 'Base Color', 'EMISSION': 'Color'}
SIZES, WIDTHS = (256, 512, 1024), (4, 40)

def sources(socket):
    for link in socket.links:
        yield link.from_node
        for more in link.from_node.inputs:
            yield from sources(more)

def output_of(material):
    return material.node_tree.get_output_node('CYCLES') if material and material.node_tree else None

def shader_of(material):
    output = output_of(material)
    links = output.inputs['Surface'].links if output else ()
    return links[0].from_node if links else None

def needs_bake(material):
    shader = shader_of(material)
    if shader is None:
        return False
    name = COLOR_INPUTS.get(shader.type)
    return name is None or any(node.type not in EXPORTED for node in sources(shader.inputs[name]))

def add_target(material, picture):
    tree = material.node_tree
    target = tree.nodes.new('ShaderNodeTexImage')
    target.image = picture
    tree.nodes.active = target
    for node in tree.nodes:
        for name in ('Metallic', 'Transmission Weight') if node.type == 'BSDF_PRINCIPLED' else ():
            for link in list(node.inputs[name].links):
                tree.links.remove(link)
            node.inputs[name].default_value = 0
    return target

def show_picture(material, target, uvs):
    tree, shader = material.node_tree, shader_of(material)
    if shader.type not in COLOR_INPUTS:
        shader = tree.nodes.new('ShaderNodeBsdfPrincipled')
        tree.links.new(shader.outputs[0], output_of(material).inputs['Surface'])
    place = tree.nodes.new('ShaderNodeUVMap')
    place.uv_map = uvs
    tree.links.new(place.outputs['UV'], target.inputs['Vector'])
    tree.links.new(target.outputs['Color'], shader.inputs[COLOR_INPUTS[shader.type]])

def unwrap(thing):
    layers = thing.data.uv_layers
    shown = next((layer.name for layer in layers if layer.active_render), None)
    layers.active = layers.new(name='Baked')
    name = layers.active.name
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.reveal()
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.smart_project(angle_limit=math.radians(66), island_margin=0.02)
    bpy.ops.object.mode_set(mode='OBJECT')
    if shown:
        thing.data.uv_layers[shown].active_render = True
    return name

def bake(thing):
    thing.data = thing.data.copy()
    for slot in thing.material_slots:
        slot.material = slot.material.copy() if slot.material else bpy.data.materials.new('blank')
    bpy.ops.object.select_all(action='DESELECT')
    thing.select_set(True)
    bpy.context.view_layer.objects.active = thing
    uvs = unwrap(thing)
    size = SIZES[bisect.bisect(WIDTHS, max(thing.dimensions))]
    materials = [slot.material for slot in thing.material_slots]
    wanted = [material for material in materials if needs_bake(material)]
    for kind in ('EMIT', 'DIFFUSE'):
        own = [material for material in wanted if (shader_of(material).type == 'EMISSION') == (kind == 'EMIT')]
        if not own:
            continue
        picture = bpy.data.images.new(f'{thing.name} {kind.lower()}', size, size)
        targets = {material: add_target(material, picture) for material in materials}
        bpy.ops.object.bake(type=kind, pass_filter={'COLOR'}, margin=8, uv_layer=uvs)
        picture.pack()
        for material in own:
            show_picture(material, targets[material], uvs)

def bake_colors():
    scene = bpy.context.scene
    scene.render.engine, scene.cycles.device, scene.cycles.samples = 'CYCLES', 'CPU', 4
    done = {}
    for thing in [thing for thing in scene.objects if thing.type == 'MESH' and thing.visible_get()]:
        materials = tuple(slot.material for slot in thing.material_slots)
        if not any(needs_bake(material) for material in materials):
            continue
        look = (thing.data, materials)
        if look not in done:
            bake(thing)
            done[look] = thing
            continue
        thing.data = done[look].data
        for slot, baked in zip(thing.material_slots, done[look].material_slots):
            slot.material = baked.material

if bpy.context.object and bpy.context.object.mode != 'OBJECT':
    bpy.ops.object.mode_set(mode='OBJECT')
bake_colors()
