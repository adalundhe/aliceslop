"""Nell's optional Blender sidebar. Install from Disk, or Run Script in the Text Editor.

Open the 3D Viewport sidebar with N and choose Nell. The sliders edit the rig
directly, so everything continues working if the panel is closed or disabled.
"""

bl_info = {
    "name": "Nell · Performance controls",
    "author": "Saint Orra",
    "version": (1, 0, 0),
    "blender": (5, 3, 0),
    "location": "3D Viewport > Sidebar > Nell",
    "description": "Pose Nell, direct her gaze and key individual groups of controls",
    "category": "Animation",
}

import bpy
from bpy.props import BoolProperty, StringProperty

FACE = "Nell | Face controls"
BODY = "Nell · Performance"
POSTURE = "Nell · Posture"

# The rig owns the channels. These names only define display order.
REGIONS = {
    "Facial response": ("Fine control", "Resting seam", "Brow effort", "Speech effort"),
    "Eye and cheek response": ("Blink squeeze", "Lid resistance", "Lid opening", "Forehead lift", "Outer arch", "Brow draw", "Nasal pull", "Cheek lift", "Smile furrow"),
    "Corner response": ("Corner height", "Corner width", "Corner drift", "Lip elevator", "Lip depressor", "Lip turn", "Cheek tension"),
    "Articulation response": ("Lip projection", "Funnel strength", "Lip compression", "Mouth slant", "Upper lip tuck", "Lower lip tuck", "Lip rotation", "Vowel opening", "Jaw excursion", "Jaw glide", "Jaw effort", "Chin effort", "Nasal flare"),
    "Eyes": ("Blink", "Lower lid", "Lid aperture", "Lid tension", "Blink support", "Gaze lid"),
    "Gaze": ("Look across", "Look up", "Near focus", "Focus tilt"),
    "Brow": ("Brow effort", "Inner brow", "Brow", "Brow tail", "Knit"),
    "Cheeks and nose": ("Cheek", "Cheek air", "Muzzle", "Smile crease", "Nose wrinkle", "Nostrils"),
    "Jaw and chin": ("Jaw open", "Jaw slide", "Jaw tension", "Chin pad"),
    "Lip tissue": ("Vermilion profile", "Upper pad yield", "Lower pad yield", "Lip furrows", "Inner lip moisture"),
    "Lips": ("Lip coverage", "Lip seam taper", "Lip softness", "Upper lip folds", "Lower lip folds", "Lip contact", "Lip pressure", "Lip roll", "Lip bias", "Lip funnel", "Upper tuck", "Lower tuck"),
    "Mouth corners": ("Corner", "Corner softness", "Release", "Spread", "Lift", "Upper curl", "Depressor"),
    "Speech": ("Speech effort", "Round", "Vowel", "Labiodental", "Bilabial support", "Sibilant", "Tongue tip"),
    "Breath and throat": ("Rib expansion", "Throat"),
    "Skin": ("Relief", "Forehead gather", "Bridge gather", "Lid fold", "Cheek roll"),
}
for section in ("Eye and cheek", "Corner", "Articulation"):
    REGIONS[section + " trims"] = tuple("Trim " + k for k in REGIONS[section + " response"])


def target(context):
    objects = context.view_layer.objects
    return next((o for o in objects if o.type == 'EMPTY' and o.get("nell_target")),
                objects.get("Nell · Gaze target"))


def path(name):
    return '["' + bpy.utils.escape_identifier(name) + '"]'


