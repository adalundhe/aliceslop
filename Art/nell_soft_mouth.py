"""Local overlap correctives for Nell's detailed rig. No shot timing dependencies."""
import numpy as np

from nell_admission_fit import add, coordinates
from nell_detail import SIDES, slider
from nell_tissue import ROOF, SILL, driver, fold, g, ramp


def _surface(ob, face):
    # Use identical fields across the boundary between lip and cheek materials.
    rest, points, basis = coordinates(ob, face)
    x, y, z = points.T
    w = abs(y)
    sill = np.interp(w, np.arange(len(SILL)), SILL)
    roof = np.interp(w, np.arange(len(ROOF)), ROOF)
    h = z - 1520. - .5 * (sill + roof)
    front = ramp(42., 71., x) * ramp(1497., 1509., z) * (1. - ramp(1537., 1547., z))

    def layer(name, delta, expression, **channels):
        key = add(ob, rest, delta @ basis, name)
        key.value = 0.
        driver(key, face, expression, **channels)

    def field(mask, dx, dy=0., dz=0.):
        return np.column_stack((mask * dx, mask * dy, mask * dz))

    def original(name):
        k = ob.data.shape_keys.key_blocks[name]
        p = np.empty_like(rest)
        k.data.foreach_get('co', p.ravel())
        return ((p.astype(float) - rest) * 1000.) @ basis.T

    # A distinction between upper and lower margins belongs inside the oral
    # aperture. The original shapes carried a depth step out into the cheeks.
    # Subtract their exact split offsets and replace with continuous cheek fields.
    outer = front * ramp(18.8, 21.6, w)
    taper = 'Lip seam taper'
    core = g(h / 7.9) * g((w / 23.) ** 2)
    flank = g((w - 18.) / 9.4) * g(h / 7.4)
    side = np.tanh(y / 4.)
    grain = g((w - 10.) / 7.2) * g(h / 9.2)
    pad = g((z - 1510.) / 9.) * g(y / 20.)
    layer('End lip seam', -outer[:, None] * original('Lip seam'), 'a', a=taper)
    for name, restored in (
        ('Vowel', field(outer, -.61 * pad, -.48 * side * flank, -1.43 * pad - .63 * flank)),
        ('Labiodental', field(outer, -1.09 * pad, 0., .72 * pad)),
        ('Sibilant', field(outer, .81 * core, -.74 * side * flank)),
    ):
        layer('End ' + name, restored - outer[:, None] * original(name),
              'a*v*(1-c)', a=taper, v=name, c='Lip contact')

    # Round and funnel both draw the corners together and advance the wet edge.
    # Let a lone rounded vowel retain most of its shape. Cross-feed more strongly
    # during overlapping actions. Leave the jaw, seal and lip heights untouched.
    soft = 'Lip softness'
    layer('Release lip projection', field(front, -2.25 * core - .42 * flank),
          'a*(1-c)*(1-.72*l)*min(1,.38*r+.36*r*r+.88*max(0,f)+.19*s+.13*v*r)',
          a=soft, c='Lip contact', l='Labiodental', r='Round',
          f='Lip funnel', s='Sibilant', v='Lip roll')
    layer('Yield rounded corners', field(front, 0., side * (2.22 * flank + .88 * grain)),
          'a*(1-c)*min(1,.42*r+.32*r*r+.71*max(0,f)+.22*s)',
          a=soft, c='Lip contact', r='Round', f='Lip funnel', s='Sibilant')

    for sign, suffix in SIDES:
        mask = front * ramp(5., 13., sign * y)
        trim = 'Corner softness' + suffix
        # Retain the broad upper cheek and ala movement under the lifted lip.
        ala = g((w - 13.) / 7.7) * g((z - 1539.) / 9.)
        cheek = g((w - 27.) / 14.) * g((h - 3.) / 12.)
        skin = field(outer * (sign * y > 0), .68 * ala + .57 * cheek,
                     sign * (.7 * ala - .37 * cheek), 1.52 * ala + 1.08 * cheek)
        layer('End lift' + suffix, skin - outer[:, None] * original('Lift' + suffix),
              'a*v*(1-c)', a=taper, v='Lift' + suffix, c='Lip contact')

        # Three actions used to deepen the same pocket. Ease the dimple while
        # retaining the original height, lateral smile and corner asymmetry.
        pocket = g((w - 23.) / 5.) * g((z - 1522.) / 5.)
        layer('Support mouth corner' + suffix, field(mask, 1.34 * pocket),
              'a*max(0,s)*(1-.22*max(0,u))',
              a=trim, s='Smile crease' + suffix, u='Corner' + suffix)
        dimple = fold(w - 24. - .17 * h, 1.37) * g(h / 5.)
        layer('Ease spread crease' + suffix,
              field(mask, -.36 * dimple + .24 * flank, -sign * .81 * flank),
              'a*max(0,s)*(1-c)', a=trim, s='Spread' + suffix, c='Lip contact')
        lift = fold(w - (23.6 - .39 * h), 1.74) * g((h - 10.) / 11.)
        layer('Ease upper lip crease' + suffix, field(mask * (1. - outer), -.58 * lift),
              'a*max(0,l)*(1-c)', a=trim, l='Lift' + suffix, c='Lip contact')
        groove = fold(w - 22. + .39 * (z - 1534.), 1.9) * g((z - 1535.) / 9.)
        bulk = g((w - 29.) / 14.) * g((z - 1538.) / 15.)
        layer('Ease cheek junction' + suffix,
              field(mask, -.72 * groove - .23 * bulk, -sign * (.29 * groove + .32 * bulk), -.59 * bulk),
              'a*max(0,m)', a=trim, m='Muzzle' + suffix)


def _fine_lines(ob, face):
    # Only the fourth packed height channel carries perioral grooves.
    tree = ob.data.materials[0].node_tree
    for _, suffix in SIDES:
        cheek = tree.nodes['Cheek roll' + suffix]
        socket = cheek.inputs[0]
        source = socket.links[0].from_socket
        gain = tree.nodes.new('ShaderNodeMath')
        gain.name = gain.label = 'Perioral relief' + suffix
        gain.operation = 'MULTIPLY'
        gain.location = (cheek.location.x - 210., cheek.location.y - 172.)
        tree.links.new(source, gain.inputs[0])
        tree.links.new(gain.outputs[0], socket)
        control = gain.inputs[1]
        control.default_value = 1.
        d = control.driver_add('default_value').driver
        d.type = 'SCRIPTED'
        var = d.variables.new()
        var.name = 'soft'
        var.type = 'SINGLE_PROP'
        var.targets[0].id = face
        var.targets[0].data_path = '["Corner softness' + suffix + '"]'
        d.expression = '1-.68*soft'


def install(scene):
    """At zero the four new controls restore the earlier response."""
    face = scene.objects['Nell | Face controls']
    slider(face, 'Lip seam taper', 1.,
           'Blend upper and lower lip movement into continuous skin beyond the mouth.')
    slider(face, 'Lip softness', .74,
           'Relax the forward push and narrowing of overlapping rounded sounds.')
    for _, suffix in SIDES:
        slider(face, 'Corner softness' + suffix, .78,
               'Soften local folds at the lip corner while preserving cheek lift.')
    for name in ('Complexion', 'Vermilion'):
        _surface(scene.objects['head · ' + name], face)
    _fine_lines(scene.objects['head · Complexion'], face)
    face.update_tag()
    scene.frame_set(scene.frame_current, subframe=scene.frame_subframe)
