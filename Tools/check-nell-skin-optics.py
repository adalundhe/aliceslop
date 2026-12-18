"""Check saved calibration materials and evaluate their actual group nodes."""
from pathlib import Path
import sys
import bpy

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'Art'))
from nell_shader_math import reject_osl, verify_graphs
from nell_skin_optics import library_graphs, cases_for, source, SHADER

graphs = library_graphs()
if SHADER.read_text() != source():
    raise RuntimeError('Skin optics changed, regenerate Art/Nell-Skin-Optics.blend and its shader.')
for i, label in enumerate(('Complexion','Vermilion')):
    m = bpy.data.materials[f'Nell · {label} · film calibration']
    reject_osl(m)
    def parent(node, pin):
        [link] = node.inputs[pin].links
        if link.is_muted or link.from_node.mute:
            raise ValueError('Muted '+str(pin))
        return link.from_node, link.from_socket.name
    output = m.node_tree.get_output_node('CYCLES')
    bsdf, _ = parent(output, 'Surface')
    assert bsdf.type == 'BSDF_PRINCIPLED'
    f, socket = parent(bsdf, 'Roughness')
    assert socket == 'Roughness' and f.node_tree.name == graphs[i].name
    assert parent(bsdf, 'Specular IOR Level') == (f, 'Specular')
    def image(tex, filename, colour=False):
        assert tex.bl_idname == 'ShaderNodeTexImage'
        assert tex.image.name == filename
        assert tex.image.colorspace_settings.name == ('sRGB' if colour else 'Non-Color')
        assert colour or tex.image.alpha_mode == 'CHANNEL_PACKED'
        uv, out = parent(tex,'Vector')
        assert out == 'UV' and uv.uv_map == 'Rest'
        expected = Path(__file__).resolve().parents[1]/'Art'/'Surfaces'/filename
        assert bytes(tex.image.packed_file.data) == expected.read_bytes(), filename+' stale'

    def component(node,pin,channel):
        sep, out = parent(node,pin)
        assert out == channel
        texture, port = parent(sep,'Color')
        assert port == 'Color'
        return texture

    surface, out = parent(f,'SourceWidth')
    assert out=='Width' and surface.node_tree.name=='NellTissueResponse'
    assert surface.inputs['Vermilion'].default_value == float(i)
    field, out = parent(surface,'WidthField')
    assert out == 'Alpha'
    image(field,'NellMicrorelief.png')
    base = component(surface,'SourceWidth','Red')
    image(base,'NellWindowResponse.png')
    level, _ = parent(f,'SourceLevel')
    assert level.operation=='MULTIPLY' and component(level,0,'Blue')==base
    slopes, out = parent(bsdf,'Normal')
    assert out == 'Normal' and slopes.uv_map == 'Rest'
    assert parent(bsdf,'Coat Normal') == (slopes,'Normal')
    xy, _ = parent(slopes,'Color')
    n, out = parent(xy,0)
    assert n.node_tree.name == 'NellTissueNormal' and out=='Red'
    assert parent(xy,1)==(n,'Green') and xy.inputs[2].default_value==1.
    assert parent(n,'Relief')==(surface,'Relief')
    assert n.inputs['Vermilion'].default_value==float(i)
    relief = component(n,'RestU','Red')
    image(relief,'NellWindowRelief.png')
    assert component(n,'RestV','Green')==relief
    assert component(n,'SlopeU','Red')==field
    assert component(n,'SlopeV','Green')==field
    if i == 0:
        d, socket = parent(bsdf, 'Subsurface Weight')
        assert socket == 'Scatter' and d.node_tree.name == 'NellSkinDiffusion'
        assert parent(f, 'ProfileOpacity') == (d, socket)
        attenuate, amount = parent(d,'Freckle')
        assert attenuate.node_tree.name=='NellFacialFreckle' and amount=='Density'
        cover, port = parent(attenuate,'Coverage')
        assert cover.node_tree.name == 'NellFreckleCoverage' and port == 'Coverage'
        tint, _ = parent(bsdf,'Base Color')
        assert tint.blend_type=='MULTIPLY' and tint.inputs[0].default_value==1.
        pigment, _ = parent(tint,1)
        combine, _ = parent(tint,2)
        lid, _ = parent(combine,0)
        assert lid.node_tree.name == 'NellLidFold'
        for k, label in enumerate(('Warm','Green','Cool')):
            assert parent(combine,k) == (lid,label)
        green, mask = parent(lid,'Orbit')
        assert mask=='Green'
        orbit, _ = parent(green,'Color')
        assert orbit.image.colorspace_settings.name == 'Non-Color'
        path=Path(__file__).resolve().parents[1]/'Art'/'Surfaces'/'NellOrbit.png'
        assert bytes(orbit.image.packed_file.data)==path.read_bytes()
        assert parent(pigment,0) == (attenuate,amount)
        for name, path in (('RestDensity','NellDetail.png'),('EdgeDensity','NellFreckle.png')):
            red, port = parent(cover,name)
            assert port == 'Red'
            tex, _ = parent(red,'Color')
            assert tex.image.packed_file and tex.image.name == path
            assert tex.image.colorspace_settings.name == 'Non-Color'
            expected=Path(__file__).resolve().parents[1]/'Art'/'Surfaces'/path
            assert bytes(tex.image.packed_file.data)==expected.read_bytes(), path+' changed since the study was saved'
        assert component(d,'Source','Green')==base
        assert parent(attenuate,'RestDensity')==parent(cover,'RestDensity')
        toned, _ = parent(pigment,1)
        oil, _ = parent(f,'SkinFilm')
        assert oil.operation=='MULTIPLY'
        film = component(oil,0,'Red')
    else:
        toned, _ = parent(bsdf,'Base Color')
        assert component(bsdf,'Subsurface Weight','Green')==base
        film, out = parent(f,'WetMargin')
        assert out=='Alpha' and parent(surface,'WetMargin')==(film,'Alpha')
    image(film,'NellWindowFilm.png')
    assert toned.blend_type=='MULTIPLY' and toned.inputs[0].default_value==1.
    gain, _ = parent(toned,2)
    warmth, _ = parent(gain,0)
    assert warmth.node_tree.name=='NellTissueColour'
    assert warmth.inputs['Vermilion'].default_value == float(i)
    for k, channel in enumerate(('Red','Green','Blue')):
        assert parent(gain,k) == (warmth,channel)
    assert component(warmth,'WarmField','Blue')==field
    colour, _ = parent(toned,1)
    for channel in ('Blue','Green'):
        mix, _ = parent(colour,0)
        assert mix.operation=='MULTIPLY'
        image(component(mix,0,channel),'NellDetail.png')
        colour, _ = parent(colour,1)
    image(colour,'NellPigment.png',True)
    # Deliberate loss in the loaded test library. No scene is saved.
    link, = n.inputs['SlopeV'].links
    src, dst = link.from_socket, link.to_socket
    m.node_tree.links.remove(link)
    try:
        component(n,'SlopeV','Green')
    except ValueError:
        pass
    else:
        raise RuntimeError('Disconnected slope was accepted')
    finally:
        m.node_tree.links.new(src,dst)
    assert component(n,'SlopeV','Green')==field
verify_graphs(cases_for(graphs),SHADER)
