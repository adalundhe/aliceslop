"""Check all 23 unchanged registrations and the two revised sediment faces at two pitches."""
from pathlib import Path
import argparse,json,os,subprocess,sys
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent/'source'))
from Registry import digest,book,require,input_spec

def check(stage,want):
    files=json.loads((stage/'Sources.json').read_text())
    require(digest(stage/'Sources.json')==want,'Changed edition')
    require(all(digest(stage/key)==v for key,v in files.items()),'Header mismatch')
    require((stage/'Binding').read_text().split()==[want,digest(stage/'orraSection.bundle')],'Wrong build')
    require(digest(stage/'Check'/'Plate.cpp')==files['Plate.cpp'],'Wrong probe')

def query(stage,slot,dims,seed,side):
    points=[((i*1237+58)%side,(i*1373+i*i*3+103)%side) for i in range(509)]
    payload=' '.join(map(str,[slot,side,len(points),seed,*dims]))+'\n'
    payload+=''.join('%d %d\n'%pt for pt in points)
    proc=subprocess.run([str(stage/'Check'/'Plate'),'--read'],capture_output=True,input=payload,text=True,check=True)
    rows=[list(map(int,l.split())) for l in proc.stdout.splitlines()]
    require(points==[tuple(r[:2]) for r in rows] and all(len(r)==5 for r in rows),'Misplaced address')
    return [r[2:] for r in rows]

def main(prior,trial):
    require(os.environ.get('ORRA_JOB_FD'),'Use common job lock')
    check(prior,'9bec3e0ed055c2d8b1aa55237dd93b45b4cf949f3efb22f5a85a8b02a430d351')
    check(trial,'3978ad1dc1236142f11010943ff8db3097ff7fe878419c1e5ec9381b3fa2af97')
    changes={}
    same=0
    for key,row in book().items():
        slot=row['stockId']
        active=slot in (14,19)
        dims,seed=input_spec(row,1)
        for side in (2048,4096):
            a=query(prior,slot,dims,seed,side)
            b=query(trial,slot,dims,seed,side)
            if active:
                dirty=[sum(x[c]!=y[c] for x,y in zip(a,b)) for c in (0,1,2)]
                require(min(dirty)>len(a)//2,'Failed to replace a plate channel')
                changes[key,side]=dirty
            else:
                require(a==b,'Unrelated surface change '+key)
                same+=len(a)
    require(same==21*2*509 and len(changes)==4,'Unexpected edition composition')
    print('Unchanged',same,'paired control positions, changed',changes)

if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('a',type=Path)
    p.add_argument('b',type=Path)
    opt=p.parse_args()
    main(opt.a,opt.b)
