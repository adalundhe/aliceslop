"""Cross-check the retained Metal vertex data for both sampling schedules."""
from Register import *
from Substeps import *
import struct
def iterate(folder):
    frames=list(map(int,(folder/'Frames.txt').read_text().split()))
    with (folder/'Sites.bin').open('rb')as src:
        for f in frames:
            blocks=[]
            for group in [8,*range(8)]:
                hdr=src.read(12)
                need(len(hdr)==12,'Missing sites header')
                t,m,n=struct.unpack('<III',hdr)
                need(t==f and m==group and 0<n<=1024*1024,'Wrong group')
                blob=src.read(n*24)
                need(len(blob)==n*24,'Missing sites')
                blocks.append((n,sha256(blob).hexdigest()))
            yield f,blocks
        need(not src.read(1),'Unexpected position data')
def write():
    check(w,'Inputs.sha256')
    for root in (a/'RunA',b/'RunB'):check(root,'Results.sha256')
    out=w/'Ticks'
    check(out,'Results.sha256')
    x=measure(out,u);print_report(x)
    preserve(out/'Report.json',json.dumps(x,indent=1,allow_nan=False)+'\n')
    old=dict(iterate(a/'RunA')); later=dict(iterate(b/'RunB')); repeats=sorted(set(old)&set(later))
    need(len(repeats)==52,'Wrong duplicate count')
    for t in repeats:need(old[t]==later[t],'Prior differs')
    ref={**old,**later}
    need(len(ref)==840,'Wrong controls')
    odd=0;even=0;changed=[]
    view=[]
    for f,blocks in iterate(out):
        if f%2:
            odd+=sum(k for k,_ in blocks)
            if blocks!=ref[f//2]:changed.append(f)
        else:
            even+=sum(k for k,_ in blocks)
        view.append(sha256(str(blocks).encode('ascii')).hexdigest())
    need(len(view)==1680,'Output missing a time sample')
    print('Even',even,'odd',odd,'site pair differences',len(changed))
    hashes={k:digest(out/('crouch-pace.'+k))for k in ('body','eyes','palette','stamps','perception','events')}
    result=dict(originalOverlapFrames=len(repeats),repeated=sum(sum(k for k,_ in ref[t])for t in repeats),
       oddControls=odd,evenSamples=even,differentOddTicks=changed,
       poseHashes=view,actorRecords=hashes,instrument=digest(w/'Inputs.sha256'),
       result=digest(out/'Results.sha256'),source=(h/'Build.id').read_text().strip())
    preserve(out/'Metal.json',json.dumps(result,indent=1)+'\n')
    need(not changed and not x['filmDifferences'],'Cadence changed final positions')
if __name__=='__main__':write()
