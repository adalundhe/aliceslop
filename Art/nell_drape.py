"""Bake world-space hair dynamics into Nell's native Blender keys."""
from pathlib import Path
import sys
import subprocess
import tempfile
import numpy as np
import bpy
from types import SimpleNamespace

HAIR='Nell · Free fibres'
MESH=('head · Chestnut','head · Chestnut.001')
RIG='Nell · Performance'
REF='Nell | Face controls'
TAGS=['back','front','temple','arch','twist','crown','free']
PREFIX='Drape · '
BONES=('head','thoracic.01','upper_arm.L','upper_arm.R','ribs')
# Local centres and half-extents in millimetres. Calibrated against sections
# through the deformed head, high collar, bodice, back and both puff sleeves.
VOLUMES=[
    (0,(-5,0,23),(91,77,98)),
    (0,(39,0,-12),(53,63,66)),
    (0,(52,0,-51),(37,44,36)),
    (0,(-17,-74,-6),(28,14,36)),(0,(-17,74,-6),(28,14,36)),
    (1,(-15,0,94),(61,65,58)),
    (1,(-2,0,28),(87,153,58)),
    (1,(1,1,-50),(104,137,122)),
    (4,(2,0,67),(112,129,152)),
    (2,(3,1,-19),(79,78,87)),(3,(1,-3,-19),(79,78,87)),
    (2,(-9,24,-78),(68,69,88)),(3,(-14,-28,-78),(77,73,90)),
    # Lower sleeves. The two upper-arm rest frames differ with the bent arm.
    (2,(-4,48,-187),(50,51,84)),(3,(-63,-125,-187),(65,72,95)),
]
DEFAULTS={'Air speed':0.,'Fibre drag':1.,'Curl memory':.84,'Hair gauge':1.,
          'Wet mass scale':1.,'Gravity scale':1.}

def setup(s):
    hair=s.objects[HAIR]
    for name,(lo,hi,msg) in {
        'Air speed':(-2.,2.,'Ambient crosswind in m/s. Zero gives still air.'),
        'Fibre drag':(.3,2.5,'Resistance to relative air motion and internal slip'),
        'Curl memory':(.25,2.4,'Resistance to changing the resting bend'),
        'Hair gauge':(.5,1.6,'Dry diameter multiplier for mass, flex and drag'),
        'Wet mass scale':(.6,2.,'Mass multiplier in addition to rain uptake'),
        'Gravity scale':(0.,1.6,'Multiplier on the Blender scene gravity vector'),
    }.items():
        if name not in hair:hair[name]=DEFAULTS[name]
        hair.id_properties_ui(name).update(min=lo,max=hi,description=msg)
    return hair

def sample(s,body,hair):
    frames=range(s.frame_start,s.frame_end+1)
    face=s.objects[REF]
    poses=[]
    for f in frames:
        s.frame_set(f)
        pose=[np.array(hair.matrix_world)]
        for bone in BONES[1:]:
            p=body.pose.bones[bone]
            m=body.matrix_world@p.matrix@p.bone.matrix_local.inverted()@face.matrix_world
            m.translation=body.matrix_world@p.head
            pose.append(np.asarray(m))
        poses.append(pose)
    return np.array(poses)[:,:,:3,:].transpose(0,1,3,2).copy()

def guides(s,hair):
    import nell_lock_guides as guide
    face=s.objects[REF]
    groups=[guide.extract(s.objects[n],face) for n in MESH]
    block=hair.data.shape_keys.key_blocks['Basis']
    curves=np.empty((len(block.data),3),'f')
    block.data.foreach_get('co',curves.ravel())
    curves=curves.reshape(len(hair.data.splines),-1,3).astype(float)
    free=[]
    for line,spline in zip(curves,hair.data.splines):
        width=np.asarray([p.radius for p in spline.points])*hair.data.bevel_depth
        # Preserve the combed sweep across the forehead. Let detached wisps
        # bend earlier than hairs lying flat against the brow.
        release=np.flatnonzero(line[:,2]<.034)
        pin=max(2,min(len(line)-3,int(release[0]) if len(release) else len(line)-3))
        free.append(SimpleNamespace(tag='free',centres=line,radii=width,pin=pin,tip_pin=0))
    return groups,free

def solve(s,hair,allguides,poses,exe,wet):
    dt=s.render.fps_base/s.render.fps
    g=np.asarray(s.gravity) if s.use_gravity else np.zeros(3)
    data=[[len(allguides),len(poses),max(4,int(np.ceil(dt*120))),dt,wet,
           *[hair[k] for k in DEFAULTS],*g,len(BONES),len(VOLUMES)]]
    for b,o,r in VOLUMES:data.append([b,*np.multiply(.001,o),*np.multiply(.001,r)])
    data.append(poses.ravel())
    for guide in allguides:
        data.extend(([len(guide.centres),guide.pin,guide.tip_pin,TAGS.index(guide.tag)],
            np.column_stack((guide.centres,guide.radii)).ravel()))
    packet=np.concatenate(data).astype('d')
    raw=subprocess.run([str(exe)],input=packet.tobytes(),stdout=subprocess.PIPE,check=True)
    motion=np.frombuffer(raw.stdout,dtype='d').reshape(len(poses),-1,3)
    offsets=np.cumsum([len(k.centres) for k in allguides])
    if offsets[-1]!=motion.shape[1]:raise ValueError('Guide sample count')
    return np.split(motion,offsets[:-1],axis=1)

