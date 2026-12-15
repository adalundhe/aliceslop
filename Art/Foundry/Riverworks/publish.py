"""Cook the saved Maya tissue. No copies of Maya graph formulas at runtime.

Geometry samples are indexed by absorbed water fraction. Pigment and
roughness are resolved through each face's connected standardSurface.
Two endpoint layers per material suffice only for an affine wet response.
Each plant has one shared relief layer sampled from its bump input.
"""
from pathlib import Path
from math import dist, fsum, sqrt, isfinite
from struct import pack
from uuid import UUID
import sys, zlib, json
from displacement import closed_domain
import maya.standalone
maya.standalone.initialize(name='python')
from maya import cmds as c
from maya.api import OpenMaya as om
import measure, rig
from sample import sample

STEPS=9
TEXELS=128

def require(ok,label):
    if not ok:raise ValueError(label)

def connection(plug):
    src=c.connectionInfo(plug,sourceFromDestination=True)
    require(src,"Unbound "+plug)
    return src

def luminance(plug):
    n,d=plug.split('.',1)
    p=c.attributeQuery(d,node=n,listParent=True)
    return n+'.'+p[0] if p else plug

def srgb(x):
    require(-.00001<=x<=1.00001,str(x))
    return round(255*(x*12.92 if x<=.0031308 else 1.055*pow(x,1./2.4)-.055))

def material(name,shader,header,layers):
    require(c.nodeType(shader)=='standardSurface',shader)
    rgb=connection(shader+'.baseColor')
    rough=luminance(connection(shader+'.specularRoughness'))
    bump=connection(shader+'.normalCamera').split('.')[0]
    h=luminance(connection(bump+'.bumpValue'))
    require(c.nodeType(bump)=='bump2d',bump)
    require(c.getAttr(shader+'.metalness')==0 and c.getAttr(shader+'.emission')==0,shader)
    ior=c.getAttr(shader+'.specularIOR')
    depth=c.getAttr(bump+'.bumpDepth')
    require(1<ior<2.6 and 0<depth<1,shader)
    require(c.getAttr(shader+'.base')==1.,shader+' base')
    def signal(load,n):
        c.setAttr(name+'.waterLoad',load)
        a=sample(rgb,n)
        b=sample(rough,n)
        require(max(abs(v[0]-v[1])+abs(v[1]-v[2]) for v in b)<1.e-5,rough)
        return [base+(r[0],) for base,r in zip(a,b)]
    probe=[signal(x,9) for x in (0.,.3,1.)]
    require(max(abs(y[k]-(.7*x[k]+.3*z[k])) for x,y,z in zip(*probe) for k in range(4))<.00001,
            'Nonlinear shading response in '+shader)
    require(max(abs(x[3]-z[3]) for x,z in zip(probe[0],probe[2]))>.002,'No cuticle response')
    for load in (0.,1.):
        p=signal(load,TEXELS)
        tex=bytes(v for a,b,d,r in p for v in (srgb(a),srgb(b),srgb(d),round(255*r)))
        require(len(tex)==4*TEXELS*TEXELS,shader)
        layers.append(tex)
    c.setAttr(name+'.waterLoad',0.)
    header.extend(pack('<ff',ior,depth))
    return h

def surface(name,shaders,mat):
    header=bytearray()
    layers=[]
    shared=set()
    for shader in shaders:
        shared.add(material(name,shader,header,layers))
    require(len(shared)==1,'Expected a shared venation field')
    h=next(iter(shared))
    vals=[]
    for wet in (0.,1.):
        c.setAttr(name+'.waterLoad',wet)
        vals.append(sample(h,TEXELS))
    require(vals[0]==vals[1],'Height changes with water load')
    c.setAttr(name+'.waterLoad',0.)
    # Store height in the linear alpha lane of the sRGB array.
    layers.append(bytes(v for x in vals[0] for v in (0,0,0,round(255*x[0]))))
    mat.extend(header)
    return b''.join(layers)

def topology(fn):
    engines,slots=fn.getConnectedShaders(0)
    require(len(slots)==fn.numPolygons and min(slots)>=0,'No material on a face')
    linked=[connection(om.MFnDependencyNode(e).name()+'.surfaceShader').split('.')[0] for e in engines]
    return [(linked[slots[i]],tuple(fn.getPolygonVertices(i)),
             tuple(fn.getPolygonUV(i,k) for k in range(3))) for i in range(fn.numPolygons)]

def xyz(v):
    return tuple(v[k] for k in range(3))

def unit(v):
    n=sqrt(fsum(x*x for x in v))
    require(.7<n<1.01,'Bad length for a tissue normal')
    return tuple(x/n for x in v)

def load(fn,node,hydro):
    c.setAttr(node+'.waterLoad',hydro)
    positions=[xyz(p) for p in fn.getPoints(om.MSpace.kObject)]
    normals=fn.getNormals(om.MSpace.kObject)
    ids=fn.getNormalIds()[1]
    return positions, [unit(xyz(normals[j])) for j in ids]

