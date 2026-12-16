"""Create real Arnold standard-volume shaders, then read their world-space
Maya density inputs from a fresh scene, including the interior of each cell."""
from pathlib import Path
import sys,os,math,hashlib,json,random,uuid
if not os.environ.get('ORRA_JOB_FD'): raise RuntimeError('Use project lock')
books=Path.cwd()/'Art/Foundry'
sys.path[:0]=[str(books/'Condensates'),str(books/'Courses')]
from Airborne import read
from master import grey
from courses import c,api,om,render,blend,utility,connect,linear,np
from maya import standalone

def position(i):
    return [260*(i%5),0,180*(i//5)]
def assign(pin,v):
    if isinstance(v,str):c.setAttr(pin,v,type='string')
    elif isinstance(v,(list,tuple)):c.setAttr(pin,*v,type='double3')
    else:c.setAttr(pin,v)

def section(row):
    return [row[k+'Cm'] for k in ('width','height','depth')]
def grain(r):
    return {'densityChannel':'','scatterColorChannel':'','transparentChannel':'',
            'scatter':r['scatterAlbedo'],'scatterAnisotropy':r['scatterAnisotropy'],
            'scatterColor':linear(r['scatterTint'])}
def controlled(tag,a,b):
    m=utility('multDL',tag)
    connect(a,m+'.input1')
    if isinstance(b,str):connect(b,m+'.input2')
    else:c.setAttr(m+'.input2',b)
    return m+'.output'
def world(tag,axis,dim,centre):
    # Convert the world sample to a bounded local coordinate on the full block.
    q=utility('samplerInfo',tag+'Location')
    j=controlled(tag+'Scaled',q+'.pointWorld'+axis,.998/dim)
    z=utility('addDL',tag+'Centred')
    connect(j,z+'.input1');c.setAttr(z+'.input2',.5-.998*centre/dim)
    return z+'.output'
def make(i,r):
    n='Orra'+r['key']
    form=r['process']
    rng=random.Random(uuid.UUID(r['uuid']).int)
    def structure(key,size,a,b,h,jag,amount,depth):
        s=c.shadingNode('solidFractal',name=n+key,asTexture=True)
        local=c.shadingNode('place3dTexture',name=n+key+'Position',asUtility=True)
        p=position(i)
        for k,v in zip(('X','Y','Z'),(a,b,h)):
            assign(local+'.scale'+k,size*v)
        assign(local+'.rotateZ',r['fallDeg']+rng.uniform(-4,4))
        for k,x in zip(('X','Y','Z'),p):
            assign(local+'.translate'+k,x+size*rng.uniform(-3,3))
        connect(local+'.worldInverseMatrix[0]',s+'.placementMatrix')
        for k,v in [('amplitude',amount),('ratio',.472),('frequencyRatio',2.11),('depthMax',depth),('inflection',jag)]:
            assign(s+'.'+k,v)
        return s+'.outColorR'
    # The largest scale follows the plume. Finer breakup crosses that axis.
    a,b,z={
        'ground':(1.71,.32,.96),'loft':(.82,1.44,1.07),'baffle':(.51,1.13,.7),
        'sheet':(1.32,.48,.73),'plume':(.45,1.91,.65),'veil':(1.36,1.19,1.34)
    }[form]
    body=structure('Body',r['largeCm'],a,b,z,False,.91,4)
    filaments=structure('Swirls',r['midCm'],.47+a*.32,.64+b*.51,1.27,True,.83,3)
    grainlets=structure('Wake',r['smallCm'],1.77,.91,.73,False,.83,2)
    mixture=blend(n+'Suspension',[(body,.546),(filaments,.267),(grainlets,.187)])
    j=r['clumping']
    condensate=grey(n+'Concentration',mixture,[(0.,.002),(.048+.292*j,.008),(.235+.26*j,.248),
                     (.55+.16*j,.805),(.87,.983),(1.,.99)])
    w,h,d=section(r)
    y=world(n+'Altitude','Y',h,position(i)[1])
    vertical=grey(n+'Vertical',y,{'ground':[(0.,.84),(.19,.981),(.56,.397),(.86,.08),(1.,.005)],
        'loft':[(0.,.179),(.21,.784),(.475,.963),(.83,.581),(1.,.07)],
        'baffle':[(0.,.125),(.32,.37),(.56,.471),(.78,.984),(.966,.77),(1.,.03)],
        'sheet':[(0.,.018),(.19,.58),(.44,.902),(.78,.714),(1.,.03)],
        'plume':[(0.,.223),(.131,.824),(.263,.953),(.614,.621),(.93,.14),(1.,.002)],
        'veil':[(0.,.618),(.173,.82),(.41,.94),(.793,.843),(1.,.494)]}[form])
    x=world(n+'Across','X',w,position(i)[0])
    depth=world(n+'Length','Z',d,position(i)[2])
    if form=='plume':
        drift=.17*math.sin(math.radians(r['fallDeg']))
        x=blend(n+'Drift',[(x,.69),(y,drift),(body,.103)])
        c.setAttr(n+'Drift.input1D[3]',.103-.5*drift)
    side=.294 if form=='plume' else (.201 if form=='loft' else .086)
    rim=grey(n+'Lateral',x,[(0.,.001),(side,.042),(.382,.729),(.491,.981),(.683,.612),(1.-side,.082),(1.,.004)])
    end=grey(n+'Distal',depth,[(0.,.001),(.186,.634),(.49,.968),(.78,.812),(1.,.013)])
    shape=controlled(n+'Profile',controlled(n+'Ellipse',rim,end),vertical)
    amount=controlled(n+'Field',shape,condensate)
    rate=controlled(n+'Extinction',amount,r['extinctionPerCmAtUnitShape'])
    shader=c.shadingNode('aiStandardVolume',name=n,asShader=True)
    for k,v in grain(r).items():assign(shader+'.'+k,v)
    connect(rate,shader+'.density')
    sg=c.sets(renderable=True,noSurfaceShader=True,empty=True,name=n+'Plume')
    connect(shader+'.outColor',sg+'.volumeShader')
    mesh=c.polyCube(name=n+'Envelope',w=w,h=h,d=d,ch=True)[0]
    c.move(*position(i),mesh,absolute=True)
    c.sets(mesh,forceElement=sg)
    assign(mesh+'Shape.aiStepSize',r['smallCm']*.33)
    assign(mesh+'Shape.aiOpaque',False)
    c.addAttr(shader,longName='mediumWitness',dataType='string')
    assign(shader+'.mediumWitness',json.dumps(r,sort_keys=True))
def check(i,r):
    n='Orra'+r['key']
    if c.nodeType(n)!='aiStandardVolume':raise ValueError('Volume shader absent')
    tests=[(n+'.outColor',n+'Plume.volumeShader'),(n+'Extinction.output',n+'.density'),
           (n+'Field.output',n+'Extinction.input1'),(n+'Concentration.outColorR',n+'Field.input2')]
    for a,b in tests:
        if not c.isConnected(a,b):raise ValueError('Detached '+b)
    if c.listConnections(n+'Plume.surfaceShader',s=True,d=False):raise ValueError('Surface substituted for volume')
    if abs(c.getAttr(n+'Extinction.input2')-r['extinctionPerCmAtUnitShape'])>1.e-9:raise ValueError('Scale')
    if json.loads(c.getAttr(n+'.mediumWitness'))!=r:raise ValueError('Changed medium')
    for k,v in grain(r).items():
        q=c.getAttr(n+'.'+k)
        if isinstance(v,str):
            if q and q!=v:raise ValueError('Channel override')
        elif not np.allclose(np.asarray(q).ravel(),v,rtol=1.e-6,atol=1.e-6):
            raise ValueError('Medium setting '+k)
    shape=n+'EnvelopeShape'
    sel=api.MSelectionList();sel.add(shape)
    mesh=api.MFnMesh(sel.getDagPath(0));slots,faces=mesh.getConnectedShaders(0)
    if len(slots)!=1 or any(f!=0 for f in faces) or api.MFnDependencyNode(slots[0]).name()!=n+'Plume':
        raise ValueError('Missing volume assignment')
    xyz=mesh.getPoints(api.MSpace.kWorld)
    sites=np.array([[p.x,p.y,p.z]for p in xyz])
    if len(sites)!=8 or not np.allclose(np.ptp(sites,axis=0),section(r),atol=1e-4):raise ValueError('Wrong volume size')
    if not np.allclose(sites.mean(axis=0),position(i),atol=1.e-4):raise ValueError('Wrong frame')
    if c.getAttr(shape+'.aiOpaque') or abs(c.getAttr(shape+'.aiStepSize')-r['smallCm']*.33)>1.e-5:raise ValueError('Opaque volume')
    return n
def recover(i,r,n):
    # Sample the connection driving Arnold, at different depths. Each witness
    # is a genuine interior point in the mesh. No rendering of a proxy card.
    points=om.MFloatPointArray();widths=om.MFloatArray()
    x,y,z=position(i)
    w,h,d=section(r)
    for k in range(n):
        for j in range(n):
            for t in range(n):
                points.append(om.MFloatPoint(x+w*((t+.5)/n-.5),y+h*((j+.5)/n-.5),z+d*((k+.5)/n-.5)))
                widths.append(min(w,h,d)/(n*100))
    u=om.MFloatVectorArray();v=om.MFloatVectorArray()
    pin='Orra'+r['key']+'Extinction.output'
    render.MRenderUtil.sampleShadingNetwork(pin,n**3,False,False,om.MFloatMatrix(),points,None,None,None,points,None,None,widths,u,v)
    if u.length()!=n**3:raise ValueError('No volume readback')
    a=np.asarray([u[j][0] for j in range(n**3)],np.float32).reshape(n,n,n)
    if not np.all(np.isfinite(a)) or a.min()<0 or a.max()>r['extinctionPerCmAtUnitShape']*1.001:
        raise ValueError((pin,'Out of range',a.min(),a.max(),r['extinctionPerCmAtUnitShape']))
    if any(np.max(abs(np.diff(a,axis=axis)))<1.e-10 for axis in range(3)):
        raise ValueError((pin,'Missing spatial dimension',a.min(),a.max()))
    return a
def issue(home,book,mode,side,keys):
    c.loadPlugin('xgenToolkit',quiet=True);c.loadPlugin('mtoa',quiet=True)
    rows=read(Path.cwd(),book)
    if set(keys)-set(t['key'] for t in rows):raise ValueError(keys)
    if mode=='make' and keys:raise ValueError('Issue full shelf')
    home.mkdir(parents=True,exist_ok=True)
    src=home/(book+'.ma')
    c.file(new=True,force=True);c.currentUnit(linear='cm')
    if mode=='make':
        if src.exists():raise FileExistsError(src)
        for i,r in enumerate(rows):make(i,r)
        c.file(rename=str(src));c.file(save=True,type='mayaAscii',force=True)
        c.file(new=True,force=True)
    c.file(str(src),open=True,force=True,prompt=False)
    output=home/(mode+str(side)+''.join(keys));output.mkdir()
    table=[]
    for i,r in enumerate(rows):
        n=check(i,r)
        if keys and r['key'] not in keys:continue
        a=recover(i,r,side)
        col=a.astype(np.float64).mean(axis=0)*r['depthCm']
        out=output/(r['key']+'.f32')
        a.tofile(out)
        if mode=='check':
            old=home/('make'+str(side))/(r['key']+'.f32')
            if old.read_bytes()!=out.read_bytes():raise ValueError('Repeat changed '+r['key'])
        table.append(dict(r,densityPin=n+'Extinction.output',shader=n,shape=n+'EnvelopeShape',n=side,
                          densityDigest=hashlib.sha256(out.read_bytes()).hexdigest(),
                          depthAxisTransmission=float(np.exp(-col).mean()),minTau=float(col.min()),maxTau=float(col.max())))
        print(n,a.shape,float(np.mean(a)),table[-1]['depthAxisTransmission'],flush=True)
    for u,v in [('Extinction.output','.density'),('.outColor','Plume.volumeShader'),('Field.output','Extinction.input1')]:
        n='Orra'+rows[0]['key']
        c.disconnectAttr(n+u,n+v)
        try:check(0,rows[0])
        except ValueError as e:
            if 'Detached' not in str(e):raise
        else:raise ValueError('Detached volume accepted')
        c.connectAttr(n+u,n+v);check(0,rows[0]);check(len(rows)-1,rows[-1])
    c.file(new=True,force=True)
    ids=set(t['densityDigest'] for t in table)
    if len(ids)!=len(table):raise RuntimeError('Repeated density')
    (output/'Samples.json').write_text(json.dumps(dict(scene=hashlib.sha256(src.read_bytes()).hexdigest(),records=table),indent=1)+'\n')
    print('VOLUMES',mode,len(table),side,flush=True)
if __name__=='__main__':
    try:
        _,folder,book,mode,n,*selected=sys.argv
        if mode not in ('make','check','fine') or not 12<=int(n)<=256: raise ValueError(mode)
        issue(Path(folder),book,mode,int(n),selected)
    finally:standalone.uninitialize()
