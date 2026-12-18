"""Fit both Station hands from their authored lofts, in bind-space millimetres.

Run once on an unsaved copy. The hand bones, grasp, glove seams, weights and
animation stay in the rig. The old color-split triangles are replaced with
continuous skin, shallow transverse creases and short, separate nail shells.
"""
from pathlib import Path
import sys
import bpy
import numpy as np
sys.path.insert(0,str(Path(__file__).resolve().parent))
from nell_load import fibres

# Number of sections and sides exposed to the contact diagnostic.
ROWS=93
SIDES=40
TAG='Nell hand fit'

def unit(x):
    return x/np.maximum(np.linalg.norm(x,axis=-1,keepdims=True),1.e-9)

def ramp(a,b,t):
    x=np.clip((t-a)/(b-a),0.,1.)
    return x*x*(3.-2.*x)

def gauss(x):
    return np.exp(-x*x)

def points(o):
    v=np.empty((len(o.data.vertices),3),dtype='f')
    o.data.vertices.foreach_get('co',v.ravel())
    return v.astype(float)*1000.

def lofts(o):
    x=points(o)
    f=np.empty((len(o.data.polygons),3),dtype='i')
    o.data.loops.foreach_get('vertex_index',f.ravel())
    for ids in sorted(fibres(o,x),key=min):
        if len(np.unique(x[ids],axis=0))!=392:continue
        # The palm-side and nail-side points are diametrically opposite
        # on each of the 28 source rings, regardless of hand orientation.
        t=f[(f[:,0]>=min(ids))&(f[:,0]<=max(ids))][:27*28].reshape((27,14,2,3))
        r=x[np.vstack([t[:,:,0,0],t[-1,:,1,2]])]
        yield r

def guide(r,left,i):
    c=r.mean(1)
    # Use physical arc length. Source sections are bunched at joints.
    d=np.diff(c,axis=0)
    ds=np.linalg.norm(d,axis=1)
    length=ds.sum()
    u=np.r_[0,np.cumsum(ds)/length]
    up=unit(r[0,0]-r[0,7])
    # Close the fan in toward the sash. Keep the curled side wrapped,
    # trimming its free terminal arc more than its contact arc.
    t=(u[:-1]+u[1:])*.5
    if left:
        flex=(.29,.53,.4,.265,.19)[i]
        angle=flex*(.32*ramp(0,.25,t)+.51*ramp(.2,.48,t)+.17*ramp(.58,.8,t))
        inward=unit(-up+np.sum(up*unit(d),axis=1)[:,None]*unit(d))
        d=d*np.cos(angle[:,None])+ds[:,None]*inward*np.sin(angle[:,None])
        # A relaxed hand closes toward the long finger. The proximal
        # fan stays seated inside the glove. Keep the little finger loose.
        spread=(-.185,-.20,-.045,.043,.107)[i]*ramp(.02,.30,t[:,None])
        d=d*np.cos(spread)+ds[:,None]*unit(np.cross(d,up))*np.sin(spread)
        d*=1.-(.14,.176,.165,.167,.162)[i]*ramp(0,.15,t[:,None])

    c=np.vstack([c[0],c[0]+np.cumsum(d,axis=0)])
    # Hermite interpolation plus a rotation-minimizing frame prevents a
    # twisting nail when the curled digit points toward its old normal.
    m=np.gradient(c,u,axis=0)
    # The closed hand had five nearly equal arcs. Stop each path at its
    # opposite finger’s length, retaining the proximal wrap on the grip.
    end=1. if left else min(1.,(54.8,63.,67.7,61.8,53.)[i]/length)
    t=np.linspace(0.,end,ROWS)
    j=np.clip(np.searchsorted(u,t)-1,0,len(u)-2)
    h=(u[j+1]-u[j])[:,None]
    a=(t-u[j])[:,None]/h
    centre=c[j]+(c[j+1]-c[j])*a*a*(3.-2.*a)+a*(1.-a)*h*((1.-a)*m[j]-a*m[j+1])
    tangent=unit(np.gradient(centre,axis=0))
    dorsal=[]
    for axis in tangent:
        up=unit(up-up.dot(axis)*axis)
        dorsal.append(up)
    dorsal=np.array(dorsal)
    across=unit(np.cross(tangent,dorsal))
    if left:
        twist=(-.06,.31,.36,.39,.40)[i]*ramp(.09,.78,t[:,None])
        dorsal,across=(np.cos(twist)*dorsal+np.sin(twist)*across,
                       np.cos(twist)*across-np.sin(twist)*dorsal)
    return centre,dorsal,across,length

