"""Editable Z-up waterlogged tissue, built once from measured closed Maya stock.

The author functions create the working scene. Publishing later reads only
the saved file. The control is a fractional absorbed water load. It is never
keyed in time. All translations here are cm and joint rotations are degrees.
"""
from collections import defaultdict
from math import radians,sin,cos,pi
from pathlib import Path
import json
from maya import cmds as c
from maya.api import OpenMaya as om

LEVELS = ('Near','Street')
PARTS = ('Blade','Flank','Rim','Vein','Back')


def mesh(path):
    sl=om.MSelectionList()
    sl.add(path)
    return om.MFnMesh(sl.getDagPath(0))


def location(path):
    sl=om.MSelectionList()
    sl.add(path)
    return sl.getDependNode(0)


def label(node,name,value):
    c.addAttr(node,longName=name,dataType='string')
    c.setAttr(node+'.'+name,value,type='string')


def clamp(v):
    return min(1.,max(0.,v))


def ease(v):
    t=clamp(v)
    return t*t*(3.-2.*t)


def assemble(index,level,station):
    # The measured blank was split by pigment. Restore a continuous
    # surface before painting weights, keeping the measured edge on the vertical cut only.
    points={}
    triangles=[]
    slots=defaultdict(list)
    prefix='Flotsam'+level+'_Blade'+str(index)
    for part in PARTS:
        shape=prefix+part+'Shape'
        if not c.objExists(shape):
            continue
        old=mesh(shape)
        engines,keys=old.getConnectedShaders(0)
        source=old.getPoints(om.MSpace.kObject)
        for f in range(old.numPolygons):
            engine=om.MFnDependencyNode(engines[keys[f]]).name()
            assert engine=='Flotsam_Blade'+str(index)+part+'SG'
            p=[tuple(source[k][j] for j in range(3)) for k in old.getPolygonVertices(f)]
            assert len(p)==3
            # Paint the top of a tooth from the blade. A real cut has a
            # repeated plan station along the thickness of the leaf.
            if part=='Rim' and len(set(v[:2] for v in p))==3:
                engine='Flotsam_Blade'+str(index)+'BladeSG'
            face=[points.setdefault(v,len(points)) for v in p]
            slots[engine].append(len(triangles))
            triangles.append(face)
    assert len(points)>20 and len(points)-len(triangles)//2==2
    tag=station+level
    plane=c.createNode('transform',name=tag,parent=station)
    fn=om.MFnMesh()
    coords=list(points)
    fn.create([om.MPoint(*p) for p in coords],[3]*len(triangles),
              [i for face in triangles for i in face],parent=location(plane))
    shape=fn.setName(tag+'Shape')
    bounds=[(min(a),max(a)) for a in zip(*coords)]
    # Use the same chart for both sides of the translucent tissue. Face
    # corners at the torn edge have separate thickness coordinates.
    uv=[]
    for face in triangles:
        xyz=[coords[i] for i in face]
        rim=len(set(p[:2] for p in xyz))<3
        across=max(range(2),key=lambda k:max(p[k] for p in xyz)-min(p[k] for p in xyz))
        for p in xyz:
            uv.append(tuple(.006+.988*(p[k]-bounds[k][0])/(bounds[k][1]-bounds[k][0])
                            for k in ((across,2) if rim else (0,1))))
    fn.setUVs([p[0] for p in uv],[p[1] for p in uv])
    fn.assignUVs([3]*len(triangles),list(range(len(uv))))
    fn.updateSurface()
    for sg,faces in slots.items():
        c.sets([f'{shape}.f[{i}]' for i in faces],edit=True,forceElement=sg)
    c.polySoftEdge(plane,angle=63,constructionHistory=False)
    if level!='Near':
        c.setAttr(plane+'.visibility',False)
    return plane,coords,bounds


