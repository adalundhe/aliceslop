"""Render the platform under the broken fanlight, from a copy of Station.
All data live in the saved scene, including deformation-bound exposure.
"""
from pathlib import Path
import sys
import bpy
import numpy as np
from mathutils import Vector
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
OUT=HERE.parent/'AliceSlop/Saved/NellRain'
SKIN='head · Complexion'
LOCKS=('head · Chestnut','head · Chestnut.001')
FACE='Nell | Face controls'
FREE='Nell · Free fibres'
from nell_admission_fit import coordinates

from nell_metal import metal

def stage(s):
    # A fixed aperture across the platform. The amber edge is the
    # platform lamp. The long window, wet pavement and eyes share a sky.
    s.world.node_tree.nodes['Background'].inputs['Color'].default_value=(.006,.009,.018,1)
    s.world.node_tree.nodes['Background'].inputs['Strength'].default_value=.34
    target=Vector((.047,-.012,1.504))
    def light(name,pos,energy,colour,size,height):
        o=s.objects[name]
        o.hide_render=False
        o.animation_data_clear()
        d=o.data
        d.animation_data_clear()
        o.location=pos
        o.rotation_euler=(target-o.location).to_track_quat('-Z','Y').to_euler()
        d.energy=energy
        d.color=colour
        d.shape='RECTANGLE'
        d.size=size
        d.size_y=height
        d.use_shadow=True
    for o in s.objects:
        if o.type=='LIGHT':o.hide_render=True
    light('Window · unlit platform',(1.306,.147,2.075),18.6,(.59,.75,1.),.196,.565)
    light('Gas lamp edge',(.092,-.976,1.945),15.6,(1.,.383,.142),.14,.247)
    light('Sky along the hair',(-.94,.44,2.191),12.6,(.36,.57,1.),.41,.817)
    light('Wet flagstones',(.61,.8,.20),.43,(.39,.53,.75),1.60,1.02)
    for name,value in [('High windows',.014),('Station gas',3.1),('Light through smoked glass',.012),
                       ('Distant platform',.009),('Backlit rain',.031)]:
        p=bpy.data.materials[name].node_tree.nodes.get('Principled BSDF').inputs
        p['Emission Strength'].default_value=value
        if name not in ('Backlit rain','Station gas'):
            p['Base Color'].default_value=(.009,.015,.022,1.)
        elif name=='Backlit rain':
            p['Base Color'].default_value=(.09,.14,.2,1.)
            p['Metallic'].default_value=0.
    for o in s.objects:
        if o.name.startswith('Rain'):o.data.bevel_depth*=.56
    for name in (*LOCKS,FREE):
        o=s.objects[name]
        o.visible_shadow=o.visible_glossy=o.visible_diffuse=True
    s.view_settings.exposure=-.40
    s.cycles.samples=12
    s.cycles.max_bounces=5
    s.cycles.transparent_max_bounces=10
    s.cycles.use_denoising=True
    s.render.use_sequencer=False
    s.render.use_persistent_data=True
    s.render.use_motion_blur=False
    s.render.use_border=False
    s.render.image_settings.file_format='PNG'
    s.render.resolution_percentage=100
    s.render.resolution_x=1040
    s.render.resolution_y=832
    metal(s)

def still(s,name,frame=52,quality=False):
    s.frame_set(frame)
    s.render.filepath=str(OUT/(name+'.png'))
    s.render.resolution_x=1600 if quality else 800
    s.render.resolution_y=1420 if quality else 710
    s.cycles.samples=36 if quality else 5
    bpy.ops.render.render(write_still=True)


def verts(mesh,attr='co'):
    values=np.empty((len(mesh.vertices),3),'f')
    mesh.vertices.foreach_get(attr,values.ravel())
    return values

def unit(v):
    return v/np.maximum(1.e-8,np.linalg.norm(v,axis=-1,keepdims=True))

def attr(mesh,name,data):
    a=mesh.attributes.get(name) or mesh.attributes.new(name,'FLOAT','POINT')
    a.data.foreach_set('value',np.ascontiguousarray(data,dtype='f'))

