"""Cook the composition and optical descriptions consumed by the project registry.

Use one physical identity and one component ledger. An optical reference is
valid only for the original ingredient identities and fractions. A change of
formula requires new observations or explicit removal of the old binding.
"""
from argparse import ArgumentParser
from collections import Counter
from copy import deepcopy
from pathlib import Path
import json
import math
import runpy

BASE = Path(__file__).resolve().parent
recipe = runpy.run_path(str(BASE / 'Compose.py'))
read, require, digest = (recipe[key] for key in ('read', 'check', 'digest'))
FIELDS = {
    'attenuation': ('absorption_fresh_rgb', 'absorption_aged_rgb', 'turbidity_scatter_m'),
    'appearance': ('ior_589', 'aged_ior'),
    'dispersion': ('abbe_number',),
    'dried': ('stain_k_rgb', 'stain_s_rgb', 'dried_crust_rgb', 'dried_crust_roughness'),
}


def scalar(value, low, high):
    require(type(value) in (int, float) and math.isfinite(value) and low <= value <= high,
            'Value outside the material domain')
    return value


def settings():
    host = read(BASE / 'Environment.json')
    require(host['schema_version'] == 1 and 'optics' not in host and 'processes' not in host,
            'Environment must contain the shared conditions only')
    scalar(host['venous_fraction'], 0., 1.)
    scalar(host['dry_air_relative_humidity'], 0., 1.)
    return host


def issue_processes(source):
    # These short names are authoring keys. They never enter a material dispatch.
    forms = {}
    for key, row in recipe['table']('Response').items():
        name, mode, interference, ior, scatter, rough = row
        require(interference in ('0', '1') and mode in
                ('clear', 'salt', 'particulate', 'dye', 'dispersed', 'colloid',
                 'oil', 'ink', 'grease', 'cellular'), 'Unknown liquid treatment')
        forms[key] = dict(reference=name, mode=mode, airy=bool(int(interference)),
                          ior_589=scalar(float(ior), 1., 4.),
                          diffuse_m2_kg=scalar(float(scatter), 0., 1e5),
                          crust_roughness=scalar(float(rough), .01, 1.))
    require(forms.keys() == recipe['table']('Flow').keys(), 'Missing process data')
    return [dict(forms[r['title']], behavior=r['uuid']) for r in source['behaviors']]


def check_value(name, value):
    if name.endswith('_rgb'):
        upper = 1. if name == 'dried_crust_rgb' else (1.e4 if name.startswith('stain') else 1.e6)
        require(type(value) is list and len(value) == 3, 'Missing optical channel')
        for component in value:
            scalar(component, 0., upper)
    elif name in ('ior_589', 'aged_ior'):
        scalar(value, 1., 4.)
    elif name == 'abbe_number':
        scalar(value, 1., 200.)
    elif name == 'dried_crust_roughness':
        scalar(value, .01, 1.)
    elif name == 'turbidity_scatter_m':
        scalar(value, 0., 1.e6)
    else:
        raise ValueError('Unknown optical coefficient ' + name)


def optical_record(observation, mix, notes):
    # Separation changes the rate of transport. The optical endpoint is
    # defined for the full initial composition before any phase has left.
    identity = {k: v for k, v in mix.items() if k != 'separation'}
    require(observation['recipe'] == identity, 'Optical material or charge changed')
    require(observation['limit'] and observation['references'] and
            set(observation['references']) <= notes.keys(), 'Missing evidence')
    fields = observation['fields']
    mask = {}
    for group, keys in FIELDS.items():
        present = set(keys) & fields.keys()
        require(not present or present == set(keys), 'Incomplete ' + group)
        mask[group] = bool(present)
    require(mask['appearance'] or mask['attenuation'], 'Unresolved material')
    require(not mask['dispersion'] or mask['appearance'], 'Missing refractive index')
    require(not mask['dried'] or mask['attenuation'], 'Missing liquid extinction')
    for name, value in fields.items():
        check_value(name, value)
    ref = observation['reference']
    if mask['attenuation']:
        if 'body' in ref:
            # The chosen position comes from the observed liquid layer of
            # the actual material. A foam collar is a different medium.
            samples = [x for x in ref['body'] if abs(x[0] - ref['bodyStop']) < 1e-5]
            require(len(samples) == 1 and len(samples[0]) == 4 and
                    ref['key'] == mix['title'], 'Maya liquid stop missing')
            path, rgb = ref['mm'], samples[0][1:]
        else:
            path, rgb = ref['pathMm'], ref['transmissionLinear']
        scalar(path, 1.e-6, 1.e6)
        require(len(rgb) == 3, 'Missing optical channels')
        for emission, k in zip(rgb, fields['absorption_fresh_rgb']):
            require(abs(math.exp(-k * path * .001) - scalar(emission, 0, 1)) < 3.e-7,
                    'Nominal transmission differs from the registered path')
    if observation['method'].startswith('maya'):
        require(len(ref['sceneMaster']) == 64, 'Unregistered scene')
        n = ref['n'] if 'n' in ref else ref['ior589']
        require(abs(n - fields['ior_589']) < 1.e-5, 'Refractive index differs from the material graph')
    return dict(source=mix['source'], behavior=mix['behavior'], parts=mix['parts'], **mask, **fields)


