"""Maya 2027 batch entry point. Run with mayapy -B and a private workspace."""
from pathlib import Path
import importlib, json, os, sys
from catalogue import read_book, here, books
foundry=Path(os.environ.get('ORRA_FOUNDRY',str(here.parent))).resolve()
sys.path[:0]=[str(foundry/'Courses'),str(foundry/'Weaving')]
import courses
from maya import standalone
from courses import c, api, utility, connect, sampling, read, np
from design import Work, furnishing

# Coarse bench profile along the material. All operations remain in the mesh
# history. The unwrapped width and height, not the bench bend, register a tile.
forms={
    'panel':[(0,-.022),(1,-.009),(11,.002),(12,.005)],
    'floor':[(0,-.002),(12,-.002)],
    'wrap':[(0,-.08),(1,-.036),(2,-.012),(10,.006),(11,.018),(12,.035)],
    'skin':[(0,-.042),(1,-.015),(2,-.006),(10,-.003),(11,-.012),(12,-.027)],
    'leaf':[(0,.061),(1,.028),(2,.009),(9,.007),(10,.021),(11,.048),(12,.089)],
    'sheet':[(0,.012),(1,.005),(2,.002),(10,-.004),(11,-.014),(12,-.035)],
    'board':[(0,-.009),(1,-.003),(12,-.003)],
    'pelage':[(0,-.091),(1,-.054),(2,-.027),(3,-.01),(9,-.007),(10,-.023),(11,-.049),(12,-.084)],
    'rind':[(0,-.135),(1,-.084),(2,-.047),(3,-.025),(4,-.012),(5,-.003),
            (7,-.003),(8,-.012),(9,-.025),(10,-.047),(11,-.084),(12,-.135)],
    'scoop':[(0,-.033),(1,-.016),(2,-.008),(3,-.003),(6,.006),(7,.004),(10,-.006),(11,-.019),(12,-.038)],
}

