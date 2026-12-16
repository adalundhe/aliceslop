"""Maya 2027 authoring, reopening and extraction of editable yarn drawings."""
import argparse, hashlib, json, math, sys, uuid
from pathlib import Path
import drawing, wire

FAMILY=uuid.UUID('1af54d86-7fe2-491b-aeb9-19977e38e592')
BOOKS=('Wool','Cotton','Silk','Linen','Lace','Furnishing','Cordage')
ATTRS={'plies':'long','twists':'long','fuzz':'double','contrast':'double','phase':'double',
       'twistSign':'long','fibreUm':'double','lentil':'double'}

def require(test,what):
    if not test:raise ValueError(what)

def attr(node,name,kind,value):
    if kind in ('string','doubleArray'):
        c.addAttr(node,longName=name,dataType=kind)
        c.setAttr(node+'.'+name,value,type=kind)
    else:
        c.addAttr(node,longName=name,attributeType=kind,keyable=True)
        c.setAttr(node+'.'+name,value)

def link(a,b):
    require(c.isConnected(a,b),'Disconnected '+b)

def src(node,k):
    return node+'.colorEntryList[%d]'%k

def row_ramp(node,axis,count):
    require(c.getAttr(node+'.type')==axis and c.getAttr(node+'.interpolation')==0,
            'Ramp no longer stepped '+node)
    link(node+'Spacing.outUV',node+'.uvCoord')
    repeat=c.getAttr(node+'Spacing.repeatUV')[0]
    indices=c.getAttr(node+'.colorEntryList',multiIndices=True)
    d=len(indices)
    require(2<=d<=8 and list(indices)==list(range(d)) and count%d==0 and
            all(abs(v-w)<.00001 for v,w in zip(repeat,(count/d,1) if axis else (1,count/d))),
            'Wrong draft spacing '+node)
    require(all(abs(c.getAttr(src(node,k)+'.position')-k/d)<.00001 for k in indices),
            'Unequal station spacing '+node)
    return d

def registered(r):
    # Use existing Arnold and shading group checks as well as the maker tag.
    raw={key:r[key] for key in ('key','name','warp','weft','draft','ends','picks','warpTex',
                                 'weftTex','napMm','warpDye','weftDye','finish','mark')}
    n=loom.verify(raw)
    require(c.currentUnit(q=True,linear=True)=='cm','Expected centimetres')
    for label,value in r['maya'].items():
        require(abs(c.getAttr(n+'.'+label)-value)<.00001,'Changed registration '+n+'.'+label)
    require(abs(c.getAttr(n+'Strike.bumpDepth')-r['cm'][2])<.00001,'Changed relief '+n)
    link(n+'Dyed.output',n+'Pigment.input1')
    link(n+'Shuttle.outColorR',n+'Over.blender')
    link(n+'Shuttle.outColorR',n+'Under.blender')
    count=round(r['cm'][0]*r['ends'])
    rows=[]
    d=row_ramp(n+'Shuttle',0,count)
    for j in range(d):
        plug=src(n+'Shuttle',j)+'.color'
        drivers=c.listConnections(plug,source=True,destination=False) or []
        require(len(drivers)==1 and drivers[0].startswith(n+'Lift'),'Missing lift row '+plug)
        name=drivers[0]
        link(name+'.outColor',plug)
        require(row_ramp(name,1,count)==d,'Mismatched drawdown')
        row=[]
        for i in range(d):
            v=c.getAttr(src(name,i)+'.color')[0]
            require(max(v)-min(v)<.00001 and v[0] in (0.,1.),'Nonbinary lift')
            row.append(int(v[0]))
        rows.append(row)
    require(d==loom.repeat(r['draft']) and
            all(rows[j][i]==loom.pick(r['draft'],i,j) for i in range(d) for j in range(d)),
            'Drawdown no longer matches registered draft '+n)
    dyed=[v for i in (1,2) for v in c.getAttr(n+'Dyed.color%d'%i)[0]]
    scatter=[c.getAttr(src(n+'Scatter',i)+'.color')[0][0] for i in range(3)]
    return n,rows,dyed,scatter

def guide_name(n,key):
    return n+'_'+key+'_Guide'

