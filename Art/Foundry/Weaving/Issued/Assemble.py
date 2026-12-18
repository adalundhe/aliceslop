"""Offline assembly of an existing signed Spindle issue, only under the project DAG."""
import csv
import hashlib
import json
import math
import os
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
from uuid import UUID, uuid5

def need(ok, msg):
    if not ok:
        raise ValueError('Thread registration '+msg)

def pairs(pairs):
    out = {}
    for key,value in pairs:
        if key in out:
            raise ValueError('Thread registration repeated key '+repr(key))
        out[key]=value
    return out

def read(p):
    need(p.is_file() and p.resolve(strict=True)==p,'non-regular or redirected '+str(p))
    return p.read_bytes()

def digest(data):
    return hashlib.sha256(data).hexdigest()

def load(data):
    return json.loads(data,object_pairs_hook=pairs)

def encoded(data):
    return (json.dumps(data,allow_nan=False,sort_keys=True,separators=(',',':'))+'\n').encode()

def checked(p, expected):
    b=read(p)
    need(digest(b)==expected,'changed '+str(p))
    return b

def claims(selection,seal):
    table=checked(selection,seal).decode().splitlines()
    # Check a composite (book, key) twice, independent of this edition.
    # Formatting a diagnostic must not fail for a valid, unique tuple.
    label=('book','key')
    try:
        pairs(((label,1),(label,2)))
    except ValueError as e:
        need(str(e)=='Thread registration repeated key '+repr(label),'tuple diagnostics')
    else:
        raise ValueError('Thread registration duplicate chart accepted')
    choices=pairs((r['uuid'],r) for r in csv.DictReader(table,delimiter='\t'))
    need(bool(choices),'no producers')
    pairs(((r['book'],r['key']),uid) for uid,r in choices.items())
    for k in ('print','receipt','drawing'):
        pairs((r[k],uid) for uid,r in choices.items())
    for uid,r in choices.items():
        need(r['state'] in ('mounted','revoked') and uid==str(UUID(uid)) and UUID(uid).int,'claim state')
    return choices

def collection(out,package):
    data=load(read(out/'Collection.json'))
    checked(out/'Collection.stk',data['stockSha256'])
    need(digest(package.bind(data['surfaces']))==data['stockSha256'],'changed stock summary')
    return data['surfaces']

def match(master, claim, rec):
    uid=claim['uuid']
    need(uid==master['uuid']==rec['uuid'], 'wrong identity')
    need(master['register']==claim['registration']==rec['registration'], 'wrong registration')
    need(master['scene']==claim['master']==rec['sourceScene'], 'wrong source')
    need(rec['scene']==claim['scene'] and rec['drawing']==claim['drawing'], 'wrong drawing')
    need(rec['size']>60 and rec['digest']==claim['print'], 'wrong plate')
    need(rec['sampler']==claim['sampler'] and rec['maya']=='2027' and
         rec['mtoa']==claim['mtoa'] and rec['rejections'] is True, 'wrong producer')
    need(master['book']==claim['book']==rec['book'] and master['key']==claim['key']==rec['key'],
         'wrong textile')
    need(rec.get('condition','stock')=='stock' and not rec.get('stockID') and
         rec.get('externalDrawing') is False, 'unsupported variant')
    need(rec['complete'] is True and rec['samples']==int(claim['side'])**2 and
         rec['side']==int(claim['side']), 'wrong raster')
    need(rec['coverage']==float(claim['coverage']) and rec['opaqueSamples']==int(claim['opaque'])
         and 0<rec['coverage']<=1 and 0<rec['opaqueSamples']<=rec['samples'], 'wrong aperture')
    need(master['domain']==rec['domain']=='surfaceHeight', 'wrong section')
    need(master['opacity']==rec['catalogueOpacity'] and len(master['cm'])==len(rec['cm'])==3 and
         all(math.isclose(a,b,abs_tol=1e-6,rel_tol=1e-6) for a,b in zip(master['cm'],rec['cm'])),
         'wrong dimensions or catalogue opacity')

