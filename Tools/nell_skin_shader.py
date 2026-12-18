"""Bind and validate the saved skin shader calls against their source graphs."""
from pathlib import Path
import sys

ART = Path(__file__).resolve().parents[1]/'Art'
sys.path.insert(0,str(ART))
try:
    from nell_skin_optics import interface, diffusion, freckles, SHADER, source, LOBES
finally:
    sys.path.pop(0)

FILMS = {
    'Night sebum and rain over skin': interface(False),
    'Night wet film over vermilion': interface(True),
    'Nell • local profile diffusion': diffusion(),
    'Nell • freckle coverage': freckles(),
}
NORMAL = 'Deformed pore, condensate and soot slopes'
PINS = ('Strain','OrbitalFold','Chart','PoreLip','RestGrain','PoreGain','ChartWeight',
        'CoatShare','Moisture','Sediment','PosedCm')


def binding(label):
    if label == NORMAL:
        path = SHADER.with_name('NellSkin.ush')
        name = 'NellSkinNormal'
        args = ('Parameters', *PINS)
    else:
        graph = FILMS[label]
        path, name, args = SHADER, graph.name, graph.names
    if not path.is_file() or name+'(' not in path.read_text():
        raise ValueError(f'Missing {name} in {path}')
    if path == SHADER and path.read_text() != source():
        raise ValueError('Stale skin shader. Regenerate with Art/nell_skin_optics.py')
    return ['/Project/Private/'+path.name], 'return '+name+'('+','.join(args)+');'


def wire(node):
    includes, call = binding(node.get_editor_property('description'))
    node.set_editor_property('include_file_paths',includes)
    node.set_editor_property('code',call)


def verify(node):
    label = node.get_editor_property('description')
    paths, call = binding(label)
    if (list(node.get_editor_property('include_file_paths')) != paths or
            node.get_editor_property('code').strip() != call):
        raise ValueError('Incorrect shared shader on '+label)
