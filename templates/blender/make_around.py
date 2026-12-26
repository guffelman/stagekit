import bpy, sys
source, target = sys.argv[-2:]
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=source)
room = bpy.data.collections.new('Around')
bpy.context.scene.collection.children.link(room)
for thing in bpy.context.scene.objects:
    room.objects.link(thing)
bpy.ops.wm.save_as_mainfile(filepath=target, check_existing=False)
