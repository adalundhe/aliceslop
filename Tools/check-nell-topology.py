#!/usr/bin/env python3
"""Check visible Yard head connectivity and full Listening pose dumps.

    python3 Tools/check-nell-topology.py --self-test
    python3 Tools/check-nell-topology.py listening strands
    python3 Tools/check-nell-topology.py listening --partial --positions

Generate Saved/NellTopology with Art/check_yard_topology.py first. Checks
use only the standard library. No camera fit or rigid alignment is applied.
A partial run checks only available marks and cannot certify a whole take.
"""
import argparse
from array import array
from collections import defaultdict
import json
import math
from pathlib import Path
import re
import struct
import sys
import zlib

SAVED=Path(__file__).resolve().parents[1]/'AliceSlop'/'Saved'
REF=SAVED/'NellTopology'
LENGTH={'listening':720,'strands':300}
MAT=re.compile(r'YARD_MATERIAL (\d+) head (\d+) (\S+) (\d+) (\d+) (-?\d+)')
TOPO=re.compile(r'YARD_TOPOLOGY (\d+) (\d+) (\d+) (\d+) (\d+)')
LOOK=re.compile(r'YARD_LOOK (\d+) (\S+) (\S+)')


def require(ok,message):
    if not ok:
        raise ValueError(message)


def load(path):
    materials,topo,clock=defaultdict(dict),defaultdict(dict),{}
    with path.open(errors='replace') as f:
        for line in f:
            if m:=MAT.search(line):
                frame,slot,material,n,indices,_=m.groups()
                materials[int(frame)][int(slot)]=(int(n),int(indices),material)
            elif m:=TOPO.search(line):
                frame,slot,n,indices,crc=map(int,m.groups())
                topo[frame][slot]=(n,indices,crc)
            elif m:=LOOK.search(line):
                clock[int(m[1])]=float(m[2]),float(m[3])
    return materials,topo,clock


def verify(sections,curves,materials,topo):
    # Mesh slots 4 and 7 keep unreferenced vertices to preserve source IDs.
    # The remapped moving triangles have their own order in section 8.
    tongue=[s for s,(n,_,_) in materials.items() if n==sections['tongue']['vertices']]
    require(len(tongue)==1,f'expected one visible Nell tongue, found slots {tongue}')
    for key,record in sections.items():
        slot=tongue[0] if key=='tongue' else int(key)
        label=f"slot {slot} {record['name']}"
        want=tuple(record[k] for k in ('vertices','indices','crc'))
        require(slot in materials,f'{label} is hidden or missing')
        got=materials[slot]
        require(got[:2]==want[:2] and got[2]!='missing',f'{label}: {got} vs {want[:2]}')
        require(topo.get(slot)==want,f'{label}: vertices, indices, CRC {topo.get(slot)} vs {want}')
    # A triangular tube has three vertices per ring and 18 indices per
    # interval. The residual counts open paths regardless of subdivision.
    paths=0
    for slot,(n,indices,mat) in materials.items():
        if slot<=8 or slot==tongue[0]:continue
        require(n%3==indices%18==0 and 0<indices<6*n and mat!='missing',
                f'bad fibre section {slot}: {n}, {indices}, {mat}')
        paths+=n//3-indices//18
    require(paths==curves,f'visible hair paths {paths} vs {curves} in Blender')
    return tongue[0]


def unpack(path,kind,n):
    result=array(kind)
    result.frombytes(path.read_bytes())
    if sys.byteorder!='little':result.byteswap()
    require(result.itemsize==4 and len(result)==n,f'{path}: {len(result)} vs {n} values')
    return result


def distance(source,posed):
    rows=[10.*math.dist(a,b) for a,b in zip(zip(*[iter(source)]*3),zip(*[iter(posed)]*3))]
    require(all(map(math.isfinite,rows)),'non-finite vertex residual')
    return rows


def compare(ref,source_dir,slot,clock,partial):
    rows=defaultdict(list)
    ids={k:unpack(REF/(k+'.ids'),'I',r['vertices']) for k,r in ref['regions'].items() if r['slot']!=4}
    for f,source in ref['frames'].items():
        k=int(f)
        if partial and k>max(clock,default=-1):continue
        frame,weight=clock.get(k,(-1,0))
        require(abs(frame-source)<.003 and weight>=.99999,
                f'Listening f{k}: expected source {source}, got {frame} at weight {weight}')
        for key in ('0','1','2','3','tongue'):
            n=ref['sections'][key]['vertices']
            target=slot if key=='tongue' else key
            residual=distance(unpack(REF/f'face{k}_{key}.bin','f',3*n),
                              unpack(source_dir/f'face{k}_{target}.bin','f',3*n))
            subsets={name:indices for name,indices in ids.items()
                     if str(ref['regions'][name]['slot'])==key}
            if key in ('tongue','2','3'):subsets[ref['sections'][key]['name']]=range(n)
            for label,subset in subsets.items():
                v=max(subset,key=residual.__getitem__)
                d=sorted(residual[i] for i in subset)
                rows[label].append((d[-1],k,v,d[int(.99*len(d))],math.sqrt(sum(e*e for e in d)/len(d))))
    require(rows,'no posed frames were available')
    failed=[]
    for label,measurements in rows.items():
        peak,k,v,_,_=max(measurements)
        p99=max(m[3] for m in measurements)
        rms=max(m[4] for m in measurements)
        print(f'  {label:22} {len(measurements)} poses   worst RMS {rms:.5f}  p99 {p99:.5f}  max {peak:.5f} mm f{k} v{v}')
        # Preserve tight checks on exact frames and allow small nonlinearity
        # between 24 Hz Blender keys at fractional 60 Hz samples.
        for d,k,v,_,_ in measurements:
            limit=.1 if float(ref['frames'][str(k)]).is_integer() else .35
            if d>limit:failed.append(f'{label} f{k} v{v} {d:.4f} > {limit} mm')
    require(not failed,'posed surface divergence: '+', '.join(failed))


