"""Author or reopen Nell's editable end-of-stride curves with Maya 2027 mayapy.

The Graph Editor timeline is a normalized phrase at 60 fps. The player drives
it from the approaching body and the receiving step. All rotations are in
degrees, signed for the right catch. There is no root track or camera track.
"""
from orra_phrase import Phrase

# These are performance choices. Values are relative to the moving chest.
CHANNELS = {
    # The ribs come through the last heel and unfurl before the arms finish.
    "bowDeg": ((0, 0), (13, -1.4), (23, -8.4), (29, -7.1), (43, 1.85), (55, 0), (60, 0)),
    "turnDeg": ((0, 0), (9, -1.65), (26, 12.8), (34, 10.3), (48, -1.2), (60, 0)),
    "bankDeg": ((0, 0), (9, 1.2), (21, -5.9), (34, -2.9), (48, 1.6), (60, 0)),
    "lookDeg": ((0, 0), (15, 1.8), (25, -6.4), (37, -2.1), (50, .9), (60, 0)),
    "chinDeg": ((0, 0), (14, 1.3), (27, 2.9), (35, -2.1), (48, .65), (59, 0), (60, 0)),
    # A different path on each side. The free elbow makes room for the
    # swinging leg. The other upper arm passes behind the side seam.
    "freeOpenDeg": ((0, 0), (13, 1.6), (30, 16.5), (38, 14.9), (53, 1.), (60, 0)),
    "freeReachDeg": ((0, 0), (19, -4.8), (35, 14.6), (42, 12.), (54, -.9), (60, 0)),
    "freeFoldDeg": ((0, 0), (15, 3.7), (29, -9.6), (44, 6.4), (60, 0)),
    "freePalmDeg": ((0, 0), (15, -.5), (32, -11.), (47, 4.5), (60, 0)),
    "closeOpenDeg": ((0, 0), (14, 5.3), (28, 8.6), (44, 1.3), (55, 0), (60, 0)),
    "closeReachDeg": ((0, 0), (18, 3.4), (32, -13.8), (48, 2.4), (60, 0)),
    "closeFoldDeg": ((0, 0), (11, 1.6), (25, 10.8), (40, -3.2), (54, .5), (60, 0)),
    "closePalmDeg": ((0, 0), (15, .65), (30, 6.8), (41, -3.8), (57, 0), (60, 0)),
}

if __name__ == "__main__":
    Phrase("NellArrival", "Nell_Arrival", "f8ed38b9-a98c-4739-9cae-2bfc9cd92da6", CHANNELS).run()

