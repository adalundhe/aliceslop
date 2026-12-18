"""Wet groom correction for an already solved Nell performance.

Use apply(scene, wet=.68) once on a fresh bake, after settling the locks and
free hairs. The original shape key timing, drivers and materials stay intact.
Units are metres and seconds. All gains are artistic approximations.
"""
import bpy
import numpy as np
from mathutils.bvhtree import BVHTree


def norm(v):
    return np.sqrt(np.maximum(1.e-22, np.einsum('...i,...i->...',v,v)))[...,None]


def read(key):
    v=np.empty((len(key.data),3),'f')
    key.data.foreach_get('co',v.ravel())
    return v.reshape(-1,28,3).astype(float)


def rain_access(scene,hair,frames,poses,arc):
    # Match the station rain direction. Rasterize the deformed locks and
    # complexion from upstream. Average over the take to model retained
    # moisture when a patch has just moved under cover.
    axis=np.array([.47,-.082,.91])
    axis/=norm(axis)
    right=np.cross(axis,[0.,0.,1.])
    right/=norm(right)
    basis=np.column_stack((right,np.cross(axis,right),axis)).astype('f')
    samples=np.unique(np.linspace(0,len(poses)-1,4,dtype=int))
    access=np.zeros_like(arc)
    for i in samples:
        scene.frame_set(frames[i])
        deps=bpy.context.evaluated_depsgraph_get()
        origin=np.asarray(hair.matrix_world.translation)
        def project(obj,verts):
            matrix=np.asarray(obj.matrix_world)
            x,y,z=((verts@matrix[:3,:3].T+matrix[:3,3]-origin)@basis).T
            grid=np.clip(np.rint(np.stack([x,y])*1060)+512,4,1019).astype(int)
            return grid[0]*1024+grid[1],z
        depth=np.full(1024*1024,-1.,'f')
        for name in ('head · Chestnut','head · Chestnut.001','head · Complexion'):
            obj=scene.objects[name].evaluated_get(deps)
            v=np.empty((len(obj.data.vertices),3),'f')
            obj.data.vertices.foreach_get('co',v.ravel())
            index,z=project(obj,v)
            np.maximum.at(depth,index,z)
        index,z=project(hair,read(poses[i]).reshape(-1,3))
        visible=sum(depth[index+j*1024+k]<z+.002 for j in (-2,0,2) for k in (-2,0,2))/9.
        access+=visible.reshape(arc.shape)/len(samples)
    # Exposed stations also conduct some water down the hanging shaft.
    drain=access.copy()
    for j in range(1,arc.shape[1]):
        transfer=np.exp(-(arc[:,j]-arc[:,j-1])/.085)
        drain[:,j]=np.maximum(access[:,j],drain[:,j-1]*transfer)
    return .58+.42*drain


def family_contacts(rest,arc):
    # Six fibres descend from each path. Matching by vertex index would
    # pull a longer end toward its neighbour's root. Sample all neighbours
    # at the same distance from the scalp and exclude missing tip sections.
    n,m=arc.shape
    assert (n,m)==(6*127,28)
    peers=(np.arange(n)[None,:]+127*np.arange(1,6)[:,None])%n
    shaft=arc[peers]
    miss=np.maximum(0.,arc[None]-shaft[:,:,-1:])
    weight=np.clip(1.-miss/.003,0.,1.)
    j=np.sum(shaft[:,:,None,:]<arc[None,:,:,None],axis=-1)
    j=np.clip(j,1,m-1)
    b=peers[:,:,None]*m+j
    a=b-1
    x=arc.ravel()
    fraction=np.clip((arc[None]-x[a])/(x[b]-x[a]),0.,1.)[...,None]
    # Model transversely separated strands with finite contact widths.
    # A bridge forms when they draw near and drains after separation.
    adhesion=np.zeros_like(weight)
    def pull(q,width,amount,dt):
        v=q.reshape(-1,3)
        neighbour=v[a]*(1.-fraction)+v[b]*fraction
        d=neighbour-q
        axis=np.gradient(q,axis=1)
        axis/=norm(axis)
        d-=axis*np.einsum('...i,...i->...',axis,d)[...,None]
        r=norm(d)[...,0]
        tangent_radius=width.ravel()[a]+width[None]
        # The envelope represents a small spray-soaked bunch at this LOD.
        # Widths separate the rendered surfaces even at full strength.
        reach=.0007+.00115*amount[None]
        wet_near=weight*np.exp(-(r/reach)**2)
        adhesion[:]+=(wet_near-adhesion)*(1.-np.exp(-dt/.065))
        strength=adhesion*np.clip(1.-r/.005,0.,1.)
        force=(1.-tangent_radius/r)*strength
        force=np.where(force<0.,np.maximum(force,-3.),force)
        shift=np.sum(d*force[...,None],axis=0)
        return shift/np.maximum(.85,strength.sum(axis=0))[...,None]
    return pull


