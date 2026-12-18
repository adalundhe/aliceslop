"""Bake a diagnostic, root-relative action from an actual Yard camera take.

Run with Blender -b Art/Nell-Muscles.blend --python-exit-code 1
-P Art/nell_muscle_replay.py -- <complete UE review or course log>.
Do not use this diagnostic action to drive gameplay.
"""
from pathlib import Path
from math import isfinite, radians
import json
import hashlib
import re
import sys

import bpy
import numpy as np
from mathutils import Matrix, Quaternion, Vector

ART = Path(__file__).resolve().parent
if Path(bpy.data.filepath).resolve() != ART/'Nell-Muscles.blend':
    raise RuntimeError('Open the muscle study, never the performance source')
log = Path(sys.argv[sys.argv.index('--')+1])
starts = log.name == 'NellJumpStarts.log'
dash = log.name == 'NellDashJump.log'
config = json.loads((ART/'Anatomy/Nell.json').read_text())
chain = [b for zone in config['zones'] for b in zone['bones']]
chain += ['neck'] + ['cervical.%02d'%i for i in range(6,0,-1)] + ['skull cradle']
rig = bpy.data.objects['Nell · Bell Street']
arm = rig.data
scene = bpy.context.scene
scene.render.fps = 60
scene.render.fps_base = 1.
bpy.context.preferences.filepaths.save_version = 0
keys = {'AXIS':79,'REST':37,'TRUNK':16,'COURSE':8,'MUSCLE':6,'SEGMENT':48,'HEAD_ROT':4}
if dash:
    keys['DASH_JUMP'] = 4
    keys['EFFORT'] = 11
    roll_hand = {}
sample_row = re.compile(r'\bYARD_('+'|'.join(keys)+r') (\d+) (.*)')
rows = {k:[] for k in keys}
with log.open() as source:
    for line in source:
        # Only the fully weighted left-hand frames emit this stream.
        if dash and 'YARD_ROLL_HAND ' in line:
            number,age,*_ = line.split('YARD_ROLL_HAND ')[1].split()
            roll_hand[int(number)] = float(age)
            continue
        match = sample_row.search(line)
        if not match:
            continue
        kind, number, values = match.groups()
        if int(number) != len(rows[kind]):
            raise ValueError(f'Bad {kind} index at {number}')
        nums = list(map(float,values.split()))
        if len(nums)!=keys[kind]:
            raise ValueError(f'Bad {kind} row at {number}')
        rows[kind].append(nums)
count = len(rows['TRUNK'])
if count not in (480,3360) or any(len(a)!=count for a in rows.values()):
    lengths = {k:len(a) for k,a in rows.items()}
    raise ValueError(f'Incomplete replay streams for {log.name}: {lengths}')
names = {8:'Walk',9:'Crouch and run',3:'Dodge and roll',0:'Vault and wall',
         1:'Ledge',2:'Ladder',5:'Gap jumps',10:'Standing starts',11:'Dash jump'}
if starts or dash:
    route = 11 if dash else 10
    assert count == 480 and all(row[0] == route for row in rows['COURSE']), (log.name,route)
else:
    assert all(row[0] not in (10,11) for row in rows['COURSE'])
assert all(b.name in rig.pose.bones for b in arm.bones)
rot = Matrix.Rotation(radians(config['forward_degrees']),3,'Z')
inv = rot.transposed()
rest = {b.name:b.matrix_local.to_3x3().normalized() for b in arm.bones}
def vec(t):
    return Vector((t[0],-t[1],t[2]))*.01

def frame(angles):
    p,y,r = map(radians,angles)
    return (Matrix.Rotation(-y,3,'Z') @ Matrix.Rotation(-p,3,'Y') @ Matrix.Rotation(r,3,'X')).to_quaternion()

def basis(left, up):
    y = left.normalized()
    x = y.cross(up).normalized()
    assert x.length > .99
    return Matrix((x,y,x.cross(y))).transposed()

def swing(k, direction, reference):
    old = arm.bones[k]
    aim = reference @ inv @ (old.tail_local-old.head_local)
    return rot @ aim.rotation_difference(direction).to_matrix() @ reference @ inv

