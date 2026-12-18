"""Direct the lookout. Existing dialogue assets never receive a playback handler."""
from pathlib import Path
import bpy,sys,math
import numpy as np
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
from humanoid_attention import Watch, EDGES
from nell_controls import FACE,POSTURE,path
from nell_hand_response import INPUT
from nell_spine import pose_tracks
from nell_support import _write

AIM='Nell · Gaze target'
DIRECTOR='Nell · Attention'
POINTS={'Arch':((2.48,1.48,1.477),1.),'Stair':((2.77,2.85,1.788),1.),
        'Rail':((1.51,1.192,1.29),.7),'Door':((3.23,1.188,1.558),.5)}
SOURCE='Sight · '

def install(s):
    if DIRECTOR in s.objects:return
    def make(name):
        o=bpy.data.objects.new(name,None)
        s.collection.objects.link(o)
        o.empty_display_type='CIRCLE'
        o.empty_display_size=.04
        o.hide_render=True
        return o
    ctrl=make(DIRECTOR)
    for name,(pos,priority) in POINTS.items():
        o=make(SOURCE+name)
        o.location=pos
        o['Priority']=priority
        o.id_properties_ui('Priority').update(min=0.,max=3.,default=priority)
    for k,v,lo,hi in [('Seed',16,0,999999),('Dwell',.86,.45,3.),('Stay',.46,0.,1.),
                      ('Cue threshold',.52,0.,1.),('Resting intent',1.,0.,1.4),
                      ('Reaction',1.,0.,1.4),('Head follow',1.,0.,1.3)]:
        ctrl[k]=v
        ctrl.id_properties_ui(k).update(min=lo,max=hi,default=v)
    ctrl['Mode']='Live' if not s.objects.get('Nell · Recovery record') else 'Take'
    ctrl['State']='Watch'
    ctrl['Watching']='Arch'
    bpy.context.view_layer.update()

def create(s):
    c=s.objects[DIRECTOR]
    points={k:(tuple(s.objects[SOURCE+k].location),s.objects[SOURCE+k]['Priority']) for k in POINTS}
    return Watch(c['Seed'],points,c['Dwell'],c['Stay'],c['Cue threshold'])

def pose(graph,t,c,breath=0.):
    q=graph.sample(t)
    base=c['Resting intent']
    gain=c['Reaction']
    head=c['Head follow']
    surprise,focus,listen,second,relax,cheek=[gain*q[k] for k in ('notice','Inspect','Listen','Recheck','release','cheek')]
    intent=gain*q['Locate']
    listen+=.28*second
    side=q['asym']
    effort=focus+.47*listen+.53*second
    # A slightly weighted lower lid, one brow held and a quiet difference
    # between the corners keep intent visible during an uninterrupted hold.
    f={'Jaw open':.061+.023*breath+.128*surprise+.062*intent-.037*relax,
       'Lip contact':.24+.16*base+.43*relax-.34*surprise-.153*intent-.093*breath,
       'Lip pressure':.043+.045*base+.067*relax,'Lip bias':-.054*base+.07*side*focus,
       'Jaw tension':.108*base+.102*listen+.084*relax,'Chin pad':.053*base+.124*relax,
       'Throat':.047+.068*breath+.075*relax,'Nostrils':.077+.104*breath+.14*surprise,
       'Brow effort':.415}
    for sign,z in [(1,'.L'),(-1,'.R')]:
        j=sign*side
        f.update({'Blink'+z:graph.blink(t,.0029*sign),
             'Blink support'+z:graph.blink(t,.038+.002*sign),
             'Lower lid'+z:min(1.,graph.blink(t,.016+.003*sign)+(.034+.01*sign)*base+.063*effort+.018*cheek),
             'Lid aperture'+z:(-.032+.052*sign)*base+.249*surprise+.125*intent-.197*focus-.115*listen+.089*second,
             'Lid tension'+z:(.26-.054*sign)*base+.41*focus+.205*listen+.12*cheek,
             'Inner brow'+z:(.19+.15*sign)*base+(.282+.10*j)*surprise+.178*listen-.126*focus+.117*second,
             'Brow'+z:(-.071+.088*sign)*base+.158*surprise-(.151+.066*j)*focus+.068*second,
             'Brow tail'+z:(.038+.128*sign)*base+.164*j*listen-.119*cheek+.144*intent,
             'Knit'+z:(.30-.11*sign)*base+.311*focus+.127*listen+.088*second,
             'Cheek'+z:(.16-.079*sign)*base+.147*focus+.109*cheek+.057*relax,
             'Corner'+z:(.006-.17*sign)*base+.142*j*listen-.085*intent+.083*relax,
             'Depressor'+z:.039*base+.054*intent+.077*surprise,
             'Lift'+z:.075*intent+.092*surprise,
             'Spread'+z:.047*base+.063*effort,
             'Muzzle'+z:.054*base+.051*listen})
    p={'Face turn':.025+head*q['yaw'],'Side bend':-.034+head*(.104*side*listen-.071*focus+.059*second),
       'Nod':-.321-.042*breath+head*q['tilt'],'Chin dip':.032*base+.057*effort-.063*intent,
       'Neck sway':.037*head*side*listen,'Head roll':-.315+.082*side*head*effort}
    h={'Grip.L':.067+.096*cheek+.065*listen+.027*breath,'Cup.L':.084+.134*focus+.067*second,
       'Oppose.L':.071+.078*listen,'Ring FDS.L':.051+.055*cheek}
    return {FACE:f,POSTURE:p,INPUT:h,AIM:q['aim']}

