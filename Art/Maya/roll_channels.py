"""Animator-owned support and shape tracks on the same Maya clock as the joints."""

from roll_keys import FRAMES


def draw(a, b):
    assert 0 <= a < b <= FRAMES
    return ([] if not a else [(0, 0)]) + [(a, 0), (b, 1)] + ([] if b == FRAMES else [(FRAMES, 1)])


def beat(a, b, c, d):
    assert 0 <= a < b <= c < d <= FRAMES
    return (
        ([] if not a else [(0, 0)])
        + [(a, 0), (b, 1)]
        + ([] if b == c else [(c, 1)])
        + [(d, 0)]
        + ([] if d == FRAMES else [(FRAMES, 0)])
    )


# Keys are in pictures. Evaluate through the plugs again on reopen.
CONTROL = {
    # Anticipate the reverse plant before folding through the shoulder.
    "kneePlane": beat(30.0, 48.0, 64.0, 80.0),
    "gather": beat(0, 12.75, 39.85, 60.15),
    "recover": beat(45.25, 55.75, 65.55, 104.35),
    "reach": beat(2.70, 18.36, 46.33, 74.30),
    "lead": draw(9.40, 64.15),
    "trail": draw(15.45, 71.93),
    "reopen": beat(57.13, 70.20, 74.95, 100.44),
    "lift": beat(12.20, 21.17, 22.14, 34.13),
    "firstTouch": draw(15.45, 29.05),
    "stop": draw(64.15, 80.46),
    "bed": beat(23.87, 34.99, 47.95, 69.34),
    "leadLeg": beat(14.26, 32.94, 45.90, 60.70),
    "trailLeg": beat(22.46, 35.86, 49.68, 67.61),
    "inTransit": draw(0, 20.95),
    "forwardPalm": beat(5.62, 17.82, 27, 35.64),
    "reversePalm": beat(35.42, 49.79, 59.40, 74.30),
    "closeKnee": beat(19.01, 32.29, 55.30, 73.76),
    "heel": draw(15.45, 27.76),
    "arrive": beat(55.08, 65.88, 74.41, 88.13),
    "openHip": beat(17.82, 23.76, 26.78, 33.37),
    "catchHip": draw(56.48, 69.55),
    "bank": beat(18.36, 31.43, 36.18, 48.92),
    "armGuide": beat(23.76, 29.70, 36.83, 45.36),
    "yieldArm": draw(28.73, 40.50),
}
# For continuous curled shape use independent overlapping curves, each
# with flat tangents. Their sum is inspected in the Maya graph editor.
CURL = ((1.94, 17.17, 0.465), (19.44, 34.67, 0.535), (53.03, 70.31, -0.44), (72.47, 104.33, -0.56))
