"""Author or reopen Nell's low carriage in Maya 2027 mayapy.

The 60-frame Graph Editor span represents travel from upright to compression.
The engine samples these curves by measured crouch state. A stopped, folded
stance, a moving base and an interrupted rise share this one pose space.
No footage, root relocation, input timing or camera channels are baked.
"""
from orra_phrase import Phrase

# Hand-authored centimetres and degrees. Positive lean is forward.
CHANNELS = {
    # The belt travels first on release. In the hold, the sternum curls
    # over the lead leg, with a long neck and eyes ahead of that knee.
    "dropCm": ((0,0), (11,1.6), (24,6.5), (36,14.9), (49,25.8), (60,30.2)),
    "backCm": ((0,0), (10,.6), (22,2.4), (33,2.9), (46,.35), (55,-1.8), (60,-2.3)),
    "shiftCm": ((0,0), (11,.9), (25,3.4), (39,5.7), (52,5.3), (60,5.1)),
    "driveCm": ((0,0), (16,.42), (38,1.35), (60,2.05)),
    # Load through the knees. Keep the sacrum near the stance line,
    # let the middle back curve, then round the shoulders over it.
    "seatDeg": ((0,0), (11,1.8), (24,4.8), (37,6.2), (49,4.7), (60,3.4)),
    "lumbarDeg": ((0,0), (10,3.6), (24,9.5), (38,13.6), (51,12.9), (60,11.4)),
    "thoraxDeg": ((0,0), (9,7.5), (22,20.3), (36,30.9), (50,36.7), (60,38.2)),
    "inclineDeg": ((0,0), (9,13.3), (21,36.7), (36,58.2), (51,69.2), (60,71.8)),
    "clavicleDeg": ((0,0), (11,1.4), (22,5.1), (34,9.4), (49,13.7), (60,15.3)),
    "neckShare": ((0,0), (10,.065), (23,.186), (35,.304), (49,.39), (60,.419)),
    "strideDeg": ((0,0), (18,.4), (40,.9), (60,1.45)),
    "windDeg": ((0,0), (12,1.9), (35,7.7), (51,10.1), (60,9.5)),
    "bankDeg": ((0,0), (12,-1.1), (29,-6.6), (44,-11.2), (53,-13.6), (60,-12.8)),
    "chinDeg": ((0,0), (10,.1), (26,3.9), (41,8.7), (53,11.5), (60,11.2)),
    # Start the cross-body hand out and forward while the seat lowers.
    # As the ribs round, the elbow passes back. The palm stays below it.
    "openDeg": ((0,0), (9,8.2), (19,17.3), (29,19.9), (40,16.7), (53,11.4), (60,9.8)),
    "freeReachDeg": ((0,0), (9,15.8), (20,38.2), (32,55.4), (45,61.7), (54,65.8), (60,68.4)),
    "freeFoldDeg": ((0,0), (9,12.5), (20,26.8), (33,41.6), (46,54.4), (56,62.4), (60,64.4)),
    # The opposite shoulder opens as a counterweight. Let the elbow
    # stay behind the ribs and the hand trail the open upper arm.
    "outerReachDeg": ((0,0), (13,.8), (30,2.4), (41,9.9), (53,14.2), (60,18.6)),
    "outerOpenDeg": ((0,0), (10,3.7), (24,12.9), (38,18.8), (49,22.1), (56,25.4), (60,26.4)),
    "outerFoldDeg": ((0,0), (14,3.2), (35,13.7), (47,22.6), (56,29.3), (60,31.7)),
    # The rising hand trails the sternum before it floats into rest.
    "fallDeg": ((0,0), (12,-2.2), (27,-7.5), (41,-6.3), (55,-1.6), (60,0)),
    "kneeDeg": ((0,0), (21,3.7), (43,12.1), (60,14.6)),
}

if __name__ == "__main__":
    Phrase("NellLow", "Nell_LowCarriage", "9c4a1866-20ec-4e2f-bdd6-b90958126b26", CHANNELS, returns=False).run()

