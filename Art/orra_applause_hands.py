"""Build the two suspended hands for Last Applause in native Blender.

Run from the project root in background Blender with --factory-startup.
The editable source and evaluated stream contain the same centimetre-space
models. See Anatomy/Applause/README.md for units, scale and source.
"""
from pathlib import Path
import json
import math
import sys
import struct
import bpy
import bmesh
import numpy as np
from math import sin, cos, tau

ART = Path(__file__).resolve().parent
sys.path.insert(0, str(ART))
import orra_palmar
import orra_wrist
from orra_nail_folds import NailBed,plate_color
RIG = ART / "Anatomy" / "Applause"
cage = json.loads((RIG / "hand.json").read_text())
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.unit_settings.system = 'METRIC'
scene.unit_settings.scale_length = .01
scene.render.engine = "CYCLES"
scene.cycles.device = 'GPU'
# Coordinates in the imported local space. The hand is suspended fingers
# down, thumb toward +Y. End of distal bone is inside the soft finger pad.
# Four flexing rays from MCP through distal pad and the CMC ray at index 4.
LANDMARKS = np.array([
    [(-.03,3.55,-10.34),(.15,4.15,-14.48),(-.68,5.08,-16.78),(-1.12,5.38,-18.49)],
    [( .02,1.22,-10.65),(.21,1.38,-15.17),(-.54,1.65,-17.98),(-1.35,1.83,-20.01)],
    [(-.12,-1.19,-10.18),(-.39,-1.40,-14.71),(-1.37,-1.31,-17.21),(-2.0,-1.17,-18.87)],
    [(-.67,-3.35,-9.56),(-1.18,-4.55,-12.78),(-1.69,-4.90,-14.76),(-2.06,-5.15,-16.19)],
    [(-1.65,2.54,-3.2),(-2.10,5.92,-6.44),(-2.46,7.81,-8.67),(-2.45,8.61,-10.81)]
])
NAMES = ['fore','long','annular','little','opposable']
def ramp(x, lo, hi):
    y = np.clip((x-lo)/(hi-lo),0.,1.)
    return y*y*(3.-2.*y)
def bell(x, center, scale):
    return np.exp(-np.square((x-center)/scale))
def unit(p):
    return p/np.maximum(np.linalg.norm(p,axis=-1,keepdims=True),1.e-10)
def smooth(mesh):
    mesh.polygons.foreach_set("use_smooth",np.ones(len(mesh.polygons),dtype=bool))
def mesh_object(name, points, faces):
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(points, [], faces)
    mesh.update()
    obj = bpy.data.objects.new(name,mesh)
    scene.collection.objects.link(obj)
    smooth(mesh)
    return obj
def coords(mesh,prop):
    dst = np.empty((len(mesh.vertices),3),dtype=np.float32)
    mesh.vertices.foreach_get(prop,dst.ravel())
    return dst.astype(np.float64)
def position(raw,n):
    # Different palms and index lengths. The swollen left ulnar heel and
    # a shortened right index disturb a perfectly reflected silhouette.
    x,y,d=raw.T
    z=-d
    u=6.-x*7.95
    w=60.-y*7.79
    h=20.8+z*8.72
    if n:
        w-=1.4*ramp(y,1.,4.)*ramp(z,6.,17.)
        h-=4.6*ramp(y,2.6,3.5)*ramp(z,11.,18.)
        u+=1.63*bell(z,13.6,6.)*ramp(-y,0.,3.7)
    else:
        u+=1.37*bell(z,5.2,3.2)*bell(y,-2.,1.7)
        w+=1.15*ramp(-y,1.,4.)*ramp(z,8.,15.)
    return np.stack((u,w,h),axis=1)
def bind(pos,rays):
    # Closest articulated axes. Soft interpolation is confined to the
    # commissures. An attached fingertip can never be pulled by its neighbour.
    nr=len(pos)
    ranges=np.empty((nr,5))
    weights=np.empty_like(ranges)
    for i,line in enumerate(rays):
        best=np.full(nr,1.e10)
        along=np.zeros(nr)
        for j,(a,b) in enumerate(zip(line,line[1:])):
            axis=b-a
            t=np.clip(np.sum((pos-a)*axis,axis=1)/np.dot(axis,axis),0.,1.)
            dist=np.linalg.norm(pos-a-t[:,None]*axis,axis=1)
            along=np.where(dist<best,t+j,along)
            best=np.minimum(best,dist)
        ranges[:,i]=best
        weights[:,i]=ramp(along,-.10,.32)+ramp(along,.78,1.22)+ramp(along,1.74,2.26)
        weights[:,i]*=ramp(np.sum((pos-line[0])*unit(line[1]-line[0]),axis=1),-9.,11.)
    # The first metacarpal travels under the palm. A soft boundary at
    # the radial side of the thenar eminence leaves the central palm stable.
    weights[:,4]*=ramp(pos[:,0]-pos[:,1]*.48,1.,21.)
    index=np.argmin(ranges,axis=1)
    digit=index.astype(np.float64)
    value=weights[np.arange(nr),index]
    for i in range(3):
        region=((index==i)|(index==i+1))&(pos[:,2]<134.)
        edge=ramp(ranges[:,i]-ranges[:,i+1],-4.2,4.2)
        region&=(edge>0.)&(edge<1.)
        digit[region]=i+edge[region]
        value[region]=((1.-edge)*weights[:,i]+edge*weights[:,i+1])[region]
    return value,digit,index
