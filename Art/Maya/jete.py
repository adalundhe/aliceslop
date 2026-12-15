"""Nell's lateral jeté. The travelling ankle extends and the free leg folds
behind it. Positive lateral values follow the leap on either side. The wrist
paths use the shoulder as origin. No root, support or camera is in this scene.
The matching physical trajectory and load schedule live in Saint Orra.
"""
from orra_phrase import Phrase

# Graph Editor time is normalized to the full effort including the plié
# and recovery. The last pushing foot leaves at 16, first catch near 40.
CHANNELS = {
    # Separate the leading shoe in depth before the rear foot passes it.
    "leadFrontCm": ((0,0), (10,2), (18,8), (25,14.8), (31,15.7), (37,7.8), (43,0), (60,0)),
    "leadSideCm": ((0,0), (11,15), (17,30.5), (21.5,43), (25,32), (28,19.5), (31.5,16.8), (34,19.6), (40,38), (51,0), (60,0)),
    "foldFrontCm": ((0,0), (13,-2), (18,-11), (24,-22.2), (30,-24.6), (35,-21.1), (42,-4.7), (49,0), (60,0)),
    "foldSideCm": ((0,0), (14,-31), (18,-32), (21,-17.2), (25,12.2), (28.5,32.3), (31,34.4), (33.5,32.4), (37,8.5), (41,-3.6), (47,0), (60,0)),
    "foldUpCm": ((0,0), (16,0), (21,4.1), (26,14.9), (30,21.0), (34,18.8), (40,5.6), (45,0), (60,0)),
    # Aim through the instep, reserve enough flex to clear raised treads.
    "leadPointDeg": ((0,0), (11,0), (18,17), (27,27), (33,30), (37,13), (40,0), (60,0)),
    "foldPointDeg": ((0,0), (16,0), (21,22), (28,33), (34,35), (40,14), (44,0), (60,0)),
    "foldOpenDeg": ((0,0), (12,0), (22,9), (29,24), (33,22), (40,7), (45,0), (60,0)),
    # The torso never folds over the reaching leg. Turn toward the opening
    # and arrive with the ribs up before lowering through the receiving hip.
    "inclineDeg": ((0,0), (8,8.6), (14,5.1), (23,-1.1), (30,-1.7), (38,2), (44,10.2), (52,3), (60,0)),
    "bankDeg": ((0,0), (9,6.8), (16,3.9), (25,5.5), (30,5.9), (37,5.2), (43,1.3), (48,-4.6), (60,0)),
    "spotDeg": ((0,0), (6,7), (13,17), (21,27), (30,25), (41,17), (51,3), (60,0)),
    "turnDeg": ((0,0), (8,-6), (17,4), (25,7.5), (33,8), (44,-6.4), (51,-2.7), (60,0)),
    # Two arcs at different levels. Use a longer reach on the low side,
    # preserve soft elbows and let the wrists finish after first touch.
    "leadArmCm": ((0,0), (8,4.6), (14,21), (22,33.8), (28,34.4), (36,32.6), (42,24), (48,4.1), (60,0)),
    "leadHandCm": ((0,0), (7,-3), (14,11.6), (21,35.6), (28,40.4), (34,38.7), (40,32), (47,4.2), (60,0)),
    "leadAheadCm": ((0,0), (8,10), (17,7), (27,1.6), (33,.4), (44,7.7), (50,4), (60,0)),
    "highArmCm": ((0,0), (8,3), (14,17), (19,25.6), (27,14), (31,10.4), (37,15.5), (43,24.5), (50,5), (60,0)),
    "highHandCm": ((0,0), (7,-4.3), (13,7.9), (19,38.6), (25,64.5), (31,76.4), (36,73), (41,62), (48,20.3), (55,2.3), (60,0)),
    "highAheadCm": ((0,0), (8,-7), (15,-11.3), (24,-7.6), (31,-2.5), (40,-9), (46,-8), (54,0), (60,0)),
}

if __name__ == "__main__":
    Phrase("NellJete", "Nell_Jete", "52256988-9d8f-4f03-b143-beb8db7b7f74", CHANNELS).run()

