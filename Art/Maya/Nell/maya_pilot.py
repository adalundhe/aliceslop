"""mayapy: build Nell's performance skeleton, deformed meshes, DQ skin weights and
corrective shapes from the Blender dump, save a new scene, reopen it and compare."""
import json, sys, re, time, os, shutil
from pathlib import Path
import numpy as np
import maya.standalone
maya.standalone.initialize(name='python')
import maya.cmds as cmds
import maya.api.OpenMaya as om
import maya.api.OpenMayaAnim as oma

DUMP = Path(sys.argv[1]); SCENE = Path(sys.argv[2]); MODE = sys.argv[3] if len(sys.argv) > 3 else 'all'
meta = json.loads((DUMP/'meta.json').read_text())
RC = np.array([[1., 0, 0], [0, 0, 1], [0, -1, 0]])  # Blender Z-up -> Maya Y-up, same as NellHands.mb
UNIT = 100.
t0 = time.time()
def log(*a): print(*a, '%.1fs' % (time.time()-t0), flush=True)
def mname(s): return re.sub(r'[^A-Za-z0-9_]', '_', s.replace(' · ', '__'))
def conv_rigid(M):
    M = np.asarray(M, float); out = np.eye(4)
    out[:3, :3] = RC @ M[:3, :3] @ RC.T; out[:3, 3] = UNIT * RC @ M[:3, 3]; return out
def joint_world(M):  # bone frame: axes mapped, not conjugated, so pose-local rotations are unchanged
    M = np.asarray(M, float); out = np.eye(4)
    out[:3, :3] = RC @ M[:3, :3]; out[:3, 3] = UNIT * RC @ M[:3, 3]; return out
def mm(colmat):  # column-vector 4x4 -> MMatrix (row-vector)
    return om.MMatrix(list(np.asarray(colmat).T.ravel()))
def npm(m):
    return np.array(list(m)).reshape(4, 4).T
def dag(n):
    return om.MSelectionList().add(n).getDagPath(0)
def node(n):
    return om.MSelectionList().add(n).getDependNode(0)

bones = meta['bones']
ARMW = np.array(meta['arm_world'])
deform = [b['name'] for b in bones if b['deform']]