def collision_patch(scene,hair,curves):
    # Keep just triangles near potential contacts. Inflate path occupancy
    # by one cell to cover cheek motion, water sag and the intervals between
    # samples. Refresh vertices and triangle normals on every frame.
    deps=bpy.context.evaluated_depsgraph_get()
    skin=scene.objects['head · Complexion']
    def surface():
        obj=skin.evaluated_get(deps)
        p=np.empty((len(obj.data.vertices),3),'f')
        obj.data.vertices.foreach_get('co',p.ravel())
        matrix=np.array(hair.matrix_world.inverted()@obj.matrix_world)
        return p@matrix[:3,:3].T+matrix[:3,3]
    mesh=skin.evaluated_get(deps).data
    tri=np.empty((len(mesh.loop_triangles),3),'i')
    mesh.loop_triangles.foreach_get('vertices',tri.ravel())
    def cell(x):
        return np.floor(x/.011).astype('i')@np.array([1,128,16384])
    active=np.unique(np.concatenate([cell(read(key)).ravel() for key in curves[::12]]))
    adjacent=np.arange(-1,2)
    offsets=adjacent[:,None,None]+128*adjacent[None,:,None]+16384*adjacent[None,None,:]
    keep=np.isin(cell(surface()),(active[:,None]+offsets.ravel()).ravel())
    verts,inv=np.unique(tri[keep[tri].any(axis=1)],return_inverse=True)
    faces=inv.reshape(-1,3).tolist()
    def rebuild():
        return BVHTree.FromPolygons(surface()[verts].tolist(),faces,all_triangles=True)
    return rebuild


def contact(pose,rest,lengths,tree,arc):
    # Sphere-plane projection preserves each link's length while slipping
    # over animated skin. Let the filament leave its follicle gradually.
    result=rest.copy()
    hits=0
    for j in range(2,rest.shape[1]):
        start=result[:,j-1]
        length=lengths[:,j-1]
        edge=pose[:,j]-start
        edge*=length/norm(edge)
        q=start+edge
        # Broad phase for this asset. The trailing ends lie beyond the jaw.
        nearby=np.flatnonzero((q[:,2]>-.099)&(np.abs(q[:,1])<.087))
        for i in nearby:
            point,normal,_,distance=tree.find_nearest(q[i],.014)
            if point is None:continue
            axis=np.asarray(normal)
            clearance=.00039
            remaining=(np.asarray(point)-start[i])@axis+clearance
            dot=edge[i]@axis
            if dot>=remaining:continue
            release=np.clip((arc[i,j]-.011)/.032,0.,1.)
            if release<=0.:continue
            target=dot+release*(remaining-dot)
            h=min(length[i,0]*.985,target)
            if h<=dot:continue
            v=edge[i]-dot*axis
            v*=np.sqrt(max(0.,length[i,0]**2-h*h))/norm(v)
            q[i]=start[i]+v+h*axis
            hits+=1
        result[:,j]=q
    return result,hits


def locks(scene,wet):
    """Additional angular drag on the eight lock hinges and six flex tracks."""
    body=scene.objects['Nell · Performance']
    ad=body.animation_data
    curves=ad.action.layers[0].strips[0].channelbag(ad.action_slot).fcurves
    dt=scene.render.fps_base/scene.render.fps
    for c in curves:
        path=c.data_path
        hinge=path.startswith(('pose.bones["locks.','pose.bones["ends.','pose.bones["temple.'))
        if not hinge and not path.startswith(('["Wisp ','["Tip ','["Air ')):continue
        pts=c.keyframe_points
        if not pts:continue
        coords=np.empty((len(pts),2),'f')
        pts.foreach_get('co',coords.ravel())
        raw=coords[:,1].copy()
        smooth=raw[0]
        gain=1.-np.exp(-dt/(.086 if 'ends.' in path else .057))
        for i,value in enumerate(raw):
            smooth+=gain*(value-smooth)
            delayed=.87*smooth+.13*raw.mean() if hinge else .81*smooth
            coords[i,1]=value+wet*(delayed-value)
        # Translate handles with their knot so existing ease remains intact.
        if scene.objects.get('Nell · Recovery record') and len(pts)==289:
            coords[-1,1]=coords[96,1]
        for attr in ('handle_left','handle_right'):
            xy=np.empty_like(coords)
            pts.foreach_get(attr,xy.ravel())
            xy[:,1]+=coords[:,1]-raw
            pts.foreach_set(attr,xy.ravel())
        pts.foreach_set('co',coords.ravel())
        c.update()
    body.update_tag()