def bind(r):
    n,draw,_,_=registered(r)
    root=c.createNode('transform',name=n+'Drawing')
    # X/Z bench in the scene, XY drawing in the editor. Leave the approved
    # thumbnail and shading assignment visible when reopening a book.
    pos=c.xform(n+'Bench',query=True,worldSpace=True,translation=True)
    c.setAttr(root+'.translate',*pos,type='double3')
    c.setAttr(root+'.rotateX',-90.)
    c.setAttr(root+'.visibility',False)
    c.addAttr(n,longName='spindleDrawing',attributeType='message')
    c.connectAttr(root+'.message',n+'.spindleDrawing')
    c.addAttr(root,longName='strand',attributeType='message',multi=True,indexMatters=True)
    attr(root,'stockID','string',r['uuid'])
    registry=[]
    for j,g in enumerate(drawing.guides(r,draw)):
        key=g['key']
        node=guide_name(n,key)
        pts=g['cv']
        t=c.curve(name=node,degree=3,point=pts,knot=list(range(-2,len(pts))))
        require(t==node,'Unable to reserve guide '+node)
        c.parent(t,root,relative=True)
        c.connectAttr(t+'.message',root+'.strand[%d]'%j)
        attr(t,'dyeIndex','long',g['ink'])
        for k,kind in ATTRS.items():attr(t,k,kind,getattr(g['yarn'],k))
        attr(t,'widthCm','doubleArray',[p[0] for p in g['sections']])
        attr(t,'depthCm','doubleArray',[p[1] for p in g['sections']])
        registry.append([key,list(g['period']),len(g['sections'])])
    attr(root,'registerJSON','string',json.dumps(registry,separators=(',',':')))
    return len(registry)

def resolved(n,entry,slot):
    key,period,count=entry
    t=guide_name(n,key)
    require(c.objExists(t),'Missing guide '+t)
    link(t+'.message',n+'Drawing.strand[%d]'%slot)
    require(c.listRelatives(t,parent=True)==[n+'Drawing'],'Guide removed from set '+t)
    mat=c.xform(t,q=True,objectSpace=True,matrix=True)
    require(all(abs(a-float(i%5==0))<.000001 for i,a in enumerate(mat)),
            'Edit CVs in local space, do not transform '+t)
    shapes=c.listRelatives(t,shapes=True,noIntermediate=True) or []
    require(len(shapes)==1 and c.nodeType(shapes[0])=='nurbsCurve','Missing curve '+t)
    sel=api.MSelectionList();sel.add(shapes[0])
    f=api.MFnNurbsCurve(sel.getDagPath(0))
    require(f.degree==3 and f.numSpans==count and list(f.knots())==list(range(-2,count+3)),
            'Broken cubic basis '+t)
    knots=[]
    for k in range(count+1):
        p,v=f.getDerivativesAtParam(float(k),api.MSpace.kObject)[:2]
        knots.append((p.x,p.y,p.z,v.x,v.y,v.z))
    w=c.getAttr(t+'.widthCm');h=c.getAttr(t+'.depthCm')
    require(len(w)==len(h)==count,'Missing section '+t)
    y=drawing.Yarn(w[0]*.5,h[0]*.5,**{k:c.getAttr(t+'.'+k) for k in ATTRS})
    return dict(key=key,period=period,ink=c.getAttr(t+'.dyeIndex'),yarn=y,
                sections=list(zip(w,h)),knots=knots)

def read(r):
    n,draw,dyed,scatter=registered(r)
    root=n+'Drawing'
    link(root+'.message',n+'.spindleDrawing')
    require(c.getAttr(root+'.stockID')==r['uuid'],'Swapped UID '+n)
    registry=json.loads(c.getAttr(root+'.registerJSON'))
    # CV and lay edits are allowed. A removed last strand must not pass
    # by shortening both the registry and message array in the same file.
    expected=[[g['key'],list(g['period']),len(g['sections'])] for g in drawing.guides(r,draw)]
    require(registry==expected,'Changed drawing topology '+n)
    slots=c.getAttr(root+'.strand',multiIndices=True)
    require(list(slots)==list(range(len(registry))) and
            len(c.listRelatives(root,children=True) or [])==len(registry),'Incomplete set '+n)
    lines=[resolved(n,entry,j) for j,entry in enumerate(registry)]
    payload=wire.packet(r,draw,lines,dyed,scatter)
    return payload,dict(key=r['key'],uuid=r['uuid'],cm=r['cm'],draft=r['draft'],
        roughness=r['roughness'],opacity=r['opacity'],dyed=dyed,scatter=scatter,
        drawdown=draw,strands=len(lines),stations=sum(len(t['knots'])-1 for t in lines),
        stockDigest=r['digest'],sha256=wire.inspect(payload,r['uuid']))

