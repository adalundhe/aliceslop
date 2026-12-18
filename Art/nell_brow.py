"""Brow restraint for Quiet. One reversible effort control, no playback script.

The shot's opening pose carries low tonic activation. The live rig rests at
zero. Scale the excursion from that expression with a common bilateral gain
so the original left/right lead, direction and timing remain editable.
"""
import re
from nell_detail import slider

EFFORT = 'Brow effort'
SOURCES = ('Inner brow', 'Brow', 'Brow tail', 'Knit')


def _response(curve, face, neutral):
    d = curve.driver
    rest = {}
    for var in d.variables:
        target = var.targets[0]
        if target.id == face and target.data_path in neutral:
            rest[var.name] = neutral[target.data_path]
    if not rest:
        return False
    if d.type == 'AVERAGE':
        assert len(d.variables) == 1
        original = d.variables[0].name
        d.type = 'SCRIPTED'
    else:
        assert d.type == 'SCRIPTED'
        original = d.expression
    # Evaluate the same channel twice, substituting the reference for ONLY
    # the brow inputs. This leaves blink support on the arch, nose lift on
    # the bridge, and regional skin controls live at every effort setting.
    # Applying the gain after thresholded drivers avoids a second threshold.
    reference = re.sub(r'\b[A-Za-z_]\w*\b',
                       lambda m: rest.get(m.group(),m.group()), original)
    assert reference != original
    expr = f'(1-be)*({reference})+be*({original})'
    assert len(expr) < 255 and 'be' not in d.variables
    var = d.variables.new()
    var.name = 'be'
    var.type = 'SINGLE_PROP'
    var.targets[0].id = face
    var.targets[0].data_path = f'["{EFFORT}"]'
    d.expression = expr
    assert d.is_simple_expression
    return True


def install(scene, shot):
    face = scene.objects['Nell | Face controls']
    frame, sub = scene.frame_current, scene.frame_subframe
    if shot:
        scene.frame_set(scene.frame_start)
    neutral = {}
    for stem in SOURCES:
        for suffix in ('.L','.R'):
            name = stem+suffix
            value = face[name] if shot else 0.
            neutral[f'["{name}"]'] = f'({value:.8g})'
    slider(face, EFFORT, .55,
           'Brow travel on both sides. Zero holds the resting brow and one restores Quiet. Blinks and gaze remain independent.')
    owners = (face, scene.objects['head · Complexion'].data.shape_keys,
              scene.objects['head · Chestnut'].data.shape_keys)
    counts = tuple(sum(_response(fc, face, neutral) for fc in owner.animation_data.drivers)
                   for owner in owners)
    assert counts == (12,12,8), counts
    face.update_tag()
    scene.frame_set(frame, subframe=sub)
