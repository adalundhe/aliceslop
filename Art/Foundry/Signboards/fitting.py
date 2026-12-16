"""Read the installed Maya surface assignments in centimetres after reopening.

This file reads the actual DAG. It never rebuilds the work from an order.
Each part owns a contiguous triangle range and immutable material identity.
"""
from pathlib import Path
import json, struct, uuid, zlib, math, hashlib
from collections import Counter
def require(value,why):
    if not value: raise ValueError(why)
def export(folder,c,om,model,state):
    uid=uuid.UUID(state['uuid'])
    boards=[p for p in c.ls(type='transform',long=True) if c.attributeQuery('orraBoard',node=p,exists=True)]
    require(len(boards)==1,'Expected one registered timber or glass support')
    board=model.note(boards[0],'orraBoard')
    mount=model.note(boards[0],'orraMount')
    require(board['mount']==mount,'Changed mount')
    require(c.currentUnit(q=True,linear=True)=='cm','Uncalibrated Maya unit')
    materials={}
    def shader(node):
        if node in materials:return materials[node]
        require(c.nodeType(node)=='aiStandardSurface',node+' has no standard response')
        info=model.note(node,'orraMaterial')
        key=info['key']
        slot={'LetteringOil':1,'ChasingOil':2}.get(node,0)
        if slot:
            require(info==state,'Unexpected stock')
            name='Lettering' if slot==1 else 'Chasing'
            span=float(c.getAttr(name+'Strike.bumpDepth'))
            rgb=(1.,1.,1.)
            rough=metal=through=0.
            detail=False
        else:
            detail=bool(c.connectionInfo(node+'.baseColor',isDestination=True))
            if detail:
                # A small side area can retain a low-frequency support
                # material. Keep the connected graph name in the manifest.
                source=node+'Distemper'
                require(c.isConnected(source+'.output',node+'.baseColor'),'Unrecognised base layer')
                rgb=tuple((x/1.16+y/.77)*.5 for x,y in zip(c.getAttr(source+'.color1')[0],c.getAttr(source+'.color2')[0]))
            else:rgb=tuple(c.getAttr(node+'.baseColor')[0])
            rough,metal,through=(float(c.getAttr(node+'.'+k))for k in ('specularRoughness','metalness','transmission'))
            span=0.
        coat,coatR=(float(c.getAttr(node+'.'+k))for k in ('coat','coatRoughness'))
        materials[node]=dict(key=key,slot=slot,rgb=rgb,rough=rough,metal=metal,through=through,span=span,coat=coat,coatR=coatR,detail=detail)
        return materials[node]
    vertices=bytearray()
    indices=[]
    parts=[]
    usage=Counter()
    seen=set()
    roles=Counter()
    def code(key):
        return int.from_bytes(hashlib.sha256(uid.bytes+key.encode('utf8')).digest()[:8],'little')
    meshes=sorted(c.ls(type='mesh',long=True,noIntermediate=True))
    for shape in meshes:
        dag=om.MSelectionList()
        dag.add(shape)
        fn=om.MFnMesh(dag.getDagPath(0))
        parent=shape.rsplit('|',1)[0]
        part=model.note(parent,'orraPart')
        role=part['role']
        ident=code(parent)
        require(ident and ident not in seen,'Duplicate part identity')
        seen.add(ident)
        require(c.getAttr(parent+'.visibility') and c.getAttr(shape+'.visibility'),'Hidden physical member')
        counts,corners=fn.getVertices()
        uvc,uvr=fn.getAssignedUVs()
        u,v=fn.getUVs()
        require(list(uvc)==list(counts) and len(uvr)==len(corners),'Incomplete mapping')
        points=fn.getPoints(om.MSpace.kWorld)
        tess,tri=fn.getTriangles()
        require(all(n==q-2 for n,q in zip(tess,counts)) and len(tess)==len(counts),'Unresolved polygon')
        variants,keys=fn.getConnectedShaders(0)
        m=[]
        for group in variants:
            sg=om.MFnDependencyNode(group).name()
            links=c.listConnections(sg+'.surfaceShader',source=True,destination=False)or[]
            require(len(links)==1,'No unique Maya surface '+sg)
            m.append(links[0])
        start=len(indices)
        base=cursor=0
        unique={}
        for face,n in enumerate(counts):
            require(0<=keys[face]<len(m),'Floating face')
            name=m[keys[face]]
            mat=shader(name)
            k=mat['slot']
            require((role=='metalLetter')==(k==2),'Metal coating assignment drift')
            if not k:require(mat['key']==part['finish'],'Underlying stock changed '+name)
            refs={}
            normals=fn.getFaceVertexNormals(face,om.MSpace.kWorld)
            require(len(normals)==n, "Incomplete face normals")
            for q in range(base,base+n):
                p=points[corners[q]]
                normal=normals[q-base]
                i=uvr[q]
                rec=(p.x,p.y,p.z,float(k),normal.x,normal.y,normal.z,mat['rough'],*mat['rgb'],mat['metal'],u[i],v[i],mat['span'],mat['through'])
                require(all(map(math.isfinite,rec)) and abs(normal.length()-1.)<.0001,f'Lost oriented frame {parent} face {face} index {q}, corner {rec}, magnitude {normal.length()}')
                data=struct.pack('<16f',*rec)
                if data not in unique:
                    unique[data]=len(vertices)//64
                    vertices.extend(data)
                refs[corners[q]]=unique[data]
            amt=3*tess[face]
            indices.extend(refs[t] for t in tri[cursor:cursor+amt])
            usage[name]+=tess[face]
            cursor+=amt
            base+=n
        require(cursor==len(tri) and len(indices)>start,'Lost triangles')
        roles[role]+=1
        parts.append(dict(name=parent,role=role,finish=part["finish"],uuid=ident,first=start,count=len(indices)-start))
    require(usage['LetteringOil']>0,'No inscription')
    require((usage['ChasingOil']>0)==('letterMetal' in state),'No raised face')
    kind=dict(fascia=1,hanging=2,panel=3,window=4,door=5,yard=6,label=7).get(mount['kind'],0)
    anchors=mount['supports']
    require(len(anchors)>0 and len(vertices)>0 and len(indices)%3==0,'Invalid claim on frontage')
    data=bytearray()
    data.extend(struct.pack('<16s6I8f',uid.bytes,len(vertices)//64,len(indices),len(parts),len(anchors),kind,2 if usage['ChasingOil'] else 1,*board['size'],*mount['anchor'],*mount['normal']))
    for p in anchors:data.extend(struct.pack('<3f',*p))
    for part in parts:data.extend(struct.pack('<QII',part['uuid'],part['first'],part['count']))
    data.extend(vertices)
    data.extend(struct.pack('<%dI'%len(indices),*indices))
    binary=struct.pack('<4sIII',b'SGN2',1,len(data),zlib.crc32(data))+data
    receipt=dict(id=uid.hex,dimensions=board['size'],parts=parts,roles=roles,mount=mount,materials=materials,usage=usage,vertices=len(vertices)//64,triangles=len(indices)//3,sha256=hashlib.sha256(binary).hexdigest())
    print('Native fit',board['key'],len(parts),receipt['vertices'],receipt['triangles'],dict(roles),flush=True)
    return binary,(json.dumps(receipt,indent=1,sort_keys=True)+'\n').encode('utf8')
def check(folder,c,om,model,state,create):
    binary,manifest=export(folder,c,om,model,state)
    for path,record in [(folder/'fitting.sgn',binary),(folder/'fitting.json',manifest)]:
        if create:
            with path.open('xb') as out:out.write(record)
        else:require(path.read_bytes()==record,'Different reloaded mesh or stock '+path.name)

# On very narrow planar serifs the default float normal can collapse even
# though the saved points and the triangle area are distinct. Correct those
# corners in Maya and retain the locked vectors in the editable scene.
def validate_normals(c,om,write=False):
    corrected=0
    records=[]
    for shape in sorted(c.ls(type='mesh',long=True,noIntermediate=True)):
        dag=om.MSelectionList()
        dag.add(shape)
        fn=om.MFnMesh(dag.getDagPath(0))
        points=fn.getPoints(om.MSpace.kObject)
        counts,corners=fn.getVertices()
        face_ids=[]; vertex_ids=[]; fixed=[]
        start=0
        for face,n in enumerate(counts):
            ids=list(corners[start:start+n]);start+=n
            norms=fn.getFaceVertexNormals(face,om.MSpace.kObject)
            require(len(norms)==n,'Missing signed normals')
            a=points[ids[0]]
            cross=om.MVector()
            for j in range(1,n-1):
                cross+=(points[ids[j]]-a)^(points[ids[j+1]]-a)
            size=cross.length()
            require(math.isfinite(size) and size>1.e-11,f'Collapsed section {shape} f{face} area2 {size}')
            target=om.MVector(cross.x/size,cross.y/size,cross.z/size)
            for i,normal in enumerate(norms):
                alignment=normal.x*target.x+normal.y*target.y+normal.z*target.z
                if math.isfinite(normal.length()) and abs(normal.length()-1.)<.0001 and alignment>.999:
                    continue
                if len(records)<5:records.append((shape,face,size,normal.length(),alignment))
                fixed.append(target)
                face_ids.append(face)
                vertex_ids.append(ids[i])
        if fixed:
            if write:
                fn.lockFaceVertexNormals(face_ids,vertex_ids)
                fn.setFaceVertexNormals(fixed,face_ids,vertex_ids,om.MSpace.kObject)
                for v,fi,vi in zip(fixed,face_ids,vertex_ids):
                    n=fn.getFaceVertexNormal(fi,vi,om.MSpace.kObject)
                    if abs(n.length()-1.)>=.0001 or n*v<.999:
                        fn.setFaceVertexNormal(v,fi,vi,om.MSpace.kObject)
                fn.updateSurface()
            corrected+=len(fixed)
    if corrected:print('Maya sharp face correction',corrected,records,flush=True)
    if corrected and write:validate_normals(c,om,False)
    require(write or not corrected,'Changed or unbound face normals')
