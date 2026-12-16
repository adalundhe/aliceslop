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
    "inclineDeg": ((0,0), (8,7.1), (16,3.9), (25,-1.45), (30,-1.7), (38,1.5), (46,7.4), (52,4.7), (60,0)),
    "bankDeg": ((0,0), (11,3.3), (22,5.3), (30,5.9), (37,5.3), (46,3.9), (54,1.8), (60,0)),
    "spotDeg": ((0,0), (7,8), (15,20), (24,26), (33,24), (42,17), (52,4), (60,0)),
    "turnDeg": ((0,0), (9,-3), (18,3.8), (28,8.2), (36,7.2), (49,1.5), (60,0)),
    # Let the two hands travel on different arcs. The opening hand leads
    # the foot. The high hand floats through the catch, then closes.
    "leadArmCm": ((0,0), (8,4.8), (15,17.7), (22,30.8), (29.5,35.4), (36,34.6), (42,29.2), (49,17.3), (55,5.3), (60,0)),
    "leadHandCm": ((0,0), (6,-2.1), (14,10.5), (21,31.5), (28,42.2), (34,41.2), (40,34), (47,22.5), (55,5.3), (60,0)),
    "leadAheadCm": ((0,0), (9,6.9), (16,10.8), (27,4.1), (34,2.8), (45,10.3), (52,7.1), (60,0)),
    "highArmCm": ((0,0), (8,3.9), (16,15.3), (23,21.5), (31,17.9), (37,16.5), (44,15.3), (50,11.4), (55,5.1), (60,0)),
    "highHandCm": ((0,0), (6,-3.2), (14,6.8), (20,32.1), (27,62.8), (33,76.6), (37,75.9), (41,68.8), (49,37.5), (56,8.4), (60,0)),
    "highAheadCm": ((0,0), (8,-4.5), (14,-11.4), (22,-10.2), (31,.2), (40,3.8), (48,5), (55,2.2), (60,0)),
}

if __name__ == "__main__":
    Phrase("NellJete", "Nell_Jete", "52256988-9d8f-4f03-b143-beb8db7b7f74", CHANNELS).run()

