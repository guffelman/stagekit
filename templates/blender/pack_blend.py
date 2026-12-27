import bpy, shutil, sys
source, target = sys.argv[-2:]
if any(image.source == 'FILE' and not image.packed_file for image in bpy.data.images):
    bpy.ops.file.pack_all()
    bpy.ops.wm.save_as_mainfile(filepath=target, check_existing=False, copy=True)
else:
    shutil.copyfile(source, target)
