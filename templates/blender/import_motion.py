import bpy, os, sys
source, target = sys.argv[-2:]
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
if os.path.splitext(source)[1].lower() == '.bvh':
    bpy.ops.import_anim.bvh(filepath=source, update_scene_fps=True, update_scene_duration=True)
else:
    bpy.ops.wm.fbx_import(filepath=source)
bpy.ops.export_scene.gltf(
    filepath=target, export_format='GLB', export_yup=True, export_animations=True,
    export_animation_mode='ACTIONS', export_force_sampling=True, export_frame_step=1,
    export_optimize_animation_size=False, export_anim_slide_to_zero=True,
    export_materials='NONE', export_skins=True)