def probe(r):
    # Never save this in-memory scene. Run after the last successful read.
    n='Yarn'+r['key']
    t=c.listConnections(n+'Drawing.strand[0]',s=True,d=False)[0]
    a,b=t+'.message',n+'Drawing.strand[0]'
    old,_=read(r)
    phase=c.getAttr(t+'.phase')
    c.setAttr(t+'.phase',(phase+.31)%1.)
    require(old!=read(r)[0],'Edited strand silently ignored')
    c.setAttr(t+'.phase',phase)
    c.disconnectAttr(a,b)
    try:read(r)
    except ValueError as exc:print('Rejected disconnected guide',exc)
    else:raise AssertionError('Disconnected strand was accepted')
    c.connectAttr(a,b)
    require(old==read(r)[0],'Reattachment changed the result')
    c.delete(t)
    try:read(r)
    except ValueError as exc:print('Rejected deleted guide',exc)
    else:raise AssertionError('Removed strand was accepted')

def digest(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()

def run(args):
    src,dst=args.src.resolve(),args.dst.resolve()
    require(src!=dst,'Separate the drawing shop from its source')
    ones={}
    for spec in args.books:
        b,_,k=spec.partition(':')
        require(b in BOOKS,'Unknown book '+b)
        ones.setdefault(b,set()).add(k)
    dst.mkdir(exist_ok=True,parents=True)
    for book,subset in ones.items():
        path=src/(book+'.ma')
        scene=dst/(book+'.ma')
        table=json.loads((src/(book+'.json')).read_text())
        raw=loom.load(src/(book+'.loom'))
        require(len(raw)==len(table) and all(
            all(r[k]==v for k,v in row.items()) and
            str(uuid.uuid5(FAMILY,book+'/'+r['key']))==r['uuid'] for r,row in zip(table,raw)),
            'Wrong registration '+book)
        require((subset-{''})<={r['key']for r in table},'No such bolt '+book)
        rows=[r for r in table if '' in subset or r['key'] in subset]
        if args.action!='read':
            require(not scene.exists(),'Use a fresh destination for '+str(scene))
            c.file(str(path),open=True,force=True,prompt=False)
            for r in rows:print('Draw',r['key'],bind(r),flush=True)
            c.file(rename=str(scene));c.file(save=True,type='mayaAscii',force=False)
            c.file(new=True,force=True)
        if args.action=='make':continue
        c.file(str(scene),open=True,force=True,prompt=False)
        output=dst/book
        output.mkdir(exist_ok=True)
        receipts=[]
        for r in rows:
            body,receipt=read(r)
            item=output/(r['key']+'.yrn')
            item.write_bytes(body)
            require(wire.inspect(item.read_bytes(),r['uuid'])==receipt['sha256'],'Damaged output')
            receipts.append(receipt)
            print('Read',r['key'],receipt['strands'],receipt['stations'],len(body),flush=True)
        info=dict(format='YRN1',sceneSHA256=digest(scene),stockSHA256=digest(path),
                  sourceSHA256={s:digest(Path(__file__).with_name(s))
                    for s in ['spindle.py','wire.py','drawing.py']},rows=receipts)
        (dst/(book+'.spindle.json')).write_text(json.dumps(info,indent=1)+'\n')
        if args.probe:probe(rows[0])
        c.file(new=True,force=True)

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('src',type=Path)
    p.add_argument('dst',type=Path)
    p.add_argument('books',nargs='+')
    p.add_argument('--action',choices=('make','read','both'),default='both')
    p.add_argument('--probe',action='store_true')
    args=p.parse_args()
    sys.path.insert(0,str(args.src.resolve()))
    import loom
    from loom import api,c
    try:
        c.loadPlugin('xgenToolkit',quiet=True);c.loadPlugin('mtoa',quiet=True)
        print('Maya',c.about(version=True),'MtoA',c.pluginInfo('mtoa',q=True,version=True),flush=True)
        run(args)
    finally:loom.engineSession.uninitialize()
