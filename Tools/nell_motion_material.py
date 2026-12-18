"""Nell's live surface velocities and area-preserving subpixel fibres."""

from pathlib import Path
import runpy

wire = runpy.run_path(str(Path(__file__).with_name('nell_hair_shader.py')))['wire']


def bind(u, base, short, node, link, output, mel, history=None):
    if short not in ('NellFace', 'Lip', 'Eye', 'Tongue', 'NellMouth', 'YardHair'):
        return

    def coord(index):
        uv = node('TextureCoordinate', -3610, 4740 + index*135)
        uv.set_editor_property('coordinate_index', index)
        return uv

    def expression(label, size, inputs, function, y):
        h = node('Custom', -2520, y)
        h.set_editor_property('description', label)
        h.set_editor_property('output_type', getattr(u.CustomMaterialOutputType, 'CMOT_FLOAT'+str(size)))
        for pin, src in inputs:
            mel.add_custom_input(h, pin)
            link(src, h, pin)
        wire(h, function)
        return h

    if short != 'YardHair':
        motion = expression('NP01 previous local displacement', 3, [('DeltaYZ', coord(3))],
                            'NellFaceHistory', 5200)
        history = node('PreviousFrameSwitch', -1450, 5000)
        zero = node('Constant3Vector', -2100, 4880)
        zero.set_editor_property('constant', u.LinearColor(0., 0., 0., 1.))
        link(zero, history, 'Current Frame')
        link(motion, history, 'Previous Frame')
        output(history, 'WORLD_POSITION_OFFSET')
        return

    focal = node('ScalarParameter', -3610, 4610)
    focal.set_editor_property('parameter_name', 'FocalPixels')
    focal.set_editor_property('default_value', 2820.)
    pins = [('Chart', coord(2)), ('Shaft', coord(1)), ('FocalPx', focal)]
    offset = expression('Projected fibre radius', 3,
                        pins+[('Radial', node('VertexNormalWS', -3240, 5250))],
                        'NellFibreRadius', 4740)
    final = node('Add', -940, 4340)
    link(history, final, 'A')
    link(offset, final, 'B')
    output(final, 'WORLD_POSITION_OFFSET')

    # Integrate expanded fibres over eight TAA samples. Distinct pigments
    # offset the pattern so overlapping locks don't all discard one pixel.
    base.set_editor_property('blend_mode', u.BlendMode.BLEND_MASKED)
    coverage = expression('Projected fibre coverage', 1,
                          pins+[('Pigment', node('VertexColor', -3180, 5490))],
                          'NellFibreCoverage', 5490)
    output(coverage, 'OPACITY_MASK')