def channels(obj):
    """Return channel names in pairs when the rig has both sides."""
    names = [k for k, v in obj.items() if isinstance(v, float) and not k.startswith('_')]
    remaining = set(names)
    groups = {}

    def include(label, stem):
        if stem in remaining:
            keys = (stem,)
        else:
            keys = tuple(stem+s for s in ('.L', '.R') if stem+s in remaining)
        if keys:
            remaining.difference_update(keys)
            groups.setdefault(label, []).append((stem, keys))

    if obj.name == POSTURE:
        for label,stems in {
            "Stance":("Shift","Yield","Incline","Inhale","Brace","Recovery","Waist offset","Rib balance","Back curve"),
            "Head and neck":("Face turn","Nod","Side bend","Head roll","Chin dip","Upper turn","Neck turn","Neck reach","Neck sway"),
            "Spine tension":("Erector","Multifidus","Flank","Internal oblique","External oblique"),
            "Shoulder girdle":("Sternum","Collar lift","Blade slide","Swing","Elbow give","Hand settle"),
            "Arms":("Shoulder","Reach","Curl","Twist"),
        }.items():
            for stem in stems:include(label,stem)
    elif obj.name=="Nell · Hand effort":
        for stem in ('Fist','Thumb clearance','Thumb wrap','Index curl','Middle curl','Ring curl','Little curl'):
            include('Hand closure',stem)
        for stem in ('Wrist extension','Wrist deviation','Passive follow','Cup','Fan','Oppose','Grip','Uncurl'):
            include('Wrist and hand',stem)
        for finger in ('Index','Middle','Ring','Little'):
            for name in ('FDS','FDP','Intrinsic','Extensor'):
                include(finger+' tendon response',finger+' '+name)
    elif obj.name=="Nell · Fingers":
        for finger in ('Thumb','Index','Middle','Ring','Little'):
            for joint in ('Spread','Base','Middle','Tip'):
                include(finger+' joints',finger+' '+joint)
    elif obj.name=="Nell · Exposure":
        for stem in ("Rain","Coal smoke","Dust specks","Surface oil"):
            include("Exposure",stem)
        for stem in ("Warmth","Flush","Surface relief","Film","Scatter"):
            include("Complexion",stem)
    elif obj.name == FACE:
        for label, stems in REGIONS.items():
            for stem in stems:
                if stem in remaining or stem+'.L' in remaining or stem+'.R' in remaining:
                    include(label, stem)
    else:
        for label, stems in {"Neck and shoulders":("Neck pull","Scapula"),"Arms and legs":("Upper arm","Forearm","Thigh load","Calf load"),"Hair":("Air across","Air lift","Wisp A","Wisp B","Tip A","Tip B")}.items():
            for stem in stems:include(label,stem)
    for key in names:
        if key in remaining:
            stem = key[:-2] if key.endswith(('.L', '.R')) else key
            include("Body" if obj.name == BODY else "Additional controls", stem)
    return groups


def drivers(obj):
    anim = obj.animation_data
    return {fc.data_path for fc in anim.drivers} if anim else set()


def has_action(obj):
    data = obj.animation_data
    return bool(data and (data.action or data.nla_tracks))


class NELL_OT_select(bpy.types.Operator):
    """Select the control in the current view layer"""
    bl_idname = "nell.select_control"
    bl_label = "Select Nell control"
    bl_options = {'UNDO'}

    control: StringProperty()
    frame: BoolProperty(default=False)

    @classmethod
    def poll(cls, context):
        return context.mode in {'OBJECT', 'POSE'}

    @classmethod
    def description(cls, context, props):
        return ("Select and frame " if props.frame else "Select ") + props.control

    def execute(self, context):
        obj = context.view_layer.objects.get(self.control)
        if not obj or obj.hide_select or not obj.visible_get(view_layer=context.view_layer):
            self.report({'WARNING'}, "Make the control visible and selectable first")
            return {'CANCELLED'}
        if context.mode == 'POSE':
            bpy.ops.object.mode_set(mode='OBJECT')
        for selected in context.selected_objects:
            selected.select_set(False)
        context.view_layer.objects.active = obj
        obj.select_set(True)
        if self.frame and context.area and context.area.type == 'VIEW_3D':
            region = next(r for r in context.area.regions if r.type == 'WINDOW')
            with context.temp_override(region=region):
                if bpy.ops.view3d.view_selected.poll():
                    bpy.ops.view3d.view_selected(use_all_regions=False)
        return {'FINISHED'}


