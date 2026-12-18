#!/usr/bin/env python3
"""Check the directed Blender performance or the interactive portrait preset.

    python3 Tools/check-yard-performance.py --performance
    python3 Tools/check-yard-performance.py --close [path/to/NellYardClose.log]
    python3 Tools/check-yard-performance.py --self-test

Measures camera, control and posed lid telemetry. Visual review is still needed.
The directed take opens on Blender frame 97. Close uses the live eyes throughout.
"""
import argparse
from collections import namedtuple
import math
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1] / "AliceSlop"
HEADER = ROOT / "Source/AliceSlop/OrraWindowData.h"
Look = namedtuple("Look", "source weight subject yaw pitch roll eye_yaw eye_pitch blink jaw lips breath effort")
View = namedtuple("View", "x y z cx cy cz clearance")
SCHEMA = {"LOOK": Look, "VIEW": View}
PORTRAIT_SCHEMA = {
    **SCHEMA,
    "PORTRAIT": namedtuple("Lens", "fov stop left right focus grade"),
    "FIXATION": namedtuple("Fixation", "piece tx ty tz sx sy sz ax ay az"),
    "HEAD_ROT": namedtuple("Head", "w x y z"),
    "LIDS": namedtuple("Lids", "weight lower_l upper_l lower_r upper_r"),
}
FAILURE = re.compile(
    r"NaNs found on Bounds|Ensure condition failed:|Fatal error:|LogTemp: Error:|"
    r"Failed to compile (?:Material|Shader)|Default Material will be used|"
    r"Log(?:ShaderCompilers|Material|Shaders): Error:|Virtual Shadow Map Page Pool overflow|"
    r"Using procedural face|Retaining (?:fitted )?cast (?:hair|hands)", re.I)
TRACKS = dict(yaw=("HeadYawDeg",), pitch=("HeadPitchDeg",), roll=("HeadRollDeg",),
              eye_yaw=("L.AimYawDeg", "R.AimYawDeg"), eye_pitch=("L.AimPitchDeg", "R.AimPitchDeg"),
              blink=("L.Blink",), jaw=("JawOpen",), lips=("LipContact",), breath=("Expansion",))


def check(condition, reason):
    if not condition:
        raise ValueError(reason)


def intervals(frames):
    runs = []
    for i in frames:
        if runs and runs[-1][1]+1 == i:
            runs[-1] = (runs[-1][0], i)
        else:
            runs.append((i, i))
    return runs


def read_log(path, count, schema=SCHEMA):
    rows = {key: {} for key in schema}
    text = path.read_text(errors="replace")
    pattern = re.compile(r"\bYARD_("+"|".join(schema)+r") (\d+) (.*)")
    for line in text.splitlines():
        check(not FAILURE.search(line), line)
        m = pattern.search(line)
        if not m:
            continue
        key, f = m[1], int(m[2])
        values = list(map(float, m[3].split()))
        check(len(values) == len(schema[key]._fields) and all(map(math.isfinite, values)), line)
        check(f not in rows[key], f"duplicate {key} f{f}")
        rows[key][f] = schema[key](*values)
    for key, records in rows.items():
        missing = sorted(set(range(count)) - records.keys())
        check(list(records) == list(range(count)),
              f"{key} unordered or incomplete ({len(records)}/{count} frames), first missing {missing[:5]}")
    if "PORTRAIT" in schema:
        check(re.findall(r"\bYARD_MOTION ([^\r\n]+)", text) == [f"live-course-v2 60 {count}"],
              "expected a current, complete 60 Hz portrait capture")
        membrane = set()
        for frame, vertices, weight, peak in re.findall(
                r"\bYARD_MEMBRANE (\d+) (\d+) (\S+) (\S+)", text):
            sample = (int(frame), int(vertices))
            check(sample not in membrane and float(weight) == 0 and 0 <= float(peak) < math.inf,
                  f"invalid live expression or directed takeover at {sample}")
            membrane.add(sample)
        check(membrane == {(i,n) for i in range(count) for n in (95735,68793)},
              "missing live complexion or lip readback")
    return [[r[i] for i in range(count)] for r in rows.values()]


