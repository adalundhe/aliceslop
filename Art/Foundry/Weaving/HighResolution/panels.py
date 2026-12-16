"""Saint Orra Foundry. Reserved Maya 2027 job for native keyed textile plates."""
import argparse, json, os, sys, time, traceback, uuid
from pathlib import Path
from hashlib import sha256
from controls import atomic, geometry, pin, record, require, stamp, verify, specification, reject_edits
import spindle, articles

def receipt_entry(expected,result,plate):
    # The command echoes the requested resolution. It must agree and must
    # never be allowed to replace provenance, measurements or registration.
    require(set(result).intersection(expected)=={'side'} and 'digest' not in result,
            'Missing side or unexpected native metadata collision')
    require(result['complete'] is True and result['side']==expected['side'] and
            result['samples']==expected['side']**2,'Wrong native plate dimensions')
    require(result['strands']==expected['geometry']['curves'],'Partial native drawing')
    return {**expected,**result,'digest':stamp(plate)}

def select(src,specs):
    seen=set()
    for spec in specs:
        book,*names=spec.split(':')
        require(book in spindle.BOOKS,'Unknown book '+book)
        table=json.loads((src/(book+'.json')).read_text())
        raw=loom.load(src/(book+'.loom'))
        require(len(table)==len(raw),'Wrong material count')
        require(len(set(names))==len(names) and set(names)<={r['key']for r in table},'Invalid selection '+spec)
        for r,row in zip(table,raw):
            key=r['key']
            if names and key not in names:continue
            require(all(r[k]==v for k,v in row.items()),'Changed registered recipe '+key)
            require(str(uuid.uuid5(spindle.FAMILY,book+'/'+key))==r['uuid'],'UID drift '+key)
            require(r['uuid'] not in seen,'Repeated stock '+key)
            seen.add(r['uuid'])
            yield book,r

def source_scene(args,src,work,book,r,panel):
    if args.draw:
        path=args.draw.resolve()/(panel['key']+'.ma')
        require(path.is_file(),'Missing drawing '+str(path))
        return path
    path=work/'Drawing.ma'
    if not path.exists():
        c.file(new=True,force=True)
        c.file(str(src/(book+'.ma')),open=True,force=True,prompt=False)
        count=spindle.bind(r)
        articles.bind(c,panel)
        pending=work/'Drawing.writing.ma'
        c.file(rename=str(pending));c.file(save=True,type='mayaAscii',force=True)
        c.file(new=True,force=True)
        os.replace(pending,path)
        print('Authored',r['key'],count,flush=True)
    return path

def rejection_tests(r,params,work,panel):
    rejected=work/'negative'
    rejected.mkdir(exist_ok=True)
    pin(rejected/'Service.txt',articles.wire(panel))
    changed=list(params)
    changed[2]=str(rejected)
    changed[-1]=1 # One row at most if the native guard were missing.
    n='Yarn'+r['key']
    t=c.listConnections(n+'Drawing.strand[0]',s=True,d=False)[0]
    reject_edits(c,c.orraWorkedCloth,t,changed)
    ahead=n+'Service.strokes[0]'
    t=c.listConnections(ahead,s=True,d=False)[0]
    size=c.getAttr(t+'.breadthCm')
    try:
        c.setAttr(t+'.breadthCm',size+.021)
        try:c.orraWorkedCloth(*changed)
        except RuntimeError:print('Rejected changed stitch width',r['key'],flush=True)
        else:raise AssertionError('Native command ignored service controls')
    finally:c.setAttr(t+'.breadthCm',size)
    c.disconnectAttr(t+'.message',ahead)
    try:articles.recover(c,spindle.api,panel)
    except ValueError:print('Rejected detached service line',panel['key'],flush=True)
    else:raise AssertionError('Ignored missing repair path')
    c.connectAttr(t+'.message',ahead)
    require(articles.wire(articles.recover(c,spindle.api,panel))==articles.wire(panel),'Restoration mismatch')
    spindle.probe(r)

