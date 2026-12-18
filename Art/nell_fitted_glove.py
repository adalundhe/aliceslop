"""Cut leather around the evaluated finger lofts in neutral bone space.

Run apply(scene) after installing nell_hand_pose. Original palm, gusset,
glove and pose remain editable. A mask hides only the old finger stubs.
"""
from pathlib import Path
import sys
import bpy
import numpy as np
sys.path.insert(0,str(Path(__file__).resolve().parent))
from nell_hand_pose import landmarks,weights,FINGERS,BODY,SPAN,STRIDE
from nell_hands import points,unit,gauss,ramp,ROWS,SIDES
from nell_spine import var
from nell_girdle import linear_map

TAU=2.*np.pi
LABEL='Finger cuff pressure'


class Leather:
    def __init__(self):
        self.verts=[]
        self.faces=[]
        self.uv=[]
        self.color=[]
        self.rows=[]
        self.reaction=[]
        self.ranges=[]

    def loft(self,p,at,rgb,delta,loop=False):
        # Ring and section directions close separately. The shell returns
        # around the cut edge to a lining just inside the compressed skin.
        n,m=p.shape[:2]
        start=len(self.verts)
        self.verts.extend(p.reshape(-1,3))
        self.color.extend(np.broadcast_to(rgb,p.shape).reshape(-1,3))
        self.rows.extend(np.broadcast_to(at,(n,m)).ravel())
        self.reaction.extend(np.broadcast_to(delta,p.shape).reshape(-1,3))
        idx=np.arange(start,len(self.verts)).reshape(n,m)
        if loop:idx=np.vstack((idx,idx[0]))
        idx=np.column_stack((idx,idx[:,0]))
        f=np.stack([idx[:-1,:-1],idx[:-1,1:],idx[1:,1:],idx[1:,:-1]],axis=-1)
        self.faces.extend(f.reshape(-1,4).tolist())
        # Develop the hide along its circumference and length, with
        # split UV seams and welded geometry.
        xyz=p[np.arange(len(idx))%n][:,np.arange(m+1)%m]
        u=np.cumsum(np.r_[0.,np.linalg.norm(np.diff(xyz,axis=1),axis=2).mean(0)])
        v=np.cumsum(np.r_[0.,np.linalg.norm(np.diff(xyz,axis=0),axis=2).mean(1)])
        uv=np.stack(np.meshgrid(u,v),axis=-1)/128.
        self.uv.extend(np.stack([uv[:-1,:-1],uv[:-1,1:],uv[1:,1:],uv[1:,:-1]],
                                axis=2).reshape(-1,2))

    def thread(self,p,normal,at,d,rad,rgb):
        y=unit(np.gradient(p,axis=0))
        across=unit(np.cross(y,normal))
        top=np.cross(across,y)
        ang=np.arange(7)*TAU/7
        ring=top[:,None]*np.cos(ang)[None,:,None]+across[:,None]*np.sin(ang)[None,:,None]
        self.loft(p[:,None]+ring*np.asarray(rad).reshape(-1,1,1),at[:,None],rgb,d[:,None])


