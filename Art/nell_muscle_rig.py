"""Make an editable muscle study and UE actuator table on the Night bind.

Run from the project root with Blender -b --factory-startup --python-exit-code 1
-P Art/nell_muscle_rig.py. Never save over the source character.
"""
import math
import sys
from pathlib import Path

import bpy
import numpy as np
from mathutils import Matrix, Vector

ART = Path(__file__).resolve().parent
sys.path.insert(0, str(ART))
import humanoid_axial as axial
import nell_myology as myo
import nell_muscle_tissue
import nell_fibre_display
import nell_muscle_landmarks
from nell_torso_layers import transverse, BANDS

profile = axial.read(ART/'Anatomy'/'Nell.json')
chain = axial.names(profile)
profile['pairs'].append(dict(name='Rectus abdominis', tip=[99, 25, 222],
                             base=[78, 19, -155], strength=1.85, attach='thoracic.07'))
axial.validate(profile)
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.preferences.filepaths.save_version = 0
scene = bpy.context.scene
with bpy.data.libraries.load(str(ART/'Nell-Night-Listening.blend')) as (source, dest):
    dest.armatures = ['Nell · Bell Street']
arm = dest.armatures[0]
rig = bpy.data.objects.new(arm.name, arm)
scene.collection.objects.link(rig)
rig.show_in_front = False
arm.display_type = 'STICK'
bones = arm.bones
basis = Matrix.Rotation(math.radians(profile['forward_degrees']), 3, 'Z')
origin = bones[chain[0]].head_local
joints = [bones[k].head_local for k in chain] + [bones[chain[-1]].tail_local]
xyz = (np.array(joints) - np.array(origin)) @ np.array(basis) * 1000
moments = axial.response(profile, xyz)

def make_collection(name):
    c = bpy.data.collections.new(name)
    scene.collection.children.link(c)
    return c

axial_mesh = make_collection('01 · Abdominal wall and posterior trunk')
appendicular = make_collection('02 · Shoulder girdle, arms and legs')
sites = make_collection('03 · Attachments in bone space')
def material(name, rgb):
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = (*rgb, 1)
    return mat
belly = material('Contractile belly', (.47, .057, .035))
tendon_mat = material('Tendinous ends', (.87, .74, .53))
deep = material('Deep stabilisers', (.28, .031, .02))
objects = []
shape_inputs = []

def path(name, bone_a, a, bone_b, b, collection):
    length = float(np.linalg.norm(b-a))
    assert 10 < length < 900, (name, length)
    targets = []
    for label, key, point in [('origin', bone_a, a), ('insertion', bone_b, b)]:
        target = bpy.data.objects.new(name+' · '+label, None)
        sites.objects.link(target)
        target.empty_display_size = .002
        target.parent, target.parent_type, target.parent_bone = rig, 'BONE', key
        # Blender parents at the bone tail. Store the attachment in that frame.
        matrix = bones[key].matrix_local.copy()
        matrix.translation = bones[key].tail_local
        target.matrix_basis = matrix.inverted() @ Matrix.Translation(origin + basis @ Vector(point*.001))
        targets.append(target)
    mesh = bpy.data.meshes.new(name)
    obj = bpy.data.objects.new(name, mesh)
    collection.objects.link(obj)
    obj['rest_mm'] = length
    obj.constraints.new('COPY_LOCATION').target = targets[0]
    stretch = obj.constraints.new('STRETCH_TO')
    stretch.target = targets[1]
    stretch.rest_length = length*.001
    stretch.volume = 'VOLUME_XZX'
    stretch.keep_axis = 'SWING_Y'
    obj.rotation_mode = 'QUATERNION'
    obj.rotation_quaternion = (basis @ Vector(b-a)).to_track_quat('Y','Z')
    shape_inputs.append((name,a,b))
    objects.append((obj, targets, length))
    def ue(point):
        return 'FVector(%.8f,%.8f,%.8f)' % tuple(point*[.1,-.1,.1])
    return '{%s,%s,%.8f}' % (ue(a), ue(b), .1*length)

