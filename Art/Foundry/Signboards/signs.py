"""Author, save and cold-read a physical sign assembly with editable lettering."""
import json,sys,math,os
from pathlib import Path
from hashlib import sha256
folder=Path(__file__).resolve().parent
sys.path[:0]=[str(folder/'Writing'),str(folder/'Boards'),str(folder/'Seating'),str(folder)]
from maya import standalone
standalone.initialize(name='python')
import maya.cmds as c
import maya.api.OpenMaya as om
from portable import portable
import fitting, placard, model, layout, maya_signs, frontage, mount, mount_maya
from signwork import Face
model.c=c
model.om=om

def stamp(data):
    return sha256(data.read_bytes()).hexdigest()
def link(a,b):c.connectAttr(a,b,force=True)
def required(v,why):
    if not v:raise ValueError(why)
def reopen(file):
    c.file(new=True,force=True)
    c.file(str(file),open=True,prompt=False,force=True)
def workshop(dst,create):
    os.chdir(dst)
    if create:
        c.workspace(str(dst),newWorkspace=True)
    c.workspace(str(dst),openWorkspace=True)
    if create:
        c.workspace(fileRule=['sourceImages','.'])
        c.workspace(saveWorkspace=True)
    required(Path(c.workspace(q=True,rootDirectory=True)).resolve()==dst,'Wrong project')

def save(file):
    if file.exists():raise FileExistsError(file)
    c.file(rename=str(file))
    c.file(type='mayaAscii',save=True,force=True)
    if file.name=='Lettering.ma':
        portable(file, bool(c.objExists('ChasingOil')), True)
def bench(entry):
    return dict(placard.make(**entry),id=entry['key'])
def build(spec,dst,state,ink):
    c.file(new=True,force=True)
    c.currentUnit(linear='cm')
    c.upAxis(axis='y',rotateView=True)
    model.author(bench(spec),0)
    root=c.group(name='SignWriting',empty=True)
    model.annotate(root,'orraStory',state)
    for k in ['weather','handling','smoke','tool','maintenance','wetting','faceUp']:
        c.addAttr(root,longName='orra'+k,attributeType='double',minValue=0.,maxValue=1.,defaultValue=state[k],keyable=True)
    passes={}
    for k,marks in ink.items():
        passes[k]=maya_signs.trace(root,marks,k)
    c.setAttr(root+'.visibility',0)
    model.annotate(root,'orraLayers',passes)
    model.annotate(root,'orraFrame',spec)
    save(dst/'Outlines.ma')

def recover(dst):
    reopen(dst/'Outlines.ma')
    root='SignWriting'
    state=model.note(root,'orraStory')
    spec=model.note(root,'orraFrame')
    passes=model.note(root,'orraLayers')
    for k in ['weather','handling','smoke','tool','maintenance','wetting','faceUp']:
        state[k]=c.getAttr(root+'.orra'+k)
    plate=model.recover(bench(spec))
    marks={k:(maya_signs.read(root,p) if p else Face())for k,p in passes.items()}
    q=passes['Paint']
    try:maya_signs.read(root,q[1:])
    except ValueError:pass
    else:raise ValueError('Detached letter accepted')
    print('Visible source',spec,len(plate['parts']),'solids',sum(len(v.paths)for v in marks.values()),'curves',flush=True)
    return plate,state,marks

def file_node(name,path,raw):
    tex=c.shadingNode('file',name=name,asTexture=True,isColorManaged=True)
    c.setAttr(tex+'.fileTextureName',path.name,type='string')
    c.setAttr(tex+'.ignoreColorSpaceFileRules',True)
    available=c.colorManagementPrefs(query=True,inputSpaceNames=True)
    mode='Raw' if raw else ('sRGB' if 'sRGB' in available else 'Utility - sRGB - Texture')
    c.setAttr(tex+'.colorSpace',mode,type='string')
    place=c.shadingNode('place2dTexture',name=name+'Layout',asUtility=True)
    c.setAttr(place+'.wrapU',False)
    c.setAttr(place+'.wrapV',False)
    link(place+'.outUV',tex+'.uvCoord')
    link(place+'.outUvFilterSize',tex+'.uvFilterSize')
    c.setAttr(tex+'.filterType',2)
    c.setAttr(tex+'.filter',.73)
    return tex