def crease_sheet(n):
    """Relax signed relief in narrow strips of gliding skin.

    There are two material faces at each of 15 joints. Each sheet has
    19 lateral lanes and 57 rows. Pinned creases leave excess length at
    extension on the dorsal sheet and at flexion on the palmar sheet.
    Units are centimetres on the Studio hand, before giant scale.
    """
    rows, lanes = 57, 19
    I,J,S,V,U = np.indices((5,3,2,lanes,rows), dtype=float)
    u = (U/(rows-1)-.5)*2.
    v = (V/(lanes-1)-.5)*2.
    phase = 1.778*I+.772*J+.338*n+1.34*S
    offset = .068*np.cos(phase)+.026*np.sin(phase*3.215)
    # A central attachment, two oblique splinters and partial returns.
    arch = v*v*(.071+.087*np.sin(phase))+.058*v*np.cos(phase*.912)
    s = u - arch - offset + .022*np.sin(6.37*v+phase) + .009*np.cos(13.6*v+u)
    diameter = .77+.21*np.cos(.89*phase+v)
    s *= diameter
    main = bell(s,-.042,.050)
    radial = bell(s,.239+.072*v+.053*np.sin(4*v+phase),.043)*ramp(v,-.89,-.16)
    ulnar = bell(s,-.291+.053*v-.042*np.sin(4*v+phase),.056)*ramp(v,.89,.12)
    split = bell(s,.12-.063*v,.033)*ramp(v,.43,-.36)
    web = bell(s,-.486+.11*np.sin(1.3*v+phase),.037)*ramp(v,-.74,-.36)*ramp(v,1.,.77)
    tethers = np.clip(main+.86*radial+.88*ulnar+.55*split+.51*web,0.,1.)
    # The volar side is thick glabrous skin. Its deep transverse
    # attachment and occasional offset companion are unlike the web of
    # shallow extension pleats on the back of a hinge. Use one crossing
    # at the distal pad and an incomplete paired fold at the middle.
    furrow = u - (.137*v*v-.082*v*np.sin(phase)+.027*np.cos(4.07*v+phase))
    tether = bell(furrow, .041*np.sin(phase), .082+.014*np.cos(phase))
    companion = bell(furrow,-.288+.085*v*np.sin(phase),.064)*ramp(np.cos(phase)*v,-.28,.21)
    tethers = np.where(S>0,np.minimum(1.,tether+companion*np.where(J==1,.85,.17)),tethers)
    edge = ramp(abs(v),1.,.48)*ramp(abs(u),1.,.46)
    pad = edge*(.026*bell(s,.081,.21)+.036*bell(s,-.19,.27))
    anchor = -np.where(S==0,.086,.052)*edge*tethers
    seed = pad+anchor
    # Solve two-dimensional in-plane tensile springs with stretch across
    # lanes, a bending penalty for high curvature, and a sliding foundation.
    pitch = 2./(rows-1)
    cross = 2./(lanes-1)
    depth = .92+.083*np.sin(phase)
    rest = edge*(1.-.157*J)*(.173+.091*S)*depth
    rest = np.where(S>0,rest*(.38+.29*bell(furrow,-.08,.32)),rest)
    contracted = pitch*(1.-.5*(rest[...,1:]+rest[...,:-1]))
    h = seed.copy()
    vel = np.zeros_like(h)
    for _ in range(82):
        dx = np.diff(h,axis=-1)
        stretch = np.sqrt(contracted*contracted+dx*dx)
        restoring = (1.-pitch/stretch)*dx
        force = .018*(seed-h) + .19*tethers*(anchor-h)
        force[...,1:] -= restoring
        force[...,:-1] += restoring
        dy=np.diff(h,axis=-2)
        fy=(1.-cross/np.sqrt(cross*cross+dy*dy))*dy
        force[...,1:,:]-=fy
        force[...,:-1,:]+=fy
        bend=np.diff(h,n=2,axis=-1)*.084
        force[...,2:]-=bend
        force[...,1:-1]+=2.*bend
        force[...,:-2]-=bend
        vel = .727*vel+.206*force
        h = (h+vel)*(.963+.037*edge)
        h[...,0]=h[...,-1]=0.
        h[...,0,:]=h[...,-1,:]=0.
    if not np.isfinite(h).all() or h.max()>.19 or h.min()<-.19:
        raise ValueError("Unstable cutaneous sheet")
    print("Knuckle sheet",n,h.shape,round(float(h.min()),5),round(float(h.max()),5))
    return h

def sample_sheet(a,u,v):
    z=np.clip((u*.5+.5)*(a.shape[1]-1),0.,a.shape[1]-1.00001)
    x=np.clip((v*.5+.5)*(a.shape[0]-1),0.,a.shape[0]-1.00001)
    i=x.astype(int); j=z.astype(int)
    fx=x-i
    fy=z-j
    return ((1.-fy)*((1.-fx)*a[i,j]+fx*a[i+1,j])+
            fy*((1.-fx)*a[i,j+1]+fx*a[i+1,j+1]))

def refine_pads(mesh):
    # Only the knuckles, palmar furrows, suture and open pocket need
    # enough edges to carry the smaller physical wrinkles and lips.
    p=coords(mesh,"co")
    a,b,z=p[:,0],p[:,1],-p[:,2]
    select=(abs(z-3.94+.32*b+.24*np.sin(1.97*b))<.84)&(a>-.45)
    select|=(z>.08)&(z<11.23)&(a<.06)&(abs(b)<5.48)
    for i,ray in enumerate(LANDMARKS):
        for j,site in enumerate(ray[:3]):
            direction=unit(ray[j+1]-ray[max(j-1,0)])
            ds=p-site
            u=np.sum(ds*direction,axis=1)
            near=(np.sum(ds*ds,axis=1)<(2.03 if j==0 else 1.61)**2)
            select|=near&(abs(u)<(.96 if j==0 else .79))
    bm=bmesh.new()
    bm.from_mesh(mesh)
    bm.verts.index_update()
    cuts=[e for e in bm.edges if all(select[v.index] for v in e.verts)]
    bmesh.ops.subdivide_edges(bm,edges=cuts,cuts=1,use_grid_fill=True,smooth=0.)
    # The palm sheet needs smaller edges than the coarse heel,
    # especially on the long central section of the thumb arc.
    def inside(v):
        a,b,c=v.co
        return a<-.56 and -9.88<c<-1.19 and abs(b)<4.06
    fine=[e for e in bm.edges if all(inside(v) for v in e.verts)]
    bmesh.ops.subdivide_edges(bm,edges=fine,cuts=1,use_grid_fill=True,smooth=0.)
    if not all(e.is_manifold for e in bm.edges):
        raise ValueError("Cracked knuckle")
    bm.to_mesh(mesh)
    bm.free()
    mesh.update()
    return mesh

def relax_cage(mesh):
    # Refinement creates planar subfaces. Remove sharp changes in slope
    # at the old edges, normal to the unmarked cage only. The anchors,
    # anatomy and fine skin displacement are all evaluated afterwards.
    count = len(mesh.vertices)
    edges = np.empty((len(mesh.edges),2),dtype=np.int32)
    mesh.edges.foreach_get("vertices",edges.ravel())
    a,b=edges.T
    degree=np.bincount(edges.ravel(),minlength=count)
    raw=coords(mesh,"co").astype(float)
    weight=ramp(-raw[:,2],.53,2.1)*ramp(-raw[:,2],10.82,8.14)
    axis=coords(mesh,"normal").astype(float)
    for _ in range(5):
        gap=raw[b]-raw[a]
        projected=np.bincount(a,np.sum(gap*axis[a],axis=1),minlength=count)
        projected-=np.bincount(b,np.sum(gap*axis[b],axis=1),minlength=count)
        raw+=axis*(weight*.61*np.clip(projected/degree,-.012,.012))[:,None]
    mesh.vertices.foreach_set("co",raw.astype(np.float32).ravel())
    mesh.update()


