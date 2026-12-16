"""Maya 2027 signmaking bench. Run from mayapy under the project's serial queue.
Model and open each read the assigned meshes independently from the saved scene.
"""
from pathlib import Path
import argparse
import json
import sys
import re

sys.path.insert(0,str(Path(__file__).resolve().parent))
from placard import make,catalogue,STOCK
from smith import sub,cross,dot,norm,unit
from check import inspect,require

ORIENTATION = dict(right='+X',up='+Y',toViewer='+Z',faceCm=0.,unit='cm')


def annotate(node,attr,data):
    plug = node+'.'+attr
    c.addAttr(node,longName=attr,dataType='string')
    c.setAttr(plug,json.dumps(data,sort_keys=True,separators=(',',':')),type='string')


def note(node,attr):
    return json.loads(c.getAttr(node+'.'+attr))


def texture(kind,name,cycles,shift):
    node = c.shadingNode(kind,asTexture=True,name=name)
    place = c.shadingNode('place2dTexture',asUtility=True,name=name+'Placement')
    c.setAttr(place+'.repeatUV',*cycles,type='double2')
    c.setAttr(place+'.offset',*shift,type='double2')
    for src,dst in [('outUV','uvCoord'),('outUvFilterSize','uvFilterSize')]:
        c.connectAttr(place+'.'+src,node+'.'+dst)
    return node


def stock(key,material,chart=None):
    """Base stocks for shop inspection and matching. No copy is placed in this
    file. The lettering stage owns detailed object paint and all inscriptions."""
    if c.objExists(key+'SG'):
        return key+'SG'
    substrate,finish,rgb,rough,metal,transmission = STOCK[material]
    m = c.shadingNode('aiStandardSurface',name=key,asShader=True)
    require(m==key,'Stock name '+m)
    annotate(m,'orraMaterial',dict(key=material,substrate=substrate,finish=finish))
    for attr,value in [('base',1.),('specularRoughness',rough),('metalness',metal),
                       ('transmission',transmission),('specularIOR',1.515)]:
        c.setAttr(m+'.'+attr,value)
    c.setAttr(m+'.baseColor',*rgb,type='double3')
    if transmission:
        c.setAttr(m+'.transmissionColor',*rgb,type='double3')
    if material.endswith('Oil') or material in ('Lampblack','Porcelain','BlueEnamel'):
        c.setAttr(m+'.coat',.157 if material.endswith('Oil') else .232)
        c.setAttr(m+'.coatRoughness',rough*.73)
    if chart and material.endswith('Oil'):
        # Annual bands, run-out and plane grooves follow the physical blank,
        # independent of the full-plate lettering registration.
        salt = chart['seed']
        l,b,r,t = chart['bounds']
        w,h = r-l,t-b
        drift = ((salt%389)/389.,((salt>>12)%139)/139.)
        def noise(name,frequency,cycles):
            n = texture('noise',key+name,cycles,drift)
            for prop,v in [('frequency',frequency),('amplitude',1.),('ratio',.36),('depthMax',3)]:
                c.setAttr(n+'.'+prop,v)
            return n+'.outColorR'
        pitch = .32+.08*(salt%17)/16.
        flat = chart['cut']=='straight'
        cut = noise('Cut',7.,(max(1,w/7.),max(1,h/.21)))
        swell = noise('Sweep',2.,(max(1,w/89.),max(1,h/11.)))
        run = c.shadingNode('multDL',name=key+'Run',asUtility=True)
        c.connectAttr(swell,run+'.input1')
        c.setAttr(run+'.input2',1.37 if flat else .41)
        band = texture('ramp',key+'Latewood',(1.,h/pitch),drift)
        c.setAttr(band+'.type',0)
        c.setAttr(band+'.interpolation',2)
        c.connectAttr(run+'.output',key+'LatewoodPlacement.offsetV')
        for i,(x,v) in enumerate(((0.,.33),(.28,.69),(.68,.59),(.82,.18),(.91,.24),(1.,.33))):
            plug = band+'.colorEntryList[%d]'%i
            c.setAttr(plug+'.position',x)
            c.setAttr(plug+'.color',v,v,v,type='double3')
        prof = c.shadingNode('blendColors',name=key+'Section',asUtility=True)
        c.connectAttr(band+'.outColorR',prof+'.color1R')
        c.connectAttr(cut,prof+'.color2R')
        c.setAttr(prof+'.blender',.42 if flat else .53)
        strike = c.shadingNode('bump2d',asUtility=True,name=key+'Bump')
        c.connectAttr(prof+'.outputR',strike+'.bumpValue')
        c.setAttr(strike+'.bumpDepth',.018)
        c.connectAttr(strike+'.outNormal',m+'.normalCamera')
        tone = c.shadingNode('blendColors',asUtility=True,name=key+'Distemper')
        for prop,factor in [('color1',1.16),('color2',.77)]:
            c.setAttr(tone+'.'+prop,*(v*factor for v in rgb),type='double3')
        c.connectAttr(prof+'.outputR',tone+'.blender')
        c.connectAttr(tone+'.output',m+'.baseColor')
    sg = c.sets(renderable=True,noSurfaceShader=True,empty=True,name=key+'SG')
    c.connectAttr(m+'.outColor',sg+'.surfaceShader')
    return sg


