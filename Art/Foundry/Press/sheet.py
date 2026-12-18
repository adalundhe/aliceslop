"""Print live Maya graphs at their production extent. Run in the job lock."""
from pathlib import Path
from hashlib import sha256
import argparse, json, math, os, sys, time, uuid
from maya import standalone
from maya import cmds as c
import index as registry
from Scatter import transmission

def identity(x):
    return uuid.UUID(x['uuid'])
def book(src):
    if src.stem!='Courses':return json.loads(src.with_suffix('.json').read_text())
    root=src.parents[3]
    raw=(root/'OrraMetal/Resources/Fabric.json').read_bytes()
    return [dict(key=t['id'],uuid=t['uuid'],digest=sha256(raw).hexdigest(),opacity=1.,
                 maya=dict(surface=t['id'],pigment=t['id']+'Pigment.outColor',parameters=t['id']+'Reading.output'),
                 mineralChart=True) for t in json.loads(raw)['resources']]
def names(row):
    m=row['maya']
    n=m.get('surface',m.get('material'))
    if not n:
        if 'warp' not in row:raise ValueError('Source plug not recorded')
        n='Yarn'+row['key']
        return n,n+'Pigment.output',n+'Reading.output'
    colour=m.get('colourPlug',m.get('colour',m.get('pigment')))
    parameters=m.get('detailPlug',m.get('parameters'))
    if not(colour and parameters):raise ValueError('Missing linkage '+n)
    return n,colour,parameters
def verify(n,colour,parameters,row,normal):
    if c.nodeType(n)!='aiStandardSurface':raise ValueError('material '+n)
    if not c.isConnected(colour,n+'.baseColor'):raise ValueError('pigment '+n)
    reads=parameters.split('.')[0]
    def source(pin):
        values=c.listConnections(pin,s=True,d=False,p=True)
        if not values or len(values)!=1:raise ValueError('Unbound '+pin)
        return values[0]
    if source(n+'.specularRoughness')!=source(reads+'.input1Y'):raise ValueError('roughness '+n)
    if normal:
        bump=source(n+'.normalCamera').split('.')[0]
        if source(bump+'.bumpValue')!=source(reads+'.input1X'):raise ValueError('bump '+n)
        depth=float(c.getAttr(bump+'.bumpDepth'))
    else:
        if not c.getAttr(n+'.transmission')>0 or c.listConnections(n+'.normalCamera',s=True,d=False):
            raise ValueError('Attempted displacement of liquid sample '+n)
        depth=float(c.getAttr(n+'.depthCm'))
    if row.get('mineralChart'):
        if not source(reads+'.input1Z'):raise ValueError('Missing matrix '+n)
        return [float(c.getAttr(n+'.plateCm'))]*2+[depth],{}
    fields=[float(c.getAttr(n+'.'+a))for a in ('widthCm','heightCm')]+[depth]
    if len(row['cm'])!=3 or max(abs(a-b)for a,b in zip(row['cm'],fields))>1.e-4:raise ValueError('dimension mismatch '+n)
    spec=registry.solid_interval(row)
    if spec:
        if (not normal or not c.isConnected(colour,n+'.transmissionColor') or
                abs(c.getAttr(n+'.transmission')-spec['amount'])>=1.e-6 or
                abs(10.*c.getAttr(n+'.transmissionDepth')-spec['referenceMm'])>=1.e-5):
            raise ValueError('Unbound solid transmission '+n)
    mode=registry.requested_area(row)
    if mode is None:return fields,{}
    if (c.nodeType(reads)!='multiplyDivide' or parameters!=reads+'.output' or
            c.getAttr(reads+'.operation')!=1 or c.getAttr(reads+'.input2Z')!=1. or
            any(c.listConnections(reads+k,s=True,d=False) for k in ('.input2Z','.operation'))):
        raise ValueError('Unsupported opacity arithmetic '+reads)
    if mode=='opaqueBacked':
        solid=(not any(c.listConnections(pin,s=True,d=False) for pin in (n+'.opacity',reads+'.input1Z')) and
               tuple(c.getAttr(n+'.opacity')[0])==(1.,1.,1.) and c.getAttr(reads+'.input1Z')==1.)
        return fields,registry.aperture(row,None,parameters,solid)
    layer=source(reads+'.input1Z').split('.')[0]
    if (c.nodeType(layer)!='ramp' or not c.isConnected(layer+'.outColorR',reads+'.input1Z') or
            not c.isConnected(layer+'.outColor',n+'.opacity')):
        raise ValueError('Disconnected opacity '+n)
    if mode=='cutout':
        shape=row['maya'].get('shape',n+'CouponShape')
        if c.getAttr(shape+'.aiOpaque'):raise ValueError('Opaque substitution '+n)
    return fields,registry.aperture(row,layer,parameters,False)