ax = []
for g, pair in enumerate(profile['pairs']):
    for s, suffix in enumerate(('.L','.R')):
        mirror = np.array([1,1-2*s,1])
        base, tip = mirror*pair['base'], mirror*pair['tip']
        for j in (range(pair['slips'],18) if 'slips' in pair else [chain.index(pair['attach'])+1]):
            i = j-pair.get('slips',j)
            a = base+xyz[i]
            b = tip+xyz[j] if 'slips' in pair else tip
            label = pair['name']+suffix+(('.%02d'%j) if 'slips' in pair else '')
            span = path(label, chain[i-1] if i else 'pelvis',a,chain[j-1],b,
                        axial_mesh)
            ax.append('{%d,%d,%d,%s}'%(2*g+s,i,j,span))

# Bone fraction plus mm offsets in Nell's anatomical frame. The left and
# right limbs have different bind poses. Never mirror the whole endpoint.
groups = {
 'GluteMax': ('pelvis',.66,(-55,48,0), 'thigh',.23,(-29,23,0)),
 'GluteMed': ('pelvis',.92,(-12,93,0), 'thigh',.04,(-4,29,6)),
 'Adductor': ('pelvis',.05,(43,20,0), 'thigh',.53,(0,-23,0)),
 'Iliopsoas': ('lumbar.03',.25,(19,30,0), 'thigh',.09,(18,-12,0)),
 'Vastus': ('thigh',.15,(33,21,0), 'shin',.07,(33,3,0)),
 'Hamstring': ('pelvis',.02,(-42,55,-12), 'shin',.06,(-25,15,0)),
 'RectusFemoris': ('pelvis',.41,(59,87,0), 'shin',.06,(34,0,0)),
 'GluteMin': ('pelvis',.69,(8,106,0), 'thigh',.055,(11,37,0)),
 'TFL': ('pelvis',.68,(51,121,0), 'shin',.065,(11,26,0)),
 'Sartorius': ('pelvis',.64,(63,119,0), 'shin',.11,(12,-24,0)),
 'Brevis': ('pelvis',0.,(49,24,-22), 'thigh',.33,(-11,-16,0)),
 'Gracilis': ('pelvis',0.,(62,15,-26), 'shin',.105,(9,-25,0)),
 'Fibularis': ('shin',.11,(-7,26,0), 'boot',0,(0,0,0)),
 'TibPosterior': ('shin',.17,(-11,-4,0), 'boot',0,(0,0,0)),
 'Tibialis': ('shin',.12,(12,9,0), 'boot',0,(0,0,0)),
 'Calf': ('thigh',.94,(-23,9,0), 'boot',0,(0,0,0)),
 'Biceps': ('scapula',.91,(22,0,-4), 'forearm',.12,(14,0,2)),
 'Triceps': ('scapula',.83,(-18,1,-8), 'forearm',.025,(-18,2,-5)),
 'Deltoid': ('clavicle',.81,(6,15,15), 'upper_arm',.49,(4,16,0)),
 'Latissimus': ('lumbar',.2,(-41,40,0), 'upper_arm',.14,(-4,-6,0)),
 'Serratus': ('thoracic.09',.5,(33,103,0), 'scapula',.05,(5,0,-4)),
 'Pectoral': ('thoracic.09',.3,(89,9,0), 'upper_arm',.22,(18,-8,0)),
 'PecMinor': ('thoracic.09',.25,(80,47,0), 'scapula',.76,(15,3,0)),
 'Rhomboid': ('thoracic.04',.5,(-48,7,0), 'scapula',0.,(-5,-2,-16)),
 'Subscapularis': ('scapula',.0,(11,11,-15), 'upper_arm',.055,(15,-3,0)),
 'Infraspinatus': ('scapula',.0,(-12,8,-11), 'upper_arm',.055,(-16,7,0)),
 'Supraspinatus': ('scapula',.22,(-4,1,22), 'upper_arm',.005,(-4,12,13)),
 'Levator': ('cervical.03',.5,(-9,22,0), 'scapula',0.,(-8,-10,37)),
 'Trapezius': ('thoracic.09',.5,(-43,8,0), 'scapula',.72,(-10,4,6)),
 'Brachialis': ('upper_arm',.48,(9,0,0), 'forearm',.087,(7,-8,1)),
 'Coracobrachialis': ('scapula',1.,(26,-14,11), 'upper_arm',.53,(3,-10,0)),
 'Forearm': ('upper_arm',.95,(5,-8,0), 'hand',.34,(5,0,-5)),
 'SCM': ('thoracic.01',1,(52,12,0), 'head',.17,(-6,45,-4)),
}
limbs = []
for label,(a,u,off,b,v,off2) in groups.items():
    spans = []
    for s,suffix in enumerate(('.L','.R')):
        def site(k,t,offset):
            key = k+suffix if k+suffix in bones else k
            p = bones[key].head_local.lerp(bones[key].tail_local,t)
            point = np.array(basis.transposed() @ (p-origin))*1000
            if label in ('Tibialis','Calf','TibPosterior','Fibularis') and k=='boot':
                toe = np.array(basis.transposed() @ (bones[key].tail_local-origin))*1000
                forward,lateral,up = nell_muscle_landmarks.foot_frame(point,toe)
                if label=='Fibularis':
                    return key,point+90*forward+30*(1-2*s)*lateral-59*up
                if label=='TibPosterior':
                    return key,point+52*forward-22*(1-2*s)*lateral-44*up
                if label=='Tibialis':
                    return key,point+57*forward-19*(1-2*s)*lateral-38*up
                return key,point-47*forward-41*up
            return key,point+np.array(offset)*[1,1-2*s,1]
        spans.append(path(label+suffix,*site(a,u,off),*site(b,v,off2),appendicular))
    limbs.append('{'+','.join(spans)+'}')

