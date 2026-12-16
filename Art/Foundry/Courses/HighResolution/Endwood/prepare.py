"""Issue a new endwood edition without writing to the master or previous editions."""
from pathlib import Path
import argparse
import json
import sys

HERE = Path(__file__).resolve().parent
BASE = Path.cwd() / 'Art/Foundry/Courses/HighResolution'
sys.path.insert(0, str(BASE))
import Source as original

require, digest = original.require, original.sha
PARENT = '9bec3e0ed055c2d8b1aa55237dd93b45b4cf949f3efb22f5a85a8b02a430d351'
EDITION = 'fc3a3eb65a30284b3e8e52e5c86fa465414fc58b9c33a1b29f18c275b4d86b3e'
STOCKS = {
    'WoodPavior': (21, 'c4898395-e20f-5ec5-aecd-b1a6cd996048', 'Endgrain'),
    'TarBlock': (22, '12464575-7d80-5bd5-a6ed-f31bf753a8ed', 'PitchWood')
}


def change(text, old, new):
    require(text.count(old) == 1, 'Ambiguous or changed input ' + old)
    return text.replace(old, new)


def approved(native=None):
    payload = original.source()
    rows = original.verifyMaterials(payload)
    original.guard(payload, rows)
    require(digest(payload['Sources.json']) == PARENT, 'Unrecognised parent')
    if native is not None:
        for n, data in payload.items():
            p = native/n
            require(p.is_file() and not p.is_symlink() and p.read_bytes() == data,
                    'Native parent differs at ' + n)
    for name, (slot, uid, kind) in STOCKS.items():
        row = rows[name]
        require((row['stockId'], row['uuid'], row['construction'], row['kind'], row['process']) ==
                (slot, uid, kind, 'face', 'street-'+str(slot)), 'Unregistered endwood')
    return payload


def assemble(source):
    require(digest(source['Sources.json']) == PARENT, 'Refuse an already amended edition')
    blob = source.copy()
    prior = json.loads(blob.pop('Sources.json'))
    require(set(blob) == set(prior) and all(digest(raw) == prior[n] for n, raw in blob.items()),
            'Edited high-resolution source')
    # Exclude the old wood expression, including its two unused members.
    stone = blob['Stone.hpp'].decode()
    a, b = '        case Fabric::Endgrain:', '        case Fabric::Husk:'
    require(stone.count(a) == stone.count(b) == 1 and stone.index(a) < stone.index(b), 'Old wood switch')
    stone = stone[:stone.index(a)] + '''        case Fabric::Endgrain:
        case Fabric::PitchWood: throw std::logic_error("Unregistered transverse sampler");
''' + stone[stone.index(b):]
    stone = change(stone, 'faceGain, direction, season, bend, growth;', 'faceGain, season, bend;')
    stone = change(stone, 'direction(variation(s,8209,-1.f,1.f)), ', '')
    stone = change(stone, ', growth(variation(s,8231,.948f,1.067f))', '')
    stone = change(stone, '        street::dressing(marks,s,r);',
                   '''        if (r.fabric==street::Fabric::Endgrain || r.fabric==street::Fabric::PitchWood)
            throw std::invalid_argument("Transverse block sent to the stone press");
        street::dressing(marks,s,r);''')
    blob['Stone.hpp'] = stone.encode()
    blob['Endwood.hpp'] = (HERE/'Endwood.hpp').read_bytes()
    dispatcher = blob['Dispatch.hpp'].decode()
    dispatcher = change(dispatcher, '#include "Organic.hpp"', '#include "Organic.hpp"\n#include "Endwood.hpp"')
    dispatcher = change(dispatcher, '} // namespace street',
                        '''inline bool timber( unsigned slot ) {
    return slot==21u || slot==22u;
}
} // namespace street''')
    dispatcher = change(dispatcher, 'std::variant<Stone,Organic>', 'std::variant<Stone,Organic,Endwood>')
    dispatcher = change(dispatcher, ': plate( street::organic(slot) ?',
                        ''': plate( street::timber(slot) ? Source(std::in_place_type<Endwood>,spec,slot)
                  : street::organic(slot) ?''')
    blob['Dispatch.hpp'] = dispatcher.encode()
    mill = change(blob['Mill.cpp'].decode(),
                  '                if (street::organic(slot)) plate.fill<Organic>(slot);',
                  '''                if (street::timber(slot)) plate.fill<Endwood>(slot);
                else if (street::organic(slot)) plate.fill<Organic>(slot);''')
    blob['Mill.cpp'] = mill.encode()
    hashes = {key:digest(body) for key,body in blob.items()}
    require({n for n,h in hashes.items() if prior.get(n) != h} ==
            {'Endwood.hpp','Stone.hpp','Dispatch.hpp','Mill.cpp'}, 'Wrong amendment scope')
    blob['Sources.json'] = json.dumps(hashes, sort_keys=True, indent=2).encode()
    return blob


def deny(call):
    try:
        call()
    except ValueError:
        return
    raise ValueError('Failed to reject mutated edition')


def check(args):
    old = approved(args.native)
    fresh = assemble(old)
    fingerprint = digest(fresh['Sources.json'])
    print('Endwood edition',fingerprint)
    require(fingerprint == EDITION, 'Changed recipe')
    deny(lambda: assemble(fresh))
    for n in ('Profiles.json', 'Mill.cpp', 'Registration', 'Recipes.hpp', 'Organic.hpp', 'Dispatch.hpp'):
        deny(lambda n=n: assemble({**old, n:b''}))
    print('Seven mutable, repeated or unregistered inputs rejected')
    chosen = old if args.restore else fresh
    if args.verify:
        for name, raw in chosen.items():
            check_file = args.verify/name
            require(check_file.is_file() and not check_file.is_symlink() and check_file.read_bytes()==raw,
                    'Mixed edition at ' + name)
    if args.stage:
        # The destination must not exist, even if it is empty.
        args.stage.mkdir()
        for name, raw in chosen.items():
            with (args.stage/name).open('xb') as f:
                f.write(raw)
        require(all((args.stage/name).read_bytes() == raw for name, raw in chosen.items()),'Corrupt stage')
        print('Staged', digest(chosen['Sources.json']), args.stage)


if __name__ == '__main__':
    cmd=argparse.ArgumentParser()
    cmd.add_argument('--native', type=Path)
    cmd.add_argument('--restore', action='store_true')
    stage=cmd.add_mutually_exclusive_group()
    stage.add_argument('--verify', type=Path)
    stage.add_argument('--stage', type=Path)
    check(cmd.parse_args())