class NELL_OT_key(bpy.types.Operator):
    """Insert a key at the playhead for every editable channel in this group"""
    bl_idname = "nell.key_group"
    bl_label = "Key group"
    bl_options = {'UNDO'}

    control: StringProperty()
    group: StringProperty()

    @classmethod
    def description(cls, context, props):
        return "Key " + props.group.lower() + " at the current frame. Driven channels stay linked"

    def execute(self, context):
        obj = context.view_layer.objects.get(self.control)
        if not obj or not obj.is_editable:
            return {'CANCELLED'}
        if obj == target(context) and 'location' not in drivers(obj):
            paths = ['location']
        elif obj.name in (FACE, BODY, POSTURE,"Nell · Exposure","Nell · Fingers","Nell · Hand effort"):
            driven = drivers(obj)
            paths = [path(k) for _, group in channels(obj).get(self.group, [])
                     for k in group if path(k) not in driven]
        else:
            return {'CANCELLED'}
        count = 0
        for data_path in paths:
            try:
                if obj.keyframe_insert(data_path=data_path, group=self.group):
                    count += 1
            except (RuntimeError, TypeError) as error:
                self.report({'WARNING'}, str(error))
        if not count:
            self.report({'WARNING'}, "No editable channels were keyed")
            return {'CANCELLED'}
        self.report({'INFO'}, "Keyed " + self.group.lower())
        return {'FINISHED'}


class NELL_OT_neutral(bpy.types.Operator):
    """Restore facial slider defaults on an unanimated rig. Keep gaze targets and drivers linked"""
    bl_idname = "nell.neutral"
    bl_label = "Neutral face"
    bl_options = {'UNDO'}

    @classmethod
    def poll(cls, context):
        face = context.view_layer.objects.get(FACE)
        if face and has_action(face):
            cls.poll_message_set("Use the unkeyed rig to reset the face")
            return False
        return bool(face and face.is_editable)

    def execute(self, context):
        face = context.view_layer.objects[FACE]
        driven = drivers(face)
        for rows in channels(face).values():
            for _, group in rows:
                for key in group:
                    if path(key) not in driven:
                        face[key] = float(face.id_properties_ui(key).as_dict().get('default', 0.0))
        face.update_tag()
        context.view_layer.update()
        return {'FINISHED'}


def pick(layout, obj, label, icon):
    row = layout.row(align=True)
    row.operator("nell.select_control", text=label, icon=icon).control = obj.name
    link = row.operator("nell.select_control", text="", icon='VIEWZOOM')
    link.control, link.frame = obj.name, True


def key_button(layout, obj, group):
    key = layout.operator("nell.key_group", text="Key " + group.lower(), icon='KEY_HLT')
    key.group, key.control = group, obj.name


def draw_group(layout, obj, label, rows, driven):
    editable = any(path(k) not in driven for _, group in rows for k in group)
    header, panel = layout.panel("nell_" + label.replace(' ', '_'),
                                 default_closed=label not in {"Eyes", "Jaw and chin"})
    header.label(text=label)
    if panel is None:
        return
    panel.enabled = obj.is_editable
    col = panel.column(align=True)
    for stem, keys in rows:
        row = col.row(align=True)
        if len(keys) > 1:
            row = row.split(factor=.34, align=True)
            row.label(text=stem)
            row = row.row(align=True)
        for key in keys:
            slot = row.row(align=True)
            slot.enabled = path(key) not in driven
            slot.prop(obj, path(key), text=key[-1] if len(keys) > 1 else key, slider=True)
    if editable:
        key_button(panel, obj, label)