def refusals(master, claim, rec):
    cases=[({'register':'0'*64},{},'wrong registration'),
           ({'scene':'0'*64},{},'wrong source'),
           ({},{'drawing':'0'*64},'wrong drawing'),
           ({},{'digest':'0'*64},'wrong plate'),
           ({},{'rejections':False},'wrong producer'),
           ({},{'side':rec['side']*2},'wrong raster'),
           ({},{'opaqueSamples':rec['opaqueSamples']-1},'wrong aperture'),
           ({'domain':'opticalThickness'},{},'wrong section'),
           ({'cm':[0,0,0]},{},'wrong dimensions or catalogue opacity')]
    for m,r,reason in cases:
        try:
            match({**master,**m},claim,{**rec,**r})
        except ValueError as ex:
            if str(ex)!='Thread registration '+reason:
                raise
        else:
            raise RuntimeError('Missed '+reason)
    return [why for _,_,why in cases]

def issue(w,out,selection,seal,uid,side,book,key,inventory=False,context=None):
    root=Path.cwd().resolve(strict=True)
    need(os.path.samestat(os.fstat(int(os.environ['ORRA_JOB_FD'])),
                          (root/'AliceSlop/Saved/UnrealJob.lock').stat()),'unrelated job')
    need(w==root/'Saved/Foundry/Weaving' and w.resolve(strict=True)==w and out==out.resolve()
         and root in out.parents and w not in out.parents and out!=w, 'bad roots')
    desk=root/'Art/Foundry/Weaving/Issued'
    need(selection==desk/'Mounted.tsv' and Path(__file__).resolve()==desk/'Assemble.py',
         'wrong issue directory')
    choices = context[0] if context else claims(selection,seal)
    q=choices[uid]
    need(q['state']=='mounted' and (q['side'],q['book'],q['key'])==(side,book,key)
         and str(UUID(uid))==uid and side in ('2048','4096'),'unmounted identity')
    need(all(s.isascii() and s.replace('_','').isalnum() for s in (book,key)),'unsafe book')
    archive=(w/q['archive']).resolve(strict=True)
    need(archive==w/q['archive'] and w in archive.parents, 'unsafe producer')
    masterRoot=root/'Art/Foundry/Weaving'
    hi=masterRoot/'HighResolution'
    press=root/'Art/Foundry/Press'
    sys.path[0:0]=[str(hi),str(press)]
    import Witness, controls, wire, index, package
    for module in (Witness,controls,wire,index,package):
        need(Path(module.__file__).resolve().parent==(press if module in (index,package) else hi),
             'unexpected validation module')

    p=archive/('stock'+side)
    info=p/'.weaver'/book/key
    for name in ('Rows.wsp','Drawing.writing.ma','plate.pnt'):
        need(not os.path.lexists(info/name),'incomplete issue')
    rc=p/book/(key+'.receipt')
    raw=checked(rc,q['receipt'])
    rec=load(raw)
    b=archive/'bin'
    checked(b/'orraWeave.bundle',q['sampler'])
    rows=checked(b/'Binary.sha256',q['binary']).decode().splitlines()
    need(rows==[q['sampler']+'  orraWeave.bundle'],'mismatched producer binary')
    build=checked(b/'Build.sha256',q['build']).decode().splitlines()
    previous=pairs((path,hash_) for hash_,path in (line.split('  ',1) for line in build))
    for file in ('Scene.hpp','Spindle.hpp','Service.hpp','Measure.hpp','Weaver.cpp','build.sh'):
        checked(hi/file,previous[file])
    checked(press/'Encode.hpp',previous['Art/Foundry/Press/Encode.hpp'])
    checked(root/'OrraMetal/Game/Environment/Print.hpp',previous['OrraMetal/Environment/Print.hpp'])
    source=load(checked(info/'Source.json',q['source']))
    guides=load(checked(info/'Drawing.json',q['guides']))
    need(set(rec['driver'])=={'weaver.py','controls.py','wire.py','spindle.py','drawing.py'}
         and all(rec[a]==v for a,v in source.items()) and all(rec[a]==v for a,v in guides.items()),
         'lost reopened source')
    need(rec['recipe']==q['recipe'] and rec['stock']==q['metadata'],'mismatched recipe')
    scene=checked(masterRoot/(book+'.ma'),q['master'])
    recipes=load(checked(masterRoot/(book+'.json'),q['metadata']))
    layout=checked(masterRoot/(book+'.orra'),q['layout'])
    index.register(layout,recipes,False)
    selected=[(i,row) for i,row in enumerate(recipes) if row['uuid']==uid or row['key']==key]
    need(len(selected)==1 and str(uuid5(Witness.FAMILY,book+'/'+key))==uid,'duplicate or stale UID')
    i,row=selected[0]
    need(row['uuid']==uid and row['key']==key and row['digest']==q['registration'],'detached registration')
    graph=index.graph(scene.decode('utf8'))
    view=index.link(row,*graph)
    accepted=context[1] if context else collection(out,package)
    matches=[c for c in accepted if c['uuid']==uid or (c['book'],c['key'])==(book,key)]
    need(len(matches)==1 and matches[0]['sourceIndex']==i,'missing or duplicate source')
    master=matches[0]
    need(all(k in master and master[k]==v for k,v in view.items()) and
         all(master[k]==row[k] for k in ('name','opacity','roughness','finish','warp','weft','draft')),
         'changed Maya controls')
    match(master,q,rec)
    need(rec['colour']=='Yarn'+key+'Dyed.color1,2' and
         rec['detail']=='Yarn'+key+'Drawing.strand + Yarn'+key+'Scatter.colorEntryList',
         'wrong guide terminals')
    verified,art=Witness.verify_item(rc,masterRoot,{uid:(book,row)},Witness.functions(masterRoot))
    need(verified==uid and art==rec,'different reopened issue')
    probes=refusals(master,q,rec)
    flags=wire.flags(row)
    marked=pairs((e['uuid'],e) for e in csv.DictReader(read(desk/'Policy.tsv').decode().splitlines(),delimiter='\t'))
    m=marked[uid]
    need(set(choices)==set(marked) and m['producer']=='SpindleYRN1' and m['layout']=='YRN1'
         and m['version']==rec['maya'] and m['master']==master['scene']
         and m['registration']==master['register'] and m['guide']==rec['scene']
         and m['receipt']==q['receipt'], 'missing or stale appointment')
    projected=bool(flags&wire.OPEN)
    need(m['representation']==('projectedYarn' if projected else 'opaqueBacked'),
         'different physical mask')
    need((0<rec['opaqueSamples']<rec['samples'] and 0.<rec['coverage']<1.) if projected else
         (rec['opaqueSamples']==rec['samples'] and rec['coverage']==1.),'unexplained opening')
    binding=package.bind([master])
    if inventory:
        return master,rec,flags
    data=checked(rc.with_suffix('.pnt'),q['print'])
    # Preserve the two different scenes and the actual high resolution proof.
    # No timing fields, root names, service-state substitution or second opacity gain.
    stable={k:v for k,v in rec.items() if k not in ('graphSeconds','packSeconds')}
    stable.update(producer='SpindleYRN1',master=master,layout=q['layout'],registrationDigest=digest(binding),
                  chartAxes='cm',physicalMask='pnt2-plane-6',
                  coverageMode=('projectedYarn' if flags&wire.OPEN else 'opaqueBacked'),
                  sourceFlags=flags)
    slot=out/'Prints'/side/book
    candidate=out/'Spindle'/side/uid
    parts={slot/(key+'.pnt'):data,slot/(key+'.receipt'):raw,slot/(key+'.stamp'):encoded(stable),
           candidate/'Layout.stk':binding}
    for dst in parts:
        need(dst.resolve()==dst and out in dst.parents,'indirect publication')
        dst.parent.mkdir(exist_ok=True,parents=True)
    for dst,payload in parts.items():
        with TemporaryDirectory(prefix='.spindle-',dir=dst.parent) as scratch:
            f=Path(scratch)/dst.name
            f.write_bytes(payload)
            os.replace(f,dst)
    print('Bound',uid,rec['digest'],'unchanged',len(probes),'independent refusals',flush=True)

if __name__=='__main__':
    need(len(sys.argv)==9 and __debug__,'expected work output registry seal UUID side book key')
    issue(*(Path(s).absolute() for s in sys.argv[1:4]),*sys.argv[4:])
