"""Check the actual materials and deformation fields of an open Night file. Never saves."""
from pathlib import Path
import sys
import bpy
import numpy as np
sys.path.insert(0, str(Path(__file__).resolve().parent))
from nell_complexion import BIND, REGIONS, GROUP, WEIGHTS
from nell_controls import channels
from nell_window_light import FRAME


def vectors(mesh, name):
    a = mesh.attributes[name]
    assert a.domain == 'POINT'
    v = np.empty((len(mesh.vertices), 3), dtype='f')
    a.data.foreach_get('vector', v.ravel())
    assert np.isfinite(v).all()
    return v


def check(scene):
    skin = scene.objects['head · Complexion']
    lip = scene.objects['head · Vermilion']
    owner = scene.objects['Nell · Exposure']
    assert set(k for k, _ in channels(owner)['Complexion']) == set(WEIGHTS)
    assert GROUP not in bpy.data.materials['Cornea'].node_tree.nodes
    fields = {}
    for ob in (skin, lip):
        nodes = ob.data.materials[0].node_tree.nodes
        bs = nodes['Principled BSDF']
        assert bs.subsurface_method == 'RANDOM_WALK_SKIN'
        for channel in ('Base Color', 'Subsurface Weight'):
            assert bs.inputs[channel].links[0].from_node == nodes[GROUP]
        if ob == skin:
            assert bs.inputs['Normal'].links[0].from_node == nodes[GROUP]
            assert nodes[GROUP].inputs['Coat Weight'].links[0].from_node.parent == nodes[FRAME]
            assert nodes[GROUP].inputs['Normal'].links[0].from_node.type == 'BUMP'
        else:
            assert bs.inputs['Coat Weight'].links[0].from_node.parent == nodes[FRAME]
            assert bs.inputs['Normal'].links[0].from_node.type == 'NORMAL_MAP'
        for field in (BIND, REGIONS):
            fields[ob, field] = vectors(ob.data, field)
        zones = fields[ob, REGIONS]
        assert zones.min() >= 0. and zones.max() <= 1.
    anchor = np.empty(len(lip.data.vertices), 'i')
    lip.data.attributes['Shared lip edge'].data.foreach_get('value', anchor)
    rim = anchor >= 0
    assert rim.sum() > 1000
    for field in (BIND, REGIONS):
        drift = np.abs(fields[lip, field][rim] - fields[skin, field][anchor[rim]]).max()
        assert drift < .0001, (field, drift)
    graph = bpy.context.evaluated_depsgraph_get()
    old_frame, old_values = scene.frame_current, {k: owner[k] for k in WEIGHTS}
    try:
        for frame in (scene.frame_start, 155, 188, scene.frame_end):
            scene.frame_set(frame)
            for ob in (skin, lip):
                mesh = ob.evaluated_get(graph).data
                for field in (BIND, REGIONS):
                    assert np.allclose(vectors(mesh, field), fields[ob, field], atol=1e-5)
        for control in WEIGHTS:
            owner[control] = .25
            owner.update_tag()
            bpy.context.view_layer.update()
            for ob in (skin, lip):
                tree = ob.data.materials[0].node_tree
                assert all(d.driver.is_valid for d in tree.animation_data.drivers)
                node = tree.nodes[GROUP]
                for key in WEIGHTS:
                    if ob == lip and key in ('Film', 'Surface relief'):
                        continue
                    assert np.isclose(node.inputs[key].default_value, owner[key]), (ob.name, key)
            owner[control] = old_values[control]
    finally:
        for key in WEIGHTS:
            owner[key] = old_values[key]
        owner.update_tag()
        scene.frame_set(old_frame)
    print('Skin controls, material routes and stable bind fields passed. Matching lip vertices', rim.sum())


if __name__ == '__main__':
    check(bpy.context.scene)