def author(row,i,operation):
    n='Stock'+row['key']
    p=row['profile']
    g=Work(n,p)
    g.finish(*operation(g,p['technique']))
    bump=utility('bump2d',n+'Strike')
    connect(n+'Section.outColorR',bump+'.bumpValue')
    w,h,d=p['chartCm']
    c.setAttr(bump+'.bumpDepth',d)
    mat=c.shadingNode('aiStandardSurface',asShader=True,name=n)
    if mat!=n:
        raise ValueError('Material name collision '+mat)
    c.setAttr(mat+'.base',1.)
    c.setAttr(mat+'.sheen',p['sheen'])
    c.setAttr(mat+'.sheenRoughness',min(.97,.41+.55*p['sheen']))
    c.setAttr(mat+'.coat',p['coat'])
    c.setAttr(mat+'.coatRoughness',p['roughRange'][0])
    c.setAttr(mat+'.specularAnisotropy',.58 if g.d in ('hair','barb','nap','woven','stem') else .14)
    c.setAttr(mat+'.thinWalled',True)
    connect(n+'Pigment.outColor',mat+'.baseColor')
    connect(n+'Scatter.outColorR',mat+'.specularRoughness')
    connect(bump+'.outNormal',mat+'.normalCamera')
    if p['coverage']<1:
        connect(n+'Opacity.outColor',mat+'.opacity')
    group=c.sets(renderable=True,noSurfaceShader=True,empty=True,name=n+'SG')
    connect(mat+'.outColor',group+'.surfaceShader')
    sample,history=c.polyPlane(name=n+'Bench',w=w,h=h,sx=12,sy=12,ch=True)
    for k,delta in forms[p['section']]:
        c.polyMoveVertex(sample+'.vtx[%d:%d]'%(13*k,13*k+12),translateY=delta*h,ch=True)
    c.move(48.*(i%6),0.,48.*(i//6),sample,absolute=True)
    c.sets(sample,forceElement=group)
    for attr,value,side in [('widthCm',w,'width'),('heightCm',h,'height')]:
        c.addAttr(mat,longName=attr,attributeType='double',defaultValue=value,min=.00001,keyable=True)
        connect(n+'.'+attr,history+'.'+side)
    c.addAttr(mat,longName='maker',dataType='string')
    c.setAttr(mat+'.maker',json.dumps(row,sort_keys=True),type='string')
    out=utility('multiplyDivide',n+'Reading')
    connect(n+'Section.outColorR',out+'.input1X')
    connect(n+'Scatter.outColorR',out+'.input1Y')
    if p['coverage']<1:
        connect(n+'Opacity.outColorR',out+'.input1Z')
    else:
        c.setAttr(out+'.input1Z',1.)
    c.setAttr(out+'.input2',1.,1.,1.,type='double3')

def verify(row):
    n='Stock'+row['key']
    links=[('Pigment.outColor','.baseColor'),('Section.outColorR','Strike.bumpValue'),
           ('Strike.outNormal','.normalCamera'),('Scatter.outColorR','.specularRoughness'),
           ('.outColor','SG.surfaceShader'),('Section.outColorR','Reading.input1X'),
           ('Scatter.outColorR','Reading.input1Y')]
    if row['profile']['coverage']<1:
        links.extend([('Opacity.outColor','.opacity'),('Opacity.outColorR','Reading.input1Z')])
    elif c.getAttr(n+'Reading.input1Z')!=1.:
        raise ValueError('Wrong solid coverage '+n)
    for a,b in links:
        if not c.isConnected(n+a,n+b):
            raise ValueError('Disconnected '+n+a+' to '+n+b)
    if json.loads(c.getAttr(n+'.maker'))!=row or c.nodeType(n)!='aiStandardSurface':
        raise ValueError('Changed stock '+n)
    sel=api.MSelectionList()
    sel.add(n+'BenchShape')
    mesh=api.MFnMesh(sel.getDagPath(0))
    groups,faces=mesh.getConnectedShaders(0)
    if len(groups)!=1 or api.MFnDependencyNode(groups[0]).name()!=n+'SG' or any(t!=0 for t in faces):
        raise ValueError('Wrong assignment '+n)
    if mesh.numVertices!=169 or not mesh.numUVs():
        raise ValueError('Unregistered chart '+n)
    return n

def bench(work,book,mode):
    rows=read_book(book)
    path=work/(book+'.ma')
    c.file(new=True,force=True)
    c.currentUnit(linear='cm')
    if mode=='model':
        operation=furnishing if book=='Haberdashery' else importlib.import_module(book.lower()).build
        for i,row in enumerate(rows):
            author(row,i,operation)
        c.file(rename=str(path))
        c.file(save=True,type='mayaAscii',force=True)
        c.file(new=True,force=True)
    c.file(str(path),open=True,force=True,prompt=False)
    if c.currentUnit(q=True,linear=True)!='cm':
        raise ValueError('Expected cm')
    records=[]
    grid=sampling(128)
    for row in rows:
        n=verify(row)
        rgb=read(n+'Pigment.outColor',grid,128)
        signals=read(n+'Reading.output',grid,128)
        attrs={k:float(c.getAttr(n+'.'+k)) for k in ('widthCm','heightCm','coat','sheen','specularAnisotropy')}
        depth=float(c.getAttr(n+'Strike.bumpDepth'))
        attrs.update(depthCm=depth,surface=n,pigment=n+'Pigment.outColor',
                     parameters=n+'Reading.output',shape=n+'BenchShape',version=c.about(version=True),
                     mtoa=c.pluginInfo('mtoa',q=True,version=True))
        if np.ptp(signals[:,:,1])<.001 or np.min(signals)<-.0001 or np.max(signals)>1.0001:
            raise ValueError('Unreadable response '+n)
        np.savez(work/(row['key']+'.npz'),colour=rgb,parameters=signals,
                 size=[attrs['widthCm'],attrs['heightCm']],depth=depth)
        records.append(dict(row,maya=attrs))
        print(book,row['key'],'std',*[round(float(np.std(a)),6) for a in
              (rgb,signals[:,:,0],signals[:,:,1],signals[:,:,2])],flush=True)
    (work/(book+'.json')).write_text(json.dumps(records,indent=1,ensure_ascii=False)+'\n')
    # Remove a real supplying plug in the unsaved scene. No changed graph
    # is allowed to reach the next bench or the artist's .ma.
    n='Stock'+rows[0]['key']
    c.disconnectAttr(n+'Section.outColorR',n+'Reading.input1X')
    try:
        verify(rows[0])
    except ValueError as e:
        if not str(e).startswith('Disconnected '):
            raise
    else:
        raise AssertionError('Removed height escaped verification')
    c.file(new=True,force=True)
    print(book,len(records),'reopened. Detached height rejected.',flush=True)

if __name__=='__main__':
    try:
        work,mode,size,*labels=sys.argv[1:]
        if mode not in ('model','open') or size!='128':
            raise ValueError('Use WORK model|open 128 [BOOK ...] for BLT1')
        c.loadPlugin('xgenToolkit',quiet=True)
        c.loadPlugin('mtoa',quiet=True)
        root=Path(work).resolve()
        root.mkdir(parents=True,exist_ok=True)
        print('Maya',c.about(version=True),'MtoA',c.pluginInfo('mtoa',q=True,version=True),flush=True)
        for label in labels or books:
            bench(root,label,mode)
    finally:
        standalone.uninitialize()
