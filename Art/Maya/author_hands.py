"""Build and test Nell's native Maya hands using the registered Orra bind.

Run with Maya 2027 mayapy -B. The candidate pack is produced by reopening the
saved Maya scene. No mesh is reconstructed between reopen and export.
"""
import argparse
import json
from pathlib import Path
import sys

import maya.standalone
import numpy as np
sys.path.insert(0,str(Path(__file__).resolve().parent))
from hand_source import SKIN, DIGITS, CHANNELS, axes, digest, export_bind, joint_layout, load, require
import nail_fit


def path(obj):
    q=om.MSelectionList()
    q.add(obj)
    return q.getDagPath(0)


def geometry(node):
    transform=path(node)
    transform.extendToShape()
    return om.MFnMesh(transform)


def array(items):
    return np.asarray([(p.x,p.y,p.z) for p in items])


def tag(node, key, value):
    cmds.addAttr(node,longName=key,dataType='string')
    cmds.setAttr(node+'.'+key,value,type='string',lock=True)


def rgb(fn, name, colors):
    c=fn.createColorSet(name, False, om.MFnMesh.kRGB)
    fn.setCurrentColorSetName(c)
    fn.setVertexColors([om.MColor((*v,1.)) for v in colors.tolist()],list(range(len(colors))))


def material(name, color, rough):
    # Viewport base colors are fallbacks for Maya's default hardware shader.
    # Rendering derives color from the actual Pigment set.
    sg=cmds.sets(renderable=True,noSurfaceShader=True,empty=True,name=name+'SG')
    sh=cmds.shadingNode('standardSurface',asShader=True,name=name)
    cmds.setAttr(sh+'.baseColor',*color,type='double3')
    cmds.setAttr(sh+'.specularRoughness',rough)
    cmds.connectAttr(sh+'.outColor',sg+'.surfaceShader')
    return sg


def mesh(h, group, part, shapes):
    dermis=part=='Skin'
    runs=slice(None,40060) if dermis else slice(40060,None)
    vs=slice(None,SKIN) if dermis else slice(SKIN,None)
    start=vs.start or 0
    name=part+'_'+h.side
    points=axes(h.p[vs])
    normals=axes(h.n[vs]/32767.)
    idx=h.tri[runs]-start
    uv=h.chart['uv'] if dermis else h.leather
    node=cmds.createNode('transform',parent=group,name=name)
    tag(node,'sourceRange',f'{start} {start+len(points)}')
    tag(node,'sourceTriangles',digest(h.tri[runs].tobytes()))
    fn=om.MFnMesh()
    obj=fn.create([om.MPoint(*x) for x in points.tolist()],[3]*len(idx),idx.ravel().tolist(),
                  parent=path(node).node())
    om.MFnDependencyNode(obj).setName(name+'Shape')
    fn=geometry(node)
    coords=np.asarray(uv)
    fn.setUVs(coords[:,0].tolist(),coords[:,1].tolist())
    fn.assignUVs([3]*len(idx),list(range(len(coords))))
    fn.renameUVSet(fn.currentUVSetName(),'Rest')
    rgb(fn,'Pigment',h.rgb[vs]/255.)
    if dermis:
        rgb(fn,'OilFilm',h.weather)
    ids=list(range(len(points)))

    fn.updateSurface()
    cmds.sets(node,edit=True,forceElement=shapes[5 if dermis else 6])
    if dermis:
        # One material range per plate, compressed to avoid a long selection.
        sites=np.flatnonzero((h.tag[runs]&255)==9)
        groups=np.split(sites,np.where(np.diff(sites)!=1)[0]+1)
        cmds.sets([f'{node}.f[{r[0]}:{r[-1]}]' for r in groups],edit=True,forceElement=shapes[9])
    fn=geometry(node)
    vectors=[om.MVector(*x) for x in normals.tolist()]
    fn.setEdgeSmoothings(list(range(fn.numEdges)),[True]*fn.numEdges)
    fn.cleanupEdgeSmoothing()
    fn.updateSurface()
    fn=geometry(node)
    fn.lockVertexNormals(ids)
    fn.setVertexNormals(vectors,ids,om.MSpace.kObject)
    fn.updateSurface()
    fn=geometry(node)
    error=np.max(abs(nail_fit.locked_normals(fn)-normals))
    estimate=np.max(abs(array(fn.getVertexNormals(False))-normals))
    print('Mesh',node,len(points),len(idx),len(coords),'normal raw/estimate',error,estimate,flush=True)
    require(error < .0001,name+' source normal loss')
    return node


