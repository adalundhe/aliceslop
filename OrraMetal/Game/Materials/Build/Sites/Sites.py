"""Cook the selected, reviewed biotic faces as a dependency of the Foundry package."""
from hashlib import sha256
from pathlib import Path
from uuid import UUID
from tempfile import NamedTemporaryFile
from struct import Struct
from argparse import ArgumentParser
from collections import Counter
import json, os, sys

HERE=Path(__file__).resolve().parent
PROJ=Path.cwd().resolve()
PRESS=PROJ/'Art/Foundry/Press'
PROV=PRESS.parent/'Provisions'
FABRIC=PROJ/'OrraMetal/Resources/Fabric.json'
HEADER=Struct('<4sIII32s32s32s')
RECORD=Struct('<'+'16s'*8+'32s'*4+'4fQb7B')
ZERO=bytes(32)
BOOKS=('Damp','Fruiting','Integument','Lumina','Margin','NailUnit','Serosa','TimberLoss')
PINS={'Conditions.json':'58c5c6150101911edd141b33e77ed6295ca125dab7e08a95c63abaf1e7a9e6be',
      'Witness.json':'f930530a6bde6f377d8bd37cfc60ca265c46846c7c0365eb1d0ac079dd0e7386'}

def dependencies(base):
    """Return regular project paths. Names of the emitted inputs are available before a cold build."""
    return [HERE/'Sites.py',*(HERE/k for k in sorted(PINS)),PRESS/'index.py',PRESS/'package.py',FABRIC,
            *(PROV/(b+s) for b in BOOKS for s in ('.json','.check.json')),
            base/'Collection.json',base/'Collection.stk']

def need(ok,msg):
    if not ok:raise ValueError(msg)

def unique(pairs):
    pairs=list(pairs)
    d=dict(pairs)
    need(len(d)==len(pairs),'Duplicate field or identity')
    return d

def content(f,digest=None):
    need(f.is_absolute() and f.resolve()==f and f.is_file(),'Not a regular source '+str(f))
    b=f.read_bytes()
    need(not digest or sha256(b).hexdigest()==digest,'Unreviewed source '+str(f))
    return b

def document(b):
    def fail(s): raise ValueError(s)
    return json.loads(b,object_pairs_hook=unique,parse_constant=fail)

def uid(x):
    if x is None:return bytes(16)
    u=UUID(x)
    need(u.int and str(u)==x,'Noncanonical UUID')
    return u.bytes

def digest(x):
    if x is None:return ZERO
    u=bytes.fromhex(x)
    need(len(u)==32 and any(u) and u.hex()==x,'Unregistered digest')
    return u

def code(kind,x):
    return 0 if x is None else settings[kind].index(x)+1

def bits(kind,items):
    values=[code(kind,v)-1 for v in items]
    need(len(values)==len(set(values)) and all(i>=0 for i in values),'Invalid mask')
    return sum(1<<i for i in values)

