import bpy, sys
scene = bpy.context.scene
for thing in scene.objects:
    if thing.type == 'ARMATURE':
        thing.data.pose_position = 'POSE'
bpy.ops.export_scene.gltf(
    filepath=sys.argv[-1], export_format='GLB', export_yup=True, export_animations=True,
    export_animation_mode='SCENE', export_anim_scene_split_object=False, export_frame_range=True,
    export_force_sampling=True, export_frame_step=1, export_optimize_animation_size=False,
    export_anim_slide_to_zero=True, export_materials='NONE', export_skins=True)
