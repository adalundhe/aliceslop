"""Nell's low travel, resolved speed on the horizontal axis.

The ankle and whole belt controls serve both gaits. Below the deliberate
speed the upper tracks meet the seated and passing performances. The high
part of each upper track is a new moving phrase. These channels describe
carriage at the measured speed, never time since a button changed.
"""
from orra_phrase import Phrase


def lead(keys, join, slope, *rest):
    """Preserve the low incoming tangent at the final common control.

    Maya's unweighted auto tangent uses the chord across its neighbours.
    Provide one neighbour on that tangent line. Keep the displacement
    and its first derivative continuous at the change of carriage.
    """
    frame, value = keys[-2]
    return (*keys, (join, value + slope * (join - frame)), *rest)


CHANNELS = {
    # Both legs carry the same change of height and fore-aft placement.
    "riseCm": ((0,0), (10,-1.35), (17,-.85), (30,2.3), (44,6.7), (60,10.8)),
    "returnCm": ((0,0), (11,-1.2), (24,-.65), (39,1.65), (60,3.45)),
    # These are world tangent releases, in degrees. Negative brings a
    # tangent farther forward as the boot drives. Lay the lumbar line
    # into the new support. Maintain curvature through the blade level.
    "lumbarUpDeg": lead(((0,0), (12,-.35), (28,.6)), 32, 2.2 / 31,
                        (38,-4.6), (45,-14.8), (53,-24.1), (60,-26.85)),
    "ribsUpDeg": lead(((0,0), (10,-1.45), (18,-.45), (31,4.6)), 33, 13.05 / 28,
                      (38,4.9), (46,-3.1), (53,-8.35), (60,-9.9)),
    "sternumUpDeg": lead(((0,0), (9,-2.25), (18,-.7), (30,7.8)), 33, 23.6 / 28,
                         (39,11.7), (45,8.65), (52,5.05), (60,3.7)),
    "unbankDeg": ((0,0), (15,-.6), (32,2.6), (48,5.7), (60,7.3)),
    "chinDownDeg": ((0,0), (11,-.2), (24,.7), (42,3.6), (60,6.2)),
    # Keep the head's existing optical point. Release the lower neck
    # from the advancing sternum as the leading shoulder passes the knee.
    "neckRelease": lead(((0,0), (13,.006), (27,.029)), 32, .111 / 35,
                        (38,.026), (45,-.037), (53,-.101), (60,-.124)),
    # The clavicles carry the shoulder roots forward. The upper arms
    # return under them on separate arcs. The compressed elbow stays up
    # through turnover. The longer arm makes space below and in front.
    "collarDeg": ((0,0), (12,-.5), (27,1.1), (41,3.8), (60,7.5)),
    "freeBackDeg": lead(((0,0), (13,-1.9), (23,1.7)), 31, 15.3 / 27,
                        (36,8.95), (44,3.9), (53,-.53), (60,-1.6)),
    "farBackDeg": lead(((0,0), (14,-.7), (27,1.3)), 32, 6.5 / 32,
                       (37,.6), (45,-9.75), (54,-17.55), (60,-19.05)),
    "freeLiftDeg": lead(((0,0), (14,-1.5), (30,1.2)), 35, 7.0 / 30,
                        (42,5.05), (54,8.65), (60,9.05)),
    "farLiftDeg": lead(((0,0), (15,.75), (29,3.4)), 34, 9.75 / 31,
                       (41,8.75), (50,10.2), (60,10.85)),
    "swingDeg": lead(((0,0), (13,.5), (25,2.1)), 32, 6.2 / 28,
                     (42,7.65), (51,11.6), (60,13.4)),
}

if __name__ == "__main__":
    Phrase("NellPace", "Nell_LowTravel", "a9ac8069-c1f1-42da-84c9-34dc783f41df", CHANNELS, returns=False).run()