def material(dst,prefix,depth):
    mat=c.shadingNode('aiStandardSurface',name=prefix+'Oil',asShader=True)
    picture,form,leaf=('colour.png','finish.png','leaf.png') if prefix=='Lettering' else ('return.png','engraving.png','patina.png')
    colour=file_node(prefix+'Paint',dst/picture,False)
    detail=file_node(prefix+'Folds',dst/form,True)
    layer=file_node(prefix+'Leaf',dst/leaf,True)
    link(colour+'.outColor',mat+'.baseColor')
    c.setAttr(mat+'.base',1.)
    link(layer+'.outColorR',mat+'.metalness')
    link(detail+'.outColorG',mat+'.specularRoughness')
    h=c.shadingNode('plusMinusAverage',name=prefix+'Section',asUtility=True)
    for i,(ch,maximum)in enumerate([('R',256*255.),('B',255.)]):
        factor=c.shadingNode('multDL',name=prefix+'Lift'+ch,asUtility=True)
        c.setAttr(factor+'.input2',maximum/65535.)
        link(detail+'.outColor'+ch,factor+'.input1')
        link(factor+'.output',h+'.input1D[%d]'%i)
    strike=c.shadingNode('bump2d',name=prefix+'Strike',asUtility=True)
    c.setAttr(strike+'.bumpDepth',depth)
    link(h+'.output1D',strike+'.bumpValue')
    link(strike+'.outNormal',mat+'.normalCamera')
    sg=c.sets(renderable=True,noSurfaceShader=True,empty=True,name=prefix+'Coats')
    link(mat+'.outColor',sg+'.surfaceShader')
    return mat,sg
def links():
    return [('Paint.outColor','Oil.baseColor'),('Leaf.outColorR','Oil.metalness'),('Folds.outColorG','Oil.specularRoughness'),
            ('Folds.outColorR','LiftR.input1'),('Folds.outColorB','LiftB.input1'),
            ('LiftR.output','Section.input1D[0]'),('LiftB.output','Section.input1D[1]'),('Section.output1D','Strike.bumpValue'),
            ('Strike.outNormal','Oil.normalCamera'),('Oil.outColor','Coats.surfaceShader')]

def project(obj,w,h,faces,reverse=False):
    # Leave the original stock's complete UVs on the end grain, the bevel
    # and the rear face. Project only the new paint plane on the broad face.
    f=om.MFnMesh(model.dag(c.listRelatives(obj,shapes=True,fullPath=True)[0]))
    points=f.getPoints(om.MSpace.kObject)
    oldCounts,oldCorners=f.getAssignedUVs()
    oldu,oldv=f.getUVs()
    us=[];vs=[]
    for index in range(f.numPolygons):
        n=f.getPolygonNormal(index,om.MSpace.kObject)
        ids=f.getPolygonVertices(index)
        required(len(ids)==oldCounts[index],'Mapping length')
        paint=faces(index,n,[points[k] for k in ids])
        for k in ids:
            if paint:
                p=points[k]
                u=.5+(-p.x if reverse and n.z<0 else p.x)/w
                v=.5+p.y/h
            else:
                old=oldCorners[len(us)]
                u,v=oldu[old],oldv[old]
            us.append(u);vs.append(v)
    f.clearUVs()
    f.setUVs(us,vs)
    f.assignUVs(oldCounts,list(range(len(us))))
    f.updateSurface()
def object_mesh(obj):
    return om.MFnMesh(model.dag(c.listRelatives(obj,shapes=True,fullPath=True)[0]))