class Curve(list):
    """Keep independent source controls until after temporal interpolation."""
    def __init__(self, channels, scale=1.):
        self.channels = channels
        self.scale = scale
        super().__init__(scale*sum(samples)/len(channels) for samples in zip(*channels))


def blender_curves():
    # Decode the generated per-channel ranges independently of UE's Read().
    data = HEADER.read_text()
    tables = re.findall(r"\{ // ([.\w]+)\n([\d,\s]+)\},", data)
    tracks = {}
    for name, low, step, index in re.findall(
            r"Out\.([.\w]+) = ([+e.\d-]+)f \+ ([+e.\d-]+)f\*Read\((\d+)\)", data):
        label, packed = tables[int(index)]
        values = [float(low)+float(step)*int(n) for n in re.findall(r"\d+", packed)]
        check(label == name and len(values) == 192, f"channel mismatch for {name}")
        tracks[name] = values
    required = {n for members in TRACKS.values() for n in members}
    check(required <= tracks.keys(), f"missing Blender curves {required - tracks.keys()}")
    return {key: Curve([tracks[n] for n in names], 3.31 if key == "breath" else 1.)
            for key, names in TRACKS.items()}


def interpolate(p, a, b, n, t):
    # Steffen's monotone slopes, evaluated as a cubic Bezier for an
    # independent implementation of the runtime Hermite interpolant.
    def slope(x, y):
        if x*y <= 0.:
            return 0.
        return math.copysign(min(abs(x+y)/2, 2*abs(x), 2*abs(y)), x)
    c, d = a+slope(a-p, b-a)/3., b-slope(b-a, n-b)/3.
    u = 1.-t
    return u**3*a+3.*u*t*(u*c+t*d)+t**3*b


def at(values, source):
    t = min(191., max(0., source-97.))
    i = int(t)
    def sample(v):
        return interpolate(v[max(0, i-1)], v[i], v[min(191, i+1)], v[min(191, i+2)], t-i)
    return values.scale*sum(map(sample, values.channels))/len(values.channels)


def orientations():
    # The seated skull comes from the measured stage quaternion, after
    # controls. Interpolate it before projecting to logged Euler angles.
    text = HEADER.with_name("OrraListeningStage.inl").read_text()
    keys = []
    for row in re.findall(r"^\s*\{FVector\([^)]+\),FQuat\(([^)]+)\)", text, re.M):
        q = tuple(map(float, row.split(',')))
        if keys and sum(x*y for x, y in zip(q, keys[-1])) < 0:
            q = tuple(-x for x in q)
        keys.append(q)
    check(len(keys) == 192, "missing head orientations")
    def angles(source):
        i, t = int(source)-97, source-int(source)
        p, a, b, n = [keys[min(191, max(0, j))] for j in (i-1, i, i+1, i+2)]
        u = 1.-t
        def blend(prev, x, y, nxt):
            enter = (y-prev)*.5 if p != a else 0.
            leave = (nxt-x)*.5 if n != b else 0.
            return x+t*t*(1.+2.*u)*(y-x)+t*u*(u*enter-t*leave)
        q = a if a == b else tuple(map(blend, p, a, b, n))
        norm = math.hypot(*q)
        x, y, z, w = (v/norm for v in q)
        return dict(yaw=math.degrees(math.atan2(2*(w*z+x*y), 1-2*(y*y+z*z))),
                    pitch=math.degrees(math.asin(2*(z*x-w*y))),
                    roll=math.degrees(math.atan2(-2*(w*x+y*z), 1-2*(x*x+y*y))))
    return angles


def opening_weights(look, opening):
    # An earlier envelope released the last ten source frames into a
    # different live pose even when the sampled clock was right.
    for i in opening:
        check(look[i].weight == 1., f"early release at f{i}, weight {look[i].weight:.8f}")