def publish(candidate,dest,receipt,entry,expected):
    verify(candidate,entry,expected)
    if dest.exists():
        require(os.path.samefile(candidate,dest),'Unreceipted output '+str(dest))
    else:
        os.link(candidate,dest)
    atomic(receipt,record(entry))
    verify(dest,entry,expected)
    # The hard link retains the verified bytes. Drop the temporary name.
    candidate.unlink()

def run(args,start):
    src=args.src.resolve()
    dest=args.dest.resolve()
    plugin=args.plugin.resolve()
    require(dest!=src and src not in dest.parents,'Use a separate print destination')
    require(1<=args.count<=3 and 0<args.seconds<=45 and 1<=args.workers<=8 and
            0<=args.row_cap<=args.side,'Invalid count, workers, row cap or budget')
    c.loadPlugin('xgenToolkit',quiet=True)
    c.loadPlugin('mtoa',quiet=True)
    c.loadPlugin(str(plugin),quiet=True)
    require(str(c.about(version=True))=='2027','Maya 2027 required')
    summary=dict(maya='2027',rejections=bool(args.probe),mtoa=str(c.pluginInfo('mtoa',q=True,version=True)),
        sampler=stamp(plugin),driver={f:stamp(Path(__file__).with_name(f))
            for f in ('panels.py','articles.py','Panels.goods','controls.py','spindle.py','drawing.py','wire.py')},
        loom=stamp(src/'loom.py'),courses=stamp(src.parent/'Courses/courses.py'))
    choices=articles.catalogue(src,args.state)
    names=list(choices) if args.books==['all'] else args.books
    require(set(names)<=set(choices) and len(names)==len(set(names)),'Unknown or repeated soft good')
    panels=[choices[n] for n in names]
    allrows=list(select(src,[a['book']+':'+a['stock'] for a in panels]))
    touched=complete=0
    identities=set()
    for panel,(stockBook,r) in zip(panels,allrows):
        book='Outdoor'
        key=panel['key']
        dimensions=[panel['widthCm'],panel['heightCm'],panel['spanCm']]
        destdir=dest/book
        destdir.mkdir(exist_ok=True,parents=True)
        final=destdir/(key+'.pnt')
        receipt=final.with_suffix('.receipt')
        work=dest/'.weaver'/book/key
        work.mkdir(exist_ok=True,parents=True)
        if touched>=args.count or (touched and time.monotonic()-start>=args.seconds):
            print('Batch complete',complete,'of',len(allrows),'next',book,key,flush=True)
            return 'batch'
        base=dict(**summary,construction=specification(r),book=book,key=key,side=args.side,uuid=panel['uuid'],stockID=panel['stockID'],stockKey=r['key'],
            condition=args.state,tilePolicy='singlePanelClamp',domain='surfaceHeight',
            registration=r['digest'],cm=dimensions,catalogueOpacity=r['opacity'],
            sourceScene=stamp(src/(stockBook+'.ma')),stock=stamp(src/(stockBook+'.json')),
            recipe=stamp(src/(stockBook+'.loom')),externalDrawing=bool(args.draw))
        pin(work/'Source.json',record(base))
        scene=source_scene(args,src,work,stockBook,r,panel)
        expected=dict(**base,scene=stamp(scene))
        if receipt.exists():
            entry=json.loads(receipt.read_text())
            verify(final,entry,expected)
            require(stamp(work/'Service.txt')==entry['service'],'Changed service paths')
            require(stamp(work/'Drawing.yrn')==entry['drawing'],'Changed curve source')
            require(entry['geometry']['geometryDigest'] not in identities,'Duplicate geometry')
            identities.add(entry['geometry']['geometryDigest'])
            complete+=1
            print('Verified',book,key,entry['digest'],flush=True)
            continue
        c.file(new=True,force=True)
        c.file(str(scene),open=True,force=True,prompt=False)
        packet,source=spindle.read(r)
        face=articles.recover(c,spindle.api,panel)
        pin(work/'Service.txt',articles.wire(face))
        guides=geometry(packet,r['uuid'])
        require(guides['geometryDigest'] not in identities,'Repeated geometry')
        identities.add(guides['geometryDigest'])
        require(source['stations']==guides['knots'] and source['strands']==guides['curves'],'Lost guides')
        yarn=work/'Drawing.yrn'
        pin(yarn,packet)
        expected.update(drawing=source['sha256'],service=stamp(work/'Service.txt'),panel=face,geometry=guides,dyed=source['dyed'],
            scatter=source['scatter'],drawdown=source['drawdown'],
            colour='Yarn'+r['key']+'Dyed.color1,2 + Service',
            detail='Yarn'+r['key']+'Drawing.strand + Service.strokes')
        pin(work/'Drawing.json',record(expected))
        resume=sha256(record(expected)).hexdigest()
        plate=work/'plate.pnt'
        require(not final.exists() or (plate.exists() and os.path.samefile(final,plate)),
                'Unreceipted print '+str(final))
        remaining=max(.05,args.seconds-(time.monotonic()-start))
        params=('Yarn'+r['key'],str(yarn),str(work),uuid.UUID(panel['uuid']).hex,args.side,
                *dimensions,resume,args.workers,remaining,args.row_cap)
        result=json.loads(c.orraWorkedCloth(*params))
        touched+=1
        if not result['complete']:
            print('Paused',book,key,result,'repeat the same selection to resume',flush=True)
            return 'paused'
        entry=receipt_entry(expected,result,plate)
        if args.probe:rejection_tests(r,params,work,face)
        publish(plate,final,receipt,entry,expected)
        complete+=1
        print('Printed',book,key,json.dumps(result,sort_keys=True),flush=True)
        c.file(new=True,force=True)
    print('Books complete',complete,'elapsed',round(time.monotonic()-start,3),flush=True)
    return 'complete'

