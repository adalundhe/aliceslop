import math
from nell_myology import BODY_KG, CARRIED_KG

# Muscle study. Each fraction describes effective fibre length along one
# line of pull. Combine the remaining series tissue into one slack length.
# See Anatomy/TissueCalibration.md for source measurements and estimates.
#                        fibre strain  delay reflex rise fall (ms)  damping  eccentric
_AXIAL = {
    'Erector':          (.63, .042,    11,   32,    32,  72,        .26,    1.32),
    'Flank':            (.69, .043,    12,   35,    30,  68,        .25,    1.33),
    'Internal oblique': (.71, .045,    13,   37,    27,  63,        .23,    1.36),
    'External oblique': (.67, .046,    14,   38,    25,  60,        .22,    1.38),
    'Multifidus':       (.78, .038,     9,   28,    36,  80,        .29,    1.30),
    'Rectus abdominis': (.77, .044,    14,   40,    28,  65,        .24,    1.35),
}
_LIMB = {
    'GluteMax':         (.64, .043,    15,   38,    24,  59,        .24,    1.43),
    'GluteMed':         (.53, .041,    15,   37,    28,  66,        .26,    1.37),
    'Adductor':         (.60, .044,    16,   39,    26,  62,        .24,    1.39),
    'Iliopsoas':        (.49, .046,    14,   36,    25,  58,        .22,    1.37),
    'Vastus':           (.29, .045,    17,   40,    22,  56,        .21,    1.45),
    'Hamstring':        (.31, .049,    18,   42,    21,  54,        .20,    1.46),
    'RectusFemoris':    (.28, .046,    16,   39,    23,  55,        .23,    1.42),
    'GluteMin':         (.56, .042,    16,   38,    29,  64,        .25,    1.36),
    'TFL':              (.28, .046,    17,   39,    25,  61,        .24,    1.39),
    'Sartorius':        (.78, .045,    16,   41,    27,  58,        .23,    1.35),
    'Brevis':           (.57, .041,    16,   39,    25,  59,        .24,    1.38),
    'Gracilis':         (.66, .044,    17,   42,    26,  63,        .23,    1.39),
    'Fibularis':        (.22, .047,    21,   42,    23,  60,        .20,    1.42),
    'TibPosterior':     (.24, .046,    21,   45,    25,  62,        .21,    1.43),
    'Tibialis':         (.24, .048,    21,   44,    24,  62,        .22,    1.37),
    'Calf':             (.16, .052,    23,   45,    30,  70,        .18,    1.42),
    'Biceps':           (.42, .046,    12,   30,    21,  50,        .21,    1.39),
    'Triceps':          (.36, .045,    12,   31,    20,  49,        .20,    1.40),
    'Deltoid':          (.61, .041,    10,   28,    24,  57,        .23,    1.36),
    'Latissimus':       (.68, .044,    13,   35,    26,  60,        .24,    1.38),
    'Serratus':         (.73, .041,    11,   33,    29,  65,        .25,    1.33),
    'Pectoral':         (.62, .042,    12,   34,    25,  59,        .26,    1.39),
    'PecMinor':         (.65, .043,    11,   31,    27,  64,        .25,    1.36),
    'Rhomboid':         (.70, .042,    12,   34,    30,  68,        .28,    1.35),
    'Subscapularis':    (.59, .040,    10,   31,    25,  63,        .24,    1.41),
    'Infraspinatus':    (.62, .042,    11,   32,    27,  65,        .25,    1.42),
    'Supraspinatus':    (.54, .038,    10,   29,    24,  59,        .27,    1.39),
    'Levator':          (.67, .041,    11,   30,    28,  64,        .27,    1.35),
    'Trapezius':        (.69, .044,    11,   32,    29,  67,        .26,    1.37),
    'Brachialis':       (.54, .044,    12,   31,    24,  54,        .22,    1.38),
    'Coracobrachialis': (.65, .042,    11,   33,    26,  58,        .23,    1.34),
    'Forearm':          (.31, .048,    17,   40,    19,  47,        .20,    1.37),
    'SCM':              (.70, .042,     9,   28,    25,  57,        .27,    1.32),
}
# Effective motor properties are animation estimates, not recorded EMG.
_WALL = {
    'Transversus inferior': (.73,.041,14,36,30,68,.24,1.33),
    'Transversus middle':   (.76,.042,12,35,28,65,.24,1.34),
    'Transversus superior': (.74,.042,11,32,27,62,.23,1.35),
}

def update(path, data):
    if not path.is_file() or path.read_text(encoding='utf-8') != data:
        path.write_text(data,encoding='utf-8')

_FIELDS = ('Delay', 'Reflex', 'Rise', 'Fall', 'MuscleKg', 'TendonKg', 'PeakN',
           'OptimalM', 'SlackM', 'StiffNPerM', 'DampingNsPerM', 'Eccentric')


