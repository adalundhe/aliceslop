#!/usr/bin/env python3
"""Check the final rig for the station 9 forward burst and two ordinary controls."""
import argparse
from itertools import groupby
from pathlib import Path
import math
import runpy

tools = Path(__file__).resolve().parent
logs = runpy.run_path(str(tools / "check-nell-jump-recordings.py"))
jump = runpy.run_path(str(tools / "check-nell-jump.py"))
fold, difference = jump["fold"], jump["difference"]


def require(test, message):
    if not test:
        raise ValueError(message)


def leg(chain, hip):
    # REST is the final post-IK chain relative to the moving root.
    thigh = difference(chain[hip+3:hip+6], chain[hip:hip+3])
    shank = difference(chain[hip+6:hip+9], chain[hip+3:hip+6])
    return (fold(thigh, shank), jump["sagittal"](thigh), thigh[0]+shank[0])


def phases(data):
    def channel(name):
        return [list(map(float, data[name, i, ""].split())) for i in range(480)]
    state, rig, view = map(channel, ("COURSE", "REST", "VIEW"))
    require(all(math.isfinite(v) for frames in (state, rig, view) for row in frames for v in row),
            "nonfinite motion sample")
    flights = [list(frames) for on_ground, frames in groupby(range(480), lambda i: state[i][2]) if not on_ground]
    require(len(flights) == 3, "expected dash, retreat and vertical flights")
    air, retreat, vertical = flights
    start, contact = air[0], air[-1]+1
    require(48 < start < contact < 167 and 203 < retreat[0] < retreat[-1] < 335 < vertical[0],
            "unexpected lift or landing times")
    x = [p[0] for p in view]
    distance = x[contact]-x[start]
    require(state[34][4] == 3 and state[48][4] == 0 and 43 <= len(air) <= 47,
            "missing forward burst, handoff or full flight")
    require(distance > 450 and min(state[i][5] for i in air) > 580 and
            abs(view[contact][2]-view[start-1][2]) < 1, "lost momentum or missed the far deck")
    require(x[retreat[-1]+1] < x[retreat[0]]-180 and abs(x[vertical[-1]]-x[vertical[0]]) < 2,
            "ordinary return or vertical control changed")
    apex = max(air, key=lambda i: view[i][2])
    knees = {i: [leg(rig[i], h) for h in (19, 28)] for i in air}
    # At station 9 Nell runs along +X. Check the same lead side throughout
    # the outward split on the final chains, before either ankle comes back.
    early = list(range(start+6, start+14))
    lead, trail = (19, 28) if rig[early[0]][25] > rig[early[0]][34] else (28, 19)
    def spread(i):
        return rig[i][lead+6]-rig[i][trail+6]
    split = max(early, key=spread)
    require(spread(split) > 78 and all(spread(i) > 62 for i in early)
            and spread(start+16) > 38,
            "the outgoing stride loses its sustained fore-aft ankle split")
    require(all(rig[i][lead+3]-rig[i][trail+3] > 20 and
                rig[i][trail+6]-rig[i][trail] < -23 and
                23 < abs(rig[i][26]-rig[i][35]) < 32 for i in early),
            "missing lead knee, trailing heel or lateral room during the split")
    require(abs(spread(apex+1)) < 15, "split feet must collect for the tuck")
    print(f"Post-IK ankle split {spread(split):.1f} cm at {split}, "
          f"{spread(start+13):.1f} cm at {start+13}, {spread(start+16):.1f} cm at {start+16}")
    # Both legs must qualify on the same consecutive frames. These limits
    # describe this shot in degrees and centimetres, not population norms.
    def sustained(span, predicate, count):
        return any(all(predicate(*sample) for i in span[k:k+count] for sample in knees[i])
                   for k in range(len(span)-count+1))
    require(sustained(list(range(apex-5, apex+6)), lambda bend, lift, reach: bend > 120 and lift > 95, 4),
            "both knees must gather high and tight through the apex")
    require(sustained(list(range(apex+5, contact-1)), lambda bend, lift, reach: bend < 55 and reach > 53, 3),
            "both legs must unfold in front before touchdown")
    reach = max(air, key=lambda i: min(k[2] for k in knees[i]))
    require(apex < reach < contact-2, "feet should be coming back by contact")
    low = min(range(contact, contact+9), key=lambda i: rig[i][21]+rig[i][30])
    require(rig[low][21]+rig[low][30] < rig[contact-2][21]+rig[contact-2][30]-5,
            "no hip absorption at touchdown")
    require(max(abs(float(data["SOLE", i, ""].split()[0])) for i in range(contact, contact+5)) < .5,
            "sole lost the deck during initial weight acceptance")
    print(f"Lift {start}, apex {apex}, reach {reach}, touchdown {contact}, absorb {low}, "
          f"airborne travel {distance/100:.2f} m, return {retreat[0]}–{retreat[-1]+1}, vertical {vertical[0]}–{vertical[-1]+1}")
    for i in (apex, reach):
        print(f"Frame {i} " + ", ".join(f"knee {b:.1f}°, thigh {l:.1f}°, ankle {x:.1f} cm ahead of hip"
                                       for b, l, x in knees[i]))
    return start, contact


