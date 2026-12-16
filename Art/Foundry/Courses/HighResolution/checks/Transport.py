"""Reopen the actual Maya scene after moving all its relative resources.

The source stock, plug-ins, identifier and native registration stay fixed.
Only the newly made private copy is moved. No image channels are repainted.
"""
import argparse, importlib, json, os, shutil, sys, uuid
from pathlib import Path

HERE=Path(__file__).resolve().parent
def need(ok,why):
    if not ok:raise ValueError(why)

def project(path):
    path.mkdir()
    with (path/'workspace.mel').open('x') as w:
        w.write('workspace -fr "scene" ".";\nworkspace -fr "sourceImages" ".";\n')

def switch(path):
    c.workspace(str(path),openWorkspace=True)
    need(Path(c.workspace(query=True,rootDirectory=True)).resolve()==path,'Wrong project')

def reader(n,folder,meta):
    for field in ('High','Low'):
        leaf=n+'Press'+field
        filename=field+'.tif'
        raw=c.getAttr(leaf+'.fileTextureName')
        need(raw==filename,'Expected a relative file name')
        resolved=Path(c.workspace(expandName=raw)).resolve()
        need(resolved==folder/filename,'Different workspace')
        need(registry.digest(resolved)==meta[field],'Changed field plane')
        uv=leaf+'UV'
        for pin,expected in [('coverageU',1.),('coverageV',1.),('wrapU',1),('wrapV',1),
             ('rotateFrame',0.),('translateFrameU',0.),('translateFrameV',0.),('stagger',0.)]:
            dest=uv+'.'+pin
            need(not c.listConnections(dest,s=True,d=False) and abs(c.getAttr(dest)-expected)<1.e-7,
                 'Altered '+dest)

def changed(graph,n,folder,meta):
    # Change one live plug. A missing or moved texture cannot be repaired
    # by a stale sheet from the preceding scene or the previous workspace.
    uv=n+'PressLowUV.coverageU'
    c.setAttr(uv,.75)
    try: reader(n,folder,meta)
    except ValueError as ex:need(str(ex)=='Altered '+uv,'Different UV failure')
    else:raise ValueError('Accepted a different crop')
    finally:c.setAttr(uv,1.)
    path=n+'PressLow.fileTextureName'
    c.setAttr(path,'High.tif',type='string')
    try: reader(n,folder,meta)
    except ValueError as ex:need(str(ex)=='Expected a relative file name','Different plane failure')
    else:raise ValueError('Accepted a switched plane')
    finally:
        c.setAttr(path,'Low.tif',type='string')
        c.setAttr(n+'PressLow.colorSpace','Raw',type='string')
    for chan,axis in zip('RGB','XYZ'):
        src=n+'Press16.output'+chan
        dest=n+'PressScale.value'+axis
        c.disconnectAttr(src,dest)
        try: graph.live(n,meta,folder)
        except ValueError as ex:need(str(ex)=='Disconnected '+dest,'Different graph failure')
        else:raise ValueError('Missing scale '+axis)
        finally:c.connectAttr(src,dest)
    graph.live(n,meta,folder)
    reader(n,folder,meta)
    return 5

def transfer(opts,n):
    folder=opts.plates/(n+'-'+str(opts.variant))
    source=folder/(n+'.receipt')
    info=json.loads(source.read_text())
    meta=info['stock']
    measure.sealed(folder,info,meta)
    get=registry.digest
    need(n==info['key'] and info['sampler']==get(opts.printPlugin) and
         meta['sampler']==get(opts.stage/'orraSection.bundle') and
         meta['source']==get(opts.stage/'Sources.json'),'Different edition')
    src=folder/(n+'.ma')
    work=opts.dest/(n+'.before')
    placed=opts.dest/folder.name
    project(work)
    c.file(new=True,force=True)
    switch(work)
    c.file(str(src),open=True,force=True,prompt=False,executeScriptNodes=False)
    expected=graph.live(n,meta,folder)
    for label in ('High','Low'):
        filename=label+'.tif'
        shutil.copyfile(folder/filename,work/filename)
        name=n+'Press'+label
        c.setAttr(name+'.fileTextureName',filename,type='string')
        c.setAttr(name+'.colorSpace','Raw',type='string')
    reader(n,work,meta)
    c.file(rename=str(work/src.name))
    c.file(save=True,type='mayaAscii',force=True)
    c.file(new=True,force=True)
    switch(opts.dest)
    need(not placed.exists(),'Refuse to replace any project')
    work.rename(placed)
    switch(placed)
    scene=placed/src.name
    c.file(str(scene),open=True,force=True,prompt=False,executeScriptNodes=False)
    reader(n,placed,meta)
    dims,col,detail=graph.live(n,meta,placed)
    need((dims,col,detail)==expected,'Changed graph terminals')
    failed=changed(graph,n,placed,meta)
    out=scene.with_suffix('.pnt')
    record=json.loads(c.orraPrint(col,detail,str(out),uuid.UUID(info['uuid']).hex,
                                 info['side'],*dims,0))
    need(record['size']==info['size'] and record['checksum']==info['checksum'] and
         get(out)==info['digest'],'Reopened graph changed the plate')
    receipt=dict(info,scene=get(scene),before=get(source),workspace=get(placed/'workspace.mel'),
                 relative=['High.tif','Low.tif'],controls=failed)
    with out.with_suffix('.receipt').open('x') as f:json.dump(receipt,f,sort_keys=True,indent=2)
    print('Relocated',n,'controls',failed,'same plate',info['digest'],flush=True)
    c.file(new=True,force=True)
    switch(opts.dest)

def run(opts):
    global registry,graph,measure
    sys.path.insert(0,str(opts.stage))
    sys.path.insert(1,str(Path.cwd()/'Art/Foundry/Press'))
    registry=importlib.import_module('Registry')
    registry.verify()
    graph=importlib.import_module('Street')
    graph.press=importlib.import_module('sheet')
    graph.c=c
    graph.api=api
    measure=importlib.import_module('Measure')
    need(c.about(version=True)=='2027','Maya 2027 required')
    need((opts.stage/'Binding').read_text().split()==[registry.digest(opts.stage/'Sources.json'),
         registry.digest(opts.stage/'orraSection.bundle')],'Other sampler')
    files=json.loads((opts.stage/'Sources.json').read_text())
    need(all(registry.digest(opts.stage/key)==v for key,v in files.items()),'Unregistered source change')
    for plugin in ['xgenToolkit','mtoa',str(opts.printPlugin)]: c.loadPlugin(plugin,quiet=True)
    project(opts.dest)
    for name in opts.keys:transfer(opts,name)

if __name__=='__main__':
    p=argparse.ArgumentParser()
    for field in ('stage','printPlugin','plates','dest'):p.add_argument(field,type=lambda v:Path(v).resolve())
    p.add_argument('keys',nargs='+')
    p.add_argument('--variant',type=int,default=1)
    opts=p.parse_args()
    need(os.environ.get('ORRA_JOB_FD'),'Acquire the common job lock')
    need(not opts.dest.exists() and opts.dest.parent.exists(),'Fresh parent child folder only')
    need(len(set(opts.keys))==len(opts.keys) and all(s.isalnum() for s in opts.keys),'Bad key')
    from maya import cmds as c,standalone
    from maya.api import OpenMaya as api
    standalone.initialize(name='python')
    try:run(opts)
    finally:standalone.uninitialize()
