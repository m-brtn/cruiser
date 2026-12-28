"""Export the existing Saltwind film cyclorama without the cradle or the light fixtures.

blender -b --factory-startup --python-exit-code 1 -P tools/assets/import_menu_stage.py -- ../saltmarsh
"""
import sys
from pathlib import Path

import bpy

root = Path(sys.argv[sys.argv.index("--") + 1]).resolve()
sys.path.insert(0, str(root / "docs/squall-33/film"))
import stage

bpy.ops.wm.read_factory_settings(use_empty=True)
stage.studio()
obj = bpy.data.objects["Cyclorama"]
obj.select_set(True)
bpy.context.view_layer.objects.active = obj
target = Path(__file__).resolve().parents[2] / "assets_src/menu/cyclorama.glb"
bpy.ops.export_scene.gltf(filepath=str(target), use_selection=True, export_format="GLB",
                          export_texcoords=False, export_normals=True)
