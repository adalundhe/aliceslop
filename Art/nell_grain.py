"""Physical repeat and orientation of Nell's continuous closed panels."""
from typing import NamedTuple

import numpy as np

from cloth_grain import closed, joined, metrics
from seam_profile import require
from cloth_gore import gored, stitch, grain_error


class Run(NamedTuple):
    tag: int
    first: int
    columns: int
    courses: int
    repeats: int


# Original authoring topology in triangle pairs, including the two
# independent return panels. Leave caps, separate cords and loose trim
# on their authored corners. The front rails describe the warp.
# Nell's velvet band spans t=.601..653. Course 44 at .627 is
# covered on both sides and separates the lower sleeve from its puff.
SLEEVE = (Run(2050, 0, 80, 44, 1), Run(2050, 80*44*2, 80, 47, 2),
          Run(2051, 0, 36, 8, 1))
SKIRT = (Run(514, 0, 396, 77, 9), Run(515, 0, 396, 4, 12),
         Run(771, 0, 348, 48, 6), Run(771, 348*48*2, 348, 4, 8))
PATTERN = {1:SLEEVE, 2:SLEEVE, 7:SKIRT}


def seams(rows, columns, loose_mm):
    """Fit and verify all twelve rails in Art/nell_atelier.py::overskirt."""
    require(len(rows) == 71588 and columns == 348, 'Missing overskirt')
    # Skip the shell and its turned lip, then the two closed braid loops.
    start = 52*columns*2 + 2*(2*(columns+1)*5-4)
    shell = rows[:48*columns*2,:,:3].reshape(48,columns,6,3)
    x = np.vstack((shell[:,:,0], shell[-1:,:,5])).astype('d')
    levels = np.array([1,.981,.966,.945,.922,.892,.861,.834,.796,.754,.699,.646,.589,
                       .534,.47,.416,.357,.303,.249,.198,.142,.093,.053,.027,0])
    levels = np.sort(np.r_[levels,.5*(levels[1:]+levels[:-1])])
    cuts = []
    for side in (-1,1):
        for angle in (.323,.826,1.307,2.18,2.66,3.12):
            # The final section of a tube includes triangular caps.
            body = rows[start:start+45*8,:,:3].reshape(45,4,6,3)
            start += 2*46*4-4
            rings = np.vstack((body[:,:,0], body[-1:,:,5])).astype('d')
            path = rings.mean(1)
            radius = np.linalg.norm(rings-path[:,None], axis=-1)
            # The fitted silk changes section size under the gathering.
            require(abs(radius/.107-1.).max() < .20, 'Invalid silk cord')
            # Match the actual end station and then verify the entire
            # path against the independently authored longitudinal seam.
            column = int(np.linalg.norm(x[0]-path[-1],axis=1).argmin())
            expected = round(columns*(.5+side*angle/(2*np.pi)))
            require(column == expected, 'Moved overskirt braid')
            along = np.stack([np.interp(np.linspace(0.,1.,46), levels, p)
                              for p in x[::-1,column].T],axis=-1)
            gap = np.linalg.norm(along-path,axis=-1)
            require(gap.max() <= .2*loose_mm+radius.max(), 'Missing gore join')
            cuts.append(column)
    return tuple(sorted(cuts))


def pattern(part, rows, labels, rest, material, controls, fields):
    chart = rest.copy()
    changed = np.zeros(len(rest), bool)
    for run in PATTERN.get(part, ()):
        length = run.columns * run.courses * 2
        idx = np.flatnonzero(labels == run.tag)[run.first:run.first+length]
        require(len(idx) == length and not changed[idx].any(), 'Missing or overlapping run')
        changed[idx] = True
        p = rows[idx, :, :3]
        span = material[run.tag & 255][1]
        if run.tag == 771 and run.first == 0:
            cuts = seams(rows[labels == run.tag], run.columns, controls['looseMm'])
            uv, x, diag = gored(p, rest[idx], run.columns, run.courses, span, cuts)
            error = grain_error(p,uv,run.columns,cuts)
            require(error[0] < 20. and error[1] < 34. and error[2] < 15.,
                    'Gore directions detached from the measured rails')
            print('SF01 gore high angular error across warp, broad axis, near stitches',
                  np.round(error,3).tolist())
            fields[idx] = stitch(x, diag, cuts, fields[idx], controls['cordMm'])
        else:
            uv = joined(p, rest[idx], run.columns, run.courses, span, run.repeats)
            closed(uv, run.columns, run.courses)
        before, _ = metrics(p, rest[idx])
        after, area = metrics(p, uv)
        require((area < 0).all() or (area > 0).all(), 'Inverted textile chart')
        require(np.all(after[:2, 2] < 1.6*span) and abs(after[:2, 1]/span - 1.).max() < .17,
                'Physical pattern scale out of range')
        print('SF01 grain', part, run.tag, run.first, length, 'triangles',
              'cm per tile and skew degrees at 10 50 90 percent',
              before.round(2).tolist(), 'to', after.round(2).tolist())
        chart[idx] = uv
    require(np.array_equal(chart[~changed], rest[~changed]), 'Lace or trim chart changed')
    return chart
