"""Lid sweeps and lash rotation for the live and Blender meshes."""
import numpy as np
from nell_tissue import ramp,g

def fibres(p,faces):
    """Rejoin shading splits for analysis only. Separate lashes from brows."""
    points,back=np.unique(p,axis=0,return_inverse=True)
    back=back.ravel()
    ids=back[faces.reshape(-1,3)]
    links={}
    for tri in ids[points[ids[:,0],2]>0]:
        for v in tri:links.setdefault(v,set()).update(tri)
    labels=np.zeros(len(points),dtype=int)
    groups=[]
    while links:
        active={next(iter(links))}
        part=set()
        while active:
            v=active.pop()
            if v in part:continue
            part.add(v)
            active.update(links.pop(v)-part)
        if len(part) in (246,20):
            indices=np.array(list(part))
            groups.append(points[indices])
            labels[indices]=len(groups)
    ids=labels[back]
    selected=np.flatnonzero(ids)
    order=selected[np.argsort(ids[selected])]
    yield from zip(np.split(order,np.flatnonzero(np.diff(ids[order]))+1),groups)

def ellipse(w,side):
    u=(w-30.)/13.65
    span=np.clip(1-u*u,0,1)**.79
    center=1579.73+.145*side+1.14*u
    return u,span,center-2.14*span

def fields(ob,rest,paint):
    x,y,z=rest.T
    w=np.abs(y)
    stream={n+s:np.zeros_like(rest) for s in ('.L','.R') for n in ('Upper','Lower','Arc','LashRoll')}
    for side,s in [(1,'.L'),(-1,'.R')]:
        if paint!=14:continue
        u,span,meet=ellipse(w,side)
        # Translate the rim and stretch the lid over the globe.
        top=1579.73+.145*side+1.14*u+(5.58+.07*side)*span
        bottom=1579.73+.145*side+1.14*u-4.64*span
        valid=ramp(48,66,x)*ramp(0,3,side*y)*ramp(0,.42,span)
        split=ramp(.29,.68,(z-bottom)/np.maximum(.05,top-bottom))
        for upper in (True,False):
            border=top if upper else bottom
            d=(z-border)*(1 if upper else -1)
            mask=valid*(split if upper else 1-split)
            mask*=1-ramp(0,14.7 if upper else 10.5,d)
            delta=stream[('Upper' if upper else 'Lower')+s]
            delta[:,2]=mask*(meet-border)
            delta[:,0]=mask*span*((1.28 if upper else 1.64)+.22*g(d/1.1)-.27*g((d-3.4)/1.4))
            if upper:stream['Arc'+s][:,0]=.88*mask*span
    if paint==16:
        indices=np.empty(len(ob.data.loops),dtype='i')
        ob.data.loops.foreach_get('vertex_index',indices)
        lashes=rims=0
        for selected,t in fibres(rest,indices):
            side=1 if t[0,1]>0 else -1
            s='.L' if side==1 else '.R'
            upper=t[:,2].mean()>1579.73+.145*side+1.14*(abs(t[:,1]).mean()-30)/13.65
            delta=stream[('Upper' if upper else 'Lower')+s]
            p=rest[selected]
            if len(t)==246:
                rims+=1
                u,span,meet=ellipse(abs(p[:,1]),side)
                ring=t[np.argsort(abs(t[:,1]))].reshape(41,6,3).mean(axis=1)
                from_z=np.interp(abs(p[:,1]),abs(ring[:,1]),ring[:,2])
                delta[selected,2]=(meet-from_z)*ramp(0,.4,span)
                delta[selected,0]=(1.35 if upper else 1.62)*span
                if upper:stream['Arc'+s][selected,0]=.88*span
            else:
                lashes+=1
                # Rotate each fibre around its own root. Correct the
                # chord at half travel to keep the tips sweeping an arc.
                root=t[np.argsort(t[:,0])[:4]].mean(axis=0)
                u,span,meet=ellipse(abs(root[1]),side)
                base=np.array([(1.35 if upper else 1.62)*span,0.,(meet-root[2])*ramp(0,.40,span)])
                q=p-root
                def turned(a):
                    c,b=np.cos(a),np.sin(a)
                    return np.stack((c*q[:,0]+b*q[:,2],q[:,1],c*q[:,2]-b*q[:,0]),axis=1)-q
                roll=(1.18 if upper else -.12)*(.38+.62*span)
                delta[selected]=base+turned(roll)
                if upper:
                    stream['Arc'+s][selected,0]=.88*span
                    stream['LashRoll'+s][selected]=turned(.5*roll)-.5*turned(roll)
        assert (lashes,rims)==(162,4),(lashes,rims)
        print('Independent lashes and wet rims',lashes,rims)
    for d in stream.values():d[abs(d)<.0015]=0
    return stream
