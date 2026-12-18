"""Generate Nell's editable gameplay body study from the Blender cast library.
Run with Blender 5 in background mode. Append -- --check to test the saved rig.
"""
from math import radians, cos, sin, tau
from pathlib import Path
import sys

import bpy
import numpy as np
from mathutils import Matrix, Vector

ART = Path(__file__).resolve().parent
FILE = ART / "Nell-Yard.blend"
NAME = "Nell · Yard"
SKELETON = "Support"
SIDES = {"L": 1, "R": -1}
PIECES = {"body", "skirt", "legL", "legR", "armL", "armR", "head", "sword"}


def point(cm):
    return Vector(cm) * .01


def coords(mesh):
    co = np.empty(len(mesh.vertices) * 3, dtype=np.float32)
    mesh.vertices.foreach_get("co", co)
    return co.reshape((-1, 3)) * 100


def ease(a, b, z):
    u = np.clip((z - a) / (b - a), 0., 1.)
    return u*u*(3.-2.*u)


def paint(obj, key):
    # Smooth across shared dress panels, trim and embroidery by position.
    # Quantize pairs at each layer so a vertex's total stays exactly one.
    x, y, z = coords(obj.data).T
    weights = {}
    if key == "body":
        base = ease(99., 110., z)
        lower = ease(109., 122., z)
        upper = ease(120., 135., z)
        weights = {"pelvis": 1-base, "lumbar": base-lower,
                   "ribs": lower-upper, "sternum": upper}
        for side, sign in SIDES.items():
            cap = .86*ease(5., 14., sign*y)*ease(123., 137., z)
            for name in ("lumbar", "ribs", "sternum"):
                weights[name] *= 1-cap
            weights["clavicle."+side] = cap
    elif key.startswith("arm"):
        side = key[-1]
        # The inner seam moves with the yoke. Allow the outer puff to rotate
        # with the arm while its top is gathered under the shoulder.
        cap = ease(127., 139., z)*(1.-.6*ease(14., 22., abs(y)))
        seam = cap*.36*(1.-ease(8., 14., abs(y)))
        elbow = ease(113., 102., z)
        hand = ease(92., 85., z)
        weights = {"sternum": seam, "clavicle."+side: cap-seam,
                   "upper_arm."+side: 1-cap-elbow, "forearm."+side: elbow-hand,
                   "hand."+side: hand}
    elif key.startswith("leg"):
        side = key[-1]
        knee = ease(55., 43., z)
        boot = ease(14., 7., z)
        weights = {"thigh."+side: 1-knee, "shin."+side: knee-boot, "boot."+side: boot}
    elif key == "head":
        neck = ease(141., 146.5, z)
        head = ease(146.5, 149., z)
        # Hair and pendants can hang well below the shoulders. Use the
        # original per-face finish tags to distinguish these from the neck.
        mesh = obj.data
        tags = np.empty(len(mesh.polygons), dtype=np.int32)
        starts = np.empty_like(tags)
        indices = np.empty(len(mesh.loops), dtype=np.int32)
        mesh.attributes["orra_tag"].data.foreach_get("value", tags)
        mesh.polygons.foreach_get("loop_start", starts)
        mesh.loops.foreach_get("vertex_index", indices)
        fixed = ~np.isin(tags & 255, [5, 11])
        rigid = indices[np.repeat(fixed, np.diff(np.append(starts, len(indices))))]
        neck[rigid] = head[rigid] = 1
        weights = {"sternum": 1-neck, "neck": neck-head, "head": head}
    else:
        weights = {"pelvis" if key == "skirt" else "hand.R": np.ones_like(z)}
    arrays = np.stack(list(weights.values()))
    assert arrays.min() >= -1e-6 and abs(arrays.sum(axis=0)-1.).max() < 1e-5
    cumulative = np.rint(np.cumsum(arrays, axis=0)*256).astype(np.int32)
    assert (cumulative[-1] == 256).all()
    prior = 0
    for name, total in zip(weights, cumulative):
        values = total-prior
        prior = total
        group = obj.vertex_groups.new(name=name)
        for level in np.unique(values):
            if level:
                group.add(np.flatnonzero(values == level).tolist(), float(level)/256., "REPLACE")


