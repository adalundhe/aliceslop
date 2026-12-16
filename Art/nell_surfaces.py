"""Low byte = surface, high byte = movement. See FFinishes and EOrraMotion."""
from math import exp,sin,atan2
FINISHES = ('','cloth','wool','silk','cotton','skin','hide','metal','gem','nail',
            'hair','face','eye','lip','brow')
MOTIONS = ('','root','skirt','panel','lining','ribbon','chain','bow','sleeve','cuff',
           *(f'digit{i}' for i in range(5)),*(f'lock{i}' for i in range(16)),
           *(f'wisp{i}' for i in range(16)),'globe')

def tag(label):
    base,_,motion=label.partition(':')
    return FINISHES.index(base) | MOTIONS.index(motion)<<8

# Rest-space coordinates are millimetres on the curved skin. Keep the
# muzzle and canthi registered while unfolding the sides towards the ears.
def complexion(p, *, outline=False):
    from nell import HEAD_DROP_MM
    x,y,z=(1000*v for v in p)
    return complexion_mm(x, y, z+HEAD_DROP_MM, outline=outline)


def complexion_mm(x, y, z, *, outline=False):
    """Rest projection in sculpt mm. Keep UV relaxation independent of finish coverage."""
    from nell_dermis import SPAN, TOP
    def smooth(low,high,n):
        t=max(0,min(1,(n-low)/(high-low)))
        return t*t*(3-2*t)
    if x<3 or z<1478 or z>1658:return (.5,.5,0.)
    w=abs(y)
    u=y+(1 if y>0 else -1)*smooth(32,65,w)*max(0.,78-x)*.58
    u+=.31*y*exp(-((z-1555)/18)**2-(y/16)**2)
    a=smooth(10,47,x)*smooth(0,15,min(90-abs(u),TOP-z,z-1478))
    h=abs(z-1522.)
    if w<23. and h<6.:
        inner=smooth(78.,82.,x)
        if not outline:
            # The mouth returns into unpainted mucosa. Open out towards
            # the two cheek beds on a C1 curve without changing the deep
            # return, centre of either lip or the uncovered skin outside.
            exposed=smooth(75.4,77.1,x)*smooth(17.3,19.8,w)
            edge=1.-(1.-smooth(19.2,23.,w))*(1.-smooth(2.1,6.,h))
            inner+=(1.-inner)*exposed*edge
        a*=inner
    a*=1-smooth(1630,1646,z)
    if 3.2<w<12.7 and x<95:a*=1-.93*exp(-((z-1547.5)/1.52)**2-((w-8.2)/3.04)**4)
    return max(0,min(1,.5+u/SPAN)),(TOP-z)/SPAN,a

def relax(mesh,values,limit):
    """Use actual 3D edge lengths to redistribute UVs across raised areas.
    A soft tether keeps feature centres and lip margin registered."""
    import numpy as np
    from nell import HEAD_DROP_MM
    from nell_dermis import SPAN
    p=np.empty(3*len(mesh.vertices),'f')
    mesh.vertices.foreach_get('co',p)
    p=p.reshape(-1,3)[:limit]*1000
    p[:,2]+=HEAD_DROP_MM
    e=np.empty(len(mesh.edges)*2,np.int32)
    mesh.edges.foreach_get('vertices',e)
    e=e.reshape(-1,2)
    e=e[(e<limit).all(axis=1)]
    q=np.asarray(values[:limit])
    e=e[(q[e,2]>.04).all(axis=1)]
    i,j=e.T
    target=np.linalg.norm(p[i]-p[j],axis=1)
    init=q[:,:2]*SPAN
    uv=init.copy()
    weights=np.maximum(1,np.bincount(e.ravel(),minlength=limit))
    pin=np.where((abs(p[:,2]-1522)<11)&(abs(p[:,1])<23),.44,.086)
    for _ in range(18):
        vec=uv[j]-uv[i]
        mag=np.maximum(.02,np.linalg.norm(vec,axis=1))
        error=vec*np.clip(1-target[:,None]/mag[:,None],-.86,.85)
        step=np.column_stack([np.bincount(i,h,minlength=limit)-np.bincount(j,h,minlength=limit) for h in error.T])
        uv+=.43*(step/weights[:,None]+(init-uv)*pin[:,None])
    q[:,:2]=uv/SPAN
    values[:limit]=q.tolist()

def iris(p):
    # Curved cornea has its own texture space. Map the iris and grey limbus
    # continuously into a muted sclera. The rims ride on their own lid meshes.
    from nell import HEAD_DROP_MM
    y,z=1000*p.y,1000*p.z+HEAD_DROP_MM
    side=1 if y>0 else -1
    h=y-30.22*side+1.25
    k=z-1581.15-.14*side
    radius=(h*h+k*k)**.5
    return ((905 if side>0 else 370)+h*8.4)/1254,(373-8.4*k)/1254,.99*max(0,min(1,(6.85-radius)/1.28))

def map_head(mesh,art,flow):
    import bpy
    tags=mesh.attributes["orra_tag"].data
    values=[flow[v.index] if v.index in flow else complexion(v.co,outline=True) for v in mesh.vertices]
    limit=0
    for poly in mesh.polygons:
        if tags[poly.index].value&255 not in (11,13):break
        limit=max(limit,max(poly.vertices)+1)
    assert limit>0
    relax(mesh,values,limit)
    # The existing coverage cutoff in relax selects UV edges. Update the
    # material weight only after the chart is settled. No eye or flow rows.
    for i in range(limit):
        if i not in flow:
            values[i][2]=complexion(mesh.vertices[i].co)[2]
    for poly in mesh.polygons:
        if tags[poly.index].value&255==12:
            for i in poly.vertices: values[i]=iris(mesh.vertices[i].co)
    layer=mesh.uv_layers.new(name='Complexion')
    layer.data.foreach_set('uv',[n for loop in mesh.loops for n in (values[loop.vertex_index][0],1-values[loop.vertex_index][1])])
    mask=mesh.attributes.new('complexion_mix','FLOAT','POINT')
    mask.data.foreach_set('value',[t[2] for t in values])
    image=bpy.data.images.load(str(art/'Surfaces'/'NellComplexion.png'),check_existing=True)
    image.use_fake_user=True
    image.filepath='//Surfaces/NellComplexion.png'
