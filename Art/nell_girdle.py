"""Add a rotating scapular carrier, chest support and separate arm responses.

Can be baked for a new shot with bake(scene, loop_from=None). Inputs are
thorax movement, breath, bracing and focus in the existing native controls.
Output channels are editable. No playback callbacks.
"""
from pathlib import Path
import sys
import bpy
import numpy as np
from mathutils import Matrix,Vector
ART=Path(__file__).resolve().parent
sys.path.insert(0,str(ART))
from nell_spine import ROT,BASIS,SIDES,helper,angles,pose_tracks
from nell_controls import BODY,FACE,POSTURE
from nell_support import _read,_write
from nell_admission_fit import control
from nell_tissue import ramp

CONTROLS={
    'Collar lift':'Lift the clavicle over the chest, preserving the hanging arm.',
    'Blade slide':'Roll the shoulder around the ribs, advancing the socket.',
    'Swing':'Carry the upper arm slightly ahead or behind its support.',
    'Elbow give':'Flex or release the elbow against the weight of the forearm.',
    'Hand settle':'Let the wrist finish the movement, keeping the fingers together.',
}


def scaffold(s,b):
    view=bpy.context.view_layer
    bpy.ops.object.select_all(action='DESELECT')
    view.objects.active=b
    b.hide_set(False)
    b.select_set(True)
    preserve={n.name:np.array(n.matrix_local) for n in b.data.bones}
    bpy.ops.object.mode_set(mode='EDIT')
    edit=b.data.edit_bones
    for sign,suffix in SIDES:
        ac=edit['clavicle'+suffix]
        arm=edit['upper_arm'+suffix]
        arm.use_connect=False
        blade=edit.new('scapula'+suffix)
        blade.parent=ac
        blade.head=ac.head+BASIS@Vector((-.063,sign*.074,-.055))
        blade.tail=arm.head
        blade.align_roll(BASIS@Vector((0,0,1)))
        blade.use_connect=False
        blade.head_radius=blade.tail_radius=.009
        b.data.collections['Arms'].assign(blade)
        arm.parent=blade
        arm.use_connect=True
    bpy.ops.object.mode_set(mode='OBJECT')
    assert max(abs(np.array(b.data.bones[n].matrix_local)-m).max() for n,m in preserve.items())<1.e-5
    b.select_set(False)
    view.objects.active=s.objects[POSTURE]
    view.update()
    for sign,suffix in SIDES:
        for ob in s.objects:
            if ob.type!='MESH' or not ob.name.startswith('arm'+suffix[-1]+' · '):continue
            src=ob.vertex_groups.get('clavicle'+suffix)
            if not src:continue
            a=ob.vertex_groups.new(name='scapula'+suffix)
            # Carry proximal cloth on both the clavicle and scapular socket.
            samples={}
            for v in ob.data.vertices:
                for group in v.groups:
                    if group.group==src.index and group.weight>0:
                        samples.setdefault(group.weight,[]).append(v.index)
            for value,ids in samples.items():
                src.add(ids,.25*value,'REPLACE')
                a.add(ids,.75*value,'REPLACE')


def linear_map(curve):
    """Move identity keys outside the working range to avoid a snap near zero."""
    points=curve.keyframe_points
    if len(points)!=2 or curve.modifiers:return
    assert all(abs(k.co.x-k.co.y)<1.e-6 for k in points)
    for key,x in zip(points,(-2.,2.)):
        key.co=(x,x)
        key.interpolation='LINEAR'
    curve.extrapolation='LINEAR'
    curve.update()
    assert abs(curve.evaluate(.00008217)-.00008217)<3.e-7