def sleeve(out,spec,skinxyz,squeeze,snug=False):
    name,side,c,d,knots,names,_,skin,glove,ids,fit,i=spec
    start=len(out.verts)
    source=skinxyz[i*STRIDE:i*STRIDE+SPAN].reshape(ROWS,SIDES,3)
    # Distances along finger and around the welt in millimetres.
    step=np.linalg.norm(np.diff(c,axis=0),axis=1).mean()
    edge=(26.8,17.55,18.75,19.15,18.2)[i]
    if side=='R':edge=(26.2,18.8,19.8,19.8,18.8)[i]
    def cut(a):
        if snug:
            # Dress the back of the opening over the first swell. Keep
            # the palm edge short enough to flex into the inside crease.
            return step*(knots[1]-4.2)+1.7*np.cos(a)+.23*np.sin(2*a+i)+.18*np.sin(a+i)
        return edge+.78*np.cos(a)+.38*np.sin(2.*a+i)+.21*np.sin(3.*a+.43*i)
    col=np.arange(SIDES)*TAU/SIDES
    rows=np.arange(ROWS)[:,None]
    q=step*rows-cut(col)
    normal=unit(source-c[:,None])
    # The turned-under leather depresses the skin. Volume recovers with
    # a small mound just past the rim, strongest on the softer pad.
    pressure=-.30*gauss((q+.53)/.87)+.118*gauss((q-1.0)/1.18)
    if snug:pressure=-.157*gauss((q+.37)/1.36)+.027*gauss((q-1.3)/1.48)
    source+=normal*pressure[...,None]
    squeeze[i*STRIDE:i*STRIDE+SPAN]=(
        normal*(.09*gauss((q-1.35)/1.18)-.057*gauss(q/.65))[...,None]).reshape(-1,3)
    if snug:squeeze[i*STRIDE:i*STRIDE+SPAN]*=.37

    def sample(a,z):
        z,a=np.broadcast_arrays(z,a)
        row=z/step
        u=(a/TAU*SIDES)%SIDES
        j=np.clip(np.floor(row).astype(int),0,ROWS-2)
        k=np.floor(u).astype(int)%SIDES
        l=(k+1)%SIDES
        t=np.maximum(0.,row-j)[...,None]
        w=(u-np.floor(u))[...,None]
        def interp(v):
            low=(1.-w)*v[j,k]+w*v[j,l]
            high=(1.-w)*v[j+1,k]+w*v[j+1,l]
            return low*(1.-t)+high*t
        pos=interp(source)
        norm=unit(interp(normal))
        buried=np.minimum(z,0.)
        pos+=buried[...,None]*unit(c[2]-c[0])
        pos+=.16*buried[...,None]*norm
        return pos,norm,row

    def surface(a,z):
        pos,n,at=sample(a,z)
        # Side seam, small compression folds and an undercut before the roll.
        u=z-cut(a)
        phase=z+.94*np.sin(2.*a+.53*i)+.46*np.sin(3.*a+.89*i)
        pleat=.39*gauss((phase-5.3)/1.06)+.21*gauss((phase-9.2)/.96)
        pleat-=.24*gauss((phase-6.88)/1.1)
        crease=gauss((u+2.52)/.3)
        fold=ramp(-3.,1.,z)*ramp(-3.,-6.,u)
        # Taper into the palm, with a slight flare over each knuckle.
        thick=1.17+.62*gauss(z/6.6)+pleat*fold-.18*crease
        thick+=.10*np.sin(3*a+.5*i)+.31*gauss((u+1.12)/.47)
        if snug:thick-=ramp(7.,17.,z)*(.36+.17*gauss((u+1.12)/.47))
        active=(.44-.32*np.cos(a))*fold
        wrinkle=active*(.37*np.sin(phase*1.67)-.115)
        return pos+thick[...,None]*n,n,at,wrinkle[...,None]*n

    a=(np.arange(80)*TAU/80)[None,:]
    he=cut(a)
    body=np.linspace(-11.,he[0]-3.3,36)
    z=np.vstack([body,he+np.array([-3.03,-2.75,-2.5,-2.29,-2.07,-1.74,-1.47,-1.19,
                                     -.91,-.65,-.42,-.27])[:,None]])
    outer,n,at,move=surface(a,z)
    tint=.043+.008*np.sin(a*3+i)+.006*np.sin(z*1.37+np.cos(a))
    tint+=.024*gauss((z-he+1.06)/.7)-.016*gauss((z-he+2.5)/.39)
    cols=tint[...,None]*[1.,.553,.491]
    # A rounded return with visible worn grain across its thickness.
    turn=np.linspace(0.,np.pi,10)[:,None]
    rim,rn,ra=sample(a,he-.23+.36*np.sin(turn))
    rim+=rn*(.524+.62*np.cos(turn))[...,None]
    if snug:rim-=rn*(.157+.157*np.cos(turn))[...,None]
    lip=(.037+.158*gauss((turn-.72)/.81))*(.95+.07*np.sin(5*a+i))
    inside,inn,ia=sample(a,z[::-1])
    inside-=.115*inn
    out.loft(np.vstack((outer,rim,inside)),np.vstack((at,ra,ia)),
             np.vstack((cols,lip[...,None]*[1.,.54,.32],cols[::-1]*.33)),
             np.vstack((move,rim*0,move[::-1]*.22)),True)

    # Saddle stitches pass through the crease and re-enter the leather.
    count=(17,15,15,14,13)[i]
    t=np.linspace(0.,1.,10)
    for j in range(count):
        a=TAU*(j+.08+.66*t+.14*i)/count
        z=cut(a)-2.51+.32*(t-.5)
        p,n,r,m=surface(a,z)
        p+=n*(.22-.61*(2*t-1.)**4)[:,None]
        out.thread(p,n,r,m,.156,[.325,.156,.075] if j%3 else [.235,.106,.049])
    for sign in (-1.,1.):
        a=sign*(1.18+.094*np.sin(np.linspace(0.,np.pi*1.5,33)+i))
        z=np.linspace(-3.,cut(a[-1])-2.94,33)
        p,n,r,m=surface(a,z)
        out.thread(p,n,r,m,.26,[.095,.045,.029])
    out.ranges.append((start,len(out.verts),i,name,knots,names))


def key(ob,label,v):
    if not ob.data.shape_keys:
        ob.shape_key_add(name='Basis',from_mix=False)
    k=ob.shape_key_add(name=label,from_mix=False)
    k.data.foreach_set('co',(v*.001).astype('f').ravel())
    return k


