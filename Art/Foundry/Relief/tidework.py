"""Author and publish the one-way outfall, its fixed frame and the inlet.

Run under Maya's interpreter. The two saved binary scenes are the source
for readback. The USD review copy is a neutral external geometry witness.
Only the pressure solver owns the angle during play.
"""
from collections import Counter
from pathlib import Path
from math import sin,cos,radians,dist
import importlib,json,sys,traceback
import maya.standalone
maya.standalone.initialize(name="python")
import maya.api.OpenMaya as om
from maya import cmds
import assay
assay.cmds=cmds
assay.om=om

KINDS=('Tideiron','Tideseat','Twinbank')
GATE='OutfallHinge'
DRIVE='WetSpindle.openRadians'
def xyz(root):
    for path in sorted(cmds.listRelatives(root,allDescendents=True,fullPath=True,type='mesh')):
        fn=assay.mesh(path)
        yield fn,fn.getPoints(om.MSpace.kWorld)

def measure(root):
    # Signed tetrahedra based at the hinge. Evaluate actual FACES after
    # reopening the scene. Degree-two moments use the full area integral.
    volume=iyy=0.
    first=om.MVector()
    edges=Counter()
    faces=0
    for fn,points in xyz(root):
        for j in range(fn.numPolygons):
            tri=fn.getPolygonVertices(j)
            a,b,c=(om.MVector(points[k]) for k in tri)
            dv=(a*(b^c))/6.
            volume+=dv
            first+=(a+b+c)*(.25*dv)
            for k in (1,2):
                iyy+=dv*((a[k]+b[k]+c[k])**2+a[k]**2+b[k]**2+c[k]**2)/20.
            for k in range(3):
                edges[tuple(tuple(points[v])[:3] for v in (tri[k-1],tri[k]))]+=1
            faces+=1
    assert all(n==1 and edges[(b,a)]==1 for (a,b),n in edges.items())
    rho=.0072
    centre=first/volume
    result=dict(dryMassKg=rho*volume,centreCm=tuple(centre),
                inertiaKgM2=rho*iyy*1.e-4,volumeCm3=volume,faces=faces)
    print(root,result,flush=True)
    assert abs(volume-10020.5)<.00001
    assert dist(centre,(0.,-.112831,-37.179357))<.000002
    # Independent analytic reference for the surveyed ribs, lugs and
    # perimeter flanges, including inertia through their thickness.
    def box(w,d,h,y,z):
        return rho*w*d*h*1.e-4*(y*y+z*z+(d*d+h*h)/12)
    analytic=(box(86,1,73,0,-37.5)+2*(box(86,1.5,73,1.25,-37.5)-
              box(80,1.5,67,1.25,-37.5))+3*box(3,1.5,67,1.25,-37.5)+
              2*box(6,2,3.5,0,.75))
    assert abs(analytic-result['inertiaKgM2'])<.000002
    return result

def add_hinge():
    # A kinematic rig with one DOF in radians. The two meshes share it
    # as a rigid body. A smooth bind would bend the iron.
    dial=cmds.createNode('transform',name='WetSpindle')
    cmds.addAttr(dial,longName='openRadians',attributeType='double',minValue=radians(-68.),
                 maxValue=0.,keyable=True)
    joint=cmds.createNode('joint',name=GATE,parent=dial)
    cmds.transformLimits(joint,rx=(-68.,0.),erx=(True,True))
    for channel in ('translateX','translateY','translateZ','rotateY','rotateZ','scaleX','scaleY','scaleZ'):
        cmds.setAttr(joint+'.'+channel,lock=True)
    # The CAD witness is rigid. Maya USD does not traverse the children
    # of a skipped skeleton. Publish the driven body in the same spindle
    # frame and transfer the evaluated hinge rotation without a second
    # set of keys or an independently authored travel curve.
    body=cmds.createNode('transform',name='TideBody',parent=dial)
    cmds.connectAttr(joint+'.rotate',body+'.rotate')
    for channel in ('translate','scale','rotate'):
        cmds.setAttr(body+'.'+channel,lock=True)
    for level in assay.required:
        cmds.parent('Tideiron'+level,body)
    for deg in (-68.,0.):
        cmds.setDrivenKeyframe(GATE+'.rotateX',currentDriver=DRIVE,driverValue=radians(deg),
                               value=deg,inTangentType='linear',outTangentType='linear')
    cmds.setAttr(DRIVE,0.)
    cmds.select(clear=True)

def verify_hinge():
    def p(root):return [tuple(v)[:3] for f,points in xyz(root) for v in points]
    def n(root):return [tuple(v) for f,points in xyz(root) for v in f.getNormals(om.MSpace.kWorld)]
    peak=normal_error=0.
    count=0
    frames=[]
    for lev in assay.required:
        root='Tideiron'+lev
        flat,ns=p(root),n(root)
        for degrees in list(range(0,-69,-1))+[-32.762,-.004,0.]:
            a=radians(degrees)
            cmds.setAttr(DRIVE,a)
            assert abs(cmds.getAttr(GATE+'.rotateX')-degrees)<.00001
            moved,now=p(root),n(root)
            ss,cs=sin(a),cos(a)
            def turn(x,y,z):return (x,y*cs-z*ss,y*ss+z*cs)
            assert len(moved)==len(flat) and len(ns)==len(now)
            peak=max(peak,max(dist(turn(*u),v) for u,v in zip(flat,moved)))
            normal_error=max(normal_error,max(dist(turn(*u),v) for u,v in zip(ns,now)))
            count+=len(moved)
            if lev=='Near':
                frames.append({'angleRad':a,'axisX':(cs,ss)})
            # Iron cannot enter the masonry or cut through the seat.
            assert max(y for x,y,z in moved if z < -1.01)<=2.00001
            assert max(y for x,y,z in moved)<4
    assert peak<.00004 and normal_error<2e-6
    print('Hinge',count,'vertex checks. Peak position',peak,'cm, peak normal',normal_error,flush=True)
    return frames

