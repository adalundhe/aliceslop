"""UE Custom nodes include the project shader and call one typed function."""
from pathlib import Path
import re

DIRECTORY = Path(__file__).resolve().parents[1]/'AliceSlop/Shaders/Private'
ENTRY = {
    'NG03 previous local displacement': ('NellMotion','NellStrandHistory','Parameters, Chart, DeltaYZ'),
    'NP01 previous local displacement': ('NellMotion','NellFaceHistory','Parameters, DeltaYZ'),
    'Projected fibre radius': ('NellMotion','NellFibreRadius','Parameters, Chart, Shaft, FocalPx, Radial'),
    'Projected fibre coverage': ('NellMotion','NellFibreCoverage','Parameters, Chart, Shaft, FocalPx, Pigment'),
    'NP01 facial tubes': ('NellFibre','NellFacialTubes','Chart'),
    'NL01 solid Chestnut': ('NellFibre','NellSolidChestnut','Chart'),
    'Free strands and feathered roots': ('NellFibre','NellFeatheredRoots','Chart, Dye'),
    'Fibre cross section': ('NellFibre','NellCrossSection','Parameters, ViewDir'),
    'NG03 strand coordinate': ('NellFibre','NellStrandCoordinate','PackedDye'),
    'NG03 Scattered fibres': ('NellFibre','NellScattered','PackedDye'),
    'NG03 Night strand pigment': ('NellFibre','NellNightDye','PackedDye, Shade, FlyColor'),
    'Night dye integral': ('NellFibre','NellDyeIntegral','HighReturn'),
    'NP01 lower tear margin': ('NellFibre','NellLowerMargin','Tube, Dye'),
    'Projected fibre footprint': ('NellFibre','NellFootprint','FocalPx, DepthCM, Shaft, Chart'),
    'Pigmented fibre return': ('NellFibre','NellFibreReturn','DyeRGB, HighReturn, Average, Coverage, Loose'),
    'Night hair projected coverage': ('NellFibre','NellWideCoverage','FocalPx, DepthCM, Upper, Span'),
    'NL01 Along the lock': ('NellFibre','NellLockGrain','Parameters, Chart, LockXY, Wide, PosedCm'),
    'NL01 Fibre relief': ('NellFibre','NellLockNormal','Grain, SectionN, Coverage'),
    'Chestnut melanin': ('NellFibre','NellMelanin','Grain, Dye, Undercoat, Coverage'),
    'Chestnut forward scatter': ('NellFibre','NellForwardScatter','Parameters, Incident, ToCamera, Pigment, Bundle, Coverage'),
    'Chestnut scattered light': ('NellFibre','NellCoatWidth','Grain, R, Wet'),
    'Chestnut soft reflections': ('NellFibre','NellReflections','Grain, R, Coverage'),
}


def binding(label):
    stem, name, args = ENTRY[label]
    shader = DIRECTORY / (stem+'.ush')
    source = shader.read_text()
    declaration = re.search(r'^float[234]? '+re.escape(name)+r'\(([^)]*)\)\s*\{', source, re.MULTILINE)
    if not declaration or '#pragma once' not in source:
        raise ValueError(f'{shader} missing {name}')
    if ', '.join(pin.split()[-1] for pin in declaration.group(1).split(',')) != args:
        raise ValueError(f'{shader} mismatched inputs for {name}')
    return ['/Project/Private/'+shader.name], f'return {name}({args});', source


def wire(expression, function):
    label = expression.get_editor_property('description')
    if ENTRY[label][1] != function:
        raise ValueError(f'{label} mismatched entry {function}')
    files, call, _ = binding(label)
    expression.set_editor_property('include_file_paths', files)
    expression.set_editor_property('code', call)


def verify(expression):
    label = expression.get_editor_property('description')
    files, call, source = binding(label)
    if list(expression.get_editor_property('include_file_paths')) != files:
        raise ValueError(f'{label} missing project shader {files[0]}')
    if expression.get_editor_property('code').strip() != call:
        raise ValueError(f'{label} must call {call}')
    return source


def check_asset(payload):
    # Cheap editor-package preflight only. The UE graph validator separately
    # verifies each live connection so a disconnected expression cannot pass.
    if b'MaterialExpressionPreviousFrameSwitch' not in payload:
        raise ValueError('M_YardHair missing previous-frame switch')
    for label, (_, function, _) in ENTRY.items():
        if function == 'NellFaceHistory':
            continue  # Direct callers are the face, lip, mouth and eye graphs.
        includes, call, _ = binding(label)
        if any(s.encode('ascii') not in payload for s in [*includes, call]):
            raise ValueError(f'M_YardHair missing {label} in {includes[0]}')


if __name__ == '__main__':
    import sys
    try:
        check_asset(Path(sys.argv[1]).read_bytes())
    except (ValueError, OSError) as exc:
        raise SystemExit(str(exc))
