"""Bake the collar, lace, shoulder yoke and placket from the evaluated armature.

Run in the saved Night Listening, Turn and Glove scenes. Vertex correspondence
is by original cast triangle corner. Collapse only coincident position samples.
Actor space, centimetres, signed 10 micron deltas from the cast position.

Blender -b Art/Nell-Night-Glove.blend --threads 2 --python-exit-code 1 -P Art/export_yard_yoke.py
Append -- --check to validate the existing file without overwriting it.
"""
from pathlib import Path
import sys,bpy,struct,zlib
import numpy as np
sys.path.insert(0,str(Path(__file__).resolve().parent))
from export_yard_groom import ROOT,SCENE,values
from export_glove_stage import STAGE
def mesh():
    raw=(ROOT/'cast.orra').read_bytes()
    if raw[:4]==b'ORZ1':raw=zlib.decompress(raw[8:])
    offset=8
    for _ in range(struct.unpack_from('<I',raw,4)[0]):
        name,part,n,flags=struct.unpack_from('<32s16sII',raw,offset)
        offset+=56
        if name.rstrip(b'\0')==b'nell' and part.rstrip(b'\0')==b'body':
            pts=np.frombuffer(raw,'<f4',n*10,offset).reshape(n,10)
            tags=np.frombuffer(raw,'<u2',n//3,offset+40*n).repeat(3)
            return pts,tags
        offset+=40*n+(2*(n//3) if flags&1 else 0)+(8*n if flags&2 else 0)
    raise ValueError("Missing Nell body")

def export():
    take=Path(bpy.data.filepath).stem
    frames,suffix={
        'Nell-Night-Listening':(range(97,289),''),
        'Nell-Night-Turn':(range(129,237),'_turn'),
        'Nell-Night-Glove':(range(1,169),'_glove'),
    }[take]
    glove=take=='Nell-Night-Glove'
    assert SCENE.render.fps/SCENE.render.fps_base==24.
    if glove:
        assert (SCENE.frame_start,SCENE.frame_end)==(1,168)
        # Unrelated groom and skin evaluation dominates the study. Keep the
        # armature and all drivers live. The source scene is never saved.
        for ob in SCENE.objects:
            if ob.type in ('MESH','CURVE','CURVES') and not ob.name.startswith('body · '):
                ob.hide_viewport=True
    points,tags=mesh()
    sections=[]
    materials={2:'Jacquard',3:'Wine silk',4:'Cotton lawn',6:'Kid leather',7:'Patinated brass',8:'Moonstone'}
    assert set(tags & 255)==materials.keys()
    for k,material in materials.items():
        ob=SCENE.objects['body · '+material]
        loops=values(ob.data.loops,'vertex_index',dtype='i')
        cast=points[(tags & 255)==k,:3]
        assert len(cast)==len(loops) and len(np.unique(loops))==len(ob.data.vertices)
        rest=np.empty((len(ob.data.vertices),3),dtype='f')
        rest[loops]=cast
        assert np.array_equal(rest[loops],cast),material
        ids=np.arange(len(rest)) if glove else np.flatnonzero(rest[:,2]>=117)
        if len(ids):
            sections.append((ob,rest[ids],ids))
    bind,first,index=np.unique(np.concatenate([q for _,q,_ in sections]),axis=0,return_index=True,return_inverse=True)
    index=index.ravel()
    if glove:
        # Keep the original collar and placket addresses stable across all
        # takes. Glove also sees the belt and lower bodice behind the hand.
        order=np.argsort(bind[:,2]<117,kind='stable')
        bind,first,index=bind[order],first[order],np.argsort(order)[index]
        assert len(bind)==51557 and np.count_nonzero(bind[:,2]>=117)==40653
    else:
        assert len(bind)==40653
    output=bytearray(struct.pack('<4siii',b'NY01',len(bind),frames.start,len(frames)))
    output+=bind.astype('<f4').tobytes()
    peak=0.
    for frame in frames:
        SCENE.frame_set(frame)
        graph=bpy.context.evaluated_depsgraph_get()
        posed=[]
        for ob,rest,ids in sections:
            sample=ob.evaluated_get(graph)
            assert len(sample.data.vertices)==len(ob.data.vertices)
            m=100.*STAGE@np.asarray(sample.matrix_world)[:3]
            vertices=values(sample.data.vertices,'co',3)[ids]
            posed.append(vertices@m[:,:3].T+m[:,3])
        xyz=np.concatenate(posed)
        delta=np.rint((xyz[first]-bind)*1000)
        assert abs(delta).max()<32767 and np.isfinite(xyz).all()
        err=np.linalg.norm(xyz-(bind+.001*delta)[index],axis=1).max()
        assert err<.005,err
        peak=max(peak,err)
        if frame==frames.start or frame%24==0:
            print('YOKE',frame,len(bind),'weld residual mm',err*10,flush=True)
        output+=delta.astype('<i2').tobytes()
    dst=ROOT/f'nell_yoke{suffix}.orra'
    if '--check' in sys.argv:
        raw=dst.read_bytes()
        assert struct.unpack_from('<i',raw)[0]==len(output) and zlib.decompress(raw[4:])==output
    else:
        dst.write_bytes(struct.pack('<i',len(output))+zlib.compress(output,4))
    print(dst.name,len(output),'raw bytes, peak error mm',peak*10,flush=True)

if __name__=='__main__':
    export()