def apply(scene):
    controls=scene.objects[FINGERS]
    for side in 'LR':
        label='arm'+side+' · Leather fingers'
        if label in scene.objects:continue
        specs=list(landmarks(scene,side))
        skin,glove=specs[0][7:9]
        source=points(skin)
        squeeze=np.zeros_like(source)
        out=Leather()
        for spec in specs:sleeve(out,spec,source,squeeze)
        key(skin,LABEL,source).value=1.
        mesh=bpy.data.meshes.new(label)
        v=np.array(out.verts)
        mesh.from_pydata((v*.001).tolist(),[],out.faces)
        mesh.materials.append(glove.data.materials[0])
        mesh.polygons.foreach_set('use_smooth',np.ones(len(mesh.polygons),bool))
        uv=mesh.uv_layers.new(name='Rest')
        uv.data.foreach_set('uv',np.asarray(out.uv,'f').ravel())
        col=mesh.color_attributes.new(name='Pigment',type='FLOAT_COLOR',domain='POINT')
        col.data.foreach_set('color',np.column_stack([out.color,np.zeros(len(v))]).astype('f').ravel())
        mesh.update()
        ob=bpy.data.objects.new(label,mesh)
        glove.users_collection[0].objects.link(ob)
        arm=ob.modifiers.new('Nell · volume preservation','ARMATURE')
        arm.object=scene.objects[BODY]
        arm.use_deform_preserve_volume=True
        for start,end,i,name,knots,names in out.ranges:
            labels=[name+' '+n+'.'+side for n in names]
            weights(ob,np.arange(start,end),np.asarray(out.rows[start:end]),side,labels,knots)
            # The skin and the outer hide each receive only their own
            # local displacement. The underlying bones supply the bend.
            for dest,base,delta,lo,hi in ((ob,v,out.reaction,start,end),
                                            (skin,source,squeeze,i*STRIDE,i*STRIDE+SPAN)):
                xyz=base.copy()
                xyz[lo:hi]+=delta[lo:hi]
                k=key(dest,'Press · '+name,xyz)
                if dest == skin:
                    k.relative_key=skin.data.shape_keys.key_blocks[LABEL]
                fc=k.driver_add('value')
                linear_map(fc)
                d=fc.driver
                d.type='SCRIPTED'
                var(d,'grip',controls,labels[0])
                var(d,'bend',controls,labels[1])
                d.expression='max(0,min(1,.76*grip+.51*bend))'
        old=glove.vertex_groups.new(name='Original glove cut')
        old.add(np.concatenate([spec[9] for spec in specs]).tolist(),1.,'REPLACE')
        mask=glove.modifiers.new('Replace original finger sleeves','MASK')
        mask.vertex_group=old.name
        mask.invert_vertex_group=True
    bpy.context.view_layer.update()


def check(scene):
    """Check the rolled return against evaluated skin with three grip poses.

    Use Blender -b Art/Nell-Night-Live.blend --disable-autoexec
    --python-exit-code 1 -P Art/nell_fitted_glove.py -- --check.
    """
    from mathutils import Vector
    from mathutils.bvhtree import BVHTree

    control=scene.objects[FINGERS]
    snapshot=dict(control.items())
    graph=bpy.context.evaluated_depsgraph_get()
    inner,outer=[],[]
    try:
        for side in 'LR':
            glove=scene.objects['arm'+side+' · Leather fingers']
            skin=scene.objects['arm'+side+' · Skin']
            assert all(abs(sum(g.weight for g in v.groups)-1.)<1.e-6
                       for v in glove.data.vertices)
            for grip in (0.,.52,-.38):
                for name in snapshot:
                    if name.endswith('.'+side):
                        control[name]=.13 if 'Spread' in name else grip if 'Tip' not in name else 0.
                control.update_tag()
                bpy.context.view_layer.update()
                active=skin.evaluated_get(graph)
                surface=BVHTree.FromPolygons(points(active).tolist(),
                                               [p.vertices[:] for p in active.data.polygons])
                xyz=points(glove.evaluated_get(graph))
                def signed(p):
                    q,n,_,_=surface.find_nearest(p)
                    return n.dot(Vector(p)-q)
                start=0
                for count in (17,15,15,14,13):
                    # 48 outer rows, ten around the lip, 48 back down.
                    shell=xyz[start:start+106*80].reshape(106,80,3)
                    inner.extend(map(signed,shell[58]))
                    outer.extend(map(signed,shell[45]))
                    start+=106*80+count*10*7+2*33*7
                assert start==len(xyz)
    finally:
        for name,x in snapshot.items():control[name]=x
        control.update_tag()
        bpy.context.view_layer.update()
    print(len(inner),'paired samples. Signed lining and rim gap in mm',
          np.round([min(inner),max(inner),min(outer),max(outer)],4))
    assert -.25<min(inner) and max(inner)<0
    if 'Recessed leather edge' in glove.data.shape_keys.key_blocks:
        assert .56<min(outer) and max(outer)<1.1
    else:
        assert .9<min(outer) and max(outer)<1.6


if __name__=='__main__' and '--check' in sys.argv:
    check(bpy.context.scene)
