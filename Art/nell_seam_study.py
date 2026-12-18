"""Inspect the bound Night apparel as independently selectable cloth layers.

mayapy -B Art/nell_seam_study.py Saved/OrraMetal/Maya/NightSeams01.mb
The original ORR2 bind is in cm. Colour sets carry the authored pigment
and the four SF01 measurements. No Maya scene is used for playback.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import sys

import numpy as np

sys.path.insert(0,str(Path(__file__).resolve().parent))
from nell_couching import load as fitted_cords
from nell_seams import SOURCE, OUTPUT, profile
from seam_profile import norm, require, sections, unit, unpack, welded


def silhouette(xyz, faces, masks, axis):
    """Potential silhouette edges. This includes occluded back-layer contours."""
    a,b,c = xyz[faces].transpose((1,0,2))
    visible = (unit(np.cross(c-a,b-a)) @ axis) > 0
    edges = np.stack((faces,np.roll(faces,-1,axis=1)),axis=-1).reshape((-1,2))
    keys = (edges.min(axis=1).astype('i8')<<32)|edges.max(axis=1)
    _,first,ids,uses = np.unique(keys,return_index=True,return_inverse=True,return_counts=True)
    tally = np.bincount(ids.ravel(),weights=np.repeat(visible,3))
    ends = edges[first[((tally > 0.) & (tally < uses)) | (uses==1)]]
    if not len(ends):
        return [0.,0.]
    distance = xyz[ends[:,0]]-xyz[ends[:,1]]
    projected = norm(distance-np.outer(distance@axis,axis))
    cord = np.minimum(masks[ends[:,0],2],masks[ends[:,1],2]) > .5
    return [float(projected.sum()),float(projected[cord].sum())]


def build(destination):
    from maya.api import OpenMaya as om
    import maya.cmds as cmds

    cmds.currentUnit(linear='cm')
    cmds.upAxis(axis='z')
    parent = cmds.createNode('transform',name='Night_Textiles_cm')
    fitted = fitted_cords()
    uid, key, _ = profile(fitted)
    raw = OUTPUT.read_bytes()
    cloth = unpack(raw,uid,key)
    report = dict(source=sha256(raw).hexdigest(),fit=f'NCT4 {fitted.key:08x}',space='ORR2 fitted centimetres',
                  colours='R seat G rim B cord A exposure',layers=[])
    for part,label,rows,tags,crc in sections(SOURCE/'cast.orra'):
        original, fields, chart = cloth[label]
        require(original==crc and len(fields)==len(tags),'Changed source '+part)
        rows = fitted.apply(label, rows, tags, crc)
        group = cmds.createNode('transform',name='Night_'+part,parent=parent)
        for tag in np.unique(tags):
            active = tags==tag
            x = rows[active]
            # Retain distinct finishes on coincident source stations whose
            # evaluated surfaces split. Recombine only identical finish copies.
            xyz,faces = welded(x,fields[active])
            ident = part+'_'+str(tag)
            corners = fields[active]
            controls = np.zeros((len(xyz),4),'u1')
            controls[faces] = corners
            require(np.array_equal(controls[faces],corners),'Conflicting split copy '+ident)
            controls = controls.astype('d')/255.
            colour = np.zeros((len(xyz),3))
            np.add.at(colour,faces,x[:,:,6:9])
            colour /= np.bincount(faces.ravel())[:,None]
            mesh = om.MFnMesh()
            node = cmds.createNode('transform',name='Cut_'+ident,parent=group)
            obj = om.MSelectionList().add(node).getDependNode(0)
            points = [om.MPoint(*p) for p in xyz]
            mesh.create(points,[3]*len(faces),faces[:,::-1].ravel().tolist(),parent=obj)
            mesh.updateSurface()
            require(len(faces)==mesh.numPolygons and mesh.numVertices==len(xyz),
                    'Maya changed topology '+ident)
            cmds.sets(node,edit=True,forceElement='initialShadingGroup')
            # Reverse the triangle together with its sharp Rest corners.
            texture = chart[active,::-1].reshape((-1,2)).copy()
            texture[:,1] = 1.-texture[:,1]
            mesh.setUVs(texture[:,0].tolist(),texture[:,1].tolist())
            mesh.assignUVs([3]*len(faces),list(range(len(texture))))
            uv = np.column_stack(mesh.getUVs())
            _, order = mesh.getAssignedUVs()
            require(np.allclose(uv[list(order)],texture,atol=1.e-6,rtol=0.),
                    'Maya changed authored Rest '+ident)
            read = mesh.getPoints(om.MSpace.kObject)
            restored = np.array([(v.x,v.y,v.z) for v in read])
            drift = float(norm(restored-xyz).max())
            require(drift < .0001,'Maya moved cloth '+ident)
            lookup = om.MIntArray(list(range(len(xyz))))
            for name, values in (('Finish',controls),
                                 ('Pigment',np.column_stack((colour,np.ones(len(colour)))))):
                actual = mesh.createColorSet(name,True,om.MFnMesh.kRGBA)
                mesh.setCurrentColorSetName(actual)
                mesh.setVertexColors(om.MColorArray([om.MColor(tuple(v)) for v in values]),lookup)
                restored_colours = np.array([tuple(v) for v in mesh.getVertexColors(actual)])
                require(np.max(abs(restored_colours-values)) < .00001,
                        'Maya lost '+name+' on '+ident)
            cmds.setAttr(cmds.listRelatives(node,shapes=True,fullPath=True)[0]+'.displayColors',True)
            # Independent nearest skin on broad components under this same
            # cut. Compare cord vertices without forcing buried or turned
            # ends to appear on top or assuming that a loose tassel is sewn.
            under = faces[controls[faces,2].max(axis=1)<.1]
            raised = np.flatnonzero(controls[:,2]>.8)
            mm = []
            if len(under) and len(raised):
                data = om.MFnMeshData().create()
                shell = om.MFnMesh()
                reference = shell.create(points,[3]*len(under),under[:,::-1].ravel().tolist(),parent=data)
                checker = om.MMeshIntersector()
                checker.create(reference)
                for i in raised[::max(1,len(raised)//256)]:
                    near = checker.getClosestPoint(points[i])
                    at = near.point if hasattr(near,'point') else near.getPoint()
                    mm.append(float(10.*np.linalg.norm(np.array([at.x,at.y,at.z])-xyz[i])))
            section = dict(cut=ident,triangles=len(faces),vertices=len(xyz),peakErrorCm=drift,
                           cordSurfaceMm=np.percentile(mm,[10,50,90]).tolist() if mm else None,
                           potentialContourAndCordCm=[silhouette(restored,faces,controls,axis)
                                                    for axis in (np.array([1.,0.,0.]),np.array([0.,1.,0.]))])
            report['layers'].append(section)
            print('MAYA_SEAM',ident,len(faces),section['cordSurfaceMm'],flush=True)
    cmds.select(clear=True)
    cmds.file(rename=str(destination.resolve()))
    cmds.file(save=True,type='mayaBinary')
    destination.with_suffix('.json').write_text(json.dumps(report,indent=2,allow_nan=False)+'\n')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('dest',type=Path)
    dest = parser.parse_args().dest
    require(dest.suffix=='.mb' and not dest.exists() and not dest.with_suffix('.json').exists(),
            'Choose an unused .mb')
    import maya.standalone
    maya.standalone.initialize(name='python')
    try:
        build(dest)
    finally:
        maya.standalone.uninitialize()


if __name__=='__main__':
    main()