def document(groups,poses,tracks):
    pos=0
    for section in groups:
        end=pos+len(section)
        for key in TAGS:
            ids=[j for j,a in enumerate(section) if a.tag==key]
            if not ids:continue
            tips=np.stack([tracks[pos+j][:,-1] for j in ids],axis=1)
            roots=np.stack([tracks[pos+j][:,section[j].pin-1] for j in ids],axis=1)
            def length(v):return np.linalg.norm(v,axis=-1)*1000
            delta=length(tips-tips[:1]).max(0)
            velocity=length(np.diff(tips,axis=0)) if len(tips)>1 else [0.]
            disp=(tips-roots)@poses[:,0,:3]
            print('Guide',key,len(ids),'median/95 excursion mm',np.percentile(delta,[50,95]).round(2),
                'step 99/peak',np.percentile(velocity,[99,100]).round(2),
                'start fall xyz',np.median(disp[0]*1000,axis=0).round(1),flush=True)
        pos=end

def normalized(a):
    return a/np.maximum(1e-9,np.linalg.norm(a,axis=-1,keepdims=True))

def station_pose(g,track):
    # Minimal rotation between centreline tangents. Transport every strand and
    # every split normal rim around that pivot without flattening the section.
    rest=g.centres
    t=normalized(np.gradient(rest,axis=0))
    d=normalized(np.gradient(track,axis=1))
    axis=np.cross(t,d)
    ident=np.eye(3)
    x,y,z=axis.transpose(2,0,1)
    skew=np.zeros((*x.shape,3,3))
    skew[:,:,0,1]=-z;skew[:,:,0,2]=y
    skew[:,:,1,0]=z;skew[:,:,1,2]=-x
    skew[:,:,2,0]=-y;skew[:,:,2,1]=x
    cosine=(t*d).sum(-1)
    rot=skew+skew@skew/np.maximum(1e-6,1+cosine)[:,:,None,None]
    delta=np.concatenate((track-rest,rot.reshape(*x.shape,9)),axis=-1)
    delta[:,:g.pin]=0.
    if g.tip_pin:delta[:,-g.tip_pin:]=0.
    return delta.astype('f')

def mesh_bake(s,obj,group,motion):
    blocks=obj.data.shape_keys.key_blocks
    for k in reversed(list(blocks)):
        if k.name.startswith(PREFIX):obj.shape_key_remove(k)
    base=np.empty((len(obj.data.vertices),3),'f')
    blocks[0].data.foreach_get('co',base.ravel())
    ids=np.concatenate([g.ids for g in group])
    offsets=np.concatenate([g.offsets for g in group]).astype('f')
    sizes=np.array([len(g.centres) for g in group])
    rings=np.concatenate([g.rings+off for off,g in zip(np.cumsum(sizes)-sizes,group)])
    changes=np.concatenate([station_pose(g,tr) for g,tr in zip(group,motion)],axis=1)
    # Compress the full solve in time. This keeps the native .blend editable
    # without storing 192 copies of a 416k-vertex mesh.
    samples=len(motion[0])
    local=np.array(obj.matrix_world.inverted()@s.objects[REF].matrix_world)[:3,:3]
    def key(name,delta):
        b=blocks.get(name) or obj.shape_key_add(name=name,from_mix=False)
        out=base.copy()
        displ=delta[rings]
        out[ids]+=(displ[:,:3]+np.einsum('ijk,ik->ij',displ[:,3:].reshape(-1,3,3),offsets))@local.T
        b.data.foreach_set('co',out.ravel())
        return b
    mean=changes.mean(0)
    key(PREFIX+'rest',mean).value=1.
    changes-=mean
    weighted=changes.copy()
    weighted[:,:,3:]*=.008
    flat=weighted.reshape(samples,-1)
    values,vec=np.linalg.eigh(flat@flat.T)
    values,vec=values[::-1],vec[:,::-1]
    n=int(np.clip(np.searchsorted(np.cumsum(values),values.sum()*.99997)+1,4,26))
    amps=vec[:,:n]/np.maximum(np.abs(vec[:,:n]).max(axis=0),1.e-9)
    modes=(amps.T@changes.reshape(samples,-1))/np.sum(amps*amps,axis=0)[:,None]
    mse=np.mean((amps@modes-changes.reshape(samples,-1)).reshape(samples,-1,12)[:,:,:3]**2)
    print(obj.name,'guide keys',n,'station RMS in mm',np.sqrt(3*mse)*1000,flush=True)
    for j,mode in enumerate(modes):
        k=key(PREFIX+'bend %02d'%(j+1),mode.reshape(-1,12))
        k.slider_min=-1.05;k.slider_max=1.05
        for i,value in enumerate(amps[:,j]):
            k.value=float(value)
            k.keyframe_insert('value',frame=s.frame_start+i,group='Lock deformation')
    obj.data.update_tag()

