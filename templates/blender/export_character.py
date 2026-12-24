import bpy, sys
for thing in bpy.context.scene.objects:
    if thing.type == 'ARMATURE':
        thing.data.pose_position = 'REST'
bpy.ops.export_scene.gltf(
    filepath=sys.argv[-1], export_format='GLB', export_yup=True, export_animations=False,
    export_apply=True, export_skins=True, export_influence_nb=4, export_vertex_color='ACTIVE')
