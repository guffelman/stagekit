import bpy, sys
bpy.ops.export_scene.gltf(
    filepath=sys.argv[-1], export_format='GLB', export_extras=True, export_apply=True,
    export_animations=False, export_yup=True, export_vertex_color='ACTIVE',
    export_lights=True)