def apply(scene,wet=.68):
    """Bake once on a fresh performance. Return measured movement in mm."""
    if not 0.<=wet<=1.:raise ValueError('wet must be between zero and one')
    if wet==0.:return {}
    hair=scene.objects['Nell · Free fibres']
    keys=hair.data.shape_keys.key_blocks
    rest=read(keys['Basis'])
    lengths=norm(np.diff(rest,axis=1))
    arc=np.pad(np.cumsum(lengths[...,0],axis=1),((0,0),(1,0)))
    span=arc[:,-1:]
    u=arc/span
    rng=np.random.default_rng(960)
    exposure=rng.uniform(.68,1.,(127,1))
    exposure[:37]*=.8
    exposure[51:71]*=1.08
    water=wet*np.tile(exposure,(6,1))*rng.uniform(.78,1.18,(762,1))*(.68+.59*u)
    free=np.clip((u-.045)/.46,0.,1.)
    free=free**2*(3.-2.*free)
    free[:,:2]=0.
    radius=np.array([[p.radius for p in c.points] for c in hair.data.splines])*hair.data.bevel_depth
    old=(scene.frame_current,scene.frame_subframe)
    frames=range(scene.frame_start,scene.frame_end+1)
    poses=[keys['Wind %05d'%fr] for fr in frames]
    dt=scene.render.fps_base/scene.render.fps
    gravity=np.array(scene.gravity) if scene.use_gravity else np.zeros(3)
    suspended=None
    pull=family_contacts(rest,arc)
    try:
        water=np.minimum(1.,water*rain_access(scene,hair,frames,poses,arc))
        scene.frame_set(frames[0])
        rebuild=collision_patch(scene,hair,poses)
        hits=0
        shifts=[]
        stretch=0.
        for index,(fr,key) in enumerate(zip(frames,poses)):
            scene.frame_set(fr)
            tree=rebuild()
            dry=read(key)
            if suspended is None:suspended=dry.copy()
            # Water adds lag and load. The existing solve supplies moving
            # roots, inertia, shoulder contact, wind, bending and gravity.
            suspended+=(dry-suspended)*(1.-np.exp(-dt/(.045+.084*water*u)))[...,None]
            wet_free=(water*free)[...,None]
            damp=dry+.88*wet_free*(suspended-dry)
            g=gravity@np.array(hair.matrix_world.to_3x3())
            damp+=g*wet_free*(.000235*u**1.83*span/.19)[...,None]
            delta=pull(damp,radius,water,dt if index else 1.)
            # Suppress isolated kinks between adjacent contact stations.
            delta[:,1:-1]=.25*delta[:,:-2]+.5*delta[:,1:-1]+.25*delta[:,2:]
            result,n=contact(damp+.84*wet_free*delta,rest,lengths,tree,arc)
            hits+=n
            if scene.objects.get('Nell · Recovery record') and fr==289:
                result=read(keys['Wind 00097'])
            assert np.isfinite(result).all() and np.array_equal(result[:,:2],rest[:,:2])
            data=result.astype('f')
            stretch=max(stretch,float(abs(norm(np.diff(data,axis=1))-lengths).max()))
            assert stretch<2.5e-7,stretch
            shifts.append(norm(result[:,-1]-dry[:,-1]))
            key.data.foreach_set('co',data.ravel())
            if index%32==0:print('Wet fibres',fr,'contacts',n,flush=True)
        locks(scene,wet)
        hair['Wet groom']=wet
        hair.data.update_tag()
        stats={'root_mm':0.,'peak_stretch_mm':stretch*1000,'contacts':hits,
               'tip_delta_mm_p50_p95_peak':np.percentile(shifts,[50,95,100])*1000}
        print('Wet fibre pass',stats,flush=True)
        return stats
    finally:
        scene.frame_set(old[0],subframe=old[1])
