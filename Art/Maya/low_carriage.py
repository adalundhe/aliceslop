"""Author or reopen Nell's low carriage in Maya 2027 mayapy.

The 60-frame Graph Editor span represents travel from upright to compression.
The engine samples these curves by measured crouch state. A stopped, folded
stance, a moving base and an interrupted rise share this one pose space.
No footage, root relocation, input timing or camera channels are baked.
"""
from orra_phrase import Phrase

# Hand-authored centimetres and degrees. Positive lean is forward.
CHANNELS = {
    "dropCm": ((0,0), (12,4.2), (27,14.7), (42,25.4), (52,32.8), (60,36.4)),
    "backCm": ((0,0), (13,2.6), (34,8.2), (51,11.4), (60,12.9)),
    "shiftCm": ((0,0), (11,.3), (28,2.7), (49,4.46), (60,3.76)),
    "driveCm": ((0,0), (14,.45), (36,1.4), (60,4.15)),
    "seatDeg": ((0,0), (15,1.2), (36,6.3), (60,7.5)),
    "inclineDeg": ((0,0), (11,5.1), (26,15.4), (43,22.6), (50,22.9), (60,19.4)),
    "strideDeg": ((0,0), (18,.8), (40,3.6), (60,9.6)),
    "windDeg": ((0,0), (19,1.4), (37,7.6), (53,13.2), (60,11.8)),
    "bankDeg": ((0,0), (18,1.2), (41,4.8), (60,7.1)),
    "chinDeg": ((0,0), (17,-2.1), (37,-5.1), (53,-2.6), (60,-1.7)),
    "openDeg": ((0,0), (16,6.6), (31,14.5), (42,16.2), (51,8.2), (60,3.2)),
    "freeReachDeg": ((0,0), (11,-3.2), (27,6.4), (45,15.4), (54,24.6), (60,27)),
    "freeFoldDeg": ((0,0), (17,10.2), (29,14.4), (47,6.1), (60,1.4)),
    "outerReachDeg": ((0,0), (11,-3.5), (37,-18), (51,-14), (60,-12)),
    "outerOpenDeg": ((0,0), (17,3.5), (41,19.5), (56,27), (60,26.5)),
    "outerFoldDeg": ((0,0), (14,2.5), (38,12.7), (51,27.8), (60,28.4)),
    "kneeDeg": ((0,0), (24,5.4), (49,14.7), (60,16.8)),
}

if __name__ == "__main__":
    Phrase("NellLow", "Nell_LowCarriage", "9c4a1866-20ec-4e2f-bdd6-b90958126b26", CHANNELS, returns=False).run()

