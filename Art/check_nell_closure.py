"""Clearance in mm on current posed hand. Signed normals, negative inside.
Run in Blender. check(s,side) never writes data. Excludes fitted cuff roots and
the buried first portion of each digit. Probe only, not a collision solver.
"""
import bpy, numpy as np
from mathutils.bvhtree import BVHTree
from mathutils import Vector
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent))
from nell_controls import channels
from nell_hand_response import INPUT, OUTPUT, FINGERS
from humanoid_hand import load, solve
from nell_closure import MIX, LABELS

DIG=('Thumb','Index','Middle','Ring','Little')
def xyz(s,side,name):
    o=s.objects['arm'+side+' · '+name].evaluated_get(bpy.context.evaluated_depsgraph_get())
    p=np.empty((len(o.data.vertices),3),'f')
    o.data.vertices.foreach_get('co',p.ravel())
    m=np.array(o.matrix_world)
    return (p@m[:3,:3].T+m[:3,3])*1000
def signed(b,p):
    q,n,_,d=b.find_nearest(p)
    if d>10. or n.dot(Vector(p)-q)>=0:return d
    # Verify suspected penetrations by crossing parity. At terminal wedges,
    # nearest normals can point sideways.
    ray=Vector((.338189,.734107,.589)).normalized()
    origin=Vector(p); count=0
    while count<24:
        hit=b.ray_cast(origin,ray)[0]
        if hit is None:break
        count+=1
        origin=hit+.0006*ray
    return -d if count%2 else d
