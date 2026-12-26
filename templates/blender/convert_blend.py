import bpy, sys
source, target = sys.argv[-2:]
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=source, merge_vertices=True)
for image in bpy.data.images:
    if not image.packed_file and image.has_data:
        image.pack()
bpy.ops.wm.save_as_mainfile(filepath=target, check_existing=False)