def reference(look, fps, start, path):
    curves = blender_curves()
    angles = orientations()
    head = [angles(r.source) for r in look]
    # Unscripted shoulder phrases use a separate body clock. Read the
    # actual expression influence rather than mistaking it for LOOK.weight.
    weights = {}
    for frame, weight in re.findall(r"\bYARD_MEMBRANE (\d+) \d+ ([\d.]+) ", path.read_text(errors="replace")):
        f, w = int(frame), float(weight)
        check(0 <= w <= 1 and weights.setdefault(f, w) == w, f"conflicting face weights f{f}")
    check(set(weights) == set(range(len(look))), "missing face weight samples")
    # Verify source time separately. Feeding a paused clock to both sides of
    # a curve comparison would incorrectly certify a frozen performance.
    opening = range(min(8*fps, start))
    max_drift, at_frame = max((abs(look[i].source-min(288., 97.+24.*i/fps)), i) for i in opening)
    check(max_drift < .00005, f"source clock drift {max_drift:.6f} frames at f{at_frame}")
    opening_weights(look, opening)
    check(all(weights[f] == 1. for f in opening), "early facial release")
    pure = list(opening)
    print(f"Opening {len(opening)} frames at full weight, worst clock error {max_drift:.4f} Blender frames")
    errors = []
    for key, values in curves.items():
        # Source time is rounded to .00001 frames. Bound the uncertainty
        # by twice the steepest secant, including the fastest saccade.
        slope = max(abs(a-b) for a,b in zip(values, values[1:]))
        angle = key in ("yaw", "pitch", "roll", "eye_yaw", "eye_pitch")
        tolerance = (.001 if angle else .0001) + .000011*slope
        residual = [abs(getattr(r, key)-(h[key] if key in h else at(values, r.source)))
                    for r, h in zip(look, head)]
        err, f = max((residual[i], i) for i in pure)
        print(f"  {key:10} max error {err:.6f} at f{f:<4}  tolerance {tolerance:.6f}")
        if err > tolerance:
            errors.append(key)
        # Partial samples use an unlogged live contribution. Check that
        # every such sample is possible given its weight, including the
        # walking and recovery sections. No claim of exact equality here.
        if not angle:
            for i, r in enumerate(look):
                weight = weights[i]*(1-.88*r.effort) if key == "breath" else weights[i]
                blended = getattr(r, key) - weight*at(values, r.source)
                check(-tolerance-.0001 <= blended <= 1-weight+tolerance+.0001,
                      f"{key} outside possible blend at f{i}")
    check(not errors, f"Blender mismatch on {errors}")
    return curves, pure


def gestures(look, curves, pure, fps):
    # Compare the first half-excursion after the stair cue, independently
    # for eyes and neck. A peak velocity frame alone can move with sampling.
    span = [i for i in pure if 149 <= look[i].source <= 187]
    def crossing(values):
        start = values[0]
        end = min(values)
        check(start-end > 2, "missing stair reaction")
        return next(i for i,v in zip(span, values) if v <= (start+end)/2)
    def lead(measured):
        return tuple(crossing([getattr(look[i], key) if measured else at(curves[key], look[i].source)
                               for i in span]) for key in ("eye_yaw", "yaw"))
    eye, neck = lead(True)
    source_eye, source_neck = lead(False)
    print(f"Stair cue half-excursions, eye f{eye}, head f{neck}, lead {(neck-eye)/fps:.3f}s")
    check(eye < neck and abs(eye-source_eye) <= 1 and abs(neck-source_neck) <= 1, "lost eye lead")
    observed = intervals(i for i, r in enumerate(look) if r.blink >= .5)
    expected = intervals(i for i in pure if at(curves['blink'], look[i].source) >= .5)
    check(expected and [pair for pair in observed if pair[0] in pure] == expected, "blink phase drift")
    for a,b in expected:
        check(max(r.blink for r in look[a:b+1]) > .95, f"incomplete blink at f{a}")
    print(f"Left blink above half closure {observed}, including {len(expected)} authored")
    for key in ("jaw", "lips", "breath"):
        values = [getattr(r, key) for r in look]
        print(f"  {key:10} range {min(values):.4f}..{max(values):.4f}")
    check(max(r.jaw for r in look) < .25, "jaw exceeds quiet performance range")


