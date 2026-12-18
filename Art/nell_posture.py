"""Additive supported poses. All controls work natively when scripts are disabled.
Bone-local increments preserve the artist's FK keys and IK ankle targets.
"""
import bpy
from math import radians
from mathutils import Euler,Vector
NAME='Nell · Posture'
def layer(body,face):
    s=bpy.context.scene
    c=bpy.data.collections.new('Nell · Mechanical response')
    s.collection.children.link(c)
    ob=bpy.data.objects.new(NAME,None)
    s.collection.objects.link(ob)
    ob.empty_display_type='CIRCLE'
    ob.empty_display_size=.28
    ob.show_in_front=True
    names={'Shift':'Transfer weight to the left or right while keeping both feet planted.',
           'Yield':'Yield at knees and hips. Compress the garment and counterbalance the shoulders.',
           'Face turn':'Orient eyes independently. Split rotation from lumbar spine to upper neck.',
           'Incline':'Pitch through the torso. The upper neck stabilises the line of sight.',
           'Head roll':'Tilt the head over the shoulder without tilting the horizon.',
           'Nod':'Pitch high in the neck with less travel in the chest.',
           'Inhale':'Lift the sternum, widen ribs, rotate clavicles and spread tension into the collar.',
           'Brace':'Hold tension in shoulders, jaw and neck without opening the mouth.',
           'Recovery':'Allow a loaded pose to tire. Let the chest and stance sag at different rates.'}
    for side in ('.L','.R'):
        names['Shoulder'+side]='Elevate the shoulder, with a small compensation at the elbow.'
        names['Reach'+side]='Slide shoulder forward and reach with the arm, retaining forearm control.'
        names['Curl'+side]='Flex the elbow and bunch the sleeve over the muscle belly.'
        names['Twist'+side]='Distribute roll from forearm into hand and contracted cuff.'
    for k,d in names.items():
        ob[k]=0.
        ob.id_properties_ui(k).update(min=0. if k in ('Yield','Brace','Recovery') else -1.,max=1.,description=d)
    def source(d,name,key):
        v=d.variables.new();v.name=name
        v.type='SINGLE_PROP';v.targets[0].id=ob
        v.targets[0].data_path=f'["{key}"]'
    def drive(obj,channel,n,values):
        values={k:v for k,v in values.items() if abs(v)>1.e-7}
        if not values:return
        d=obj.driver_add(channel,n).driver
        d.type='SCRIPTED'
        terms=[]
        for i,(k,x) in enumerate(values.items()):
            source(d,'p'+str(i),k)
            terms.append(f'p{i}*{x:.8f}')
        d.expression='+'.join(terms)
    base=Euler((0,0,radians(34.6))).to_quaternion()
    def follow(name,rot,loc=None):
        helper=bpy.data.objects.new('Load · '+name,None)
        c.objects.link(helper);helper.hide_render=helper.hide_select=True;helper.hide_set(True)
        helper.empty_display_size=.003
        b=body.pose.bones[name]
        q=b.bone.matrix_local.to_quaternion().inverted()@base
        for j in range(3):
            drive(helper,'rotation_euler',j,{k:(q@Vector(v))[j]*radians(1) for k,v in rot.items()})
            if loc:drive(helper,'location',j,{k:.001*(q@Vector(v))[j] for k,v in loc.items()})
        for channel in (['ROTATION','LOCATION'] if loc else ['ROTATION']):
            con=b.constraints.new('COPY_'+channel)
            con.name='Posture · '+channel.lower()
            con.target=helper
            # Helpers are unparented empties. Their world rotations encode
            # the increments in the destination bone's local coordinates.
            con.target_space='WORLD'
            con.owner_space='LOCAL'
            if channel=='ROTATION':con.mix_mode='BEFORE'
            else:con.use_offset=True
    follow('pelvis',{'Shift':(-1.65,.5,-1.65),'Yield':(0,2.22,0),'Recovery':(0,1,0)},
        {'Shift':(1.6,22.,-4.),'Yield':(-12.,0,-40.),'Recovery':(-2.,0,-9.)})
    follow('lumbar',{'Shift':(2.75,0,1.2),'Yield':(0,4.5,0),'Incline':(1.,4.,0),'Face turn':(0,0,2.3),'Recovery':(0,2.3,0)})
    follow('ribs',{'Shift':(-.92,0,0),'Incline':(0,6.5,0),'Face turn':(0,0,6.8),'Inhale':(0,-1.26,0),
                   'Brace':(0,1.71,0),'Recovery':(-1.24,3.21,.69)},
                  {'Inhale':(2.34,0,4.72),'Brace':(-1.4,0,-1.),'Recovery':(0,0,-4.)})
    follow('neck',{'Face turn':(0,0,9.5),'Head roll':(4,0,0),'Incline':(0,-2,0),'Nod':(0,4.3,0),'Inhale':(0,.59,0),'Brace':(0,-.9,0)})
    follow('head',{'Face turn':(0,0,18.4),'Head roll':(10,0,0),'Incline':(0,-5.,0),'Nod':(0,11.,0),'Recovery':(.74,1.21,0)})
    # The same activation that shortens the lever also loads the underlying surface.
    links={'Rib expansion':[('Inhale',1.),('Brace',.17)],'Jaw tension':[('Brace',.69)],'Chin pad':[('Brace',.25)],'Throat':[('Inhale',.16)]}
    for j,z in [(1,'.L'),(-1,'.R')]:
        shoulder='Shoulder'+z;reach='Reach'+z;curl='Curl'+z;twist='Twist'+z
        follow('clavicle'+z,{shoulder:(11*j,0,0),reach:(0,1.,-8*j),'Inhale':(2.43*j,0,0),'Brace':(3.7*j,-1.2,0),'Recovery':(-3.1*j,1.,0)})
        follow('upper_arm'+z,{shoulder:(-6*j,0,0),reach:(0,-19,-6*j),curl:(0,2,0),'Inhale':(-.96*j,.3,0),'Brace':(-2*j,.2,.4)})
        def axis(name):
            b=body.data.bones[name+z]
            return base.inverted()@(b.tail_local-b.head_local).normalized()
        fore=axis('forearm')
        hinge=axis('upper_arm').cross(fore).normalized()
        follow('forearm'+z,{shoulder:-1.5*hinge,reach:-7.*hinge,curl:25.*hinge,twist:fore*(13.*j),'Recovery':-4.*hinge})
        follow('hand'+z,{curl:-2.5*hinge,twist:axis('hand')*(15.*j),'Brace':(.9*j,-1,0)})
        links.update({'Scapula'+z:[(shoulder,.63),(reach,.53),('Inhale',.31),('Brace',.24)],
                      'Neck pull'+z:[('Face turn',-.49*j),('Brace',.51),(shoulder,.3)],
                      'Upper arm'+z:[(curl,.76),('Brace',.22)], 'Forearm'+z:[(twist,.32),('Brace',.53),(curl,.24)],
                      'Thigh load'+z:[('Shift',.55*j),('Yield',.61),('Brace',.22)],
                      'Calf load'+z:[('Shift',.42*j),('Yield',.32),('Incline',.27),('Brace',.23)]})
    for mesh in s.objects:
        if mesh.type!='MESH' or not mesh.data.shape_keys:continue
        keys=mesh.data.shape_keys
        if not keys.animation_data:continue
        for name,terms in links.items():
            if name not in keys.key_blocks:continue
            driver=keys.animation_data.drivers.find(keys.key_blocks[name].path_from_id('value'))
            if driver is None:continue
            expr=['v']
            for i,(key,value) in enumerate(terms):
                source(driver.driver,'p'+str(i),key)
                expr.append(f'p{i}*{value}')
            driver.driver.expression='max(-1,min(1,'+'+'.join(expr)+'))'
    return ob
