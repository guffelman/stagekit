import bpy, sys
for thing in bpy.context.scene.objects:
    if thing.type == 'ARMATURE':
        thing.data.pose_position = 'POSE'
for action in bpy.data.actions:
    if action.use_frame_range and action.use_cyclic:
        action['loops'] = True
bpy.ops.export_scene.gltf(
    filepath=sys.argv[-1], export_format='GLB', export_extras=True, export_yup=True, export_apply=True, export_skins=True,
    export_influence_nb=4, export_vertex_color='ACTIVE', export_animations=True,
    export_animation_mode='ACTIONS', export_rest_position_armature=True, export_force_sampling=True,
    export_frame_step=1, export_optimize_animation_size=False, export_anim_slide_to_zero=True)
