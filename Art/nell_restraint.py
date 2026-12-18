"""Speech dynamics on Nell Arc. Source controls and timing stay editable.

Limit large articulation after the animator's curves and before skinning.
At 1.0 every affected driver returns its original value. At 0.0 leave the
quiet breath, emotional pose and oral contacts. No frame numbers or handlers.
"""
from nell_detail import slider


EFFORT = 'Speech effort'


def _trim(face, curve, gate, amount, **sources):
    # AVERAGE with one variable is the tongue's original jaw follower.
    drv = curve.driver
    if drv.type == 'AVERAGE':
        assert len(drv.variables) == 1
        original = drv.variables[0].name
        drv.type = 'SCRIPTED'
    else:
        assert drv.type == 'SCRIPTED'
        original = drv.expression
    for token, name in dict(effort=EFFORT, seal='Lip contact', **sources).items():
        var = drv.variables.new()
        var.name = token
        var.type = 'SINGLE_PROP'
        var.targets[0].id = face
        var.targets[0].data_path = f'["{name}"]'
    scale = f'(1-(1-effort)*(1-seal)*{amount}*({gate}))'
    if curve.array_index == 2 and 'Cheek.' in curve.data_path:
        assert original == '.00222*v+.00055*b'
        drv.expression = f'.00222*v*{scale}+.00055*b'
    else:
        drv.expression = f'({original})*{scale}'
    assert len(drv.expression) < 255


def install(scene, shot):
    """The dialogue take and live rig share the same response at equal inputs."""
    face = scene.objects['Nell | Face controls']
    slider(face, EFFORT, .72,
           'Reduce large speech movements while retaining lip contact. One restores Arc.')

    # Shared bilateral envelopes keep the two sides in proportion. They only
    # recruit near an articulated sound, leaving an isolated cheek raise alone.
    jaw = ('smoothstep(.095,.36,hinge)', dict(hinge='Jaw open'))
    opening = ('smoothstep(.07,.38,vow+.38*hinge)', dict(vow='Vowel', hinge='Jaw open'))
    rounding = ('smoothstep(.08,.52,rounding+.56*funnel+.43*hiss)',
                dict(rounding='Round', funnel='Lip funnel', hiss='Sibilant'))
    spread = ('smoothstep(.22,1.03,spL+spR)', dict(spL='Spread.L', spR='Spread.R'))
    lift = ('smoothstep(.10,.50,upL+upR)', dict(upL='Lift.L', upR='Lift.R'))
    cheek = ('smoothstep(.20,.80,spL+spR+.63*(upL+upR))', {**spread[1], **lift[1]})

    def limit(curve, envelope, amount):
        _trim(face, curve, envelope[0], amount, **envelope[1])

    # Rotate the jaw and move the tongue base together. Leave the tongue tip
    # and both dental arches under their original contact rig.
    for curve in face.animation_data.drivers:
        path = curve.data_path
        if path == 'pose.bones["Mandible"].rotation_euler':
            limit(curve, jaw, .94)
        elif path in ('pose.bones["Cheek.L"].location', 'pose.bones["Cheek.R"].location'):
            # Preserve the independent blink support on the vertical channel.
            limit(curve, cheek, .61)
    tongue = scene.objects['Nell · Tongue'].data.shape_keys
    for curve in tongue.animation_data.drivers:
        if curve.data_path == 'key_blocks["Jaw following"].value':
            limit(curve, jaw, .94)

    # Scale the paired seam cancellations with their parent shapes so the
    # original lip separation cannot leak into the cheeks during a quiet line.
    rules = {}
    for group, amount, names in (
        (opening, 1., ('Vowel', 'End Vowel')),
        (opening, .67, ('Lower lip roll',)),
        (rounding, .94, ('Round', 'Lip funnel', 'Release lip projection', 'Yield rounded corners')),
        (rounding, .57, ('Sibilant', 'End Sibilant')),
        (spread, .76, ('Spread.L', 'Spread.R')),
        (lift, .74, ('Lift.L', 'Lift.R', 'End lift.L', 'End lift.R')),
        (cheek, .70, ('Muzzle.L', 'Muzzle.R')),
    ):
        for name in names:
            rules[f'key_blocks["{name}"].value'] = (group, amount)
    for part in ('Complexion', 'Vermilion'):
        keys = scene.objects['head · ' + part].data.shape_keys
        for curve in keys.animation_data.drivers:
            if curve.data_path in rules:
                limit(curve, *rules[curve.data_path])
    face.update_tag()
    scene.frame_set(scene.frame_current, subframe=scene.frame_subframe)
