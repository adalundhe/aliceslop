"""Sample the actual rig after facial skinning, in millimetres in Nell's skull space.
Blender -b Art/Nell-Rig.blend --python-exit-code 1 -P Art/check_nell_expression.py
"""
import bpy
import numpy as np
from mathutils.bvhtree import BVHTree
scene=bpy.context.scene
face=scene.objects['Nell | Face controls']
body=scene.objects['Nell · Performance']
surfaces=[scene.objects['head · '+s] for s in ['Complexion','Vermilion']]
for ob in surfaces:
    for modifier in ob.modifiers:
        if getattr(modifier,'object',None)==body:
            modifier.show_viewport=False

def surface(n):
    scene.frame_set(n)
    bpy.context.view_layer.update()
    verts=[]
    triangles=[]
    graph=bpy.context.evaluated_depsgraph_get()
    for ob in surfaces:
        mesh=ob.evaluated_get(graph).data
        p=np.empty((len(mesh.vertices),3),dtype='f')
        mesh.vertices.foreach_get('co',p.ravel())
        x=np.array(face.matrix_world.inverted()@ob.matrix_world)
        p=(p@x[:3,:3].T+x[:3,3])*1000+[0,0,1550]
        ix=np.empty((len(mesh.loop_triangles),3),dtype='i')
        mesh.loop_triangles.foreach_get('vertices',ix.ravel())
        triangles.append(ix+sum(map(len,verts)))
        verts.append(p)
    v=np.vstack(verts)
    assert np.isfinite(v).all()
    return BVHTree.FromPolygons(v.tolist(),np.vstack(triangles).tolist(),all_triangles=True)

def lips(tree,offset):
    grid=np.arange(1511.,1531.,.05)
    empty=[]
    for z in grid:
        p=tree.ray_cast((115.,offset,z),(-1.,0.,0.),48.)[0]
        if p is None: empty.append(z)
    if not empty:return (0.,0.,0.)
    return round(float(min(empty)),2),round(float(max(empty)),2),round(len(empty)*.05,2)
def angle(tree):
    heights=[tree.ray_cast((x,0,1460.),(0.,0.,1.),60.)[0].z for x in [45.,70.]]
    return round(np.degrees(np.arctan2(heights[0]-heights[1],25)),2)

def check_line():
    assert scene.frame_end in (132,192)
    assert scene.sequence_editor.strips[0].sound.packed_file
    events={marker.name.strip():marker.frame for marker in scene.timeline_markers}
    print('Timing guide',events)
    close=scene.frame_end==192
    frames=[14,41,49,53,54,55,58,88,103,112,124,128,129,130,136,139,175] if close else [21,32,35,36,40,68,80,95,96,97,98,103,107]
    gaps={}
    for n in frames:
        tree=surface(n)
        gap=[lips(tree,y)[2] for y in (0,-10,10,-18,18)]
        gaps[n]=gap
        print('DIALOGUE',n,gap,'seal',round(face['Lip contact'],3))
    print('Skin',sum(len(o.data.vertices) for o in surfaces))
    print('Curves',len(face.animation_data.action.layers))
    print('Timeline',scene.render.fps)
    print('Pose',face.animation_data.action.name)
    assert face.animation_data.action
    if close:
        assert scene.render.fps==24 and {'M','B','TH'} <= events.keys()
        assert max(max(gaps[n]) for n in (53,54,128,129))<=.05
        assert min(gaps[n][0] for n in (49,103,136))>1.
    else:
        assert len(events)>=14
        assert max(max(gaps[n]) for n in (35,36,96,97,98))<=.05
        assert min(gaps[n][0] for n in (40,68,103))>1.

def check_silent():
    key=surfaces[0].data.shape_keys.key_blocks['Mandible contour']
    key.value=0
    baseline=angle(surface(1))
    print('Baseline slope',baseline)
    key.value=1
    data,chin={},{}
    held=list(range(21,33))+list(range(94,131))
    for n in [1,*range(21,33),34,45,60,78,88,*range(94,131),131,166,241]:
        tree=surface(n)
        if n==1:
            slope=angle(tree)
            print('Revised slope',slope)
            assert slope>baseline+8
        chin[n]=tree.ray_cast((70.,0,1460.),(0.,0.,1.),60.)[0].z
        data[n]=row=[lips(tree,y) for y in [0,-10,10,-18,18]]
        if n in (1,21,32,45,60,99,129,166):print('FRAME',n,*row)
    assert data[1]==data[241]
    max_gap=max(r[2] for n in held for r in data[n])
    print('Max sampled gap during contact',max_gap,'mm')
    print('Under-chin travel while sealed',round(chin[21]-chin[32],3),'mm')
    assert chin[21]-chin[32]>.35
    assert max_gap<=.05
    assert data[1][0][0]-data[60][0][0]>1.5
    assert abs(data[1][0][1]-data[60][0][1])<.6
    assert all(data[60][0][2]>middle[2]>outer[2] for middle,outer in zip(data[60][1:3],data[60][3:5]))
    print('Profile and lip contact checks passed')

if __name__=='__main__':
    if scene.sequence_editor and scene.sequence_editor.strips:check_line()
    else:check_silent()