def build():
    cmds.file(new=True, force=True)
    cmds.currentUnit(linear='cm', angle='deg', time='film')
    cmds.upAxis(axis='y')
    root = cmds.createNode('transform', name='Nell')
    cmds.xform(root, matrix=list(mm(conv_rigid(ARMW))))
    for k, v in (('sourceFile', meta['file']), ('basis', 'Maya Y-up cm; Blender (x,y,z) m -> (x,z,-y)*100'),
                 ('armature', meta['arm']), ('rigDrivers', json.dumps(meta['arm_drivers'])),
                 ('rigConstraints', json.dumps(meta['constraints'])), ('poseProperties', json.dumps(meta['pose_props'])),
                 ('rotationModes', json.dumps(meta['rotation_mode']))):
        cmds.addAttr(root, ln=k, dt='string'); cmds.setAttr(root+'.'+k, v, type='string')
    skel = cmds.createNode('transform', name='Skeleton', parent=root)
    J = {}
    world = {}
    fn = oma.MFnIkJoint()
    base = cmds.createNode('joint', name='Nell_root', parent=skel)  # the armature object: holds unweighted rows
    cmds.setAttr(base+'.segmentScaleCompensate', 0)
    for b in bones:  # Blender lists parents first
        W = joint_world(b['matrix_local']); world[b['name']] = W
        parent = J[b['parent']] if b['parent'] else base
        P = world[b['parent']] if b['parent'] else np.eye(4)
        L = np.linalg.inv(P) @ W
        j = cmds.createNode('joint', name=mname(b['name']), parent=parent)
        q = om.MTransformationMatrix(mm(L)).rotation(asQuaternion=True)
        jf = oma.MFnIkJoint(dag(j)); jf.setOrientation(q); jf.setTranslation(om.MVector(*L[:3, 3]), om.MSpace.kTransform)
        cmds.setAttr(j+'.segmentScaleCompensate', 0)
        cmds.addAttr(j, ln='blenderName', dt='string'); cmds.setAttr(j+'.blenderName', b['name'], type='string')
        cmds.addAttr(j, ln='blenderDeform', at='bool'); cmds.setAttr(j+'.blenderDeform', b['deform'])
        cmds.addAttr(j, ln='blenderLength', at='double'); cmds.setAttr(j+'.blenderLength', b['length']*UNIT)
        cmds.addAttr(j, ln='blenderInherit', dt='string'); cmds.setAttr(j+'.blenderInherit', json.dumps([b['inherit_scale'], b['use_inherit_rotation'], b['connect'], b['local_location']]), type='string')
        J[b['name']] = j
    log('joints', len(J))
    geo = cmds.createNode('transform', name='Geometry', parent=root)
    shaders = {}
    for m in meta['meshes']:
        d = np.load(DUMP/m['file'])
        A = np.linalg.inv(ARMW) @ d['world']  # object -> armature space, as Blender's armature modifier does
        base_co = d['key0'] if 'key0' in d else d['co']
        pts = (UNIT * (RC @ (A[:3, :3] @ base_co.T.astype(float) + A[:3, 3:4]))).T
        name = mname(m['name'])
        xf = cmds.createNode('transform', name=name, parent=geo)
        mesh = om.MFnMesh()
        counts = om.MIntArray(d['poly_n'].tolist()); conn = om.MIntArray(d['loop_v'].tolist())
        obj = mesh.create([om.MPoint(*p) for p in pts], counts, conn, parent=node(xf))
        shape = mesh.fullPathName()
        # UV sets: share a UV only where vertex and value both agree, so seams survive.
        for i, uvn in enumerate(m['uvs']):
            uv = d['uv%d' % i].astype(float)
            key = np.concatenate([d['loop_v'][:, None].astype(float), uv], 1)
            uniq, inv = np.unique(key, axis=0, return_inverse=True)
            setname = uvn if i else mesh.currentUVSetName()
            if i: mesh.createUVSet(uvn)
            mesh.setUVs(om.MFloatArray(uniq[:, 1].tolist()), om.MFloatArray(uniq[:, 2].tolist()), setname)
            mesh.assignUVs(counts, om.MIntArray(inv.ravel().tolist()), setname)
            if not i: cmds.polyUVSet(shape, rename=True, uvSet=setname, newUVSet=uvn)
        # Exact corner normals, locked.
        R3 = RC @ np.linalg.inv(A[:3, :3]).T
        n = (R3 @ d['corner_n'].T.astype(float)).T; n /= np.linalg.norm(n, axis=1, keepdims=True)
        faces = np.repeat(np.arange(len(d['poly_n'])), d['poly_n'])
        mesh.setFaceVertexNormals([om.MVector(*x) for x in n], om.MIntArray(faces.tolist()), conn)
        # Material slots as named shading groups.
        for slot, mat in enumerate(m['mats']):
            mat = mat or 'none'
            if mat not in shaders:
                sh = cmds.shadingNode('lambert', asShader=True, name=mname(mat)+'_blender')
                sg = cmds.sets(renderable=True, noSurfaceShader=True, empty=True, name=mname(mat)+'SG')
                cmds.connectAttr(sh+'.outColor', sg+'.surfaceShader'); shaders[mat] = sg
            ids = np.nonzero(d['poly_mat'] == slot)[0]
            if len(ids):
                c = om.MFnSingleIndexedComponent(); comp = c.create(om.MFn.kMeshPolygonComponent); c.addElements(ids.tolist())
                sl = om.MSelectionList(); sl.add((dag(shape), comp))
                om.MFnSet(node(shaders[mat])).addMembers(sl)
        cmds.addAttr(xf, ln='blenderObject', dt='string'); cmds.setAttr(xf+'.blenderObject', m['name'], type='string')
        cmds.addAttr(xf, ln='blenderModifiers', dt='string'); cmds.setAttr(xf+'.blenderModifiers', json.dumps(m['mods']), type='string')
        cmds.addAttr(xf, ln='blenderAttributes', dt='string'); cmds.setAttr(xf+'.blenderAttributes', json.dumps(m['attrs']), type='string')
        cmds.addAttr(xf, ln='blenderMaterials', dt='string'); cmds.setAttr(xf+'.blenderMaterials', json.dumps(m['mats']), type='string')
        # Non-bone vertex groups (key masks, modifier masks) kept as per-vertex arrays.
        W = d['weights']
        for gi, g in enumerate(m['groups']):
            if g not in deform:
                ln = 'vg_' + mname(g)
                cmds.addAttr(xf, ln=ln, dt='doubleArray')
                cmds.setAttr(xf+'.'+ln, W[:, gi].astype(float).tolist(), type='doubleArray')
        # Corrective shapes, in front of the skin.
        if m['keys']:
            bs = cmds.blendShape(shape, name=name+'_shapes', frontOfChain=True, origin='local')[0]
            keys = m['keys']; names = [k['name'] for k in keys]
            cmds.addAttr(bs, ln='blenderKeys', dt='string'); cmds.setAttr(bs+'.blenderKeys', json.dumps(keys), type='string')
            cmds.addAttr(bs, ln='blenderDrivers', dt='string'); cmds.setAttr(bs+'.blenderDrivers', json.dumps(m['key_drivers']), type='string')
            bsn = om.MFnDependencyNode(node(bs))
            for i, k in enumerate(keys[1:], 1):
                delta = d['key%d' % i].astype(float) - d['key%d' % names.index(k['relative'])].astype(float)
                delta = (UNIT * (RC @ (A[:3, :3] @ delta.T))).T
                idx = np.nonzero(np.any(delta != 0, axis=1))[0]
                cmds.setAttr(bs+'.weight[%d]' % (i-1), 0.)
                try: cmds.aliasAttr(mname(k['name'])[:60] or 'key%d' % i, bs+'.weight[%d]' % (i-1))
                except RuntimeError: cmds.aliasAttr('key%d_%s' % (i, mname(k['name'])[:50]), bs+'.weight[%d]' % (i-1))
                item = bsn.findPlug('inputTarget', False).elementByLogicalIndex(0).child(bsn.attribute('inputTargetGroup')).elementByLogicalIndex(i-1)
                tgt = item.child(bsn.attribute('inputTargetItem')).elementByLogicalIndex(6000)
                base_attr = bs+'.inputTarget[0].inputTargetGroup[%d].inputTargetItem[6000].' % (i-1)
                flat = [tuple(x) + (1.,) for x in delta[idx]]
                cmds.setAttr(base_attr+'inputPointsTarget', len(flat), *flat, type='pointArray')
                cmds.setAttr(base_attr+'inputComponentsTarget', len(idx), *['vtx[%d]' % v for v in idx], type='componentList')
                if i == 1: log('target readback', name, len(cmds.getAttr(base_attr+'inputPointsTarget') or []), len(idx))
                if k['vgroup']:
                    tw = item.child(bsn.attribute('targetWeights'))
                    gw = W[:, m['groups'].index(k['vgroup'])]
                    for v in range(len(gw)):
                        if gw[v] != 1.: tw.elementByLogicalIndex(v).setFloat(float(gw[v]))
        # Skin: Blender normalizes the deforming groups; a row with none stays in armature space.
        gi = [i for i, g in enumerate(m['groups']) if g in deform]
        infl = [J[m['groups'][i]] for i in gi] + [base]
        Wd = np.zeros((len(pts), len(infl)))
        Wd[:, :-1] = W[:, gi]
        s = Wd.sum(1)
        Wd[s > 0] /= s[s > 0, None]; Wd[s == 0, -1] = 1.
        sc = cmds.skinCluster(infl, xf, toSelectedBones=True, bindMethod=0, skinMethod=1, normalizeWeights=1,
                              maximumInfluences=len(infl), obeyMaxInfluences=False, removeUnusedInfluence=False, name=name+'_skin')[0]
        fs = oma.MFnSkinCluster(node(sc))
        order = [om.MFnDependencyNode(p.node()).name() for p in fs.influenceObjects()]
        Wm = Wd[:, [infl.index(o) for o in order]]
        c = om.MFnSingleIndexedComponent(); comp = c.create(om.MFn.kMeshVertComponent); c.setCompleteData(len(pts))
        fs.setWeights(dag(shape), comp, om.MIntArray(list(range(len(order)))), om.MDoubleArray(Wm.ravel().tolist()), False)
        log('mesh', m['name'], len(pts), 'keys', len(m['keys']), 'influences', len(infl), 'unweighted', int((s == 0).sum()))
    cmds.file(rename=str(SCENE)); cmds.file(save=True, type='mayaBinary', force=True)
    log('saved', SCENE)