def poses(s):
    # Splat the actual posed locks into the direction of the weather.
    # A time average gives retained water rather than a shadow painted
    # across the skin. Light visibility is traced separately by Cycles.
    o=s.objects[SKIN]
    n=len(o.data.vertices)
    streams=np.zeros((2,n))
    here=s.frame_current
    frames=(1,52,107,155)
    for f in frames:
        s.frame_set(f)
        graph=bpy.context.evaluated_depsgraph_get()
        skin=o.evaluated_get(graph).data
        xyz=verts(skin)
        normal=verts(skin,'normal')
        assert len(xyz)==n
        crown=np.vstack([verts(s.objects[k].evaluated_get(graph).data) for k in LOCKS])
        for j,stream in enumerate(((.47,-.082,.91),(.055,-1.,.21))):
            axis=unit(np.array(stream))
            h=unit(np.cross(axis,[0.,0.,1.]))
            basis=np.stack([h,np.cross(axis,h),axis],1).astype('f')
            def proj(p):
                # 0.94 mm per cell. Extra room for the long ends.
                x,y,z=((p-[0.,0.,1.505]).astype('f')@basis).T
                q=np.clip(np.rint(1060*np.array([x,y]))+512,4,1019).astype(int)
                return q[0]*1024+q[1],z
            field=np.full(1024*1024,-1.,'f')
            for a in (crown,xyz):
                idx,z=proj(a)
                np.maximum.at(field,idx,z)
            idx,z=proj(xyz)
            cover=sum(field[idx+i*1024+k]>z+.003 for i in (-2,0,2) for k in (-2,0,2))/9.
            streams[j]+=np.maximum(0.,normal@axis)**.74*(1.-cover)/len(frames)
    s.frame_set(here)
    _,p,_=coordinates(o,s.objects[FACE])
    x,y,z=p.T
    g=lambda u:np.exp(-u**2)
    front=np.clip((x-17)/26,0.,1.)
    lobes=lambda yi,zi,sy,sz:g((abs(y)-yi)/sy)*g((z-zi)/sz)*front
    nostril=lobes(0,1545,14,24)
    forehead=lobes(0,1597,37,24)
    # Sebum varies independently of external precipitation.
    oil=np.clip(.045+.69*nostril+.52*forehead+.29*lobes(0,1489,19,15),0.,1.)
    wet,ash=streams
    print('Paths mm',np.column_stack([p.min(0),p.max(0)]),'oil and wind',np.percentile(np.c_[oil,wet,ash],[50,90,99,100],axis=0),flush=True)
    wet=np.clip(wet*1.21+.16*lobes(39,1552,22,35),0.,1.)
    ash=np.clip(.98*ash+.33*lobes(37,1539,22,21)*g((y+33)/18),0.,1.)
    for name,val in [('Sebum',oil),('Retained rain',wet),('Drift',ash)]:
        attr(o.data,name,val)
    o.data.update()
    return p,wet,ash

def weather_control(s,wet,soot):
    ob=bpy.data.objects.new('Nell · Exposure',None)
    ob.empty_display_type='PLAIN_AXES'
    ob.empty_display_size=.09
    s.collection.objects.link(ob)
    ob.location=(0.,0.,2.)
    for name,val in [('Rain',wet),('Coal smoke',soot),('Surface oil',.72)]:
        ob[name]=float(val)
        ob.id_properties_ui(name).update(min=0.,max=1.,soft_min=0.,soft_max=1.)
    return ob

def drive(owner,channel,target,name):
    from nell_spine import var
    d=target.driver_add(channel).driver
    d.type='AVERAGE'
    var(d,'control',owner,name)

