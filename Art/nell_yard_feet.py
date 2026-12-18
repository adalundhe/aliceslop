"""Editable foot rig and NV01 bind for Nell's fitted Yard boots.

Blender -b Art/Nell-Yard.blend --disable-autoexec --python-exit-code 1 -P Art/nell_yard_feet.py
Reopen the derived blend and append -- --check for independent motion checks.

Distances in this file are ankle-local cm. Landmarks and response amplitudes
are fitted art controls. They are not force measurements from a gait study.
"""
from math import radians
from pathlib import Path
import struct
import sys
import zlib

import bpy
from mathutils import Vector
import numpy as np

ART = Path(__file__).resolve().parent
sys.path.insert(0, str(ART))
from nell_yard_rig import NAME, SIDES, coords, ease

FILE = ART / "Nell-Yard-Feet.blend"
GAME = ART.parent / "AliceSlop" / "Content" / "Orra"
# Left medial is positive Y in Unreal, negative Y in Blender.
# Metatarsal extension gain, IP and DIP flexion (degrees), signed fan (degrees).
DRIVES = np.array([[1., 7., 0., -2.2], [.96, 9., 5., -.9], [.91, 9., 6., 0.],
                   [.84, 10., 6., 1.2], [.75, 11., 7., 2.6]], dtype="<f4")
TOES = ("Hallux", "Second", "Third", "Fourth", "Fifth")


def joints():
    # In this chart Y increases medially. The hallux has no middle phalanx.
    # Its duplicated IP is only for the fixed width wire record.
    return np.array([
        [-3.1, 0, -6.8], [-1.3, 0, -1.9], [4.6, 1.3, -4.7],
        [-5.4, 0, -3.9], [4.4, 2.4, -3.5],
        [11.8, 3.38, -6.8], [15.82, 2.96, -6.72], [15.82, 2.96, -6.72], [18.96, 2.44, -6.57],
        [11.94, 1.48, -6.95], [15.45, 1.29, -6.62], [17.41, 1.23, -6.97], [19.53, 1.16, -7.1],
        [11.41, -.27, -6.98], [14.71, -.32, -6.73], [16.53, -.29, -7.08], [18.68, -.15, -7.18],
        [10.8, -1.87, -6.94], [13.79, -1.90, -6.86], [15.42, -1.84, -7.17], [17.17, -1.67, -7.25],
        [10.05, -3.35, -6.84], [12.57, -3.44, -6.92], [14.01, -3.23, -7.24], [15.43, -3.06, -7.33]])


def local(obj, side):
    return (coords(obj.data).astype(float) - [-.8, 8.8*SIDES[side], 10.])*[1, -SIDES[side], 1]


def masks(v):
    x,y,z = v.T
    def bell(value):
        return np.exp(-value*value)
    heel = ease(2.,-1.,x)*ease(-5.,-9.6,z)
    arch = bell((x-4.6)/3.85)*ease(.7,-4.,z)*(.67+.33*ease(-3.,2.,y))
    plantar = ease(4.,10.8,x)*ease(-4.8,-9.3,z)
    dorsal = bell((x-10.)/6.)*bell((z+2.7)/2.7)
    rays = joints()[5:].reshape(5,4,3)
    u = ease(11.,19.,x[:,None])
    lines = (1-u)*rays[:,0,1]+u*rays[:,3,1]
    lateral = -np.square((y[:,None]-lines)/1.42)
    ray = np.exp(lateral-lateral.max(1,keepdims=True))
    ray /= ray.sum(1,keepdims=True)
    return np.column_stack((heel,arch,plantar,dorsal,ray))