def rig(s):
    b=s.objects[BODY]
    p=s.objects[POSTURE]
    scaffold(s,b)
    control(p,'Sternum','Lift the upper chest through the upper thoracic arc.')
    for _,suffix in SIDES:
        for key,notice in CONTROLS.items():control(p,key+suffix,notice)
    p.update_tag()
    bpy.context.view_layer.update()
    def drive(n,**terms):
        bone=b.pose.bones[n]
        if not (p.animation_data and p.animation_data.action):
            # Static gain for live posing. Keep all trims independently
            # editable. The filmed takes get phase lags from bake().
            side=1 if n.endswith('.L') else -1
            feeds={
                'Sternum':(.43,0.,0.),
                'Collar lift':(.46,.11*side,-.21*side),
                'Blade slide':(-.40,-.39*side,.06*side),
                'Swing':(-.13 if side>0 else .34,.12,-.019 if side>0 else .21),
                'Elbow give':(.12 if side>0 else .25,-.075*side,.076*side),
                'Hand settle':(-.08 if side>0 else -.24,.05,.046),
            }
            for i,main in enumerate(('Inhale','Face turn','Side bend')):
                terms[main]=sum(np.array(v)*feeds[k.split('.')[0]][i]
                                for k,v in terms.items() if k.split('.')[0] in feeds)
        angles(helper(s,bone,'Follow · '+n),p,bone.bone,{k:np.radians(v) for k,v in terms.items()})
    for i,gain in enumerate((.29,.36,.39,.34,.27),1):
        drive('thoracic.%02d'%i,Sternum=(0,-gain,0))
    def vector(n):
        item=b.data.bones[n]
        return np.array(BASIS.inverted()@(item.tail_local-item.head_local).normalized())
    for j,z in SIDES:
        lift='Collar lift'+z
        slide='Blade slide'+z
        arm='Swing'+z
        elbow='Elbow give'+z
        wrist='Hand settle'+z
        upper=vector('upper_arm'+z)
        lower=vector('forearm'+z)
        hinge=np.cross(upper,lower)
        hinge/=np.linalg.norm(hinge)
        carry=j==1
        drive('clavicle'+z,**{lift:(j*5.6,-.54,j*.68),slide:(-.31*j,-.61,-j*5.1)})
        drive('scapula'+z,**{lift:(j*1.41,.98,0),slide:(.58*j,-.42,-j*2.86)})
        # Compensate most of the shoulder rotation in the humerus. The
        # free arm hangs closer to vertical, the tucked elbow opens away.
        drive('upper_arm'+z,**{arm:(j*1.4,-6.6,-.65*j),
              lift:(-j*(4.1 if carry else 6.75),-.16,-j*.7),
              slide:(-.21*j,.96,j*(6.8 if carry else 7.32))})
        drive('forearm'+z,**{elbow:hinge*7.4,arm:lower*(1.95*j),
              lift:(.57*j,.0,0.) if carry else (.22*j,.06,0.)})
        drive('hand'+z,**{wrist:(1.5*j,-4.8,1.3*j),elbow:-hinge*1.54})
    # Carry the trapezius and sleeve strain with the controls, including
    # on the unanimated rig. Keep corrective strain independently editable.
    for ob in s.objects:
        if ob.type!='MESH' or not ob.data.shape_keys:continue
        keys=ob.data.shape_keys
        if not keys.animation_data:continue
        for _,z in SIDES:
            for name,source,amount in [('Scapula','Blade slide',.57),('Upper arm','Elbow give',.48),('Forearm','Hand settle',.38)]:
                key=keys.key_blocks.get(name+z)
                if key is None:continue
                fc=keys.animation_data.drivers.find(key.path_from_id('value'))
                if not fc:continue
                d=fc.driver
                from nell_spine import var
                var(d,'swing',p,source+z)
                d.expression='max(-1,min(1,('+d.expression+')+%.3g*swing))'%amount
                assert d.is_simple_expression
    b.update_tag()
    for ob in s.objects:
        if not ob.name.startswith(('Load · ','Follow · ','Inclination · ','Torque · ')):continue
        if not ob.animation_data:continue
        for curve in ob.animation_data.drivers:
            linear_map(curve)
        ob.update_tag()
    s.frame_set(1)


