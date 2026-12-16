"""Nell's upper return. Maya 2027, in local centimetres and degrees.

The first thirty frames shape the approach, the following thirty release
the weight. Phase is normalized. The gesture and held contact own time in
the game. The shoulder, spine and carried objects share the original rig.
"""
from orra_phrase import Phrase


# Her seat starts accepting weight before either arm crosses the face.
# The column inclines over the feet. The two sides open on different arcs.
CHANNELS = {
    "sinkCm": ((0,0),(4,1.65),(11,5.84),(19,8.36),(25,7.72),(30,7.5),
               (36,7.55),(44,6.32),(53,1.42),(60,0)),
    "backCm": ((0,0),(6,1.10),(14,3.84),(24,4.77),(30,4.36),
               (41,3.81),(52,.49),(60,0)),
    "shiftCm": ((0,0),(5,-1.93),(12,-3.42),(21,-.24),(30,1.22),
                (38,1.5),(48,-.93),(56,-.42),(60,0)),
    "leanDeg": ((0,0),(6,2.34),(14,7.82),(22,6.42),(30,4.91),
                (39,5.16),(48,2.84),(55,-.32),(60,0)),
    "yawDeg": ((0,0),(7,-2.52),(17,-7.37),(25,-5.8),(30,-5.2),
               (39,-5.06),(52,1.07),(60,0)),
    "bankDeg": ((0,0),(7,-1.15),(18,-4.18),(30,-3.25),
                (38,-2.93),(48,.61),(60,0)),
    "roundDeg": ((0,0),(8,4.68),(18,7.79),(30,5.14),
                 (43,4.96),(53,1.87),(60,0)),
    # Shoulder movement in the facing frame. The opening side stays
    # out while the other shoulder lifts beyond its own temple.
    "openCollarCm": ((0,0),(6,.41),(13,2.24),(21,3.02),(30,2.63),
                      (36,2.49),(43,1.08),(52,-.31),(60,0)),
    "highCollarCm": ((0,0),(5,.48),(12,2.84),(23,5.01),(30,4.67),
                      (37,4.44),(45,2.79),(55,-.22),(60,0)),
    "openingCm": ((0,0),(7,4.10),(14,8.07),(23,3.79),(30,0),
                  (38,2.1),(43,5.31),(52,1.97),(60,0)),
    "spreadCm": ((0,0),(6,2.34),(14,7.76),(20,6.2),(30,0),
                 (38,4.49),(46,7.88),(55,1.54),(60,0)),
    # The two cuffs have independent destinations and leave the brow at
    # different times. Positive Y opens on Nell's right. These are offsets
    # from her own brow. The forearm pole moves with the shoulder girdle.
    "rightFrontCm": ((0,0),(10,8.31),(21,10.14),(30,7.02),(39,8.95),(49,6.2),(60,0)),
    "rightSideCm": ((0,0),(8,13.32),(18,33.12),(26,41.17),(30,42),
                    (40,40.04),(50,19.17),(60,0)),
    "rightRiseCm": ((0,0),(9,-1.62),(18,1.12),(24,.19),(30,-.53),
                    (38,-.43),(48,-2.17),(60,0)),
    "leftFrontCm": ((0,0),(7,7.19),(19,14.59),(30,13.03),(42,14.06),(50,8.35),(60,0)),
    "leftSideCm": ((0,0),(7,-5.22),(14,-12.34),(25,-20.54),(30,-21),
                   (42,-18.71),(50,-11.67),(60,0)),
    "leftRiseCm": ((0,0),(10,4.88),(22,17.96),(27,20.72),(30,20.47),
                   (35,20.34),(49,9.68),(60,0)),
    "crossDeg": ((0,0),(6,-7.92),(15,-31.43),(23,-61.32),(30,-70.65),
                 (37,-65.93),(45,-40.04),(53,-10.31),(60,0)),
    "inclineDeg": ((0,0),(9,-3.1),(17,-.9),(24,2.7),(30,4.08),
                   (38,2.23),(48,-3.91),(60,0)),
    # Translate only after separation and finish turning before contact.
    # The unloaded print is still while the pelvis begins crossing.
    "stepBackCm": ((0,0),(7,0),(12,3.28),(18,12.84),(23,17.4),(30,17.4),
                   (41,17.4),(47,9.45),(54,0),(60,0)),
    "stepOpenCm": ((0,0),(7,0),(13,2.85),(19,6.4),(23,6.9),(30,6.9),
                   (41,6.9),(48,4.51),(54,0),(60,0)),
    "stepTurnDeg": ((0,0),(7,0),(13,3.1),(18,8.96),(23,10.4),(30,10.4),
                    (41,10.4),(48,6.6),(54,0),(60,0)),
    "flightCm": ((0,0),(4,0),(7,1.19),(13,3.55),(19,2.31),(23,1),
                 (26,0),(30,0),(38,0),(41,.93),(47,3.24),(54,.98),(57,0),(60,0)),
    "pitchDeg": ((0,0),(4,-.74),(11,-4.63),(17,1.5),(21,1.81),(26,0),(30,0),
                 (38,0),(43,-3.5),(48,-2.77),(54,1.15),(57,0),(60,0)),
    "unweight": ((0,0),(5,.82),(10,1),(15,.95),(21,.6),(27,0),(30,0),
                 (33,.14),(39,.96),(49,1),(54,.78),(60,0)),
    "brace": ((0,0),(14,0),(20,.22),(24,.71),(28,1),(30,1),
              (33,.73),(40,0),(60,0)),
}


if __name__ == "__main__":
    Phrase("NellHighGuard", "Nell_HighGuard", "e801d3f8-03aa-481b-bb36-0e0b6a4ef319", CHANNELS).run()
