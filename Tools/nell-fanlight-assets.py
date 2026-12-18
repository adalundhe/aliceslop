"""Import the Blender emitter, boot contact falloff and indirect surface."""
from pathlib import Path
import unreal as u
lib = u.EditorAssetLibrary
mel = u.MaterialEditingLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
path = '/Game/Orra'
a = u.AssetImportTask()
a.filename = str(Path(__file__).resolve().parents[1]/'Art/Surfaces/NellFanlight.png')
a.destination_path = path + '/Scans'
a.automated = a.replace_existing = True
tools.import_asset_tasks([a])
assert a.imported_object_paths
tex = lib.load_asset(path+'/Scans/NellFanlight')
assert tex
tex.set_editor_property('srgb', True)
tex.set_editor_property('never_stream', True)
tex.set_editor_property('compression_settings', u.TextureCompressionSettings.TC_DEFAULT)
assert lib.save_loaded_asset(tex, False)

name = 'M_YardContact'
asset = path + '/' + name
m = lib.load_asset(asset) if lib.does_asset_exist(asset) else tools.create_asset(name,path,u.Material,u.MaterialFactoryNew())
mel.delete_all_material_expressions(m)
m.set_editor_property('two_sided', True)
m.set_editor_property('blend_mode',u.BlendMode.BLEND_TRANSLUCENT)
m.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
v = mel.create_material_expression(m,u.MaterialExpressionVertexColor,-640,0)
assert mel.connect_material_property(v,'A',u.MaterialProperty.MP_OPACITY)
black = mel.create_material_expression(m,u.MaterialExpressionConstant,-640,-200)
black.set_editor_property('r',0.)
assert mel.connect_material_property(black,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
assert lib.save_loaded_asset(m, False)
import runpy
runpy.run_path(str(Path(__file__).with_name('nell-yard-bounce.py')))
u.log('FANLIGHT_ASSETS ready')