def orig_shape(xf):
    for s in cmds.listRelatives(xf, shapes=True, fullPath=True) or []:
        if cmds.getAttr(s+'.intermediateObject') and not cmds.listConnections(s+'.inMesh'):
            return s
    raise RuntimeError('no orig shape for '+xf)
def live_shape(xf):
    return [s for s in cmds.listRelatives(xf, shapes=True, fullPath=True) if not cmds.getAttr(s+'.intermediateObject')][0]

def check(tag):
    """Read the reopened Maya scene and compare every channel to the Blender dump."""
    R = {'tag': tag, 'meshes': {}, 'fail': []}
    Bw = {b['name']: joint_world(b['matrix_local']) for b in bones}
    jerr = 0.; jrot = 0.; nj = 0
    for b in bones:
        j = cmds.ls('*.blenderName', o=True)
    jm = {cmds.getAttr(j+'.blenderName'): j for j in cmds.ls(type='joint') if cmds.attributeQuery('blenderName', node=j, exists=True)}
    root_w = npm(om.MFnDagNode(dag('Nell')).transformationMatrix()) if False else npm(dag('Nell').inclusiveMatrix())
    for b in bones:
        if b['name'] not in jm: R['fail'].append('missing joint '+b['name']); continue
        W = np.linalg.inv(root_w) @ npm(dag(jm[b['name']]).inclusiveMatrix())
        jerr = max(jerr, np.abs(W[:3, 3]-Bw[b['name']][:3, 3]).max()); jrot = max(jrot, np.abs(W[:3, :3]-Bw[b['name']][:3, :3]).max()); nj += 1
    R['joints'] = {'count': nj, 'expected': len(bones), 'max_rest_translation_cm': jerr, 'max_rest_axis_component': jrot}
    if nj != len(bones) or jerr > 1e-4 or jrot > 5e-5: R['fail'].append('joint rest')
    bind_err = 0.
    for m in meta['meshes']:
        d = np.load(DUMP/m['file']); name = mname(m['name']); xf = '|Nell|Geometry|'+name
        A = np.linalg.inv(ARMW) @ d['world']
        r = {}
        if not cmds.objExists(xf): R['fail'].append('missing mesh '+name); continue
        o = orig_shape(xf); f = om.MFnMesh(dag(o))
        base_co = d['key0'] if 'key0' in d else d['co']
        want = (UNIT * (RC @ (A[:3, :3] @ base_co.T.astype(float) + A[:3, 3:4]))).T
        got = np.array([[q.x, q.y, q.z] for q in f.getPoints(om.MSpace.kObject)]).reshape(-1, 3)
        counts, conn = f.getVertices()
        r['verts'] = [len(got), len(want)]; r['faces'] = [len(counts), len(d['poly_n'])]
        topo = len(got) == len(want) and np.array_equal(np.array(counts), d['poly_n']) and np.array_equal(np.array(conn), d['loop_v'])
        r['topology_identical'] = bool(topo)
        r['mesh_vs_basis_max_m'] = float(np.abs(d['co']-base_co).max()) if 'key0' in d else 0.
        if not topo: R['fail'].append(name+' topology'); R['meshes'][name] = r; continue
        r['pos_max_cm'] = float(np.abs(got-want).max())
        # corner normals by explicit normal ids
        nc, nid = f.getNormalIds(); nrm = np.array([[q.x, q.y, q.z] for q in f.getNormals(om.MSpace.kObject)]).reshape(-1, 3)
        gotn = nrm[np.array(nid)]
        R3 = RC @ np.linalg.inv(A[:3, :3]).T
        wn = (R3 @ d['corner_n'].T.astype(float)).T; wn /= np.linalg.norm(wn, axis=1, keepdims=True)
        r['normal_max'] = float(np.abs(gotn-wn).max())
        r['normals_locked'] = bool(all(f.isNormalLocked(i) for i in range(0, f.numNormals, max(1, f.numNormals//50))))
        sets = f.getUVSetNames(); r['uv_sets'] = list(sets)
        um = 0.
        for i, uvn in enumerate(m['uvs']):
            if uvn not in sets: R['fail'].append(name+' uv set '+uvn); continue
            u, v = f.getUVs(uvn); _, ids = f.getAssignedUVs(uvn)
            if len(ids) != len(d['loop_v']): R['fail'].append(name+' uv count '+uvn); um = 9; continue
            g = np.stack([np.array(u)[np.array(ids)], np.array(v)[np.array(ids)]], 1)
            um = max(um, float(np.abs(g-d['uv%d' % i]).max()))
        r['uv_max'] = um
        # material per face
        sh, assign = om.MFnMesh(dag(live_shape(xf))).getConnectedShaders(0)
        sgn = [om.MFnDependencyNode(x).name() for x in sh]
        mats = [mname(x or 'none')+'SG' for x in m['mats']]
        exp = np.array([mats[i] for i in d['poly_mat']]); gotm = np.array([sgn[i] if i >= 0 else '' for i in assign])
        r['material_faces_wrong'] = int((exp != gotm).sum())
        # weights
        sc = cmds.ls(cmds.listHistory(xf, pruneDagObjects=True), type='skinCluster')
        if not sc: R['fail'].append(name+' no skin'); R['meshes'][name] = r; continue
        fs = oma.MFnSkinCluster(node(sc[0]))
        r['skinning_method'] = cmds.getAttr(sc[0]+'.skinningMethod')
        infl = [cmds.getAttr(om.MFnDependencyNode(p.node()).name()+'.blenderName') if cmds.attributeQuery('blenderName', node=om.MFnDependencyNode(p.node()).name(), exists=True) else '<root>' for p in fs.influenceObjects()]
        c = om.MFnSingleIndexedComponent(); comp = c.create(om.MFn.kMeshVertComponent); c.setCompleteData(len(got))
        w, ninf = fs.getWeights(dag(live_shape(xf)), comp)
        w = np.array(w).reshape(len(got), ninf)
        W = d['weights']; gi = {g: i for i, g in enumerate(m['groups'])}
        exp = np.zeros_like(w)
        for k, nme in enumerate(infl):
            if nme in gi and nme in deform: exp[:, k] = W[:, gi[nme]]
        s = exp.sum(1); exp[s > 0] /= s[s > 0, None]
        if '<root>' in infl: exp[s == 0, infl.index('<root>')] = 1.
        missing = [g for g in m['groups'] if g in deform and g not in infl and W[:, gi[g]].any()]
        r['weight_max'] = float(np.abs(w-exp).max()); r['influences'] = ninf; r['groups_missing'] = missing
        r['unnormalized_rows_in_blender'] = int((np.abs(s-1) > 1e-6).sum()); r['unweighted_rows'] = int((s == 0).sum())
        if missing: R['fail'].append(name+' influence missing')
        # bind matrices
        for k, p in enumerate(fs.influenceObjects()):
            nme = infl[k]
            if nme == '<root>': continue
            idx = fs.indexForInfluenceObject(p)
            bp = npm(om.MMatrix(cmds.getAttr(sc[0]+'.bindPreMatrix[%d]' % idx)))
            bind_err = max(bind_err, float(np.abs(np.linalg.inv(bp) - root_w @ Bw[nme]).max()))
        # shape deltas
        if m['keys']:
            bs = cmds.ls(cmds.listHistory(xf, pruneDagObjects=True), type='blendShape')
            if not bs: R['fail'].append(name+' no blendShape'); R['meshes'][name] = r; continue
            bsn = om.MFnDependencyNode(node(bs[0])); names = [k['name'] for k in m['keys']]
            ntar = len(cmds.getAttr(bs[0]+'.weight')[0]) if cmds.getAttr(bs[0]+'.weight') else 0
            dm = 0.; missing_t = 0
            for i, k in enumerate(m['keys'][1:], 1):
                delta = d['key%d' % i].astype(float) - d['key%d' % names.index(k['relative'])].astype(float)
                delta = (UNIT * (RC @ (A[:3, :3] @ delta.T))).T
                item = bsn.findPlug('inputTarget', False).elementByLogicalIndex(0).child(bsn.attribute('inputTargetGroup')).elementByLogicalIndex(i-1)
                tgt = item.child(bsn.attribute('inputTargetItem')).elementByLogicalIndex(6000)
                g = np.zeros_like(delta)
                base_attr = bs[0]+'.inputTarget[0].inputTargetGroup[%d].inputTargetItem[6000].' % (i-1)
                try:
                    pts = np.array(cmds.getAttr(base_attr+'inputPointsTarget') or [], float).reshape(-1, 4)[:, :3]
                    ids = []
                    for c in cmds.getAttr(base_attr+'inputComponentsTarget') or []:
                        a = c[c.index('[')+1:-1].split(':'); ids += list(range(int(a[0]), int(a[-1])+1))
                    g[np.array(ids, int)] = pts
                except (RuntimeError, ValueError, TypeError):
                    missing_t += 1
                dm = max(dm, float(np.abs(g-delta).max()))
                if k['vgroup']:
                    gw = d['weights'][:, m['groups'].index(k['vgroup'])]
                    tw = item.child(bsn.attribute('targetWeights')); got_w = np.ones(len(gw))
                    for e in tw.getExistingArrayAttributeIndices(): got_w[e] = tw.elementByLogicalIndex(e).asFloat()
                    dm = max(dm, float(np.abs(got_w-gw).max()) * 1000)  # a mask error counts as a large delta error
            r['targets'] = [ntar, len(m['keys'])-1]; r['delta_max_cm'] = dm; r['targets_unreadable'] = missing_t
            if ntar != len(m['keys'])-1 or dm > 1e-5 or missing_t: R['fail'].append(name+' shapes')
        # non-bone groups
        vg = 0.
        for g in m['groups']:
            if g not in deform:
                a = 'vg_'+mname(g)
                if not cmds.attributeQuery(a, node=xf, exists=True): R['fail'].append(name+' group '+g); continue
                vg = max(vg, float(np.abs(np.array(cmds.getAttr(xf+'.'+a))-d['weights'][:, gi[g]]).max()))
        r['nonbone_group_max'] = vg
        for key, lim in (('pos_max_cm', 2e-4), ('normal_max', 1e-5), ('uv_max', 1e-6), ('weight_max', 1e-6), ('nonbone_group_max', 1e-6)):
            if r[key] > lim: R['fail'].append('%s %s %.3g' % (name, key, r[key]))
        if r['material_faces_wrong'] or r['skinning_method'] != 1: R['fail'].append(name+' material/skin method')
        R['meshes'][name] = r
    R['bind_max'] = bind_err
    if bind_err > 1e-4: R['fail'].append('bind')
    return R

def pose_test(frame):
    P = np.load(DUMP/('pose_%d.npz' % frame))
    pose = P['pose']; names = [b['name'] for b in bones]
    jm = {cmds.getAttr(j+'.blenderName'): j for j in cmds.ls(type='joint') if cmds.attributeQuery('blenderName', node=j, exists=True)}
    Wp = {n: joint_world(pose[i]) for i, n in enumerate(names)}
    for i, b in enumerate(bones):
        P_ = Wp[b['parent']] if b['parent'] else np.eye(4)
        L = np.linalg.inv(P_) @ Wp[b['name']]
        jf = oma.MFnIkJoint(dag(jm[b['name']]))
        JO = npm(jf.orientation().asMatrix())[:3, :3]
        U, S, Vt = np.linalg.svd(L[:3, :3]); Q = U @ Vt; Sc = Q.T @ L[:3, :3]
        Rr = np.eye(4); Rr[:3, :3] = JO.T @ Q
        e = om.MTransformationMatrix(mm(Rr)).rotation()
        jf.setRotation(e, om.MSpace.kTransform); jf.setTranslation(om.MVector(*L[:3, 3]), om.MSpace.kTransform)
        jf.setScale([Sc[0, 0], Sc[1, 1], Sc[2, 2]])
    out = {'frame': frame, 'meshes': {}}
    root_w = npm(dag('Nell').inclusiveMatrix())
    je = max(float(np.abs(np.linalg.inv(root_w) @ npm(dag(jm[n]).inclusiveMatrix()) - Wp[n]).max()) for n in names)
    out['joint_pose_max'] = je
    for m in meta['meshes']:
        name = mname(m['name']); xf = '|Nell|Geometry|'+name
        if m['keys']:
            bs = cmds.ls(cmds.listHistory(xf, pruneDagObjects=True), type='blendShape')[0]
            vals = P['k_'+m['name']]
            for i, k in enumerate(m['keys'][1:], 1):
                cmds.setAttr(bs+'.weight[%d]' % (i-1), 0. if k['mute'] else float(vals[i]))
        Aw = np.linalg.inv(P['arm_world']) @ P['w_'+m['name']]
        v = P['v_'+m['name']].astype(float)
        want = (UNIT * (RC @ (Aw[:3, :3] @ v.T + Aw[:3, 3:4]))).T
        got = np.array([[q.x, q.y, q.z] for q in om.MFnMesh(dag(live_shape(xf))).getPoints(om.MSpace.kObject)]).reshape(-1, 3)
        if len(got) != len(want): out['meshes'][name] = 'count %d/%d' % (len(got), len(want)); continue
        err = np.linalg.norm(got-want, axis=1)
        out['meshes'][name] = {'max_cm': float(err.max()), 'p99_cm': float(np.percentile(err, 99)), 'mean_cm': float(err.mean())}
    return out

if MODE in ('all', 'build'):
    build()
if MODE in ('all', 'check', 'verify'):
    cmds.file(new=True, force=True)
    cmds.file(str(SCENE), open=True, force=True, executeScriptNodes=False)
    R = check('reopened')
    log('CHECK', json.dumps(R, indent=1))
    poses = [pose_test(f) for f in (97, 190, 288)]
    log('POSES', json.dumps(poses, indent=1))
    (DUMP/'result.json').write_text(json.dumps({'check': R, 'poses': poses}, indent=1))
if MODE in ('all', 'negative', 'verify'):
    # Drop data in a scratch copy and require the check to catch each loss.
    neg = {}
    def first_orig():
        return orig_shape(cmds.listRelatives('|Nell|Geometry', c=True, f=True)[0])
    def move_vertex():
        f = om.MFnMesh(dag(first_orig())); p = f.getPoint(7); p.x += 0.001; f.setPoint(7, p)
    def bend_normal():
        f = om.MFnMesh(dag(first_orig())); f.setFaceVertexNormal(om.MVector(0, 1, 0), 0, f.getPolygonVertices(0)[0])
    def shift_uv():
        f = om.MFnMesh(dag(first_orig())); s = f.getUVSetNames()[0]; u, v = f.getUVs(s); f.setUV(3, u[3]+1e-4, v[3], s)
    def drop_target():
        bs = cmds.ls(type='blendShape')[0]
        cmds.removeMultiInstance(bs+'.inputTarget[0].inputTargetGroup[1]', b=True)
        cmds.removeMultiInstance(bs+'.weight[1]', b=True)
    def drop_weight():
        xf = '|Nell|Geometry|armL__Jacquard'
        sc = cmds.ls(cmds.listHistory(xf, pruneDagObjects=True), type='skinCluster')[0]; fs = oma.MFnSkinCluster(node(sc))
        shape = live_shape(xf)
        c = om.MFnSingleIndexedComponent(); comp = c.create(om.MFn.kMeshVertComponent); c.addElements([100])
        cur, n = fs.getWeights(dag(shape), comp); cur = list(cur)
        w = [0.]*n; w[int(np.argmin(cur))] = 1.
        log('weight row 100 before', cur, 'after', w)
        fs.setWeights(dag(shape), comp, om.MIntArray(list(range(n))), om.MDoubleArray(w), False)
    def nudge_joint():
        j = [x for x in cmds.ls(type='joint') if x != 'Nell_root'][5]
        cmds.setAttr(j+'.jointOrientX', cmds.getAttr(j+'.jointOrientX')+0.01)
    tests = {'move_one_vertex_10um': move_vertex, 'bend_one_corner_normal': bend_normal, 'shift_one_uv_1e-4': shift_uv,
             'drop_one_corrective': drop_target, 'reassign_one_weight_row': drop_weight, 'nudge_one_joint_0.01deg': nudge_joint}
    for t, act in tests.items():
        cmds.file(new=True, force=True)
        cmds.file(str(SCENE), open=True, force=True, executeScriptNodes=False)
        try:
            act()
            R = check(t)
            neg[t] = {'caught': bool(R['fail']), 'fail': R['fail'][:6]}
        except Exception as ex:
            neg[t] = {'caught': None, 'error': repr(ex)[:300]}
        log('NEG', t, neg[t])
    (DUMP/'negative.json').write_text(json.dumps(neg, indent=1))