def follow(data,fps,frequency,damping,lag,loop):
    # Damped rotational response. For a loop, pre-roll its own last cycle
    # and join the entry with a smooth fade across the last part of entry.
    def solve(values):
        x=values[0]
        v=0.
        h=1./(fps*8)
        w=2.*np.pi*frequency
        result=[]
        for i,target in enumerate(values):
            for j in range(8):
                t=max(0.,i-1+(j+1)/8.-lag*fps)
                k=int(t)
                y=values[k]+(t-k)*(values[min(k+1,len(values)-1)]-values[k])
                v=(v+h*w*w*(y-x))/(1.+h*2*damping*w+h*h*w*w)
                x+=h*v
            result.append(x)
        return np.array(result)
    out=solve(data)
    if loop is not None:
        j=loop-1
        cycle=np.asarray(data[j:-1])
        n=len(cycle)
        repeat=solve(np.tile(cycle,3))[-n:]
        fade=min(j,int(.64*fps))
        blend=ramp(0.,1.,np.linspace(0.,1.,fade))
        out[j-fade:j]=(1.-blend)*out[j-fade:j]+blend*repeat[-fade:]
        out[j:-1]=repeat
        out[-1]=repeat[0]
    return out

def bake(s,loop_from=None,output=None):
    b,p,f=[s.objects[x] for x in (BODY,POSTURE,FACE)]
    dest=p if output is None else output
    fps=s.render.fps/s.render.fps_base
    frames=range(s.frame_start,s.frame_end+1)
    def series(ob,name):
        path='["'+name+'"]'
        if ob.animation_data and ob.animation_data.action:
            track=pose_tracks(ob).find(path,index=0)
            if track:return np.array([track.evaluate(fr) for fr in frames])
        return np.full(len(frames),float(ob.get(name,0.)))
    def lag(data,freq,delay=0.,damp=.84):
        return follow(data,fps,freq,damp,delay,loop_from)
    def velocity(x):
        v=np.gradient(x)*fps
        if loop_from:
            j=loop_from-1
            v[j]=v[-1]=(x[j+1]-x[-2])*fps/2.
        return v
    def track(name,values):
        for fr,value in zip(frames,values):
            dest[name]=float(np.tanh(value))
            dest.keyframe_insert(data_path='["'+name+'"]',frame=fr,group='Breath and balance')
        fc=pose_tracks(dest).find('["'+name+'"]',index=0)
        _write([fc],_read([fc]))
    if output is None:
        lift=series(p,'Inhale')+series(f,'Rib expansion')
        brace=series(p,'Brace')
        attention=series(p,'Side bend')
        lean=series(p,'Shift')
    # Use torso-relative change of bearing. A look with the eyes alone
    # should not send a corresponding pulse all the way down both arms.
    facing=[]
    evaluated=[]
    for frame in frames:
        s.frame_set(frame)
        if output is not None:
            # A live performance may include NLA, constraints and driven
            # controls. Read its evaluated pose in the same pass as yaw.
            evaluated.append((p['Inhale']+f['Rib expansion'], p['Brace'],
                              p['Side bend'], p['Shift']))
        def rest(n):
            pb=b.pose.bones[n]
            return pb.matrix.to_3x3()@pb.bone.matrix_local.to_3x3().inverted()
        yaw=(BASIS.inverted()@(rest('pelvis').inverted()@rest('head')).to_quaternion()@BASIS).to_euler().z
        facing.append(yaw)
    yaw=np.array(facing)
    if output is not None:
        lift,brace,attention,lean=np.array(evaluated).T
        yaw=np.unwrap(yaw)
    look=lag((yaw-yaw[0])*1.75,1.77,.031)
    if loop_from:look-=look[loop_from-1]
    turn=lag(velocity(yaw),1.8,.026)
    fill=lag(lift,2.46,.002)
    air=lag(velocity(lift),2.16,.016)
    # A small change in the upper thoracic arc, then the collarbones.
    live=loop_from is not None
    expansion=fill-(0. if output is not None else .14 if live else .32)
    track('Sternum',.43*expansion+.040*air-.16*brace)
    for j,z in SIDES:
        # The arm across the waist has a partly supported distal endpoint.
        # Lower frequencies on the free arm give it time to swing through.
        tucked=j>0
        effort=lag(brace,2.05,.04)
        elev=(.56 if live else .37)*expansion+.031*air+.29*effort
        orient=j*(-.19*turn+.135*look-.21*attention+.081*lean)
        roll=lag(elev+orient,2.41 if tucked else 2.08,.031 if tucked else .053)
        slide=lag(-.43*expansion-.054*air+j*(-.52*look-.19*turn+.18*lean)+.24*effort,
                  2.02 if tucked else 1.73,.063)
        # Gravity and insertion motion at the socket compete with a target
        # on the sash. On the hanging side the two signs reinforce instead.
        amt=(.13*slide-.14*roll+.052*turn-.051*expansion) if tucked else (
            -.49*slide+.081*roll-.181*turn+.19*attention-.137*lean+.186*expansion)
        swing=lag(amt,1.75 if tucked else 1.24,.035 if tucked else .053,.74 if tucked else .62)
        flex=lag((.24*slide+.33*roll-.31*swing) if tucked else
                 (.21*expansion+.29*effort+.22*attention+.09*turn-.21*swing),
                 1.81 if tucked else 1.46,.073,.78)
        settle=lag((-.40*flex+.32*slide) if tucked else (-.67*swing-.31*flex-.045*velocity(swing)),
                   1.48 if tucked else 1.27,.08,.73)
        for key,value in zip(CONTROLS,[roll,slide,swing,flex,settle]):track(key+z,value)
    dest.update_tag()
    s.frame_set(s.frame_start)


