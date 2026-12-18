"""Run on the saved standing take. Check the actual surfaces and repeat point."""
from pathlib import Path
import sys,bpy
import numpy as np
sys.path.insert(0,str(Path(__file__).parent))
from check_nell_load import pupil_miss
s=bpy.context.scene
b=s.objects['Nell · Performance']
f=s.objects['Nell | Face controls']
r=s.objects['Nell · Recovery record']
assert (s.frame_start,s.frame_end)==(1,289)
soles=['leg'+side+' · Kid leather' for side in 'LR']
sample=soles+['head · Complexion','head · Vermilion','body · Jacquard','armR · Skin',
              'armL · Skin','skirt · Jacquard','sword · Patinated brass','head · Chestnut']
def mesh(name,graph):
    ob=s.objects[name].evaluated_get(graph)
    v=np.empty((len(ob.data.vertices),3),dtype='f')
    ob.data.vertices.foreach_get('co',v.ravel())
    m=np.array(ob.matrix_world)
    return (v@m[:3,:3].T+m[:3,3])*1000.

floor=[]
gaze=[]
load=[]
for fr in range(1,290):
    s.frame_set(fr)
    graph=bpy.context.evaluated_depsgraph_get()
    if max(f['Blink.L'],f['Blink.R'])<.01:gaze.append((pupil_miss(),fr))
    load.append([r[k] for k in ('Tension','End resistance','Recovery drive','Expansion')])
    zm=[]
    for name,side in zip(soles,'LR'):
        v=mesh(name,graph)
        pb=b.pose.bones['boot.'+side]
        forward=np.array(pb.tail-pb.head)
        forward[2]=0.
        x=(v-np.array(pb.head)*1000)@(forward/np.linalg.norm(forward))
        zm.extend([v[x<0,2].min(),v[x>94.,2].min()])
    floor.append(zm)
    if fr==97:start={name:mesh(name,graph) for name in sample}
    if fr==289:
        drift={name:float(np.linalg.norm(mesh(name,graph)-start[name],axis=1).max()) for name in sample}
        print('Loop surface gap mm',drift)
        assert max(drift.values())<.02
floor=np.array(floor)
print('Soles L heel, L ball, R heel, R ball relative to tile z in mm',
      (floor.min(axis=0)+.30).round(3),(floor.max(axis=0)+.30).round(3))
print('Worst visual-axis error, mm / frame',max(gaze))
print('Tension, resistance, residual drive, expansion')
for fr in [1,24,48,72,97,132,192,224,289]:print(fr,np.round(load[fr-1],4))
assert np.max(abs(floor+.30))<.5
assert np.ptp(floor,axis=0).max()<.25
assert max(gaze)[0]<1.
assert np.max(np.abs(np.subtract(load[96],load[-1])))<1.e-5
assert load[47][2]>load[47][0] and load[96][2]==0.
print('Standing checks passed')
