"""Read eye, skin and strand optics, the projection curve and active stage lights from Night."""
import bpy
import json
from pathlib import Path
import sys


def cornea_optics(scene):
    slot, = scene.objects['head · Cornea'].material_slots
    output = slot.material.node_tree.get_output_node('CYCLES')

    def source(pin, kind, socket):
        link, = pin.links
        node = link.from_node
        if link.is_muted or node.mute or node.type != kind or link.from_socket.name != socket:
            raise ValueError(f'Review the active cornea connection to {pin.name}')
        return node

    def scalar(node, name):
        pin = node.inputs[name]
        if pin.is_linked:
            raise ValueError(f'Cornea {name} needs its linked input exported')
        return round(pin.default_value, 6)

    eye = source(output.inputs['Surface'], 'BSDF_PRINCIPLED', 'BSDF')
    fields = ('Roughness', 'IOR', 'Specular IOR Level', 'Coat IOR', 'Coat Weight')
    result = {name: scalar(eye, name) for name in fields}
    # A single lerp in the runtime is exact only for this linear alpha map.
    film = source(eye.inputs['Coat Roughness'], 'MAP_RANGE', 'Result')
    source(film.inputs['Value'], 'VERTEX_COLOR', 'Alpha')
    if (film.interpolation_type != 'LINEAR' or not film.clamp
            or (scalar(film, 'From Min'), scalar(film, 'From Max')) != (0., 1.)):
        raise ValueError('Review the cornea film interpolation before export')
    result['ScleraFilm'] = scalar(film, 'To Min')
    result['CorneaFilm'] = scalar(film, 'To Max')
    return result


def flyaway_optics():
    # The flyaway material retains an unused default shader. Read only the
    # shader feeding the active Cycles surface, with scene-linear pigment.
    tree = bpy.data.materials['Chestnut · Scattered fibres'].node_tree
    output = tree.get_output_node('CYCLES')
    link, = output.inputs['Surface'].links
    hair = link.from_node
    if (link.is_muted or hair.mute or hair.type != 'BSDF_HAIR_PRINCIPLED'
            or hair.model != 'CHIANG' or hair.parametrization != 'COLOR'):
        raise ValueError('Review the connected scattered fibre shader before export')
    fields = ('Roughness', 'Radial Roughness', 'Random Roughness', 'IOR', 'Coat')
    for name in (*fields, 'Color'):
        if hair.inputs[name].is_linked:
            raise ValueError(f'Scattered fibre {name} needs its linked input exported')
    result = {name: round(hair.inputs[name].default_value, 6) for name in fields}
    result['Color'] = [round(c, 6) for c in hair.inputs['Color'].default_value[:3]]
    return result


def optics():
    scene = bpy.context.scene
    mat = bpy.data.materials['Nell · Chestnut hair']
    hair, = [n for n in mat.node_tree.nodes if n.type == 'BSDF_HAIR_PRINCIPLED']
    ramp = hair.inputs['Roughness'].links[0].from_node
    assert ramp.interpolation_type == 'SMOOTHERSTEP' and ramp.clamp
    result = {key:round(hair.inputs[key].default_value,6)
              for key in ('IOR','Radial Roughness','Random Roughness','Coat')}
    result['width'] = [round(s.default_value,6) for s in ramp.inputs[1:5]]
    result['flyaway'] = flyaway_optics()
    result['cornea'] = cornea_optics(scene)
    # The seam can share a diffusion profile only while both shaders agree.
    for name in ('Complexion', 'Vermilion'):
        node, = [n for n in bpy.data.materials[name].node_tree.nodes if n.type=='BSDF_PRINCIPLED']
        radius = node.inputs['Subsurface Radius']
        scale = node.inputs['Subsurface Scale']
        if radius.is_linked or scale.is_linked or node.subsurface_method != 'RANDOM_WALK_SKIN':
            raise ValueError(f'Review {name} scattering before export')
        skin = dict(radius=[round(c,6) for c in radius.default_value],
                    distance_cm=round(100*scene.unit_settings.scale_length*scale.default_value,6))
        if result.setdefault('skin',skin) != skin:
            raise ValueError('Face and lip scattering need separate profiles')
    result['camera'] = [scene.view_settings.view_transform,scene.view_settings.look,
                        round(scene.view_settings.exposure,6)]
    result['area'] = {o.name: [round(o.data.energy,5),round(o.data.size,5),
                              round(o.data.size_y,5),*[round(c,5) for c in o.data.color]]
                      for o in scene.objects if o.type=='LIGHT' and not o.hide_render
                      and o.data.type=='AREA' and any(not c.hide_render for c in o.users_collection)}
    assert len(result['area'])==6
    target=Path(__file__).parent/'Surfaces'/'NellOptics.json'
    payload=json.dumps(result,sort_keys=True,indent=2,ensure_ascii=False)+'\n'
    if '--check' in sys.argv:
        if target.read_text()!=payload:raise RuntimeError('Night optics have changed')
    else:
        target.write_text(payload)
    print('Night optical controls',result['width'],result['IOR'],result['camera'])
    print('Scattered fibres', result['flyaway'])
    print('Cornea', result['cornea'])
if __name__=='__main__':
    optics()
