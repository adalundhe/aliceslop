"""Fit the temporal edges of Nell's globes inside the two lid corners."""
import numpy as np


def install(scene):
    """Add a reversible shape in bind space, upstream of the gaze bones."""
    eyes = scene.objects['head · Cornea']
    face = scene.objects['Nell | Face controls']
    mesh = eyes.data
    name = 'Sclera · temporal clearance'
    if mesh.shape_keys and name in mesh.shape_keys.key_blocks:
        return mesh.shape_keys.key_blocks[name]

    # The sculpt used an 18.18 mm horizontal radius but only 15.18 mm
    # depth. At the end of a glance the rotating flank can pass through
    # the temple. Reserve 9 mm around each axis for the dome, iris and
    # a margin of white, then roll off the outer sclera alone.
    bind = np.array(face.matrix_world.inverted() @ eyes.matrix_world)
    points = np.empty((len(mesh.vertices), 3), 'f')
    mesh.vertices.foreach_get('co', points.ravel())
    y = points @ bind[1, :3] + bind[1, 3]
    left = face.data.bones['Globe.L'].head_local.y
    right = face.data.bones['Globe.R'].head_local.y
    side = np.where(y > (left+right)/2, 1., -1.)
    lateral = side*(y - np.where(side > 0, left, right))
    w = np.clip((lateral-.009)/.0086, 0., 1.)
    correction = -.0019*side*w*w*(3.-2.*w)
    points += correction[:, None]*np.linalg.inv(bind)[:3, 1]

    if not mesh.shape_keys:
        eyes.shape_key_add(name='Basis', from_mix=False)
    key = eyes.shape_key_add(name=name, from_mix=False)
    key.data.foreach_set('co', points.ravel())
    key.value = 1.
    mesh.update()
    eyes.update_tag()
    return key
