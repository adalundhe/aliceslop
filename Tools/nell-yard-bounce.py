"""Surface-cache-only material for the Yard's indirect lighting volumes."""
import unreal as u

lib = u.EditorAssetLibrary
mel = u.MaterialEditingLibrary
name = 'M_YardBounce'
folder = '/Game/Orra'
asset = folder+'/'+name
tools = u.AssetToolsHelpers.get_asset_tools()
m = lib.load_asset(asset) if lib.does_asset_exist(asset) else tools.create_asset(name, folder, u.Material, u.MaterialFactoryNew())
mel.delete_all_material_expressions(m)
for i, (field, prop) in enumerate([('Reflectance', 'BASE_COLOR'), ('Radiance', 'EMISSIVE_COLOR')]):
    rgb = mel.create_material_expression(m, u.MaterialExpressionVectorParameter, -590, i*260)
    rgb.set_editor_property('parameter_name', field)
    rgb.set_editor_property('default_value', u.LinearColor(0., 0., 0., 1.))
    assert mel.connect_material_property(rgb, '', getattr(u.MaterialProperty,'MP_'+prop))
rough = mel.create_material_expression(m, u.MaterialExpressionConstant,-590,530)
rough.set_editor_property('r',.69)
assert mel.connect_material_property(rough, '', u.MaterialProperty.MP_ROUGHNESS)
assert lib.save_loaded_asset(m,False)
u.log('FANLIGHT_CACHE material ready')
