"""Maya controls for the original Nell hand and glove shells.

Bind the evaluated result of the fitted scene with a real dual-quaternion
skinCluster. There is one joint at each measured pivot, including the
unweighted palm rays. Stable Orra slots survive Maya's influence reordering.
"""
import argparse
from pathlib import Path
import sys
import re

import maya.standalone
import numpy as np
sys.path.insert(0, str(Path(__file__).resolve().parent))
from hand_source import DIGITS, SKIN, axes, load, require
from nail_fit import PLATES


def dag(name):
    sel = om.MSelectionList()
    sel.add(name)
    return sel.getDagPath(0)


def mesh(name):
    p = dag(name)
    p.extendToShape()
    return om.MFnMesh(p)


def fn_skin(node):
    return oma.MFnSkinCluster(om.MSelectionList().add(node).getDependNode(0))


def sites(size):
    which = om.MFnSingleIndexedComponent()
    item = which.create(om.MFn.kMeshVertComponent)
    which.setCompleteData(size)
    return item


def layout(root):
    text = (root/'AliceSlop/Source/AliceSlop/OrraGloveData.h').read_text()
    data = np.array([[float(f) for f in s.split(',')]
                     for s in re.findall(r'FVector\(([-.,0-9]+)\)', text)])
    require(data.shape == (200, 3), 'Incomplete joint basis')
    basis = axes(data.reshape(2, 5, 4, 5, 3))
    # A reflection negates axial vectors. Position and direction have
    # different parity. Maya joint orientation uses axes as matrix rows.
    basis[:, :, :, 2:] *= -1
    require(np.max(np.abs(np.linalg.det(basis[..., 2:, :]) - 1.)) < 1.e-5,
            'Left-handed or singular pivot')
    return basis


def orthogonal(axes3):
    u, _, vt = np.linalg.svd(axes3)
    return u @ vt


def skeleton(side, basis):
    parent = 'Hand_' + side
    joints = {}

    def joint(label, slot, mom, p, rotation):
        node = cmds.createNode('joint', name=label+'_'+side, parent=mom)
        world = np.eye(4)
        world[3, :3] = p
        world[:3, :3] = orthogonal(rotation)
        local = world @ np.linalg.inv(np.array(cmds.xform(mom, q=True, ws=True, matrix=True)).reshape(4,4))
        cmds.setAttr(node+'.translate', *local[3,:3], type='double3')
        euler = om.MTransformationMatrix(om.MMatrix(local.ravel().tolist())).rotation()
        cmds.setAttr(node+'.jointOrient', *np.degrees(list(euler)), type='double3')
        cmds.setAttr(node+'.radius', .18)
        cmds.setAttr(node+'.segmentScaleCompensate', 0)
        cmds.addAttr(node, longName='orraSlot', attributeType='long', defaultValue=slot)
        cmds.setAttr(node+'.orraSlot', lock=True)
        actual = np.array(cmds.xform(node, q=True, ws=True, matrix=True)).reshape(4,4)
        require(np.abs(actual-world).max() < 2.e-6, 'Oriented pivot drift '+node)
        if slot >= 0:
            require(slot not in joints, 'Duplicate joint binding')
            joints[slot] = node
        return node

    sign = -1. if side=='L' else 1.
    arm = joint('Forearm',20,parent,[-3.88,107.7,sign*21.915],np.eye(3))
    wrist = joint('Wrist',0,arm,[8.015,88.668,sign*26.673],np.eye(3))
    for d, digit in enumerate(DIGITS):
        prev = wrist
        for n in range(4 if d else 3):
            slot = n+4*d if n else -1
            label = ('Palm','Base','Middle','Tip')[n]
            if not d and n == 2:
                slot, label = 3, 'Tip'
            b = basis[d,n]
            prev = joint(digit+label,slot,prev,b[0],b[2:])
        joint(digit+'End',-1,prev,b[1],b[2:])
    return joints


def order(skin, wanted):
    influences = skin.influenceObjects()
    slots = [cmds.getAttr(p.fullPathName()+'.orraSlot') for p in influences]
    require(sorted(slots)==sorted(wanted), 'Missing or duplicate slot')
    return slots


def bind(name, weights, joints, protect):
    active = list(np.flatnonzero(np.any(weights>0, axis=0)))
    cluster, = cmds.skinCluster([joints[k] for k in active], name,
                                 name='Bind_'+name, toSelectedBones=True,
                                 maximumInfluences=2, obeyMaxInfluences=False,
                                 normalizeWeights=1, skinMethod=1)
    fn = fn_skin(cluster)
    slots = order(fn,active)
    fn.setWeights(mesh(name).dagPath(), sites(len(weights)),
                  om.MIntArray(list(range(len(slots)))),
                  om.MDoubleArray(weights[:,slots].ravel().tolist()), False)
    verify_weights(name,weights)
    layers = api.init_layers(cluster)
    layers.add('Authored')
    if protect:
        # An independent top layer keeps the five hard keratin plates
        # rigid through later paint passes on adjacent mobile skin.
        mask = np.zeros(len(weights))
        mask[PLATES.ravel()] = 1.
        layer = layers.add('Nail plates',force_empty=True)
        logical = {cmds.getAttr(i.path+'.orraSlot'):i.logicalIndex for i in layers.list_influences()}
        for d,row in enumerate(PLATES):
            slot = 4*d+3
            require(np.all(weights[row,slot] == 1.), 'Flexible plate source')
            partition = np.zeros_like(mask)
            partition[row] = 1.
            layer.set_weights(logical[slot],partition.tolist(),undo_enabled=False)
        layer.set_weights(api.NamedPaintTarget.MASK,mask.tolist(),undo_enabled=False)
    verify_weights(name,weights)
    print('Bound',name,len(weights),len(slots),[t.name for t in layers.list()],flush=True)