def mesh(node,level,chart,datum,section):
    import ngSkinTools2.api as ng
    block=bytearray()
    label=node+level
    c.setAttr(node+'.waterLoad',0.)
    shapes=c.listRelatives(label,shapes=True,noIntermediate=True,fullPath=True)
    require(len(shapes)==1 and len(ng.init_layers(label).list())==4,'Incomplete rig on '+label)
    fn=rig.mesh(shapes[0])
    faces=topology(fn)
    require(all(len(f)==3 for _,f,_ in faces),label)
    keys={}
    table=bytearray()
    # Reuse only if the entire normal chart is shared. Include UV splits,
    # flat face banks and the final connected material in vertex identity.
    states=[load(fn,node,i/(STEPS-1)) for i in range(STEPS)]
    require(topology(fn)==faces,'Topology changed with loading')
    for index,(shader,tri,uv) in enumerate(faces):
        require(shader in chart,shader)
        for k,pos in enumerate(tri):
            j=index*3+k
            key=pos,uv[k],chart.index(shader),tuple(s[1][j] for s in states)
            table.extend(pack('<H',keys.setdefault(key,len(keys))))
    dry=measure.measure([[states[0][0][j] for j in t] for _,t,_ in faces])
    if level=='Near':
        section.update(id=node, area=dry['trueAreaCm2'], controls=closed_domain(states,faces))
        for key in ('lengthCm','widthCm','areaCm2','displacedCm3'):
            require(abs(dry[key]-datum[key])<.0001,'Recook stock for '+label+' '+key)
    block.extend(pack('<II',len(keys),len(table)//2))
    for pos,(u,v),slot,_ in keys:
        require(0<=u<=1 and 0<=v<=1,'UV bounds')
        block.extend(pack('<ffI',u,v,slot))
    block.extend(table)
    for s,(points,normals) in enumerate(states):
        gauge=measure.measure([[points[j] for j in t] for _,t,_ in faces])
        require(gauge['displacedCm3']>0,'Inside out '+label)
        for pos,_,__,arcs in keys:
            p=points[pos]
            require(all(isfinite(x) and abs(x)<100 for x in p),'Sheet origin')
            block.extend(pack('<3f3h',*p,*(round(x*32767) for x in arcs[s])))
    worst=normal=0.
    for k in range(STEPS-1):
        p,n=load(fn,node,(k+.5)/(STEPS-1))
        for values,a,b,tip in ((p,states[k][0],states[k+1][0],False),(n,states[k][1],states[k+1][1],True)):
            for t,l,r in zip(values,a,b):
                mid=tuple(.5*(x+y) for x,y in zip(l,r))
                if tip:normal=max(normal,dist(t,unit(mid)))
                else:worst=max(worst,dist(t,mid))
    c.setAttr(node+'.waterLoad',0.)
    print('Maya reload',label,'verts',len(keys),'tri',len(faces),'position cm',worst,'normal chord',normal,flush=True)
    return block

def cook(scene,registry,bounds):
    c.file(str(scene),open=True,prompt=False,executeScriptNodes=False,force=True)
    require(c.currentUnit(query=True,linear=True)=='cm','Tissue axes')
    record=bytearray()
    pictures=bytearray()
    mats=0
    from survey import placements
    stocks = [asset for asset, _ in placements(registry)]
    for entry in stocks:
        section = bounds[entry['uuid']] = {}
        node=entry['id']
        # upAxis is a user preference. The saved geometry and authored
        # frame own the convention even when loaded into a Y-up session.
        require(c.getAttr(node+'.orraUpAxis')=='z' and c.getAttr(node+'.orraUpAxis',lock=True),node+' frame')
        require(entry['uuid']==c.getAttr(node+'.stockUuid'),node)
        charts=set()
        for level in rig.LEVELS:
            path=c.listRelatives(node+level,shapes=True,noIntermediate=True,fullPath=True)
            require(len(path)==1,level)
            charts.update(x[0] for x in topology(rig.mesh(path[0])))
        shaders=sorted(charts)
        mats+=len(shaders)
        record.extend(pack('<16sI',UUID(entry['uuid']).bytes,len(shaders)))
        pictures.extend(surface(node,shaders,record))
        for level in rig.LEVELS:
            record.extend(mesh(node,level,shaders,entry['values'],section))
    body=record+pictures
    return pack('<4s7I',b'ORY1',len(stocks),STEPS,TEXELS,mats,len(record),len(pictures),zlib.crc32(body))+body

def main(folder,stock):
    c.loadPlugin('ngSkinTools2',quiet=True)
    # Register XGen dependencies before Arnold enumerates its bundled procedurals.
    c.loadPlugin('xgenToolkit',quiet=True)
    c.loadPlugin('mtoa',quiet=True)
    bounds = {}
    block=cook(folder/'Tissue.mb',stock,bounds)
    (folder/'Closed.json').write_text(json.dumps(bounds,indent=2)+'\n')
    (folder/'Lamina.orra').write_bytes(block)
    print('Cooked linked tissue bytes',len(block),flush=True)

if __name__=='__main__':
    try:main(Path(sys.argv[1]),Path(sys.argv[2]))
    finally:maya.standalone.uninitialize()
