import math, bpy
from bpy_extras.anim_utils import action_get_channelbag_for_slot

GAME_SPEED, LONGEST_MOVE, ALIKE = 30, 3000, 0.01

def is_animated(curve):
    values = {point.co.y for point in curve.keyframe_points}
    return len(values) > 1 or bool(curve.modifiers)

def moving_nodes(tree):
    data = tree.animation_data
    if data is None:
        return set()
    bag = action_get_channelbag_for_slot(data.action, data.action_slot) if data.action else None
    curves = list(data.drivers) + [curve for curve in (bag.fcurves if bag else ()) if is_animated(curve)]
    return {tree.nodes.get(curve.data_path.split('"')[1]) for curve in curves if curve.data_path.startswith('nodes["')}

def node_into(socket):
    node = socket.links[0].from_node if socket.links else None
    return node_into(node.inputs[0]) if node and node.type == 'REROUTE' else node

def mapped_picture(socket):
    picture = node_into(socket)
    mapping = node_into(picture.inputs['Vector']) if picture and picture.type == 'TEX_IMAGE' else None
    return (picture, mapping) if mapping and mapping.type == 'MAPPING' and mapping.vector_type == 'POINT' else (None, None)

def place_of(mapping):
    move, turn, size = (mapping.inputs[name].default_value for name in ('Location', 'Rotation', 'Scale'))
    return move[0], move[1], turn[2], size[0], size[1], turn[0], turn[1]

def play(mappings):
    scene = bpy.context.scene
    now, speed = scene.frame_current, scene.render.fps / scene.render.fps_base / GAME_SPEED
    count = round((scene.frame_end + 1 - scene.frame_start) / speed)
    places = {mapping: [] for mapping in mappings}
    for step in range(count + 1):
        frame = scene.frame_start + step * speed
        scene.frame_set(int(frame), subframe=frame % 1)
        for mapping in mappings:
            places[mapping].append(place_of(mapping))
    scene.frame_set(now)
    return places

def can_move(places):
    first = places[0]
    if not first[3] or not first[4]:
        return False
    is_turned = any(place[2] for place in places)
    is_even = all(abs(place[3] / first[3] - place[4] / first[4]) < 0.001 for place in places)
    return (is_even or not is_turned) and not any(place[5] or place[6] for place in places)

def distance(one, other, repeats):
    slides = [one[0] - other[0], one[1] - other[1]]
    if repeats:
        slides = [slide - round(slide) for slide in slides]
    turn = (one[2] - other[2]) / math.tau
    return max(map(abs, (*slides, turn - round(turn), one[3] - other[3], one[4] - other[4])))

def looped(places, repeats):
    first, last, count = places[0], places[-1], len(places) - 1
    pace = [(end - start) / count for start, end in zip(first, last)]
    steady = [tuple(start + step * at for start, step in zip(first, pace)) for at in range(LONGEST_MOVE + 1)]
    is_steady = not pace[3] and not pace[4] and all(max(abs(a - b) for a, b in zip(*pair)) < 0.0001 for pair in zip(places, steady))
    played = steady if is_steady else places
    order = 1 if is_steady else -1
    gap, at = min((round(distance(first, played[at], repeats), 3), at * order) for at in range(1, len(played)))
    return played[:abs(at) + 1] if gap <= ALIKE else places

def rows_of(places):
    first = places[0]
    return [value for place in places for value in (*place[:3], place[3] / first[3], place[4] / first[4])]

def color_sockets(material):
    shader = shader_of(material)
    named = (('color', COLOR_INPUTS.get(shader.type, ''), needs_bake), ('light', 'Emission Color', needs_glow))
    return [(key, shader.inputs[name], bakes(material)) for key, name, bakes in named if name in shader.inputs]

def carry_moves(material, places):
    lost = moving_nodes(material.node_tree) & {shader_of(material), *sources(output_of(material).inputs['Surface'])}
    moves, carried, baked = {}, set(), set()
    for key, socket, is_baked in color_sockets(material):
        picture, mapping = mapped_picture(socket)
        if is_baked:
            baked.update(sources(socket))
        elif mapping in lost and can_move(places[mapping]):
            carried.add(mapping)
            moves[key] = rows_of(looped(places[mapping], picture.extension == 'REPEAT'))
            mapping['moved_size'] = places[mapping][0][3:5]
    if moves:
        material['moves'] = moves
    return lost - (carried - baked)

def move_pictures():
    shown = [thing for thing in bpy.context.scene.objects if thing.type == 'MESH' and thing.visible_get()]
    used = dict.fromkeys(slot.material for thing in shown for slot in thing.material_slots)
    materials = [material for material in used if shader_of(material) and moving_nodes(material.node_tree)]
    if not materials:
        return
    mappings = {mapped_picture(socket)[1] for material in materials for key, socket, is_baked in color_sockets(material)}
    places = play(mappings - {None})
    notes = []
    for material in materials:
        names = sorted(node.label or node.bl_label for node in carry_moves(material, places))
        if names:
            notes.append(f'{material.name}: {", ".join(names)} changes over time in Blender, but stays still in the game')
    if notes:
        bpy.context.scene['notes'] = '\n'.join(notes)

def settle_pictures():
    for material in bpy.data.materials:
        nodes = material.node_tree.nodes if 'moves' in material else ()
        moved = [node for node in nodes if 'moved_size' in node]
        if moved:
            material.node_tree.animation_data_clear()
        for mapping in moved:
            mapping.inputs['Location'].default_value = mapping.inputs['Rotation'].default_value = (0, 0, 0)
            mapping.inputs['Scale'].default_value = (*mapping['moved_size'], 1)