def portrait_lens(i, lens, view, fixation, head):
    check(abs(lens.fov-20.40795) <= .0001 and abs(lens.stop-2.8) <= .0001
          and abs(lens.grade) <= .0001, f"portrait optics or grade changed at f{i}: {lens}")
    error = abs(lens.focus-min(lens.left, lens.right))
    check(20 < lens.focus < 500 and error <= .01, f"near eye focus error {error:.5f} cm at f{i}")
    # Independently reconstruct the two socket depths from the final skull
    # and the world-space camera. A focus and two stale but consistent samples
    # would otherwise pass even if the shot never tracked the seated head.
    t = min(1., max(0., (i-37)/128))
    yaw = math.radians(166+39*t*t*(3-2*t))
    pitch = math.radians(-2)
    axis = math.cos(pitch)*math.cos(yaw), math.cos(pitch)*math.sin(yaw), math.sin(pitch)
    dot = lambda a, b: sum(x*y for x, y in zip(a,b))
    midpoint = tuple(a-b for a,b in zip(fixation[4:7], view[3:6]))
    depth = dot(midpoint, axis)
    # YARD_HEAD_ROT logs Blender signs. The interocular half-vector is in cm.
    check(abs(math.hypot(*head)-1) < .0001, f"invalid skull quaternion at f{i}")
    w, x, y, z = head.w, -head.x, head.y, -head.z
    half = tuple(3.04519*a-.015*b for a,b in zip(
        (2*(x*y-w*z), 1-2*(x*x+z*z), 2*(y*z+w*x)),
        (2*(x*z+w*y), 2*(y*z-w*x), 1-2*(x*x+y*y))))
    offset = dot(half, axis)
    check(max(abs(depth-offset-lens.left), abs(depth+offset-lens.right)) <= .01,
          f"reported eye planes disagree with final skull and orbit at f{i}")
    # The 62 cm boom plus lens extension stays near 130 cm in this preset.
    # Allow for the settled opening and the one-frame head follow while walking.
    off_axis = math.sqrt(max(0., dot(midpoint,midpoint)-depth*depth))
    check(116 < depth < 142 and off_axis < 10 and view.clearance > .99,
          f"portrait lost its subject at f{i}, depth {depth:.3f} offset {off_axis:.3f} cm")
    return error


def live_portrait(look, view, lenses, fixations, heads, lids):
    errors = [portrait_lens(i, lens, view[i], fixations[i], heads[i]) for i, lens in enumerate(lenses)]
    print(f"Portrait 100 mm f/2.8, Nell AgX, display LUT disabled, maximum near eye focus error {max(errors):.5f} cm")
    # The first free shoulder phrase covers 97–143 inclusive, then releases.
    # Live gaze and blink timing remain independent even at full body weight.
    opening = range(math.ceil(47*60/24))
    opening_weights(look, opening)
    for i in opening:
        check(abs(look[i].source-min(143., 97.+.4*i)) < .00005, f"quiet phrase clock drift at f{i}")
    spans = intervals(i for i,r in enumerate(look) if r.blink >= .5)
    check(spans and max(r.blink for r in look) > .95, "missing live blink")
    check(max(r.jaw for r in look) < .25, "jaw exceeds quiet performance range")
    for i, (r, lid) in enumerate(zip(look, lids)):
        check(lid.weight == 0 and abs(r.eye_yaw) <= 21 and -14 <= r.eye_pitch <= 15,
              f"live gaze overridden or out of range at f{i}")
        left, right = lid.lower_l+lid.upper_l, lid.lower_r+lid.upper_r
        check(-1.5 < min(left,right) and max(left,right) < 14 and abs(left-right) < 3,
              f"invalid lid aperture at f{i}")
        if r.blink < .05:
            check(min(left,right) > 5, f"lid closed without blink at f{i}")
    for a,b in spans:
        if a == 0 or b == len(look)-1:
            continue
        check(max(r.blink for r in look[a:b+1]) > .95 and
              min(max(l.lower_l+l.upper_l, l.lower_r+l.upper_r) for l in lids[a:b+1]) < 1.5,
              f"both lids must close during live blink at f{a}")
    print(f"Live lid closures {spans}, both complexion and lip membranes present")