def make():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.name = NAME
    scene.unit_settings.system = "METRIC"
    scene.render.fps = 30
    with bpy.data.libraries.load(str(ART/"cast.blend"), link=False) as (src, dst):
        dst.objects = [name for name in src.objects if name.startswith("nell.")]
    pieces = {o["part"]:o for o in dst.objects}
    assert pieces.keys() == PIECES
    model = bpy.data.collections.new("Nell · Gameplay meshes")
    scene.collection.children.link(model)
    for ob in pieces.values():
        model.objects.link(ob)
        assert not ob.vertex_groups and ob.matrix_world.is_identity
    arm = bpy.data.armatures.new(NAME)
    rig = bpy.data.objects.new(NAME, arm)
    scene.collection.objects.link(rig)
    bpy.context.view_layer.objects.active = rig
    rig.select_set(True)
    rig.show_in_front = True
    arm.display_type = "STICK"
    rig["Read me"] = "Pose mode. Pelvis rotates independently. Translate root to move everything. Rotate lumbar, ribs, sternum and either clavicle. Alt-R restores selected rotations."
    labels = {}
    bpy.ops.object.mode_set(mode="EDIT")
    def bone(name, a, b, parent=None, label=SKELETON):
        o = arm.edit_bones.new(name)
        o.head, o.tail = point(a), point(b)
        labels[name] = label
        if parent:
            o.parent = arm.edit_bones[parent]
            o.use_connect = (o.head - o.parent.tail).length < 1.e-5
        o.use_deform = name != "root"
        return o
    bone("root", (0,0,0), (14,0,0))
    # Two branches around the same waist anchor. The chest follows the
    # pelvis translation and the root's heading, with its own angular chain.
    bone("pelvis", (0,0,99), (0,0,86), "root")
    bone("lumbar", (0,0,99), (0,0,110), "root")
    bone("ribs", (0,0,110), (0,0,122), "lumbar")
    bone("sternum", (0,0,122), (0,0,135), "ribs")
    bone("neck", (0,0,135), (.2,0,143.3), "sternum", "Head")
    bone("head", (.2,0,143.3), (0,0,158), "neck", "Head")
    for side, sign in SIDES.items():
        shoulder = (-1, 15.75*sign, 135.6)
        elbow = (-3.88, 21.915*sign, 107.7)
        wrist = (8.015, 26.673*sign, 88.668)
        bone("clavicle."+side, (4, 1.4*sign, 136), shoulder, "sternum", "Shoulders")
        bone("upper_arm."+side, shoulder, elbow, "clavicle."+side, "Arms")
        bone("forearm."+side, elbow, wrist, "upper_arm."+side, "Arms")
        bone("hand."+side, wrist, (11.415, 26.673*sign, 78.668), "forearm."+side, "Arms")
        hip, knee, ankle = (0, 8.8*sign, 86), (1.2, 8.8*sign, 49.3), (-.8, 8.8*sign, 10)
        bone("thigh."+side, hip, knee, "pelvis", "Legs")
        bone("shin."+side, knee, ankle, "thigh."+side, "Legs")
        bone("boot."+side, ankle, (13,8.8*sign,3), "shin."+side, "Legs")
    bpy.ops.object.mode_set(mode="OBJECT")
    groups = {label:arm.collections.new(label) for label in dict.fromkeys(labels.values())}
    for name, group in labels.items():
        pb = rig.pose.bones[name]
        pb.rotation_mode = "XYZ"
        pb.lock_scale = (True,)*3
        pb.lock_location = (name not in ("pelvis", "root"),)*3
        groups[group].assign(pb.bone)
        pb.bone.color.palette = ("THEME04" if name.endswith(".L") else
                                 "THEME01" if name.endswith(".R") else "THEME03")
    follow = rig.pose.bones["lumbar"].constraints.new(type="COPY_LOCATION")
    follow.name = "Share belt translation"
    follow.target, follow.subtarget = rig, "pelvis"
    follow.owner_space = follow.target_space = "POSE"
    for key, ob in pieces.items():
        paint(ob,key)
        ob.parent = rig
        mod = ob.modifiers.new("Nell · volume preserving skin", "ARMATURE")
        mod.object = rig
        mod.use_deform_preserve_volume = True
        ob.hide_select = True
    return rig, pieces

