"""Rebuild an inspection scene from final engine samples, never the inverse.

Run with Autodesk mayapy. Distances are cm. The joint graph contains
sampled landmark positions, not a retargetable rig. Contact groups contain
the actual triangles evaluated on the GPU and a deterministic subset of
hair centrelines. They are visible only at their measured instant.
"""
import argparse
import hashlib
import json
import math
from pathlib import Path
import struct
import sys


def layout():
    nodes = []
    def limb(parent, *names):
        for name in names:
            nodes.append((name, parent))
            parent = name

    limb(None, "Pelvis", "Waist", "Lumbar", "Ribs", "Neck", "Head", "Skull")
    for side in ("L", "R"):
        limb("Ribs", side+"Clavicle", side+"Shoulder", side+"Elbow", side+"Wrist", side+"Palm")
        limb("Pelvis", side+"Hip", side+"Knee", side+"Ankle", side+"Toe")
        for digit in ("Thumb", "Index", "Middle", "Ring", "Little"):
            limb(side+"Wrist", *(side+digit+str(j) for j in range(3 if digit == "Thumb" else 4)))
    return nodes


def heading(p, origin, yaw):
    c, s = math.cos(yaw), math.sin(yaw)
    return (origin[0] + c*p[0] - s*p[1], origin[1] + s*p[0] + c*p[1], origin[2] + p[2])


def pose_log(path):
    names = layout()
    poses, world = {}, {}
    with path.open() as f:
        if f.readline().split() != ["OrraLandmarks","1","120","cm","Z"]:
            raise ValueError("Incompatible landmark stream")
        for line in f:
            row = list(map(float, line.split()))
            if len(row) != 5 + 3*len(names) or not all(map(math.isfinite, row)):
                raise ValueError("Invalid pose")
            frame = int(row[0])
            if row[0] != frame or (poses and frame != previous+1):
                raise ValueError("Nonconsecutive pose stream")
            if not poses:
                offset = row[1:4]
            origin = tuple(a-b for a,b in zip(row[1:4], offset))
            world[frame] = (origin, row[4])
            poses[frame] = {key: heading(row[i:i+3], *world[frame])
                            for i,(key,_) in zip(range(5,len(row),3), names)}
            previous = frame
    if len(poses)<2:
        raise ValueError("A trajectory needs at least two measurements")
    return poses, world


def read_surface(file, world):
    data = memoryview(file.read_bytes())
    if data[:4] != b"OS01":
        raise ValueError("Unexpected triangle stream")
    pos = 4
    def take(fmt):
        nonlocal pos
        v = struct.unpack_from("<"+fmt, data, pos)
        pos += struct.calcsize("<"+fmt)
        return v
    tick = 2*take("I")[0]
    head = take("12f")
    def convert():
        v = take("3f")
        x = [head[9+k]+sum(head[3*j+k]*v[j] for j in range(3)) for k in range(3)]
        if not all(map(math.isfinite,x)):
            raise ValueError("Nonfinite sample")
        return heading(x, *world[tick])
    patches, curves = {}, []
    for part in ("Thumb","Index","Middle","Ring","Little","Temple","Ear"):
        count, = take("I")
        if not 0<count<1000000:
            raise ValueError("Missing or oversized surface "+part)
        faces = []
        index = {}
        for _ in range(count):
            # Maya treats shared indices as welded. Preserve degenerate
            # triangles by giving repeated face corners distinct indices.
            tri = []
            for _ in range(3):
                xyz = convert()
                if xyz in index and index[xyz] in tri:
                    xyz = (*xyz, len(index))
                tri.append(index.setdefault(xyz,len(index)))
            faces.extend(tri)
        patches[part] = ([v[:3] for v in index],faces)
    while True:
        count, = take("I")
        if not count:
            break
        if not 2<=count<100000:
            raise ValueError("Invalid lock")
        owner,bank = take("II")
        curves.append((owner,bank,[convert() for _ in range(count)]))
    if pos!=len(data) or not curves:
        raise ValueError("Missing or trailing strand data")
    return tick, patches, curves