def rest(s):
    install(s)
    c=s.objects[DIRECTOR]
    assert c['Mode']=='Live'
    data=pose(create(s),0.,c)
    for name,values in data.items():
        ob=s.objects[name]
        if name==AIM:ob.location=values
        elif name==FACE:
            for k,v in values.items():
                ob[k]=float(v)
                ob.id_properties_ui(k).update(default=float(v))
        ob.update_tag()
    bpy.context.view_layer.update()

def bake(s):
    ctrl=s.objects[DIRECTOR]
    if ctrl['Mode']!='Take':raise ValueError('Use the Watch scene to generate a keyed take')
    graph=create(s)
    fps=s.render.fps/s.render.fps_base
    first,last=s.frame_start,s.frame_end
    if last<=first:raise ValueError('Use a take of at least two frames.')
    frames=range(first,last+1)
    record=s.objects['Nell · Recovery record']
    vol=next(fc for fc in pose_tracks(record) if fc.data_path==path('Expansion'))
    cues={m.frame:m.name[4:] for m in s.timeline_markers if m.name.startswith('Cue ') and m.name[4:] in POINTS}
    rows=[]
    for fr in frames:
        t=(fr-first)/fps
        graph.advance(t,(cues[fr],1.) if fr in cues else None)
        rows.append(pose(graph,t,ctrl,vol.evaluate(fr)))
    for name,row in rows[0].items():
        obj=s.objects[name]
        # Preserve all previous hand edits in an independent action.
        previous=obj.animation_data.action
        previous.use_fake_user=True
        obj.animation_data.action=previous.copy()
        obj.animation_data.action.name='Watch %s · %s'%(ctrl['Seed'],name)
        curves=pose_tracks(obj)
        for k in (range(3) if name==AIM else row.keys()):
            p='location' if name==AIM else path(k)
            idx=k if name==AIM else 0
            fc=next((a for a in curves if a.data_path==p and a.array_index==idx),None)
            if fc is None:
                for fr in frames:obj.keyframe_insert(data_path=p,frame=fr,group='Attention')
                fc=next(a for a in curves if a.data_path==p and a.array_index==idx)
            if len(fc.keyframe_points)!=len(rows) or any(pt.co.x!=fr for pt,fr in zip(fc.keyframe_points,frames)):
                # Only resample the generated channel on the new action.
                fc.keyframe_points.clear()
                fc.keyframe_points.add(len(rows))
                for pt,fr in zip(fc.keyframe_points,frames):pt.co=(fr,0.)
            _write([fc],np.array([[r[name][k]] for r in rows]))
        obj.update_tag()
    for m in list(s.timeline_markers):
        if m.name in {state+' · '+target for state in EDGES for target in POINTS}:
            s.timeline_markers.remove(m)
    for e in graph.events:
        s.timeline_markers.new(e.state+' · '+e.target,frame=first+round(e.time*fps))
    print('Attention decisions',graph.decisions,'blink onsets',graph.blinks,flush=True)
    s.frame_set(first)
    return graph

def build(s):
    import nell_rain,nell_idle_camera
    install(s)
    s.frame_end=289
    s.timeline_markers.clear()  # retire the inherited Standing cue sheet once
    bake(s)
    s.camera=s.objects['A breath at the station']
    nell_idle_camera.lightpath(s,True)
    s.render.filepath='//../AliceSlop/Saved/NellRain/watch'
    bpy.data.texts['Nell | How to pose'].write('\nWatch. Open Nell Rig.command --watch to access the attention graph. Save a copy before directing another take.\n')
    nell_rain.save_scene(HERE/'Nell-Night-Watch.blend')

if __name__=='__main__' and '--build' in sys.argv:build(bpy.context.scene)

# Optional sidebar. The live preview is explicitly armed, never enabled on load.
# It writes only unkeyed inputs, restoring the artist's pose when stopped.
_active={}

def playing(s):
    return bool(_active) and _active.get('scene')==s.as_pointer()

def _write_pose(s,data):
    for name,vals in data.items():
        ob=s.objects[name]
        if name==AIM:ob.location=vals
        else:
            for k,v in vals.items():ob[k]=float(v)
        ob.update_tag()

def stop(s):
    if tick in bpy.app.handlers.frame_change_pre:bpy.app.handlers.frame_change_pre.remove(tick)
    if playing(s):
        _write_pose(s,_active['saved'])
        c=s.objects[DIRECTOR]
        c['State'],c['Watching']='Watch','Arch'
    _active.clear()

