"""Install additive hand controls and joint response as native Blender drivers."""
from pathlib import Path
import bpy,sys
from mathutils import Vector
from math import radians
import numpy as np
sys.path.insert(0,str(Path(__file__).parent))
from nell_hand_pose import BODY,DIGITS,FINGERS,landmarks,linear_map,var,unit
from nell_spine import helper,angles,ROT
from nell_controls import path
from humanoid_hand import OPTIONS,PULLS,terms,load,solve

INPUT='Nell · Hand effort'
OUTPUT='Nell · Finger response'

def pivots(s,body,model,axes):
    view=bpy.context.view_layer
    selected=list(bpy.context.selected_objects)
    prev=view.objects.active
    hidden=body.hide_get()
    old={b.name:np.array(b.matrix_local) for b in body.data.bones}
    try:
        bpy.ops.object.select_all(action='DESELECT')
        body.hide_set(False)
        body.select_set(True)
        view.objects.active=body
        bpy.ops.object.mode_set(mode='EDIT')
        edit=body.data.edit_bones
        for side in 'LR':
            h=edit['hand.'+side]
            for i,digit in enumerate(DIGITS):
                k=digit+' Base.'+side
                finger=edit[k]
                bridge=edit.new(digit+' metacarpal.'+side)
                bridge.parent=h
                bridge.head=finger.head.lerp(h.head,model['metacarpal_fraction'][i])
                bridge.tail=finger.head
                bridge.align_roll(Vector(axes[side][i]))
                bridge.head_radius=bridge.tail_radius=.002
                bridge.use_deform=False
                body.data.collections['Fingers'].assign(bridge)
                finger.parent=bridge
                finger.use_connect=True
    finally:
        if bpy.context.mode=='EDIT_ARMATURE':bpy.ops.object.mode_set(mode='OBJECT')
        body.select_set(False)
        body.hide_set(hidden)
        for ob in selected:ob.select_set(True)
        view.objects.active=prev
    assert max(abs(np.array(body.data.bones[n].matrix_local)-v).max() for n,v in old.items())<1.e-5

def response(s):
    if INPUT in s.objects:return
    m=load()
    raw=s.objects[FINGERS]
    body=s.objects[BODY]
    effort=bpy.data.objects.new(INPUT,None)
    out=bpy.data.objects.new(OUTPUT,None)
    for ob in (effort,out):
        s.collection.objects.link(ob)
        ob.empty_display_size=.013
        ob.hide_render=True
    out.hide_set(True)
    axes={side:[p[3][0] for p in landmarks(s,side)] for side in 'LR'}
    pivots(s,body,m,axes)
    for side in ['.L','.R']:
        channels=dict(OPTIONS)
        for name in DIGITS[1:]:
            channels.update({name+' '+k:(0.,hint) for k,hint in PULLS.items()})
        for n,(lo,hint) in channels.items():
            v=.55 if n=='Passive follow' else 0.
            effort[n+side]=v
            effort.id_properties_ui(n+side).update(min=lo,max=1.,default=v,description=hint)
    # Redirect the existing skin, bone and leather consumers before installing
    # new drivers. The original controls and their animation stay editable.
    for name in raw.keys():out[name]=0.
    for holder in [body,*bpy.data.shape_keys]:
        if not holder.animation_data:continue
        for curve in holder.animation_data.drivers:
            for x in curve.driver.variables:
                for v in x.targets:
                    if v.id==raw:v.id=out
    for k in raw.keys():
        name,side=k[:-2],k[-2:]
        digit,j=name.split()
        i=DIGITS.index(digit)
        curve=out.driver_add(path(k))
        linear_map(curve)
        d=curve.driver
        d.type='SCRIPTED'
        var(d,'direct',raw,k)
        add=['direct']
        for idx,(control,amount) in enumerate(terms(m,i,j).items()):
            tok='a'+str(idx)
            var(d,tok,effort,control+side)
            add.append(f'{amount:.6g}*{tok}')
        if i and j!='Spread':
            var(d,'w',effort,'Wrist extension'+side)
            var(d,'p',effort,'Passive follow'+side)
            add.append(str(m['flexors'][j][-1])+'*w*p')
        d.expression='min(1,max(-1,'+'+'.join(add)+'))'
        assert d.is_simple_expression
    for side in 'LR':
        sign=1. if side=='L' else -1.
        h=body.pose.bones['hand.'+side]
        dorsal=unit(np.mean(axes[side][1:],0))
        hinge=unit(np.cross(np.array(h.bone.tail_local-h.bone.head_local),dorsal))
        angles(helper(s,h,'Carpus · '+side),effort,h.bone,
               {'Wrist extension.'+side:radians(m['wrist'][0])*hinge@ROT,
                'Wrist deviation.'+side:sign*radians(m['wrist'][1])*dorsal@ROT})
        cup=s.objects['arm'+side+' · Fitted palm'].data.shape_keys.key_blocks['Cup']
        d=next(c.driver for c in cup.id_data.animation_data.drivers if c.data_path==cup.path_from_id('value'))
        var(d,'arch',effort,'Cup.'+side)
        d.expression='max(-1,min(1,arch+.55*outer+.3*ring))'
        for i,digit in enumerate(DIGITS):
            pb=body.pose.bones[digit+' metacarpal.'+side]
            pb.rotation_mode='XYZ'
            if i==0:
                for j,a in enumerate(m['opposition']):
                    fc=pb.driver_add('rotation_euler',j)
                    linear_map(fc)
                    d=fc.driver
                    d.type='SCRIPTED'
                    var(d,'u',effort,'Oppose.'+side)
                    d.expression='u*%.8g'%radians(a*(-1.,-sign,-sign)[j])
            elif m['cupping'][i]:
                fc=pb.driver_add('rotation_euler',0)
                linear_map(fc)
                d=fc.driver
                d.type='SCRIPTED'
                var(d,'a',effort,'Cup.'+side)
                var(d,'g',effort,'Grip.'+side)
                d.expression='min(1,a+.5*g)*%.8g'%radians(-m['cupping'][i])
    for ob in (body,effort,out):ob.update_tag()
    bpy.context.view_layer.update()

def standing(s):
    """Low amplitude resting tone, with a separate release through the little finger."""
    from math import cos,pi
    ob=s.objects[INPUT]
    for fr in range(1,290):
        t=(fr-97)/192
        a=max(-2*t,0.)**2
        breath=.5+.5*cos(4*pi*t-1.1)
        for name,v in [('Grip',.055+.13*a+.018*breath),('Wrist extension',.08+.023*breath),
                       ('Cup',.11+.07*a),('Oppose',.067+.06*a),('Little FDP',.043+.035*breath),
                       ('Ring FDS',.038+.016*cos(4*pi*t-.53)),('Fan',-.072+.04*a)]:
            k=name+'.L'
            ob[k]=v
            ob.keyframe_insert(data_path=path(k),frame=fr,group='Resting hand')
    ob.update_tag()
    s.frame_set(1)