def droplet_fields(root, source, profiles, host):
    links = read(BASE / 'Drops.json')
    particles = read(root / 'OrraMetal/Resources/ParticleOptics.json')['resources']
    mixtures = {m['source']: m for m in source['mixtures']}
    kinds = {p['behavior']:p for p in host['processes']}
    seen = set()
    for link in links['records']:
        key = link['matter']
        optical = link['optical']
        require(key not in seen and key not in profiles, 'Overlapping liquid observation')
        seen.add(key)
        recipe = mixtures[key]
        record, = [row for row in particles if row['uuid'] == optical]
        data = record['values']
        require(recipe['optical_uuid'] == [{'uuid': optical}] and data['matter'] == key, 'Unbound droplet')
        vehicle = kinds[recipe['behavior']]
        n = scalar(data['ior'], 1., 4.)
        require(abs(vehicle['ior_589'] - n) < 1.e-6, 'Liquid changed index in flight')
        if link['profile'] == 'cellular':
            require(vehicle['mode'] == 'cellular' and any(
                t['component'] == host['blood_chromophore'] for t in recipe['parts']), 'Missing cell phase')
            continue
        require(link['profile'] == 'extinction' and len(recipe['parts']) == 1 and
                len(data['extinctionCm']) == 3 and vehicle['diffuse_m2_kg'] == 0,
                'An extinction-only closure requires a single non-scattering liquid')
        # exp(-k_cm * chord_cm) in Game/Lighting/ParticleLight.metal.
        attenuation = [100. * scalar(c, 0., 1.e4) for c in data['extinctionCm']]
        profiles[key] = dict(source=key, behavior=recipe['behavior'], parts=recipe['parts'],
                             attenuation=True, appearance=True, dispersion=False, dried=False, ior_589=n,
                             aged_ior=n, absorption_fresh_rgb=attenuation, absorption_aged_rgb=attenuation,
                             turbidity_scatter_m=0.)


def issue(source, table):
    require(table['schema'] == 1, 'Unknown lamp data schema')
    host = settings()
    host['processes'] = issue_processes(source)
    rows = {r['source']: r for r in source['mixtures']}
    require(len(rows) == len(source['mixtures']), 'Repeated identity')
    optics = {}
    for observation in table['profiles']:
        key = observation['recipe']['source']
        require(key in rows and key not in optics, 'Unregistered or repeated optical identity')
        optics[key] = optical_record(observation, rows[key], table['notes'])
    expected = {r['source'] for r in source['mixtures'] if not r['optical_uuid']}
    require(optics.keys() == expected, 'Missing or extra optical materials')
    host['optics'] = list(optics.values())
    require(any(r['uuid'] == host['blood_chromophore'] and r['phase'] == 'suspended'
                for r in source['species']), 'Missing cellular load')
    return host


def prove(source, table):
    def rejected(exchange):
        modified = deepcopy(table)
        exchange(modified)
        try:
            issue(source, modified)
        except (ValueError, KeyError):
            return
        raise AssertionError('Invalid optical profile accepted')

    rejected(lambda t: t['profiles'].pop())
    rejected(lambda t: t['profiles'].append(t['profiles'][0]))
    rejected(lambda t: t['profiles'][0]['recipe'].update(behavior=source['rinsing_component_uuid']))
    rejected(lambda t: t['profiles'][0]['recipe']['parts'][0].update(fraction=.5))
    rejected(lambda t: t['profiles'][0]['recipe'].update(optical_uuid=[] if
             t['profiles'][0]['recipe']['optical_uuid'] else [{'uuid': source['rinsing_component_uuid']}]))
    rejected(lambda t: t['profiles'][0]['fields'].update(overlay=.5))
    rejected(lambda t: t['profiles'][0].update(references=[]))
    rejected(lambda t: next(o for o in t['profiles'] if 'absorption_fresh_rgb' in o['fields'])
             ['fields'].pop('absorption_aged_rgb'))
    rejected(lambda t: next(o for o in t['profiles'] if 'absorption_fresh_rgb' in o['fields'])
             ['fields'].update(absorption_fresh_rgb=[math.inf, .3, .6]))
    rejected(lambda t: next(o for o in t['profiles'] if 'transmissionLinear' in o['reference'])
             ['reference'].update(transmissionLinear=[0, 0, 0]))
    rejected(lambda t: next(o for o in t['profiles'] if 'body' in o['reference'])
             ['reference'].update(bodyStop=1.))
    print('Optical exclusions passed 11/11')