def main():
    global loom,c
    start=time.monotonic()
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('plugin',type=Path)
    parser.add_argument('dest',type=Path)
    parser.add_argument('books',nargs='+',help='Valance Counterpane PorterCover Colliery GlassVeil Passage FuneralDrape or all')
    parser.add_argument('--src',type=Path,default=Path('Art/Foundry/Weaving'))
    parser.add_argument('--state',choices=articles.EXPOSURE,default='face')
    parser.add_argument('--draw',type=Path,help='Existing per-article drawings named Key.ma')
    parser.add_argument('--side',type=int,choices=(2048,4096),default=2048)
    parser.add_argument('--workers',type=int,default=6)
    parser.add_argument('--seconds',type=float,default=40.)
    parser.add_argument('--count',type=int,default=3)
    parser.add_argument('--row-cap',type=int,default=0,help='Optional deterministic partial print control')
    parser.add_argument('--probe',action='store_true')
    opt=parser.parse_args()
    require(os.environ.get('ORRA_JOB_FD'),'Use the shared launcher')
    sys.path.insert(0,str(opt.src.resolve()))
    import loom
    from loom import c
    spindle.c=c
    spindle.loom=loom
    spindle.api=loom.api
    status=run(opt,start)
    loom.engineSession.uninitialize()
    return status

def guarded(entry):
    # Some standalone Maya sessions report success after an uncaught Python
    # exception. On failure flush the traceback before Maya's exit handlers
    # can replace the status. This is only the isolated batch interpreter.
    try:
        status=entry()
        require(status in ('complete','batch','paused'),'Unknown Weaver state')
        print('PANEL_OK',status,flush=True)
    except BaseException as exc:
        if isinstance(exc,SystemExit) and exc.code==0:
            return
        try:
            traceback.print_exc(file=sys.stderr)
            print('PANEL_FAILED',flush=True,file=sys.stderr)
            sys.stdout.flush()
        finally:
            os._exit(1)

if __name__=='__main__':
    guarded(main)
