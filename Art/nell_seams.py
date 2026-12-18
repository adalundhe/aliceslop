"""Bake local coverage and wear from the evaluated Night garment.
Run Art/nell_couching.py with Blender's Python before this step.
Blender -b Art/Nell-Night-Listening.blend -t 1 --disable-autoexec --python-exit-code 1 -P Art/nell_seams.py
Append -- --check to reconstruct and compare every byte without writing.
"""
from pathlib import Path
from hashlib import sha256
from uuid import UUID
import json
import struct
import sys
import zlib

import numpy as np

ART = Path(__file__).resolve().parent
sys.path.insert(0,str(ART))
from nell_couching import load as fitted_cords
from seam_profile import measure, pack, require, sections, unit, unpack
from nell_grain import pattern
from cloth_grain import swatch
from cloth_gore import swatch as gore_swatch

ROOT = ART.parent
SOURCE = ROOT/'AliceSlop/Content/Orra'
OUTPUT = SOURCE/'nell_seams.orra'
MATERIAL = {2:('Jacquard',28.), 3:('Wine silk',31.), 4:('Cotton lawn',15.)}


def profile(binding):
    source = ROOT/'OrraMetal/Resources/ClothFinish.json'
    raw = source.read_bytes()
    item, = json.loads(raw)['resources']
    values = item['values']
    require(item['id']=='Night' and
            0 < values['cordMm'] < values['looseMm'] < values['pressMm'] < 30 and
            0 < values['wearMin'] <= values['wearMax'] <= 2, 'Invalid stitch profile')
    # Bind the measured dimensions to the compiled single precision
    # descriptor. The editable wear distribution acts at placement only.
    geometry = struct.pack('<3f',values['pressMm'],values['cordMm'],values['looseMm'])
    return UUID(item['uuid']), binding.finish(zlib.crc32(geometry+b'FittedGrain2')), values