def validate(rig, pieces):
    assert set(pieces) == PIECES
    pb = rig.pose.bones
    bpy.context.view_layer.update()
    def evaluated(name):
        eval_obj = pieces[name].evaluated_get(bpy.context.evaluated_depsgraph_get())
        return coords(eval_obj.data)
    reference = {}
    for name, ob in pieces.items():
        bind = coords(ob.data)
        assert np.max(abs(evaluated(name)-bind)) < .001, f"Rest mismatch {name}"
        if name in ("body", "armL", "armR", "legL", "skirt", "head"):
            reference[name] = bind
    def delta(name):
        return np.linalg.norm(evaluated(name)-reference[name], axis=1)
    def restore():
        for bone in pb:
            bone.matrix_basis = Matrix.Identity(4)
        bpy.context.view_layer.update()
    def pivot(name, index, value):
        restore()
        pb[name].rotation_euler[index] = radians(value)
        bpy.context.view_layer.update()
    pivot("pelvis", 1, 14)
    assert delta("legL").max() > 2.0 and delta("skirt").max() > 4.0
    belt = reference["body"][:,2] < 101
    assert delta("body")[belt].max() > 2.0
    assert delta("head").max() < .001 and delta("armL").max() < .001
    pb["pelvis"].location[0] = .035
    bpy.context.view_layer.update()
    assert (pb["pelvis"].head-pb["lumbar"].head).length < .00001
    assert abs(delta("head").max()-3.5) < .001
    for side in SIDES:
        pivot("clavicle."+side, 0, 12)
        other = "L" if side == "R" else "R"
        shift = delta("arm"+side).max()
        yoke = delta("body").max()
        print(f"Shoulder {side}   sleeve {shift:.2f} cm   yoke {yoke:.2f} cm")
        assert shift > 2 and yoke > 1 and delta("arm"+other).max() < .001
        assert delta("legL").max() < .001 and delta("head").max() < .001
        assert (pb["clavicle."+side].tail-pb["upper_arm."+side].head).length < .00001
    for name in ("lumbar","ribs","sternum"):
        pivot(name, 2, 8)
        assert delta("body").max() > 1
        assert delta("head").max() > 2 and delta("legL").max() < .001
        assert delta("armR").max() > 2 and delta("skirt").max() < .001
    pivot("upper_arm.L", 1, 12)
    assert delta("armL").max() > 1 and delta("body").max() < .001
    restore()
    print("PASS",len(pieces),"mesh parts,",len(pb),"controls,",sum(len(p.data.vertices) for p in pieces.values()),"vertices")


def widget(pb, points, edges):
    # A custom shape needs no scene instance. Place geometry in the control's
    # bind frame so its drawn position can differ from the rotation centre.
    inverse = pb.bone.matrix_local.inverted()
    mesh = bpy.data.meshes.new("Guide · " + pb.name)
    mesh.from_pydata([inverse @ point(p) for p in points], edges, [])
    mesh.update()
    pb.custom_shape = bpy.data.objects.new(mesh.name, mesh)
    pb.use_custom_shape_bone_size = False


def setup(rig):
    # Separate handles for the two controls that share the same anchor.
    for name, z, depth, width in (("pelvis", 96, 17, 19), ("lumbar", 106, 12, 14),
                                  ("ribs", 118, 13, 15), ("sternum", 131, 16, 17)):
        xy = [(depth*cos(i*tau/40), width*sin(i*tau/40), z) for i in range(40)]
        xy.append((depth+3, 0, z))
        widget(rig.pose.bones[name], xy, [(i,(i+1)%40) for i in range(40)]+[(39,40),(40,1)])
    for side, sign in SIDES.items():
        pb = rig.pose.bones["clavicle."+side]
        p = pb.bone.tail_local * 100
        widget(pb, [pb.bone.head_local*100, p, p+Vector((0, 3*sign, 3)),
                    p+Vector((0, 6*sign, 0)), p+Vector((0, 3*sign, -3))],
               [(0,1), (1,2), (2,3), (3,4), (4,1)])
    scene = bpy.context.scene
    space = next(a.spaces.active for a in bpy.context.screen.areas if a.type=="VIEW_3D")
    space.overlay.show_floor = False
    space.overlay.show_axis_x = space.overlay.show_axis_y = False
    space.overlay.show_relationship_lines = False
    space.shading.type = "SOLID"
    space.shading.color_type = "MATERIAL"
    space.shading.show_cavity = True
    space.region_3d.view_perspective = "ORTHO"
    space.region_3d.view_rotation = Vector((-1.,-.41,-.09)).to_track_quat("-Z","Y")
    space.region_3d.view_location = Vector((0,0,1.145))
    space.region_3d.view_distance = 1.26
    bpy.ops.object.mode_set(mode="POSE")
    bpy.ops.pose.select_all(action="DESELECT")
    rig.data.bones.active = rig.data.bones["sternum"]
    rig.pose.bones["sternum"].select = True
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(filepath=str(FILE), compress=True)


if __name__ == "__main__":
    if not bpy.app.background:
        raise RuntimeError("Build the rig in a fresh background Blender session.")
    if "--check" in sys.argv:
        bpy.ops.wm.open_mainfile(filepath=str(FILE))
        controls = bpy.data.objects[NAME].pose.bones
        assert len(controls) == 21
        assert {p.name for p in controls if p.custom_shape} == {
            "pelvis", "lumbar", "ribs", "sternum", "clavicle.L", "clavicle.R"
        }
        validate(bpy.data.objects[NAME], {o["part"]:o for o in bpy.context.scene.objects if o.type=="MESH"})
    else:
        rig, pieces = make()
        validate(rig, pieces)
        setup(rig)
