"""Blender background checks for Night lip deformation and camera response."""
from pathlib import Path
import sys
import numpy as np
import bpy
sys.path.insert(0,str(Path(__file__).resolve().parent))
import nell_labial as lab
import nell_groom_lod as hair
from nell_controls import channels
from nell_strain import FIELD


def geometry(ob):
    return ob.evaluated_get(bpy.context.evaluated_depsgraph_get()).data


def read(m,key,dim=1):
    data=m.vertices if key=='co' else m.attributes[key].data
    a=np.empty((len(data),dim),'f')
    data.foreach_get(key if key=='co' else 'value',a.ravel())
    return a.squeeze()


def verify(s):
    f=s.objects[lab.FACE]
    lip=s.objects['head · Vermilion']
    skin=s.objects['head · Complexion']
    assert len(channels(f)['Lip tissue'])==5
    pairs=np.empty(len(lip.data.vertices),'i')
    lip.data.attributes['Shared lip edge'].data.foreach_get('value',pairs)
    ids=np.flatnonzero(pairs>=0)
    assert len(ids)>1000
    maximum=0.
    movement=[]
    # Estimate true relief normal to the surface, including expression strain.
    # Compare with gain zero at the very same pose, without altering the action.
    old=f[lab.RELIEF]
    for fr in (41,49,53,54,73,103,128,136):
        s.frame_set(fr)
        m=geometry(lip)
        a=read(m,'co',3)
        b=read(geometry(skin),'co',3)
        maximum=max(maximum,np.linalg.norm(a[ids]-b[pairs[ids]],axis=1).max()*1000)
        folded=read(m,'Red lip relief')
        measured=read(m,FIELD)
        expected=np.abs(folded*(1.+.64*measured)*old)
        f[lab.RELIEF]=0.
        f.update_tag()
        bpy.context.view_layer.update()
        actual=np.linalg.norm(a-read(geometry(lip),'co',3),axis=1)
        assert np.max(abs(actual-expected))<.0000006,(fr,np.max(abs(actual-expected)))
        assert .00001<actual.max()<.00035,(fr,actual.max())
        movement.append(actual)
        f[lab.RELIEF]=old
        f.update_tag()
    assert maximum<.002,maximum
    span=np.ptp(np.stack(movement),axis=0).max()*1000.
    assert span>.005,span
    print(len(ids),'seam pairs, worst mismatch mm',maximum,'peak relief change mm',span)


def lenses(s):
    s.frame_set(155)
    h=s.objects['Nell · Performance']
    p=h.matrix_world@h.pose.bones['head'].head
    values=[]
    for name,w,t in [('Standing · planted feet',1008,1288),('A breath at the station',1280,1196)]:
        s.camera=s.objects[name]
        s.render.resolution_x,s.render.resolution_y=w,t
        s.frame_set(155)
        bpy.context.view_layer.update()
        d=-(s.camera.matrix_world.inverted()@p).z
        scale=max(w,t)*s.camera.data.lens/(1000.*s.camera.data.sensor_width)
        vals=[m.node_tree.nodes[hair.SCALE].outputs[0].default_value for m in hair.surfaces(s)]
        print(name,'driver',vals,'expected',scale,'px per mm at head',scale/d,flush=True)
        assert np.allclose(vals,scale)
        values.append(scale/d)
    assert values[0]<.8 and values[1]>2.6


if __name__=='__main__':
    if Path(bpy.data.filepath).stem=='Nell-Night-Listening':lenses(bpy.context.scene)
    else:verify(bpy.context.scene)