def saddle(plate,state,marks,dst):
    if state.get('medium') not in ('cast','cut'):return None
    area=marks['Paint']
    tray=plate['key']
    board='Board_'+tray
    depth=state['reliefCm']
    cut=mount.make(plate,area,medium=state['medium'],depth=depth,bevel=state['bevelCm'])
    # The board supplier's stock is the main body. An integral casting
    # receives the metal of its base. Pin alloy stays independent.
    stock={'sheet brass':'Brass','rolled copper':'Copper','zinc':'Zinc','cast iron':'BlackCasting'}
    placard.STOCK.update({'Copper':('Rolled copper','Planished',(.72,.342,.178),.32,.91,0.),
                         'Zinc':('Rolled zinc','Filed',(.49,.52,.57),.374,.875,0.)})
    for row in cut['parts']:
        if row['role']=='metalLetter':row['finish']=stock[state['letterMetal']]
    group=mount_maya.author(board,plate,cut,model)
    save(dst/'Casting.ma')
    reopen(dst/'Casting.ma')
    actual=mount_maya.recover(board,group,cut)
    mount.verify(plate,area,actual)
    bodies=len(actual['seats']);holes=sum(o['holes'] for o in actual['seats'])
    print('Physical lettering',state['text'],bodies,'bodies',holes,'counters',len(actual['parts'])-bodies,'pins',flush=True)
    return group,actual

def assign(plate,dst,state,mounting):
    mat,sg=material(dst,'Lettering',state['rangeCm'])
    w,h=plate['size']
    mask={}
    reverse=bool(plate.get('reverse'))
    glass=plate.get('transparent',False)
    if glass:
        # Applied on the interior face and read through the existing front glass.
        # The empty areas keep their transmitted light and the front reflection.
        tr=c.shadingNode('reverse',name='ReverseGlass',asUtility=True)
        link('LetteringFolds.outAlpha',tr+'.inputX')
        link(tr+'.outputX',mat+'.transmission')
        c.setAttr(mat+'.specularIOR',1.515)
    for part in plate['parts']:
        if part['role']!='blank':continue
        obj='Board_'+plate['id']+'_'+part['name']
        painted=[]
        def written(i,n,corner):
            front=n.z>.9998 and all(abs(p.z)<.0002 for p in corner)
            back=n.z<-.9998 and all(abs(p.z+plate['depth'])<.0002 for p in corner)
            if (front and not glass) or (back and (glass or reverse)):
                painted.append(i)
                return True
            return False
        project(obj,w,h,written,reverse)
        required(painted,'No facing planes '+obj)
        c.sets([obj+'.f[%d]'%i for i in painted],edit=True,forceElement=sg)
        mask[obj]=painted
    model.annotate(mat,'orraAddresses',mask)
    model.annotate(mat,'orraMaterial',state)
    if mounting:
        root,geometry=mounting
        metal,chased=material(dst,'Chasing',.064)
        metalMask={}
        for part in geometry['parts']:
            if part['role']!='metalLetter':continue
            name=root+'_'+part['name']
            f=object_mesh(name)
            indices=list(range(f.numPolygons))
            project(name,w,h,lambda i,n,xyz:True)
            c.sets(name,edit=True,forceElement=chased)
            metalMask[name]=indices
        model.annotate(metal,'orraAddresses',metalMask)
        model.annotate(metal,'orraMaterial',state)
        model.annotate(metal,'orraMount',geometry['seats'])
    fitting.validate_normals(c,om,True)
    save(dst/'Lettering.ma')
def verify(dst,state,negative):
    portable(dst/'Lettering.ma','letterMetal' in state)
    reopen(dst/'Lettering.ma')
    fitting.validate_normals(c,om)
    def inspect(prefix):
        for a,b in links():
            required(c.isConnected(prefix+a,prefix+b),'Disconnected '+b)
        mat=prefix+'Oil'
        mask=model.note(mat,'orraAddresses')
        required(model.note(mat,'orraMaterial')==state and bool(mask),'Lost layer stack')
        files=('colour.png','finish.png','leaf.png') if prefix=='Lettering' else ('return.png','engraving.png','patina.png')
        for key,label in zip(('Paint','Folds','Leaf'),files):
            required(c.isConnected(prefix+key+'Layout.outUV',prefix+key+'.uvCoord'),'Lost material UV')
            required(c.isConnected(prefix+key+'Layout.outUvFilterSize',prefix+key+'.uvFilterSize'),'Lost material filter')
            space=c.getAttr(prefix+key+'.colorSpace')
            required(space in (('sRGB','Utility - sRGB - Texture') if key=='Paint' else ('Raw',)),'Lost colour management')
            source=Path(c.getAttr(prefix+key+'.fileTextureName'))
            required(source.name==label and (dst/source).resolve()==(dst/label).resolve() and (dst/label).is_file(),'Invalid sign source '+label)
        for obj,faces in mask.items():
            mesh=object_mesh(obj)
            shaders,assignments=mesh.getConnectedShaders(0)
            active=[i for i,k in enumerate(assignments)if k!=-1 and om.MFnDependencyNode(shaders[k]).name()==prefix+'Coats']
            required(faces==active,'Lost facing assignment '+obj)
            u,v=mesh.getAssignedUVs()
            required(len(v)==mesh.numFaceVertices,'Missing UV coordinates '+obj)
        return sum(map(len,mask.values()))
    counts={}
    for pfx in (('Lettering','Chasing') if 'letterMetal' in state else ('Lettering',)):
        counts[pfx]=inspect(pfx)
        if negative:
            for p,q in [links()[i]for i in [0,1,2,7]]:
                src=pfx+p;target=pfx+q
                c.disconnectAttr(src,target)
                try:inspect(pfx)
                except ValueError:pass
                else:raise ValueError('Admitted broken link '+q)
                link(src,target)
            inspect(pfx)
    print('Verified physical face assignments',counts,flush=True)
    return counts