def movement(look, view, fps, start, stop, *, portrait=False):
    frames = range(len(look))
    for i, (r, v) in enumerate(zip(look, view)):
        check(97 <= r.source <= 288 and all(0 <= a <= 1 for a in (r.weight, *r[8:])),
              f"control out of range at f{i}")
        check(0 <= v.clearance <= 1, f"camera clearance out of range at f{i}")
        if i and abs(r.source-look[i-1].source) > 2:
            check(max(r.weight, look[i-1].weight) < .06, f"source splice while exposed at f{i}")
    steps = [0.] + [math.dist(a[:3], b[:3]) for a,b in zip(view,view[1:])]
    moved = [i for i in frames if steps[i] > .001]
    check(moved and abs(moved[0]-start) <= 1 and stop-2 <= moved[-1] < len(look)-1, "walk timing")
    first, last = moved[0], moved[-1]
    dropped = next((i for i in range(first,last) if look[i].weight < .02), None)
    check(dropped is not None and dropped-first < fps*.5, "idle did not yield to input")
    check(max(r.weight for r in look[dropped:stop]) < .025, "recorded pose returned during walk")
    peak = max(r.effort for r in look[first:])
    check(peak > .08 and look[-1].effort < peak, "no exertion or recovery")
    print(f"Root moves f{first}–{last}, path {sum(steps):.1f} cm, idle below 2% at f{dropped}, "
          f"exertion peak {peak:.4f}, final {look[-1].effort:.4f}")
    tail = look[last+1:]
    high = max(r.weight for r in tail)
    choices = [(i,r.subject) for i,r in enumerate(look) if i and r.subject != look[i-1].subject]
    print(f"Live subject changes {choices}, recovery duration {len(tail)/fps:.2f}s, "
          f"highest returning pose weight {high:.4f}")
    if len(tail) > fps*3:
        check(high > .7, "no return to authored attention after movement")
        resumed = intervals(i for i in frames if i > last and look[i].weight > .5)
        print(f"Returning phrases above half weight {resumed}")
        for key, threshold in (("yaw", 1.), ("eye_yaw", 1.), ("breath", .3), ("jaw", .01)):
            values = [getattr(r,key) for r in tail]
            check(max(values)-min(values) > threshold, f"{key} froze after movement")
            print(f"  {key:10} postwalk range {min(values):.4f}..{max(values):.4f}")
    else:
        print("  Close ends during recovery. Use --performance to check the full return.")
    # Report fast changes and periods at the gaze limits for playback review.
    for key in ("eye_yaw","eye_pitch","yaw","pitch","roll","jaw","breath"):
        ds = [getattr(b,key)-getattr(a,key) for a,b in zip(look,look[1:])]
        peak, f = max((abs(v), i) for i,v in enumerate(ds,1))
        reversal, at_f = max(((abs(b-a), i) for i,(a,b) in enumerate(zip(ds,ds[1:]),1) if a*b < 0),
                             default=(0., None))
        label = f"{reversal:.4f} at f{at_f}" if at_f else "none"
        print(f"  {key:10} peak step {peak:.4f} at f{f:<4}  reversal {label}")
    hits = [i for i,r in enumerate(look) if r.eye_pitch <= -13.999 or r.eye_pitch >= 14.999]
    print("Eye pitch limit frames", intervals(hits))
    distance = [math.dist(v[:2], v[3:5]) for v in view]
    if not portrait:
        check(max(distance) > 1.5*min(distance) > 0, "camera did not pull back")
        if len(tail) > fps*3:
            check(distance[-1] < .5*max(distance), "camera missed the return to close framing")
    camera = [tuple(b-a for a,b in zip(x[3:6], y[3:6])) for x,y in zip(view,view[1:])]
    change, f = max((math.dist(a,b), i) for i,(a,b) in enumerate(zip(camera,camera[1:]),1))
    print(f"Actual camera XY radius {min(distance):.1f}..{max(distance):.1f} cm, "
          f"max velocity change {change:.3f} cm/frame at f{f}, minimum clearance {min(v.clearance for v in view):.3f}")