def pack_normal(vec):
    q=vec/np.maximum(np.abs(vec).sum(axis=1)[:,None],1.e-12)
    xy=q[:,:2]
    mirror=(1.-abs(xy[:,::-1]))*np.where(xy<0.,-1.,1.)
    xy=np.where((q[:,2]<0.)[:,None],mirror,xy)
    val=np.floor((.5+.5*xy)*2047.+.5)
    return val[:,0]+2048.*val[:,1]

def loaded_normal(mesh,p,normal,delta):
    # The exported axial morph is also stored as a Blender shape key.
    # Normals include one ring of influence outside a moving vertex.
    target=p+normal*delta[:,None]
    loaded=mesh.copy()
    loaded.vertices.foreach_set("co",target.astype(np.float32).ravel())
    loaded.update()
    alt=coords(loaded,'normal')
    bpy.data.meshes.remove(loaded)
    if np.min(np.linalg.norm(alt,axis=1))<.87:
        raise ValueError("Fold rolled over")
    return target,alt

def base_mesh():
    # The input is closed across the forearm. Cut the entire old cap
    # away before turning the dermis back around the exposed carpus.
    obj=mesh_object('Palmar cage',cage['vertices'],cage['faces'])
    b=bmesh.new()
    b.from_mesh(obj.data)
    bmesh.ops.bisect_plane(b,geom=list(b.verts)+list(b.edges)+list(b.faces),
                         plane_co=(0,0,.42),plane_no=(0,0,1),clear_outer=True,dist=.00001)
    bmesh.ops.remove_doubles(b,verts=list(b.verts),dist=.005)
    section = b.verts.layers.float.new(SECTION)
    for v in b.verts:
        v[section] = -1.
    edge=[e for e in b.edges if e.is_boundary]
    ring=[edge[0].verts[0]]
    for _ in range(len(edge)-1):
        ring.append(next(e.other_vert(ring[-1]) for e in ring[-1].link_edges if e.is_boundary and e.other_vert(ring[-1]) not in ring))
    assert len(ring)>=14
    for v in ring:
        v[section] = 0.
        a=math.atan2(v.co.y,v.co.x-.55)
        v.co.z=.42+.38*cos(3*a-.4)+.21*sin(5*a)+.2*cos(2*a+.9)
    outer=ring
    # Keep the original support at the hand. Add radial resolution only
    # on the turning edge and inner bed. Never bridge a second cap.
    turns = [(.985,.25), (.921,.34), (.866,.17), (.824,-.27), (.790,-.48)]
    turns += [(radius, -.51-.22*(1.-radius)) for radius in np.linspace(.747,.048,16)]
    for row,(scale,depth) in enumerate(turns, 1):
        new=[]
        for v in ring:
            x,y,z=v.co
            q = b.verts.new((.55+(x-.55)*scale,y*scale,z*scale+depth))
            q[section] = float(row)
            new.append(q)
        for k in range(len(new)):
            b.faces.new((outer[k-1],outer[k],new[k],new[k-1]))
        outer=new
    b.faces.new(outer)
    bmesh.ops.recalc_face_normals(b,faces=list(b.faces))
    if any(not e.is_manifold for e in b.edges):
        raise RuntimeError("unsealed cuff")
    b.to_mesh(obj.data)
    b.free()
    sub=obj.modifiers.new("Dermal continuity", "SUBSURF")
    sub.levels=sub.render_levels=3
    sub.subdivision_type="CATMULL_CLARK"
    deps=bpy.context.evaluated_depsgraph_get()
    mesh=bpy.data.meshes.new_from_object(obj.evaluated_get(deps),depsgraph=deps)
    bpy.data.objects.remove(obj,do_unlink=True)
    return mesh

def scar(curve,width,where):
    d=curve/width
    return where*(.61*np.exp(-d*d*.35)-1.09*np.exp(-d*d*2.1))

