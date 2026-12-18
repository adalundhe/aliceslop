"""Bind the fabric and glove materials to typed project shader calls."""
from pathlib import Path
import re

SHADER = Path(__file__).resolve().parents[1]/'AliceSlop/Shaders/Private/NellTextile.ush'
INCLUDE = '/Project/Private/NellTextile.ush'
ENTRY = {
    'Pressed kid leather': ('NellGloveGrain', 'Parameters, RestXY, RestZ, Luma, PosedCm'),
    'Water coating on glove seams': ('NellGloveWetFilm', 'RestXY, RestZ, Wet'),
    'Rest weave and raised threads': ('NellRaisedThreads', 'Parameters, RestUV, PosedCm, WarpRate, WeftRate, DepthCm, Brocade, GroundCm'),
    'Night Rest weave quarter turn': ('NellWarpTangent', 'Parameters, Chart, PosedCm'),
    'Thread anisotropy': ('NellThreadAnisotropy', 'Aniso'),
    'Dyed fibre sheen': ('NellDyedSheen', 'Parameters, Dye, Fuzz, Nap, ViewDir, SheenWidth, DiffuseWidth'),
}


def binding(label):
    name, args = ENTRY[label]
    source = SHADER.read_text()
    declaration = re.search(r'^float[1234]? '+re.escape(name)+r'\(([^)]*)\)', source, re.MULTILINE)
    if not declaration or ', '.join(x.split()[-1] for x in declaration.group(1).split(',')) != args:
        raise ValueError(f'{SHADER} missing or mismatched inputs for {name}')
    return [INCLUDE], f'return {name}({args});', source


def wire(node, function):
    label = node.get_editor_property('description')
    if ENTRY[label][0] != function:
        raise ValueError(f'Incorrect function for {label}')
    paths, code, _ = binding(label)
    node.set_editor_property('include_file_paths', paths)
    node.set_editor_property('code', code)


def verify(node):
    label = node.get_editor_property('description')
    paths, code, source = binding(label)
    if list(node.get_editor_property('include_file_paths')) != paths or node.get_editor_property('code').strip() != code:
        raise ValueError(f'Incorrect textile shader call for {label}')
    return source