def verify_weights(name,weights):
    node = 'Bind_'+name
    require(cmds.getAttr(node+'.skinningMethod')==1, 'Unexpected linear skin')
    fn = fn_skin(node)
    slots = order(fn,np.flatnonzero(np.any(weights>0,axis=0)))
    received, n = fn.getWeights(mesh(name).dagPath(),sites(len(weights)))
    diff = np.abs(np.asarray(received).reshape(-1,n)-weights[:,slots])
    require(diff.max()<1.1e-6, f'Weight drift {name} {diff.max()} at {np.unravel_index(diff.argmax(),diff.shape)}')
    return diff.max()


def points(name):
    return np.array([tuple(p)[:3] for p in mesh(name).getPoints(om.MSpace.kObject)])


def surfaces(hands):
    for h in hands:
        yield 'Skin_'+h.side, h.weights[:SKIN]
        yield 'Cloth_'+h.side, h.weights[SKIN:]


def validate_pose(hands,rest):
    for name,w in surfaces(hands):
        err = verify_weights(name,w)
        drift = np.abs(points(name)-rest[name]).max()
        require(drift < 3.e-5, f'Bind shifted {name} {drift}')
        print('Reloaded',name,'weights',err,'rest cm',drift,flush=True)
    # Both distal chains bend. Compare the complete rigid plate against
    # its bone matrix and make sure muting the joint releases the motion.
    for side in 'LR':
        for i,digit in enumerate(DIGITS):
            name = 'Skin_'+side
            bone = digit+'Tip_'+side
            tip = PLATES[i]
            bind = np.array(cmds.xform(bone,q=True,ws=True,matrix=True)).reshape(4,4)
            cmds.setAttr(bone+'.rotateX',-32.)
            try:
                after = np.array(cmds.xform(bone,q=True,ws=True,matrix=True)).reshape(4,4)
                p = points(name)
                expected = np.c_[rest[name][tip],np.ones(len(tip))] @ np.linalg.inv(bind) @ after
                e = np.linalg.norm(expected[:,:3]-p[tip],axis=1).max()
                travel = np.max(np.linalg.norm(p[tip]-rest[name][tip],axis=1))
                require(e < 4.e-5 and travel>.3, f'Failed {bone}: {e} cm, {travel} travel')
                untouched = np.delete(PLATES,i,0).ravel()
                require(np.max(np.abs(p[untouched]-rest[name][untouched]))<3.e-5, 'Crossed digit influences')
                print('Active',bone,travel,e,flush=True)
            finally:
                cmds.setAttr(bone+'.rotateX',0.)


def build(root, scene, out):
    cmds.file(str(scene.resolve()), open=True, force=True, executeScriptNodes=False)
    hands, streams = load(root/'AliceSlop/Content/Orra')
    basis = layout(root)
    rest = {name:points(name) for name,_ in surfaces(hands)}
    for i,h in enumerate(hands):
        joints = skeleton(h.side,basis[i])
        bind('Skin_'+h.side,h.weights[:SKIN],joints,True)
        bind('Cloth_'+h.side,h.weights[SKIN:],joints,False)
    validate_pose(hands,rest)
    cmds.select(clear=True)
    cmds.file(rename=str(out.resolve()))
    cmds.file(save=True,type='mayaBinary')
    cmds.file(new=True,force=True)
    cmds.file(str(out.resolve()),open=True,force=True,executeScriptNodes=False)
    validate_pose(hands,rest)
    print('Verified',out,flush=True)


def main():
    p=argparse.ArgumentParser()
    p.add_argument('--root',required=True,type=Path)
    p.add_argument('--scene',required=True,type=Path)
    p.add_argument('--out',required=True,type=Path)
    args=p.parse_args()
    require(not args.out.exists(), 'Use a fresh scene path')
    maya.standalone.initialize(name='python')
    try:
        global cmds,om,oma,api
        from maya import cmds
        from maya.api import OpenMaya as om, OpenMayaAnim as oma
        cmds.threadCount(n=1)
        cmds.undoInfo(state=False)
        cmds.loadPlugin('ngSkinTools2',quiet=True)
        from ngSkinTools2 import api
        build(args.root,args.scene,args.out)
    finally:
        maya.standalone.uninitialize()


if __name__=='__main__':
    main()

