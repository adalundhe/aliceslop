"""Saint Orra Maya authoring bridge. Start Maya outside this module.
Curves and resulting solid relief have centimetre coordinates, +Z fronts.
"""
from math import hypot,isfinite
from hashlib import sha256
import json,re
from signwork import Face
from boundaries import area,loops

def _clean(label):
    return 'Ink_'+re.sub('[^A-Za-z0-9_]+','_',str(label))[:48]

def _address(c,path,kind='transform'):
    names=c.ls(path,long=True,objectsOnly=True) or []
    if len(names)!=1 or c.nodeType(names[0])!=kind:
        raise ValueError('Expected one registered '+kind+' for '+str(path))
    return names[0]

def _dag(api,path):
    sl=api.MSelectionList()
    sl.add(path)
    return sl.getDagPath(0)

def _owner(c,parent):
    if c.currentUnit(q=True,linear=True)!='cm':
        raise ValueError('Sign planes must be in centimetres')
    root=_address(c,parent)
    return root,c.ls(root,uuid=True)[0]

def _validate(points):
    if len(points)<3 or not all(isfinite(v) for xy in points for v in xy):
        raise ValueError('Missing or nonfinite sign outline')
    if len(set(points))<3 or abs(area(points))<1.e-10:
        raise ValueError('Zero area sign outline')
    return area(points)>0.

def _stamp(c,node,key,text):
    c.addAttr(node,longName=key,dataType='string')
    c.setAttr(node+'.'+key,text,type='string')
    c.setAttr(node+'.'+key,lock=True)

def _new_transform(c,parent,label):
    name=c.createNode('transform',name=label,parent=parent,skipSelect=True)
    return _address(c,parent+'|'+name.rsplit('|',1)[-1])

def trace(parent,face,label):
    """Visible degree-one curve per input loop. The last CV repeats the first."""
    from maya import cmds as c
    from maya.api import OpenMaya as api
    root,owner=_owner(c,parent)
    source=[(bool(h),[(float(x),float(y)) for x,y in path])for h,path in face.paths]
    for h,points in source:_validate(points)
    digest=sha256(json.dumps([owner,str(label),source],separators=(',',':')).encode()).hexdigest()
    result=[]
    try:
        for index,(hole,points) in enumerate(source):
            tr=_new_transform(c,root,_clean(label)+'_%04d'%index)
            result.append(tr)
            explicit=points[-1]==points[0]
            p=points if explicit else points+[points[0]]
            cvs=[api.MPoint(x,y,0.)for x,y in p]
            curve=api.MFnNurbsCurve()
            obj=curve.create(cvs,list(map(float,range(len(cvs)))),1,api.MFnNurbsCurve.kOpen,
                             False,False,_dag(api,tr).node())
            shape=api.MFnDagNode(obj)
            shape.setName(tr.rsplit('|',1)[-1]+'Shape')
            c.addAttr(tr,longName='counter',attributeType='bool',defaultValue=hole)
            c.setAttr(tr+'.counter',hole,channelBox=True)
            c.setAttr(tr+'.counter',lock=True)
            meta=dict(owner=owner,group=digest,total=len(source),ordinal=index,points=len(cvs),
                      role=hole,explicit=explicit,direction=area(points)>0.,
                      transform=c.ls(tr,uuid=True)[0],shape=shape.uuid().asString(),label=str(label))
            _stamp(c,tr,'signRegister',json.dumps(meta,sort_keys=True,separators=(',',':')))
    except Exception:
        if result:c.delete(result)
        raise
    return result

def read(parent,paths):
    """Rebuild the actual CVs after edits and reopen, in parent coordinates."""
    from maya import cmds as c
    from maya.api import OpenMaya as api
    root,owner=_owner(c,parent)
    inverse=_dag(api,root).inclusiveMatrixInverse()
    face=Face()
    group=None
    paths=list(paths)
    if not paths:raise ValueError('Incomplete sign trace')
    for index,name in enumerate(paths):
        tr=_address(c,name)
        if not c.attributeQuery('signRegister',node=tr,exists=True):
            raise ValueError('Unregistered curve '+tr)
        record=json.loads(c.getAttr(tr+'.signRegister'))
        if group is None:group=record['group']
        if (record['owner']!=owner or record['group']!=group or record['ordinal']!=index
            or record['total']!=len(paths) or record['transform']!=c.ls(tr,uuid=True)[0]
            or record['role']!=bool(c.getAttr(tr+'.counter')) or not tr.startswith(root+'|')):
            raise ValueError('Wrong sign registration '+tr)
        children=c.listRelatives(tr,children=True,fullPath=True) or []
        if len(children)!=1 or c.nodeType(children[0])!='nurbsCurve':
            raise ValueError('Alien curve content '+tr)
        shape=_dag(api,children[0])
        fn=api.MFnNurbsCurve(shape)
        if (fn.uuid().asString()!=record['shape'] or fn.degree!=1 or fn.numCVs!=record['points']
            or fn.isIntermediateObject or shape.isInstanced()):
            raise ValueError('Altered curve topology '+tr)
        model=shape.inclusiveMatrix()*inverse
        points=[]
        for q in fn.cvPositions(api.MSpace.kObject):
            p=q*model
            if not isfinite(p.z) or abs(p.z)>1.e-5:raise ValueError('Off-plane sign curve '+tr)
            points.append((p.x,p.y))
        if hypot(points[-1][0]-points[0][0],points[-1][1]-points[0][1])>1.e-6:
            raise ValueError('Unclosed sign curve '+tr)
        if not record['explicit']:points.pop()
        if _validate(points)!=record['direction']:raise ValueError('Reversed cut '+tr)
        face.paths.append((record['role'],points))
    return face

def extrude(parent,face,label,depth=.65,bevel=.06):
    """Closed solids, real counters and sloping inset front faces."""
    from maya import cmds as c
    from maya.api import OpenMaya as api
    from relief import blocks
    root,owner=_owner(c,parent)
    result=[]
    try:
        for i,(points,polygons,actual) in enumerate(blocks(loops(face),depth,bevel)):
            tr=_new_transform(c,root,_clean(label)+'_Metal_%03d'%i)
            result.append(tr)
            fn=api.MFnMesh()
            node=fn.create([api.MPoint(x,y,z) for x,y,z in points],
                           [len(p)for p in polygons],[k for p in polygons for k in p],
                           parent=_dag(api,tr).node())
            api.MFnDagNode(node).setName(tr.rsplit('|',1)[-1]+'Shape')
            for attr,value in [('metalDepthCm',depth),('arrisCm',actual)]:
                c.addAttr(tr,longName=attr,attributeType='double',defaultValue=value)
                c.setAttr(tr+'.'+attr,value,lock=True)
            _stamp(c,tr,'signOwner',owner)
            c.sets(tr,forceElement='initialShadingGroup')
    except Exception:
        if result:c.delete(result)
        raise
    if not result:raise ValueError('No solid face')
    return result

