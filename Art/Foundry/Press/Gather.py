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
def transmitted(record):
    if 'layerUuid' in record:
        return record['placementRules']['profile'].get('solidTransmission')

def cortex(record):
    return (record.get('placementRules') or {}).get('film')

def socket(n,attr):
    # MtoA converts its plug names to Maya spelling.
    plugs=[a for a in c.listAttr(n) if a.replace('_','').lower()==attr.lower()]
    if len(plugs)!=1: raise ValueError((n,attr,plugs))
    return n+'.'+plugs[0]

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
    filmOptics=transmitted(record)
    if filmOptics:
        if (record['liquid'] or not c.isConnected(n+'Body.outColor',n+'.transmissionColor')
           or abs(links['transmission']-filmOptics['amount'])>1.e-6
           or abs(links['transmissionDepth']*10.-filmOptics['referenceMm'])>1.e-5):
            raise ValueError('Lost graph for solid transmission '+n)
    perforated=record.get('coverageMode')=='cutout'
    if perforated:
        for a,b in [('Occupied.outColor','.opacity'),('Occupied.outColorR','Read.input1Z')]:
            if not c.isConnected(n+a,n+b):raise ValueError('Lost graph '+n+a+' to '+n+b)
        if c.getAttr(n+'CouponShape.aiOpaque'):raise ValueError('Opaque voids')
        links['coveragePlug']=n+'Occupied.outColorR'
    film=cortex(record)
    if film:
        shaft=n+'CortexDepth.output'
        dest=socket(n,'thinFilmThickness')
        if not c.isConnected(shaft,dest,ignoreUnitConversion=True):
            raise ValueError('Lost graph '+dest)
        ior=socket(n,'thinFilmIOR')
        if abs(c.getAttr(ior)-film['ior'])>1.e-6 or film['underIor']!=record['ior']:
            raise ValueError('Film over the wrong medium')
        links.update(filmThickness=shaft,filmIOR=c.getAttr(ior))
    pins=('input2X','input2Y','input2Z')
    for p in pins if perforated else pins+('input1Z',):
        if c.getAttr(n+'Read.'+p)!=1.: raise ValueError(n+' '+p)
    return n,links

