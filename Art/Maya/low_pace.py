"""Author Nell's low travel in the Maya Graph Editor.

The horizontal axis is resolved ground speed, normalized by LowPace.brisk in the engine.
Vertical values describe the change in carriage across speeds. The depth
curves, supporting feet and overhead clearance remain independent inputs.
"""
from orra_phrase import Phrase

CHANNELS = {
    # Settle into the stalking step first. Lift the belt and let the
    # curve unwind through ribs and sternum well before standing up.
    "riseCm": ((0,0), (10,-1.35), (17,-.85), (30,2.3), (44,6.7), (60,10.8)),
    "returnCm": ((0,0), (11,-1.2), (24,-.65), (39,1.65), (60,3.45)),
    "lumbarUpDeg": ((0,0), (12,-.35), (28,.6), (43,1.85), (60,3.45)),
    "ribsUpDeg": ((0,0), (10,-1.45), (18,-.45), (31,4.6), (46,12.6), (60,17.8)),
    "sternumUpDeg": ((0,0), (9,-2.25), (18,-.7), (30,7.8), (46,22.9), (60,33.1)),
    "unbankDeg": ((0,0), (15,-.6), (32,2.6), (48,5.7), (60,7.3)),
    "chinDownDeg": ((0,0), (11,-.2), (24,.7), (42,3.6), (60,6.2)),
    "neckRelease": ((0,0), (13,.006), (27,.029), (48,.117), (60,.173)),
    # Bring the upper arm back under the socket as the shoulder rises.
    # Open the carrying elbow on a different arc from the free elbow.
    "collarDeg": ((0,0), (12,-.5), (27,1.1), (41,3.8), (60,7.5)),
    "freeBackDeg": ((0,0), (13,-1.9), (23,1.7), (40,13.4), (60,27.3)),
    "farBackDeg": ((0,0), (14,-.7), (27,1.3), (46,5.8), (60,10.9)),
    "freeLiftDeg": ((0,0), (14,-1.5), (30,1.2), (44,5.5), (60,9.8)),
    "farLiftDeg": ((0,0), (15,.75), (29,3.4), (46,10.5), (60,15.5)),
    "swingDeg": ((0,0), (13,.5), (25,2.1), (41,6.7), (60,12.5)),
}

if __name__ == "__main__":
    Phrase("NellPace", "Nell_LowTravel", "a9ac8069-c1f1-42da-84c9-34dc783f41df", CHANNELS, returns=False).run()