def build(source, out):
    import maya.cmds as cmds
    from maya.api import OpenMaya as om
    from maya.api import OpenMayaAnim as oma
    poses, origins = pose_log(source/"landmarks.txt")
    first,last=min(poses),max(poses)
    cmds.currentUnit(time="120fps", linear="cm")
    cmds.upAxis(axis="z",rotateView=True)
    cmds.playbackOptions(min=first, max=last, animationStartTime=first, animationEndTime=last)
    keys = om.MTimeArray()
    for tick in poses:
        keys.append(om.MTime(tick,om.MTime.uiUnit()))
    root=cmds.createNode("transform",name="Nell_Measurements")
    def object_id(name):
        return om.MSelectionList().add(name).getDependNode(0)

    nodes={}
    for joint, parent in layout():
        node=cmds.createNode("joint",name="Measure_"+joint,parent=nodes.get(parent,root))
        nodes[joint]=node
        cmds.setAttr(node+".radius",.18 if joint[-1].isnumeric() else .57)
        fn=om.MFnDependencyNode(object_id(node))
        for i, suffix in enumerate("XYZ"):
            values=om.MDoubleArray([p[joint][i]-(p[parent][i] if parent else 0)
                                   for p in poses.values()])
            curve=oma.MFnAnimCurve()
            curve.create(fn.findPlug("translate"+suffix,False),oma.MFnAnimCurve.kAnimCurveTL)
            curve.addKeys(keys,values,oma.MFnAnimCurve.kTangentLinear,oma.MFnAnimCurve.kTangentLinear)
    maximum=0.
    for t in [first,last]+list(range(first,last,23)):
        cmds.currentTime(t)
        for name,node in nodes.items():
            q=cmds.xform(node,q=True,ws=True,t=True)
            maximum=max(maximum, math.dist(q,poses[t][name]))
    if maximum>1.e-4:
        raise ValueError("Maya landmark reconstruction drift %.8f cm" % maximum)
    report={"frames":len(poses),"joints":len(nodes),"maximum_cm":maximum,
            "units":"cm","rate":120,"snapshots":[]}
    print("Measured",len(poses),"samples of",len(nodes),"settled landmarks; maximum error",maximum,"cm",flush=True)
    for file in sorted(source.glob("contact-*.tri")):
        tick,patches,locks=read_surface(file,origins)
        cmds.currentTime(tick)
        parent=cmds.createNode("transform",name="Metal_"+str(tick),parent=root)
        for t,value in ((tick-1,0),(tick,1),(tick+1,0)):
            cmds.setKeyframe(parent,attribute="visibility",time=t,value=value,outTangentType="step")
        samples=[]
        for name,(points,indices) in patches.items():
            transform=cmds.createNode("transform",name=name+"_"+str(tick),parent=parent)
            obj=object_id(transform)
            mesh=om.MFnMesh()
            entity=mesh.create([om.MPoint(*p) for p in points], [3]*(len(indices)//3),indices,parent=obj)
            mesh.updateSurface()
            if mesh.numPolygons!=len(indices)//3:
                raise ValueError("Triangle count changed at "+name)
            cmds.sets(transform,edit=True,forceElement="initialShadingGroup")
            # Validate a sparse set of material corners independently of the
            # skeleton. No fitted sphere is involved in this cross-check.
            geometry=mesh.getPoints(om.MSpace.kObject)
            drift=max(math.dist((geometry[i].x,geometry[i].y,geometry[i].z),points[i])
                      for i in range(0,len(points),127))
            if drift>.0001:
                raise ValueError("Mesh import moved "+name)
            surface=om.MMeshIntersector()
            surface.create(entity)
            distance=float("inf")
            for _,_,curve in locks:
                for p in curve:
                    near=surface.getClosestPoint(om.MPoint(p))
                    distance=min(distance,math.dist(p,tuple(near.point if hasattr(near,'point') else near.getPoint())[:3]))
            samples.append({"part":name,"faces":mesh.numPolygons,"cornerErrorCm":drift,
                            "nearestSampleCm":distance})
        group=cmds.createNode("transform",name="Paths_"+str(tick),parent=parent)
        for owner,bank,points in locks:
            line=cmds.curve(d=1,p=points,name="Path_%d_%d_%d"%(owner,bank,tick))
            cmds.parent(line,group)
            cmds.setAttr(line+".overrideEnabled",True)
            cmds.setAttr(line+".overrideColor",18 if bank==7 else 21 if bank==8 else 14)
        report["snapshots"].append({"step":tick,"paths":len(locks),"parts":samples,
                                    "source":hashlib.sha256(file.read_bytes()).hexdigest()})
        print("Metal",tick,len(locks),"paths",*(round(10*p["nearestSampleCm"],4) for p in samples),flush=True)
    cmds.currentTime(report["snapshots"][len(report["snapshots"])//2]["step"] if report["snapshots"] else first)
    cmds.select(clear=True)
    cmds.file(rename=str(out.resolve()))
    cmds.file(save=True,type="mayaBinary")
    out.with_suffix(".json").write_text(json.dumps(report,indent=2,allow_nan=False)+"\n")


def main():
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument("folder",type=Path)
    cli.add_argument("out",type=Path)
    a=cli.parse_args()
    if a.out.exists() or a.out.with_suffix(".json").exists() or a.out.suffix!=".mb":
        raise ValueError("Choose an unused .mb destination")
    import maya.standalone
    maya.standalone.initialize(name="python")
    try:
        build(a.folder,a.out)
    finally:
        maya.standalone.uninitialize()


if __name__=="__main__":
    main()
