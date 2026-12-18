# Check only shape and lighting of head mesh with no UVs.
import bpy,sys,math
from pathlib import Path
ART=Path(__file__).resolve().parent
sys.path.insert(0,str(ART))
import cast,nell,nell_face
cast.reset_scene()
cast.parts={}
nell.m=cast
nell_face.portrait(cast)
g=cast.parts['head']
nell.fit_figure('head',g.v)
# The last two cameras include the shoulders, pleated collar and lace.
import nell_tailor
nell_tailor.make(cast)
shoulders=[]
for key in ('body','armL','armR'):
    part=cast.parts[key]
    nell.fit_figure(key,part.v)
    piece=bpy.data.meshes.new(key)
    piece.from_pydata(part.v,[],part.f)
    piece.polygons.foreach_set('use_smooth',part.smooth)
    garment=bpy.data.objects.new(key,piece)
    bpy.context.scene.collection.objects.link(garment)
    garment.hide_render=True
    shoulders.append(garment)
mesh=bpy.data.meshes.new('Cast')
mesh.from_pydata(g.v,[],[f for f,t in zip(g.f,g.finishes) if (t&255) not in (7,8,14)])
mesh.polygons.foreach_set('use_smooth',[True]*len(mesh.polygons))
ob=bpy.data.objects.new('Head',mesh)
scene=bpy.context.scene
scene.collection.objects.link(ob)
scene.world=bpy.data.worlds.new('Light')
scene.world.color=(.15,.15,.15)
scene.view_settings.view_transform='AgX'
# Measure the template at brow level and directly above the ears.
from mathutils import Vector
from mathutils.bvhtree import BVHTree
tree=BVHTree.FromPolygons(g.v,[f for f,t in zip(g.f,g.finishes) if t==11])
def ray(start,direction):
    # Report head measurements in the source landmark frame.
    lift=Vector((0,0,nell.HEAD_DROP_MM*.001))
    hit=tree.ray_cast(Vector(start)-lift,Vector(direction),.5)[0]
    return hit+lift if hit is not None else None
length=max(ray((.2,0,z/1000),(-1,0,0)).x for z in range(1592,1604))-min(ray((-.2,0,z/1000),(1,0,0)).x for z in range(1574,1613))
breadth=max(ray((x/1000,.2,z/1000),(0,-1,0)).y-ray((x/1000,-.2,z/1000),(0,1,0)).y for x in range(-42,21,2) for z in range(1596,1632,2))
print('Nell vault estimates mm',round(length*1000,2),round(breadth*1000,2))
# Measure transverse sections in the rest mesh. Sample behind the chin
# tip so its forward projection can be checked independently of its width.
for label,x,z in [('cheek',30,1554),('jaw',31,1510),('chin',65,1496),('nape',-32,1480)]:
    lo,hi=[ray((.001*x,s*.12,.001*z),(0,-s,0)) for s in (-1,1)]
    print('Nell',label,'width mm',round((hi.y-lo.y)*1000,2))