# Secondary motion uses the same sampled driver as the shot. No frame callbacks
# are installed. Bake again after changing the head, pelvis, shoulders or wind.
def solve_fibres(scene,body,history,wind,drag,response):
    """Damped fibres, root clamps and iterative segment-length constraints.
    Gravity, inertial force from head travel, a local curved rest shape and wind.
    Retain one native curve pose per frame so ordinary playback needs no plugin.
    """
    import numpy as np
    from math import tau
    ob=scene.objects.get('Nell · Free fibres')
    if not ob:return
    keys=ob.data.shape_keys.key_blocks
    rest=keys['Basis']
    n=len(ob.data.splines)
    p=np.empty((len(rest.data),3),dtype='f')
    rest.data.foreach_get('co',p.ravel())
    q0=p.astype(float).reshape(n,-1,3)
    width=q0.shape[1]
    length=np.linalg.norm(np.diff(q0,axis=1),axis=-1,keepdims=True)
    h=scene.render.fps_base/scene.render.fps
    sub=4
    dt=h/sub
    rng=np.random.default_rng(913)
    phase=rng.uniform(0,tau,(n,1,1))
    u=np.linspace(0,1,width)[None,:,None]
    free=np.maximum(0,(u-.09)/.91)**1.33
    inv=np.minimum(1,free*15)
    stiffness=rng.uniform(24.,33.,(n,1,1))*(1.42-.58*free)
    decay=rng.uniform(.32,.6,(n,1,1))*drag
    face=np.array(scene.objects[FACE].matrix_world)
    pose=[np.array(m)@face for m,_,_ in history]
    v=np.zeros_like(q0)
    q=q0.copy()
    def at(m):return q0@m[:3,:3].T+m[:3,3]
    def project():
        for _ in range(3):
            for k in (0,1):
                i=slice(k,-1,2);j=slice(k+1,None,2)
                d=q[:,j]-q[:,i]
                correction=d*(1-length[:,k::2]/np.maximum(1.e-7,np.linalg.norm(d,axis=-1,keepdims=True)))
                correction/=np.maximum(1.e-5,inv[:,i]+inv[:,j])
                q[:,i]+=correction*inv[:,i]
                q[:,j]-=correction*inv[:,j]
            # Face keep-out ellipsoid. Free sections only, keep seated roots.
            center=[.008,0,.014];radii=[.089,.071,.109]
            z=(q-center)/radii
            dist=np.linalg.norm(z,axis=2,keepdims=True)
            q[:]+=z*radii*np.maximum(0,1/np.maximum(dist,.1)-1)*inv
    for frame in range(-9,len(history)):
        i=max(frame,0)
        R=pose[i][:3,:3]
        grav=np.array([0.,0.,-9.81])@R
        acc=(at(pose[i+1])-2*at(pose[i])+at(pose[i-1]))@R/(h*h) if 0<i<len(pose)-1 else 0.
        for j in range(sub):
            t=(frame+j/sub)*h
            flow=wind*(.59+.29*np.sin(t*4.2+u*1.6)+.25*np.sin(9*t+phase-3*u)+.15*np.cos(14*t+2*phase-5*u))
            force=(grav-response*acc+flow*np.array([-6.,15.,1.6]))*free
            # Implicit restoring force. Bending resistance damps kinks in the free tip.
            d=q-q0
            force[:,1:-1]+=2750*(d[:,:-2]-2*d[:,1:-1]+d[:,2:])*inv[:,1:-1]
            v=(v+dt*(force-stiffness**2*d))/(1+dt*2*decay*stiffness+dt**2*stiffness**2)
            before=q.copy()
            q+=v*dt
            project()
            v=(q-before)/dt
        if frame<0:continue
        fr=scene.frame_start+frame
        name='Wind %05d'%fr
        key=keys.get(name) or ob.shape_key_add(name=name,from_mix=False)
        # Resolve residual stretch from the soft contact pass with a pinned
        # root-to-tip projection. Preserve tangent direction at each station.
        tangent=np.diff(q,axis=1)
        tangent*=length/np.maximum(1.e-9,np.linalg.norm(tangent,axis=-1,keepdims=True))
        resolved=q.copy()
        resolved[:,1:]=q0[:,:1]+np.cumsum(tangent,axis=1)
        key.data.foreach_set('co',resolved.astype('f').ravel())
        for f,x in [(fr-1,0.),(fr,1.),(fr+1,0.)]:
            key.value=x
            key.keyframe_insert('value',frame=f)
    print('Free fibres',n,'stations',width,'frames',len(history),flush=True)