def maps(faces,vertices,bounds):
    # Face projection per axis keeps the bevel returns usable in the UV
    # editor. Front on +Z. Reverse on -Z is readable from behind.
    left,bottom,right,top = bounds
    w,h = right-left,top-bottom
    points,assign = [],[]
    for f in faces:
        a,b,d = (vertices[i] for i in f[:3])
        normal = cross(sub(b,a),sub(d,a))
        dominant = max(range(3),key=lambda k:abs(normal[k]))
        positive = normal[dominant]>0
        for i in f:
            x,y,z = vertices[i]
            u,v = (x-left)/w,(y-bottom)/h
            if dominant==2:
                uv = u if positive else 1.-u,v
            elif dominant==1:
                uv = u,-z/h if positive else z/h
            else:
                uv = -z/w if positive else z/w,v
            assign.append(len(points))
            points.append(uv)
    return list(zip(*points)),assign


def dag(name):
    selected = om.MSelectionList()
    selected.add(name)
    return selected.getDependNode(0)


def author(row,index):
    group = c.group(empty=True,name='Board_'+row['id'])
    w,h = row['size']
    header = {k:v for k,v in row.items() if k not in ('parts','charts')}
    annotate(group,'orraBoard',header)
    annotate(group,'orraOrientation',ORIENTATION)
    annotate(group,'orraMount',row['mount'])
    annotate(group,'orraSeed',row['seed'])
    annotate(group,'orraKey',row['key'])
    charts = {item['name']:item for item in row['charts']}
    for p in row['parts']:
        name,material = p['name'],p['finish']
        chart = charts.get(name)
        shader = 'Stock_'+material
        if chart and material.endswith('Oil'):
            shader += '_'+row['id']+'_'+name
        assignment = stock(shader,material,chart)
        obj = c.createNode('transform',name=group+'_'+name,parent=group)
        annotate(obj,'orraPart',dict(name=name,role=p['role'],finish=material,shader=shader))
        if chart:
            annotate(obj,'orraChart',chart)
        f,v = p['faces'],p['vertices']
        fn = om.MFnMesh()
        counts = [len(face) for face in f]
        ids = [i for face in f for i in face]
        fn.create([om.MPoint(*pt) for pt in v],counts,ids,parent=dag(obj))
        fn.setName(obj+'Shape')
        (u,t),uv = maps(f,v,chart['bounds'] if chart else (-w*.5,-h*.5,w*.5,h*.5))
        fn.setUVs(list(u),list(t))
        fn.assignUVs(counts,uv)
        fn.setEdgeSmoothings(list(range(fn.numEdges)),[False]*fn.numEdges)
        fn.cleanupEdgeSmoothing()
        fn.updateSurface()
        c.sets(obj,edit=True,forceElement=assignment)
    # Deliberately outside local registration. Open/export reads from the
    # component's own object space while Maya remains usefully laid out.
    c.setAttr(group+'.translate',float(index%4)*650.,-float(index//4)*240.,0.,type='double3')


def recover(target):
    group = 'Board_'+target['id']
    header = note(group,'orraBoard')
    require(note(group,'orraOrientation')==ORIENTATION,'Orientation '+group)
    require(note(group,'orraMount')==header['mount'],'Mount '+group)
    require(note(group,'orraKey')==header['key'] and note(group,'orraSeed')==header['seed'],'Identity '+group)
    require(header==json.loads(json.dumps({k:v for k,v in target.items() if k not in ('parts','charts')})),
            'Unexpected registration '+group)
    children = c.listRelatives(group,children=True,type='transform') or []
    require(len(children)==len(target['parts']),'Lost part '+group)
    row = dict(header,parts=[],charts=[])
    for control in target['parts']:
        obj = group+'_'+control['name']
        info = note(obj,'orraPart')
        name = info['name']
        require(all(info[k]==control[k] for k in ('name','role','finish')),'Part tag '+obj)
        if control['role']=='blank':
            chart = note(obj,'orraChart')
            require(chart==json.loads(json.dumps(target['charts'][len(row['charts'])])),'Edited chart '+obj)
            row['charts'].append(chart)
        fn = om.MFnMesh(dag(obj+'Shape'))
        sg,slots = fn.getConnectedShaders(0)
        shade = info['shader']
        expected = shade+'SG'
        require(len(sg)==1 and om.MFnDependencyNode(sg[0]).name()==expected
                and len(slots)==fn.numPolygons and all(i==0 for i in slots),'Unassigned face '+obj)
        require(c.isConnected(shade+'.outColor',expected+'.surfaceShader')
                and note(shade,'orraMaterial')['key']==info['finish'],'Detached finish '+obj)
        if control['role']=='blank' and control['finish'].endswith('Oil'):
            require(c.isConnected(shade+'Bump.outNormal',shade+'.normalCamera') and
                    c.isConnected(shade+'Distemper.output',shade+'.baseColor'),'Detached grain '+obj)
        verts = [(p.x,p.y,p.z) for p in fn.getPoints(om.MSpace.kObject)]
        require(len(verts)==len(control['vertices']) and
                all(norm(sub(a,b))<.00019 for a,b in zip(verts,control['vertices'])),'Geometry changed '+obj)
        counts,index = fn.getVertices()
        uvc,uvi = fn.getAssignedUVs()
        require(list(uvc)==list(counts) and len(uvi)==len(index),'UV loss '+obj)
        faces,off = [],0
        for count in counts:
            faces.append([int(index[i]) for i in range(off,off+count)])
            off += count
        require(faces==control['faces'],'Winding changed '+obj)
        row['parts'].append(dict(info,vertices=verts,faces=faces))
    n = inspect(row)
    print('Read',target['id'],len(row['parts']),'parts',n,'triangles',flush=True)
    return row

def requested(args):
    rows = []
    if args.batch:
        require(not args.keys,'Use --batch or individual keys')
        source = json.loads(args.batch.read_text())
    else:
        source = [dict(key=key) for key in args.keys or catalogue()]
    for data in source:
        d = dict(data)
        label = d.pop('id',d['key'])
        require(re.fullmatch('[A-Za-z][A-Za-z0-9_]{0,63}',label)
                and all(r['id']!=label for r in rows),'Unique identifier needed '+label)
        s = dict(make(**d),id=label)
        inspect(s)
        rows.append(s)
    require(rows,'Need signs')
    return rows


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('work',type=Path)
    parser.add_argument('action',choices=['model','open'])
    parser.add_argument('keys',nargs='*')
    parser.add_argument('--batch',type=Path)
    args = parser.parse_args()
    rows = requested(args)
    d = args.work.resolve()
    d.mkdir(exist_ok=True,parents=True)
    scene = str(d/'Placards.ma')
    c.loadPlugin('xgenToolkit',quiet=True)
    c.loadPlugin('mtoa',quiet=True)
    if not str(c.about(version=True)).startswith('2027'):
        raise RuntimeError('Use Maya 2027')
    c.file(new=True,force=True)
    if args.action=='model':
        c.currentUnit(linear='cm')
        c.upAxis(axis='y',rotateView=True)
        for i,row in enumerate(rows):
            author(row,i)
        c.select(clear=True)
        c.file(rename=scene)
        c.file(save=True,type='mayaAscii',force=True)
        c.file(new=True,force=True)
    c.file(scene,open=True,force=True,prompt=False)
    require(c.currentUnit(q=True,linear=True)=='cm' and c.upAxis(q=True,axis=True)=='y','Wrong units')
    offices = [recover(target) for target in rows]
    sample = rows[0]
    mesh = 'Board_'+sample['id']+'_'+sample['charts'][0]['name']
    mat = note(mesh,'orraPart')['shader']
    c.disconnectAttr(mat+'.outColor',mat+'SG.surfaceShader')
    try:
        recover(sample)
    except ValueError as exc:
        if not str(exc).startswith(('Detached finish','Unassigned face')):
            raise
    else:
        raise ValueError('Unbound stock accepted')
    c.file(new=True,force=True)
    print('Detached stock rejected, discarded,',len(offices),'boards recovered',flush=True)
    (d/(args.action+'.json')).write_text(json.dumps(offices,sort_keys=True,separators=(',',':'))+'\n')


if __name__=='__main__':
    import maya.standalone
    maya.standalone.initialize(name='python')
    try:
        import maya.cmds as c
        import maya.api.OpenMaya as om
        main()
    finally:
        maya.standalone.uninitialize()