def check_orbit(rows, partial=False):
    # Recorded skin stays at full weight for 192 Blender frames. Ignore
    # preroll and the later blend into the independent live performance.
    require(len(rows)>44 and (partial or len(rows)==44+480), 'missing lower-lid readbacks')
    values=[]
    sites=rows[0][1]
    for frame,(stamp,count,active,weight,drift) in enumerate(rows[44:]):
        require(abs(stamp-min(288.,97.+.4*frame))<.001, f'orbit clock f{frame}')
        require(count==sites and 0<active<count and .05*active<=weight<=count,
                f'inactive or unbounded lower-lid field f{frame}')
        require(drift<=1.e-6, f'overwritten crease or weather coordinates f{frame}')
        values.append(weight)
    if len(values)>=480:
        require(max(values)-min(values)>.01, 'frozen lower-lid field')
    return len(values),min(values),max(values)


def orbit_readback(path, partial=False):
    with path.open(errors='replace') as stream:
        rows=[tuple(map(float,line.split('YARD_ORBIT ')[1].split()))
              for line in stream if 'YARD_ORBIT ' in line]
    n,lo,hi=check_orbit(rows,partial)
    print(f'  Lower lid, {n} posed readbacks, summed concavity {lo:.2f} to {hi:.2f}')


def audit(take,args,ref):
    path=SAVED/('NellYard'+take.title()+'.log')
    mats,topo,clock=load(path)
    length=LENGTH[take]
    frames=set(range(0,length,60))|{k for k in (299,419,719) if k<length}
    require(topo,f'No YARD_TOPOLOGY telemetry found in {path}')
    if args.partial:
        frames={f for f in frames if f<=max(topo)}
    require(frames==set(topo)==set(mats),f'incomplete or unexpected samples: wanted {sorted(frames)}, '
            f'got CRC {sorted(topo)} and materials {sorted(mats)}')
    curves=sum(obj.get('curves',0) for obj in ref['objects'].values() if not obj['hidden'])
    slots=set()
    for f in sorted(frames):
        try:slots.add(verify(ref['sections'],curves,mats[f],topo[f]))
        except ValueError as exc:raise ValueError(f'{take} f{f}: {exc}') from exc
    require(len(slots)==1,f'tongue slot changed: {slots}')
    print(f'{take}: {len(frames)} visible topology samples, {len(ref["sections"])} section CRCs per sample, '
          f'{curves} visible hair paths per sample')
    if take=='listening' and args.positions:
        compare(ref,args.dump_dir,slots.pop(),clock,args.partial)
    if take=='listening':
        orbit_readback(path,args.partial)


def self_test():
    crc=zlib.crc32(struct.pack('<3I',0,1,2))
    sections={key:dict(name=key,vertices=n,indices=3,crc=crc) for key,n in [('0',5),('tongue',4)]}
    mats={0:(5,3,'skin'),9:(9,36,'hair'),12:(4,3,'tongue')}
    topo={0:(5,3,crc),12:(4,3,crc)}
    require(verify(sections,1,mats,topo)==12,'fixture rejected')
    swapped=zlib.crc32(struct.pack('<3I',1,0,2))
    for bad,badcrc in ((mats,{**topo,0:(5,3,swapped)}),(mats,{}),({0:mats[0],9:mats[9]},topo),
                       ({**mats,9:(12,36,'hair')},topo),({**mats,0:(5,3,'missing')},topo)):
        try:verify(sections,1,bad,badcrc)
        except ValueError:continue
        raise ValueError('accepted broken topology fixture')
    require(distance([1,2,3,1,2,3],[1,2,3,1,2,4])==[0.,10.],'unit conversion')
    rows=[(min(288.,97.+.4*max(0,i)),100,30,12.+math.sin(i*.1),0.) for i in range(-44,480)]
    check_orbit(rows)
    for bad in (rows[:-1], [(*r[:3],12.,0.) for r in rows],
                [(*r[:4],.2) for r in rows], [(*r[:2],0,0.,0.) for r in rows]):
        try:check_orbit(bad)
        except ValueError:continue
        raise ValueError('accepted missing, frozen, overwritten or inactive eyelid readback')
    print('PASS: index order, hidden section, missing telemetry, material, hair path and position fixtures')


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('takes',nargs='*',metavar='listening|strands')
    p.add_argument('--partial',action='store_true')
    p.add_argument('--orbit-log',type=Path,help='Check final lower-lid and weather UVs without requiring Blender dumps')
    p.add_argument('--self-test',action='store_true')
    p.add_argument('--positions',action=argparse.BooleanOptionalAction,default=True)
    p.add_argument('--dump-dir',type=Path,default=SAVED/'OrraYardListening')
    args=p.parse_args()
    if args.orbit_log:
        orbit_readback(args.orbit_log,args.partial)
        if not args.takes:return 0
    if args.self_test:
        self_test()
        if not args.takes:return 0
    ref=json.loads((REF/'reference.json').read_text())
    require(ref['mode']=='RENDER','Expected the RENDER reference from Art/check_yard_topology.py')
    failed=False
    for take in args.takes or list(LENGTH):
        if take.lower() not in LENGTH:p.error(take+' must be listening or strands')
        try:audit(take.lower(),args,ref)
        except (OSError,ValueError) as exc:
            print('FAIL',exc,file=sys.stderr)
            failed=True
    if not failed:print('PARTIAL' if args.partial else 'PASS','topology checks')
    return int(failed)


if __name__=='__main__':
    sys.exit(main())