def local_cover(points, faces, normals, reach, mates=None):
    """Measure obstruction directly in the cloth. Ignore all other layers,
    remote silhouettes and the observer. Ray lengths and input are cm."""
    from mathutils.bvhtree import BVHTree
    layers = points
    if mates is not None:
        require(len(mates) > 0 and np.isfinite(mates).all(), 'Missing sewn neighbour')
        other = mates.reshape((-1,3))
        layers = np.concatenate([points,other])
        extra = np.arange(len(points),len(layers),dtype='i').reshape((-1,3))
        faces = np.concatenate([faces,extra])
    tree = BVHTree.FromPolygons(layers.tolist(), faces.tolist(), all_triangles=True)
    # Equally spaced around the hemisphere, from a steep overhead ray to a
    # grazing ray. Four pairs avoid a common directional bias on the piping.
    n = normals.copy()
    short = np.linalg.norm(n,axis=1) < .1
    n[short] = [0.,0.,1.]
    axis = np.zeros_like(points)
    axis[np.arange(len(points)),np.argmin(abs(n),axis=1)] = 1
    u = unit(np.cross(n,axis))
    v = np.cross(n,u)
    origin = (points+n*.006).tolist()
    light = np.zeros(len(points))
    for j in range(8):
        z = np.sqrt((j%4+.5)*.25)
        t = (j%4)*2.39996323+(j//4)*np.pi
        direction = (z*n+np.sqrt(1.-z*z)*(np.cos(t)*u+np.sin(t)*v)).tolist()
        for i,(p,d) in enumerate(zip(origin,direction,strict=True)):
            dist = tree.ray_cast(p,d,reach)[3]
            if dist is not None:
                light[i] += max(0.,1.-dist/reach)
    return np.clip(light*.125,0.,1.)


def check_rest(uv, rows, tags, span, name):
    """Audit the saved chart against OrraSurface::Add, in triangular order.

    The wool and silk on a sleeve, skirt or panel use an angular unwrap.
    Projection planes apply to the bodice, cuff, stocking, return and trim.
    The game consumes the authored corners directly, including branch cuts.
    """
    p = rows[:,:,:3].astype('d')
    n = unit(rows[:,:,3:6].astype('d').sum(axis=1))
    horizontal = (abs(n[:,2]) > .59)[:,None]
    side = (abs(n[:,1]) > abs(n[:,0]))[:,None]
    chart = np.stack([np.where(horizontal | side,p[:,:,0],p[:,:,1]),
                      np.where(horizontal,p[:,:,1],-p[:,:,2])],axis=2) / span
    wrap = np.isin(tags>>8,(2,3,8)) & np.isin(tags&255,(2,3))
    sleeve = ((tags>>8)[wrap]==8)[:,None]
    x,y,z = p[wrap].transpose((2,0,1))
    centre = np.where(sleeve,np.sign(y)*(17.8+.185*(132-z)),0.)
    theta = np.arctan2(y-centre,x+np.where(sleeve,2.5,6.))
    scale = np.where(sleeve,1.,3.)
    chart[wrap,:,0] = theta*scale/(2.*np.pi)
    chart[wrap,:,1] = -z/np.where(sleeve,37.,58.)
    # Every split copy can differ by whole wraps but not by a fraction.
    # Validate the turns chosen in the saved Rest chart before fitting.
    extra = np.rint((uv[wrap,:,0]-chart[wrap,:,0])/scale)
    require(np.all(np.abs(extra) <= 1.),'Unbounded unwrap '+name)
    chart[wrap,:,0] += extra*scale
    np.testing.assert_allclose(uv,chart,atol=2.e-6,rtol=0.,err_msg=name)
    # Both the authored chart and its top-down representation must keep
    # fine triangles open. A small area alone is not a failure.
    q = uv.astype('d')
    a,b = q[:,1]-q[:,0],q[:,2]-q[:,0]
    require(np.all(a[:,0]*b[:,1] != a[:,1]*b[:,0]),'Collapsed UV '+name)
    print('SF01 Rest',name,len(rows),'wrapped',int(wrap.sum()),'extra turns',
          int(np.count_nonzero(extra)),'peak',float(abs(uv-chart).max()),flush=True)


def bake():
    import bpy
    swatch()
    gore_swatch()
    import export_yard_textiles as studio
    from export_glove_stage import STAGE
    from export_yard_groom import values
    from nell_shader_math import reject_osl
    from nell_textiles import FABRICS

    night = Path(bpy.data.filepath).resolve()
    require(night==ART/'Nell-Night-Listening.blend','Use saved Night Listening')
    scene = bpy.context.scene
    fitted = fitted_cords()
    uid, key, controls = profile(fitted)
    print('NCT4 measured binding', f'{fitted.key:08x}', 'SF01 stamp', f'{key:08x}', flush=True)
    charts = json.loads((ART/'Surfaces/NellTextiles.json').read_text())
    require(charts['source']==night.name, 'Stale studio cloth chart')
    active = set(charts['charts'])
    result = []
    # Keep every driver and dependency active and visit the whole scene
    # just twice. Do not alter visibility, render settings or source files.
    poses = []
    frames = (97,189)
    for frame in frames:
        scene.frame_set(frame)
        graph = bpy.context.evaluated_depsgraph_get()
        sample = {}
        for name in sorted(active):
            ob = scene.objects[name]
            bound = ob.evaluated_get(graph)
            mesh = bound.data
            tri = values(ob.data.loops,'vertex_index',dtype='i')
            require(len(mesh.vertices)==len(ob.data.vertices) and
                    np.array_equal(tri,values(mesh.loops,'vertex_index',dtype='i')),
                    'Evaluated topology changed '+name)
            points = values(mesh.vertices,'co',3)
            world = STAGE @ np.asarray(bound.matrix_world)[:3]
            actual = 100.*(points@world[:,:3].T + world[:,3])
            sample[name] = actual[tri].reshape((-1,3,3))
        poses.append(sample)
    for part, id_, rows, tags, checksum in sections(SOURCE/'cast.orra'):
        evaluated = [np.full(rows.shape[:2]+(3,),np.nan) for _ in range(2)]
        marked = np.zeros(len(rows),bool)
        source_ids = np.full(rows.shape[:2],-1,dtype="i")
        chart = np.empty(rows.shape[:2]+(2,),dtype='f')
        for mat,(label,span) in MATERIAL.items():
            selected = (tags & 255) == mat
            if not selected.any():
                continue
            name = f'{part} · {label}'
            require(name in active, 'Untracked cut '+name)
            active.remove(name)
            ob = scene.objects[name]
            source = ob.data
            reject_osl(ob.active_material)
            require(studio.sample(ob.active_material, FABRICS[label])==charts['bumps'][label]
                    and studio.chart(source)==charts['charts'][name], 'Stale finish or chart '+name)
            tri = values(source.loops,'vertex_index',dtype='i')
            rest = values(source.uv_layers['Rest'].data,'uv',2)
            original = rows[selected].reshape((-1,10))
            if part=='body':
                studio.check_body_chart(rest,original,span,name)
            rest[:,1] = 1.-rest[:,1]
            chart[selected] = rest.reshape((-1,3,2))
            check_rest(chart[selected],rows[selected],tags[selected],span,name)
            require(len(tri)==len(original) and np.unique(tri).size==len(source.vertices),
                    'Missing source corners '+name)
            source_ids[selected] = tri.reshape((-1,3))
            texels = np.empty((len(source.vertices),3),'f')
            texels[tri] = original[:,:3]
            require(np.array_equal(texels[tri],original[:,:3]), 'Cast position split '+name)
            if id_==3 and mat==4:
                # Preserve the source lace bit separately from all four controls.
                require(f'{zlib.crc32(studio.mask(source).tobytes()):08X}'==charts['lace']['crc32'],
                        'Standing lace no longer matches the saved cloth')
            for sample,pose in zip(evaluated,poses,strict=True):
                sample[selected] = pose[name]
            marked |= selected
        require(marked.all(),'Lost a material on '+part)
        output = np.zeros(rows.shape[:2]+(4,),dtype='u1')
        # Keep Rest and source IDs on the original chart. The saved
        # evaluations and native authored branch both use actor cm.
        # Retain their full displacement at the new binding.
        posed = fitted.apply(id_, rows, tags, checksum)
        if posed is not rows:
            offset = posed[:, :, :3].astype('d') - rows[:, :, :3]
            for sample in evaluated:
                sample += offset
                fitted.sew(id_, tags, sample)
        # The wool and its stitches move together. Compute their mutual
        # obstruction without sharing a material chart. The 3,168 inner
        # guard triangles and free ends are never baked onto the wool.
        if id_ == 7:
            attached = fitted.sewn(tags)
            # Upper piping is sewn to the silk. Its mutual cover is
            # already evaluated inside 771, independently of the wool.
            upper = attached & (tags == 771)
            attached &= np.isin(tags, (514, 515, 516))
            require(upper.sum() == 19596 and attached.sum() == 41680,
                    'Mixed silk and wool support sets')
            attached[:60984] = True
            require(np.all(tags[:60984] == 514), 'Missing wool foundation')
        for tag in np.unique(tags):
            take = tags==tag
            samples = [(f,p[take]) for f,p in zip(frames,evaluated,strict=True)]
            cover = None
            if id_ == 7 and tag in (514,515,516):
                partner = attached & ~take
                cover = {f:p[partner] for f,p in zip(frames,evaluated,strict=True)}
            field = measure(posed[take], samples, controls, local_cover, source_ids[take],
                            f'{part} {int(tag)}',cover)
            output[take] = field
            print('SF01', part,int(tag),len(field),'corner means',field.mean((0,1)).round(3),
                  'maximum',field.max((0,1)),flush=True)
        fitted_chart = pattern(id_, posed, tags, chart, MATERIAL, controls, output)
        result.append((id_,checksum,output,fitted_chart))
    require(not active,'Unbound Night material '+str(sorted(active)))
    raw = pack(uid,key,result)
    verify(raw,uid,key)
    return raw


def verify(raw, uid, key):
    data = unpack(raw,uid,key)
    for name, part, rows, _, crc in sections(SOURCE/'cast.orra'):
        match, sample, chart = data[part]
        require(len(rows)==len(sample) and match==crc, 'Stale finish '+name)
    all_ = np.concatenate([s.reshape((-1,4)) for _,s,_ in data.values()])
    require(all_.min()==0 and np.all(all_.max(axis=0)>96) and np.all(all_.std(axis=0)>8),
            'Unresponsive garment finish')
    for bad in (raw[1:],raw[:-1],raw[:29]+bytes([raw[29]^1])+raw[30:]):
        try:
            unpack(bad,uid,key)
        except (ValueError, IndexError):
            continue
        raise AssertionError('Broken textile package survived')
    print('SF01',len(all_),'corners',sha256(raw).hexdigest(),'3 corruptions rejected', flush=True)


if __name__ == '__main__':
    data = bake()
    if '--check' in sys.argv:
        require(OUTPUT.read_bytes()==data,'Stale '+str(OUTPUT))
    else:
        OUTPUT.write_bytes(data)
