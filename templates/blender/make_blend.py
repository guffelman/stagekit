import bpy, sys
source, target = sys.argv[-2:]
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.fps, scene.render.fps_base = 30, 1.0
bpy.ops.import_scene.gltf(filepath=source, bone_heuristic='BLENDER', merge_vertices=True)
ends = [action.frame_range[1] for action in bpy.data.actions]
scene.frame_start, scene.frame_end = 0, max(1, round(max(ends, default=1)))
scene.frame_set(0)
for thing in scene.objects:
    thing.select_set(False)
    if thing.type == 'ARMATURE':
        thing.show_in_front = True
        thing.data.display_type = 'STICK'
        bpy.context.view_layer.objects.active = thing
for image in bpy.data.images:
    if not image.packed_file and image.has_data:
        image.pack()
bpy.ops.wm.save_as_mainfile(filepath=target, check_existing=False)