class Surface:
    def __init__(self,name,weather):
        self.graph=bpy.data.materials[name].node_tree
        self.shader=self.graph.nodes['Principled BSDF']
        self.row=0
        self.weather=weather
        self.layer=self.graph.nodes.new('NodeFrame')
        self.layer.label='Surface deposits · '+name
        self.layer.location=(self.shader.location.x-2020,self.shader.location.y-1300)

    def node(self,kind,label):
        n=self.graph.nodes.new('ShaderNode'+kind)
        n.parent=self.layer
        n.label=label
        n.location=(226*(self.row//6),-296*(self.row%6))
        self.row+=1
        return n

    def value(self,name):
        v=self.node('Value',name).outputs[0]
        drive(self.weather,'default_value',v,name)
        return v

    def field(self,name):
        a=self.node('Attribute',name)
        a.attribute_name=name
        return a.outputs['Fac']

    def put(self,sock,v):
        if isinstance(v,bpy.types.NodeSocket):
            self.graph.links.new(v,sock)
        else:sock.default_value=v

    def math(self,operation,a,b,label='',clip=False):
        n=self.node('Math',label or operation.title())
        n.operation=operation
        n.use_clamp=clip
        self.put(n.inputs[0],a)
        self.put(n.inputs[1],b)
        return n.outputs[0]

    def mul(self,a,b,title=''):
        return self.math('MULTIPLY',a,b,title)

    def add(self,a,b,title=''):
        return self.math('ADD',a,b,title,True)

    def tint(self,source,factor,colour,label):
        n=self.node('MixRGB',label)
        n.blend_type='MULTIPLY'
        for i,x in enumerate([factor,source,(*colour,1.)]):self.put(n.inputs[i],x)
        return n.outputs[0]

    def noise(self,scale,title,detail=2.):
        n=self.node('TexNoise',title)
        n.inputs['Scale'].default_value=scale
        n.inputs['Detail'].default_value=detail
        n.inputs['Roughness'].default_value=.66
        self.put(n.inputs[0],self.coord)
        return n.outputs[0]

    def get(self,name):
        i=self.shader.inputs[name]
        return i.links[0].from_socket if i.links else i.default_value

    def set(self,name,value):
        self.put(self.shader.inputs[name],value)

    def skin(self):
        self.coord=self.node('TexCoord','Rest surface').outputs['Generated']
        oil=self.mul(self.field('Sebum'),self.value('Surface oil'))
        spray=self.mul(self.field('Retained rain'),self.value('Rain'))
        ash=self.mul(self.field('Drift'),self.value('Coal smoke'))
        mist=self.noise(65.,'Broken film')
        grains=self.noise(372.,'Particulates',1.5)
        patch=self.noise(16.,'Drifting soot',4.)
        islands=self.math('MULTIPLY',self.math('SUBTRACT',patch,.431),6.2,'Deposit islands',True)
        grit=self.math('MULTIPLY',self.math('SUBTRACT',grains,.401),4.2,'Fine pigment',True)
        washed=self.math('SUBTRACT',1.,self.mul(.88,spray))
        deposits=self.mul(ash,self.mul(self.mul(islands,grit),washed),'Carbon left after washing')
        tile=self.math('MULTIPLY',self.math('SUBTRACT',mist,.236),2.07,'Film coverage',True)
        moisture=self.mul(spray,self.add(.29,self.mul(.71,tile)))
        film=self.add(self.mul(.54,oil),self.mul(.72,moisture))
        base=self.tint(self.get('Base Color'),moisture,(.81,.78,.76),'Water darkening')
        self.set('Base Color',self.tint(base,self.mul(1.31,deposits),(.071,.082,.093),'Soot'))
        dry=self.get('Roughness')
        rough=self.mul(dry,self.math('SUBTRACT',1.,self.mul(.217,film)))
        self.set('Roughness',self.add(rough,self.mul(.35,deposits),'Granular roughness'))
        coat=self.add(self.get('Coat Weight'),self.mul(.88,film))
        self.set('Coat Weight',self.mul(coat,self.math('SUBTRACT',1.,deposits)))
        self.set('Coat IOR',self.add_ior(moisture))
        self.set('Coat Roughness',self.add(.097,self.mul(.174,self.math('SUBTRACT',1.,film))))
        n=self.node('Bump','Soot above epidermis')
        n.inputs['Distance'].default_value=.000038
        n.inputs['Strength'].default_value=.65
        self.put(n.inputs['Height'],deposits)
        self.put(n.inputs['Normal'],self.get('Normal'))
        self.set('Normal',n.outputs[0])
        # A film smooths pores, the solid underneath keeps its normal.
        n=self.node('Bump','Capillary film')
        n.inputs['Distance'].default_value=.000056
        n.inputs['Strength'].default_value=.31
        self.put(n.inputs['Height'],moisture)
        self.put(n.inputs['Normal'],self.get('Coat Normal'))
        self.set('Coat Normal',n.outputs[0])

    def add_ior(self,wet):
        return self.math('SUBTRACT',1.45,self.mul(.117,wet),'Oil to water IOR')

    def textile(self,name):
        self.coord=self.node('TexCoord','Rest surface').outputs['Generated']
        p=self.noise(19.,'Capillary spread',4.)
        k=self.mul(self.value('Rain'),self.add(.19,self.mul(p,1.14)))
        hair=name=='Chestnut' or name.startswith('Unpinned')
        self.set('Base Color',self.tint(self.get('Base Color'),k,
              (.43,.44,.47) if hair else (.62,.6,.58),'Wet fibres'))
        self.set('Roughness',self.mul(self.get('Roughness'),self.math('SUBTRACT',1.,self.mul(.59 if hair else .32,k))))
        self.set('Coat Weight',self.mul(k,.52 if hair else .21))
        self.set('Coat Roughness',.153 if hair else .231)
        self.set('Coat IOR',1.333)
        self.set('Metallic',0.)

def materials(s,ob):
    Surface('Complexion',ob).skin()
    for name in ('Chestnut','Jacquard','Wine silk','Cotton lawn',*[m.name for m in s.objects[FREE].data.materials]):
        Surface(name,ob).textile(name)
    eye=bpy.data.materials['Cornea'].node_tree.nodes['Principled BSDF'].inputs
    eye['Coat IOR'].default_value=1.376
    eye['Coat Roughness'].default_value=.064
    eye['Roughness'].default_value=.175
    lip=Surface('Vermilion',ob)
    k=lip.value('Rain')
    lip.set('Coat Weight',lip.add(lip.get('Coat Weight'),lip.mul(.34,k)))
    lip.set('Coat Roughness',.174)
    lip.set('Coat IOR',1.35)
    ob.update_tag()
    bpy.context.view_layer.update()


def hairline(s):
    """Round both banks in scalp space, sliding along the forehead slope."""
    from nell_admission_fit import add,ramp
    for name in LOCKS:
        o=s.objects[name]
        b,p,R=coordinates(o,s.objects[FACE])
        x,y,z=p.T
        mask=ramp(63,79,x)*ramp(1594,1617,z)*(1.-ramp(1628,1647,z))
        # Preserve the side sweep. Shorten the centre peak and lower the
        # low-density intervals at its sides. Fade before the crown.
        peak=3.1*np.exp(-((y-2.2)/9.3)**2)+1.82*np.exp(-((y-15.)/6.5)**2)
        fill=1.6*np.exp(-((y+16.)/11)**2)+1.14*np.exp(-((y-24.)/9.5)**2)
        dz=(peak-fill-.6)*mask
        dx=-.319*dz-1.95*mask*(1.-ramp(1624.,1628.2,z))
        delta=np.column_stack([dx,0.*y,dz])@R
        key=add(o,b,delta,'Rounded hairline')
        print(name,'root height changes in mm',dz.min(),dz.max())
    s.frame_set(s.frame_current)

def hair_study(s,label):
    s.timeline_markers.clear()
    q=bpy.data.objects.new('Root view',bpy.data.cameras.new('Roots'))
    s.collection.objects.link(q)
    s.camera=q
    s.frame_set(107)
    center=Vector((.1,.06,1.59))
    q.location=center+Vector((.672,.812,.108))
    q.rotation_euler=(center-q.location).to_track_quat('-Z','Y').to_euler()
    q.data.lens=170
    still(s,label,107)


def feather(s):
    # Intersect the posed cranial surface once. Return to the skull
    # frame so the fine edge follows the head in every new pose.
    from mathutils.bvhtree import BVHTree
    b=s.objects['Nell · Performance']
    face=s.objects[FACE]
    pb=b.pose.bones['head']
    ref=b.matrix_world@pb.matrix@pb.bone.matrix_local.inverted()@b.matrix_world.inverted()@face.matrix_world
    tree=BVHTree.FromObject(s.objects[SKIN],bpy.context.evaluated_depsgraph_get())
    data=bpy.data.curves.new('Frontal vellus','CURVE')
    data.dimensions='3D'
    data.bevel_depth=.000050
    data.bevel_resolution=0
    data.resolution_u=1
    o=bpy.data.objects.new('Nell · Feathered roots',data)
    s.collection.objects.link(o)
    o.parent=b
    o.parent_type='BONE'
    o.parent_bone='head'
    o.matrix_parent_inverse=(b.matrix_world@pb.matrix@__import__('mathutils').Matrix.Translation((0,pb.bone.length,0))).inverted()
    o.matrix_basis=ref
    for mat in s.objects[FREE].data.materials:data.materials.append(mat)
    rng=np.random.default_rng(1824)
    U=rng.uniform
    for j in range(275):
        y=U(-44.,44.)
        z=1636.17-.0049*y*y+U(-1.92,3.35)+.69*np.sin(.44*y)
        direction=1. if y>12 else -1.
        for _ in range(rng.integers(1,4)):
            h=U(3.6,10.3)
            sweep=direction*U(1.,7.)
            v=U(-.7,.7)
            a=U(-.7,.7)
            height=U(1.1,3.6)
            strand=[]
            for t in np.linspace(0.,1.,9):
                up=.001*(z+v+h*(.12*t+.88*t*t)-1550)
                side=.001*(y+a+t*sweep+.27*np.sin(t*5.))
                co,n,_,_=tree.ray_cast(ref@Vector((.145,side,up)),-ref.to_3x3().col[0],.11)
                if co is None:break
                strand.append(ref.inverted()@(co+n*(.001*(-.093+height*t**1.32))))
            if len(strand)!=9:continue
            sp=data.splines.new('POLY')
            sp.material_index=int(rng.choice([0,0,0,1,1,2,3]))
            sp.points.add(8)
            r=U(.39,.93)
            for i,v in enumerate(strand):
                sp.points[i].co=(*v,1.)
                sp.points[i].radius=r*(.76+.24*np.sin(i*.53))*(1.-.95*(i/8.)**2)
    bpy.context.view_layer.update()
    assert np.max(abs(np.array(o.matrix_world)-np.array(ref)))<1.e-5
    print('Scalp wisps',len(data.splines),flush=True)


def prep(s,rate=.67):
    s.frame_set(1)
    hairline(s)
    feather(s)
    if rate>0 and '-Live' not in Path(bpy.data.filepath).stem:
        from nell_rain_hair import apply
        apply(s,rate)
    o=weather_control(s,rate,.72)
    o['Surface oil']=.60
    stage(s)
    poses(s)
    materials(s,o)
    s.frame_set(1)

def save_scene(path):
    bpy.context.preferences.filepaths.save_version=0
    bpy.ops.wm.save_as_mainfile(filepath=str(path),compress=True)


def lip_clearance(s):
    """Distance from each skin vertex to the projected, filled lip outline in mm.
    Use the actual sculpt space used by the mouth shapes. Both surfaces are
    already in the same space before expression, pose and world transforms.
    """
    f=s.objects[FACE]
    _,rim,_=coordinates(s.objects['head · Vermilion'],f)
    _,p,_=coordinates(s.objects[SKIN],f)
    x,y,z=p.T
    d=np.full(len(x),100.)
    mask=(x>38)&(abs(y)<62)&(z>rim[:,2].min()-35)&(z<rim[:,2].max()+35)
    q,h=y[mask],z[mask]
    for c in np.unique(np.rint(rim[:,1])):
        rows=rim[abs(rim[:,1]-c)<=.75,2]
        dz=h-np.clip(h,rows.min(),rows.max())
        d[mask]=np.minimum(d[mask],np.hypot(q-c,dz))
    return d

def deposition(s):
    from nell_tissue import ramp
    skin=s.objects[SKIN].data
    clearance=lip_clearance(s)
    ash=np.empty(len(clearance),'f')
    skin.attributes['Drift'].data.foreach_get('value',ash)
    # Ease deposition back in toward the cheek. Keep the albedo, natural
    # pigment, sebum and moisture fields unchanged.
    attr(skin,'Drift',ash*ramp(4.,20.,clearance))
    skin.update()
    return clearance

def droplets(s,clearance):
    # A single additional surface. Fixed beads are pinned to evaluated
    # vertices, large beads are advected down the local tangent plane.
    from mathutils.bvhtree import BVHTree
    import bmesh
    rng=np.random.default_rng(277)
    skin=s.objects[SKIN]
    exp=s.objects['Nell · Exposure']
    _,p,_=coordinates(skin,s.objects[FACE])
    x,y,z=p.T
    def read(name):
        r=np.empty(len(x),'f')
        skin.data.attributes[name].data.foreach_get('value',r)
        return r
    wet=read('Retained rain')
    ash=read('Drift')
    # Do not scatter in the orbits, along the mouth or on the inside.
    cover=(x>48)&(z>1470)&(z<1626)&(abs(y)<52)
    from nell_tissue import ramp
    avoid=(((abs(y)-30)/21)**2+((z-1565)/16.8)**2<1.)
    exposed=cover&~avoid
    def sample(f,n,margin,spacing):
        w=f*exposed*ramp(margin,margin+12.,clearance)
        pool=rng.choice(len(x),size=n*5,replace=False,p=w/w.sum())
        chosen=[]
        for idx in pool:
            if chosen and np.min(np.linalg.norm(p[chosen]-p[idx],axis=1))<spacing:continue
            chosen.append(idx)
            if len(chosen)==n:return np.array(chosen)
        raise ValueError('Too little exposed surface for the requested spacing')
    fixed=sample(wet**1.6,104,9.,1.45)
    dust=sample((ash**2)*np.clip(1.-wet*.77,0.,1.),60,15.,3.2)
    run=np.array([np.argmin(((p-[73.,-43.,1543.])**2).sum(1)),np.argmin(((p-[86.,10.,1611.])**2).sum(1))])
    ids=np.r_[run,fixed,dust]
    size=np.r_[.54,.53,.085+.31*rng.random(len(fixed))**2,.032+.076*rng.random(len(dust))**3]*.001
    exp['Dust specks']=.64
    exp.id_properties_ui('Dust specks').update(min=0.,max=1.,default=.64,
        description='Size of individual cinders on the face. Zero removes the specks while retaining diffuse soot.')
    bm=bmesh.new()
    bmesh.ops.create_icosphere(bm,subdivisions=2,radius=1.)
    bm.verts.index_update()
    ball=np.array([list(v.co) for v in bm.verts])
    tris=np.array([[v.index for v in f.verts] for f in bm.faces])
    bm.free()
    # Water caps stand proud of the pores. Coal particles have a dull,
    # fractured surface. Sample the same deformation in both cases.
    cap=np.tile(ball,(len(ids),1,1))
    cap[len(run)+len(fixed):]*=rng.uniform(.5,1.34,(len(dust),len(ball),1))
    cap[:,:,2]*=rng.uniform(.58,.89,len(cap))[:,None]
    cap[:,:,2]-=.179
    cap[:,:,1]*=rng.uniform(.86,1.38,len(cap))[:,None]
    cap[:2,:,1]*=1.36
    cap*=size[:,None,None]
    mesh=bpy.data.meshes.new('Attached condensate and particulate')
    mesh.from_pydata(np.zeros((len(ids)*len(ball),3)),[],(tris[None,:,:]+len(ball)*np.arange(len(ids))[:,None,None]).reshape(-1,3))
    mesh.update()
    ob=bpy.data.objects.new('Nell · Water beads and cinders',mesh)
    s.collection.objects.link(ob)
    # Fixed beads follow the evaluated vertex even if a new facial action
    # is keyed after the bake. The first two tracks run under gravity.
    attr(mesh,'Skin vertex',np.repeat(ids,len(ball)))
    attr(mesh,'Pinned',np.repeat((np.arange(len(ids))>=2).astype(float),len(ball)))
    attr(mesh,'Water',np.repeat((np.arange(len(ids))<2+len(fixed)).astype('f'),len(ball)))
    for i,name in enumerate(('Collected rain','Cinder')):
        mat=bpy.data.materials.new(name)
        mat.use_nodes=True
        inp=mat.node_tree.nodes['Principled BSDF'].inputs
        inp['Base Color'].default_value=(.047,.033,.028,1.) if i else (.95,.986,1.,1.)
        inp['Roughness'].default_value=.86 if i else .065
        inp['Transmission Weight'].default_value=0. if i else .984
        inp['IOR'].default_value=1.49 if i else 1.333
        mesh.materials.append(mat)
    mesh.polygons.foreach_set('material_index',np.repeat((np.arange(len(ids))>=2+len(fixed)).astype('i'),len(tris)))
    mesh.polygons.foreach_set('use_smooth',np.repeat(np.arange(len(ids))<2+len(fixed),len(tris)))
    # Build a small, refittable contact patch around each track.
    mask=(abs(y)<54)&(x>40)&(z>1473)&(z<1637)
    skin.data.calc_loop_triangles()
    faces=np.empty((len(skin.data.loop_triangles),3),'i')
    skin.data.loop_triangles.foreach_get('vertices',faces.ravel())
    faces=faces[mask[faces].all(1)]
    unique,rev=np.unique(faces.ravel(),return_inverse=True)
    patch=rev.reshape(-1,3).tolist()
    dt=1./s.render.fps
    falls=np.zeros((2,3))
    speed=np.zeros_like(falls)
    travel=np.zeros(2)
    normal=np.zeros_like(falls)
    old=None
    path=[]
    wind=[1.61,4.13]
    for fr in range(1,s.frame_end+1):
        s.frame_set(fr)
        graph=bpy.context.evaluated_depsgraph_get()
        part=skin.evaluated_get(graph).data
        xyz=verts(part)
        pos=xyz[ids].copy()
        n=verts(part,'normal')[ids]
        t=(fr-1)*dt
        if old is None:
            falls[:]=pos[:2]
            normal[:]=n[:2]
            prev=ids[:2].copy()
        else:
            tree=BVHTree.FromPolygons(xyz[unique].tolist(),patch,all_triangles=True)
            # Carry by the skin, let gravity overcome contact-line pinning
            # after accumulation. Stop at shallow texture ledges.
            for j in (0,1):
                carry=xyz[prev[j]]-old[prev[j]]
                g=np.array(s.gravity)
                slope=g-normal[j]*np.dot(g,normal[j])
                flow=np.clip((t-wind[j])*3.,0.,1.)*np.clip((.018-.005*j-travel[j])/.0035,0.,1.)
                speed[j]=.72*speed[j]+.28*slope*(.00162-.00059*j)*flow
                d=speed[j]*dt
                q,nn,k,dist=tree.find_nearest(falls[j]+carry+d)
                if q is not None:
                    falls[j]=q
                    normal[j]=nn
                    tri=faces[k]
                    prev[j]=tri[np.linalg.norm(xyz[tri]-q,axis=1).argmin()]
                    travel[j]+=np.linalg.norm(d)
            pos[:2]=falls
            n[:2]=normal
        old=xyz
        tangent=unit(np.cross(n,[0,0,-1.]))
        up=unit(np.cross(tangent,n))
        shape=cap@np.stack((tangent,up,n),axis=1)
        shape[:2]*=np.clip(.55+.5*(t-np.array(wind)+.85),.34,1.)[:,None,None]
        pos[2:]=0.
        path.append((pos[:,None,:]+shape).reshape(-1,3).astype('f'))
    print('Bead travel tangent mm',travel*1000,flush=True)
    mesh.vertices.foreach_set('co',path[0].ravel())
    mesh.update()
    ob.shape_key_add(name='Basis',from_mix=False)
    keys=mesh.shape_keys
    keys.use_relative=False
    for i,q in enumerate(path[1:],1):
        k=ob.shape_key_add(name=f'Deposits {i+1}',from_mix=False)
        k.interpolation='KEY_LINEAR'
        k.data.foreach_set('co',q.ravel())
    keys.key_blocks[0].interpolation='KEY_LINEAR'
    d=keys.driver_add('eval_time').driver
    d.expression='10*(frame-1)'
    # Shrink particles around their local centres when the material is
    # reduced. The two visual channels remain independently adjustable.
    m=ob.modifiers.new('Rain and coal density','NODES')
    ng=bpy.data.node_groups.new('Attached caps','GeometryNodeTree')
    m.node_group=ng
    for direction in ('INPUT','OUTPUT'):ng.interface.new_socket(name='Geometry',in_out=direction,socket_type='NodeSocketGeometry')
    def node(t,x,y):
        v=ng.nodes.new(t);v.location=(x,y);return v
    link=ng.links.new
    src=node('NodeGroupInput',-990,200)
    body=node('GeometryNodeObjectInfo',-1290,820)
    body.inputs['Object'].default_value=skin
    body.transform_space='RELATIVE'
    sample=node('GeometryNodeSampleIndex',-850,795)
    sample.data_type='FLOAT_VECTOR'
    sample.domain='POINT'
    sample.clamp=False
    link(body.outputs['Geometry'],sample.inputs['Geometry'])
    link(node('GeometryNodeInputPosition',-1120,525).outputs[0],sample.inputs['Value'])
    def attribute(name,x,y):
        item=node('GeometryNodeInputNamedAttribute',x,y)
        item.data_type='FLOAT'
        item.inputs['Name'].default_value=name
        return item.outputs[0]
    link(attribute('Skin vertex',-1240,408),sample.inputs['Index'])
    advection=node('GeometryNodeSetPosition',-450,245)
    link(src.outputs[0],advection.inputs['Geometry'])
    link(attribute('Pinned',-725,395),advection.inputs['Selection'])
    link(sample.outputs['Value'],advection.inputs['Offset'])
    scale=node('GeometryNodeScaleElements',230,0)
    scale.domain='FACE'
    link(advection.outputs[0],scale.inputs['Geometry'])
    tag=node('GeometryNodeInputNamedAttribute',-625,-172)
    tag.data_type='FLOAT'
    tag.inputs['Name'].default_value='Water'
    mix=node('ShaderNodeMix',-99,-120)
    mix.data_type='FLOAT'
    link(tag.outputs[0],mix.inputs[0])
    for j,k in enumerate(('Coal smoke','Rain')):
        value=node('ShaderNodeValue',-374,-260-112*j)
        drive(exp,'default_value',value.outputs[0],k)
        gain=node('ShaderNodeMath',-155,-384-167*j)
        gain.operation='MULTIPLY'
        gain.inputs[1].default_value=1./exp[k]
        link(value.outputs[0],gain.inputs[0])
        if k=='Coal smoke':
            radius=node('ShaderNodeValue',-375,-735)
            drive(exp,'default_value',radius.outputs[0],'Dust specks')
            reduce=node('ShaderNodeMath',40,-520)
            reduce.operation='MULTIPLY'
            link(gain.outputs[0],reduce.inputs[0])
            link(radius.outputs[0],reduce.inputs[1])
            link(reduce.outputs[0],mix.inputs[2+j])
        else:
            link(gain.outputs[0],mix.inputs[2+j])
    link(mix.outputs[0],scale.inputs['Scale'])
    end=node('NodeGroupOutput',461,0)
    link(scale.outputs[0],end.inputs[0])
    s.frame_set(1)
    return ob


def night_standing(s):
    s.render.filepath='//../AliceSlop/Saved/NellRain/stand'
    s.render.resolution_x=752
    s.render.resolution_y=960
    s.cycles.samples=8
    s.cycles.max_bounces=3
    s.camera.data.dof.use_dof=False
    for ob in s.objects:
        if ob.type=='LIGHT' and ob.name.startswith('Paving reflection'):
            ob.hide_render=False
            ob.data.energy=5.6
    s.frame_set(1)

def study(s):
    night_standing(s)
    s.render.resolution_x=564
    s.render.resolution_y=720
    s.cycles.samples=3
    for f in [2,157,200]:
        s.frame_set(f)
        s.render.filepath=str(OUT/('standing%d.png'%f))
        bpy.ops.render.render(write_still=True)


def base(s):
    import nell_balance,nell_controls,nell_nape
    from nell_controls import BODY
    standing=s.objects.get('Nell · Recovery record') is not None
    live=Path(bpy.data.filepath).stem.endswith('-Live')
    OUT.mkdir(exist_ok=True,parents=True)
    s.frame_set(1)
    nell_balance.response(s)
    if standing:
        from nell_rest import loop_secondary
        nell_controls.settle_motion(s,s.objects[BODY],wind=.075,drag=1.05,response=1.,load=.17)
        loop_secondary(s,s.objects[BODY])
    elif not live:
        nell_controls.settle_motion(s,s.objects[BODY],wind=.48,drag=.96,response=1.,load=.35)
        nell_nape.install(s)
    prep(s)
    if standing:
        night_standing(s)
        tag='Rest'
    elif not live:
        s.render.filepath='//../AliceSlop/Saved/NellRain/take'
        tag='Rain'
    else:
        tag='Live'
    s.frame_set(1)
    save_scene(OUT/(tag+'Support.blend'))


def hand_surface(s):
    exposure=s.objects['Nell · Exposure']
    hand=bpy.data.materials['Skin'].copy()
    hand.name='Nell · Fingers'
    for side in 'LR':
        o=s.objects['arm'+side+' · Skin']
        o.data.materials[0]=hand
        o.visible_shadow=True
    for name in (hand.name,'Nail','Kid leather'):
        n=Surface(name,exposure)
        n.coord=n.node('TexCoord','Attached to the material').outputs['Generated']
        wet=n.mul(n.value('Rain'),n.noise(24.,'Patchy wetting',3.))
        n.set('Coat IOR',1.333)
        n.set('Coat Weight',n.add(n.get('Coat Weight'),n.mul(.43,wet)))
        n.set('Coat Roughness',.18 if name=='Nail' else .25)
        if name=='Kid leather':continue
        n.set('Subsurface Scale',.00069)
        n.set('Subsurface Weight',.047 if name=='Nail' else .125)
        relief=n.noise(480. if name!='Nail' else 267.,'Fine surface grain')
        bump=n.node('Bump','Pores' if name!='Nail' else 'Nail grain')
        bump.inputs['Strength'].default_value=.32
        bump.inputs['Distance'].default_value=.000009 if name=='Nail' else .000037
        n.put(bump.inputs['Height'],relief)
        n.set('Normal',bump.outputs[0])
        if name!='Nail':
            grit=n.mul(n.value('Coal smoke'),n.math('MULTIPLY',
                    n.math('SUBTRACT',n.noise(135.,'Fine coal dust'),.548),3.,clip=True))
            n.set('Base Color',n.tint(n.get('Base Color'),grit,(.31,.29,.26),'Dirt'))
            n.set('Roughness',n.add(.408,n.mul(.25,relief)))

def fitted_gloves(s):
    import nell_fitted_glove
    if s.objects.get('armL · Leather fingers'):return
    nell_fitted_glove.apply(s)
    glove=bpy.data.materials['Kid leather'].copy()
    glove.name='Nell · Glove seams'
    for side in 'LR':
        obj=s.objects['arm'+side+' · Leather fingers']
        mesh=obj.data
        grain=mesh.attributes.new('Hide grain','FLOAT_VECTOR','POINT')
        grain.data.foreach_set('vector',verts(mesh).ravel())
        mesh.materials[0]=glove
        mesh.update()
    n=Surface(glove.name,s.objects['Nell · Exposure'])
    coord=n.node('Attribute','Rest grain in metres')
    coord.attribute_name='Hide grain'
    n.coord=coord.outputs['Vector']
    grain=n.noise(2260.,'Pebbled leather',2.2)
    relief=n.node('Bump','Fine hide')
    relief.inputs['Strength'].default_value=.39
    relief.inputs['Distance'].default_value=.000069
    n.put(relief.inputs['Height'],grain)
    n.put(relief.inputs['Normal'],n.get('Normal'))
    n.set('Normal',relief.outputs[0])
    n.set('Coat Normal',relief.outputs[0])
    n.set('Roughness',n.add(n.mul(n.get('Roughness'),.77),n.mul(.24,grain)))
    bpy.context.view_layer.update()

def finish(s):
    import nell_nuance,nell_hands,nell_hand_pose
    s.frame_set(1)
    tag=Path(bpy.data.filepath).stem
    suffix={'LiveSupport':'-Live','RainSupport':'','RestSupport':'-Standing'}[tag]
    nell_nuance.install(s)
    nell_nuance.lip_rest(s)
    clearance=deposition(s)
    if not suffix:droplets(s,clearance)
    nell_hands.apply(s)
    nell_hand_pose.install(s)
    hand_surface(s)
    fitted_gloves(s)
    import nell_hand_skin,nell_knuckles,nell_hand_response
    nell_hand_skin.apply(s)
    nell_knuckles.apply(s)
    nell_hand_response.response(s)
    import nell_closure
    nell_closure.apply(s)
    import nell_cut
    nell_cut.apply(s)
    import nell_labial,nell_groom_lod
    nell_labial.install(s)
    nell_groom_lod.install(s)
    import nell_drape
    nell_drape.setup(s)
    import nell_window_light
    nell_window_light.apply(s)
    if suffix=='-Live':
        import nell_attention
        nell_attention.rest(s)
    if suffix=='-Standing':
        import nell_idle_camera,nell_listening
        nell_hand_response.standing(s)
        nell_listening.perform(s)
        nell_idle_camera.install(s)
    t=bpy.data.texts['nell_controls.py']
    t.clear()
    t.write((HERE/'nell_controls.py').read_text())
    wet=bpy.data.texts.get('nell_rain_hair.py') or bpy.data.texts.new('nell_rain_hair.py')
    wet.clear()
    wet.write((HERE/wet.name).read_text())
    bpy.data.texts['Nell | How to pose'].write(
        '\nNight. Facial response and trims share the authored timing. Key the two sides separately. '
        'Waist offset, Rib balance and Back curve shape the connected spine. See Art/Nell-Night.md.\n')
    # Keep the packed sound at its original offset in the dialogue scene.
    if suffix!='-Live':s.render.filepath='//../AliceSlop/Saved/NellRain/'+('full' if suffix else 'take')
    s.frame_set(1)
    save_scene(HERE/('Nell-Night'+suffix+'.blend'))

if __name__=='__main__':
    if '--finish' in sys.argv:finish(bpy.context.scene)
    else:base(bpy.context.scene)

