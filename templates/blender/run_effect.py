import runpy
import sys
from pathlib import Path

import bpy

source, target = (Path(word) for word in sys.argv[-2:])
sys.dont_write_bytecode = True
sys.path[:0] = ["@kit@", str(source.parent)]
sys.argv[-1] = str(target.parent)
bpy.ops.wm.read_factory_settings(use_empty=True)
runpy.run_path(str(source), run_name="__main__")
bpy.ops.wm.save_as_mainfile(filepath=str(target))