def release_hinges(body):
    # Keep the old hinges editable as offsets. Their original take would
    # otherwise apply inertia a second time on top of the baked dynamics.
    ad=body.animation_data
    tracks=[]
    if ad and ad.action and ad.action_slot:
        for layer in ad.action.layers:
            for strip in layer.strips:
                bag=strip.channelbag(ad.action_slot)
                if bag:tracks.extend(bag.fcurves)
    clear=set()
    for b in body.pose.bones:
        if b.name.startswith(('locks.','temple.','ends.')):
            clear.add(b.path_from_id('rotation_quaternion'))
            b.rotation_quaternion=(1.,0.,0.,0.)
    for prop in ['Air across','Air lift','Wisp A','Wisp B','Tip A','Tip B']:
        clear.add('["'+prop+'"]')
        body[prop]=0.
    for f in tracks:
        if f.data_path in clear:f.mute=True
    body.update_tag()

def free_bake(s,hair,free,motion,wet):
    import nell_rain_hair as weather
    rest=np.stack([g.centres for g in free])
    rad=np.stack([g.radii for g in free])
    lengths=weather.norm(np.diff(rest,axis=1))
    arc=np.pad(np.cumsum(lengths[...,0],axis=1),((0,0),(1,0)))
    pin=np.array([g.pin for g in free])
    release=np.clip((np.arange(28)-pin[:,None]+1)/5,0.,1.)
    frames=range(s.frame_start,s.frame_end+1)
    blocks=hair.data.shape_keys.key_blocks
    keys=[blocks.get('Wind %05d'%f) or hair.shape_key_add(name='Wind %05d'%f,from_mix=False) for f in frames]
    # Derive the cheek broad phase from the new drape, not the previous shot.
    for f,tr,key in zip(frames,np.stack(motion,axis=1),keys):
        key.data.foreach_set('co',tr.astype('f').ravel())
        for t,v in ((f-1,0.),(f,1.),(f+1,0.)):
            key.value=v
            key.keyframe_insert('value',frame=t)
    ad=hair.data.shape_keys.animation_data
    for c in ad.action.layers[0].strips[0].channelbag(ad.action_slot).fcurves:
        for k in c.keyframe_points:k.interpolation='LINEAR'
    s.frame_set(s.frame_start)
    surface=weather.collision_patch(s,hair,keys)
    family=weather.family_contacts(rest,arc)
    water=wet*np.clip(.5+.5*arc/.14,0.,1.)
    dt=s.render.fps_base/s.render.fps
    total=0
    peak=0.
    for i,(f,key) in enumerate(zip(frames,keys)):
        s.frame_set(f)
        p=weather.read(key)
        correction=family(p,rad,water,dt if i else 1.)
        # Wet neighbours pull laterally, leaving the root tangent alone.
        trial=p+correction*(.47*release*water)[...,None]
        q,hits=weather.contact(trial,rest,lengths,surface(),arc)
        q=q.astype('f')
        total+=hits
        peak=max(peak,abs(weather.norm(np.diff(q,axis=1))-lengths).max()*1000)
        key.data.foreach_set('co',q.ravel())
        if i%48==0:print('Contact frame',f,flush=True)
    hair['Wet groom']=wet
    hair.data.update_tag()
    print('Contact projections',total,'peak fibre stretch mm',peak,flush=True)
    assert peak<.00025

def install(s,groups,free,tracks,wet):
    import nell_drape_cloth
    hair=setup(s)
    release_hinges(s.objects[RIG])
    free_bake(s,hair,free,tracks[-len(free):],wet)
    nell_drape_cloth.correct(s)
    pos=0
    for name,group in zip(MESH,groups):
        mesh_bake(s,s.objects[name],group,tracks[pos:pos+len(group)])
        pos+=len(group)
    hair['Drape guides']=pos
    hair['Gravity at bake']=tuple(s.gravity)
    s.frame_set(s.frame_start)

def bake(s):
    old=s.frame_current
    hair=setup(s)
    groups,free=guides(s,hair)
    poses=sample(s,s.objects[RIG],hair)
    wet=float(s.objects['Nell · Exposure']['Rain'])
    with tempfile.TemporaryDirectory(prefix='nell-rod-') as temp:
        exe=Path(temp)/'drape'
        subprocess.run(['clang++','-std=c++17','-O3',str(Path(__file__).with_suffix('.cpp')),'-o',str(exe)],check=True)
        tracks=solve(s,hair,sum(groups,[])+free,poses,exe,wet)
    document(groups+[free],poses,tracks)
    install(s,groups,free,tracks,wet)
    s.frame_set(old)
