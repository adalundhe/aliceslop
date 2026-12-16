"""Optional Maya attachment bridge for mount.py. Call after board recovery.
It creates a sibling of Board_<id> so the original registered parts stay exact.
"""
import json,re,math
from maya import cmds as c
from maya.api import OpenMaya as api

def _object(name):
    sel=api.MSelectionList()
    sel.add(name)
    return sel.getDependNode(0)

def _stamp(node,k,data):
    c.addAttr(node,longName=k,dataType='string')
    c.setAttr(node+'.'+k,json.dumps(data,sort_keys=True,separators=(',',':')),type='string')

def author(board,plate,assembly,model,label='Relief'):
    """model is the Boards/model.py module with c and om bound. Returns
    top group. Boards' stock creates named SGs and maps projects all returns."""
    if c.currentUnit(q=True,linear=True)!='cm':raise ValueError('Expected cm')
    key=plate.get('id',plate['key'])
    if board.rsplit('|',1)[-1]!='Board_'+key or assembly['board']!=key:raise ValueError('Wrong fit')
    if not re.fullmatch('[A-Za-z][A-Za-z0-9_]*',label):raise ValueError('Label')
    tag=label+'_'+key
    if c.objExists(tag):raise ValueError('Duplicate metalwork')
    root=c.createNode('transform',name=tag,skipSelect=True)
    try:
        # No additional child on the source board. Follow its real transform
        # through Maya's normal matrix connection without a time expression.
        c.connectAttr(board+'.worldMatrix[0]',root+'.offsetParentMatrix')
        _stamp(root,'orraRelief',{k:v for k,v in assembly.items() if k!='parts'})
        w,h=plate['size']
        for p in assembly['parts']:
            name=tag+'_'+p['name']
            child=c.createNode('transform',name=name,parent=root,skipSelect=True)
            _stamp(child,'orraPart',{k:p[k] for k in ('name','role','finish')})
            faces=p['faces'];points=p['vertices']
            counts=[len(f)for f in faces]
            ids=[i for f in faces for i in f]
            fn=api.MFnMesh()
            fn.create([api.MPoint(*pt)for pt in points],counts,ids,parent=_object(child))
            fn.setName(name+'Shape')
            (u,v),idx=model.maps(faces,points,(-w*.5,-h*.5,w*.5,h*.5))
            fn.setUVs(list(u),list(v))
            fn.assignUVs(counts,idx)
            fn.setEdgeSmoothings(list(range(fn.numEdges)),[False]*fn.numEdges)
            fn.cleanupEdgeSmoothing()
            fn.updateSurface()
            sg=model.stock('FoundLetter'+p['finish'],p['finish'])
            c.sets(child,edit=True,forceElement=sg)
        return root
    except Exception:
        c.delete(root)
        raise

def recover(board,root,assembly):
    if not c.isConnected(board+'.worldMatrix[0]',root+'.offsetParentMatrix'):raise ValueError('Detached board')
    w,h=json.loads(c.getAttr(board+'.orraBoard'))['size']
    from model import maps
    expected=json.loads(json.dumps({k:v for k,v in assembly.items() if k!='parts'}))
    if json.loads(c.getAttr(root+'.orraRelief'))!=expected:raise ValueError('Wrong relief registration')
    if len(c.listRelatives(root,children=True,type='transform') or [])!=len(assembly['parts']):
        raise ValueError('Attachment count')
    current=dict(assembly,parts=[])
    basis=api.MMatrix(c.xform(board,q=True,ws=True,matrix=True)).inverse()
    for p in assembly['parts']:
        child=root+'|'+root.rsplit('|',1)[-1]+'_'+p['name']
        shapes=c.listRelatives(child,shapes=True,fullPath=True)
        if len(shapes)!=1 or c.nodeType(shapes[0])!='mesh':raise ValueError('Missing solid')
        info=json.loads(c.getAttr(child+'.orraPart'))
        if info!={k:p[k]for k in ('name','role','finish')}:raise ValueError('Swapped leg')
        sel=api.MSelectionList();sel.add(shapes[0])
        path=sel.getDagPath(0);fn=api.MFnMesh(path)
        transform=path.inclusiveMatrix()*basis
        pts=[]
        for q in fn.getPoints(api.MSpace.kObject):
            v=q*transform;pts.append((v.x,v.y,v.z))
        if len(pts)!=len(p['vertices']) or any(not math.isfinite(x) or abs(x-y)>.00015 for a,b in zip(pts,p['vertices']) for x,y in zip(a,b)):
            raise ValueError('Moved fixing or lost mesh detail')
        counts,ids=fn.getVertices()
        if list(counts)!=[len(f)for f in p['faces']] or list(ids)!=[j for f in p['faces'] for j in f]:
            raise ValueError('Altered metal topology')
        charts,assign=fn.getAssignedUVs()
        uv=fn.getUVs()
        projected,indices=maps(p['faces'],p['vertices'],(-w*.5,-h*.5,w*.5,h*.5))
        if (list(charts)!=list(counts) or len(assign)!=len(indices)
            or any(not math.isfinite(actual[a]) or abs(actual[a]-wanted[b])>.00001
                   for actual,wanted in zip(uv,projected) for a,b in zip(assign,indices))):
            raise ValueError('Lost metalwork projection')
        groups,slots=fn.getConnectedShaders(0)
        stock='FoundLetter'+p['finish']
        if (len(groups)!=1 or api.MFnDependencyNode(groups[0]).name()!=stock+'SG'
            or len(slots)!=fn.numPolygons or any(slot!=0 for slot in slots)
            or not c.isConnected(stock+'.outColor',stock+'SG.surfaceShader')
            or json.loads(c.getAttr(stock+'.orraMaterial'))['key']!=p['finish']):
            raise ValueError('Wrong metal stock')
        current['parts'].append(dict(p,vertices=pts))
    return current

