"""Build Nell's single forward OCIO display transform in UE 5.9's Python editor."""
from hashlib import sha256
from pathlib import Path
import json

import unreal as u


PROJECT = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
SOURCE = Path('Color/NellAgX/config.ocio')
FOLDER, NAME = '/Game/Orra/Color', 'OCIO_NellAgX'
SPACE, DISPLAY, VIEW = 'Linear Rec.709', 'sRGB', 'Nell AgX'


def build():
    # The headless Blender check pins all dependencies, including the two LUTs.
    report = PROJECT / 'Saved/NellAgX/verification.json'
    if not report.is_file():
        raise RuntimeError('Run Tools/nell-agx-reference.py in Blender first.')
    checked = json.loads(report.read_text())
    files = ('config.ocio', 'AgX_Base_sRGB.cube', 'luminance_compensation_bt2020.cube')
    for name in files:
        source = PROJECT / SOURCE.parent / name
        if sha256(source.read_bytes()).hexdigest() != checked['bundle_sha256'][name]:
            raise RuntimeError(f'OCIO source changed since verification, rerun the Blender check for {name}')

    lib = u.EditorAssetLibrary
    if lib.does_asset_exist(f'{FOLDER}/{NAME}'):
        asset = lib.load_asset(f'{FOLDER}/{NAME}')
    else:
        factory = u.load_class(None, '/Script/OpenColorIOEditor.OpenColorIOConfigurationFactoryNew')
        if not factory:
            raise RuntimeError('Enable OpenColorIO and run under the Unreal editor with OpenColorIOEditor loaded.')
        asset = u.AssetToolsHelpers.get_asset_tools().create_asset(
            NAME, FOLDER, u.OpenColorIOConfiguration, u.new_object(factory))
    if not isinstance(asset, u.OpenColorIOConfiguration):
        raise RuntimeError(f'Cannot load or create {FOLDER}/{NAME} as an OCIO configuration.')

    asset.set_editor_property('configuration_file', u.FilePath(file_path=SOURCE.as_posix()))
    asset.reload_existing_colorspaces()
    spaces = [s for s in asset.get_all_color_spaces() if s.color_space_name == SPACE]
    views = [v for v in asset.get_all_display_views() if (v.display, v.view) == (DISPLAY, VIEW)]
    if len(spaces) != 1 or len(views) != 1:
        raise RuntimeError(f'UE cannot resolve the unique {SPACE} to {DISPLAY} / {VIEW} transform.')
    asset.set_editor_property('desired_color_spaces', spaces)
    asset.set_editor_property('desired_display_views', views)
    asset.reload_existing_colorspaces(True)
    if ([s.color_space_name for s in asset.desired_color_spaces] != [SPACE] or
            [(v.display, v.view) for v in asset.desired_display_views] != [(DISPLAY, VIEW)]):
        raise RuntimeError('OCIO display transform was lost during the forced reload.')
    if not lib.save_loaded_asset(asset, False):
        raise RuntimeError(f'Could not save {asset.get_path_name()}')
    u.log(f'NELL_OCIO_SAVED {asset.get_path_name()} {SPACE} -> {DISPLAY} / {VIEW}')


build()
