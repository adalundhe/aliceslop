"""Compare the same camera rays with the speech corrective disabled and enabled.
Samples on a skull-fixed plane through the incisors, in mm. No file writes.
"""
import bpy
import numpy as np
from mathutils.bvhtree import BVHTree
from mathutils import Vector
import sys
s=bpy.context.scene
body=s.objects['Nell · Performance']
face=s.objects['Nell | Face controls']
skin=s.objects['head · Skin']
upper=skin.vertex_groups['Upper dental arch'].index
incisors=np.array([any(vg.group==upper and vg.weight>.99 for vg in v.groups)
                   for v in skin.data.vertices])
def topology(ob):
    mesh=ob.data
    tr=np.empty((len(mesh.loop_triangles),3),dtype='i')
    mesh.loop_triangles.foreach_get('vertices',tr.ravel())
    if ob==skin:
        tr=tr[incisors[tr].all(1)]
        assert len(tr)>0
    return tr
objects=[skin,s.objects['head · Vermilion'],s.objects['head · Complexion'],s.objects['Nell · Tongue']]
tri=[topology(ob) for ob in objects]
def points(ob,mat):
    data=ob.evaluated_get(bpy.context.evaluated_depsgraph_get()).data
    p=np.empty((len(data.vertices),3),dtype='f')
    data.vertices.foreach_get('co',p.ravel())
    m=np.array(mat@ob.matrix_world)
    return (p@m[:3,:3].T+m[:3,3])*1000+[0,0,1550]
def samples():
    pb=body.pose.bones['head']
    mat=(body.matrix_world@pb.matrix@pb.bone.matrix_local.inverted()@body.matrix_world.inverted()@face.matrix_world).inverted()
    eye=mat@s.camera.matrix_world.translation*1000+Vector((0,0,1550))
    pts=[];tris=[];base=0
    for ob,t in zip(objects,tri):
        p=points(ob,mat)
        if ob==objects[2]:
            x,y,z=p.T
            mask=(x>66)&(abs(y)<34)&(z>1505)&(z<1542)
            t=t[mask[t].any(1)]
        pts.append(p);tris.append(t+base);base+=len(p)
    tree=BVHTree.FromPolygons(np.vstack(pts),np.vstack(tris),all_triangles=True)
    rays=np.array([(82.,a,b) for a in np.arange(-20.,20.01,.25) for b in np.arange(1517.,1530.,.25)])-np.array(eye)
    roof=len(tri[0]);count=0
    for ray in rays.tolist():
        index=tree.ray_cast(eye,ray)[2]
        if index is not None and index<roof:count+=1
    return count

if __name__=='__main__':
    live='Lip coverage' in face
    frames=list(range(1,s.frame_end+1))
    if '--quick' in sys.argv:frames=[1,28,38,40,41,43,46,48,49,50,51,53,54,56,57,58,59,61,78,98,99,100,104,107,110,117,121,124,128,129,131,133,135,136,137,139,141,151,170]
    results=[]
    for n in frames:
        s.frame_set(n)
        new=samples()
        if live:
            value=face['Lip coverage']
            face['Lip coverage']=0.;face.update_tag();bpy.context.view_layer.update()
            base=samples()
            face['Lip coverage']=value;face.update_tag();bpy.context.view_layer.update()
        else:base=new
        results.append((n,base,new))
        print('EXPOSURE',n,base,new,'labial %.3f'%face['Labiodental'],'vowel %.3f'%face['Vowel'],'spread %.3f'%face['Spread.L'],flush=True)
    _,before,after=np.array(results).T
    print('Tooth area sample totals',before.sum(),after.sum(),'reduction %.2f%%'%(100*(1-after.sum()/before.sum())))
    if live:
        assert 0.70*before.sum()<after.sum()<.995*before.sum()
        assert all(b==a==0 for n,b,a in results if n in [53,54,128,129])
