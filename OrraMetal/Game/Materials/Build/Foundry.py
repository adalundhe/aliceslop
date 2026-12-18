"""Foundry inputs and issuers for the native OrraDag material graph."""
from argparse import ArgumentParser
from pathlib import Path
from tempfile import TemporaryDirectory
from uuid import UUID
import hashlib
import json
import os
import runpy
import subprocess
import sys

ART = Path('Art/Foundry')
RESOURCES = Path('OrraMetal/Resources')
TRANSFER = ART / 'Liquids/Transfer'
PRESS = ART / 'Press'
CATALOGUE = ('Collection.stk', 'Collection.json')
LIQUIDS = ('fluid_contact_config.json', 'fluid_responses_config.json')
AFFINITY = ('surface_affinities_config.json',)


def inputs(contacts):
    """Use the actual book register and the cook's external reference list."""
    index = runpy.run_path(str(PRESS/'index.py'))
    charts = {PRESS/'index.py'}
    for room, names in index['BOOKS'].items():
        for book in names.split():
            stem = ART/room/book
            charts.add(stem.with_suffix('.ma'))
            charts.add(RESOURCES/'Fabric.json' if room == 'Courses' else stem.with_suffix('.json'))
            charts.add(stem.with_suffix('.check.json' if room in ('Provisions', 'Liquids') else '.orra'))
            # The signed reopen verifier re-evaluates these independent
            # prescriptions. Discover conditional inputs before the lookup.
            if room == 'Provisions':
                charts.update((stem.with_suffix('.stock'),stem.parent/'Stall.py'))
                charts.update(stem.parent.glob(book+'.context.json'))
            if room == 'Liquids':
                charts.update((stem.with_suffix('.charge'),stem.parent/'Bottles.py'))
                for suffix in ('heads.json','contacts.json'):
                    charts.update(stem.parent.glob(book+'.'+suffix))
    # Coarse modules are shared by the entire collection. Keep this set out
    # of individual chart bakes, whose native inputs are the signed scene,
    # Maya evaluator, their registration and the actual print plug-in.
    charts.update(ART/'Provisions'/x for x in ('Settlement.py','Colonies.json','VaneProfile.py',
                  'Remiges.json','Placement.py','Trade.py','Impressions.json'))
    air = ART/'Air'
    volumes = {air/'Airborne.py'}
    for path in air.glob('*.plume'):
        volumes.update((path, path.with_suffix('.json'), path.with_suffix('.ma')))
    volumes.update(RESOURCES/(k+'.json') for k in ('AirColumn', 'AirGrain', 'Matter', 'LiquidMaterial'))
    recipes = {p for p in TRANSFER.iterdir() if p.suffix in ('.mix', '.py', '.json', '.tsv')}
    recipes.update(RESOURCES/(k+'.json') for k in ('ParticleOptics', 'Matter', 'LiquidMaterial'))
    recipes.update(Path(k) for k in json.loads((TRANSFER/'Optics.json').read_bytes())['masters'])
    for title, folder in runpy.run_path(str(TRANSFER/'Compose.py'))['books'](Path('.')).items():
        recipes.update((folder/(title+'.json'), folder/(title+'.ma')))
    finishes = set(contacts.glob('*.tsv')) | {contacts/'Cook.py', RESOURCES/'Matter.json'}
    return {
        'collection': charts | volumes | {PRESS/'Collection.py', PRESS/'package.py'},
        'liquids': recipes,
        'surfaces': charts | finishes,
    }


def check_source(path):
    root = Path.cwd().resolve()
    path = path.resolve(strict=True)
    if not path.is_relative_to(root) or not path.is_file() or any(x in str(path) for x in '\r\n\t'):
        raise ValueError('Expected a project source file '+str(path))
    return str(path.relative_to(root))


def execute(*args):
    subprocess.run([sys.executable, '-B', *args], check=True,
                   pass_fds=(int(os.environ['ORRA_JOB_FD']),))