def settle_motion(scene,body,wind=.3,drag=1.,response=1.,load=.35,*,bake_hair=True):
    from mathutils import Vector, Matrix, Quaternion
    from math import sin,cos,tau,radians,sqrt
    start,end=scene.frame_start,scene.frame_end
    fps=scene.render.fps/scene.render.fps_base
    bones=body.pose.bones
    up=Vector((0,0,1))
    basis=Matrix.Rotation(radians(34.6),3,'Z')
    old=scene.frame_current
    history=[]
    for frame in range(start,end+1):
        scene.frame_set(frame)
        head=bones['head']
        M=body.matrix_world@head.matrix@head.bone.matrix_local.inverted()
        pelvis=body.matrix_world@bones['pelvis'].head
        chest=body.matrix_world@(bones.get('thoracic.01') or bones['ribs']).tail
        history.append((M.copy(),pelvis.copy(),chest.copy()))
    # Implicit spring integration in seconds. Per group, angular acceleration
    # responds to restoring torque, drag and anchor acceleration.
    states={}
    def spring(tag,u,freq,zeta,acc=0.):
        x,v=states.get(tag,(u,0.))
        w=freq*tau
        dt=1./(6*fps)
        for _ in range(6):
            v=(v+dt*(w*w*(u-x)+acc))/(1+dt*2*drag*zeta*w+dt*dt*w*w)
            x+=v*dt
        states[tag]=(x,v)
        return x
    def orientation(n,rot):
        pb=bones[n];Q=pb.bone.matrix_local.to_quaternion()
        pb.rotation_mode='QUATERNION'
        pb.rotation_quaternion=Q.inverted()@rot@Q
        pb.keyframe_insert('rotation_quaternion',frame=frame,group=n)
    def local(n,x,y,z):
        from mathutils import Euler
        q=basis.to_quaternion()
        orientation(n,q@Euler((x,y,z)).to_quaternion()@q.inverted())
    def put(k,x):
        body[k]=max(-1.,min(1.,float(x)))
        body.keyframe_insert(data_path='["'+k+'"]',frame=frame,group='Secondary response')
    def derivative(i,sample):
        n=len(history)
        if i==0 or i==n-1:return sample(history[i])*0.
        return (sample(history[i+1])+sample(history[i-1])-sample(history[i])*2)*fps*fps
    for i,(M,pelvis,chest) in enumerate(history):
        frame=i+start
        t=i/fps
        tilt=M.to_quaternion()
        e=(basis.transposed()@M.to_3x3()@basis).to_euler()
        def rot(sample):return Vector((basis.transposed()@sample[0].to_3x3()@basis).to_euler())
        angular=derivative(i,rot)
        root=basis.transposed()@derivative(i,lambda h:h[0]@Vector((.04,-.01,1.585)))
        hips=basis.transposed()@derivative(i,lambda h:h[1])
        breeze=wind*(.54+.28*sin(3.3*t+.43)+.19*cos(5.47*t)+.15*sin(8.31*t-.9))
        # Long damped locks, then their more compliant extensions. Each side
        # sees different flow and a different inertia about the turn axis.
        for suffix,j in (('.L',1),('.C',0),('.R',-1)):
            root_y=spring('sweep'+suffix,breeze*.21-e.x*.31,1.68+.15*j,.56,response*(-3.1*root.y-.62*angular.x))
            root_z=spring('turn'+suffix,-.18*e.z,1.57-.12*j,.51,response*(-.87*angular.z-1.7*j*root.x))
            root_x=spring('lift'+suffix,-.31*e.y-.026*breeze,1.53-.13*j,.59,response*(1.9*root.x-.52*angular.y))
            local('locks'+suffix,root_y,root_x,root_z)
            trail=spring('tail'+suffix,root_y+.10*breeze,1.16+.08*j,.57,-.24*response*angular.x)
            twist=spring('twist'+suffix,root_z,1.27-.12*j,.54,-.24*response*angular.z)
            local('ends'+suffix,.86*trail-.67*root_y,.64*root_x,twist-.71*root_z)
            skirt=spring('skirt'+suffix,.021*breeze,1.39-.13*j,.72,-1.8*hips.y)
            local('fold'+suffix,skirt,-.28*skirt,.4*skirt)
            local('hem'+suffix,spring('edge'+suffix,skirt+.025*breeze,.92+.11*j,.63)-.67*skirt,0,.3*skirt)
            if not j:continue
            side=spring('temple'+suffix,.105*breeze-.44*e.x,2.09+.23*j,.43,response*(-4.3*root.y-1.3*angular.z))
            local('temple'+suffix,side,.46*root_x,root_z*.7)
            # Small-angle pendulum, acceleration at the actual earlobe. The
            # ring is pinned. Each drop counter-rotates against skull tilt.
            n='drop'+suffix
            pivot=bones[n].bone.head_local
            a=derivative(i,lambda h:h[0]@pivot)
            omega=sqrt(9.81/.017)
            x=spring('earX'+suffix,0,omega/tau,.23,-a.x/.017)
            y=spring('earY'+suffix,0,omega/tau,.23,-a.y/.017)
            rest=(bones[n].bone.tail_local-pivot).normalized()
            down=tilt.inverted()@Vector((x,y,-1)).normalized()
            orientation(n,rest.rotation_difference(down))
        put('Air across',spring('air',breeze,1.96,.49,-12.*root.y-3.*angular.z))
        put('Air lift',spring('up',.61*breeze,1.67,.4,7.*root.x-2.*angular.y))
        for index,k in enumerate(('Wisp A','Wisp B','Tip A','Tip B')):
            force=(1.7+.21*index)*breeze*sin((7.+index*2.4)*t+.61*index)
            put(k,spring(k,force,2.23+index*.63,.33,response*(-4.*angular.z-11*root.y)))
        for side,j in (('.L',1),('.R',-1)):
            put('Neck pull'+side,spring('neck'+side,max(0.,-.79*j*e.z)+.22*load+.039*abs(angular.z),3.8,.81))
    free=scene.objects.get('Nell · Free fibres')
    if not bake_hair:
        scene.frame_set(old)
        return
    if free and free.get('independent_strands'):
        fibres=bpy.data.texts['nell_fibres.py'].as_module()
        locks=bpy.data.texts['nell_locks.py'].as_module()
        locks.bake(scene,body,wind,drag,response,history)
        fibres.solve_fibres(scene,body,history,wind,drag,response)
    else:
        solve_fibres(scene,body,history,wind,drag,response)
    scene.frame_set(old)

