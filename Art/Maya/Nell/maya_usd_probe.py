"""mayapy: import Blender's USD copy with Maya USD and count what arrived."""
import sys, json
from pathlib import Path
import numpy as np
import maya.standalone
maya.standalone.initialize(name='python')
import maya.cmds as cmds
import maya.api.OpenMaya as om
DUMP = Path(sys.argv[1]); meta = json.loads((DUMP/'meta.json').read_text())
cmds.loadPlugin('mayaUsdPlugin', quiet=True)
cmds.file(new=True, force=True); cmds.currentUnit(linear='cm'); cmds.upAxis(axis='y')
out = {}
try:
    cmds.mayaUSDImport(file=str(DUMP/'pilot.usdc'), readAnimData=False, primPath='/')
except Exception as ex:
    out['import_error'] = repr(ex)
out['joints'] = len(cmds.ls(type='joint')); out['skinClusters'] = len(cmds.ls(type='skinCluster'))
out['blendShapes'] = len(cmds.ls(type='blendShape'))
out['targets'] = sum(len(cmds.listAttr(b+'.w', m=True) or []) for b in cmds.ls(type='blendShape'))
out['expected'] = {'joints': len(meta['bones']), 'meshes': len(meta['meshes']), 'targets': sum(max(0, len(m['keys'])-1) for m in meta['meshes'])}
meshes = [m for m in cmds.ls(type='mesh') if not cmds.getAttr(m+'.intermediateObject')]
out['meshes'] = len(meshes)
info = {}
for m in meshes:
    f = om.MFnMesh(om.MSelectionList().add(m).getDagPath(0))
    sc = cmds.ls(cmds.listHistory(m), type='skinCluster')
    info[m] = {'verts': f.numVertices, 'uvsets': list(f.getUVSetNames()), 'locked': f.isNormalLocked(0) if f.numNormals else None,
               'skin': cmds.getAttr(sc[0]+'.skinningMethod') if sc else None,
               'maxinf': len(cmds.skinCluster(sc[0], q=True, inf=True)) if sc else 0,
               'world_bbox': cmds.exactWorldBoundingBox(m)}
out['per_mesh'] = dict(list(info.items())[:8])
jn = cmds.ls(type='joint')[:5]
out['sample_joints'] = {j: [cmds.getAttr(j+'.jointOrient')[0], cmds.getAttr(j+'.rotate')[0], cmds.getAttr(j+'.segmentScaleCompensate')] for j in jn}
ups = {a for j in cmds.ls(type='joint') for a in (cmds.listAttr(j, ud=True) or [])}
out['joint_user_attrs'] = sorted(ups)[:20]
out['root_xforms'] = [(t, cmds.xform(t, q=True, m=True, ws=False)) for t in cmds.ls(assemblies=True) if t not in ('persp', 'top', 'front', 'side')]
print('USDPROBE', json.dumps(out, indent=1, default=str), flush=True)
(DUMP/'usd_probe.json').write_text(json.dumps(out, indent=1, default=str))