# Use curved paths for the deep abdominal wall. Endpoints alone would
# make the fibre cut through the abdomen. Seven samples per band follow
# local vertebrae across the wrap, from lateral fascia to anterior sheath.
wall=[]
for band,key in enumerate(BANDS):
    sides=[]
    for side,suffix in enumerate(('.L','.R')):
        points=transverse(np.linspace(0.,1.,7),(band+.5)/3.)*[1,1-2*side,1]
        arc=np.linalg.norm(np.diff(points,axis=0),axis=1).sum()
        def anchor(p):
            return (['pelvis']+list(chain))[np.argmin(abs(xyz[:,2]-p[2]))]
        path(key+suffix,anchor(points[0]),points[0],anchor(points[-1]),points[-1],axial_mesh)
        objects[-1][0]['arc_mm']=arc
        sides.append('{'+','.join('FVector(%.8f,%.8f,%.8f)' % tuple(p*[.1,-.1,.1]) for p in points)+'}')
    wall.append('{'+','.join(sides)+'}')

# Transform the measured compartments into the evaluated local bind frame.
bpy.context.view_layer.update()
fascia = material('Aponeurosis',(.75,.36,.24))
dark = material('Deep fascicles',(.413,.047,.028))
light = material('Superficial fibres',(.516,.068,.038))
total = 0.
sections, ranges = [], []
def export_sections(points, ends):
    # Fit the two principal semi-axes of the actual polygon rings.
    # Store the third axis from neighbouring centres, retaining arch,
    # independent compartment offsets, width, thickness and twist.
    centres = points.mean(axis=1)
    def vec(v):
        return 'FVector(%.7f,%.7f,%.7f)' % tuple(v*[.1,-.1,.1])
    for k in range(3,myo.N,8):
        _,values,axes = np.linalg.svd(points[k]-centres[k],full_matrices=False)
        wide,deep = axes[:2]*(values[:2,None]*np.sqrt(2./myo.M))
        along = (centres[k+1]-centres[k-1])*4
        u = k/myo.N
        tissue = min(1.,max(.12,1.+8*min(u-ends[0],ends[1]-u)))
        sections.append('{%s,%.5f}'%(','.join(map(vec,(centres[k],wide,deep,along))),tissue))

