"""Measure actual distal projection and test evaluated nail meshes for crossings.
Run with Blender -b on Nell-Night-Live or Nell-Night-Glove. No scene saves.
"""
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent))
import bpy
import numpy as np
from mathutils.bvhtree import BVHTree
from check_nell_closure import xyz, tree, DIG
from nell_hand_response import INPUT
from nell_hand_pose import STRIDE, SPAN, ROWS, SIDES


def sheet(v):
    n,m=v.shape[:2]
    a=np.arange(n*m).reshape(n,m)[:-1,:-1].ravel()
    faces=np.stack([a,a+1,a+m+1,a+m],axis=1)
    return BVHTree.FromPolygons(v.reshape(-1,3).tolist(),faces.tolist())


def sample(s,side,pose):
    bpy.context.view_layer.update()
    v=xyz(s,side,'Skin').reshape(5,STRIDE,3)
    nails=v[:,SPAN:].reshape(5,19,17,3)
    skin=v[:,:SPAN].reshape(5,ROWS,SIDES,3)
    centres=skin.mean(axis=2)
    axis=centres[:,90]-centres[:,74]
    axis/=np.linalg.norm(axis,axis=1)[:,None]
    def projection(x):
        return (x@axis[:,None,:,None]).reshape(5,-1).max(axis=1)
    free=projection(nails)-projection(skin[:,70:])
    assert np.all((free>1.)&(free<2.2)),(side,pose,free)
    # The plate beds intentionally enter their own digit. Exclude just that
    # pair, and test the full leather including turned edge and stitches.
    plates=[sheet(p) for p in nails]
    other=[(i,'skin',tree(p)) for i,p in enumerate(skin)]
    other.extend((i,'nail',b) for i,b in enumerate(plates))
    for name in ('Leather fingers','Fitted palm'):
        obj=s.objects['arm'+side+' · '+name].evaluated_get(bpy.context.evaluated_depsgraph_get())
        b=BVHTree.FromPolygons(xyz(s,side,name).tolist(),[list(f.vertices) for f in obj.data.polygons])
        other.append((None,name,b))
    for i,plate in enumerate(plates):
        for j,part,b in other:
            if i!=j:
                assert not plate.overlap(b),(side,pose,DIG[i],part,j)
    return free


def verify(s):
    samples=[]
    if Path(bpy.data.filepath).stem=='Nell-Night-Glove':
        from nell_glove_study import COUNT
        for f in range(1,COUNT+1):
            s.frame_set(f)
            samples.append(sample(s,'L',f))
    else:
        assert Path(bpy.data.filepath).stem=='Nell-Night-Live'
        h=s.objects[INPUT]
        for side in 'LR':
            for name in ['Fist']+[digit+' curl' for digit in DIG[1:]]:
                key=name+'.'+side
                old=h[key]
                try:
                    for f in (np.linspace(0.,1.,19) if name=='Fist' else (.5,.85,1.)):
                        h[key]=float(f)
                        h.update_tag()
                        samples.append(sample(s,side,(name,f)))
                finally:
                    h[key]=old
                    h.update_tag()
    print('Nails checked on',len(samples),'poses. Free edge range mm',np.min(samples),np.max(samples),flush=True)


if __name__=='__main__':
    verify(bpy.context.scene)
