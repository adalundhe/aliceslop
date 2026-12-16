"""Coordinator's isolated Maya exercise. mayapy -B exercise.py private_scene.ma"""
from pathlib import Path
import sys,math

def exercise(path):
    from maya import cmds as c
    from maya.api import OpenMaya as api
    from maya_signs import trace,read,extrude,_dag
    import signwriter as sw
    c.file(new=True,force=True)
    c.currentUnit(linear='cm')
    c.loadPlugin('mtoa',quiet=True)
    master=c.group(empty=True,name='GoldLetters')
    c.setAttr(master+'.translate',35.,24.,19.,type='double3')
    c.setAttr(master+'.rotateY',28.)
    writing=sw.write('B8',family='roman',height=21.,weight=1.,cut=True)[0]
    face=sw.contours(writing)
    if sum(h for h,p in face.paths)!=4:raise ValueError('Counters lost')
    names=trace(master,face,'Fret')
    c.setAttr(names[0]+'.translateX',.08)
    c.file(rename=str(path))
    c.file(save=True,type='mayaAscii',force=True)
    c.file(new=True,force=True)
    c.file(str(path),open=True,force=True,prompt=False)
    actual=read(master,names)
    for index,((hole,p),(counter,q)) in enumerate(zip(face.paths,actual.paths)):
        if hole!=counter or len(p)!=len(q):raise ValueError('Lost contour')
        for (x,y),(u,v) in zip(p,q):
            if abs(u-x-(.08 if not index else 0))+abs(y-v)>.0001:raise ValueError('Ignored CV or transform')
    solids=extrude(master,actual,'RaisedLetter',.58,.045)
    if len(solids)!=2:raise ValueError('Disjoint pieces')
    brass=c.shadingNode('aiStandardSurface',asShader=True,name='LetterMetal')
    c.setAttr(brass+'.baseColor',.68,.42,.14,type='double3')
    c.setAttr(brass+'.metalness',.96)
    c.setAttr(brass+'.specularRoughness',.27)
    sg=c.sets(renderable=True,noSurfaceShader=True,empty=True,name='LetterMetalSG')
    c.connectAttr(brass+'.outColor',sg+'.surfaceShader')
    for solid in solids:
        c.sets(solid,forceElement=sg)
        shape=c.listRelatives(solid,shapes=True,fullPath=True)[0]
        mesh=api.MFnMesh(_dag(api,shape))
        heights={round(q.z,5) for q in mesh.getPoints(api.MSpace.kObject)}
        if heights!={0.,.535,.58} or mesh.numVertices-mesh.numEdges+mesh.numPolygons!=-2:
            raise ValueError('Lost counter or bevel')
    c.file(save=True,type='mayaAscii',force=True)
    def must_fail(fn):
        try:fn()
        except ValueError:return
        raise AssertionError('Bad registration accepted')
    must_fail(lambda:read(master,names[1:]))
    must_fail(lambda:read(master,names[::-1]))
    must_fail(lambda:read(master,solids))
    alien=c.group(empty=True,name='OtherOwner')
    must_fail(lambda:read(alien,names))
    c.setAttr(names[0]+'.translateZ',1.)
    must_fail(lambda:read(master,names))
    c.setAttr(names[0]+'.translateZ',0.)
    c.move(1.,0.,0.,names[0]+'.cv[0]',relative=True,objectSpace=True)
    must_fail(lambda:read(master,names))
    print('Signwriter reopened, moved loop, four counters, two solids, six negative cases')
if __name__=='__main__':
    from maya import standalone
    standalone.initialize(name='python')
    try:exercise(Path(sys.argv[1]).resolve())
    finally:standalone.uninitialize()