def sculpt(raw,normal,n,rays):
    a,b,c=raw.T
    z=-c
    pos=position(raw,n)
    w,d,idx=bind(pos,rays)
    tone=np.zeros_like(z)
    offset=np.zeros_like(z)
    blush=np.zeros_like(z)
    dry=np.zeros_like(z)
    ink=np.zeros_like(z)
    back=ramp(normal[:,0],-.05,.80)
    palm=ramp(-normal[:,0],.02,.87)
    pad, flush, callus, banks, region = orra_palmar.sculpt(raw,normal,n)
    offset+=pad
    blush+=flush
    tone+=.081*callus
    dry+=.82*callus
    # Sparse dorsal extensor relief, anchored in the heel and knuckles.
    for i,finger in enumerate(LANDMARKS):
        if i==4: continue
        _,y0,z0=finger[0]
        track=y0*(.18+.82*ramp(z,-1.,10.))+(.28-i*.1)*np.sin(z*.71+n)
        trunk=bell(b,track,.24+.085*bell(z,1.,2.))*ramp(z,-1.,2.)*ramp(z,11.,9.3)*back
        offset+=.73*trunk
        tone+=.12*trunk
        centre=bell(b,y0,.79)*bell(z,-z0,.82)*back
        offset+=(1.23 if (i+n)%3 else 1.63)*centre
        blush+=.52*centre
    # Independent long and short vessels branch around the knuckle pads.
    for k,(base,drift,width,lo,hi) in enumerate([(-1.74,.34,.13,1.,8.42),(-1.03,.68,.118,6.0,10.76),(2.3,-.39,.16,.23,8.5),(1.73,-.12,.095,3.61,9.52)]):
        b0=base+drift*z*.36+.23*np.sin(z*1.79+.66*k+n*1.98)+.4*np.cos(z*1.1+.23*k)
        v=bell(b,b0,width)*ramp(z,lo-.3,lo+.4)*ramp(z,hi+.4,hi-.43)*back
        offset+=.62*v
        ink+=.49*v
    # A repaired tear crosses one heel. The opposing hand carries a
    # single dark stain on the thumb where the two palms cannot meet.
    split=(z-3.94+.32*b+.24*np.sin(b*1.97)-.06*np.sin(8*b))
    scarred=bell(b,-.66,2.48)*back*(1.-n)
    offset+=1.45*scar(split,.25,scarred)
    tone-=scarred*bell(split,0,.156)*.30
    blush+=scarred*bell(split,.07,.51)*.52
    for k in range(5):
        t=-2.09+k*.74+.102*math.sin(2.61*k)
        stitch=bell(b,t+.14*split,.141)*bell(split,.05,.72)*scarred
        offset-=.52*stitch
        tone-=.24*stitch
    ink+=.72*n*bell(b,7.46+.12*np.sin(6*z),1.12)*bell(z,9.5,1.42)
    # Two constrained material faces at each joint. The neutral mesh
    # carries a relaxed dorsal surface. The second state is the same
    # vertices under extension on the back and compression on the pad.
    material = crease_sheet(n)
    delta = np.zeros_like(offset)
    attach = np.full(len(offset),-1,dtype=int)
    wound = np.zeros_like(offset)
    strongest = np.zeros_like(offset)
    for i,ray in enumerate(LANDMARKS):
        digit=idx==i
        distal=unit(ray[3]-ray[2])
        for j in range(3):
            axis=unit(ray[j+1]-ray[max(0,j-1)])
            side=unit(np.cross(axis,np.array([1.,.63 if i==4 else 0.,0.])))
            u=np.sum((raw-ray[j])*axis,axis=1)
            v=np.sum((raw-ray[j])*side,axis=1)
            length = (1.155 if j==0 else (1.02 if j==1 else .76))*(.89 if i==3 else 1.)
            width = (.985 if j==0 else .854 if j==1 else .74)*(1.22 if i==4 else 1.)
            x=u/length; y=v/width
            # At a basal joint blend the pad relief across the same
            # web as the bone transform. Switching by nearest finger
            # alone leaves a tiny terraced seam below the ring finger.
            support=1.-ramp(abs(d-i),.02,.98) if j==0 and i<4 else digit
            close = (support>0) & (abs(x)<1.54) & (abs(y)<1.34)
            # Both sides of the knuckle have firm attachment points
            # in different positions. The pads gather slightly distal.
            fold=sample_sheet(material[i,j,0],x[close],y[close])
            # On the straight fingers the basal digital fold lies distal
            # to the head of the metacarpal. There is no hinge band
            # across the thumb muscle where its CMC reaches the wrist.
            t = (.75,.083,.047)[j] if i<4 else (.13,.23,.19)[j]
            skin=sample_sheet(material[i,j,1],(x[close]-t)*1.22,y[close])
            if i==4 and j==0:
                skin *= 0.
            elif not j:
                skin *= ramp(x[close],1.48,1.17)
            coeff=1.09 if j else 1.158
            relaxed=fold*back[close]*coeff
            drawn=skin*palm[close]
            # Bony lands on either side of the central trough, broken
            # creases at the edge. cm radii on the giant before staging.
            lacuna=(.81+.19*np.sin(2.36*i+1.79*j+.8*n))
            knuckle=bell(x[close],.02,.812)*bell(y[close],0,.93)
            pinch=bell(abs(y[close]),.677,.179)*bell(x[close],.033,.48)
            ridge=bell(y[close],.0,.212)*bell(x[close],-.209,1.29)
            bck=back[close]; front=palm[close]
            if j==0:
                # The neighbouring rays share a web. End all independent
                # pad displacement before their nearest-ray switch.
                blend=ramp(abs(y[close]),.96,.46)
                front=front*blend
                drawn*=blend
                if i==4:
                    knuckle*=.32
            damp = ramp(abs(x[close]),1.54,1.21)*ramp(abs(y[close]),1.34,.99)
            if j==0:
                damp*=ramp(abs(y[close]),1.06,.75)*support[close]
            knuckle*=damp
            pinch*=damp
            ridge*=damp
            relaxed*=damp
            drawn*=damp
            offset[close]+=(1.54*bck+.49*front)*knuckle+.782*pinch*bck
            offset[close]+=lacuna*ridge*.57*bck
            offset[close]+=9.72*relaxed+3.64*drawn
            wmove=6.43*drawn-8.04*relaxed+knuckle*.63*bck-.22*pinch*bck
            # The leading finger's torn dorsal hood separates under
            # tension. The two ragged lips expose the central slip.
            if n==1 and i==0 and j==1:
                across=y[close]+.233-.163*x[close]+.078*np.sin(5.87*x[close])+.026*np.sin(18.6*x[close])
                field=np.hypot(x[close]*.968,across*1.72)
                edge=.826+.062*np.sin(17.67*y[close]+4.77*x[close])
                pocket=(1.-ramp(field,edge-.213,edge))*bck
                lip=bell(field,edge,.116)*bck
                wound[close]=pocket
                offset[close]+=1.17*lip-pocket*(4.36+1.22*x[close])
                wmove+=.852*lip-.77*pocket
                blush[close]+=lip*.975
                dry[close]-=lip*.76
            idx0=np.flatnonzero(close)
            take=abs(wmove)>strongest[idx0]
            assign=idx0[take]
            delta[assign]=wmove[take]
            strongest[assign]=abs(wmove[take])
            attach[assign]=15*n+3*i+j
            blush[close]+=knuckle*(.46+.36*bck)+.124*pinch
            tone[close]+=1.914*relaxed+1.78*drawn+pinch*.098
        pad=bell(np.sum((raw-ray[3])*distal,axis=1),-.27,.93)*digit*palm
        tone+=.13*pad
        blush+=.79*pad
        offset+=.60*pad
    unassigned=(abs(banks)>strongest)&(abs(banks)>.002)&(region>=0)
    delta[unassigned]=banks[unassigned]
    attach[unassigned]=region[unassigned].astype(int)
    # Unloaded intermetacarpal planes lack a repeating parallel skin fold.
    offset+=.156*back*orra_wrist.field(1.37*b,.65*z,861+n)*bell(z,6.4,3.55)
    # The outer heel retains the original coarse displacement up to the
    # change of section. The turned skin and inner bed are fitted below.
    tear=orra_wrist.field(a*1.37,b*1.13,599+n)+.26*orra_wrist.field(b*2.85,a*2.23,734+n)
    slip=orra_wrist.field(a*.91+.35*z,b*1.64-.11*z,21+n)
    wrist=ramp(z,3.32,-.58)
    pos[:,2]+=wrist*((2.1+1.5*n)*tear + 1.46*n*slip)
    offset+=wrist*(.71*tear+.88*slip)
    # The cuff is open. Keep local tear relief at its rim and let the
    # taut flexor compartment broaden under intact skin above the rim.
    cover=palm*ramp(z,-.23,.41)*ramp(z,2.85,.62)
    offset-=cover*(.29*tear+.65*slip)
    offset+=cover*(.91*bell(b,.49-.28*z,.99)-.41*bell(b,-1.74,.61))
    # Opaque skin spans quiet areas. Bruising is placed under surfaces
    # that carry load. Fine pores and follicles come from the Metal map.
    lesion=bell(z,5.6,1.83)*bell(b,-2.61,.93)*(.64+.24*np.sin(5*a+2*b)*np.cos(2.4*z-1.1*b))
    ink+=lesion*(.48+.22*n)
    flush=.87*ramp(blush,0,1)
    base=np.full((len(pos),3),[.394,.364,.383])
    base+=np.outer(palm,[.039,.079,.102])
    base+=np.outer(back,[-.048,-.031,-.007])
    base+=np.outer(flush,[.036,-.062,-.045])
    base+=np.outer(dry,[.084,.067,.025])
    base*=1.+tone[:,None]
    base*=1.-np.outer(ink,[.44,.48,.13])
    edge=ramp(z,3.2,.5)*(.54+.12*tear)
    base*=1.-np.outer(edge,[.31,.58,.39])
    base=base*(1.-wound[:,None])+np.outer(wound,[.144,.014,.018])
    flush+=.73*wound
    base=np.clip(base,.006,.76)
    rough=.52-.108*flush+.089*dry
    orra_palmar.weather(raw,normal,n,base,rough,offset,delta,attach)
    # Position() reverses wound, dorsal and lateral directions.
    pos-=normal*offset[:,None]
    return pos,base,rough,delta,attach,wound