def cast_legs():
    raw = (GAME / "cast.orra").read_bytes()
    if raw[:4] == b"ORZ1":
        raw = zlib.decompress(raw[8:])
    assert raw[:4] == b"ORR2"
    offset = 8
    for _ in range(struct.unpack_from("<I", raw, 4)[0]):
        name,part,n,flags = struct.unpack_from("<32s16sII", raw, offset)
        offset += 56
        if name.rstrip(b"\0") == b"nell" and part[:4] in (b"legL",b"legR"):
            rows = np.frombuffer(raw,"<f4",n*10,offset).reshape(n,10)
            yield part[3:4].decode(), np.unique(rows[:,:3],axis=0)
        offset += 40*n + (2*n//3 if flags & 1 else 0) + (8*n if flags & 2 else 0)


def export():
    data = bytearray(b"NV01")
    legs = dict(cast_legs())
    for side in ("L","R"):
        sign = SIDES[side]
        source = local(bpy.data.objects["nell.leg"+side],side)
        bind = legs[side].astype(float) - [-.8,-8.8*sign,10.]
        # Validate both point sets before storing the exact runtime floats.
        canonical = bind*[1,sign,1]
        assert len(bind)==len(source)==9664
        lookup = {tuple(p.round(4)):p for p in source}
        assert len(lookup)==len(bind)
        drift = max(abs(lookup[tuple(p.round(4))]-p).max() for p in canonical)
        assert drift<.00002
        data.extend((joints()*[1,sign,1]).astype("<f4").tobytes())
        data.extend(struct.pack("<I",len(bind)))
        fields = masks(canonical)
        assert np.all((fields>=0)&(fields<=1)) and np.allclose(fields[:,4:].sum(1),1.)
        data.extend(np.column_stack((bind,fields)).astype("<f4").tobytes())
        print(side,"NV01 bind",len(bind),"max cm drift",drift,flush=True)
    data.extend(DRIVES.tobytes())
    assert len(data)==4+2*(300+4+9664*48)+80
    (GAME / "nell_foot.orra").write_bytes(data)


def skeleton(rig):
    bpy.context.view_layer.objects.active = rig
    rig.hide_select = False
    rig.select_set(True)
    rig.show_in_front = True
    arm = rig.data
    groups = {label:arm.collections.new(label) for label in ("Foot arches","Toes","Tendons")}
    bpy.ops.object.mode_set(mode="EDIT")
    eb = arm.edit_bones
    insertions = []
    for side, sign in SIDES.items():
        suffix = "."+side
        def chart(p):
            return Vector((p[0]-.8, sign*(8.8-p[1]), 10.+p[2]))*.01

        def bone(name,a,b,parent,group="Foot arches"):
            obj = eb.new(name+suffix)
            obj.head, obj.tail = chart(a), chart(b)
            obj.parent = eb[parent+suffix]
            obj.use_deform = group!="Tendons"
            obj.align_roll(Vector((0,0,1)))
            groups[group].assign(obj)

        heel,sub,nav,ach,tib = joints()[:5]
        bone("calcaneus",sub,heel,"boot")
        bone("midfoot",sub,nav,"calcaneus")
        for label,points in zip(TOES,joints()[5:].reshape(5,4,3)):
            base,prox,dist,tip = points
            start = nav if label in TOES[:2] else (4.,-.97,-4.9)
            bone(label+".metatarsal",start,base,"midfoot")
            bone(label+".proximal",base,prox,label+".metatarsal","Toes")
            previous = label+".proximal"
            if label!="Hallux":
                bone(label+".middle",prox,dist,previous,"Toes")
                previous = label+".middle"
            bone(label+".distal",dist,tip,previous,"Toes")

        # Mobile endpoints keep the tendon lines attached during ankle,
        # hindfoot and forefoot motion. Their length is an artist's cue.
        for label,start,end,origin,target in [
            ("Achilles",(-4.2,0,16),ach,"shin","calcaneus"),
            ("Tibialis anterior",(3.4,1.,17),tib,"shin","midfoot"),
            ("Plantar fascia",heel,joints()[5],"calcaneus","Hallux.proximal"),
            ("Flexor hallucis",(-1.3,1.8,-4.1),joints()[8],"calcaneus","Hallux.distal")]:
            bone(label+".attach",end,np.add(end,(.42,0,0)),target,"Tendons")
            bone(label,start,end,origin,"Tendons")
            insertions.append((label+suffix,label+".attach"+suffix))
    bpy.ops.object.mode_set(mode="OBJECT")
    for name,anchor in insertions:
        p = rig.pose.bones[name]
        c = p.constraints.new("STRETCH_TO")
        c.target, c.subtarget = rig, anchor
        c.volume = "NO_VOLUME"
        c.rest_length = p.bone.length
        rig.data.bones[anchor].hide = True
    for group in groups.values():
        for b in group.bones:
            b.color.palette = "THEME03" if not b.use_deform else "THEME04" if b.name.endswith(".L") else "THEME01"
            rig.pose.bones[b.name].rotation_mode = "XYZ"


def paint(obj,side,v,fields):
    # Redistribute the existing ankle share only. Keep the thigh, knee
    # and shin weights exactly as authored on the gameplay figure.
    suffix = "."+side
    boot = obj.vertex_groups["boot"+suffix]
    share = np.array([sum(g.weight for g in p.groups if g.group==boot.index)
                      for p in obj.data.vertices])
    x,y,z = v.T
    mid = ease(.1,6.5,x)
    rays = ease(3.,8.7,x)
    low = ease(1.8,-3.8,z)
    parts = {"boot":1-low,"calcaneus":low*(1-mid),"midfoot":low*(mid-rays)}
    for i,(name,pts) in enumerate(zip(TOES,joints()[5:].reshape(5,4,3))):
        fraction = fields[:,4+i]*low*rays
        b = ease(pts[0,0]-3.,pts[0,0]+3.,x)
        p = np.minimum(b,ease(pts[1,0]-1.6,pts[1,0]+1.6,x))
        d = np.minimum(p,ease(pts[2,0]-1.3,pts[2,0]+1.3,x)) if i else p
        parts[name+".metatarsal"] = fraction*(1-b)
        parts[name+".proximal"] = fraction*(b-p)
        if i: parts[name+".middle"] = fraction*(p-d)
        parts[name+".distal"] = fraction*d
    w = np.stack(list(parts.values()))*share
    assert w.min()>-1.e-7 and np.max(abs(w.sum(0)-share))<1.e-6
    # Quantize cumulative weights to avoid seam differences at the welt.
    mass = np.rint(np.cumsum(w,axis=0)*1024).astype(int)
    boot.remove(np.flatnonzero(share>0).tolist())
    for name,val in zip(parts,np.diff(mass,axis=0,prepend=0)):
        group = boot if name=="boot" else obj.vertex_groups.new(name=name+suffix)
        for k in np.unique(val):
            if k: group.add(np.flatnonzero(val==k).tolist(),k/1024.,"REPLACE")


def link(rig,side,obj,path,index,expr,**props):
    d = obj.driver_add(path,index).driver
    d.type = "SCRIPTED"
    for letter,prop in props.items():
        var = d.variables.new()
        var.type = "SINGLE_PROP"
        var.name = letter
        var.targets[0].id = rig
        var.targets[0].data_path = '["'+prop+"."+side+'"]'
    d.expression = expr
    assert d.is_simple_expression,expr


def controls(rig,obj,side,v,fields):
    sign = SIDES[side]
    def control(k,lo,hi,desc):
        name = k+"."+side
        rig[name] = 0.
        rig.id_properties_ui(name).update(min=float(lo),max=float(hi),description=desc)

    def rotate(name,axis,expr,**props):
        link(rig,side,rig.pose.bones[name+"."+side],"rotation_euler",axis,
             "("+expr+")*"+str(radians(1)),**props)

    for label,lo,hi,desc in [
        ("Bank",-7,7,"Subtalar roll in degrees"),
        ("Arch",-1,1,"Active arch support and recovery"),
        ("Roll",-6,42,"Forefoot extension in degrees"),
        ("Press",0,1,"Toe flexor load inside the boot"),
        ("Spread",0,1,"Bounded toe fan within the last"),
        ("Heel",0,1,"Load at heel strike"),
        ("Ball",0,1,"Load under the metatarsal heads"),
        ("Calf",0,1,"Calf contraction and Achilles pull"),
        ("Lift",0,1,"Tibialis and extensor recruitment in swing")]:
        control(label,lo,hi,desc)
    rotate("calcaneus",2,str(sign)+"*b",b="Bank")
    rotate("midfoot",0,"1.7*a-.6*w",a="Arch",w="Ball")
    for i,name in enumerate(TOES):
        gain,pip,dip,fan = DRIVES[i]
        control(name+" MTP",-9,9,"Trim at the ball of this toe in degrees")
        control(name+" IP",-6,9,"Interphalangeal flexion trim in degrees")
        rotate(name+".proximal",0,f"{gain}*r+t",r="Roll",t=name+" MTP")
        rotate(name+".proximal",2,f"{sign*fan}*s",s="Spread")
        segment = "middle" if i else "distal"
        rotate(name+"."+segment,0,f"-{pip}*p-t",p="Press",t=name+" IP")
        if i:
            control(name+" DIP",-5,7,"Distal flexion trim in degrees")
            rotate(name+".distal",0,f"-{dip}*p-t",p="Press",t=name+" DIP")

    base = obj.shape_key_add(name="Basis",from_mix=False)
    assert len(base.data)==len(v)
    def key(name,delta,expr,**props):
        pose = obj.shape_key_add(name=name,from_mix=False)
        pos = coords(obj.data)+delta*[1,-sign,1]
        pose.data.foreach_set("co",(pos*.01).astype("f").ravel())
        pose.slider_min = -1.
        link(rig,side,pose,"value",-1,expr,**props)

    x,y,z = v.T
    heel,arch,plantar,dorsal = fields[:,:4].T
    up = np.array([0.,0.,1.])
    def bell(t):return np.exp(-t*t)
    key("Heel pad",heel[:,None]*up*.134,"h",h="Heel")
    key("Plantar pad",plantar[:,None]*up*.095,"b",b="Ball")
    key("Long arch",arch[:,None]*up*.21,".7*a-.45*b+.2*p",a="Arch",b="Ball",p="Press")
    key("Extensor tendons",dorsal[:,None]*up*.085,"t",t="Lift")
    calf = bell((z-20.)/8.5)*ease(1.,-5.,x)*ease(6.,11.,z)
    heelcord = bell((x+5.35)/1.8)*bell(y/1.37)*bell((z-3.)/5.5)
    tibialis = bell((x-4.5)/2.5)*bell((y-1.)/2.9)*bell((z-8.)/11.)
    key("Calf and heel cord",np.column_stack((-.24*calf-.09*heelcord,.034*y*calf,.15*calf)),
        "c",c="Calf")
    key("Anterior shin",tibialis[:,None]*np.array([.132,.025,.021]),"t",t="Lift")


def validate(rig):
    scene = bpy.context.scene
    for side in SIDES:
        obj = bpy.data.objects["nell.leg"+side]
        def pose():
            rig.update_tag()
            bpy.context.view_layer.update()
            return coords(obj.evaluated_get(bpy.context.evaluated_depsgraph_get()).data)
        bind = pose()
        assert np.max(abs(bind-coords(obj.data)))<.001
        def shift(name,value):
            prop = name+"."+side
            rig[prop] = float(value)
            delta = np.linalg.norm(pose()-bind,axis=1)
            rig[prop] = 0.
            assert delta.max()>.002,(name,delta.max())
            return delta
        for label in TOES:
            shift(label+" MTP",7)
            shift(label+" IP",6)
            if label!="Hallux":shift(label+" DIP",6)
        for name in ("Press","Spread","Bank","Arch","Ball","Heel","Calf","Lift"):
            shift(name,1.)
        roll = shift("Roll",24)
        assert roll.max()>1. and roll[bind[:,0]<0].max()<.001
        assert np.abs(pose()-bind).max()<.001
        print(side,"24 degree roll, max cm excursion",float(roll.max()),flush=True)
    assert scene.frame_current==1


if __name__=="__main__":
    rig = bpy.data.objects[NAME]
    if "--check" in sys.argv:
        validate(rig)
    else:
        assert Path(bpy.data.filepath).name=="Nell-Yard.blend"
        export()
        skeleton(rig)
        for side in SIDES:
            obj = bpy.data.objects["nell.leg"+side]
            v = local(obj,side)
            fields = masks(v)
            paint(obj,side,v,fields)
            controls(rig,obj,side,v,fields)
        rig["Foot controls"] = "Bank, Arch, Roll, Press, Spread, Heel, Ball, Calf and Lift. Trim each MTP, IP and DIP independently. All trims in degrees."
        validate(rig)
        bpy.ops.wm.save_as_mainfile(filepath=str(FILE),compress=True,copy=True)
