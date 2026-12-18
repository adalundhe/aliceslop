"""Blender -b Art/Nell-Night-Listening.blend -P Art/export_yard_hands.py

Re-anchor Night's hands at Nell's game wrist, preserving her distinct relaxed
left and curled right grips. Author a sidecar, never rewrite the cast source.
"""
from pathlib import Path
import struct
import zlib

import bpy
import numpy as np


GAME = Path(__file__).resolve().parents[1] / 'AliceSlop'
ART = GAME / 'Content' / 'Orra'
SCENE = bpy.context.scene
BODY = SCENE.objects['Nell · Performance']
NAMES = ('Thumb', 'Index', 'Middle', 'Ring', 'Little')
ROWS, SIDES, NAIL = 93, 40, 19 * 17
STRIDE = ROWS * SIDES + NAIL


def fetch(items, key, size=1, dtype='f'):
    values = np.empty(len(items)*size, dtype)
    items.foreach_get(key, values)
    return values.reshape(-1, size) if size > 1 else values


def cast():
    raw = (ART / 'cast.orra').read_bytes()
    if raw[:4] == b'ORZ1':
        raw = zlib.decompress(raw[8:])
    assert raw[:4] == b'ORR2'
    offset = 8
    arms = {}
    for _ in range(struct.unpack_from('<I', raw, 4)[0]):
        name, part, n, flags = struct.unpack_from('<32s16sII', raw, offset)
        offset += 56
        if name.rstrip(b'\0') == b'nell' and part.startswith(b'arm'):
            assert flags == 1
            pts = np.frombuffer(raw, '<f4', n * 10, offset).reshape(n, 10)
            tags = np.frombuffer(raw, '<u2', n // 3, offset + 40*n).repeat(3)
            arms[chr(part[3])] = (pts, tags)
        offset += 40*n + (2*(n//3) if flags & 1 else 0) + (8*n if flags & 2 else 0)
    assert set(arms) == {'L', 'R'}
    return arms


def unit(v):
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1.e-12)


class Hand:
    def obj(self, suffix):
        return SCENE.objects['arm' + self.side + ' · ' + suffix]

    def __init__(self, side, source):
        self.side = side
        self.source, self.tags = source
        m = self.obj('Kid leather').data
        index = fetch(m.loops, 'vertex_index', dtype='i')
        ref = fetch(m.vertices, 'co', 3).astype('d') * 100
        mask = (self.tags & 255) == 6
        corners = self.source[mask, :3] * [1, -1, 1]
        original = np.empty_like(ref)
        original[index] = corners
        assert np.array_equal(original[index], corners)
        motions = np.empty(len(ref), 'i')
        motions[index] = self.tags[mask] >> 8
        self.palm = motions == 0
        # Register against rigid palm points. Reject the old finger
        # openings and any forearm-influenced leather at the cuff.
        self.wrist = np.array([8.015, 26.673 * (1 if side == 'L' else -1), 88.668])
        self.origin = np.array(BODY.data.bones['hand.' + side].head_local) * 100
        a, b = ref - self.origin, original - self.wrist
        accepted = self.palm
        for _ in range(12):
            u, _, vh = np.linalg.svd(a[accepted].T @ b[accepted])
            r = u @ vh
            error = np.linalg.norm(a @ r - b, axis=1)
            accepted = self.palm & (error <= np.quantile(error[self.palm], .39))
        assert np.linalg.det(r) > .999 and np.median(error[self.palm]) < .001
        print(side, 'median rigid registration residual mm', 10 * np.median(error[self.palm]))
        self.rotation = r * [1, -1, 1]
        self.wrist[1] *= -1
        self.joints()

    def to_game(self, points):
        return (100 * points - self.origin) @ self.rotation + self.wrist

    def joints(self):
        # These are the same diametrically opposed rays and crease stations
        # that define the Night rig in nell_hand_pose.landmarks.
        skin = self.obj('Skin').data
        rest = fetch(skin.vertices, 'co', 3).reshape(5, STRIDE, 3)
        rings = self.to_game(rest[:, :ROWS * SIDES].reshape(5, ROWS, SIDES, 3))
        centres = rings.mean(2)
        dorsal = unit(rings[:, :, 0] - rings[:, :, SIDES // 2])
        self.positions = np.empty((5, 4, 3))
        self.dorsal = np.empty_like(self.positions)
        for i, digit in enumerate(NAMES):
            knots = [0, 53, 92, 92] if i == 0 else [0, 36, 64, 92]
            self.positions[i] = centres[i, knots]
            self.dorsal[i] = dorsal[i, knots]
            names = ('Base', 'Tip') if i == 0 else ('Base', 'Middle', 'Tip')
            for j, joint in enumerate(names):
                bone = BODY.data.bones[digit + ' ' + joint + '.' + self.side]
                pair = self.to_game(np.array([tuple(bone.head_local), tuple(bone.tail_local)]))
                assert np.max(abs(pair - self.positions[i, j:j+2])) < .001
        assert np.max(abs(np.linalg.norm(self.dorsal, axis=2) - 1)) < .0001

    def geometry(self, name):
        obj = self.obj(name)
        mesh = obj.data
        original = fetch(mesh.vertices, 'co', 3).astype('d')
        shaped = original.copy()
        static = {'Finger cuff pressure', 'Nell · Interphalangeal skin',
                  'Oval free edge', 'Proximal taper', 'Turned under the palm',
                  'Set creases', 'Inset after fitting', 'Recessed leather edge',
                  'Broken-in leather'}
        for key in mesh.shape_keys.key_blocks:
            if key.name in static:
                assert abs(key.value - 1.) < 1.e-5
                shaped += fetch(key.data, 'co', 3) - fetch(key.relative_key.data, 'co', 3)
        mesh.calc_loop_triangles()
        faces = fetch(mesh.loop_triangles, 'vertices', 3, 'i')
        pigment = fetch(mesh.color_attributes['Pigment'].data, 'color', 4)[:, :3].copy()
        motion = np.zeros(len(original), 'i')
        surface = np.full(len(original), 6, 'i')

        def profile(points):
            # The game port reflects Y, so outward normals use the opposite
            # cross product to the winding of the original Blender triangles.
            a, b, c = faces.T
            normals = np.zeros_like(points)
            area = np.cross(points[c]-points[a], points[b]-points[a])
            for ids in (a, b, c):
                np.add.at(normals, ids, area)
            return unit(normals)

        p = self.to_game(shaped)
        if name == 'Skin':
            index = np.arange(len(original))
            motion[:] = 10 + index // STRIDE
            surface[:] = np.where((index % STRIDE) < ROWS*SIDES, 5, 9)
            # Transfer the embedded crease core in addition to the broad
            # interphalangeal shoulder geometry. Omit animation strain.
            def attribute(key):
                return fetch(mesh.attributes[key].data, 'vector', 3)
            def crease(arc, depth, radii):
                return np.sum(attribute(depth) / (1. + (attribute(arc) / radii)**2), axis=1)
            lines = crease('Knuckle arcs', 'Knuckle depth', [.20, .226, .184])
            lines += crease('Fold branches', 'Branch depth', [.13, .155, .147])
            p -= profile(p) * (.0138 * .73 * lines[:, None])
            blood = fetch(mesh.attributes['Knuckle flush'].data, 'value')
            pigment *= 1. + blood[:, None] * np.array([.032, -.036, -.048])
        elif name == 'Leather fingers':
            # Each sleeve starts with a 106 by 80 continuous tube. Its seam
            # and stitching follow it in vertex order, in unequal quantities.
            active = np.zeros(len(original), 'i')
            np.add.at(active, faces.min(1), 1)
            np.add.at(active, faces.max(1), -1)
            breaks = np.r_[0, np.flatnonzero(active.cumsum() == 0)+1]
            starts = breaks[:-1][np.diff(breaks) == 106*80]
            assert len(starts) == 5 and starts[0] == 0
            motion[:] = 9 + np.searchsorted(starts, np.arange(len(original)), side='right')
        else:
            assert name == 'Fitted palm'  # includes the thumb saddle
        tags = (motion << 8) | surface
        assert np.all(tags[faces] == tags[faces[:, :1]])
        assert np.isfinite(p).all() and np.max(np.linalg.norm(p-self.wrist, axis=1)) < 21.
        normal = profile(p)
        assert np.min(np.linalg.norm(normal, axis=1)) > .99
        print(self.side, name, len(original), 'vertices', len(faces), 'triangles')
        return p, normal, pigment, faces, tags[faces[:, 0]]

    def pack(self):
        groups = [self.geometry(n) for n in ('Skin', 'Leather fingers', 'Fitted palm')]
        offset = 0
        for p, _, _, faces, _ in groups:
            faces += offset
            offset += len(p)
        p, n, c, f, tags = (np.concatenate(x) for x in zip(*groups))
        assert len(p) < 100000 and f.max() < len(p)
        assert set(np.unique(tags >> 8)) == {0, 10, 11, 12, 13, 14}
        return b''.join([struct.pack('<III', len(self.source), len(p), len(f)),
                         p.astype('<f4').tobytes(), np.rint(n * 32767).astype('<i2').tobytes(),
                         np.rint(np.clip(c, 0., 1.) * 255.).astype('u1').tobytes(),
                         f.astype('<i4').tobytes(), tags.astype('<u2').tobytes()])


def write_header(hands):
    target = GAME / 'Source' / 'AliceSlop' / 'OrraHandData.h'
    lines = ['#pragma once', '#include "CoreMinimal.h"', '',
             '// Generated by Art/export_yard_hands.py from the Night ring centres.',
             '// UE cm. L, R / thumb to little / base, middle, distal, end.',
             '// Thumb uses base, IP, end, end. Dorsal points towards the nail.',
             'namespace OrraHand', '{']
    for field in ('Positions', 'Dorsal'):
        lines += ['    inline const FVector ' + field + '[2][5][4] = {']
        for h in hands:
            lines += ['        { // ' + h.side]
            for label, digit in zip(NAMES, getattr(h, field.lower())):
                vectors = ['FVector(%.7f,%.7f,%.7f)' % tuple(v) for v in digit]
                lines += ['            {' + ','.join(vectors) + '}, // ' + label]
            lines += ['        },']
        lines += ['    };']
    content = '\n'.join(lines + ['}', ''])
    if not target.exists() or target.read_text() != content:
        target.write_text(content)


def export():
    source = cast()
    hands = [Hand(side, source[side]) for side in 'LR']
    write_header(hands)
    data = b'NH01' + b''.join(h.pack() for h in hands)
    packed = struct.pack('<I', len(data)) + zlib.compress(data, 4)
    (ART / 'nell_hands.orra').write_bytes(packed)
    print('Night hands', len(packed), 'bytes')


if __name__ == '__main__':
    export()