def _paths():
    for groups in (_AXIAL, _LIMB, _WALL):
        for label, params in groups.items():
            for side in ('.L', '.R'):
                if label == 'Multifidus':
                    for end in range(3, 18):
                        yield f'{label}{side}.{end:02d}', params
                else:
                    yield label + side, params


def _unit(obj, rest_mm, params):
    # Blender's closed, outward-wound guides are already in local metres.
    mesh = obj.data
    mesh.calc_loop_triangles()
    xyz = [v.co for v in mesh.vertices]
    length = float(rest_mm) * .001
    expected = float(obj["volume_ml"]) * 1.e-6
    volume = math.fsum(xyz[i].dot(xyz[j].cross(xyz[k])) for i, j, k in
                       (tri.vertices for tri in mesh.loop_triangles)) / 6
    if not (.01 < length < .9
            and math.isclose(volume, expected, rel_tol=.002)
            and math.isclose(length, obj['rest_mm'] * .001, rel_tol=1e-6)
            and volume > 0):
        raise ValueError(f'{obj.name}: invalid bind dimensions or volume {length, expected, volume}')

    fraction, strain, delay, reflex, rise, fall, damping, eccentric = params
    if not (0 < fraction < 1 and .03 <= strain <= .06 and 0 < damping < 1
            and 8 <= delay <= 26 and 25 <= reflex <= 70 and delay < reflex
            and 18 <= rise <= 40 and 45 <= fall <= 84 and 1.2 <= eccentric <= 1.55):
        raise ValueError(f'{obj.name}: invalid muscle parameters {params}')

    length = float(obj.get("arc_mm", rest_mm)) * .001
    optimal = length * fraction
    slack = length - optimal
    # At the same tension F, V = (F / muscle stress) Lf + (F / tendon stress) Lt.
    tension = 268_000.0
    tendon_stress = 1.2e9 * strain
    peak = volume / (optimal / tension + slack / tendon_stress)
    muscle = 1060.0 * optimal * peak / tension
    tendon = 1120.0 * slack * peak / tendon_stress
    k = peak / (strain * slack)
    if obj.name.startswith('Calf.'):
        # External Achilles stiffness differs from total series length.
        k = 230000.0 * (BODY_KG/54.)**(1./3.)
        strain = peak/(slack*k)
    c = 2 * damping * math.sqrt(k * (muscle + tendon / 3))
    values = (delay * .001, reflex * .001, rise * .001, fall * .001,
              muscle, tendon, peak, optimal, slack, k, c, eccentric)
    if not (all(math.isfinite(x) and x > 0 for x in values)
            and math.isclose(optimal + slack, length)
            and math.isclose(muscle / 1060 + tendon / 1120, volume)
            and math.isclose(k * slack * strain, peak)):
        raise ValueError(f'{obj.name}: inconsistent SI calibration {values}')
    return values


def export(art, objects):
    """Write SI parameters on all bind guides and in OrraMuscle's exact path order."""
    paths = list(_paths())
    if len(objects) != 112 or len(paths) != 112:
        raise ValueError(f'Expected 40 axial, 66 limb and neck, 6 deep wall paths, found {len(objects)}')
    samples = []
    for (obj, _, rest), (name, params) in zip(objects, paths):
        if obj.type != 'MESH' or obj.name != name:
            raise ValueError(f'Expected muscle mesh {name}, found {obj.name}')
        samples.append((obj, _unit(obj, rest, params)))

    rows = []
    for obj, values in samples:
        for key, value in zip(_FIELDS, values):
            obj[key] = value
        rows.append('{' + ','.join(map(repr, values)) + '}')
    lines = ['// Generated by Art/nell_muscle_rig.py. SI units, Night bind.',
             '#pragma once', 'namespace OrraTissue {',
             f'inline constexpr double BodyKg={BODY_KG}, CarriedKg={CARRIED_KG};',
             'struct FUnit { double ' + ', '.join(_FIELDS) + '; };',
             'inline constexpr FUnit Axial[40] = {']
    for i in range(40):
        lines.append(f'    {rows[i]}, // {samples[i][0].name}')
    lines.extend(['};', 'inline constexpr FUnit Limb[33][2] = {'])
    for i in range(40, 106, 2):
        lines.append(f'    {{{rows[i]}, {rows[i+1]}}}, // {samples[i][0].name[:-2]}')
    lines.extend(['};','inline constexpr FUnit Wall[3][2] = {'])
    for i in range(106,112,2):
        lines.append(f'    {{{rows[i]}, {rows[i+1]}}}, // {samples[i][0].name[:-2]}')
    lines.extend(['};', '}'])
    update(art.parent / 'AliceSlop/Source/AliceSlop/OrraTissueData.h','\n'.join(lines)+'\n')
