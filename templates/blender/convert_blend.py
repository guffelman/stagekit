import bpy, os, sys
source, target = sys.argv[-2:]
bpy.ops.wm.read_factory_settings(use_empty=True)
kind = os.path.splitext(source)[1].lower()
if kind in (".glb", ".gltf"):
    bpy.ops.import_scene.gltf(filepath=source, merge_vertices=True)
else:
    readers = {
        ".fbx": bpy.ops.wm.fbx_import,
        ".obj": bpy.ops.wm.obj_import,
        ".ply": bpy.ops.wm.ply_import,
        ".stl": bpy.ops.wm.stl_import,
        ".usd": bpy.ops.wm.usd_import,
        ".usda": bpy.ops.wm.usd_import,
        ".usdc": bpy.ops.wm.usd_import,
        ".usdz": bpy.ops.wm.usd_import,
    }
    readers[kind](filepath=source)
for image in bpy.data.images:
    if not image.packed_file and image.has_data:
        image.pack()
bpy.ops.wm.save_as_mainfile(filepath=target, check_existing=False)