print('Nell chin at 1499 mm, X',round(ray((.14,0,1.499),(-1,0,0)).x*1000,2))
sections=[v.y for v in g.v if v.z<1.375]
print('Nell shoulder span mm',round(1000*(max(sections)-min(sections)),2))
# A tabletop section in the same neutral posture as the orthographic set.
# Keep a single matte surface, no hair, and no lights or rig in the archive.
def export_bust():
    import bmesh
    from mathutils import Matrix
    from pxr import Usd,UsdGeom
    print('Nell posterior X in mm at 1480, 1500, 1515',
        [round(ray((-.2,0,z/1000),(1,0,0)).x*1000,2) for z in (1480,1500,1515)])
    bpy.ops.object.select_all(action='DESELECT')
    plaster=bpy.data.materials.new('Nell plaster')
    plaster.diffuse_color=(.42,.393,.359,1)
    plaster.roughness=.78
    anatomy='--shoulders' in sys.argv
    base=1.324 if anatomy else 1.256
    pieces=[ob] if anatomy else [ob]+shoulders
    for piece in pieces:
        piece.hide_render=False
        piece.data.materials.clear()
        piece.data.materials.append(plaster)
        bm=bmesh.new()
        bm.from_mesh(piece.data)
        if anatomy:
            edges=[e for e in bm.edges if e.is_boundary and all(abs(v.co.z-base)<.0001 for v in e.verts)]
            assert len(edges)==200
            bmesh.ops.holes_fill(bm,edges=edges)
        if piece!=ob:
            cut=bmesh.ops.bisect_plane(bm,geom=list(bm.verts)+list(bm.edges)+list(bm.faces),
                dist=.000001,plane_co=(0,0,base),plane_no=(0,0,1),clear_inner=True)
            edges=[e for e in cut['geom_cut'] if isinstance(e,bmesh.types.BMEdge) and e.is_boundary]
            if edges:bmesh.ops.holes_fill(bm,edges=edges)
        bmesh.ops.delete(bm,geom=[v for v in bm.verts if not v.link_faces],context='VERTS')
        bmesh.ops.triangulate(bm,faces=list(bm.faces))
        bm.to_mesh(piece.data)
        bm.free()
        piece.data.transform(Matrix.Translation((0,0,-base)))
        piece.select_set(True)
    path=ART.parent/'Previews'/('Nell-Shoulders.usdz' if anatomy else 'Nell-Bust.usdz')
    bpy.ops.wm.usd_export(filepath=str(path),selected_objects_only=True,export_animation=False,
        export_normals=True,export_mesh_colors=False,export_uvmaps=False,export_hair=False,
        export_cameras=False,export_lights=False,generate_materialx_network=False,
        convert_orientation=True,export_global_forward_selection='NEGATIVE_Z',export_global_up_selection='Y')
    stage=Usd.Stage.Open(str(path))
    meshes=[UsdGeom.Mesh(p) for p in stage.Traverse() if p.IsA(UsdGeom.Mesh)]
    assert len(meshes)==len(pieces)
    print('Nell bust',sum(len(m.GetFaceVertexCountsAttr().Get()) for m in meshes),'triangles')

if '--bust' in sys.argv or '--shoulders' in sys.argv:
    export_bust()
else:
    scene.render.engine='CYCLES'
    scene.cycles.samples=16
    scene.cycles.use_denoising=True
    scene.render.resolution_x=1056
    scene.render.resolution_y=1060
    def point(ob):
        ob.rotation_euler=(Vector((0,0,centre))-ob.location).to_track_quat('-Z','Y').to_euler()
    bpy.ops.object.camera_add()
    cam=bpy.context.object
    cam.data.type='ORTHO'
    cam.data.ortho_scale=.246
    scene.camera=cam
    for a in (720,385,505,0,45,90,120,180,450,485):
        centre=1.491 if a==720 else 1.516 if a in (385,505) else 1.492 if a>=360 else 1.550
        cam.data.ortho_scale=.246
        scene.world.color=(.15,.15,.15)
        if a>=360:
            for ob in shoulders:ob.hide_render=(a in (385,505,720))
            cam.data.ortho_scale=.449 if a==720 else .386
            scene.world.color=(.24,.24,.24)
        theta=math.radians(a)
        cam.location=(1.105*math.cos(theta),-1.105*math.sin(theta),centre)
        point(cam)
        bpy.ops.object.light_add(type='AREA',location=(.66*math.cos(theta-1),-.66*math.sin(theta-1),2.03))
        key=bpy.context.object
        point(key)
        key.data.energy=8.8
        key.data.shape='DISK'
        key.data.size=.68
        name={0:'Front',45:'Angle',90:'Ortho',120:'Occiput',180:'Rear',450:'Shoulder',485:'Collar',385:'Foundation',505:'Foundation-Rear',720:'Shoulders'}[a]
        scene.render.filepath=str(ART.parent/'Previews'/('Nell-Sculpt-'+name+'.png'))
        bpy.ops.render.render(write_still=True)
        key.hide_render=True