def tick(s,*args):
    if not playing(s):return
    g=_active['graph']
    c=s.objects[DIRECTOR]
    cur=s.frame_current
    # Continue across the preview range seam. No transition is tied to a frame.
    diff=cur-_active['frame']
    if diff<0:diff=1
    _active['frame']=cur
    t=g.time+diff*s.render.fps_base/s.render.fps
    g.hold=c['Dwell']
    g.still=c['Stay']
    g.threshold=c['Cue threshold']
    for k in POINTS:
        o=s.objects[SOURCE+k]
        g.choices[k]=(tuple(o.location),o['Priority'])
    g.advance(t,_active.pop('cue',None))
    g.discard_history()
    current=g.events[-1]
    c['State']=current.state
    c['Watching']=current.target
    # The eyes can stay on one point across several breaths.
    air=.32-.24*math.cos(1.49*t+.12*math.sin(.74*t))-.065*math.cos(2.98*t)
    data=pose(g,t,c,air)
    data[POSTURE]['Inhale']=air
    _write_pose(s,data)

def start(s):
    if _active:raise ValueError('Stop the running preview first')
    g=create(s)
    data=pose(g,0.,s.objects[DIRECTOR])
    data[POSTURE]['Inhale']=0.
    saved={}
    for name,row in data.items():
        ob=s.objects[name]
        if ob.animation_data and ob.animation_data.action:
            raise ValueError('Use the unkeyed Live scene or direct a separate Watch take.')
        saved[name]=tuple(ob.location) if name==AIM else {k:ob[k] for k in row}
    _active.update(graph=g,frame=s.frame_current,scene=s.as_pointer(),saved=saved)
    tick(s)
    bpy.app.handlers.frame_change_pre.append(tick)

class NELL_OT_listen(bpy.types.Operator):
    bl_idname='nell.listen'
    bl_label='Direct attention'
    bl_options={'UNDO'}
    mode:bpy.props.StringProperty()
    def execute(self,context):
        s=context.scene
        c=s.objects[DIRECTOR]
        try:
            if self.mode=='PREVIEW':
                if playing(s):stop(s)
                else:start(s)
            elif self.mode=='REST':
                if playing(s):stop(s)
                rest(s)
            elif self.mode in POINTS:
                if playing(s):_active['cue']=(self.mode,1.)
                else:s.timeline_markers.new('Cue '+self.mode,frame=s.frame_current)
            elif self.mode in ('AGAIN','BAKE'):
                if self.mode=='AGAIN':c['Seed']=(c['Seed']+1)%1000000
                previous=s.frame_current
                graph=bake(s)
                s.frame_set(previous)
                self.report({'INFO'},'Seed %d · %d decisions. Earlier actions retained.'%(c['Seed'],len(graph.decisions)))
        except ValueError as exc:
            self.report({'ERROR'},str(exc))
            return {'CANCELLED'}
        context.view_layer.update()
        return {'FINISHED'}

class NELL_PT_attention(bpy.types.Panel):
    bl_idname='NELL_PT_attention'
    bl_label='Attention'
    bl_space_type='VIEW_3D'
    bl_region_type='UI'
    bl_category='Nell'
    bl_order=0
    @classmethod
    def poll(cls,ctx):
        return bool(ctx.scene.objects.get(DIRECTOR))
    def draw(self,ctx):
        s=ctx.scene
        c=s.objects[DIRECTOR]
        live=c['Mode']=='Live'
        L=self.layout
        def button(box,mode,text):
            box.operator('nell.listen',text=text).mode=mode
        if live:
            button(L,'PREVIEW','Stop and restore pose' if playing(s) else 'Start live attention')
            if playing(s):L.label(text=c['State']+' · '+c['Watching']+'   |   Play timeline')
            else:button(L,'REST','Apply resting intent')
        else:
            button(L,'BAKE','Generate from this seed')
            button(L,'AGAIN','Try next seed')
            L.label(text='Prior actions retained in this file')
        for k in ('Resting intent','Reaction','Head follow','Dwell','Stay','Cue threshold','Seed'):
            L.prop(c,path(k),text=k,slider=k!='Seed')
        head,box=L.panel('nell_sights',default_closed=True)
        head.label(text='Sight lines and cues')
        if box is not None:
            for name in POINTS:
                target=s.objects[SOURCE+name]
                box.label(text=name)
                box.prop(target,'location',text='')
                box.prop(target,path('Priority'),text='Priority')
                if not live or playing(s):
                    button(box,name,('Look toward ' if live else 'Mark cue for ')+name.lower())

def register():
    bpy.utils.register_class(NELL_OT_listen)
    bpy.utils.register_class(NELL_PT_attention)

def unregister():
    if _active:stop(bpy.context.scene)
    bpy.utils.unregister_class(NELL_PT_attention)
    bpy.utils.unregister_class(NELL_OT_listen)

if __name__=='__main__' and '--build' not in sys.argv:register()