def save(scene):
    cmds.file(rename=str(scene.resolve()))
    cmds.file(save=True,type="mayaBinary",force=True)

def prepare(target,grate):
    import tideiron,tideseat,twinbank
    twinbank.GRATE=next(q['values'] for q in json.loads(grate.read_text())['resources'] if q['id']=='TwinBank')
    assay.author('Twinbank',twinbank)
    save(target/'Twinbank.mb')
    assay.author('Tideseat',tideseat)
    save(target/'Collar.mb')
    assay.author('Tideiron',tideiron)
    cmds.file(str(target/'Collar.mb'),i=True,defaultNamespace=True,executeScriptNodes=False,prompt=False)
    add_hinge()
    result=take(KINDS[:2])
    save(target/'Tidegate.mb')
    return result

def take(names):
    return [assay.extract(name+level) for name in names for level in assay.distances(name)]

def open_scene(path):
    cmds.file(new=True,force=True)
    cmds.file(str(path.resolve()),open=True,prompt=False,executeScriptNodes=False,force=True)
    cmds.currentUnit(linear='cm',angle='deg')
    cmds.upAxis(axis='z',rotateView=True)
def stage_check(dst,angle):
    cmds.setAttr(DRIVE,angle)
    # Read the neutral geometry through a second exporter. Arnold and
    # runtime graphs stay attached to the original Maya scene.
    cmds.loadPlugin('mayaUsdPlugin',quiet=True)
    from pxr import Usd,UsdGeom
    cmds.select('WetSpindle','TideseatNear','TideseatStreet',replace=True)
    path=dst/('Tidegate.usdc' if angle==0. else 'Tidegate-open.usdc')
    cmds.mayaUSDExport(file=str(path),selection=True,mergeTransformAndShape=True,
                       shadingMode='none',exportUVs=True,exportVisibility=True,exportSkels='none')
    stage=Usd.Stage.Open(str(path))
    assert stage and str(UsdGeom.GetStageUpAxis(stage))=='Z'
    assert abs(UsdGeom.GetStageMetersPerUnit(stage)-.01)<1.e-8
    meshes={str(v.GetName()):UsdGeom.Mesh(v) for v in stage.Traverse() if v.IsA(UsdGeom.Mesh)}
    n=0
    expected=set()
    for name in KINDS[:2]:
        for lod in assay.required:
            for fn,q in xyz(name+lod):
                key=fn.fullPathName().split('|')[-2]
                expected.add(key)
                mesh=meshes[key]
                points=mesh.GetPointsAttr().Get()
                assert len(points)==len(q)
                matrix=mesh.ComputeLocalToWorldTransform(Usd.TimeCode.Default())
                from pxr import Gf
                peak=max(dist(tuple(x)[:3],tuple(matrix.Transform(Gf.Vec3d(*y)))) for x,y in zip(q,points))
                assert peak<.00003,(key,peak,angle)
                assert all(s==3 for s in mesh.GetFaceVertexCountsAttr().Get())
                assert len(mesh.GetFaceVertexIndicesAttr().Get())==3*fn.numPolygons
                assert UsdGeom.PrimvarsAPI(mesh).GetPrimvar("st").HasValue()
                n+=len(q)
    assert expected==set(meshes)
    cmds.setAttr(DRIVE,0.)
    print('Maya USD independent read',angle,n,'points,',len(meshes),'shape records, cm, Z up.',flush=True)

def run(action,source,dst,library,table,grate):
    src,dst=Path(source),Path(dst)
    dst.mkdir(parents=True,exist_ok=True)
    orig=None
    if action=='author':
        src=dst
        orig=prepare(dst,Path(grate))
    elif action!='read':raise ValueError(action)
    open_scene(src/'Twinbank.mb')
    responses=take(('Twinbank',))
    open_scene(src/'Tidegate.mb')
    first=take(KINDS[:2])
    if orig:assert first==orig
    metrics=[measure('Tideiron'+suffix) for suffix in assay.required]
    frames=verify_hinge()
    assert take(KINDS[:2])==first
    if orig:
        stage_check(dst,0.)
        stage_check(dst,radians(-47.5))
    packed,jsonText=assay.pack(Path(library),Path(table),first+responses)
    (dst/'Fittings.orra').write_bytes(packed)
    (dst/'Fittings.json').write_text(jsonText)
    (dst/'Tidegate.json').write_text(json.dumps({'plate':metrics,'test poses':frames},indent=2)+'\n')
    print(action,'metered',len(first+responses),'articulated and fixed design records',flush=True)

if __name__=='__main__':
    try:run(*sys.argv[1:])
    except Exception:
        traceback.print_exc()
        sys.exit(1)
    finally:maya.standalone.uninitialize()