def main():
    name=Path(bpy.data.filepath).stem
    dest={'Nell-Rest':'Standing','Nell-Tilt':'Station','Nell-Tilt-Live':'Station-Live'}[name]
    s=bpy.context.scene
    s.frame_set(1)
    t=bpy.data.texts['nell_controls.py']
    t.clear()
    t.write((ART/'nell_controls.py').read_text())
    rig(s)
    if dest!='Station-Live':
        bake(s,97 if dest=='Standing' else None)
        if '--probe' not in sys.argv:
            import nell_controls
            if dest=='Standing':
                from nell_rest import loop_secondary
                nell_controls.settle_motion(s,s.objects[BODY],wind=.075,drag=1.05,response=1.,load=.17)
                loop_secondary(s,s.objects[BODY])
            else:
                nell_controls.settle_motion(s,s.objects[BODY],wind=.48,drag=.96,response=1.,load=.35)
                import nell_nape
                nell_nape.install(s)
        s.render.filepath='//../AliceSlop/Saved/Nell'+dest+'/shot'
    s.frame_set(1)
    bpy.data.texts['Nell | How to pose'].write('\nShoulder girdle. Collar lift floats the clavicle. Blade slide advances the socket over the rib cage. Swing, Elbow give and Hand settle use independent timings. See Art/Nell-Station.md.\n')
    invalid=[(o.name,d.data_path) for o in [*s.objects,*bpy.data.shape_keys] if o.animation_data for d in o.animation_data.drivers if not d.driver.is_valid]
    assert not invalid,invalid[:5]
    if '--probe' in sys.argv:
        exec((ART/'check_nell_upper.py').read_text(),{'__name__':'__main__','__file__':str(ART/'check_nell_upper.py')})
        return
    bpy.context.preferences.filepaths.save_version=0
    bpy.ops.wm.save_as_mainfile(filepath=str(ART/f'Nell-{dest}.blend'),compress=True)

if __name__=='__main__':main()