def rule(t,card,row,signal):
    key=t['key']
    need(t['entry'] in settings['entry'] and t['uuid']==card['uuid']==row['uuid']==signal['uuid']
         and t['registration']==card['register']==row['digest'] and t['book']==card['book']==row['book']
         and key==card['key']==row['key']==signal['key']
         and card['scene']==witness['books'][t['book']]['scene']
         and card['domain']==row['domain']=='surfaceHeight' and not row['liquid'],'Different view '+key)
    for name in ('object','component','layer'):
        need(t.get(name)==card.get(name+'Uuid')==row.get(name+'Uuid'),'Reassigned '+name)
    for name in ('orientation','placementRules','process','placement'):
        need(card[name]==row[name],'Placement '+name)
    need(card['orientation']==t['orientation'] and len(card['cm'])==len(row['cm'])==3
         and all(abs(v-w)<1e-4 for v,w in zip(card['cm'],row['cm'])),
         'Chart frame')
    pr=card['placementRules']
    need(all(pr.get(k)==t.get(k) for k in ('seat','position','side','opposite','phase')),'Changed side or phase')
    c=t['coverage']
    clip=c['mode']=='cutout'
    need(c['mode']==index.coverage_mode(row)==witness['books'][t['book']]['aperture'] and
         c['field']==card['detail']==row['maya']['parameters'] and c['seen']==signal['digest'] and
         c['mask']==signal.get('coverageDigest') and c['plug']==card.get('coveragePlug')==row['maya'].get('coveragePlug')
         and clip==(c['mask'] is not None)==(card.get('coverageMode')=='cutout') and
         (not clip or c['plug']==card['material']+'Occupied.outColorR'),'Missing applied aperture '+key)
    index.check_reading(row,signal,128)
    if 'layerUuid' in card:index.validate_section(card,inventory)
    support=pr.get('support') or {}
    host=t.get('host')
    contact=t.get('contact')
    parent={}
    if host:
        parent=inventory[host]
        h=witness['hosts'][host]
        need(not contact and support['kind']=='support' and support['uuid']==host and
             parent['register']==support['digest']==h['registration'] and parent['scene']==h['scene'] and
             parent['book']==support['book']==h['book'] and parent['key']==support['asset']==h['key'] and
             parent['domain']==h['domain']=='surfaceHeight' and parent.get('groupId')==h['group'],'Wrong host')
        if h['group']:
            f=physical[host]
            need(h['group']==f['values']['groupId'] and parent['sourceIndex']==f['values']['stockId']
                 and parent['register']==fabricSha and parent['parent']==f['values']['substance'],'Changed Fabric')
    elif contact:
        plane=pr['profile']['contact']
        need(support['kind']=='contact' and support['uuid']==contact==plane['uuid'] and
             plane['verified'] is False and plane['peerUuid'] is None and contact not in inventory,
             'Proposed contact promoted')
    else:need(not support,'Unexpected support')
    other=[t[x] for x in ('below','above','opposite','state') if t.get(x)]
    need(len(other)<=1,'Multiple competing layers')
    a=t.get('assembly',{})
    need(all(a.get(k)==pr.get(k) for k in ('hosts','exposure','pattern','anchor','driver')),'Gate drift')
    filters=settings['admission'][t['uuid']]
    independent=settings['independent'].get(host)
    hosts=a.get('hosts',[independent] if independent else [])
    if 'only' in filters:
        need(filters['only'] in hosts,'Unverified extension of support family')
        hosts=[filters['only']]
    position=pr.get('position',[0.]*4)
    role=t['entry']
    need(bool(a)==(role=='hostcategory') and bool(host)==(role in ('registeredhost','selectside','originalstock'))
         and bool(contact)==(role=='unverifiedplane') and bool(other)==(role in ('plate','bed','selectstate','selectside'))
         and (t.get('side') in (-1,1) if not a else 'side' not in t),'Illegal face')
    ids=(t['uuid'],t.get('component'),t.get('layer'),t.get('object'),t.get('seat'),host,
         other[0] if other else None,contact)
    return RECORD.pack(*(uid(x) for x in ids),digest(card['scene']),digest(card['register']),
            digest(parent.get('scene')),digest(parent.get('register')),*position,
            bits('evidence',filters['require']),t.get('side',0),code('entry',role),int(clip),
            code('driver',a.get('driver')),code('anchor',a.get('anchor')),code('exposure',a.get('exposure')),
            bits('materials',hosts),parent.get('groupId') or 0)

def challenge(fn):
    try:fn()
    except (ValueError,KeyError,TypeError,AssertionError):return 1
    raise RuntimeError('Invalid source was accepted')

