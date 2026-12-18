"""Blender construction utilities for reusable attachment-driven deformation.

An attachment is a point in armature bind space, in metres. Bone parenting
keeps the gauge valid through FK, IK and retargeted actions. Driver inputs
are only the endpoints and optional muscle effort. No scripts on playback.
"""
from dataclasses import dataclass
import bpy
from mathutils import Vector, Matrix
import numpy as np


@dataclass(frozen=True)
class Site:
    bone: str
    point: tuple


@dataclass(frozen=True)
class Pull:
    label: str
    lower: Site
    upper: Site
    # Unit reference for radius change, as a fraction of rest radius.
    limit: float = .058


def attachment(arm,collection,label,site):
    bone=arm.data.bones[site.bone]
    obj=bpy.data.objects.new(label,None)
    collection.objects.link(obj)
    obj.parent=arm
    obj.parent_type='BONE'
    obj.parent_bone=site.bone
    # A Blender bone parent uses the tail for its local origin.
    frame=bone.matrix_local.copy()
    frame.translation=bone.tail_local
    obj.matrix_parent_inverse=Matrix.Identity(4)
    obj.location=frame.inverted()@Vector(site.point)
    obj.empty_display_type='SPHERE'
    obj.empty_display_size=.0031
    obj.hide_render=obj.hide_select=True
    obj.hide_set(True)
    return obj


def gauge(arm,collection,line):
    lo,hi=line.lower,line.upper
    length=(Vector(hi.point)-Vector(lo.point)).length
    assert length>1.e-5 and line.limit>0
    a=attachment(arm,collection,'Origin · '+line.label,lo)
    b=attachment(arm,collection,'Insertion · '+line.label,hi)
    a['span']=length
    a['limit']=line.limit
    return a,b


def field(ob,arm,label,bind,offset,sensors,effort=None,gain=0.):
    """Install a signed corrective in armature space, bind and offset in metres.

    For a cylinder of fixed volume, radius scales as sqrt(L0/L).
    A positive effort adds tone even under nearly isometric loading.
    Mesh response is clipped at artistic bounds, with constant mesh topology.
    """
    assert bind.shape==offset.shape==(len(ob.data.vertices),3)
    assert np.isfinite(offset).all()
    local=np.array(ob.matrix_world.inverted()@arm.matrix_world)
    p=(bind+offset)@local[:3,:3].T+local[:3,3]
    if not ob.data.shape_keys:ob.shape_key_add(name='Basis',from_mix=False)
    keys=ob.data.shape_keys.key_blocks
    assert label not in keys
    key=ob.shape_key_add(name=label,from_mix=False)
    key.data.foreach_set('co',p.astype('f').ravel())
    key.slider_min=-1.
    d=key.driver_add('value').driver
    d.type='SCRIPTED'
    x=d.variables.new()
    x.type='LOC_DIFF'
    x.name='ell'
    a,b=sensors
    for target,point in zip(x.targets,sensors):
        target.id=point
        target.transform_space='WORLD_SPACE'
    # Uniform scene scale may change on import.
    scale=d.variables.new()
    scale.name='unit'
    scale.type='TRANSFORMS'
    scale.targets[0].id=arm
    scale.targets[0].transform_type='SCALE_AVG'
    scale.targets[0].transform_space='WORLD_SPACE'
    expr='(sqrt(%.10g*abs(unit)/max(ell,0.000001))-1)/%.7g'%(a['span'],a['limit'])
    if effort:
        v=d.variables.new()
        v.type='SINGLE_PROP'
        v.name='act'
        v.targets[0].id=effort[0]
        v.targets[0].data_path='["'+bpy.utils.escape_identifier(effort[1])+'"]'
        expr+='+%.6g*act'%gain
    d.expression='max(-1,min(1,'+expr+'))'
    assert d.is_simple_expression
    return key


def patch(points,start,end,outward,width,depth,excursion,drag):
    """Smooth fibre-aligned displacement with a wide, weaker peripheral pull.

    Points, attachment coordinates, widths and displacements share one unit.
    The target strip is on the fitted surface and may be offset from the line
    of action underneath. Centre gathers longitudinally and lifts radially.
    """
    axis=np.subtract(end,start).astype(float)
    length=np.linalg.norm(axis)
    axis/=length
    normal=np.array(outward,dtype=float)
    normal-=axis*normal.dot(axis)
    normal/=np.linalg.norm(normal)
    tangent=np.cross(axis,normal)
    d=points-start
    t=(d@axis)/length
    transverse=(d@tangent/width)**2+(d@normal/depth)**2
    fade=np.sin(np.pi*np.clip(t,0.,1.))**2
    body=fade*np.exp(-transverse)
    sheet=fade*np.exp(-.46*transverse)
    return np.outer(body,excursion*normal)+np.outer(sheet*(.5-t),drag*axis)

