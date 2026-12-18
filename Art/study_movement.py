"""Extract timing from a CMU ASF skeleton and matching AMC capture.

In Blender, use -P Art/study_movement.py -- skeleton.asf take.amc rate [chart.svg]
For the XYZ skeletons used in Movement-Studies.md. No retargeting.
"""
from pathlib import Path
import sys
from math import radians
from mathutils import Euler
import numpy as np

def xyz(angles):
    return np.asarray(Euler(tuple(map(radians,angles)), 'XYZ').to_matrix(),float)

def load(asf,amc):
    setup, hierarchy = Path(asf).read_text().split(':hierarchy')
    assert 'order TX TY TZ RX RY RZ' in setup
    axes,channels,offsets,parents = {},{},{},{}
    for block in setup.split(':bonedata')[1].split('begin')[1:]:
        fields = {row[0]:row[1:] for row in map(str.split,block.splitlines()) if row}
        name=fields['name'][0]
        assert fields['axis'][3]=='XYZ'
        axes[name]=xyz(map(float,fields['axis'][:3]))
        offsets[name]=np.array(fields['direction'],float)*float(fields['length'][0])
        channels[name]=['rx ry rz'.split().index(c) for c in fields.get('dof',[])]
    for line in hierarchy.splitlines():
        row=line.split()
        if len(row)>1:
            for child in row[1:]:
                parents[child]=row[0]
    frames=[]
    raw=Path(amc).read_text()
    if ':DEGREES' not in raw or ':FULLY-SPECIFIED' not in raw:
        raise ValueError('Expected fully specified CMU motion in degrees')
    for line in raw.splitlines():
        row=line.split()
        if not row or row[0][0] in '#:': continue
        if row[0].isdigit():
            assert int(row[0])==len(frames)+1
            frames.append({})
        else:
            frames[-1][row[0]]=list(map(float,row[1:]))
    root=np.asarray([frame['root'] for frame in frames])
    pos={'root':root[:,:3]}
    rot={'root':np.array([xyz(a) for a in root[:,3:]])}
    # Compute the basis of each child in its parent and concatenate
    # rotations before measuring a heading. Never sum Euler channels.
    def solve(joint):
        if joint in rot:return
        parent=parents[joint]
        solve(parent)
        local=np.zeros((len(frames),3))
        if channels[joint]:
            local[:,channels[joint]]=np.array([f[joint] for f in frames])
        c=axes[joint]
        rot[joint]=rot[parent] @ c @ np.array([xyz(row) for row in local]) @ c.T
        pos[joint]=pos[parent]+rot[joint] @ offsets[joint]
    for joint in parents:solve(joint)
    return pos,rot,frames

def heading(rotation):
    return np.degrees(np.unwrap(np.arctan2(rotation[:,0,2],rotation[:,2,2])))

def smooth(signal,width):
    radius=width//2
    padded=np.pad(signal,(radius,radius),mode='edge')
    return np.convolve(padded,np.ones(2*radius+1)/(2*radius+1),mode='valid')

def chart(path,name,speeds,fps):
    """Stack the same speed scale to keep the order of the three peaks visible."""
    from html import escape
    xmax=len(speeds['head'])-1
    scale=max(np.max(abs(v)) for v in speeds.values())
    out=['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1000 506" width="1000" height="506">',
         '<rect width="1000" height="506" fill="#17191f"/>',
         '<g font-family="Helvetica, sans-serif" font-size="15" fill="#edebe4">',
         '<text x="30" y="43" font-size="25">When does each part turn fastest?</text>',
         f'<text x="966" y="41" text-anchor="end" fill="#b7bdc8">CMU   /   {escape(name)}   /   {fps:g} Hz</text>',
         '<text x="30" y="70" fill="#b7bdc8">Absolute turning speed in degrees per second. All three traces use the same scale.</text>']
    def x(i): return 215+743*i/xmax
    for tick in np.arange(0,xmax/fps,.25 if xmax/fps<4 else 2):
        u=x(tick*fps)
        out.append(f'<path d="M{u} 91 V420" stroke="#363940"/><text x="{u}" y="446" text-anchor="middle">{tick:g}</text>')
    for j,(key,label,color) in enumerate([('head','Head','#f1b689'),('thorax','Chest','#8cd5ca'),('root','Pelvis','#c9baec')]):
        v=abs(speeds[key])
        p=int(np.argmax(v))
        base=187+115*j
        y=base-84*v/scale
        points=' '.join(f'{x(i):.2f},{a:.2f}' for i,a in enumerate(y))
        out.extend([f'<text x="30" y="{base-57}" fill="{color}" font-size="21">{label}</text>',
                    f'<text x="30" y="{base-29}">{v[p]:.0f}°/s at {p/fps:.3f} s</text>',
                    f'<path d="M215 {base} H958" stroke="#555965"/>',
                    f'<polyline points="{points}" fill="none" stroke="{color}" stroke-width="2.5"/>',
                    f'<path d="M{x(p)} {y[p]} V420" stroke="{color}" stroke-dasharray="3 4" opacity=".55"/>',
                    f'<circle cx="{x(p)}" cy="{y[p]}" r="5" fill="{color}"/>'])
    out.append('<text x="30" y="483" fill="#b7bdc8">Seconds from the first motion sample   /   Centred smoothing over approximately 0.1 s</text></g></svg>')
    Path(path).write_text('\n'.join(out))

if __name__=='__main__':
    asf,amc,rate,*output=sys.argv[sys.argv.index('--')+1:]
    fps=float(rate)
    pos,rot,frames=load(asf,amc)
    print(Path(amc).stem,len(frames),'samples at',fps,'Hz')
    speeds={}
    for part in ('head','thorax','root'):
        h=smooth(heading(rot[part]),round(fps*.1))
        speeds[part]=np.gradient(h)*fps
        peak=int(np.argmax(np.abs(speeds[part])))
        print(f'{part:8} yaw range {np.ptp(h):.1f} deg, peak speed {speeds[part][peak]:.1f} deg/s at {peak/fps:.3f} s')
    if output: chart(output[0],Path(amc).stem[-5:],speeds,fps)
    for part in ('lclavicle','rclavicle','lhumerus','rhumerus','lradius','rradius','lhand','rhand','lfingers','rfingers','ltibia','rtibia'):
        span=np.ptp([frame[part] for frame in frames],axis=0)
        print(part,'local channel ranges in degrees',span.round(2))