# Unreal records proper rotations already reflected into +Y left.
# Remove the shoe's own pitched bind frame at each ankle. The original
# right foot is on demi-pointe while the left boot is nearly level.
sys.path.insert(0, str(ART))
from nell_muscle_landmarks import foot_frame
sole = {}
# The palm has its own bind registration in export_yard_hands.py. Recover
# that rotation about the wrist from the exported base joints, in +Y left.
# Inheriting the forearm bind here would add Night's original wrist bend.
header = (ART.parent/'AliceSlop/Source/AliceSlop/OrraHandData.h').read_text()
table = header.split('Positions[2][5][4] = {',1)[1].split('};',1)[0]
positions = np.array([list(map(float,s.split(','))) for s in re.findall(r'FVector\(([^)]+)\)', table)])
positions = positions.reshape(2,5,4,3)
hand_bind, palm = {}, {}
for s,label in enumerate(('.L','.R')):
    bone = arm.bones['boot'+label]
    fwd,side,up = foot_frame(np.array(inv @ bone.head_local),np.array(inv @ bone.tail_local))
    sole[label] = Matrix((fwd,side,up))
    wrist = arm.bones['hand'+label].head_local
    src = np.array([tuple(arm.bones[d+' Base'+label].head_local-wrist)
                    for d in ('Thumb','Index','Middle','Ring','Little')])*100.
    dst = (positions[s,:,0,:]-[8.015,26.673*(2*s-1),88.668])*[1,-1,1]
    u,_,vh = np.linalg.svd(src.T @ dst)
    fit = u @ vh
    error = np.max(np.linalg.norm(src @ fit-dst,axis=1))
    assert np.linalg.det(fit) > .999 and error < .001, (label,error)
    hand_bind[label] = Matrix(fit.T)
    palm[label] = Vector(dst[2])*.01

def sample(i):
    axis, limbs, t = [rows[k][i] for k in ('AXIS','REST','TRUNK')]
    p = [vec(axis[j:j+3]) for j in range(1,len(axis),3)]
    a = [vec(limbs[j:j+3]) for j in range(1,len(limbs),3)]
    hip = basis(a[6]-a[9],p[0]-.5*(a[6]+a[9]))
    control = [frame(t[j:j+3]) for j in range(0,12,3)]
    facing = hip @ control[0].to_matrix().transposed()
    pelvis = arm.bones['pelvis']
    world = {'pelvis':rot @ hip @ inv}
    # The fitted costume uses a slightly longer back than the armature.
    # Reproduce segment direction, preserve every original bone length.
    for j,k in enumerate(chain):
        u,v,n = (0,5,0) if j<5 else (5,10,1) if j<10 else (10,17,2)
        attitude = control[n].slerp(control[n+1],min(1.,(j-u+.5)/(v-u)))
        world[k] = swing(k,p[j+1]-p[j],facing @ attitude.to_matrix())
    thorax = facing @ control[3].to_matrix()
    raw = rows['SEGMENT'][i]
    rotations = [Quaternion(raw[j:j+4]).normalized().to_matrix() for j in range(0,48,4)]
    for s,label in enumerate(('.L','.R')):
        k='clavicle'+label
        shoulder=arm.bones[k]
        offset=inv @ (shoulder.head_local-arm.bones['neck'].head_local)
        world[k]=swing(k,a[3*s]-p[17]-thorax @ offset,thorax)
        # The scapula inherits the motion of the clavicle. Its medial
        # border and shoulder socket must rotate about the same pivot.
        blade=arm.bones['scapula'+label]
        assert (blade.tail_local-shoulder.tail_local).length<.0001
        world[blade.name]=world[k]
        for k,idx in [('upper_arm',3*s),('forearm',3*s+1),('thigh',6+3*s),('shin',7+3*s)]:
            world[k+label] = swing(k+label,a[idx+1]-a[idx],rotations[idx])
        world['boot'+label] = rot @ rotations[8+3*s] @ sole[label] @ inv
        world['hand'+label] = rot @ rotations[2+3*s] @ hand_bind[label]
    world['head']=rot @ Quaternion(rows['HEAD_ROT'][i]).normalized().to_matrix() @ inv
    position = rot @ p[0]-pelvis.head_local-world['pelvis'] @ (pelvis.tail_local-pelvis.head_local)
    quats = {}
    for k,rotation in world.items():
        bone = arm.bones[k]
        parent = bone.parent
        while parent and parent.name not in world:
            parent = parent.parent
        delta = world[parent.name].transposed() @ rotation if parent else rotation
        quats[k] = (rest[k].transposed() @ delta @ rest[k]).to_quaternion()
    return position,quats,world