def issue(group, dest, contacts):
    """A cold miss always starts empty, even after interruption or a source change."""
    dest.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(prefix='.foundry-', dir=dest) as folder:
        stage = Path(folder)/'ready'
        if group == 'collection':
            names = CATALOGUE
            execute(PRESS/'Collection.py', '--root', '.', stage)
            summary = json.loads((stage/'Collection.json').read_bytes())
            body = (stage/'Collection.stk').read_bytes()
            if not summary['volumes'] or not summary['surfaces'] or hashlib.sha256(body).hexdigest() != summary['stockSha256']:
                raise ValueError('Unpaired chart register')
        else:
            names = LIQUIDS if group == 'liquids' else AFFINITY
            command = (TRANSFER if group == 'liquids' else contacts)/'Cook.py'
            execute(command, '.', stage, '--audit')
            execute(command, '.', stage, '--verify')
        if sorted(p.name for p in stage.iterdir()) != sorted(names):
            raise ValueError('Unexpected outputs for '+group)
        for name in names:
            os.replace(stage/name, dest/name)


def selection(book, key):
    books = runpy.run_path(str(PRESS/'index.py'))['BOOKS']
    rooms = [room for room, titles in books.items() if book in titles.split()]
    if len(rooms) != 1:
        raise ValueError('Unregistered book '+book)
    scene = ART/rooms[0]/(book+'.ma')
    metadata = RESOURCES/'Fabric.json' if book=='Courses' else scene.with_suffix('.json')
    records = json.loads(metadata.read_bytes())
    rows = records['resources'] if book=='Courses' else records
    matching = [v for v in rows if v['id' if book=='Courses' else 'key']==key]
    if len(matching) != 1:
        raise ValueError('Missing or ambiguous chart '+key)
    return scene, metadata, str(UUID(matching[0]['uuid']))


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def bake(out, maya, arnold, requests, side, budget_ms, intervals, tolerance):
    """A scene opens once. Publish only after checking every selected chart."""
    if not requests or budget_ms is None or budget_ms <= 0:
        raise ValueError("Missing chart selection or launch budget")
    if intervals is None or not 2 <= intervals <= 65535 or tolerance is None or not 0 <= tolerance <= 65535:
        raise ValueError("Missing or invalid optical precision in Materials/Foundry")
    members = {}
    for i, name in enumerate(requests):
        room, key = name.split(':')
        if not room.isalnum() or not key.replace('_','').isalnum():
            raise ValueError('Invalid material name')
        source, _, uid = selection(room, key)
        if not i:
            book, scene = room, source
        if room != book or source != scene or key in members or uid in members.values():
            raise ValueError('Mixed scene or duplicate registration')
        members[key] = uid
    plugin = out/'Tools/orraPrint.bundle'
    dest = out/'Prints'/str(side)/book
    dest.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(prefix='.plate-', dir=dest) as temp:
        root = Path(temp)
        prefs = root/'prefs'
        prefs.mkdir()
        environment = dict(os.environ, MAYA_APP_DIR=str(prefs.resolve()),
                           MAYA_DISABLE_CIP='1', MAYA_DISABLE_CER='1',
                           PYTHONDONTWRITEBYTECODE='1', OMP_NUM_THREADS='1',
                           VECLIB_MAXIMUM_THREADS='1', OPENBLAS_NUM_THREADS='1')
        environment.update(MAYA_LOCATION=str(maya), MTOA_LOCATION=str(arnold))
        for label,values in [('MAYA_PLUG_IN_PATH',[maya/'plug-ins/xgen/plug-ins',arnold/'plug-ins'])]:
            environment[label] = os.pathsep.join([str(v) for v in values] +
                                                 ([environment[label]] if environment.get(label) else []))
        selection_arg = ':'.join([str(scene), *members])
        subprocess.run([maya/'Maya.app/Contents/bin/mayapy', '-B', Path(__file__).resolve().with_name('Batch.py'),
                        PRESS/'sheet.py',
                        plugin, root/'prints', selection_arg, '--side',str(side),
                        '--count',str(len(members)), '--seconds',str(budget_ms / 1000.),
                       '--scatter-intervals',str(intervals),'--scatter-tolerance-steps',str(tolerance)],
                       env=environment, check=True, pass_fds=(int(os.environ['ORRA_JOB_FD']),))
        issued = root/'prints'/book
        files = []
        registry = runpy.run_path(str(PRESS/'index.py'))
        for key, uid in members.items():
            raw = issued/(key+'.receipt')
            plate = issued/(key+'.pnt')
            r = registry['document'](raw)
            registry['area_stamp'](r,r,side)
            if r['scene'] != sha(scene) or r['book']!=book or r['key']!=key or r['uuid']!=uid or (
                r['side']!=side or r['digest']!=sha(plate) or r['size']!=plate.stat().st_size or
                r['sampler']!=sha(plugin) or not r['mtoa'] or not r['maya']):
                raise ValueError('Unverified Maya outputs')
            if r['domain']=='opticalThickness':
                if r['scatterIntervals']!=intervals or r['scatterToleranceSteps']!=tolerance:
                    raise ValueError('Unexpected scatter precision')
                check_transmission(r,side)
            # Retain the complete receipt as evidence. Only the content identity
            # flows into the game package.
            for k in ('graphSeconds','packSeconds'):
                r.pop(k)
            stable = issued/(key+'.stamp')
            stable.write_text(json.dumps(r,sort_keys=True,allow_nan=False)+'\n')
            files.extend((plate, raw, stable))
        for item in files:
            os.replace(item, dest/item.name)