def leather(glove,guides):
    """Refit each leather finger tube and its own edging, thread and seam."""
    v=points(glove)
    islands=sorted(fibres(glove,v),key=min)
    starts=[j for j,k in enumerate(islands) if len(np.unique(v[k],axis=0))==150]
    assert len(starts)==5
    change=np.zeros_like(v)
    for j,(c,*_) in zip(starts,guides):
        ids=np.concatenate(islands[j:j+10])
        relative=v[ids]-c[0]
        axis=unit(c[1]-c[0])
        depth=relative@axis
        offset=relative-depth[:,None]*axis
        shrink=.142*ramp(-9.,11.,depth)
        # Keep attachment to the palm. Take up excess leather at each cuff.
        change[ids]=-offset*shrink[:,None]-axis*(.083*np.maximum(depth,0.))[:,None]
    key=glove.shape_key_add(name='Tailored finger openings',from_mix=False)
    key.data.foreach_set('co',((v+change)*.001).astype('f').ravel())
    key.value=1.

def digit(g,i):
    """Sculpt around the existing centreline, with 93 × 40 indexed rows.

    t is the fraction of arc length. The rig's PIP and DIP pivots sit
    on rows 36 and 64, or row 53 for the thumb IP. Every row is balanced
    about its original centre so the edited tissue cannot move a pivot.
    """
    centre,dorsal,across,_=g
    radius=(7.98,6.63,6.75,6.32,5.53)[i]
    t=np.linspace(0.,1.,ROWS)[:,None]
    a=np.arange(SIDES)*(2*np.pi/SIDES)
    x,y=np.cos(a),np.sin(a)
    back=np.maximum(x,0.)
    front=np.maximum(-x,0.)
    sides=y*y
    handed=(1,-1,-.4,.45,1)[i]

    # Each shaft narrows where tendon runs close to the bone. Two angular
    # shoulders of the joint project just proximal to the crease. Central
    # tendon and paired lateral bands roll over these at different heights.
    width=1.092-.335*t-.09*ramp(.69,.94,t)
    width+=.037*gauss((t-.096)/.082)
    if i:
        width-=.061*gauss((t-.285)/.072)+.035*gauss((t-.528)/.091)
        joints=((36/92,1.),(64/92,.735))
    else:
        width-=.042*gauss((t-.416)/.1)
        joints=((53/92,1.),)
    relief=np.zeros((ROWS,SIDES))
    heat=np.zeros_like(relief)
    lateral=np.zeros_like(relief)
    compression=np.zeros_like(relief)
    for anchor,size in joints:
        offset=t-anchor
        # Asymmetric side lobes with a wider proximal face and a shorter
        # drop into the narrower shaft beyond the joint.
        q=offset+.009*handed*y
        shelf=gauss((q+.016)/(.046+.022*ramp(.02,-.025,q)))
        lobe=gauss((abs(y)-.70)/.249)*back
        lateral+=size*((.104+.033*sides)*shelf-.029*gauss((q-.068)/.041))
        relief+=size*((.12*back+.079*lobe+.022*front)*shelf
                      -.045*back*gauss((q-.080)/.044))
        # Interrupted arcs on the back, with short irregular stubs on the
        # radial and ulnar flanks. The palm has its own displaced furrow.
        line=q-.014*sides+.004*np.sin(4*a+1.7*i)
        dorsal_fold=back**1.55*(.067*gauss((line+.002)/.012)
                    +.048*gauss((line-.031-.006*y)/.010)
                    +.039*gauss((line+.036-.015*sides)/.011))
        fork=gauss((y-.37*handed)/.35)*back
        dorsal_fold+=.025*fork*gauss((line+.017+.043*y)/.010)
        palmar_fold=front**1.7*(.081*gauss((line+.022)/.014)
                              +.031*gauss((line-.013)/.011))
        fold=size*(dorsal_fold+palmar_fold)
        relief-=fold
        compression+=fold
        heat+=.56*size*gauss((q+.01)/.062)+6.0*fold

    # Thin tendon, then a shallow side plane and a broad flexor pad.
    # The soft distal pulp extends past the nail, below its free edge.
    tendon=back*gauss(y/.26)*ramp(.84,.67,t)
    relief+=.039*tendon+.018*back*gauss((abs(y)-.56)/.11)*ramp(.87,.55,t)
    relief+=front*(.10*gauss((t-.236)/.108)+.116*gauss((t-.529)/.094))
    pulp=gauss((t-.852)/.112)
    relief+=.15*front**1.35*pulp
    lateral+=.034*pulp*(1.-.32*handed*y)
    dome=np.sqrt(np.maximum(.00018,1.-np.maximum(0.,(t-.892)/.108)**2))
    # The nail sits in a depressed trough, bounded by two fleshy folds.
    # Use the same arc for the skin ledge and the proximal plate rim.
    length=(.218,.18,.171,.179,.186)[i]
    half=(.883,.826,.84,.805,.78)[i]
    angle=(a+np.pi)%(2*np.pi)-np.pi
    side=angle/half
    root=.943-length+.18*length*side**2
    nail_zone=ramp(-.029,.019,t-root)*ramp(.987,.945,t)
    seat=nail_zone*ramp(1.12,.78,abs(side))
    wall=nail_zone*gauss((abs(side)-1.09)/.15)
    cuticle=gauss((t-root+.008)/.017)*ramp(1.17,.83,abs(side))
    relief+=.057*wall+.048*cuticle-.095*seat
    # A broad dorsal plane, small lateral facets and a flatter palmar
    # contact patch give distinct transverse and longitudinal silhouettes.
    w=radius*y*(width+lateral+.046*x*x)*dome
    z=radius*x*(.922*width+relief+.090*sides)*dome
    w-=w.mean(1,keepdims=True)
    z-=z.mean(1,keepdims=True)
    p=centre[:,None]+dorsal[:,None]*z[...,None]+across[:,None]*w[...,None]
    heat+=.38*pulp+.42*cuticle+.31*wall
    colors=np.array([.544,.242,.179])+heat[...,None]*[-.064,-.111,-.082]
    colors*=np.maximum(.78,1.-2.75*compression)[...,None]
    colors*=1.+(.015*np.sin(8*a+t*4)+.018*front-.031*sides)[...,None]

    # A continuous crowned plate with rounded shoulders. Its root and
    # margins dip inside the seat. The small free edge leaves the pulp
    # before returning under the visible lip.
    v=np.linspace(0.,1.,19)[:,None]
    u=np.linspace(-1.,1.,17)
    taper=1.-.071*ramp(.65,1.,v)+.024*np.sin(np.pi*v)
    nt=.943-length+length*v+length*(.18*(1.-v)-.113*v)*u*u
    na=half*u*taper
    row=nt*(ROWS-1)
    col=na*(SIDES/(2.*np.pi))
    r=np.floor(row).astype(int)
    k=np.floor(col).astype(int)
    a=(row-r)[...,None]
    b=(col-k)[...,None]
    skin=(1.-a)*((1.-b)*p[r,k]+b*p[r,k+1])+a*((1.-b)*p[r+1,k]+b*p[r+1,k+1])
    normal=unit((1.-a)*dorsal[r]+a*dorsal[r+1])
    # Smooth out small skin corrugations beneath the harder keratin.
    lift=.275+.24*(1.-u*u)+.12*np.sin(v*np.pi)
    lift+=.082*ramp(.8,.96,v)
    lift-=.71*gauss(v/.072)+.435*gauss((abs(u)-1.)/.113)+.69*ramp(.944,1.,v)
    plate=skin+lift[...,None]*normal
    plate[:,1:-1]=.5*plate[:,1:-1]+.25*(plate[:,:-2]+plate[:,2:])
    nail=np.array([.509,.203,.178])+ramp(.863,.958,v)[...,None]*[.19,.224,.166]
    nail=nail+.082*gauss((v-.144+.22*u*u)/.089)[...,None]
    nail*=1.-.36*(gauss(v/.061)+gauss((abs(u)-1.)/.114))[...,None]
    return p,colors,plate,nail

