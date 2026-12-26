import sys

import bpy

rig = bpy.data.objects["Armature"]
for thing in bpy.context.scene.objects:
    thing.select_set(thing == rig)
bpy.ops.export_scene.gltf(filepath=sys.argv[-1], export_format="GLB", use_selection=True, export_yup=True,
                          export_animations=True, export_animation_mode="ACTIONS",
                          export_force_sampling=True, export_optimize_animation_size=False)
