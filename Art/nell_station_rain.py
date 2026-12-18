"""Background rain for the fixed, full-length standing camera.

The camera sees a thin piece of the storm beyond the shelter. Each layer
advects at constant velocity. An identical copy exactly eight seconds upstream
enters the view as the previous copy leaves. No object wraps during the shot.
"""
from math import sin, cos, radians
import random, sys
import bpy
from mathutils import Vector

D=Vector((cos(radians(53)),sin(radians(53)),0.))
R=Vector((-D.y,D.x,0.))
Z=Vector((0.,0.,1.))
PERIOD=192
LABEL='Platform rain cycle'
TAPER=((0.,.025),(.17,.74),(.42,1.),(.76,.62),(1.,.024))


def rain_material(index):
    name='Station mist · '+str(index+1)
    m=bpy.data.materials.get(name) or bpy.data.materials.new(name)
    m.use_nodes=True
    m.cycles.emission_sampling='NONE'
    m.node_tree.nodes.clear()
    out=m.node_tree.nodes.new('ShaderNodeOutputMaterial')
    glow=m.node_tree.nodes.new('ShaderNodeEmission')
    glow.location=(-255,0)
    glow.inputs['Color'].default_value=(.41,.68,.87,1.)
    glow.inputs['Strength'].default_value=(.006,.012,.021,.036)[index]
    m.node_tree.links.new(glow.outputs[0],out.inputs['Surface'])
    return m


def apply(s):
    if any(o.get(LABEL) for o in s.objects):return
    old=[o for o in s.objects if o.name.startswith('Rain') and o.type=='CURVE']
    assert len(old)==3
    for o in old:
        # Keep the old paths available for comparison without evaluating
        # them as visible geometry, lights or shadow casters.
        o.hide_render=True
        o.hide_viewport=True
    materials=[rain_material(i) for i in range(4)]
    rng=random.Random(712351)
    for j,speed in enumerate((4.1,5.2,6.15)):
        period_height=8.*speed
        fall=Z+R*(.171+.017*j)
        # Keep a full frustum's worth of overlap outside either end.
        # At 12 s the visible section lies only 1.5 periods downstream.
        verts=[];faces=[];slots=[]
        for _ in range(1450):
            x=rng.uniform(-2.65,2.25)
            d=rng.uniform(-1.46,-.96)-.78*j
            z=rng.uniform(-3.,period_height-3.)
            length=speed*rng.uniform(.0052,.0128)
            r=rng.uniform(.00061,.00122)
            opacity=rng.choices(range(4),weights=(4,5,3,1))[0]
            root=R*x+D*d+fall*z
            for shift in (0.,period_height):
                for i,(u,a) in enumerate(TAPER):
                    p=root+fall*(shift-u*length)
                    w=R*(r*a)
                    k=len(verts)
                    verts.extend((p-w,p+w))
                    if i:
                        faces.append((k-2,k,k+1,k-1))
                        slots.append(opacity)
        data=bpy.data.meshes.new('Shelter · rain '+str(j+1))
        data.from_pydata(verts,[],faces)
        for m in materials:data.materials.append(m)
        data.polygons.foreach_set('material_index',slots)
        data.update()
        obj=bpy.data.objects.new(data.name,data)
        s.collection.objects.link(obj)
        obj[LABEL]=PERIOD
        obj['Fall speed mps']=speed
        for kind in ('shadow','diffuse','glossy','transmission','volume_scatter'):
            setattr(obj,'visible_'+kind,False)
        for f in (1,289):
            obj.location=-fall*(speed*(f-1)/24.)
            obj.keyframe_insert('location',frame=f,group='Continuous fall')
        action=obj.animation_data.action
        for fc in action.layers[0].strips[0].channelbags[0].fcurves:
            for pt in fc.keyframe_points:pt.interpolation='LINEAR'
            fc.extrapolation='LINEAR'
            fc.update()
    s.frame_set(s.frame_current)


def check(s):
    import numpy as np
    obj=[ob for ob in s.objects if ob.get(LABEL)]
    assert len(obj)==3
    assert all(o.hide_render for o in s.objects if o.name.startswith('Rain') and o.type=='CURVE')
    for o in obj:
        assert not any(getattr(o,'visible_'+kind) for kind in
                       ('shadow','diffuse','glossy','transmission','volume_scatter'))
        assert all(m.cycles.emission_sampling=='NONE' for m in o.data.materials)
        pts=np.empty((len(o.data.vertices),3),'f')
        o.data.vertices.foreach_get('co',pts.ravel())
        assert (pts@np.array(D)).max()<-.95
        fcs=o.animation_data.action.layers[0].strips[0].channelbags[0].fcurves
        f=np.array([[c.evaluate(i) for c in fcs] for i in range(1,290)])
        delta=np.array([0,0,-o['Fall speed mps']/24.])
        assert abs(np.diff(f,axis=0)[:,2]-delta[2]).max()<1.e-5
        assert np.max(abs(np.diff(f,axis=0)-f[-1]/288.))<1.e-5
        a,b=pts.reshape(-1,2,10,3).transpose(1,0,2,3)
        gap=np.max(abs(b-a+f[288]-f[96]))
        assert gap<2.e-5,gap
        print(o.name,'loop misalignment mm',gap*1000)
    print('Continuous rain checked')


if __name__=='__main__' and '--check' in sys.argv:
    if '--apply' in sys.argv:apply(bpy.context.scene)
    check(bpy.context.scene)