# The study lives in its own file. Reject a hand-authored active action.
old = rig.animation_data.action if rig.animation_data else None
if old and not old.get('yard_study'):
    raise RuntimeError('Refusing to overwrite a user animation')
if old:
    rig.animation_data_clear()
    if not old.users:
        bpy.data.actions.remove(old)
rig.animation_data_create()
action = bpy.data.actions.new('Yard · Muscle study')
action['yard_study'] = True
action['source'] = log.name
with log.open('rb') as source:
    action['source_sha256'] = hashlib.file_digest(source, 'sha256').hexdigest()
slot = action.slots.new('OBJECT',rig.name)
rig.animation_data.action = action
rig.animation_data.action_slot = slot
layer = action.layers.new('Recorded directions')
bag = layer.strips.new(type='KEYFRAME').channelbag(slot,ensure=True)
tracks = {}
scene.timeline_markers.clear()
for i in range(count):
    location, qs, _ = sample(i)
    if i%480==0:
        scene.timeline_markers.new(names[int(rows['COURSE'][i][0])],frame=i+1)
    tracks.setdefault('location',[]).append(location)
    for k,q in qs.items():
        pb = rig.pose.bones[k]
        pb.rotation_mode = 'QUATERNION'
        track = tracks.setdefault(pb.path_from_id('rotation_quaternion'),[])
        if track and track[-1].dot(q)<0:
            q.negate()
        track.append(q)
for path,track in tracks.items():
    for channel,values in enumerate(zip(*track)):
        curve = bag.fcurves.new(path,index=channel)
        curve.keyframe_points.add(count)
        curve.keyframe_points.foreach_set('co',[v for i,x in enumerate(values,1) for v in (i,x)])
        curve.keyframe_points.foreach_set('interpolation',[bpy.types.Keyframe.bl_rna.properties[
            'interpolation'].enum_items['LINEAR'].value]*count)
        curve.update()
scene.frame_start, scene.frame_end = 1,count
scene.frame_set(1)
rig['measurement'] = 'Live 60 Hz positions, root-relative. Fitted lengths restored to Night. Twist between recorded levels is interpolated.'
rig['limits'] = 'Twelve recorded limb rotations. No finger pose, toe roll, face or world travel.'
# The bind contains garment, hair, accessory and IK control rods. They have
# no capture channels in this replay. Leave them available but hidden so
# they cannot be mistaken for displaced limbs during inspection.
for b in arm.bones:
    b.hide = b.name in ('root','sword') or b.name.startswith(
        ('locks.', 'ends.', 'temple.', 'drop.', 'fold.', 'hem.', 'foot_target.'))
# Validate the baked animation by independently reading the evaluated pose.
# The probe includes the three jumps and the peak of the turn in the roll.
checkpoints = ([0,42,62,78,92,108,221,236,250,382,396,414,479] if starts else
               [0,61,69,91,104,109,114,119,199,207,228,248,335,362,381,450,479])
