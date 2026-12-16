"""Issue tiled, unlit material masters from registered Courses in Maya 2027."""
import argparse,hashlib,json,math,os,sys,time,uuid
from pathlib import Path
from Registry import HERE,SCENE,verify,book,require,input_spec,digest,SOLID,JOINT,FINES


def live(n,meta,folder):
    # The Reading.z aggregate is still physical matrix. It is never alpha.
    def joined(src,dst):
        require(c.isConnected(src,dst),'Disconnected '+dst)
    def fixed(dst,want):
        require(not c.listConnections(dst,s=True,d=False) and abs(c.getAttr(dst)-want)<1.e-6,
                'Wrong '+dst)
    q=book()[n]
    source=next(v for v in press.book(SCENE.resolve()) if v['key']==n)
    require(str(press.identity(source))==q['uuid'] and source['digest']==q['sourceChart'],'Stock identity')
    name,col,detail=press.names(source)
    require(n==name,'Wrong surface')
    dim=press.verify(name,col,detail,source,True)
    require(all(abs(a*10-b)<1.e-5 for a,b in zip(dim,q['physicalMm'][:3])),'Grade '+name)
    mesh=n+'BenchShape'
    sl=api.MSelectionList()
    sl.add(mesh)
    shape=api.MFnMesh(sl.getDagPath(0))
    groups,faces=shape.getConnectedShaders(0)
    require(len(groups)==1 and api.MFnDependencyNode(groups[0]).name()==n+'SG'
            and len(faces)==shape.numPolygons and all(i==0 for i in faces)
            and shape.numVertices>=24 and shape.numUVs()>0,'Unbound stock')
    joined(n+'.outColor',n+'SG.surfaceShader')
    for suffix,axis in [('Pigment','X'),('Section','Y'),('Scatter','Z')]:
        tag=n+suffix
        fixed(tag+'.interpolation',2)
        for i,(point,tint) in enumerate(q['ramps'][suffix]):
            knot=tag+'.colorEntryList[%d]'%i
            fixed(knot+'.position',point)
            for channel,v in zip('RGB',tint):fixed(knot+'.color'+channel,v)
        if meta:
            out=n+'PressScale'
            ends=q['ramps'][suffix]
            if suffix=='Scatter':ends=ends[::-1]
            for label,target in [('min',ends[0][0]),('max',ends[-1][0]),('oldMin',0),('oldMax',1)]:
                fixed(out+'.'+label+axis,target)
            joined(out+'.outValue'+axis,tag+'.vCoord')
    joined(n+'Section.outColorR',n+'Strike.bumpValue')
    joined(n+'Strike.outNormal',n+'.normalCamera')
    joined(n+'Section.outColorR',n+'Reading.input1X')
    joined(n+'Scatter.outColorR',n+'Reading.input1Y')
    joined(n+'Scatter.outColorR',n+'.specularRoughness')
    if meta:
        pair=n+'Press16'
        joined(n+'PressScale.outValueX',n+'Reading.input1Z')
        for chan,axis in zip('RGB','XYZ'):joined(pair+'.output'+chan,n+'PressScale.value'+axis)
        fixed(pair+'.blender',1./257.)
        for label,ch in [('High','2'),('Low','1')]:
            node=n+'Press'+label
            uv=node+'UV'
            joined(node+'.outColor',pair+'.color'+ch)
            joined(uv+'.outUV',node+'.uvCoord')
            joined(uv+'.outUvFilterSize',node+'.uvFilterSize')
            require(c.getAttr(node+'.colorSpace')=='Raw','Changed byte transfer')
            fixed(node+'.filterType',0)
            for axis in 'UV':
                fixed(uv+'.offset'+axis,0)
                fixed(uv+'.repeat'+axis,1)
                fixed(uv+'.mirror'+axis,0)
            fixed(uv+'.rotateUV',0)
            p=Path(c.getAttr(node+'.fileTextureName'))
            if not p.is_absolute():p=folder/p
            require(p.resolve()==folder/(label+'.tif') and digest(p)==meta[label],'Unregistered byte plane')
        require(json.loads(c.getAttr(n+'.pressRecord'))==meta,'Changed record')
    return dim,col,detail


def attach(n,folder):
    def wire(a,b):
        c.connectAttr(a,b,force=True)
    pair=c.shadingNode('blendColors',asUtility=True,name=n+'Press16')
    c.setAttr(pair+'.blender',1./257.)
    for label,ch in [('High','2'),('Low','1')]:
        node=c.shadingNode('file',asTexture=True,name=n+'Press'+label)
        uv=c.shadingNode('place2dTexture',asUtility=True,name=node+'UV')
        wire(uv+'.outUV',node+'.uvCoord')
        wire(uv+'.outUvFilterSize',node+'.uvFilterSize')
        c.setAttr(node+'.ignoreColorSpaceFileRules',1)
        c.setAttr(node+'.fileTextureName',str(folder/(label+'.tif')),type='string')
        c.setAttr(node+'.colorSpace','Raw',type='string')
        c.setAttr(node+'.filterType',0)
        wire(node+'.outColor',pair+'.color'+ch)
    scale=c.shadingNode('setRange',asUtility=True,name=n+'PressScale')
    for chan,axis,suffix in zip('RGB','XYZ',['Pigment','Section','Scatter']):
        stops=book()[n]['ramps'][suffix]
        if suffix=='Scatter':stops=stops[::-1]
        c.setAttr(scale+'.min'+axis,stops[0][0])
        c.setAttr(scale+'.max'+axis,stops[-1][0])
        c.setAttr(scale+'.oldMin'+axis,0.)
        c.setAttr(scale+'.oldMax'+axis,1.)
        wire(pair+'.output'+chan,scale+'.value'+axis)
        wire(scale+'.outValue'+axis,n+suffix+'.vCoord')
    wire(scale+'.outValueX',n+'Reading.input1Z')