for (obj,targets,rest),(name,a,b) in zip(objects,shape_inputs):
    side = '.'+name.split('.')[1]
    frame = np.array([np.array(basis.transposed() @ (bones[key+side].head_local-origin))*1000
                      for key in ('thigh','shin','boot','upper_arm','forearm','hand')])
    thumb = bones['Thumb Base'+side].head_local-bones['Little Base'+side].head_local
    frame = np.vstack((frame,np.array(basis.transposed() @ thumb)*1000))
    transform = np.array(obj.matrix_world.inverted().to_3x3() @ basis)
    verts,faces,slots,groups_out,volumes = [],[],[],[],[]
    colour=[]
    caps=[]
    first_section=len(sections)
    for idx,(label,points,ends,ml,depth) in enumerate(myo.compartments(name,a,b,frame)):
        export_sections(points,ends)
        colour.append(nell_fibre_display.colours(name,idx,ends))
        first=len(verts)
        pts=((points-a) @ transform.T)*.001
        verts.extend(pts.reshape(-1,3).tolist())
        groups_out.append((label,first,len(verts)))
        volumes.append(ml)
        obj[label+' mL']=ml
        obj[label+' mid depth mm']=depth
        m = myo.M
        caps.append(len(faces))
        faces.append(tuple(range(first+m-1,first-1,-1)))
        slots.append(1)
        for i in range(myo.N):
            u=(i+.5)/myo.N
            tendon=u<ends[0] or u>ends[1]
            groove=name.startswith('Rectus abdominis') and min(abs(u-k) for k in (.405,.605,.798))<.012
            for k in range(m):
                j=first+i*m+k
                nxt=first+i*m+(k+1)%m
                faces.extend(((j,nxt,nxt+m),(j,nxt+m,j+m)))
                face=(0,3,4)[idx%3]
                slots.extend([1 if tendon else 2 if groove or
                             (min(u-ends[0],ends[1]-u)<.11 and k%9==0) else face]*2)
        caps.append(len(faces))
        faces.append(tuple(range(len(verts)-m,len(verts))))
        slots.append(1)
    ranges.append('{%d,%d}'%(first_section,len(sections)))
    obj['volume_ml']=sum(volumes)
    total+=sum(volumes)
    # A non-planar termination needs the same triangle fan as the
    # volume integration. Blender chooses arbitrary diagonals in an ngon.
    if name.startswith(('External oblique','Internal oblique','Transversus')):
        rgb=np.concatenate(colour)
        for index in caps:
            ring=faces[index]
            centre=len(verts)
            verts.append(np.mean([verts[k] for k in ring],axis=0).tolist())
            colour.append(rgb[list(ring)].mean(axis=0,keepdims=True))
            fan=[(centre,k,ring[(i+1)%len(ring)]) for i,k in enumerate(ring)]
            faces[index]=fan[0]
            faces.extend(fan[1:])
            slots.extend([1]*(len(fan)-1))
    mesh=obj.data
    mesh.from_pydata(verts,[],faces)
    nell_fibre_display.assign(mesh,np.concatenate(colour))
    for mat in (deep if name.startswith('Multifidus') else belly,tendon_mat,fascia,dark,light):
        mesh.materials.append(mat)
    mesh.polygons.foreach_set('material_index',np.array(slots,dtype=np.int32))
    mesh.polygons.foreach_set('use_smooth',np.ones(len(slots),dtype=bool))
    for label,i,j in groups_out:
        obj.vertex_groups.new(name=label).add(list(range(i,j)),1.,'REPLACE')
    mesh.update()
    if mesh.validate():
        raise ValueError('Invalid topology '+name)
rig['body_kg_estimate']=myo.BODY_KG
rig['carried_kg_estimate']=myo.CARRIED_KG
rig['modeled_volume_ml']=total
print('Tissue volumes mL',total)
nell_muscle_tissue.export(ART,objects)
print('Modelled contractile mass',sum(o['MuscleKg'] for o,_,_ in objects))
nell_muscle_landmarks.build(rig,origin,basis)
# Check constraints before writing. Flexion must shorten both abdominal
# paths and lengthen both erectors. No deformed test pose is saved.
def validate(bind):
    bpy.context.view_layer.update()
    lengths = {}
    for obj, (a,b), rest in objects:
        start, end = a.matrix_world.translation, b.matrix_world.translation
        matrix = obj.matrix_world
        length = (end-start).length*1000
        assert (matrix.translation-start).length < .00001 and (matrix @ Vector((0,rest*.001,0))-end).length < .00001
        if bind:
            assert abs(rest-length)<.01,(obj.name,rest,length)
        assert abs(matrix.to_3x3().determinant()-1)<.002
        lengths[obj.name] = length/rest
    return lengths