def construct(o,side,guides,material):
    colors=[]
    verts=[]
    faces=[]
    nail=[]
    def surface(p,c,roundtrip):
        idx=len(verts)
        rows,cols=p.shape[:2]
        verts.extend(p.reshape(-1,3))
        colors.extend(c.reshape(-1,3))
        rings=np.arange(idx,len(verts)).reshape((rows,cols))
        if roundtrip:
            faces.extend([tuple(rings[0,::-1]),tuple(rings[-1])])
            nail.extend([0,0])
            rings=np.column_stack([rings,rings[:,0]])
        f=np.stack([rings[:-1,:-1],rings[:-1,1:],rings[1:,1:],rings[1:,:-1]],axis=-1)
        faces.extend(f.reshape(-1,4).tolist())
        nail.extend([int(not roundtrip)]*int(f.size//4))
    for i,g in enumerate(guides):
        p,c,s,n=digit(g,i)
        surface(p,c,True)
        surface(s,n,False)
    old=o.data
    mesh=bpy.data.meshes.new('Nell · Hand.'+side)
    mesh.from_pydata((np.array(verts)*.001).tolist(),[],faces)
    mesh.materials.append(old.materials[0])
    mesh.materials.append(material)
    mesh.polygons.foreach_set('material_index',np.asarray(nail,'i'))
    mesh.polygons.foreach_set('use_smooth',np.ones(len(nail),bool))
    color=mesh.color_attributes.new(name='Pigment',type='FLOAT_COLOR',domain='POINT')
    color.data.foreach_set('color',np.column_stack([colors,np.zeros(len(colors))]).astype('f').ravel())
    mesh.update()
    o.data=mesh
    name='hand.'+side
    group=o.vertex_groups.get(name) or o.vertex_groups.new(name=name)
    group.add(list(range(len(verts))),1.,'REPLACE')
    o[TAG]=1
    o.update_tag()

def apply(scene):
    if scene.objects['armL · Skin'].get(TAG):return
    nail=scene.objects['armL · Skin'].data.materials[0].copy()
    nail.name='Nail'
    bs=nail.node_tree.nodes.get('Principled BSDF')
    if bs:
        for name,x in [('Roughness',.36),('Coat Weight',.16),('Coat Roughness',.26),
                       ('Subsurface Weight',.048)]:
            if not bs.inputs[name].is_linked:bs.inputs[name].default_value=x
    for side in ('L','R'):
        skin=scene.objects['arm'+side+' · Skin']
        glove=scene.objects['arm'+side+' · Kid leather']
        guides=[guide(r,side=='L',i) for i,r in enumerate(lofts(skin))]
        assert len(guides)==5 and skin.data.shape_keys is None
        leather(glove,guides)
        construct(skin,side,guides,nail)
    bpy.context.view_layer.update()


