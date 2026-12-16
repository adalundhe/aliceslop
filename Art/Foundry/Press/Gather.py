"""Build and independently reopen ordinary Maya documents with MtoA enabled."""
from pathlib import Path
from hashlib import sha256
import sys, os, json, re, time
if not os.environ.get('ORRA_JOB_FD'): raise RuntimeError('Use the project queue')
atlas=Path(__file__).resolve().parent.parent
source,out,book,mode,side,*only=sys.argv[1:]
side=int(side)
if side not in (64,96,128,160,192,256,384,512): raise ValueError(side)
if mode not in ('author','review','confirm') or (mode=='author' and only): raise ValueError(mode)
sys.path[:0]=[str(Path(source).resolve()/'Condensates'),str(atlas/'Provisions')]
import master
from Plant import Plant
from Stall import stock
from master import c,verify,sampling,read,standalone,np
def verified_record(record):
    n,links=verify(record)
    if c.nodeType(n)!='aiStandardSurface':raise TypeError(n)
    controls=record['settings']
    expected={'specularIOR':record['ior']}
    if record['liquid']:
        expected.update(transmission=controls['transmission'],transmissionDepth=controls['referenceDepthCm'])
    else:
        expected.update(coat=controls['coat'],specularAnisotropy=controls['anisotropy'],
                        subsurface=controls['subsurface'],subsurfaceScale=.1*controls['subsurfaceMm'])
    for k,v in expected.items():
        if abs(links[k]-v)>1.e-5:raise ValueError(n+'/'+k)
    for p in ('input2X','input2Y','input2Z','input1Z'):
        if c.getAttr(n+'Read.'+p)!=1.: raise ValueError(n+' '+p)
    return n,links

def issue(rows,f,factory):
    c.file(new=True,force=True)
    c.currentUnit(linear='cm')
    for i,record in enumerate(rows):
        master.material(i,record,graph_type=factory)
        verified_record(record)
    if f.exists():raise FileExistsError(f)
    c.file(rename=str(f));c.file(save=True,type='mayaAscii',force=False)
    c.file(new=True,force=True)

def attempt():
    c.loadPlugin('xgenToolkit',quiet=True)
    c.loadPlugin('mtoa',quiet=True)
    versions=dict(maya=c.about(version=True),mtoa=c.pluginInfo('mtoa',q=True,version=True))
    if str(versions['maya'])!='2027':raise RuntimeError(versions)
    print(versions,flush=True)
    root=Path(out).resolve()
    if not re.fullmatch(r'[A-Za-z0-9]+',book):raise RuntimeError(book)
    if (atlas/'Provisions'/(book+'.stock')).exists():
        rows=stock(atlas/'Provisions'/(book+'.stock')); factory=Plant
    elif (atlas/'Liquids'/(book+'.charge')).exists():
        sys.path.insert(0,str(atlas/'Liquids'))
        from Charge import Charge
        from Bottles import book as pour
        rows=pour(atlas/'Liquids'/(book+'.charge'));factory=Charge
    else:
        raise KeyError(book)
    if len(rows)<2:raise ValueError(book)
    if set(only)-set(r['key'] for r in rows):raise ValueError(only)
    if mode=='confirm':
        if only:raise ValueError("Confirm every registration")
        root.mkdir(exist_ok=True,parents=True)
        src=atlas/('Liquids' if factory is not Plant else 'Provisions')/(book+'.ma')
    else:
        src=root/(book+'.ma')
    if mode=='author':
        root.mkdir(exist_ok=True,parents=True)
        issue(rows,src,factory)
    t=time.monotonic()
    c.file(str(src),open=True,force=True,prompt=False)
    subdir=root/(mode+str(side)+(''.join(only)))
    subdir.mkdir()
    digest=sha256(src.read_bytes()).hexdigest()
    records=[];results=[];seen=[set() for _ in range(3)]
    grid=sampling(side)
    print(book,len(rows),'masters',digest,'reopened',len(c.ls(type='aiStandardSurface')),'surface nodes',flush=True)
    for row in rows:
        key=row['key']
        n,entry=verified_record(row)
        records.append(dict(row,maya=entry))
        if only and key not in only: continue
        rgb=read(entry['pigment'],grid,side)
        maps=read(entry['parameters'],grid,side)
        if (np.max(rgb)>1.00001 or np.min(rgb)<-1e-6 or np.min(maps)<-1e-6 or np.max(maps)>1.00001
            or not np.all(maps[:,:,2]==1.) or np.min(maps[:,:,1])<row['low']-1e-5 or np.max(maps[:,:,1])>row['high']+1e-5):
            raise RuntimeError((key,'chart outside range',rgb.min(),rgb.max(),maps.min(),maps.max(),maps[:,:,2].min()))
        for i,ch in enumerate((rgb,maps[:,:,0],maps[:,:,1])):
            sign=sha256(ch.tobytes()).hexdigest()
            if sign in seen[i] or np.ptp(ch)<.0001:raise RuntimeError((key,i,'constant or repeated field'))
            seen[i].add(sign)
        if mode=='review' and not only:
            baseline=np.load(root/('author'+str(side))/(key+'.npz'))
            if not np.array_equal(baseline['colour'],rgb) or not np.array_equal(baseline['parameters'],maps):raise RuntimeError('Repeat '+n)
        f=subdir/(key+'.npz')
        np.savez(f,colour=rgb,parameters=maps,depth=entry['depthCm'],size=(entry['widthCm'],entry['heightCm']))
        chain=sha256(rgb.tobytes()+maps.tobytes()).hexdigest()
        limits=np.percentile(np.dstack((rgb@np.array([.2126,.7152,.0722]),maps[:,:,:2])),[0,1,50,99,100],axis=(0,1))
        results.append(dict(uuid=row['uuid'],key=key,digest=chain,quantiles=limits.tolist()))
        print(key, np.round(limits[3]-limits[1],4),flush=True)
    n='Material'+rows[0]['key']
    for a,b in (('Finish.outColorR','.specularRoughness'),('Body.outColor','.baseColor'),('FieldSection.outColorR','Read.input1X')):
        c.disconnectAttr(n+a,n+b)
        try:verified_record(rows[0])
        except ValueError as e:
            if 'Lost graph' not in str(e):raise
        else:raise ValueError('Broken '+b+' was accepted')
        c.connectAttr(n+a,n+b)
        verified_record(rows[0]);verified_record(rows[-1])
    c.file(new=True,force=True)
    reg=src.with_suffix('.json')
    if mode=='author':reg.write_text(json.dumps(records,ensure_ascii=False,indent=1)+'\n')
    elif records!=json.loads(reg.read_text()):raise RuntimeError('Record drift')
    if mode=='confirm':
        receipt=json.loads(src.with_suffix('.check.json').read_text())
        if receipt!=dict(versions=versions,side=side,book=book,scene=digest,negativeChecks=3,outputs=results):
            raise RuntimeError("Reopened registration or output changed")
    (subdir/'Checked.json').write_text(json.dumps(dict(versions=versions,side=side,book=book,scene=digest,
                                              negativeChecks=3,outputs=results),indent=1)+'\n')
    print(book,mode,len(results),'reopened and tested, missing channels rejected',round(time.monotonic()-t,2),flush=True)

if __name__=='__main__':
    try:
        attempt()
    finally:
        standalone.uninitialize()
    print('MAYA_BOOK_COMPLETE',mode,book,side,flush=True)