def check_transmission(stamp,side):
    from uuid import UUID
    import math
    if stamp['domain']!='opticalThickness':
        if any(k in stamp for k in ('transmission','scatterSamples','scatterPeakError','scatterIntervals','scatterToleranceSteps')):
            raise ValueError('Scatter reported on a different kind of stock')
        return
    q=stamp['transmission']
    ids=[UUID(q[k]) for k in ('nodeUuid','sectionUuid','scatterUuid')]
    if (len(set(ids))!=3 or any(not i.int for i in ids) or
        q['schema_version']!=1 or q['sectionCm']!=stamp['cm'][2] or
        not 0<q['weight']<=1 or not 1<=q['ior']<math.inf or not 0<q['referenceCm']<math.inf or
        len(q['rgb'])!=3*(1+stamp['scatterIntervals']) or not 2<=stamp['scatterIntervals']<=65535 or
        stamp['scatterSamples']!=side*side or
        not 0<=stamp['scatterPeakError']<=stamp['scatterToleranceSteps']/65535.<=1. or
        any(type(v) not in (int,float) or not 0<=v<=1 for v in q['rgb'])):
        raise ValueError('Unverified liquid transmission response')


def verify(out, book, key, side):
    directory = out/'Prints'/str(side)/book
    plate = directory/(key+'.pnt')
    stamp = directory/(key+'.stamp')
    data = json.loads((out/'Collection.json').read_bytes())
    matching = [x for x in data['surfaces'] if x['key']==key and x['book']==book]
    if len(matching)!=1:
        raise ValueError('Not a registered master')
    record = matching[0]
    import math
    sys.path.insert(0,str(PRESS.resolve()))
    import index as registry
    issued=registry.document(stamp)
    original=registry.document(directory/(key+'.receipt'))
    for k in ('graphSeconds','packSeconds'):
        t=original.pop(k)
        if type(t) not in (int,float) or not math.isfinite(t) or t<0:
            raise ValueError('Missing original graph timing')
    if original!=issued:
        raise ValueError('Maya stamp detached from original receipt')
    registry.area_record(record)
    registry.area_stamp(record,issued,side)
    check_transmission(issued,side)
    if record['domain']=='opticalThickness':
        response=issued['transmission']
        profile=record['optics']
        if (response['node']!=record['material'] or
            response['section'].split('.')[0]!=record['sectionLink'].split('.')[0] or
            abs(response['weight']-profile['transmission'])>1e-6 or
            abs(response['referenceCm']-profile['transmissionDepth'])>1e-5 or
            abs(response['ior']-profile['specularIOR'])>1e-5):
            raise ValueError('Printed liquid properties do not match registered surface')
    keys = ('uuid','scene','domain','key','book','colour','detail','coverageMode','coveragePlug')
    if any(issued.get(k)!=record.get(k) for k in keys) or (
        issued['registration']!=record['register'] or issued['side']!=side or
        issued['digest']!=sha(plate) or plate.stat().st_size!=issued['size'] or
        issued['sampler']!=sha(out/'Tools/orraPrint.bundle') or
        len(issued['cm'])!=3 or any(not abs(x-y)<=1e-4 for x,y in zip(record['cm'],issued['cm']))):
        raise ValueError('Master does not match registered material')
    import package
    # One genuine STK1 record lets the mounted shard prove its physical
    # dimensions and both digests using the normal runtime Book reader.
    card = package.bind([record])
    target = out/'Stock'/str(side)/record['uuid']
    target.mkdir(parents=True,exist_ok=True)
    with TemporaryDirectory(prefix='.stock-',dir=target) as temp:
        entry = Path(temp)/'Registration.stk'
        entry.write_bytes(card)
        os.replace(entry,target/entry.name)