def tree(v):
    # Seal the two ends and orient side normals away from the centre.
    n,m=v.shape[:2]
    ix=np.arange(n*m).reshape(n,m)[:-1]
    nx=np.roll(ix,-1,axis=1)
    f=np.column_stack([ix.ravel(),nx.ravel(),(nx+m).ravel(),(ix+m).ravel()])
    o=v.reshape(-1,3)
    a,b,c=o[f[n//2*m,:3]]
    flip=(np.cross(b-a,c-a)@(a-v[n//2].mean(0)))<0
    faces=f.tolist()+[list(range(m-1,-1,-1)),list(range(m*(n-1),m*n))]
    if flip:faces=[p[::-1] for p in faces]
    return BVHTree.FromPolygons(o.tolist(),faces)
def check(s,side,verbose=False,dense=False):
    bpy.context.view_layer.update()
    skin=xyz(s,side,'Skin').reshape(5,4043,3)[:,:3720].reshape(5,93,40,3)
    palm=xyz(s,side,'Fitted palm')
    polys=[list(f.vertices) for f in s.objects['arm'+side+' · Fitted palm'].data.polygons]
    pb=BVHTree.FromPolygons(palm.tolist(),polys)
    shells=xyz(s,side,'Leather fingers')
    fingers=[]; start=0;edges=[]
    for i,n in enumerate((17,15,15,14,13)):
        cuff=shells[start:start+53*80].reshape(53,80,3)
        edges.append(cuff[0])
        start+=106*80+n*70+462
        skip=(46,29,29,31,34)[i]
        fingers.append(np.concatenate([cuff[19:50:1 if dense else 3,::2],skin[i,skip:93:1 if dense else 2]]))
    bounds=[tree(f) for f in fingers]
    vs=[(f if dense else f[::2,::3]).reshape(-1,3) for f in fingers]
    def gap(b,v):return min(signed(b,p) for p in v)
    result={}
    for i,name in enumerate(DIG):
        p=skin[i] if dense else skin[i,::2,::3]
        lo,hi=(38,66) if dense else (19,33)
        result[name]=[gap(pb,p[lo:hi].reshape(-1,3)),gap(pb,p[hi:].reshape(-1,3)),max(n.dot(Vector(q)-h) for q in edges[i] for h,n,*_ in [pb.find_nearest(q)])]
    pairs={}
    for i in range(5):
        for j in range(i+1,5):
            if i and j!=i+1:continue
            pairs[DIG[i][0]+DIG[j][0]]=min(gap(bounds[i],vs[j]),gap(bounds[j],vs[i]))
    if verbose:
        print('Palm gaps mm [middle,tip,root maximum]',{k:np.round(v,2).tolist() for k,v in result.items()})
        print('Interdigit gaps mm incl. thumb', {k:round(v,2) for k,v in pairs.items()},flush=True)
    return result,pairs


def verify(scene):
    profile=load()
    h=scene.objects[INPUT]
    mixes=scene.objects[MIX]
    out=scene.objects[OUTPUT]
    group=channels(h)['Hand closure']
    assert {s for s,k in group}==set(LABELS) and all(len(k)==2 for _,k in group)
    assert all(d.driver.is_simple_expression and d.driver.is_valid for d in mixes.animation_data.drivers)
    samples=[]
    def sample(side,fr,dense=False,closed=False):
        g,p=check(scene,side,dense=dense)
        def local(ob):
            return {k[:-2]:val for k,val in ob.items() if k.endswith('.'+side)}
        expected=solve(profile,local(h),local(scene.objects[FINGERS]),side)
        actual=local(out)
        for k,v in expected.items():
            assert abs(actual[k]-v)<1.e-5,(side,fr,k,actual[k],v)
        skin=scene.objects['arm'+side+' · Skin'].data
        folds=[k for k in skin.shape_keys.key_blocks if k.name.startswith('Skin glide · ')]
        assert len(folds)==9 and skin.attributes.get('Knuckle arcs')
        for k in folds:
            bend=out[k.name.split(' · ')[1]]
            assert abs(k.value-max(.34*bend,bend))<1.e-5,(fr,k.name,k.value,bend)
        tips=[g[k][1] for k in DIG[1:]]
        root=max(v[2] for v in g.values())
        samples.append((fr,side,min(tips),min(p.values()),root))
        if closed or min(tips)<-.04 or min(p.values())<-.04 or root>-.05:
            print(side,fr,'tips',np.round(tips,3),'pairs',{k:round(v,3) for k,v in p.items()},'root',round(root,3),flush=True)
        assert min(tips)>0 and min(p.values())>0 and root<-.1,(side,fr,tips,p,root)
        if closed:
            assert max(tips)<.5 and p['TI']<.6
    if Path(bpy.data.filepath).stem=='Nell-Night-Glove':
        from nell_glove_study import COUNT, PEAK
        assert scene.frame_end==COUNT
        for frame in range(1,COUNT+1):
            scene.frame_set(frame)
            sample('L',frame,frame in (26,43,55,PEAK,84,109,131),frame==PEAK)
            if frame==131:
                assert out['Ring Middle.L']>.9 and out['Little Middle.L']>.9
                assert out['Index Middle.L']<0 and out['Middle Middle.L']<0
    else:
        for side in 'LR':
            z='.'+side
            for f in np.linspace(0.,1.,19):
                h['Fist'+z]=float(f)
                h.update_tag()
                sample(side,round(f,3),f==1.,f==1.)
            h['Fist'+z]=0.
            # Confirm a solo index curl clears the thumb without a keyed lift.
            for f in (.55,.7,.8,.875,.95):
                h['Index curl'+z]=f
                h.update_tag()
                sample(side,'Index %.3f'%f)
            for digit in DIG[1:]:
                h[digit+' curl'+z]=1.
                h.update_tag()
                sample(side,digit,True)
                assert out[digit+' Middle'+z]>.98
                assert all(abs(out[k+' Middle'+z])<.1 for k in DIG[1:] if k!=digit)
                h[digit+' curl'+z]=0.
            h.update_tag()
    a=np.array([t[2:] for t in samples])
    print(len(a),'samples. Minimum fingertip / palm, interdigit and shallowest root overlap mm',
          a[:,0].min(),a[:,1].min(),-a[:,2].max(),flush=True)

if __name__=='__main__':
    verify(bpy.context.scene)

