"""Independent A/B readback from the two compiled plate readers.

The old and new readers receive identical centre positions and seeds.
A coverage or lighting field is not a member of either material signal.
"""
import argparse,hashlib,json,os,subprocess,sys
from pathlib import Path
here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'source'))
from Registry import book,digest,input_spec,require,verify


def prep(stage,combined):
    reader=stage/'Check'/'Plate'
    require(reader.is_file(),'Require built reader '+str(reader))
    source=json.loads((stage/'Sources.json').read_text())
    require(all(digest(stage/key)==v for key,v in source.items()),'Drifted source '+str(stage))
    require((stage/'Binding').read_text().split()==[digest(stage/'Sources.json'),digest(stage/'orraSection.bundle')],
            'Rebuilt plug-in with changed source')
    require(digest(stage/'Check'/'Plate.cpp')==(digest(stage/'Plate.cpp') if combined else json.loads((here.parent/'source/Parentage.json').read_text())['Plate.cpp']),
            'Stale reader')
    require(digest(stage/'Profiles.json')==digest(here.parent/'source/Profiles.json'),'Different registration')
    require(('Smut.hpp' in source)==combined and ('Organic.hpp' in source)==combined,'Wrong branch')
    return dict(reader=digest(reader),sampler=digest(stage/'orraSection.bundle'),source=digest(stage/'Sources.json'))


def field(stage,cmd,xy):
    read=subprocess.run([str(stage/'Check'/'Plate'),'--read'],input=cmd,text=True,capture_output=True,check=True)
    points={}
    for line in read.stdout.splitlines():
        i,j,a,b,c=map(int,line.split())
        require(all(0<=x<=65535 for x in [a,b,c]) and (i,j) not in points,'Invalid field output')
        points[i,j]=a,b,c
    require(list(points)==xy,'Wrong sample addresses')
    return points


def run(a,b,out):
    require(os.environ.get('ORRA_JOB_FD'),'Use the project job lock')
    verify()
    results=dict(old=prep(a,False),new=prep(b,True),stocks={})
    for name,row in book().items():
        slot=row['stockId']
        altered=slot in (12,15,18,28,29,31)
        dims,seed=input_spec(row,1)
        summary=[]
        for side in [2048,4096]:
            # Include lower left, upper right and opposite sides of wrap.
            xy=sorted({(i,j) for i in [0,side//2,side-1] for j in [0,side//2,side-1]} |
                      {((i*307+829)%side,(i*163+i*i*17+141)%side) for i in range(695)})
            cmd=' '.join(map(str,[slot,side,len(xy),seed,*dims]))+'\n'+''.join('%d %d\n'%p for p in xy)
            left=field(a,cmd,xy)
            right=field(b,cmd,xy)
            diff=[[abs(left[p][k]-right[p][k]) for p in xy] for k in range(3)]
            changed=[sum(d>0 for d in channel) for channel in diff]
            if altered:require(min(changed)>0,'Lost material change in one or more channels '+name)
            else:require(max(changed)==0,'Addition leaked onto '+name)
            summary.append(dict(side=side,n=len(xy),command=hashlib.sha256(cmd.encode()).hexdigest(),
                                changed=changed,peak=[max(c) for c in diff],
                                mean=[sum(c)/len(c) for c in diff]))
        results['stocks'][name]=dict(uuid=row['uuid'],slot=slot,active=altered,readback=summary)
        if altered or slot==17:print(name,*(k['changed'] for k in summary),flush=True)
    require(len(results['stocks'])==23 and sum(r['active'] for r in results['stocks'].values())==6,
            'Omitted material')
    with out.open('x') as report:json.dump(results,report,indent=2,allow_nan=False)
    print('Before Maya ramps. Six changed, 17 unchanged including JointSand. Record',digest(out))
if __name__=='__main__':
    p=argparse.ArgumentParser()
    for field_name in ('a','b','out'):p.add_argument(field_name,type=lambda x:Path(x).resolve())
    run(**vars(p.parse_args()))