def make(dst,plugin,dim,request):
    dst.mkdir(exist_ok=False,parents=True)
    workshop(dst,True)
    if not request:
        spec=dict(key='TeaBoard',seed=0)
        build(spec,dst,layout.label(),layout.lettering())
    else:
        entry=json.loads(request.read_text())
        address=frontage.Address(**entry['address'])
        condition=frontage.Condition(**entry['condition'])
        spec,stock,story=frontage.design(address,condition)
        build(spec,dst,story,frontage.paint(stock,story))
    plate,state,marks=recover(dst)
    chart=dst/'coat.sign'
    with chart.open('x') as output:layout.encode(plate,state,marks,dim,output)
    command=c.loadPlugin(str(plugin.resolve()),quiet=True)
    print('Letterpress loaded',command,flush=True)
    stats=json.loads(c.orraSign(str(chart),str(dst)))
    print('Plate',stats,flush=True)
    mount=saddle(plate,state,marks,dst)
    assign(plate,dst,state,mount)
    stats['faces']=verify(dst,state,True)
    fitting.check(dst,c,om,model,state,True)
    stats['inputs']={f:stamp(dst/f)for f in ('coat.sign','Outlines.ma','Lettering.ma','colour.png','leaf.png','finish.png','sheet.pnt','sheet.foil','fitting.sgn','fitting.json')}
    if mount:stats['inputs'].update({f:stamp(dst/f)for f in ('Casting.ma','engraving.png','patina.png','return.png','raised.pnt','raised.foil')})
    stats['version']=str(c.about(version=True))
    stats['mtoa']=str(c.pluginInfo('mtoa',q=True,version=True))
    stats['uuid']=state['uuid']
    stats['resolution']=list(dim)
    stats['cm']=[*plate['size'],state['rangeCm']]
    (dst/'reading.json').write_text(json.dumps(stats,indent=1,sort_keys=True)+'\n')
if __name__=='__main__':
    try:
        c.loadPlugin('xgenToolkit',quiet=True)
        c.loadPlugin('mtoa',quiet=True)
        required(str(c.about(version=True))=='2027','Maya 2027')
        required('ORRA_JOB_FD' in os.environ,'No job lock')
        dst=Path(sys.argv[1]).resolve()
        if sys.argv[2]=='open':
            workshop(dst,False)
            plate,state,marks=recover(dst)
            original=json.loads((dst/'reading.json').read_text())
            import io
            check=io.StringIO()
            layout.encode(plate,state,marks,original['resolution'],check)
            required(check.getvalue()==(dst/'coat.sign').read_text(),'Inconsistent chart')
            required(all(stamp(dst/file)==checksum for file,checksum in original['inputs'].items()),'Input changed')
            verify(dst,state,True)
            fitting.check(dst,c,om,model,state,False)
        else:
            make(dst,Path(sys.argv[2]),tuple(map(int,sys.argv[3:5])),Path(sys.argv[5]).resolve() if len(sys.argv)>5 else None)
    finally:
        standalone.uninitialize()
    print('SIGN_CHECKED '+('opened' if sys.argv[2]=='open' else 'created'),flush=True)