class NELL_OT_drape(bpy.types.Operator):
    """Resimulate the hair for the scene frame range, using the moving rig and the current exposure"""
    bl_idname='nell.drape'
    bl_label='Bake hair dynamics'
    bl_options={'REGISTER','UNDO'}

    def execute(self,context):
        import sys
        from pathlib import Path
        folder=Path(__file__).resolve().parent
        if not (folder/'nell_drape.py').is_file():
            self.report({'ERROR'},'Open with Open Nell Rig.command to load the project hair solver')
            return {'CANCELLED'}
        if str(folder) not in sys.path:sys.path.insert(0,str(folder))
        import nell_drape
        nell_drape.bake(context.scene)
        return {'FINISHED'}


class NELL_OT_settle(bpy.types.Operator):
    """Bake secondary rotations, neck pull, wind and strand channels for the active frame range. Replaces those keys only"""
    bl_idname='nell.settle_motion'
    bl_label='Bake follow-through'
    bl_options={'REGISTER','UNDO'}
    wind: bpy.props.FloatProperty(name='Crosswind',min=-1.,max=1.,default=.30)
    drag: bpy.props.FloatProperty(name='Damping',min=.5,max=2.,default=1.)
    response: bpy.props.FloatProperty(name='Inertia',min=0.,max=1.6,default=1.)
    effort: bpy.props.FloatProperty(name='Neck tension',min=0.,max=1.,default=.35)
    use_rain: BoolProperty(name='Damp hair from Exposure',default=True,
                           description='Use the current Rain setting for the whole groom bake')
    def invoke(self,context,event):return context.window_manager.invoke_props_dialog(self,width=370)
    def draw(self,context):
        self.layout.label(text='Replaces hair, skirt, drops and neck tension keys',icon='INFO')
        for k in ('wind','drag','response','effort'):self.layout.prop(self,k,slider=True)
        if bpy.data.texts.get('nell_rain_hair.py'):
            self.layout.prop(self,'use_rain')
    def execute(self,context):
        body=context.scene.objects[BODY]
        weather=context.scene.objects.get('Nell · Exposure')
        wet=float(weather['Rain']) if weather and self.use_rain else 0.
        draped=context.scene.objects.get('Nell · Free fibres',{}).get('Drape guides')
        settle_motion(context.scene,body,self.wind,self.drag,self.response,self.effort,bake_hair=not draped)
        if draped:
            return bpy.ops.nell.drape()
        module=bpy.data.texts.get('nell_rain_hair.py')
        if module and weather:
            if wet:module.as_module().apply(context.scene,wet)
            context.scene.objects['Nell · Free fibres']['Wet groom']=wet
        return {'FINISHED'}