validate(True)
driver = rig.pose.bones['lumbar']
axis = bones['lumbar'].matrix_local.to_3x3().transposed() @ (basis @ Vector((0,1,0)))
driver.rotation_quaternion = Matrix.Rotation(math.radians(16),3,axis).to_quaternion()
test = validate(False)
for suffix in ('.L','.R'):
    assert test['Rectus abdominis'+suffix] < .98 and test['Erector'+suffix]>1.02
driver.rotation_quaternion.identity()
validate(True)
import nell_layer_binding
wrap=nell_layer_binding.bind(rig,origin,basis,list(chain),objects,sites,fascia)
import nell_limb_binding
nell_limb_binding.bind(rig,origin,basis,list(chain),objects,sites,fascia)
import nell_face_anatomy, nell_distal_anatomy, nell_surface_anatomy, nell_hip_fascia
nell_face_anatomy.build(rig,origin,basis)
nell_distal_anatomy.build(rig,origin,basis)
nell_surface_anatomy.build(rig,origin,basis,wrap)
nell_hip_fascia.build(rig,origin,basis,wrap)
nell_fibre_display.finish(scene)
bpy.context.view_layer.update()
for area in bpy.context.screen.areas:
    if area.type == 'VIEW_3D':
        space = area.spaces.active
        space.shading.color_type = 'VERTEX'
        space.region_3d.view_distance = 2.4
        space.region_3d.view_location = origin
        space.region_3d.view_perspective = 'ORTHO'
bpy.context.view_layer.objects.active = rig
rig.select_set(True)
bpy.ops.wm.save_as_mainfile(filepath=str(ART/'Nell-Muscles.blend'), compress=True)
joint_rows,soles = [],[]
for s,suffix in enumerate(('.L','.R')):
    points = [site(k,0,(0,0,0))[1] for k in ('upper_arm','forearm','hand','thigh','shin','boot')]
    ankle=bones['boot'+suffix]
    f,l,h=nell_muscle_landmarks.foot_frame(*[np.array(basis.transposed() @ (p-origin))*1000 for p in (ankle.head_local,ankle.tail_local)])
    soles.append('{'+','.join('FVector(%.10f,%.10f,%.10f)' % tuple(p*[1,-1,1]) for p in (f,-l,h))+'}')
    joint_rows.append('{'+','.join('FVector(%.8f,%.8f,%.8f)' % tuple(p*[.1,-.1,.1]) for p in points)+'}')
header = ['// Generated by Art/nell_muscle_rig.py. Night bind. UE centimetres, degrees.',
          '#pragma once','namespace OrraMuscle {',
          'inline const FVector Joint[2][6] = {'+','.join(joint_rows)+'};',
          'inline const FVector Sole[2][3] = {'+','.join(soles)+'};',
          'inline const FVector Wall[3][2][7] = {'+','.join(wall)+'};',
          'struct FSpan { FVector A,B; double Rest; };',
          'struct FLine { int Group, Start, End; FSpan Span; };',
          'inline const FLine Axial[] = {',',\n'.join(ax),'};',
          'enum EGroup { '+','.join(groups)+' };',
          'inline const FSpan Limb[][2] = {',',\n'.join(limbs),'};',
          'struct FSection { FVector Centre, Wide, Deep, Along; double Flesh; };',
          'inline const FSection Sections[] = {',',\n'.join(sections),'};',
          'struct FSlice { int First, Stop; };',
          'inline constexpr FSlice Slices[] = {',','.join(ranges),'};',
          'inline const FRotator Rectus[2][17] = {']
for side in ('.L','.R'):
    angles = np.degrees(moments['Rectus abdominis'+side][:,[1,2,0]])*[-1,-1,1]
    header.append('{'+','.join('{%.9f,%.9f,%.9f}'%tuple(v) for v in angles)+'},')
    print('Rectus',side,angles.sum(axis=0))
header.extend(['};','}'])
nell_muscle_tissue.update(ART.parent/'AliceSlop/Source/AliceSlop/OrraMuscleData.h','\n'.join(header)+'\n')
print('Validated',len(objects),'muscle paths on',len(bones),'bones',test['Rectus abdominis.L'],test['Erector.L'])