if dash:
    # The forward dash and the controls can have different flight times.
    # Probe both sides of each support change and both legs at the peaks.
    course = rows['COURSE']
    lifts = [i for i in range(1,count) if course[i-1][2] and not course[i][2]]
    catches = [i for i in range(1,count) if not course[i-1][2] and course[i][2]]
    assert len(lifts) == len(catches) == 3, (lifts,catches)
    assert any(r[2] == 1 for r in rows['DASH_JUMP'][:catches[0]]), 'No committed dash jump'
    probes = {0,count-1}
    for lift,catch in zip(lifts,catches):
        assert lift < catch
        apex = max(range(lift,catch),key=lambda i:course[i][6])
        probes.update((lift-1,lift,apex,catch-1,catch,min(count-1,catch+5)))
    # In this station +X is forward. Use the less advanced ankle for
    # reach and the lower knee for tuck, relative to their own hips.
    def paired(i,hip_offset,joint_offset):
        limbs = rows['REST'][i]
        return min(limbs[j+joint_offset]-limbs[j+hip_offset] for j in (19,28))
    flight = range(lifts[0],catches[0])
    reach = max(flight,key=lambda i:paired(i,0,6))
    tuck = max(flight,key=lambda i:paired(i,2,5))
    contact = catches[0]
    roll_marks = [('Left hand',14),('Inversion',18),('Step out',27),('Rise',34),('Stride',41)]
    # The capsule stays grounded throughout the turn. Require the live
    # clock and support event so an earlier feet-only take cannot pass.
    for title,offset in roll_marks:
        i = contact+offset
        age = rows['EFFORT'][i][1]
        if not isfinite(age) or abs(age-offset/60.) > 1/60. or i >= lifts[1]:
            raise ValueError(f'Missing roll phase {title} at sample {i}')
        probes.add(i)
        scene.timeline_markers.new(title,frame=i+1)
    if contact+14 not in roll_hand or roll_hand[contact+14] != rows['EFFORT'][contact+14][1]:
        raise ValueError('Expected recorded left-hand support at contact + 14')
    probes.update((tuck,reach))
    checkpoints = sorted(probes)
    for title,i in [('Release',lifts[0]),('Knees up',tuck),('Reach',reach),('Contact',catches[0])]:
        scene.timeline_markers.new(title,frame=i+1)
    action['dash_reach_frame'] = reach+1
    action['dash_contact_frame'] = contact+1
    action['dash_roll_exit_frame'] = contact+41+1
checks = []
# Test the evaluated surface independently of the line-of-pull constraints.
# For vertices fully attached to one bone the posed position is known,
# even when the other end of that muscle crosses another moving joint.
pins = []
for obj in scene.objects:
    if obj.type!='MESH' or not obj.get('distributed'):
        continue
    owners={g.index:g.name for g in obj.vertex_groups if g.name in arm.bones}
    assert owners and obj.parent==rig and obj.parent_type=='OBJECT',obj.name
    samples={}
    for v in obj.data.vertices:
        weights=[(owners[g.group],g.weight) for g in v.groups if g.group in owners]
        assert abs(sum(w for _,w in weights)-1.)<.006,(obj.name,v.index,weights)
        if len(weights)==1:
            name=weights[0][0]
            samples[name]=(v.index,arm.bones[name].matrix_local.inverted() @ obj.matrix_local @ v.co)
    pins.extend((obj,k,j,p) for k,(j,p) in samples.items())