# Compiler headers establish which built-in optical reference was used.
# An archive of the art can be reviewed independently. Emitting or comparing
# runtime data also requires an exact, explicitly selected engine checkout.
ENGINE_PREFIX = 'OrraMetal/Engine/'
ENGINE_FILES = {
    'Physics/Thermo/LiquidProperties.hpp', 'Physics/Thermo/LiquidSpecies.h',
    'Physics/Thermo/LiquidSpecies.hpp', 'Config/Physics/Thermo/liquid_properties_config.json',
    'Config/Physics/Thermo/liquid_species_config.json'
}


def check_file(root, relative, expected):
    candidate = (root / relative).resolve(strict=True)
    require(candidate.is_relative_to(root.resolve()) and candidate.is_file() and
            digest(candidate) == expected, 'Source changed ' + relative)


def review(root, audit=False):
    source = recipe['compile_data'](root)
    recipe['validate'](source)
    if audit:
        recipe['prove'](source)
    source = recipe['runtime'](source)
    table = read(BASE / 'Optics.json')
    dependencies = {}
    for path, expected in table['masters'].items():
        if path.startswith(ENGINE_PREFIX):
            dependencies[path[len(ENGINE_PREFIX):]] = expected
        else:
            check_file(root, path, expected)
    require(dependencies.keys() == ENGINE_FILES, 'Incomplete thermodynamic references')
    graphs = recipe['books'](root)
    registered, _, _ = recipe['mounted'](root)
    for row in table['profiles']:
        ref = row['reference']
        group, title = row['recipe']['book'], row['recipe']['title']
        require((group in graphs) == row['method'].startswith('maya'), 'Unregistered graph binding')
        origin = registered[(group, title)] if group in graphs or group == 'LiquidMaterial' else None
        if not {'recipeSHA', 'source_uuid', 'sceneSHA'}.isdisjoint(ref):
            require(origin is not None and ref.get('recipeSHA') == digest(BASE / (group + '.mix')) and
                    ref.get('source_uuid') == row['recipe']['source'] == origin['uuid'] and
                    ref.get('key') == title and ref.get('book') == group, 'Unregistered formula')
        if group not in graphs:
            require('sceneSHA' not in ref, 'Unregistered scene')
            continue
        scene = (graphs[group] / (group + '.ma')).relative_to(root).as_posix()
        graph = registered[(group, title)]
        require(scene in table['masters'] and ref['sceneMaster'] == graph['digest'] and
                ref.get('book', group) == group and ref.get('key', title) == title and
                row['recipe']['source'] == graph['uuid'], 'Unregistered graph')
        if 'transfer' in graph or 'recipeSHA' in ref:
            require(ref['sceneSHA'] == table['masters'][scene] and ref['source_uuid'] == graph['uuid']
                    and ref['key'] == title and ref['book'] == group, 'Unregistered transferred material')
    response = issue(source, table)
    profiles = {p['source']: p for p in response['optics']}
    droplet_fields(root, source, profiles, response)
    response['optics'] = list(profiles.values())
    if audit:
        prove(source, table)
    print('Optical support', dict(Counter(p['method'] for p in table['profiles'])))
    print('Reviewed', len(source['mixtures']), 'formulations with',
          len(response['optics']), 'optical descriptions and',
          sum(bool(r['separation']) for r in source['mixtures']), 'separable carriers')
    return source, response, dependencies


def cook(root, audit=False, engine=None):
    source, response, dependencies = review(root, audit)
    location = root / ENGINE_PREFIX if engine is None else engine
    for path, expected in dependencies.items():
        check_file(location, path, expected)
    return {'fluid_contact_config.json': source, 'fluid_responses_config.json': response}


def publish(configs, directory, verify):
    if not verify:
        directory.mkdir(exist_ok=True, parents=True)
        require(all(not (directory / key).exists() for key in configs), 'Cook into a fresh location')
    for name, data in configs.items():
        path = directory / name
        expected = (json.dumps(data, indent=1, allow_nan=False, ensure_ascii=False) + '\n').encode()
        if not verify:
            with path.open('xb') as output:
                output.write(expected)
        require(path.read_bytes() == expected and read(path) == data, 'Outdated ' + name)
        print(digest(path), name)


def main():
    p = ArgumentParser(description=__doc__)
    p.add_argument('project', type=Path)
    p.add_argument('destination', type=Path, nargs='?')
    p.add_argument('--review', action='store_true', help='review the art and recipes without emitting runtime data')
    p.add_argument('--engine', type=Path, help='the OrraMetal/Engine folder for this build')
    p.add_argument('--verify', action='store_true')
    p.add_argument('--audit', action='store_true')
    args = p.parse_args()
    if args.review:
        if args.destination or args.engine or args.verify:
            p.error('A source review does not take an output directory or engine')
        review(args.project.resolve(), audit=args.audit)
        return
    if not args.destination:
        p.error('The native cook requires a destination')
    publish(cook(args.project.resolve(), audit=args.audit, engine=args.engine), args.destination, args.verify)


if __name__ == '__main__':
    main()
