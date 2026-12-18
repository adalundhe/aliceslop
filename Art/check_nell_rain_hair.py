"""Lightweight wet groom regression on Nell-Station.blend. No scene saves.

blender -b Art/Nell-Station.blend --disable-autoexec --python-exit-code 1 -P Art/check_nell_rain_hair.py
"""
from pathlib import Path
import sys

import bpy
import numpy as np

sys.path.insert(0,str(Path(__file__).parent))
from nell_rain_hair import apply, norm, read


def measures(paths):
    # Compare adjacent members of each authored family across each shaft,
    # allowing their different lengths to slide along the hair tangent.
    tangent=np.gradient(paths,axis=2)
    tangent/=norm(tangent)
    diff=paths-np.roll(paths,127,axis=1)
    diff-=tangent*np.sum(diff*tangent,axis=-1,keepdims=True)
    return np.array([np.median(norm(diff[:,:,5:17])),
                     np.percentile(norm(np.diff(paths,axis=0)),99)])*1000


def check(scene):
    hair=scene.objects['Nell · Free fibres']
    assert 'Wet groom' not in hair,'Use a fresh dry Station bake'
    keys=hair.data.shape_keys.key_blocks
    rest=read(keys['Basis'])
    start,end=scene.frame_start,scene.frame_end
    try:
        scene.frame_start=91
        scene.frame_end=107
        def sample():
            return np.stack([read(keys['Wind %05d'%f]) for f in range(91,108)])
        dry=sample()
        assert apply(scene,0.)=={} and np.array_equal(dry,sample())
        stats=apply(scene)
        wet=sample()
        assert stats['contacts']>0
        assert np.isfinite(wet).all()
        assert (wet[:,:,:2]==rest[:,:2]).all()
        stretch=np.max(abs(norm(np.diff(wet,axis=2))-norm(np.diff(rest,axis=1))))
        assert stretch<2.5e-7,stretch
        assert (measures(wet)<measures(dry)).all()
        tip=wet[:,:,-1]-rest[:,-1]
        assert norm(tip-np.roll(tip,127,axis=1)).max(axis=0).min()>.0001
        # Verify renderable bevel rings rather than just the stored keys.
        scene.frame_set(98)
        obj=hair.evaluated_get(bpy.context.evaluated_depsgraph_get())
        mesh=obj.to_mesh()
        try:
            points=np.empty((len(mesh.vertices),3),'f')
            mesh.vertices.foreach_get('co',points.ravel())
            centres=points.reshape(762,28,-1,3).mean(axis=2)
            assert norm(centres-wet[7]).max()<1.e-7
            print('Free fibre vertices and polygons',len(mesh.vertices),len(mesh.polygons))
        finally:
            obj.to_mesh_clear()
        print('Median shaft spacing and p99 step in mm. Dry',measures(dry),'wet',measures(wet))
    finally:
        scene.frame_start=start
        scene.frame_end=end


check(bpy.context.scene)