assert len(pins)>100,len(pins)
worst=0.
palm_error=0.
for i in ([1300,1496,2224] if count>480 else [])+[count-480+n for n in checkpoints]:
    scene.frame_set(i+1)
    axis = rows['AXIS'][i]
    xyz = [rot @ vec(axis[j:j+3]) for j in range(1,len(axis),3)]
    errors = []
    for j,k in enumerate(chain):
        bone = rig.pose.bones[k]
        d = (bone.tail-bone.head).normalized()
        e = (xyz[j+1]-xyz[j]).normalized()
        errors.append((d-e).length)
    _,_,captured = sample(i)
    if dash and i in (contact,contact+18,contact+41):
        # TRUNK is in the turning body frame. Recover the whole-body
        # rotation from the baked pelvis without unwrapping Euler angles.
        posed = rig.pose.bones['pelvis'].matrix.to_3x3().normalized() @ rest['pelvis'].transposed()
        assert abs(posed.to_quaternion().dot(captured['pelvis'].to_quaternion())) > .99999, i
        local = frame(rows['TRUNK'][i][:3]).to_matrix()
        up = (inv @ posed @ rot @ local.transposed())[2][2]
        if not (up < 0 if i == contact+18 else up > 0):
            raise ValueError(f'Unexpected roll orientation at sample {i}, up = {up:.3f}')
    for s,label in enumerate(('.L','.R')):
        # Independent of the baked transforms, compare the evaluated
        # knuckle endpoint to the game rotation and registered palm.
        hand = Quaternion(rows['SEGMENT'][i][8+12*s:12+12*s]).normalized()
        measured = rig.pose.bones['Middle Base'+label].head-rig.pose.bones['hand'+label].head
        gap = (measured-rot @ (hand @ palm[label])).length*1000
        assert gap < .02, (i,label,gap)
        palm_error = max(palm_error,gap)
        assert (rig.pose.bones['scapula'+label].tail-rig.pose.bones['clavicle'+label].tail).length<.0001
        for name in ('upper_arm','forearm','hand','thigh','shin','boot'):
            k = name+label
            posed = rig.pose.bones[k].matrix.to_3x3().normalized()
            expected = captured[k] @ rest[k]
            assert abs(posed.to_quaternion().dot(expected.to_quaternion()))>.99999,(i,k)
    measured_head=rig.pose.bones['head'].matrix.to_3x3().normalized() @ rest['head'].transposed()
    assert abs(measured_head.to_quaternion().dot(captured['head'].to_quaternion()))>.99999
    root = (rig.matrix_world @ rig.pose.bones['pelvis'].tail-xyz[0]).length
    assert root<.0001 and max(errors)<.001,(i,root,max(errors))
    for obj in scene.objects:
        if obj.type=='MESH' and obj.get('distributed'):
            assert obj.parent == rig and obj.parent_type=='OBJECT',obj.name
            mesh = obj.evaluated_get(bpy.context.evaluated_depsgraph_get()).data
            assert len(mesh.vertices)==len(obj.data.vertices)>0
            coords = np.empty(3*len(mesh.vertices),dtype=np.float32)
            mesh.vertices.foreach_get('co',coords)
            assert np.all(np.isfinite(coords)),obj.name
        if obj.type=='MESH' and 'rest_mm' in obj:
            gauge = bpy.data.objects[obj['gauge_name']] if 'gauge_name' in obj else obj
            start = gauge.constraints[0].target.matrix_world.translation
            end = gauge.constraints[1].target.matrix_world.translation
            tip = gauge.matrix_world @ Vector((0,obj['rest_mm']*.001,0))
            assert (tip-end).length<.0001 and (gauge.matrix_world.translation-start).length<.0001
    dg=bpy.context.evaluated_depsgraph_get()
    for obj,k,j,p in pins:
        posed=obj.evaluated_get(dg)
        measured=posed.matrix_world @ posed.data.vertices[j].co
        target=rig.matrix_world @ rig.pose.bones[k].matrix @ p
        error=(measured-target).length*1000
        assert error<.02,(i,obj.name,k,error)
        worst=max(worst,error)
    checks.append(bpy.data.objects['Gauge · Rectus abdominis.L'].matrix_world.to_scale().y)
print('Independent pinned vertices',len(pins),'largest error mm',worst)
print('Largest palm endpoint error mm',palm_error)
for area in bpy.context.screen.areas:
    if area.type=='VIEW_3D':
        space = area.spaces.active
        space.region_3d.view_location = Vector((0,0,.9))
        space.region_3d.view_rotation = (rot @ Matrix.Rotation(radians(-65),3,'Z') @
                                         Matrix.Rotation(radians(80),3,'X')).to_quaternion()
        space.region_3d.view_distance = 2.05
        space.shading.color_type = 'VERTEX'
        space.overlay.show_floor = False
scene.frame_set(action['dash_reach_frame'] if dash else count-480+(43 if starts else 363))
out = ART/('Nell-Muscles-Dash.blend' if dash else 'Nell-Muscles-Starts.blend' if starts else 'Nell-Muscles-Motion.blend')
if out.exists():
    with bpy.data.libraries.load(str(out)) as (src,dest):
        if not any(a.startswith('Yard · Muscle study') for a in src.actions):
            raise RuntimeError('Output belongs to another study')
bpy.ops.wm.save_as_mainfile(filepath=str(out),compress=True)
print('Muscle study',count,'frames, left rectus ratios',[round(x,4) for x in checks])