def check(path):
    data, _ = logs["records"](path, 11)
    start, contact = phases(data)
    effort = [list(map(float, data["EFFORT", i, ""].split())) for i in range(480)]
    breaths = [list(map(float, data["BREATH", i, ""].split())) for i in range(480)]
    heart, fuel, central, heat, debt, can_pay = zip(*(
        logs["endurance"](data["ENDURANCE", i, ""], i) for i in range(480)))
    # The recorded gate covers physiological cost only. Check it immediately
    # before the actual dash, as frame 34 already includes the charge.
    require(can_pay[33] and .209 < debt[34]-debt[33] <= .21001,
            "dash was unaffordable or did not incur one warm burst debt")
    require(all(0 < debt[i] <= debt[i-1] for i in range(35, contact+42)),
            "linked jump or roll incurred a second charge or erased dash debt")
    require(max(heart) > heart[0]+1 and fuel[-1] < fuel[0] and central[-1] > central[0]
            and heat[-1] > heat[0], "missing endurance response")
    require(effort[-1][2] > .99 and debt[-1] > .1,
            "the short burst reserve should refill while longer-lived debt remains")
    touches = []
    for i in range(480):
        burst, press, linked, remaining = map(float, data["DASH_JUMP", i, ""].split())
        require((burst, press) == (i == 34, i in (48, 203, 335)) and
                press == float(data["INPUT", i, ""].split()[-1]), f"incorrect cues at {i}")
        if i < 167:
            require((remaining > 0) == (48 <= i < start), f"wrong dash loading at {i}")
        running, age, pool, legs, form, breath, uptake, lactate, warmth, flush, paths = effort[i]
        require(running == (34 <= i < 48), f"incorrect running burst at {i}")
        require(linked == (48 <= i < contact+42), f"incorrect long jump state at {i}")
        require((age >= 0) == (contact <= i < contact+42), f"incorrect roll at {i}")
        if age >= 0:
            require(abs(age-(i-contact)/60) < .01, f"roll clock slipped at {i}")
        require(paths == 112 and all(0 <= v <= 1 for v in effort[i][2:-1]+breaths[i]),
                f"invalid exertion or ventilation at {i}")
        if 34 <= i < contact:
            require(abs(pool-.75) < .001, f"linked burst charge at {i}")
        if i % 12 == 0:
            loads = [float(data["FATIGUE", i, str(k)].split()[1]) for k in range(112)]
            require(all(0 <= load <= 1 for load in loads), f"invalid fatigue at {i}")
            if i == 96:
                require(len(set(loads)) > 30, "muscle responses have collapsed")
        if i:
            phase = (breaths[i][1]-breaths[i-1][1]) % 1
            require(abs(phase-breaths[i][0]/60) < .00001, f"breath discontinuity at {i}")
        if ("ROLL_HAND", i, "") in data:
            t, x, y, z, miss = map(float, data["ROLL_HAND", i, ""].split())
            require(.20 < t < .28 and abs(t-age) < .001 and miss < 1., f"missed palm support at {i}")
            touches.append((x,y,z))
    require(len(touches) >= 3 and max(math.dist(touches[0], p) for p in touches) < 1.,
            "missing or sliding lead hand")
    require(max(row[5] for row in effort) > .35 and effort[-1][5] < effort[400][5] and
            effort[-1][9] > .06 and max(row[0] for row in breaths) > breaths[0][0]+.1,
            "missing ventilatory or skin response")
    print(f"Hand contact for {len(touches)} frames, peak breathing rate {max(row[0] for row in breaths)*60:.1f}/min, "
          f"peak flush drive {max(row[9] for row in effort):.3f}")
    print(f"Peak heart rate {max(heart):.1f} bpm, final fuel {fuel[-1]:.3%}, "
          f"central fatigue {central[-1]:.3%}, heat stress {heat[-1]:.3%}, debt {debt[-1]:.1%}, "
          f"next dash cost {'covered' if can_pay[-1] else 'blocked'} before movement checks")
    low, high = logs["flight_wrists"](data)
    print(f"Airborne wrist bend {low:.1f}–{high:.1f}°")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("recording", type=Path)
    check(parser.parse_args().recording)
