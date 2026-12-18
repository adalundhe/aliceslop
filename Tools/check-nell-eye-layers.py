"""Blender -b Art/Nell-Eye-Layers.blend -t 1 --python-exit-code 1 -P Tools/check-nell-eye-layers.py

Validate the saved geometry, shape keys and section data. The Yard material
and the final visible pixels must be verified separately inside the engine.
"""
import ast
import copy
import json
import math
from pathlib import Path

import bpy

art = Path(__file__).resolve().parents[1]/'Art'
tree = ast.parse((art/'nell_fixation.py').read_text())
centres = next(ast.literal_eval(n.value) for n in tree.body if isinstance(n,ast.Assign)
               and any(isinstance(t,ast.Name) and t.id=='PUPILS' for t in n.targets))
data = json.loads((art/'Surfaces/NellEyeLayers.json').read_text())
scene = bpy.context.scene
geometry = {o.name: o for o in scene.objects if o.type=='MESH'}


def check(layers, objects):
    if set(layers['eyes']) != set(centres):
        raise ValueError('missing eye')
    if not scene.camera or len(objects) != 10:
        raise ValueError('incomplete study')
    for suffix, centre in centres.items():
        profile = layers['eyes'][suffix]
        if tuple(profile['centrePx']) != centre:
            raise ValueError('pupil drifted in Rest atlas')
        iris, cap, rim, cavity, white = [objects[part+suffix].data
                                        for part in ('Iris','Cornea','Meniscus','Pupil','Sclera')]
        glass = cap.materials[0].node_tree.nodes['Principled BSDF']
        assert glass.inputs['Transmission Weight'].default_value==1
        assert glass.inputs['IOR'].default_value==layers['ior']
        image, = [n.image for n in iris.materials[0].node_tree.nodes if n.type=='TEX_IMAGE']
        assert image.packed_file and tuple(image.size)==(1024,256)
        assert len(cavity.vertices)==256 and len(white.vertices)>256
        assert len(rim.vertices)==41*7
        for i in range(0,41*7,7):
            height=1000*(rim.vertices[i+6].co-rim.vertices[i].co).length
            assert abs(height-profile['tearMm'])<.0001
        for part, name in ((cap,'cap'), (iris,'iris')):
            section=profile[name]
            if len(part.vertices) != 128*len(section):
                raise ValueError('incomplete radial section')
            for index, (radius,depth) in enumerate(section):
                a,b = [part.vertices[128*index+side].co for side in (0,64)]
                if abs(500*(a-b).length-radius)>.0001:
                    raise ValueError('profile radius disagrees with geometry')
                if abs(1000*((a+b)*.5-cap.vertices[0].co).length-depth)>.002:
                    raise ValueError('profile relief disagrees with geometry')
        keys = iris.shape_keys.key_blocks
        for label, scale in (('Constrict',.72),('Basis',1.),('Dilate',1.28)):
            coords = keys[label].data
            radius = 500*(coords[0].co-coords[64].co).length
            assert abs(radius-profile['iris'][0][0]*scale)<.0001,(suffix,label,radius)
            assert (coords[-1].co-iris.vertices[-1].co).length<1.e-7
        # Inspect the actual bound chart so a mirrored iris fails too.
        layer=iris.uv_layers['Rest']
        for loop in iris.loops:
            ring,sector=divmod(loop.vertex_index,128)
            if ring not in (0,len(profile['iris'])-1):continue
            u,v=layer.data[loop.index].uv
            r=profile['iris'][ring][0]*layers['pxPerMm']
            a=math.tau*sector/128
            if math.dist((115+1024*u,245+256*(1-v)),(centre[0]+r*math.cos(a),centre[1]-r*math.sin(a)))>.002:
                raise ValueError('UV density or phase mismatch')


check(data,geometry)
for fault in ('missing meniscus','flattened iris','wrong atlas scale'):
    damaged=copy.deepcopy(data)
    objects=dict(geometry)
    if fault=='missing meniscus':del objects['Meniscus.R']
    if fault=='flattened iris':damaged['eyes']['.L']['iris'][2][1]=0
    if fault=='wrong atlas scale':damaged['pxPerMm']*=.7
    try:
        check(damaged,objects)
    except ValueError:
        continue
    raise RuntimeError(f'accepted {fault}')
print('Both apertures, recesses, clear caps, packed charts and 82 tear stations matched. Three negative probes rejected.')