class NELL_PT_performance(bpy.types.Panel):
    bl_label = "Performance"
    bl_idname = "NELL_PT_performance"
    bl_space_type = 'VIEW_3D'
    bl_region_type = 'UI'
    bl_category = "Nell"

    def draw(self, context):
        layout = self.layout
        objects = context.view_layer.objects
        face, body, aim = objects.get(FACE), objects.get(BODY), target(context)
        if not face:
            layout.label(text="Open Nell’s rig to begin", icon='INFO')
            return
        pick(layout, face, "Face controls", 'OUTLINER_OB_ARMATURE')
        if body:
            pick(layout, body, "Body armature", 'ARMATURE_DATA')
            if context.active_object == body and context.mode in {'OBJECT', 'POSE'}:
                mode = 'OBJECT' if context.mode == 'POSE' else 'POSE'
                layout.operator("object.mode_set", text="Leave pose mode" if mode == 'OBJECT'
                                else "Pose body", icon='BONE_DATA').mode = mode
        if body and "drop.L" in body.pose.bones:
            layout.operator("nell.settle_motion", icon="PHYSICS")
        groom=objects.get("Nell · Free fibres")
        if groom and objects.get("Nell · Exposure") and groom.get('independent_strands'):
            title,group=layout.panel('NELL_PT_drape',default_closed=True)
            title.label(text='Hair dynamics')
            if group:
                for label in ('Tie tension','Air speed','Fibre drag','Curl memory','Hair gauge','Wet mass scale','Gravity scale'):
                    if label in groom:
                        group.prop(groom,path(label),text=label,slider=True)
                group.operator("nell.drape",icon='PHYSICS')
        if objects.get(POSTURE):pick(layout,objects[POSTURE],"Posture",'EMPTY_AXIS')
        if aim:
            pick(layout, aim, "Gaze target", 'PIVOT_CURSOR')
            gaze = layout.column(align=True)
            gaze.enabled = aim.is_editable and 'location' not in drivers(aim)
            gaze.row(align=True).prop(aim, "location", text="")
            key_button(gaze, aim, "Gaze target")
        if not has_action(face):
            layout.operator("nell.neutral", icon='LOOP_BACK')
        elif context.scene.tool_settings.use_keyframe_insert_auto:
            layout.label(text="Auto Keying is on", icon='REC')
        layout.separator()
        layout.label(text="L and R follow Nell’s sides")
        for obj in (face,objects.get(POSTURE),objects.get("Nell · Hand effort"),objects.get("Nell · Fingers"),body,objects.get("Nell · Exposure")):
            if obj:
                driven = drivers(obj)
                for label, rows in channels(obj).items():
                    draw_group(layout, obj, label, rows, driven)


CLASSES = (NELL_OT_drape, NELL_OT_settle, NELL_OT_select, NELL_OT_key, NELL_OT_neutral, NELL_PT_performance)


def register():
    for cls in CLASSES:
        bpy.utils.register_class(cls)


def unregister():
    for cls in reversed(CLASSES):
        bpy.utils.unregister_class(cls)


if __name__ == "__main__":
    register()
