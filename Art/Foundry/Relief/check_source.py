"""Read the mounted Maya sources, compare physical properties, verify USD and exercise negative controls."""
import json,math,sys
from pathlib import Path
import tidework as t
from maya import cmds

def check_iron(source,target):
    real=next(q["values"] for q in json.loads((source/"SluiceMetal.json").read_text())["resources"] if q["id"]=="CastTideLeaf")
    stages=json.loads((target/"Tidegate.json").read_text())
    assert stages==json.loads((source/"Tidegate.json").read_text())
    assert len(stages["test poses"])==72 and len(stages["plate"])==2
    for stock in stages["plate"]:
        centre=stock["centreCm"]
        def equal(a,b):assert abs(a-b)<1.e-7,(a,b)
        equal(stock["dryMassKg"],real["massKg"])
        equal(stock["volumeCm3"]*real["solidKgM3"]*1.e-6,real["massKg"])
        equal(stock["inertiaKgM2"],real["inertiaKgM2"])
        equal(-centre[2],real["leverCm"])
        equal(-centre[1],real["outsetCm"])
    print("Measured shaft properties agree with the registered liquid solver.",flush=True)
    t.open_scene(source/"Tidegate.mb")
    # Read the approved independent USD exports without overwriting them.
    cmds.loadPlugin("mayaUsdPlugin",quiet=True)
    from pxr import Usd,UsdGeom,Gf
    for name,angle in (("Tidegate.usdc",0.),("Tidegate-open.usdc",math.radians(-47.5))):
        cmds.setAttr(t.DRIVE,angle)
        stage=Usd.Stage.Open(str(source/name))
        assert stage and str(UsdGeom.GetStageUpAxis(stage))=="Z"
        assert abs(UsdGeom.GetStageMetersPerUnit(stage)-.01)<1e-8
        meshes={str(v.GetName()):UsdGeom.Mesh(v)for v in stage.Traverse()if v.IsA(UsdGeom.Mesh)}
        vertices=triangles=0
        worst=0.
        for kind in t.KINDS[:2]:
            for lod in t.assay.required:
                for fn,world in t.xyz(kind+lod):
                    key=fn.fullPathName().split("|")[-2]
                    ref=meshes.pop(key)
                    points=ref.GetPointsAttr().Get()
                    assert len(points)==len(world)>0 and len(ref.GetFaceVertexCountsAttr().Get())==fn.numPolygons
                    assert all(q==3 for q in ref.GetFaceVertexCountsAttr().Get())
                    assert len(ref.GetFaceVertexIndicesAttr().Get())==3*fn.numPolygons
                    assert UsdGeom.PrimvarsAPI(ref).GetPrimvar("st").HasValue()
                    transform=ref.ComputeLocalToWorldTransform(Usd.TimeCode.Default())
                    peak=max(math.dist(tuple(a)[:3],tuple(transform.Transform(Gf.Vec3d(*b))))for a,b in zip(world,points))
                    assert peak<.00003,(key,name,angle,peak)
                    worst=max(peak,worst)
                    vertices+=len(world)
                    triangles+=fn.numPolygons
        assert not meshes
        print("Independent stored USD",name,vertices,"vertices",triangles,"triangles",worst,"cm",flush=True)
    cmds.setAttr(t.DRIVE,0.)
    # Only edit a transient in-memory copy after all positive reads.
    sh=next(sh for sh in cmds.ls(type='standardSurface') if cmds.attributeQuery('orraFinish',node=sh,exists=True) and cmds.getAttr(sh+'.orraFinish')==44)
    cmds.setAttr(sh+'.metalness',0.)
    try:
        t.take(t.KINDS[:2])
    except ValueError:
        print("Missing iron assignment refused.",flush=True)
    else:
        raise RuntimeError("Iron removed without a failed export")
    t.open_scene(source/"Tidegate.mb")
    link=cmds.connectionInfo(t.GATE+'.rotateX',sourceFromDestination=True)
    assert link
    cmds.disconnectAttr(link,t.GATE+'.rotateX')
    try:t.verify_hinge()
    except AssertionError:print("Disconnected mechanical driver refused.",flush=True)
    else:raise RuntimeError("Hinge driver removal escaped")
    t.open_scene(source/"Twinbank.mb")
    count=0
    for level in t.assay.required:
        mesh=t.assay.extract("Twinbank"+level)
        root="Twinbank"+level
        assert mesh[0]
        count+=1
    assert count==2
    print("Mounted twin-bank grate reopened.",flush=True)

def run():
    source,target,library,catalog=map(lambda p:Path(p).resolve(),sys.argv[1:])
    if not __debug__:raise RuntimeError("Assertions are required")
    t.run('read',source,target,library,catalog,source/'StreetGrate.json')
    check_iron(source,target)
    t.assay.run("read","Collector",target/'Fittings.orra',target/'Fittings.json',target/'collector',source/'Collector.ma')
    for p in (target,target/'collector'):
        assert (p/'Fittings.orra').read_bytes()==library.read_bytes()
        assert (p/'Fittings.json').read_bytes()==catalog.read_bytes()
    # A batch plugin can report a nominal exit after raising in shutdown.
    # Write only after all passes, including both intentional failures.
    (target/'verified').write_text('Relief, Twinbank and Collector matched.\n')
    print("All fitted meshes, standardSurface assignments and UUIDs match.",flush=True)
if __name__=="__main__":
    try:run()
    finally:t.maya.standalone.uninitialize()