def cook(base,audit):
    global witness,settings,inventory,fabricSha,physical,index
    sys.path.insert(0,str(PRESS))
    import index,package
    need(Path(index.__file__)==PRESS/'index.py' and Path(package.__file__)==PRESS/'package.py','Wrong reader')
    settings,witness=[document(content(HERE/k,PINS[k])) for k in sorted(PINS)]
    need(sorted(witness['books'])==list(BOOKS) and settings['schema']==1,'Different approval')
    fb=content(FABRIC)
    physical=unique((v['uuid'],v) for v in document(fb)['resources'])
    fabricSha=sha256(fb).hexdigest()
    tb=content(base/'Collection.json')
    blob=content(base/'Collection.stk')
    table=document(tb)
    need(sha256(blob).hexdigest()==table['stockSha256'] and package.bind(table['surfaces'])==blob,'Unbound catalogue')
    inventory=unique((v['uuid'],v) for v in table['surfaces'])
    signed=unique((v['uuid'],v) for v in witness['rows'])
    need(set(signed)==set(settings['admission'])=={u for u,v in inventory.items() if v['book'] in BOOKS},'Lost views')
    need(all(k in witness['hosts'] and witness['hosts'][k]['group'] is None
             and f in ('earth','wood') for k,f in settings['independent'].items()),'Unattested family')
    records={}
    rejects=0
    for b in BOOKS:
        expected=witness['books'][b]
        info=table['scenes'][b]
        need(info['folder']=='Provisions' and info['scene']==expected['scene'] and info['metadata']==expected['registration']
             and info['approval']==expected['reopened'] and info['count']==expected['views'] and
             info['sampleSide']==expected['side']==128,'Wrong edition '+b)
        source=document(content(PROV/(b+'.json'),info['metadata']))
        receipt=document(content(PROV/(b+'.check.json'),info['approval']))
        need(receipt['scene']==info['scene'] and receipt['book']==b and len(source)==info['count'],'Missing Maya proof')
        need(len(source)==len(receipt['outputs']),'Different surface count')
        for i,(row,sample) in enumerate(zip(source,receipt['outputs'])):
            u=row['uuid']
            t=signed[u]
            card=inventory[u]
            need(u not in records and card['sourceIndex']==i,'Ambiguous chain')
            records[u]=rule(t,card,row,sample)
            if audit:
                for k in ('scene','register','domain','detail','orientation','layerUuid','coveragePlug'):
                    rejects+=challenge(lambda:rule(t,{**card,k:'wrong'},row,sample))
                if t.get('host'):
                    rejects+=challenge(lambda:rule({**t,'host':u},card,row,sample))
                if t.get('side'):
                    rejects+=challenge(lambda:rule({**t,'side':-t['side']},card,row,sample))
    need(len(records)==len(signed)==119 and RECORD.size==288,'Incomplete binding')
    body=b''.join(records[u] for u in sorted(records))
    print('BIOTIC',len(records),'refusals',rejects,Counter(t['entry'] for t in signed.values()))
    return HEADER.pack(b'BIO1',1,RECORD.size,len(records),sha256(blob).digest(),sha256(tb).digest(),sha256(body).digest())+body

def main():
    p=ArgumentParser()
    p.add_argument('mode',choices=['inputs','issue','verify'])
    p.add_argument('base',type=Path)
    a=p.parse_args()
    base=a.base.absolute()
    need(base.resolve()==base and base.is_relative_to(PROJ/'Saved') and base!=PROJ/'Saved','Expected a dedicated Saved directory')
    if a.mode=='inputs':
        for f in dependencies(base):print(f.relative_to(PROJ).as_posix())
        return
    need(__debug__ and os.path.samestat(os.fstat(int(os.environ['ORRA_JOB_FD'])),(PROJ/'AliceSlop/Saved/UnrealJob.lock').stat()),
         'Use held coordinator job')
    out=base/'Biotic.bin'
    before=[(f,sha256(content(f)).digest()) for f in dependencies(base)]
    blob=cook(base,a.mode=='verify')
    need(all(sha256(content(f)).digest()==d for f,d in before),'Source changed during cook')
    if a.mode=='verify':
        need(content(out)==blob,'Unpaired Biotic.bin')
    else:
        need(not out.is_symlink(),'Refuse linked binding')
        with NamedTemporaryFile(dir=base,prefix='.biotic-',delete=False) as f:
            f.write(blob)
            f.flush()
            os.fsync(f.fileno())
        try:os.replace(f.name,out)
        finally:Path(f.name).unlink(missing_ok=True)
    print(a.mode,out.name,len(blob),sha256(blob).hexdigest(),flush=True)

if __name__=='__main__':main()