def issue(rows,f,factory):
    c.file(new=True,force=True)
    c.currentUnit(linear='cm')
    for i,record in enumerate(rows):
        master.material(i,record,graph_type=factory)
        optic=transmitted(record)
        if optic:
            n='Material'+record['key']
            c.connectAttr(n+'Body.outColor',n+'.transmissionColor')
            c.setAttr(n+'.transmission',optic['amount'])
            c.setAttr(n+'.transmissionDepth',optic['referenceMm']*.1)
        if record.get('coverageMode')=='cutout':
            n='Material'+record['key']
            c.connectAttr(n+'Occupied.outColor',n+'.opacity')
            c.connectAttr(n+'Occupied.outColorR',n+'Read.input1Z')
            c.setAttr(n+'CouponShape.aiOpaque',False)
        if cortex(record):
            c.connectAttr(n+'CortexDepth.output',socket(n,'thinFilmThickness'))
            c.setAttr(socket(n,'thinFilmIOR'),cortex(record)['ior'])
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
    masks={}
    for row in rows:
        key=row['key']
        n,entry=verified_record(row)
        records.append(dict(row,maya=entry))
        if only and key not in only: continue
        rgb=read(entry['pigment'],grid,side)
        maps=read(entry['parameters'],grid,side)
        partial=row.get('coverageMode')=='cutout'
        alpha=maps[:,:,2]
        if partial:
            mask=alpha>.5
            if not (np.min(alpha)<1/255 and np.max(alpha)>254/255 and .015<np.mean(mask)<.994):
                raise ValueError((key,'Unresolved opening',np.min(alpha),np.max(alpha),np.mean(mask)))
            if not all(np.ptp(q[mask])>.0001 for q in (rgb.mean(axis=2),maps[:,:,0],maps[:,:,1])):
                raise ValueError((key,'Missing occupied detail'))
        if (np.max(rgb)>1.00001 or np.min(rgb)<-1e-6 or np.min(maps)<-1e-6 or np.max(maps)>1.00001
            or (not partial and not np.all(alpha==1.)) or np.min(maps[:,:,1])<row['low']-1e-5 or np.max(maps[:,:,1])>row['high']+1e-5):
            raise RuntimeError((key,'chart outside range',rgb.min(),rgb.max(),maps.min(),maps.max(),maps[:,:,2].min()))
        for i,ch in enumerate((rgb,maps[:,:,0],maps[:,:,1])):
            sign=sha256(ch.tobytes()).hexdigest()
            if sign in seen[i] or np.ptp(ch)<.0001:raise RuntimeError((key,i,'constant or repeated field'))
            seen[i].add(sign)
        if row.get('placementRules',{}).get('opposite'):
            component=row['componentUuid']
            if component in masks and not np.array_equal(alpha,masks[component]):
                raise ValueError('Unregistered opposite face '+key)
            masks[component]=alpha.copy()
        if row['process'] in ('study_skin_plate','study_skin_bed'):
            comp=row['componentUuid']
            if row['process']=='study_skin_bed':masks[comp]=alpha.copy()
            elif not only:
                lower=masks.pop(comp)
                if np.any(lower>alpha+.0002) or np.mean(alpha-lower)<.025:
                    raise ValueError('Unregistered nail join '+key)
        if row['process'].startswith('vane_'):
            shape=row['placementRules']
            slot=shape['member']
            if slot in masks and not np.array_equal(alpha,masks[slot]):
                raise ValueError('Unregistered reverse '+key)
            masks[slot]=alpha.copy()
        if mode=='review' and not only:
            baseline=np.load(root/('author'+str(side))/(key+'.npz'))
            if not np.array_equal(baseline['colour'],rgb) or not np.array_equal(baseline['parameters'],maps):raise RuntimeError('Repeat '+n)
        f=subdir/(key+'.npz')
        np.savez(f,colour=rgb,parameters=maps,depth=entry['depthCm'],size=(entry['widthCm'],entry['heightCm']))
        chain=sha256(rgb.tobytes()+maps.tobytes()).hexdigest()
        limits=np.percentile(np.dstack((rgb@np.array([.2126,.7152,.0722]),maps[:,:,:2])),[0,1,50,99,100],axis=(0,1))
        results.append(dict(uuid=row['uuid'],key=key,digest=chain,quantiles=limits.tolist()))
        if partial:
            results[-1].update(area=float(np.mean(alpha)),bare=int(np.sum(alpha<1/255)),
                               full=int(np.sum(alpha>254/255)),coverageDigest=sha256(alpha.tobytes()).hexdigest())
        print(key, np.round(limits[3]-limits[1],4),flush=True)
    n='Material'+rows[0]['key']
    denials=[('Finish.outColorR','.specularRoughness'),('Body.outColor','.baseColor'),('FieldSection.outColorR','Read.input1X')]
    if rows[0].get('coverageMode')=='cutout':
        denials.extend([('Occupied.outColor','.opacity'),('Occupied.outColorR','Read.input1Z')])
    for a,b in denials:
        c.disconnectAttr(n+a,n+b)
        try:verified_record(rows[0])
        except ValueError as e:
            if 'Lost graph' not in str(e):raise
        else:raise ValueError('Broken '+b+' was accepted')
        c.connectAttr(n+a,n+b)
        verified_record(rows[0]);verified_record(rows[-1])
    extra=0
    for row in rows:
        if transmitted(row):
            n='Material'+row['key']
            attr=n+'.transmissionColor'
            c.disconnectAttr(n+'Body.outColor',attr)
            try:verified_record(row)
            except ValueError as e:
                if 'Lost graph for solid transmission' not in str(e):raise
            else:raise ValueError('Unregistered solid accepted')
            c.connectAttr(n+'Body.outColor',attr)
            verified_record(row)
            extra+=1
        if not cortex(row):continue
        n='Material'+row['key']
        dest=socket(n,'thinFilmThickness')
        driver=c.connectionInfo(dest,sourceFromDestination=True)
        c.disconnectAttr(driver,dest)
        try:verified_record(row)
        except ValueError as e:
            if 'Lost graph' not in str(e):raise
        else:raise ValueError('Missing cortex accepted')
        c.connectAttr(driver,dest)
        verified_record(row)
        extra+=1
    c.file(new=True,force=True)
    reg=src.with_suffix('.json')
    if mode=='author':reg.write_text(json.dumps(records,ensure_ascii=False,indent=1)+'\n')
    elif records!=json.loads(reg.read_text()):raise RuntimeError('Record drift')
    if mode=='confirm':
        receipt=json.loads(src.with_suffix('.check.json').read_text())
        if receipt!=dict(versions=versions,side=side,book=book,scene=digest,negativeChecks=len(denials)+extra,outputs=results):
            raise RuntimeError("Reopened registration or output changed")
    (subdir/'Checked.json').write_text(json.dumps(dict(versions=versions,side=side,book=book,scene=digest,
                                              negativeChecks=len(denials)+extra,outputs=results),indent=1)+'\n')
    print(book,mode,len(results),'reopened and tested, missing channels rejected',round(time.monotonic()-t,2),flush=True)

if __name__=='__main__':
    try:
        attempt()
    finally:
        standalone.uninitialize()
    print('MAYA_BOOK_COMPLETE',mode,book,side,flush=True)
