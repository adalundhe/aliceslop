"""Non-actuated layers of the isolated study. All construction in Night mm.

These meshes follow the distributed spine or a neighbouring limb. They are
not additional actuators, nor are they added to Nell's total mass.
"""
import bpy
import numpy as np
from nell_torso_layers import point, flank, ease, blend
from nell_fibre_display import assign
from nell_myology import norm

def build(rig,origin,basis,wrap):
    layer=bpy.data.collections.new('08 · Superficial fascia and supporting tissue')
    bpy.context.scene.collection.children.link(layer)
    frame,pivot=np.array(basis),np.array(origin)
    mat={}
    for k,col in {'Sheath':(.65,.48,.34),'Fascicle':(.39,.064,.038),
                  'Adipose':(.71,.413,.138),'Deep fascia':(.46,.28,.19)}.items():
        mat[k]=bpy.data.materials.new(k)
        mat[k].diffuse_color=(*col,1)
    def mesh(label,xyz,kind,shade,owner=None,weight=None,base=None):
        n,m,_=xyz.shape
        v=xyz.reshape(-1,3)
        faces=[(i*m+j,i*m+(j+1)%m,(i+1)*m+(j+1)%m,(i+1)*m+j)
               for i in range(n-1) for j in range(m)]
        faces.extend([tuple(range(m-1,-1,-1)),tuple(range((n-1)*m,n*m))])
        if side<0: faces=[f[::-1] for f in faces]
        data=bpy.data.meshes.new(label)
        data.from_pydata((v@frame.T*.001+pivot).tolist(),[],faces)
        data.polygons.foreach_set('use_smooth',np.ones(len(faces),bool))
        data.materials.append(mat[kind])
        assert np.all(np.isfinite(v)) and not data.validate(),label
        assign(data,shade.reshape(-1,3))
        obj=bpy.data.objects.new(label,data)
        layer.objects.link(obj)
        wrap(obj,v,owner,None if weight is None else np.broadcast_to(weight,(n,m)).ravel(),base)
        obj['anatomical_study_only']=True

    t=np.linspace(0.,1.,49)[:,None]
    phi=np.arange(40)[None,:]*2.*np.pi/40
    s=.5+.5*np.cos(phi)
    def band(name,inner,outer,thick,kind='Fascicle',lead=.09,tail=.89,owner=None,weight=None,base=None,arch=0):
        # The medial and lateral rails can take different routes. The
        # aponeurosis spreads over the edges of the lower abdomen.
        a,b=inner.reshape(-1,1,3),outer.reshape(-1,1,3)
        p=blend(a,b,s)
        normal=norm(np.cross(np.gradient(p,axis=0),b-a))
        depth=np.sin(phi)*(thick*(.26+.74*np.sin(np.pi*t)**.55))
        p+=normal*(depth+arch*np.sin(phi)**2)[...,None]
        lines=1.+.114*np.cos(phi*13+.24*np.sin(7*t))+.057*np.sin(phi*8+2*t)
        flesh=np.array(mat[kind].diffuse_color[:3])
        pale=ease((lead-t+.024*np.cos(4.*phi))/.07)+ease((t-tail+.02*np.cos(5.*phi))/.08)
        colour=lines[...,None]*blend(flesh,np.array([.75,.60,.43]),np.clip(pale,0.,1.))
        mesh(name+suffix,p*flip,kind,colour,owner,weight,base)
    # The two sides of the pelvic ring have different heights in
    # Night. Pick each insertion on its own crest in the bind frame.
    bpy.context.view_layer.update()
    def landmark(label):
        obj=bpy.data.objects['Bone · '+label]
        coords=np.empty((len(obj.data.vertices),3),np.float32)
        obj.data.vertices.foreach_get('co',coords.ravel())
        m=np.asarray(rig.matrix_world.inverted() @ obj.matrix_world)
        return ((coords @ m[:3,:3].T + m[:3,3]-pivot)@frame)*1000
    pelvis=landmark('Pelvic ring and sacrum')
    for side,suffix in ((1,'.L'),(-1,'.R')):
        flip=np.array([1.,side,1.])
        def joint(name):
            return ((np.array(rig.data.bones[name+suffix].head_local)-pivot)@frame)*1000*flip
        hip,knee,ankle=[joint(k) for k in ('thigh','shin','boot')]
        # Broad tendinous origin spans the posterior part of the crest.
        ring=pelvis*flip
        def attach(y):
            points=ring[(ring[:,1]>y-9.)&(ring[:,1]<y+9.)&(ring[:,0]<-13.)]
            return np.mean(points[points[:,2]>=np.max(points[:,2])-6.],axis=0)
        inner,outer=attach(58.),attach(83.)
        band('Quadratus iliac attachment',(1.-t)*inner+t*[-31.,54.,2.],
             (1.-t)*outer+t*[-29.,81.,2.],2.8,'Sheath',base='pelvis')
        pubis=np.array([78.,5.,-169.])
        crest=hip+[55.,33.,100.]
        # Oblique aponeurosis descends from the crest to the pubis.
        # Its rolled inferior margin follows the inguinal ligament.
        edge=(1.-t)*pubis+t*crest+np.sin(np.pi*t)*[14.,0.,-9.]
        inner=point(78.+5.*t,3.+36.*t,-169.+88.*t)
        band('Lower rectus sheath',inner,edge+point(1.,4.,3.),1.3,'Sheath',arch=3.)
        band('Inguinal ligament',edge+[1.,-2.,3.],edge+[1.,2.,-4.],2.1,'Sheath')
        band('Pyramidalis',pubis+[2.,-1.,0.]+t*[2.,0.,68.],
             pubis+[3.,18.,1.]+t*[1.,-16.,67.],2.4)
        # Medial thigh. Separate study guides share load with Adductor
        # and Iliopsoas in the game, with no duplicate tissue budget.
        for name,start,end,width,bulge in (
              ('Pectineus',pubis+[-16.,28.,13.],hip+.18*(knee-hip)+[1.,-17.,0.],19.,9.),
              ('Adductor longus',pubis+[-4.,12.,-9.],hip+.53*(knee-hip)+[-6.,-18.,0.],28.,12.),
              ('Iliacus',hip+[-19.,-22.,134.],hip+.13*(knee-hip)+[12.,-13.,1.],27.,11.)):
            path=(1.-t)*start+t*end+np.sin(np.pi*t)*[31.,-11.,5.]
            w=width*(.33+.67*np.sin(np.pi*t)**.74)
            if name=='Iliacus':
                path+=np.square(1.-t)*[19.,13.,-4.]
                w=width*(1.-t)+6.
            band(name,path-w*[.2,1.,.13],path+w*[.2,1.,.13],bulge,
                 owner='thigh'+suffix,weight=ease((t-.13)/.75),base='pelvis')
        tendon=knee+[43.,0.,21.]+t*(.125*(ankle-knee)+[-9.,0.,-22.])
        band('Patellar ligament',tendon+[0.,-11.,0.],tendon+[0.,11.,0.],2.4,'Sheath',
             owner='shin'+suffix,weight=ease(t),base='thigh'+suffix)
        # Thoracolumbar aponeurosis spreads caudally over the sacrum.
        band('Posterior raphe',point(-77.-5.*t,1.,-56.+265.*t),
             point(-53.-29.*t,86.*(1.-t)+4.,-28.+229.*t),1.8,'Sheath')
        # The front throat is deeper than the paired SCM heads. Follow
        # the moving cervical curve rather than bridging with a rod.
        x=57.+45.*ease(t)
        band('Infrahyoid strap',point(x,1.,342.+126.*t),
             point(x-4.,17.-7.*t,342.+126.*t),4.2)
        for i in range(3):
            p=point(8.+35.*t-11.*i,61.-38.*t,312.+i*9.+(112.-9.*i)*t)
            band('Scalene '+str(i+1),p+[-6.,0.,1.],p+[7.,2.,0.],4.2)
        # Subcutaneous envelope plotted over the chest wall. Restrict
        # forward projection by the fitted bodice sections, and leave
        # pectoralis as an independently inspectable contractile fan.
        a=np.linspace(-1.564,1.564,73)[:,None]
        b=np.arange(96)[None,:]*2*np.pi/96
        r=np.cos(a)
        # Fade the upper margin into the pectoral fan and follow the
        # changing anterior depth. Use small irregular lobules with
        # fixed centres in tissue coordinates so they cannot swim.
        z=241.+71.*np.sin(a)
        y=61.+r*(55.-9.*np.sin(a))*np.sin(b)+4.*np.sin(a)
        depth=34.*r*(1.-.21*ease((np.sin(a)-.10)/.75))
        x=85.+16.*np.sin(a)-.0042*(y-48.)**2+depth*np.cos(b)
        xyz=point(x,y,z)
        rng=np.random.default_rng(71+side)
        lobes=np.zeros_like(x)
        for _ in range(88):
            u,v=rng.integers((5,0),(68,96))
            d=xyz-xyz[u,v]
            lobes+=np.exp(-.5*np.sum(d*d,axis=2)/rng.uniform(24.,106.))
        lobes=np.tanh(lobes-.48)
        xyz[...,0]+=.94*lobes*r*np.cos(b)
        xyz*=flip
        color=np.array([.59,.335,.119])*(1.+.162*lobes)[...,None]
        mesh('Mammary and adipose envelope'+suffix,xyz,'Adipose',color)
