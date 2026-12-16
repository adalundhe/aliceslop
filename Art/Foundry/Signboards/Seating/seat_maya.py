"""Coordinator's closed Maya 2027 exercise, invoked under the shared lock.
mayapy -B seat_maya.py path/to/Signwriter path/to/Boards new/Seat.ma
"""
from pathlib import Path
import sys

def exercise(path):
    from maya import cmds as c
    from maya.api import OpenMaya as om
    import signwriter as sw
    import maya_signs,placard,model,mount,mount_maya
    from check import solid
    if not str(c.about(version=True)).startswith('2027'):raise ValueError('Use Maya 2027')
    model.c=c
    model.om=om
    c.loadPlugin('xgenToolkit',quiet=True)
    c.loadPlugin('mtoa',quiet=True)
    c.file(new=True,force=True)
    c.currentUnit(linear='cm')
    c.upAxis(axis='y',rotateView=True)
    sample=dict(placard.make('Arcade',-918),id='Arcade')
    model.author(sample,0)
    plate=model.recover(sample)
    board='Board_Arcade'
    plan=c.group(empty=True,name='CutDrawing')
    f=sw.write('R8',family='egyptian',x=-14.,y=-10.,width=29.,height=20.,cut=True)[0]
    curves=maya_signs.trace(plan,sw.contours(f),'Fret')
    c.setAttr(plan+'.visibility',False)
    face=maya_signs.read(plan,curves)
    assembly=mount.make(plate,face,gap=.32)
    mount.verify(plate,face,assembly)
    root=mount_maya.author(board,plate,assembly,model)
    c.setAttr(board+'.translate',91.,18.,-24.,type='double3')
    c.setAttr(board+'.rotateY',23.)
    c.select(clear=True)
    c.file(rename=str(path))
    c.file(save=True,type='mayaAscii')
    c.file(new=True,force=True)
    c.file(str(path),open=True,force=True,prompt=False)
    plate=model.recover(sample)
    real=maya_signs.read(plan,curves)
    actual=mount_maya.recover(board,root,assembly)
    count=mount.verify(plate,real,actual)
    anchors=[a for r in actual['seats'] for a in r['anchors']]
    if count!=2 or sum(s['holes']for s in actual['seats'])!=3 or len(anchors)!=4:
        raise ValueError('Letter or fixing count')
    triangles=sum(solid(p)for p in actual['parts'])
    def reject(expected):
        try:mount_maya.recover(board,root,assembly)
        except ValueError as e:
            if expected not in str(e):raise
        else:raise ValueError('Invalid mounting accepted')
    pin=root+'_'+anchors[0]['part']
    c.setAttr(pin+'.translateX',.1)
    reject('Moved fixing')
    c.setAttr(pin+'.translateX',0.)
    c.disconnectAttr('FoundLetterBronze.outColor','FoundLetterBronzeSG.surfaceShader')
    reject('Wrong metal stock')
    c.disconnectAttr(board+'.worldMatrix[0]',root+'.offsetParentMatrix')
    reject('Detached board')
    c.file(new=True,force=True)
    print('Raised copy reopened,',triangles,'triangles, four pins, three counters and three deliberate failures',flush=True)

if __name__=='__main__':
    writing,boards,scene=(Path(p).resolve()for p in sys.argv[1:])
    if scene.suffix!='.ma' or scene.exists():raise ValueError('Use a new private .ma path')
    sys.path[:0]=[str(writing),str(boards)]
    from maya import standalone
    standalone.initialize(name='python')
    try:exercise(scene)
    finally:standalone.uninitialize()

