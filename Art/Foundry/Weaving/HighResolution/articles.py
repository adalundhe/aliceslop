"""Saint Orra working-cloth commission and editable local paths. Units are cm."""
import json, math, uuid
from pathlib import Path
from controls import require
from spindle import attr

ROLES='Fold Braid Lock Crease Tide Pull Mend Patch Darn Score Over Burnish Gather Pierce'.split()
EXPOSURE=('issued','shelter','face')
FIELDS='widthCm heightCm spanCm months cycles exposure deposit fading'.split()
PALETTE=['sew','fresh','ground']
PAINT=[k+y for k in PALETTE for y in 'RGB']
PATH='breadthCm pitchCm riseCm month'.split()
SOURCE=Path(__file__).with_name('Panels.goods')

def dye(text):
    def linear(x):return x/12.92 if x<=.04045 else ((x+.055)/1.055)**2.4
    return [linear(b/255.) for b in bytes.fromhex(text)]

def catalogue(src,mode):
    require(mode in EXPOSURE,'Unknown service condition')
    stock={}
    out={}
    for s in SOURCE.read_text().splitlines():
        if not s or s.startswith('#'):continue
        if s.startswith('@'):
            _,name,b,k,kind,n,m,depth,age,cycles,weather,dirt,fade,*inks=s.split()
            if b not in stock:stock[b]={r['key']:r for r in json.loads((src/(b+'.json')).read_text())}
            r=stock[b][k]
            origin=uuid.UUID(r['uuid'])
            w,h,_=r['cm']
            key=name if mode=='face' else name+mode.title()
            article=dict(key=key,book=b,kind=int(kind),stock=k,stockID=str(origin),stockCm=r['cm'],
                         uuid=str(uuid.uuid5(origin,'Outdoor/'+key)),condition=mode,
                         widthCm=w*int(n),heightCm=h*int(m),spanCm=float(depth),
                         months=float(age) if mode!='issued' else 0.,
                         cycles=float(cycles) if mode!='issued' else 0.,
                         exposure=float(weather)*dict(issued=0.,shelter=.13,face=1.)[mode],
                         deposit=float(dirt),fading=float(fade),paths=[])
            require(len(inks)==3 and name not in out,'Invalid colours or key')
            article.update(zip(PAINT,[v for ink in inks for v in dye(ink)]))
            out[name]=article
        else:
            role,label,w,p,z,when,*pts=s.split()
            curve=dict(name=label,role=ROLES.index(role),points=[])
            curve.update(zip(PATH,map(float,(w,p,z,when))))
            for point in pts:
                u,v=map(float,point.split(','))
                curve['points'].append([u*article['widthCm'],v*article['heightCm']])
            article['paths'].append(curve)
    for r in out.values():validate(r)
    return out

def validate(r):
    require(r['kind'] in range(1,8) and 2<=len(r['paths'])<=24,'Article family')
    require(len({s['name'] for s in r['paths']})==len(r['paths']),'Duplicate path')
    w,h,z=[r[k]for k in FIELDS[:3]]
    require(5<=w<=40 and 5<=h<=40 and .01<z<1 and z>=r['stockCm'][2],'Invalid registration')
    require(0<=r['months']<=240 and 0<=r['cycles']<=50000,'Unbounded use')
    require(all(0<=r[a]<=1 for a in FIELDS[5:]+PAINT),'Invalid finish')
    require(r['condition'] in EXPOSURE,'Invalid service mode')
    for g in r['paths']:
        points=g['points']
        require(g['role'] in range(len(ROLES)) and 2<=len(points)<=40,'Invalid stroke')
        role=ROLES[g['role']]
        # A constrained pitch prevents impossible lifts and collapsed punctures.
        if role=='Pierce':
            require(2.5*g['breadthCm']<g['pitchCm'],'Tack holes overlap')
        if role=='Gather':
            require(.12*g['breadthCm']<=g['pitchCm']<=.8*g['breadthCm'],'Gather cannot turn')
        if role=='Burnish':
            require(g['pitchCm']<=.33*g['breadthCm'],'Comb wider than contact')
        require(0<=g['month']<=240 and .01<=g['breadthCm']<=2 and .001<=g['riseCm']<=z,
                'Unbounded seam or time')
        require(0<=g['pitchCm']<=2 and (g['pitchCm']>=.03 or role in ['Crease','Fold','Tide']),
                'Invalid stitch spacing')
        require(all(len(p)==2 and 0<=p[0]<=w+.0001 and 0<=p[1]<=h+.0001 for p in points),'Off panel')
        require(all(math.dist(p,q)>.012 for p,q in zip(points,points[1:])),'Collapsed stroke')
        if role=='Patch':require(len(points)>=4 and math.dist(points[0],points[-1])<.00001,'Open patch')
    return r