def colours(o,rgb):
    c=o.data.color_attributes.new(name="Skin",type='FLOAT_COLOR',domain='POINT')
    cc=np.c_[rgb,np.ones(len(rgb))].astype(np.float32)
    c.data.foreach_set("color",cc.ravel())
    o.data.color_attributes.active_color=c
    mat=bpy.data.materials.get('Workshop tissue')
    if mat is None:
        mat=bpy.data.materials.new("Workshop tissue")
        mat.use_nodes=True
        tree=mat.node_tree
        color=tree.nodes.new("ShaderNodeVertexColor")
        color.layer_name="Skin"
        color.location=(-355,99)
        surf=tree.nodes.get("Principled BSDF")
        tree.links.new(color.outputs['Color'],surf.inputs["Base Color"])
        surf.inputs['Roughness'].default_value=.52
    o.data.materials.append(mat)
def write_part(mesh,n,rays,colors,rough,mat,override=None,cloth=None,channel=None,cuticle=0,spongiosa=None,layer=None):
    global cursor
    mesh["Applause hand"] = n
    mesh.update()
    mesh.calc_loop_triangles()
    p=coords(mesh,"co")
    normals=coords(mesh,"normal")
    w,d,index=bind(p,rays)
    tags=200+5*n+d
    if override is not None:
        digit=override
        if digit>=0:
            w[:]=3.
            tags[:]=200+5*n+digit
        elif digit==-1:
            w[:]=0.
            tags[:]=200+5*n
    count=len(p)
    fix=np.empty((count,16),dtype='<f4')
    fix[:,:3]=p
    fix[:,3]=mat
    fix[:,4:7]=normals
    fix[:,7]=np.clip(rough,.15,.82)
    fix[:,8:11]=colors
    fix[:,11]=0.
    fix[:,12]=w
    fix[:,13]=tags
    fix[:,14]=0.
    fix[:,15]=n+1
    if channel is not None:
        if mat != 39 or np.any((channel != 0.) & (w != 0.)):
            raise RuntimeError("Wrist material on a driven digit")
        fix[:,11] = channel
        attr = mesh.attributes.new(name="Wrist material", type="FLOAT", domain="POINT")
        attr.data.foreach_set("value", channel.astype(np.float32))
        if spongiosa is None or np.any((spongiosa>0.) & (w!=0.)):
            raise RuntimeError("Missing or displaced trabecular field")
        attr = mesh.attributes.new(name="Open marrow spaces", type="FLOAT", domain="POINT")
        attr.data.foreach_set("value", spongiosa.astype(np.float32))
        # Negative Z is reserved for mineral cross sections. This keeps
        # cortex, exposed marrow and the wet muscle field independent.
        fix[:,14] = -spongiosa
    if cuticle:
        if mat!=39 or np.min(w)<1.0 or np.ptp(index):
            raise RuntimeError("A cuticle crossed a finger")
        fix[:,14]=cuticle
    if override==-2: fix[:,14]=336.
    if layer is not None:
        tag, free, motor = layer
        if mat != 40 or override != -1 or np.min(free) < 0 or np.max(free) > 1 or np.ptp(free) < .01 or not 0 <= motor <= 4:
            raise RuntimeError("Unbound carpal tissue")
        mesh["Exposed tissue"] = tag
        mesh["Tendon ray"] = motor
        travel = mesh.attributes.new(name="Free span", type="FLOAT", domain="POINT")
        travel.data.foreach_set('value',free.astype(np.float32))
        fix[:,11] = free
        fix[:,13] = 200+5*n+motor
        fix[:,14] = tag
    if override is not None and override <= -4:
        if n != 0 or mat != 38 or count != 17*9:
            raise RuntimeError("Invalid dorsal repair")
        # First and last two rings are buried. Keep their exact seat
        # while the free span lifts and bows under its own tension.
        t = (np.arange(count)//9 - 8.)/7.
        fix[:,12] = 0.
        fix[:,13] = 200 + (-4-override)
        fix[:,14] = 344. + np.square(np.maximum(0., 1.-t*t))
    if cloth is not None:
        delta,attach,owner=cloth
        if np.max(abs(delta))>=3.9:
            raise ValueError("Out-of-range skin motion")
        moving=attach>=0
        target,alt=loaded_normal(mesh,p,normals,delta)
        fix[moving,11]=pack_normal(alt[moving])
        fix[moving,14]=8.*(attach[moving]+1)+delta[moving]
        owner.shape_key_add(name="Basis")
        key=owner.shape_key_add(name="Compressed material")
        key.data.foreach_set("co",target.astype(np.float32).ravel())
        key.value=0.
        counts=np.bincount(attach[moving],minlength=40)
        print("Folded vertices",n,counts.tolist(),"travel",round(float(abs(delta).max()),3))
        if min(counts[n*15:n*15+15])<18 or min(counts[30+n::2])<100:
            raise ValueError("Missing joint or palmar fold")
    inds=np.empty((len(mesh.loop_triangles),3),dtype='<i4')
    mesh.loop_triangles.foreach_get('vertices',inds.ravel())
    if not np.all(np.isfinite(fix)) or np.any(np.linalg.norm(normals,axis=1)<.95):
        raise RuntimeError(f"Invalid hand normal {mesh.name}")
    vertices.append(fix)
    triangles.append(inds+cursor)
    cursor+=count

def solid(name,points,faces,n,rays,color,mat,rough,digit=-1,cuticle=0,layer=None):
    o=mesh_object(name,points,faces)
    b=bmesh.new()
    b.from_mesh(o.data)
    bmesh.ops.recalc_face_normals(b,faces=list(b.faces))
    b.to_mesh(o.data)
    b.free()
    colour=np.broadcast_to(np.asarray(color),(len(points),3)).copy()
    colours(o,colour)
    write_part(o.data,n,rays,colour,rough,mat,digit,cuticle=cuticle,layer=layer)
def nail(shell,n,i,rays):
    # Fit the entire bed with rays on the evaluated pads. The root and
    # walls sink into the cuticle. Only the broken free edge overhangs.
    axis=unit(rays[i,3]-rays[i,2])
    outer=unit(np.array([-.54,-.72,.0]) if i==4 else np.array([-1.,.082*i-.12,0.]))
    across=unit(np.cross(axis,outer))
    out=unit(np.cross(across,axis))
    length=[10.7,12.63,10.29,8.92,11.26][i]
    width=[5.37,5.29,4.97,4.18,6.07][i]
    bed=NailBed(shell,rays[i],axis,across,out,length,width)
    br=(n==0 and i==1) or (n==1 and i==4)
    pts=[]; colors=[]; faces=[]
    U,V=32,26
    for y in range(V+1):
        t=y/V
        for x in range(U+1):
            u=x/U*2-1
            loss=3.51*math.exp(-((u-.216)/.237)**2)*t**3 if br else 0
            ripple=sin(34*u+1.33*i)+.31*sin(23*u-3*i)
            # The free edge breaks locally. Preserve stretches of smooth
            # keratin between isolated missing flakes.
            seed=i*1.51+n*5.42
            notch=math.exp(-((u-.586*sin(seed+.7))/.135)**2)*(.27+.61*abs(cos(seed)))
            chip=math.exp(-((u+.727*cos(seed))/.067)**2)*(.85 if br else .361)
            margin=.201*sin(4.93*u+.81*seed)+.052*ripple+.08*sin(17*u+seed)
            margin-=notch+chip
            surface=bed.skin(u,t,margin*t**6-loss)
            root=math.exp(-t*16.)+.83*abs(u)**9
            height=.518+(.012*math.cos(15*u+i+t)+.009*ripple)*(.39+t)-.914*root
            height+=.218*(1.-u*u)*math.sin(t*math.pi)+.213*(.63+notch)*t**6
            p=surface+out*height
            pts.append(tuple(p))
            c=plate_color(n,i,u,t)
            seam=abs(u-.231+.17*(1.-t)+.021*sin(29.*t))
            if br and seam<.093 and t>.41:
                c*=.34+.48*seam/.093
                pts[-1]=tuple(np.array(pts[-1])-out*(.477*(1.-seam/.093)))
            if n and i==0:
                root=math.exp(-((t-.23)/.16)**2-((u+.17)/.76)**2)
                c*=1.-np.array([.53,.74,.81])*root
            colors.append(c)
    side=(U+1)*(V+1)
    pts+=list(np.asarray(pts)-out*1.626)
    colors+=list(np.asarray(colors)*.543)
    for j in range(V):
        for k in range(U):
            a=j*(U+1)+k
            ids=[a,a+1,a+U+2,a+U+1]
            faces.extend((ids,[v+side for v in ids[::-1]]))
    border=list(range(U))+[j*(U+1)+U for j in range(V)]+list(range(side-1,side-1-U,-1))+[j*(U+1) for j in range(V,0,-1)]
    for j,a in enumerate(border):
        b=border[j-1]
        faces.append([a,b,b+side,a+side])
    solid("Horn | "+NAMES[i],pts,faces,n,rays,colors,35,.315,i)
    seed=i*4.157+3.634*n
    def skin(name,grid,tag):
        vertices,indices,tint=grid
        solid(f"{name} | {NAMES[i]}",vertices,indices,n,rays,tint,39,.69,None,tag)
    skin("Recessed nail fold",bed.fold(seed),352.)
    states={(0,0):(-1,.41,.247),(0,3):(1,.31,.265),(1,2):(1,.53,.322),
            (1,4):(-1,.34,.218),(1,0):(1,.30,.183)}
    if (n,i) in states:
        skin("Lifted cuticle",bed.peel(*states[n,i],seed),353.)
# R7. The break is one piece of skin. Carry a coordinate across the cut
# through subdivision so the folded lip, deep return and floor share edges.
# x is palmar, y increases from the thumb to the little finger, and lower
# z points out of the opening. The two palms have different torn quadrants.
SECTION = "Wrist section"


def lobe(a, centre, width):
    return np.exp(-np.square(2. * np.sin((a - centre) * .5) / width))


def tint(rgb, colour, weight):
    return rgb + np.clip(weight, 0., 1.)[:, None] * (np.asarray(colour) - rgb)


def turn_wrist(section, raw, pos, rgb, rough, delta, attach, n):
    # Keep the original hand above the cut. Near the turn the terminal
    # section changes from intact epidermis through a bruised edge,
    # a strip of pale dermis and a ragged inside wall to the deeper bed.
    channel = np.zeros(len(pos))
    selected = np.flatnonzero(section > -.85)
    s = section[selected]
    initial = pos[selected].copy()
    p = position(raw[selected], n)
    ang = np.arctan2((p[:,1]-60.)/23., (p[:,0]-1.6275)/16.4)
    if n:
        peel = lobe(ang, -1.39, .65)
        apron = lobe(ang, -.3, .61)
        notch = lobe(ang, -1.86, .173) + .43*lobe(ang, .54, .21)
        friable = lobe(ang, -1.24, 1.08)
        hinge = lobe(ang, 2.68, .87)
        level = 10.4 - 1.7*np.sin(ang-.7) - 4.25*apron
        collapse = -4.25*lobe(ang,-.62,.66) - 1.72*lobe(ang,2.93,.49) + 1.36*lobe(ang,1.73,.63)
    else:
        peel = lobe(ang, 3.04, .87)
        apron = lobe(ang, 1.88, .36)
        notch = lobe(ang, 2.57, .204) + .43*lobe(ang, -2.78, .125)
        friable = lobe(ang, -2.96, .93)
        hinge = lobe(ang, -.31, .88)
        level = 9.21 + 2.48*np.cos(ang+.97) - 4.82*apron
        collapse = -3.86*lobe(ang,1.08,.71) + 1.44*lobe(ang,-.21,.56) - 1.58*lobe(ang,-1.68,.53)
    torn = (.54*lobe(ang,2.65-n,.153) - .36*lobe(ang,-1.44+n,.259)
            + .18*np.sin(16.*ang+.76*np.cos(4.*ang)+n)+.092*np.cos(29.*ang-1.22*n))
    edge_z = level + 4.82*peel + 3.55*notch + (.34+1.23*friable)*torn
    turn = ramp(s, -.25, 1.13)
    end = ramp(s, -.19, 2.41)
    into = ramp(s, 1.83, 5.12)
    pressure = bell(s, 2.13, 1.47)
    # Bulge the remaining puffed skin around the missing quadrant and
    # roll the curling flap toward the opening. No hard cap is added.
    sidewall = ramp(s, -.54, 1.33)*(1.-ramp(s, 2.54, 6.92))
    ridge = (1.1*hinge + .97*apron - 1.34*notch + .27*torn) * sidewall
    ridge += collapse*ramp(s,-.36,2.5)*ramp(s,17.9,2.67)
    bend = (.74*apron + .24*torn + .38*notch)*bell(s, 3.77, 1.11)
    radial = np.stack((np.cos(ang), np.sin(ang)), axis=1)
    tangential = np.stack((-np.sin(ang), np.cos(ang)), axis=1)
    xy = initial[:,:2] + turn[:,None]*(p[:,:2]-initial[:,:2])
    xy += radial*(ridge - bend)[:,None]
    xy += tangential*(.81*sidewall*(apron - peel + .41*torn))[:,None]
    x, y = xy.T
    bed, tissue, perspiration, bone, spaces = orra_wrist.cross_section(n, x, y)
    # Width of the return changes around the circumference. Its outer
    # silhouette ends on a round, gravity-biased lip with a scalloped tear.
    edge_z += .74*orra_wrist.field(.76*s+1.12*np.sin(ang),.36*x+.31*y,903+n)*pressure*friable
    lip = initial[:,2] + end*(edge_z-initial[:,2])
    z = lip + into*(bed-lip)
    absorb = ramp(s, 2.83, 4.81)
    vein = orra_wrist.field(.34*x+.23*s,.27*y-.17*s,874+n)
    shell = np.stack((x, y, z), axis=1)
    pos[selected] = shell
    old = rgb[selected]
    skin = tint(old, (.27, .136, .108), ramp(s,-.78,1.73)*(.56+.15*torn))
    bruise = bell(s, .36, 1.12)*(.58*hinge+.34*apron+.13*peel)
    skin = tint(skin, (.089, .047, .063), bruise*(1.+.23*torn+.17*vein))
    peeled = 2.49 + .42*torn - .36*friable + .15*vein
    dry = bell(s, peeled, .47+.33*hinge)
    muscle = np.outer(.91+.14*vein+.157*torn, [.187, .033, .027])
    skin = tint(skin, muscle, ramp(s, peeled-.37, peeled+.57))
    skin = tint(skin, (.477, .26, .157), dry*(.57+.25*hinge+.12*torn))
    skin = tint(skin, (.063, .009, .016), bell(s, peeled+.8, .39)*(.46+.22*vein))
    rgb[selected] = np.clip(tint(skin, tissue, absorb), .004, .76)
    film = ramp(s, peeled+.01, peeled+.69)*(.58+.36*friable+.074*vein)
    liquid = film*(1.-absorb) + absorb*perspiration
    cortex = bone*absorb
    # The sign denotes a tissue class at the vertex. Preserve mineral
    # coverage on the edge instead of cancelling it with trapped fluid.
    channel[selected] = np.where(cortex>.074,cortex,-liquid)
    gloss = np.clip(.53+.066*dry-.326*liquid+.161*cortex, .171, .641)
    rough[selected] += turn*(gloss-rough[selected])
    # Palmar furrow tails previously extrapolated through the sealed cap.
    # End them at the turn. Keep every PIP and working pad unchanged.
    delta[selected] *= 1.-turn
    attach[selected[turn == 1.]] = -1
    # Folded sites and the static wrist material are mutually exclusive.
    if np.any((attach >= 0) & (channel != 0.)):
        raise RuntimeError("Wrist material reached a joint fold")
    if np.min(channel) > -.8 or np.max(channel) < .8:
        raise RuntimeError("Missing wet or mineral layer in wrist")
    marrow = np.zeros(len(pos))
    marrow[selected] = np.clip(spaces*absorb,0.,1.)
    if np.any((marrow>0.) & (attach>=0)) or np.count_nonzero(marrow>.32)<40:
        raise RuntimeError("Insufficient exposed cancellous bone")
    print("Wrist marrow", n, np.count_nonzero(marrow>.32), np.max(marrow))
    return channel,marrow


def wrist(shell, n, rays):
    from mathutils import Vector

    def height(x,y):
        hit = shell.ray_cast(Vector((float(x), float(y), -50.)), Vector((0., 0., 1.)), 93.)
        if hit[0] is None:
            raise RuntimeError("Unseated carpal root")
        return float(hit[0].z)

    def emit(name,verts,faces,colour,tag,free,motor):
        roughness = {348:.29,356:.26,357:.21,358:.36,359:.31}
        solid(name, verts, faces, n, rays, colour, 40, roughness[tag], layer=(tag,free,motor))

    orra_wrist.bundles(n,height,emit)


def fascicle(name, knots, rx, ry, axis, n, rays, pigment, mat, rough, digit=-1, sides=12):
    # Swept closed cross section. Use parallel transport so the narrow
    # edges of a flattened bundle don't switch places at an inflection.
    prev_frame=np.array(axis,float)
    p=[]; f=[]; dye=[]
    for j,pt in enumerate(knots):
        tangent=unit(knots[min(len(knots)-1,j+1)]-knots[max(0,j-1)])
        across=unit(np.cross(tangent,prev_frame))
        front=unit(np.cross(across,tangent))
        prev_frame=front
        a=j/(len(knots)-1)
        for k in range(sides):
            t=tau*k/sides
            striae=.8+.137*sin(5*t+.4*a)+.066*sin(11*t+a)
            width=.986+.086*sin(3*t+1.1*a)+.052*sin(14*a)+.032*sin(6*t-a)
            point=pt+width*(rx[j]*cos(t)*front+ry[j]*sin(t)*across)
            p.append(point.tolist())
            dye.append(np.array(pigment)*striae*(.815+.29*math.sin(math.pi*a)))
            if j:
                u=(j-1)*sides+k;v=(j-1)*sides+(k+1)%sides
                f.append((u,v,v+sides,u+sides))
    f.extend((list(range(sides)),list(range(len(p)-sides,len(p)))))
    solid(name,p,f,n,rays,dye,mat,rough,digit)

def expose(shell,n,rays):
    from mathutils import Vector
    # In the torn dorsal pocket the cut descends below the sealed return.
    # The three thin slips cross the floor between the two raised lips.
    # Attach at either end by casting into the actual displaced surface.
    if n:
        axis=unit(rays[0,2]-rays[0,0])
        across=unit(np.cross(axis,np.array([1.,0.,0.])))
        outward=unit(np.cross(axis,across))
        for j,(v,width,height,tone) in enumerate([
            (-.2,1.043,.444,[.642,.482,.279]),
            (-1.666,.507,.312,[.482,.281,.177]),
            (1.296,.401,.233,[.399,.243,.15])]):
            knots=[];rx=[];ry=[]
            for k in range(33):
                t=k/32.
                q=2.*t-1.
                x=1.001*q
                y=-.233+.149*x-.044*math.sin(5.87*x)
                lateral=7.79*.854*y+v*(.71+.5*t)
                site=rays[0,1]+axis*(q*8.86)+across*lateral
                hit=shell.ray_cast(Vector(site+24.*outward),-Vector(outward),36.)
                if hit[0] is None:raise ValueError("Detached extensor hood")
                # Ends pass through the soft tissue before turning.
                knots.append(np.asarray(hit[0])+outward*(.74+.46*(1-q*q)-2.18*abs(q)**2.27))
                rx.append(height*(.82+.32*q*q))
                ry.append(width*(.96+.14*q))
            # Preserve attachment but bridge very small subdermal pits.
            for _ in range(4):
                knots[1:-1]=[(x+2.*y+z)*.25 for x,y,z in zip(knots,knots[1:],knots[2:])]
            fascicle(("Central slip","Radial slip","Ulnar slip")[j],knots,rx,ry,outward,n,rays,tone,40,.246,-2,16)
    else:
        # An older repair at the heel. Each residual loop emerges through
        # its own pit and turns back into the scar on the other bank.
        for k in range(5):
            t=-2.09+k*.74+.102*sin(2.61*k)
            knots=[];rx=[];ry=[]
            for h in range(17):
                e=h/8.-1.
                z=3.94-.32*t-.24*sin(t*1.97)+.06*sin(t*8)+.54*e
                point=position(np.array([[0.,t-.079*e,-z]]),n)[0]
                point[0]=-36.
                hit=shell.ray_cast(Vector(point),Vector((1.,0.,0.)),59.)
                if hit[0] is None:raise ValueError("Lost suture anchor")
                lift=.66+(.3+.4*cos(k))*(1-e*e)-2.12*e**6
                knots.append(np.array(hit[0])-np.array([lift,.15*e,.11*e]))
                rx.append(.241+.046*sin(e*7+k))
                ry.append(.266-.039*sin(e*3-k))
            fascicle("Linen bridge",knots,rx,ry,(-1.,0.,0.),n,rays,(.091,.051,.022),38,.71,-4-k,9)


from mathutils.bvhtree import BVHTree
mesh=refine_pads(base_mesh())
relax_cage(mesh)
raw=coords(mesh,"co")
normal=coords(mesh,"normal")
section = np.empty(len(raw), dtype=np.float32)
mesh.attributes[SECTION].data.foreach_get("value", section)
if not np.isfinite(section).all() or np.min(section) > -.99 or np.max(section) < 20.:
    raise RuntimeError("Lost wrist section across subdivision")
if np.linalg.norm(normal,axis=1).min()<.7:raise RuntimeError("cage normals")
basefaces=[list(reversed(f.vertices)) for f in mesh.polygons]
vertices=[]
triangles=[]
cursor=0
land=[]
for n in range(2):
    rays=position(LANDMARKS.reshape(-1,3),n).reshape(5,4,3)
    land.append(rays.tolist())
    p,clr,rough,delta,attach,wound=sculpt(raw,normal,n,rays)
    channel,spongiosa = turn_wrist(section, raw, p, clr, rough, delta, attach, n)
    o=mesh_object("Bass | sinistra" if n==0 else "Treble | dextera",p.tolist(),basefaces)
    colours(o,clr)
    write_part(o.data,n,rays,clr,rough,39,cloth=(delta,attach,o),channel=channel,spongiosa=spongiosa)
    shell=BVHTree.FromPolygons(p.tolist(),basefaces)
    for i in range(5):
        nail(shell,n,i,rays)
    wrist(shell,n,rays)
    expose(shell,n,rays)
bpy.data.meshes.remove(mesh)
# The five stitches and three exposed slips give unequal object counts.
# Keep the editable parts registered to the same hand as the indexed file.
for o in scene.objects:
    o.location.x = -55. if o.data["Applause hand"] == 0 else 55.
out=RIG/"Hands.orra"
tri=np.concatenate(triangles)
verts=np.concatenate(vertices)
with out.open("wb") as stream:
    stream.write(struct.pack("<4sII",b'OSS1',len(verts),tri.size))
    stream.write(verts.tobytes())
    stream.write(tri.tobytes())
(RIG/'Phalanges.json').write_text(json.dumps(land,indent=1)+'\n')
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(ART/"Orra-Applause-Hands.blend"),compress=True)
print("Hand surfaces",verts.shape,tri.shape,scene.render.engine,scene.cycles.device, "tags",np.unique(verts[verts[:,3]==35,13]))