def read(h, part, expected):
    name=part+'_'+h.side
    skin=part=='Skin'
    vs=slice(None,SKIN) if skin else slice(SKIN,None)
    rs=slice(None,40060) if skin else slice(40060,None)
    f=geometry(name)
    corners=h.tri[rs]-(vs.start or 0)
    counts,ids=f.getVertices()
    require(np.all(np.array(counts)==3) and np.array_equal(ids,corners.ravel()),name+' changed topology')
    coords=h.chart['uv'] if skin else h.leather
    uvn,indices=f.getAssignedUVs('Rest')
    xyz=np.column_stack(f.getUVs('Rest'))[np.asarray(indices)]
    require(np.array_equal(uvn,counts) and np.array_equal(xyz,coords),name+' Rest lost')
    c=array(f.getPoints())
    n=nail_fit.locked_normals(f)
    pigment=np.array([tuple(x)[:3] for x in f.getVertexColors('Pigment')])
    require(np.max(abs(h.rgb[vs]-np.rint(pigment*255.)))==0,name+' color loss')
    shaders,assign=f.getConnectedShaders(0)
    names=[om.MFnDependencyNode(x).name() for x in shaders]
    require(np.min(assign)>=0,name+' unassigned face')
    labels={'NellSkinSG':5,'NellLeatherSG':6,'NellNailSG':9}
    slots=np.array([labels[s] for s in names])[np.asarray(assign)]
    require(np.array_equal(slots,h.tag[rs]&255),name+' material shifted')
    a,b=(expected.points,expected.normals) if skin else (axes(h.p[vs]),axes(h.n[vs]/32767.))
    diff=np.max(np.abs(a-c))
    turn=np.max(np.abs(b-n))
    print('Reopened',name,'max cm',diff,'normal residual',turn,flush=True)
    require(diff < .00002 and turn<.0001,name+' evaluated drift')
    return c,n


def author(out, hands, streams, joints, cloth):
    cmds.file(new=True,force=True)
    cmds.currentUnit(linear='cm',angle='deg',time='film')
    cmds.upAxis(axis='y')
    cmds.playbackOptions(minTime=0,maxTime=168,animationStartTime=0,animationEndTime=168)
    cmds.currentTime(0)
    root=cmds.createNode('transform',name='Nell')
    hub=cmds.createNode('transform',name='Hands',parent=root)
    tag(hub,'sourceHashes',json.dumps({k:a.sha for k,a in streams.items()},sort_keys=True))
    tag(hub,'basis','Saint Orra cm X Z Y')
    shapes={5:material('NellSkin',(.49,.228,.143),.43),
            9:material('NellNail',(.588,.301,.214),.27),
            6:material('NellLeather',(.062,.021,.013),.59)}
    corrections={}
    for i,h in enumerate(hands):
        group=cmds.createNode('transform',name='Hand_'+h.side,parent=hub)
        tag(group,'registration',str(h.arm))
        skin=mesh(h,group,'Skin',shapes)
        corrections[h.side]=nail_fit.author(h.side)
        if cloth:
            mesh(h,group,'Cloth',shapes)
    cmds.select(clear=True)
    cmds.file(rename=str(out))
    cmds.file(save=True,type='mayaBinary')
    cmds.file(new=True,force=True)
    cmds.file(str(out),open=True,force=True,executeScriptNodes=False)
    require(json.loads(cmds.getAttr('Hands.sourceHashes'))=={k:s.sha for k,s in streams.items()},'Stale inputs')
    results={}
    for h in hands:
        expected=corrections[h.side]
        if cloth:
            read(h,'Cloth',None)
        p,n=read(h,'Skin',expected)
        results[h.side]=p,n,expected
        ch='NailFit_'+h.side+'.weight[0]'
        cmds.setAttr(ch,0.)
        bare=array(geometry('Skin_'+h.side).getPoints())
        require(np.max(abs(bare-axes(h.p[:SKIN])))<2e-5 and np.max(abs(p-bare))>.01,
                'Muted nail fit must restore original geometry')
        cmds.setAttr(ch,1.)
    return results


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--root',required=True,type=Path)
    parser.add_argument('--out',required=True,type=Path)
    parser.add_argument('--skin-study',action='store_true')
    args=parser.parse_args()
    hands, streams=load(args.root/'AliceSlop/Content/Orra')
    joints=joint_layout(args.root/'AliceSlop/Source/AliceSlop/OrraHandData.h')
    out=args.out.resolve()
    out.mkdir(parents=True,exist_ok=False)
    maya.standalone.initialize(name='python')
    try:
        global cmds,om
        from maya import cmds
        from maya.api import OpenMaya as om
        cmds.threadCount(n=1)
        cmds.undoInfo(state=False)
        result=author(out/'NellHands.mb',hands,streams,joints,not args.skin_study)
        if not args.skin_study:
            export_bind(out/'Orra',hands,streams,result)
    finally:
        maya.standalone.uninitialize()


if __name__=='__main__':
    main()