def main():
    if not os.environ.get('ORRA_JOB_FD') or not __debug__:
        raise RuntimeError('Use the project job launcher with assertions enabled')
    p = ArgumentParser(description=__doc__)
    p.add_argument('operation', choices=['plan','collection','liquids','surfaces','bake','verify'])
    p.add_argument('output', type=Path)
    p.add_argument('--contacts', type=Path, default=ART/'Contacts')
    p.add_argument('--chart', action='append')
    p.add_argument('--side', type=int, choices=(2048,4096,8192))
    p.add_argument('--maya', type=Path, default=os.environ.get('MAYA_LOCATION','/Applications/Autodesk/maya2027'))
    p.add_argument('--arnold', type=Path, default=os.environ.get('MTOA_LOCATION','/Applications/Autodesk/Arnold/mtoa/2027'))
    p.add_argument('--budget-ms',type=int)
    p.add_argument('--scatter-intervals',type=int)
    p.add_argument('--scatter-tolerance-steps',type=int)
    a = p.parse_args()
    out = a.output.resolve()
    if not out.is_relative_to((Path.cwd()/'Saved').resolve()) or out == (Path.cwd()/'Saved').resolve():
        p.error('use a dedicated output directory under Saved')
    if a.chart and not a.side:
        p.error('give the production resolution with --side')
    if a.operation == 'bake':
        bake(out,a.maya,a.arnold,a.chart,a.side,a.budget_ms,a.scatter_intervals,a.scatter_tolerance_steps)
        return
    if a.operation == 'verify':
        if not a.chart or len(a.chart)!=1: p.error('one verification per registration')
        book,key=a.chart[0].split(':')
        verify(out,book,key,a.side)
        return
    if a.operation != 'plan':
        issue(a.operation, out, a.contacts)
        return
    args = []
    for group, files in inputs(a.contacts).items():
        args.extend(group+'='+f for f in sorted({check_source(path) for path in files}))
    if a.chart:
        args += ['maya='+str(a.maya.resolve(strict=True)), 'arnold='+str(a.arnold.resolve(strict=True)),
                 'side='+str(a.side)]
        requested=set()
        for id in sorted(a.chart):
            book,key=id.split(':')
            if not book.isalnum() or not key.replace('_','').isalnum():
                p.error('invalid chart name')
            scene,metadata,uid=selection(book,key)
            if uid in requested: p.error('duplicate physical material')
            args.extend(('chart='+id,'scene='+check_source(scene),'metadata='+check_source(metadata),
                         'stock='+uid))
            requested.add(uid)
    for value in args:
        if not value or any(c in value for c in '\r\n\t'):
            p.error('invalid plan input')
        print(value)


if __name__ == '__main__':
    main()
