import json
import struct

import bmesh
import bpy
import numpy as np


def place(along, thick, wide):
    return (along, -wide, thick)


def picture(name, pixels):
    high, wide = pixels.shape[:2]
    image = bpy.data.images.new(name, wide, high, alpha=True)
    image.pixels = pixels.astype(np.float32).ravel()
    image.pack()
    return image


def material(name, pixels):
    made = bpy.data.materials.new(name)
    made.use_nodes = True
    made.surface_render_method = "BLENDED"
    made.use_backface_culling = False
    nodes, links = made.node_tree.nodes, made.node_tree.links
    image = nodes.new("ShaderNodeTexImage")
    image.image = picture(name, pixels)
    links.new(image.outputs["Color"], nodes["Principled BSDF"].inputs["Base Color"])
    links.new(image.outputs["Alpha"], nodes["Principled BSDF"].inputs["Alpha"])
    return made


def rigged(name, joints):
    bones = bpy.data.armatures.new(name)
    rig = bpy.data.objects.new(name, bones)
    bpy.context.collection.objects.link(rig)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="EDIT")
    for joint in joints:
        bone = bones.edit_bones.new(joint)
        bone.head, bone.tail = (0, 0, 0), (0, 0, 0.1)
    bpy.ops.object.mode_set(mode="OBJECT")
    return rig


def skinned(name, rig, look, faces):
    mesh, build = bpy.data.meshes.new(name), bmesh.new()
    uvs, groups = build.loops.layers.uv.new("uv"), build.verts.layers.deform.verify()
    names = [bone.name for bone in rig.data.bones]
    for corners in faces:
        verts = []
        for spot, _, bone in corners:
            vert = build.verts.new(place(*spot))
            vert[groups][names.index(bone)] = 1
            verts.append(vert)
        face = build.faces.new(verts)
        for loop, (_, uv, _) in zip(face.loops, corners):
            loop[uvs].uv = uv
    build.to_mesh(mesh)
    thing = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(thing)
    for bone in names:
        thing.vertex_groups.new(name=bone)
    mesh.materials.append(look)
    thing.parent = rig
    thing.modifiers.new("rig", "ARMATURE").object = rig


def attached(thing, rig, bone):
    for other in rig.data.bones:
        thing.vertex_groups.new(name=other.name)
    thing.vertex_groups[bone].add(range(len(thing.data.vertices)), 1, "REPLACE")
    thing.parent = rig
    thing.modifiers.new("rig", "ARMATURE").object = rig


def loaded(path):
    image = bpy.data.images.load(str(path))
    wide, high = image.size
    pixels = np.empty(wide * high * 4, np.float32)
    image.pixels.foreach_get(pixels)
    bpy.data.images.remove(image)
    return pixels.reshape(high, wide, 4)


def written(path, rig):
    bpy.ops.object.select_all(action="DESELECT")
    for thing in (rig, *rig.children):
        thing.select_set(True)
    bpy.ops.export_scene.gltf(filepath=str(path), export_format="GLB", export_yup=True, export_skins=True,
                              export_animations=False, export_apply=False, use_selection=True)


def glowing(path, rig, tags=None):
    written(path, rig)
    data = path.read_bytes()
    size = struct.unpack_from("<I", data, 12)[0]
    root = json.loads(data[20:20 + size])
    for look in root["materials"]:
        look["extensions"] = {"KHR_materials_unlit": {}}
        if tags and look["name"] in tags:
            look.setdefault("pbrMetallicRoughness", {})["baseColorFactor"] = [1.0, 253 / 255, tags[look["name"]] / 255, 1.0]
        look["alphaMode"], look["doubleSided"] = "BLEND", True
    root["extensionsUsed"] = sorted({*root.get("extensionsUsed", []), "KHR_materials_unlit"})
    text = json.dumps(root).encode()
    text += b" " * (-len(text) % 4)
    rest = data[20 + size:]
    path.write_bytes(struct.pack("<4sIIII", b"glTF", 2, 20 + len(text) + len(rest), len(text), 0x4E4F534A) + text + rest)