def bind(c,r):
    validate(r)
    n='Yarn'+r['stock']
    root=c.createNode('transform',name=n+'Service')
    c.setAttr(root+'.rotateX',-90.)
    c.setAttr(root+'.visibility',False)
    c.addAttr(n,longName='workedFace',attributeType='message')
    c.connectAttr(root+'.message',n+'.workedFace')
    c.addAttr(root,longName='strokes',attributeType='message',multi=True,indexMatters=True)
    attr(root,'articleID','string',r['uuid'])
    attr(root,'baseID','string',r['stockID'])
    attr(root,'purpose','long',r['kind'])
    for k in FIELDS+PAINT:attr(root,k,'double',r[k])
    for j,g in enumerate(r['paths']):
        t=c.curve(name=n+'_'+g['name']+'_Work',degree=1,point=[(x,y,0.) for x,y in g['points']])
        c.parent(t,root,relative=True)
        c.connectAttr(t+'.message',root+'.strokes[%s]'%j)
        attr(t,'purpose','long',g['role'])
        for k in PATH:attr(t,k,'double',g[k])

def recover(c,api,r):
    n='Yarn'+r['stock']
    root=n+'Service'
    # Detached service and yarn sets are both fatal. Open the correct scene.
    require(c.isConnected(root+'.message',n+'.workedFace'),'Disconnected article')
    require(c.getAttr(root+'.articleID')==r['uuid'] and c.getAttr(root+'.baseID')==r['stockID']
            and c.getAttr(root+'.purpose')==r['kind'],'Wrong service source')
    actual=dict(r,paths=[])
    for k in FIELDS+PAINT:actual[k]=c.getAttr(root+'.'+k)
    for k in FIELDS[:3]:require(abs(actual[k]-r[k])<1.e-6,'Changed dimensions')
    require(c.getAttr(root+'.strokes',multiIndices=True)==list(range(len(r['paths']))),'Lost path')
    for j,g in enumerate(r['paths']):
        t=n+'_'+g['name']+'_Work'
        require(c.objExists(t) and c.isConnected(t+'.message',root+'.strokes[%s]'%j),'Missing repair curve')
        require(c.listRelatives(t,parent=True)==[root],'Detached path')
        mat=c.xform(t,q=True,objectSpace=True,matrix=True)
        require(all(abs(a-float(k%5==0))<1.e-6 for k,a in enumerate(mat)),'Edit local CVs')
        shape=c.listRelatives(t,shapes=True,noIntermediate=True)
        require(len(shape)==1 and c.getAttr(t+'.purpose')==g['role'],'Wrong repair type')
        selection=api.MSelectionList();selection.add(shape[0])
        curve=api.MFnNurbsCurve(selection.getDagPath(0))
        require(curve.degree==1 and curve.numCVs==len(g['points']),'Wrong editable path')
        derived=dict(g,points=[])
        for p in curve.cvPositions(api.MSpace.kObject):
            require(abs(p.z)<1.e-5,'Edit path in the material plane')
            derived['points'].append([p.x,p.y])
        for k in PATH:derived[k]=c.getAttr(t+'.'+k)
        actual['paths'].append(derived)
    return validate(actual)

def wire(r):
    validate(r)
    a=['GOODS1',uuid.UUID(r['uuid']).hex,uuid.UUID(r['stockID']).hex,
       r['kind'],*r['stockCm'],*(r[k] for k in FIELDS+PAINT),len(r['paths'])]
    for g in r['paths']:
        a.extend([g['role'],*(g[k] for k in PATH),len(g['points'])])
        for p in g['points']:a.extend(p)
    return (' '.join(map(str,a))+'\n').encode()
