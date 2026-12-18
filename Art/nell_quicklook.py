"""Export only the visible clay facial geometry to Quick Look, at human scale.
Run with Blender in the background on Art/Nell-Clay.blend.
"""
import bpy
import numpy as np
from pathlib import Path
from mathutils import Matrix, Vector
from pxr import Usd, UsdGeom
from math import atan2

path=Path(__file__).resolve().parents[1]/'Previews'/'Nell-Head.usdz'
objects=[o for o in bpy.data.collections['head'].objects if not o.hide_render]
assert len(objects)==4
bpy.ops.object.select_all(action='DESELECT')
bounds=np.array([corner for ob in objects for corner in ob.bound_box])
origin=(bounds.min(axis=0)+bounds.max(axis=0))*.5
origin[2]=bounds[:,2].min()
# Y-up for Quick Look, profile centered in the orbit and chin above the floor.
view=bpy.data.objects['Face'].location-Vector(origin)
frame=Matrix.Rotation(-atan2(view.y,view.x),4,'Z')@Matrix.Translation(-Vector(origin))
for ob in objects:
    ob.select_set(True)
    ob.data.transform(frame)
    ob.name='Nell_'+ob.name.split()[-1]
bpy.ops.wm.usd_export(filepath=str(path),selected_objects_only=True,export_animation=False,
    export_normals=True,export_mesh_colors=False,export_uvmaps=False,export_hair=False,
    export_cameras=False,export_lights=False,generate_materialx_network=False,
    convert_orientation=True,export_global_forward_selection='NEGATIVE_Z',export_global_up_selection='Y')
stage=Usd.Stage.Open(str(path))
meshes=[UsdGeom.Mesh(p) for p in stage.Traverse() if p.IsA(UsdGeom.Mesh)]
assert len(meshes)==len(objects)
print('Nell head',sum(len(m.GetFaceVertexCountsAttr().Get()) for m in meshes),'triangles')
