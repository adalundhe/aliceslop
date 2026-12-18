"""Expression-driven folds on Nell's visible red lip. Sculpt units are mm.

Install after nell_soft_mouth. Reuses the groove paths in nell_face and
nell_dermis without editing either the resting sculpt or its normal map.
Only the outer surface of head · Vermilion gets additional relative keys.
The two gain sliders are independent. At zero they restore the prior rig.
"""
import numpy as np
from mathutils.bvhtree import BVHTree

from nell_admission_fit import add, coordinates
from nell_dermis import grooves
from nell_detail import SIDES, slider
from nell_tissue import ROOF, SILL, driver, fold, g, ramp


def _outer_skin(mesh, points):
    # Both the dry surface and the hidden return are present in this mesh.
    # Sample in skull space once, so the mask follows Nell through a head turn.
    triangles = np.empty((len(mesh.loop_triangles), 3), 'i')
    mesh.loop_triangles.foreach_get('vertices', triangles.ravel())
    tree = BVHTree.FromPolygons(points.tolist(), triangles.tolist(), all_triangles=True)
    exposed = np.zeros(len(points))
    for i, (x, y, z) in enumerate(points):
        if abs(y) >= 18.5 or x < 79.5:
            continue
        hit = tree.ray_cast((110., y, z), (-1., 0., 0.), 34.)[0]
        if hit is not None:
            exposed[i] = 1. - ramp(.1, .6, hit.x - x)
    return exposed


def _fields(points, exposed, sign):
    x, y, z = points.T
    w = abs(y)
    curve = ROOF if sign > 0 else SILL
    margin = sign * (z - 1520. - np.interp(w, np.arange(len(curve)), curve))
    bow = 1530.6 + 1.42*g((w-5.)/3.) - .022*w*w - .63*g(w/3.2)
    border = bow - z if sign > 0 else z - (1512.1 + .018*w*w)
    # Leave the contact strip and the entire face material boundary unchanged.
    ellipse = (y/22.8)**2 + ((z-1522.2)/10.4)**2
    mask = (exposed * ramp(.64, 1.65, margin) * ramp(.10, 1.65, border)
            * (1. - ramp(15.2, 18.5, w)) * (1. - ramp(.70, .86, ellipse))
            * ramp(79.5, 81.4, x))
    t = sign * (z - (1522.45 + .89*g(y/3.) - .80*g((w-8.)/4.2) - .0032*w*w))
    gather, flatten, unfold, slip = np.zeros((4, len(x)))
    for lip, offset, slope, width, length, depth, phase in grooves():
        if lip != sign:
            continue
        d = y - (offset + slope*t + .18*np.sin(t*1.05+phase))
        old = ramp(.5, 2., t) * (1.-ramp(length*.7, length+1., t))
        if width >= .133:
            # Release part of the furrow cut by nell_face.form during stretch.
            # The hairline marks that exist only in the normal map stay intact.
            flatten += 1.18*depth*g(d/(width+.12))*old
        thickness = .21 + .78*width
        # Narrow gathers raise curved banks. A roll recruits the far end of
        # shorter tracks, while the compressed pads deepen nearer the wet edge.
        amount = depth*(.54 + .46*ramp(.07, .18, width))
        body = amount*ramp(.15, 1.45, t)*(1.-ramp(.65*length, length+1.8, t))
        gather += 1.88*body*fold(d, thickness)
        slip -= .62*body*(d/thickness)*g(d/(1.5*thickness))
        tip = g((t-.83*length)/1.56)*ramp(.55, 1.96, t)
        unfold += 1.32*amount*tip*fold(d, thickness*1.15)

    # Small, broad pads displace the creases along the lip as it rolls.
    # Centre the upper pads under the bow and pair the lower swell either
    # side of the centre. The wet edge itself remains under the seal controls.
    swell = g((w-(4.6 if sign > 0 else 6.7))/5.8)
    arc = (margin - 2.45 - .48*swell) / 1.63
    roll = .13*swell*arc*g(arc/1.26)
    return (
        np.column_stack((gather, slip, -.21*sign*gather))*mask[:, None],
        np.column_stack((flatten, .16*slip, -.18*sign*flatten))*mask[:, None],
        np.column_stack((unfold+roll, .41*slip, sign*.105*swell*g(arc)))*mask[:, None],
    )


def install(scene):
    face = scene.objects['Nell | Face controls']
    ob = scene.objects['head · Vermilion']
    rest, points, basis = coordinates(ob, face)
    exposed = _outer_skin(ob.data, points)
    for sign, name in ((1, 'Upper'), (-1, 'Lower')):
        control = name + ' lip folds'
        slider(face, control, .78, 'Local gathering, unfolding and roll on the visible lip.')
        fields = _fields(points, exposed, sign)
        for direction, side in SIDES:
            blend = ramp(-3., 3., direction*points[:, 1])
            def shape(index, action, expression, **inputs):
                delta = (fields[index]*blend[:, None]) @ basis
                key = add(ob, rest, delta, name+' lip '+action+side)
                key.value = 0.
                driver(key, face, expression, gain=control, **inputs)

            # Opposed pulls cancel before they recruit a gather or release.
            # L and R share a smooth region across the central tubercle.
            local = 'Lift' if sign > 0 else 'Depressor'
            tension = dict(r='Round', f='Lip funnel', p='Lip pressure', c='Lip contact',
                           t=name+' tuck', s='Spread'+side, u=local+side, v='Vowel',
                           k='Sibilant')
            strain = ('.91*r+.51*f+.63*max(0,p)+.26*c+.64*t+.29*k'
                      '-1.22*s-(.52*u+.39*v)*(1-c)')
            shape(0, 'gather', 'gain*smoothstep(0,.82,'+strain+')', **tension)
            shape(1, 'stretch', 'gain*smoothstep(0,.70,-('+strain+'))', **tension)
            if sign > 0:
                shape(2, 'turn', 'gain*(1-c)*min(1,max(0,.94*u+1.56*a+.22*v-.79*t))',
                      c='Lip contact', u='Lift'+side, a='Upper curl'+side,
                      v='Vowel', t='Upper tuck')
            else:
                shape(2, 'turn', 'gain*(1-c)*(1-l)*min(1,max(0,1.42*r+.48*u-.79*t))',
                      c='Lip contact', l='Labiodental', r='Lip roll',
                      u='Depressor'+side, t='Lower tuck')
    face.update_tag()
    scene.frame_set(scene.frame_current, subframe=scene.frame_subframe)