def issue(opt,n,stamp):
    started=time.monotonic()
    row=book()[n]
    dims,seed=input_spec(row,opt.variant)
    dst=opt.dest/(n+'-'+str(opt.variant))
    dst.mkdir()
    c.file(new=True,force=True)
    c.file(str(SCENE.resolve()),open=True,prompt=False,force=True)
    dim,col,detail=live(n,None,None)
    hi,lo=(dst/k for k in ['High.tif','Low.tif'])
    start=time.monotonic()
    value=c.orraSection(row['process'],str(hi),str(lo),opt.side,*dims,seed)
    require(value==opt.side and hi.is_file() and lo.is_file(),'Expected full pair')
    milled=time.monotonic()-start
    attach(n,dst)
    meta=dict(uuid=row['uuid'],sourceChart=row['sourceChart'],sourceScene=row['sourceScene'],
              stockId=row['stockId'],process=row['process'],construction=row['construction'],
              variant=opt.variant,physicalMm=dims,seed=seed,side=opt.side,
              sampler=stamp,source=digest(HERE/'Sources.json'),High=digest(hi),Low=digest(lo))
    c.addAttr(n,longName='pressRecord',dataType='string')
    c.setAttr(n+'.pressRecord',json.dumps(meta,sort_keys=True),type='string')
    path=dst/(n+'.ma')
    c.file(rename=str(path))
    c.file(save=True,type='mayaAscii',force=True)
    c.file(new=True,force=True)
    c.file(str(path),open=True,force=True,prompt=False)
    require((dim,col,detail)==live(n,meta,dst),'Graph changed after reopen')
    printed=dst/(n+'.pnt')
    head=json.loads(c.orraPrint(col,detail,str(printed),uuid.UUID(row['uuid']).hex,opt.side,*dim,0))
    require(printed.stat().st_size==head['size'] and head['side']==opt.side,'Truncated surface')
    result=dict(key=n,book='Courses',uuid=row['uuid'],registration=row['sourceChart'],
                domain='surfaceHeight',cm=dim,scene=digest(path),colour=col,detail=detail,
                stock=meta,maya=c.about(version=True),mtoa=c.pluginInfo('mtoa',q=True,version=True),
                digest=digest(printed),sampler=digest(opt.press),**head)
    for src,pin in [(n+'PressLow.outColor',n+'Press16.color1'),
                    (n+'PressScale.outValueZ',n+'Scatter.vCoord'),
                    (n+'PressScale.outValueY',n+'Section.vCoord'),
                    (n+'PressScale.outValueX',n+'Reading.input1Z')]:
        c.disconnectAttr(src,pin)
        try:live(n,meta,dst)
        except ValueError as ex:
            kind='Unbound ' if pin==n+'Reading.input1Z' else 'Disconnected '
            require(str(ex)==kind+pin,'Unexpected rejection '+str(ex))
        else:raise ValueError('Accepted broken '+pin)
        c.connectAttr(src,pin)
    live(n,meta,dst)
    with printed.with_suffix('.receipt').open('x') as f:json.dump(result,f,indent=2,sort_keys=True)
    print('Street',n,'slot',row['stockId'],'side',opt.side,'seed',seed,'milled',round(milled,3),
          'graph',head['graphSeconds'],'four disconnections rejected, total',
          round(time.monotonic()-started,3),flush=True)


def run(opt):
    verify()
    require(c.about(version=True)=='2027','Maya 2027 only')
    plugin=HERE/'orraSection.bundle'
    stamp=digest(plugin)
    require((HERE/'Binding').read_text().split()==[digest(HERE/'Sources.json'),stamp],'Different host')
    files=json.loads((HERE/'Sources.json').read_text())
    require(all(digest(HERE/n)==v for n,v in files.items()),'Changed source')
    c.loadPlugin('xgenToolkit',quiet=True)
    c.loadPlugin('mtoa',quiet=True)
    c.loadPlugin(str(opt.press),quiet=True)
    c.loadPlugin(str(plugin),quiet=True)
    opt.dest.mkdir(parents=True,exist_ok=True)
    stocks=[]
    for part in opt.stocks:stocks.extend({'solid':SOLID,'joint':JOINT,'fines':FINES}.get(part,(part,)))
    require(len(set(stocks))==len(stocks) and all(k in book() for k in stocks),'Unknown or repeated section')
    start=time.monotonic()
    for index,n in enumerate(stocks):
        if index and time.monotonic()-start>=opt.seconds:
            print('Next',n,flush=True)
            return
        issue(opt,n,stamp)


if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('press',type=lambda q:Path(q).resolve())
    p.add_argument('dest',type=lambda q:Path(q).resolve())
    p.add_argument('stocks',nargs='+')
    p.add_argument('--side',type=int,choices=(2048,4096),default=2048)
    p.add_argument('--variant',type=int,default=1)
    p.add_argument('--seconds',type=float,default=33.)
    args=p.parse_args()
    require(os.environ.get('ORRA_JOB_FD'),'Use common launcher')
    from maya import standalone,cmds as c
    from maya.api import OpenMaya as api
    standalone.initialize(name='python')
    try:
        sys.path.insert(0,str(Path.cwd()/'Art/Foundry/Press'))
        import sheet as press
        run(args)
    finally:
        standalone.uninitialize()
