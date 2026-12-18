"""Recover Nell's authored curl guides from the two split Chestnut meshes.

All positions and radii are metres in the face armature's local frame.
The returned vertex indices address the original Blender mesh. No scene
state, keys, selections or modifiers are changed during extraction.
"""
import numpy as np


class Guide:
    """The first pin stations follow the head. The side comb also pins its tip.

    centres[rings] + offsets reconstructs every assigned rest vertex. For a
    posed guide rotate each offset by the change in its station's local frame.
    """
    __slots__ = ('name', 'tag', 'centres', 'radii', 'pin', 'tip_pin', 'ids', 'rings', 'offsets')

    def __init__(self, tag, family, pin, xyz, grid, ids, station):
        shell = xyz[grid]
        self.name = f'{family} {int(ids[0])}'
        self.tag = tag
        self.centres = shell.mean(axis=1)
        self.radii = np.linalg.norm(shell-self.centres[:, None], axis=2).max(axis=1)
        self.pin = pin
        self.tip_pin = 4 if tag == 'arch' else 0
        self.ids = ids
        # A short child ends early. Extra rings beyond the core share its
        # final tangent and keep their full 3D offsets, including overhang.
        self.rings = np.minimum(station[ids], len(grid)-1)
        self.offsets = xyz[ids]-self.centres[self.rings]
        if not 2 <= self.pin < len(grid)-1 or self.rings.min() < 0:
            raise ValueError(f'Invalid pin or root station in {self.name}')


def _islands(mesh, rest):
    # Pigment, custom normals and end caps split coincident points. Join
    # exactly coincident positions in the original Basis before skinning.
    _, inverse = np.unique(rest, axis=0, return_inverse=True)
    inverse = inverse.ravel()
    edges = np.empty((len(mesh.edges), 2), 'i')
    mesh.edges.foreach_get('vertices', edges.ravel())
    a, b = inverse[edges].T
    parent = np.arange(inverse.max()+1)
    for _ in range(64):
        x, y = parent[a], parent[b]
        if np.array_equal(x, y):
            break
        np.minimum.at(parent, np.maximum(x, y), np.minimum(x, y))
        parent = parent[parent]
    else:
        raise ValueError('Unresolved split hair sections')
    group = parent[inverse]
    order = np.argsort(group, kind='stable')
    chunks = np.split(order, np.flatnonzero(np.diff(group[order]))+1)
    # The builder emits a core immediately followed by its own children.
    return sorted(chunks, key=lambda ids: ids[0])


def _rest(obj, face):
    mesh = obj.data
    keys = mesh.shape_keys.key_blocks
    rest = np.empty((len(mesh.vertices), 3), 'f')
    keys[0].data.foreach_get('co', rest.ravel())
    shaped = rest.astype(float)
    tmp = np.empty_like(rest)
    for name in ('Crown and temples', 'Rounded hairline', 'Temple contact'):
        key = keys.get(name)
        if key and not key.mute and key.value:
            key.data.foreach_get('co', tmp.ravel())
            shaped += key.value*(tmp-rest)
    basis = np.array(face.matrix_world.inverted() @ obj.matrix_world)
    return rest, shaped @ basis[:3, :3].T + basis[:3, 3]


def _sections(mesh, rest):
    # cast.shell encodes U = j / sides, V = 1 - .007 * station. The lash
    # and brow islands sharing this material have facial UVs instead.
    loops = np.empty(len(mesh.loops), 'i')
    uv = np.empty((len(loops), 2), 'f')
    mesh.loops.foreach_get('vertex_index', loops)
    mesh.uv_layers['Rest'].data.foreach_get('uv', uv.ravel())
    vertex_uv = np.empty((len(rest), 2), 'f')
    vertex_uv[loops] = uv
    u, v = vertex_uv.T
    step = (1.-v)/.007
    station = np.rint(step).astype('i')
    on_grid = np.abs(step-station) < .0001
    parts = []
    for ids in _islands(mesh, rest):
        if not on_grid[ids].all() or station[ids].min() != 0:
            continue
        sides = len(np.unique(u[ids]))
        parts.append((ids, sides, int(station[ids].max())+1))
    return parts, station, u


def _grid(ids, sides, count, station, u):
    # Average each distinct section corner once even at a shading split.
    address = station[ids]*sides + np.rint(u[ids]*sides).astype('i')
    slots, first = np.unique(address, return_index=True)
    if not np.array_equal(slots, np.arange(sides*count)):
        raise ValueError(f'Incomplete lock at vertex {ids[0]}')
    return ids[first].reshape(count, sides)


def _release(line, height, minimum):
    # Clamp through contact, including locks that initially climb uphill.
    below = np.flatnonzero(line[:, 2] < height)
    return max(minimum, int(below[0]) if len(below) else len(line))


def extract(obj, face):
    """Return ordered Guide objects for one Chestnut mesh.

    The separate free curves and feathered roots are outside these meshes.
    The side comb can flex between its two pins. Only the hanging fan
    below the bound crown has movable guide ends on that mesh.
    """
    rest, xyz = _rest(obj, face)
    parts, station, u = _sections(obj.data, rest)
    crown = any(k == 39 and n == 61 for _, k, n in parts)
    guides = []
    i = 0
    long_count = 0
    while i < len(parts):
        ids, k, n = parts[i]
        i += 1
        if crown and (k, n) not in ((14, 29), (10, 34)):
            continue
        grid = _grid(ids, k, n, station, u)
        line = xyz[grid].mean(axis=1)
        children = 0
        if (k, n) == (16, 40):
            inner = long_count < 16
            children = 8 if inner else 24
            tag, family = 'back', 'underlayer' if inner else 'outer wave'
            pin = _release(line, -.005, 5)
            long_count += 1
        elif (k, n) == (16, 31):
            tag, family, children = 'back', 'behind ear', 17
            pin = _release(line, -.005, 3)
        elif (k, n) == (10, 31):
            tag, family, children = 'front', 'face frame', 10
            pin = _release(line, .022, 6)
        elif (k, n) == (12, 33):
            tag, family, children = 'twist', 'nape twist', 11
            pin = _release(line, -.026, 22)
        elif (k, n) == (14, 29):
            tag, family, children = 'crown', 'nape fan', 9
            pin = _release(line, -.003, 21)
        elif (k, n) == (10, 34):
            tag, family, children = 'arch', 'side comb', 13
            pin = 3
        elif k == 3:
            # Preserve the root tangent on loose profile hairs. On the face
            # keep the wet bridges over the orbit and release only free tips.
            if line[0, 0] < 0.:
                tag, family = 'back', 'profile strand'
                pin = _release(line, -.005, 3)
            elif line[-1, 2] < -.045:
                tag, family = 'front', 'cheek strand'
                pin = _release(line, .014, 5)
            else:
                tag, family = 'temple', 'temple curl'
                pin = _release(line, .018, 6)
            if pin >= n-1:
                continue
        else:
            raise ValueError(f'Unexpected section {k} by {n} at {ids[0]}')
        if children:
            stream = parts[i:i+children]
            if len(stream) != children or any(sides != 3 for _, sides, _ in stream):
                raise ValueError(f'Unexpected child strands after {ids[0]}')
            ids = np.concatenate([ids] + [a for a, _, _ in stream])
            i += children
        guides.append(Guide(tag, family, pin, xyz, grid, ids, station))
    return guides