def run(opt):
    start=time.monotonic()
    c.loadPlugin('xgenToolkit',quiet=True)
    c.loadPlugin('mtoa',quiet=True)
    c.loadPlugin(str(opt.plugin.resolve()))
    version=c.about(version=True)
    if str(version)!='2027':raise RuntimeError(version)
    summary=dict(maya=version,mtoa=c.pluginInfo('mtoa',q=True,version=True),
                 sampler=sha256(opt.plugin.read_bytes()).hexdigest())
    print('Foundry',summary,flush=True)
    emitted=0
    completed=0
    visited=set()
    for clip in opt.books:
        f,*only=clip.split(':')
        src=Path(f).resolve()
        allrows=book(src)
        if only and set(only)-{q['key']for q in allrows}:raise ValueError('Bad selection '+clip)
        folder=opt.dest/src.stem
        folder.mkdir(parents=True,exist_ok=True)
        scene=sha256(src.read_bytes()).hexdigest()
        loaded=False
        for row in allrows:
            key=row['key']
            if only and key not in only:continue
            uid=identity(row)
            if uid in visited:raise ValueError('Repeated material '+key)
            visited.add(uid)
            plane=row.get('domain','surfaceHeight')
            expected=dict(**summary,scene=scene,key=key,book=src.stem,uuid=str(uid),domain=plane,
                          side=opt.side,registration=row['digest'])
            dest=folder/(key+'.pnt')
            receipt=dest.with_suffix('.receipt')
            if plane=='opticalThickness':
                expected.update(scatterIntervals=opt.scatter_intervals,scatterToleranceSteps=opt.scatter_tolerance_steps)
            if not loaded:
                c.file(new=True,force=True)
                c.file(str(src),open=True,force=True,prompt=False,executeScriptNodes=False)
                loaded=True
            n,a,b=names(row)
            dimensions,area=verify(n,a,b,row,plane=='surfaceHeight')
            expected.update(area)
            if receipt.exists():
                checked=registry.document(receipt)
                registry.area_stamp(expected,checked,opt.side)
                if any(checked.get(k)!=v for k,v in [('colour',a),('detail',b),('cm',dimensions)]):
                    raise ValueError('Changed graph output '+key)
                if not dest.exists() or not all(checked.get(k)==v for k,v in expected.items()):
                    raise ValueError('Stale output '+str(dest))
                if dest.stat().st_size!=checked['size'] or sha256(dest.read_bytes()).hexdigest()!=checked['digest']:
                    raise ValueError('Incomplete chart '+key)
                completed+=1
                continue
            if dest.exists() or dest.with_suffix('.pnt.pending').exists():raise ValueError('Unreceipted print '+str(dest))
            if emitted and (time.monotonic()-start>=opt.seconds or emitted>=opt.count):
                print('Batch complete',completed,emitted,'next',src.stem,key,flush=True)
                return
            # The independent reading is an actual Maya ramp at the same UVs.
            # A constant is admitted only after both unconnected pins read one.
            extra=[]
            if area:extra=[area['coveragePlug'][:-1] if 'coveragePlug' in area else 'unit']
            if plane=='opticalThickness':
                curve=transmission(n,a,b,opt.scatter_intervals)
                if curve['sectionCm']!=dimensions[2] or curve['nodeUuid']!=c.ls(n,uuid=True)[0]:
                    raise ValueError('Transmission on the wrong physical section')
                expected['transmission']=dict(curve, rgb=[v for rgb in curve['rgb'] for v in rgb])
                encoded=' '.join(format(v,'.9g') for rgb in curve['rgb'] for v in rgb)
                extra=[curve['scatter'],opt.scatter_tolerance_steps,encoded]
            # Single evaluation of six source channels. The transient nodes
            # are never assigned to an object or written into the source.
            shader=c.shadingNode('surfaceShader',asShader=True,skipSelect=True)
            sg=c.sets(renderable=True,noSurfaceShader=True,empty=True)
            try:
                c.connectAttr(a,shader+'.outColor')
                c.connectAttr(b,shader+'.outTransparency')
                c.connectAttr(shader+'.outColor',sg+'.surfaceShader')
                if not (c.isConnected(a,shader+'.outColor') and
                        c.isConnected(b,shader+'.outTransparency') and
                        c.isConnected(shader+'.outColor',sg+'.surfaceShader')):
                    raise ValueError('Incomplete emission wiring on '+key)
                record=json.loads(c.orraPrint(sg,'MayaSourcePair',str(dest.resolve()),uid.hex,
                                              opt.side,*dimensions,int(not row.get('mineralChart')),*extra))
            finally:
                c.delete(sg,shader)
            if plane=='opticalThickness' and (record['scatterSamples']!=opt.side**2 or
                not 0<=record['scatterPeakError']<=opt.scatter_tolerance_steps/65535.):
                raise ValueError('Incomplete transmission response on '+key)
            if dest.stat().st_size!=record['size'] or record['side']!=opt.side:
                raise ValueError('Output extent')
            entry=dict(expected,**record,colour=a,detail=b,cm=dimensions,digest=sha256(dest.read_bytes()).hexdigest())
            registry.area_stamp(expected,entry,opt.side)
            with receipt.open('x') as f:f.write(json.dumps(entry,sort_keys=True,indent=2)+'\n')
            emitted+=1
            print('Printed',key,opt.side,record['size'],record['checksum'],record['graphSeconds'],flush=True)
    print('Books complete',completed,emitted,flush=True)
if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('plugin',type=Path)
    p.add_argument('dest',type=Path)
    p.add_argument('books',nargs='+')
    p.add_argument('--side',type=int,choices=(2048,4096,8192),default=2048)
    p.add_argument('--scatter-intervals',type=int,default=256)
    p.add_argument('--scatter-tolerance-steps',type=int,default=8)
    p.add_argument('--seconds',type=float,default=36.)
    p.add_argument('--count',type=int,default=10)
    opt=p.parse_args()
    if not os.environ.get('ORRA_JOB_FD'):raise RuntimeError('Acquire the shared job lock')
    standalone.initialize(name='python')
    try:run(opt)
    finally:standalone.uninitialize()