def rig(index,entry):
    import ngSkinTools2.api as ng
    name=entry['id']
    station=c.group(empty=True,name=name)
    label(station,'stockUuid',entry['uuid'])
    label(station,'orraUpAxis',c.upAxis(query=True,axis=True))
    c.setAttr(station+'.orraUpAxis',lock=True)
    c.addAttr(station,longName='waterLoad',attributeType='double',minValue=0.,maxValue=1.,defaultValue=0.,keyable=True)
    control=station+'.waterLoad'
    stock=[assemble(index,level,station) for level in LEVELS]
    lim=stock[0][2]
    x0,x1=lim[0]
    y0,y1=lim[1]
    midY=(y0+y1)*.5
    midX=(x0+x1)*.5
    # Bind all four influences at the dry, authored shape. The loading
    # masks overlap in a controlled order, especially at the fine point.
    spine=c.createNode('joint',name=station+'Midrib',parent=station)
    chain=[spine]
    setup=[('LeftEdge','rotateX',-.055,-11.),('RightEdge','rotateX',.055,12.5),('Crown','rotateY',0.,6.25)]
    for label_,axis,hinge,reach in setup:
        joint=c.createNode('joint',name=station+label_,parent=spine)
        right=axis=='rotateY'
        c.setAttr(joint+'.translate',midX+(.13*(x1-x0) if right else 0.),midY-hinge*(y1-y0),0.)
        c.setAttr(joint+'.radius',.2)
        chain.append(joint)
    c.setAttr(spine+'.radius',.18)
    for plane,coords,box in stock:
        skin=c.skinCluster(*chain,plane,name=plane+'Skin',toSelectedBones=True,skinMethod=0,
                           normalizeWeights=1,maximumInfluences=4,obeyMaxInfluences=False)[0]
        # The joint and mesh share the stock's parent. The two paths
        # must carry that transform exactly once at all water loads.
        options=c.attributeQuery("relativeSpaceMode",node=skin,listEnum=True)[0].split(":")
        c.setAttr(skin+".relativeSpaceMode",[a.lower() for a in options].index("local"))
        c.skinPercent(skin,plane+'.vtx[*]',transformValue=[(spine,1.)],zeroRemainingInfluences=True)
        layers=ng.init_layers(plane)
        layers.add('Midrib and basal tissue')
        influence={i.path.split('|')[-1]:i.logicalIndex for i in layers.list_influences()}
        assert set(influence)==set(chain)
        us=[(x-box[0][0])/(box[0][1]-box[0][0]) for x,y,z in coords]
        vs=[(y-box[1][0])/(box[1][1]-box[1][0]) for x,y,z in coords]
        for bone,mask in zip(chain[1:],(
              [ease((v-.53)/.34) for v in vs],
              [ease((.47-v)/.35) for v in vs],
              [ease((u-.53)/.43) for u in us])):
            layer=layers.add(bone[len(station):],force_empty=True)
            layer.set_weights(influence[bone],[1.]*len(coords))
            layer.set_weights('mask',mask)
        print('Skin',plane,len(coords),[a.name for a in layers.list()],flush=True)
    for j,(bone,(_,axis,hinge,reach)) in enumerate(zip(chain[1:],setup)):
        plug=bone+'.'+axis
        for water,value in ((0.,0.),(.22,.085+.04*j),(.67,.70+.07*j),(1.,1.)):
            c.setDrivenKeyframe(plug,currentDriver=control,driverValue=water,
                                value=value*reach*(1.,.85,.7)[index-1],
                                inTangentType='clamped',outTangentType='clamped')
    # Space the sheets on a common worktable in the editable file only.
    # Local points stay centred on the measured material.
    c.setAttr(station+'.translate',*[(0.,0.,0.),(-4.,-18.,0.),(4.,-25.,0.)][index-1])
    c.setAttr(spine+'.visibility',False)
    c.setAttr(control,0.)
    return station


def build(blank,registry):
    c.file(str(blank),open=True,force=True,executeScriptNodes=False,prompt=False)
    c.currentUnit(linear='cm')
    c.upAxis(axis='z',rotateView=True)
    from survey import placements
    stocks = [asset for asset, _ in placements(registry)]
    stations=[rig(i,entry) for i,entry in enumerate(stocks,1)]
    c.delete(['Flotsam'+lev for lev in LEVELS])
    c.select(clear=True)
    return stations