def self_test():
    import tempfile
    # Opening orbit over a stationary identity head. Projecting the known
    # eye separation analytically keeps this independent of the quaternion code.
    yaw, pitch = math.radians(166), math.radians(-2)
    cp = math.cos(pitch)
    offset = 3.04519*cp*math.sin(yaw)-.015*math.sin(pitch)
    data = dict(LOOK=Look(97,1,0,0,0,0,0,0,0,.03,.44,0,0),
                VIEW=View(0,0,0,-124*cp*math.cos(yaw),-124*cp*math.sin(yaw),155-124*math.sin(pitch),1),
                FIXATION=PORTRAIT_SCHEMA['FIXATION'](0,0,0,0,0,0,155,100,0,0),
                HEAD_ROT=PORTRAIT_SCHEMA['HEAD_ROT'](1,0,0,0),
                LIDS=PORTRAIT_SCHEMA['LIDS'](0,6,4,6,4),
                PORTRAIT=PORTRAIT_SCHEMA['PORTRAIT'](20.40795,2.8,124-offset,124+offset,124-offset,0.))
    lens = data['PORTRAIT']
    def project(record):
        return portrait_lens(0, record, data['VIEW'], data['FIXATION'], data['HEAD_ROT'])
    check(project(lens) < 1e-6, "incorrect portrait fixture")
    def reject(fn, *args):
        try:
            fn(*args)
        except ValueError:
            return
        raise ValueError("invalid portrait passed")
    for changes in (dict(fov=25.8), dict(stop=4), dict(grade=.70),
                    dict(focus=lens.focus+.011), dict(focus=lens.right),
                    dict(left=lens.left+1, right=lens.right+1, focus=lens.focus+1)):
        reject(project, lens._replace(**changes))
    fixture = "YARD_MOTION live-course-v2 60 1\nYARD_MEMBRANE 0 95735 0 .1\nYARD_MEMBRANE 0 68793 0 .1\n"
    fixture += "".join(f"YARD_{key} 0 {' '.join(map(str, row))}\n" for key,row in data.items())
    with tempfile.TemporaryDirectory() as d:
        path = Path(d)/"portrait.log"
        path.write_text(fixture)
        read_log(path, 1, PORTRAIT_SCHEMA)
        reject(read_log, path, 480, PORTRAIT_SCHEMA)
        for bad in (fixture.replace("YARD_PORTRAIT","MISSING"),
                    fixture.replace("68793 0","68793 1"),
                    fixture.replace("60 1","30 1"),
                    fixture+"Failed to compile Material",
                    fixture+"LogShaderCompilers: Error:"):
            path.write_text(bad)
            reject(read_log, path, 1, PORTRAIT_SCHEMA)
    print("Portrait optics, telemetry and 12 rejection checks passed")


def main():
    parser = argparse.ArgumentParser(description=__doc__,formatter_class=argparse.RawDescriptionHelpFormatter)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--performance",action="store_true")
    mode.add_argument("--close",action="store_true")
    mode.add_argument("--self-test",action="store_true")
    parser.add_argument("log",nargs="?",type=Path)
    args = parser.parse_args()
    if args.self_test:
        return self_test()
    close = args.close or (not args.performance and args.log and "Close" in args.log.name)
    label, fps, count, start, stop = ("Close",60,480,141,213) if close else ("Performance",60,1200,540,634)
    path = args.log or ROOT / f"Saved/NellYard{label}.log"
    look, view, *extra = read_log(path,count,PORTRAIT_SCHEMA if close else SCHEMA)
    print(f"{path.name}  {count} matched LOOK/VIEW records at {fps} Hz")
    if close:
        check("NELL_OCIO_READY Linear Rec.709 to sRGB / Nell AgX" in path.read_text(errors="replace"),
              "missing GPU display transform")
        live_portrait(look, view, *extra)
    else:
        curves, pure = reference(look, fps, start, path)
        gestures(look, curves, pure, fps)
    movement(look, view, fps, start, stop, portrait=close)


if __name__ == "__main__":
    try:
        main()
    except (ValueError, OSError, IndexError) as exc:
        sys.exit(f"Performance check failed: {exc}")
