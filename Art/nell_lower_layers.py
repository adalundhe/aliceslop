"""Lower-limb compartments in the measured Night bind, in millimetres.

The caller reflects each leg into +Y outwards before evaluating its own
hip, knee and ankle. The points of the opposite leg are never substituted.
See Anatomy/LowerLayers.md for measured targets and design choices.
"""
import numpy as np


def compartments(group, add, a, b, hip, knee, ankle, volumes, depth, ref):
    import nell_myology as myo

    def plane(p, q):
        down = myo.norm(q-p)
        side = myo.norm(np.array([0., 1., 0.])-down[1]*down)
        return side, np.cross(down, side)

    lateral, anterior = plane(hip, knee)
    outer, front = plane(knee, ankle)

    def shaft(label, target, limits, out, forward, width, thick, twist, arch,
              tendon, *, shin=False, origin=None, insertion=None):
        # The offsets run across the shaft and towards its anterior edge.
        # Route the tendon into its own bone frame over the last interval.
        # Keep sections parallel, even at a bend in a thin distal tendon.
        p, q, s, f = (knee, ankle, outer, front) if shin else (hip, knee, lateral, anterior)
        t = np.linspace(*limits, len(out))[:, None]
        landmarks = p+(q-p)*t+np.array(out)[:, None]*s+np.array(forward)[:, None]*f
        if origin is not None:
            landmarks[0] = origin
        if insertion is not None:
            landmarks[-1] = insertion
        path = np.hstack([myo.interp(axis) for axis in landmarks.T])
        add(label, target, width, thick, twist=twist, arch=arch, line=(p, q),
            curved_center=path, tendon=tendon)

    if group == 'Vastus':
        # The outside head spirals from behind the greater trochanter to
        # the lateral margin of the patella. Its inner face cups the shaft.
        shaft('lateralis', volumes[0], (.04, 1.04),
              [52, 66, 69, 69, 67, 62, 51, 35, 12], [-3, 7, 14, 21, 24, 26, 29, 32, 34],
              [16, 25, 32, 34, 33, 29, 23, 13, 5], [4, 14, 20, 22, 23, 20, 16, 10, 3],
              [-98, -83, -75, -61, -26], [0, -6, -9, -6, 0], (.044, .855),
              insertion=b+11*outer)
        shaft('intermedius', volumes[1], (.10, 1.04),
              [30, 22, 17, 13, 11, 7, 4, 2, 0], [23, 35, 44, 49, 50, 46, 41, 37, 34],
              [9, 19, 24, 26, 26, 23, 20, 15, 5], [5, 15, 22, 24, 24, 20, 14, 7, 2],
              [-12, 2, 4, 2, 0], [0, -6, -8, -6, 0], (.07, .81), insertion=b)
        # The medial teardrop runs lower than the lateral head.
        shaft('medialis', volumes[2], (.16, 1.04),
              [3, -17, -29, -36, -40, -42, -42, -33, -12], [12, 28, 36, 40, 42, 39, 35, 29, 34],
              [4, 13, 20, 23, 26, 28, 26, 17, 5], [3, 8, 12, 16, 18, 20, 19, 14, 3],
              [71, 64, 61, 52, 22], [0, -4, -6, -4, 0], (.08, .91),
              insertion=b-13*outer)
    elif group == 'RectusFemoris':
        # The superficial extensor rides on intermedius. Their tendons
        # flatten separately above the kneecap and converge below it.
        shaft('rectus femoris', 4.33*myo.BODY_KG, (-.15, 1.05),
              [0, 1, 12, 15, 12, 8, 3, 0, 0], [55, 45, 56, 79, 92, 90, 77, 54, 36],
              [5, 9, 16, 21, 23, 22, 15, 9, 4], [3, 6, 10, 13, 14, 13, 9, 5, 2],
              [-18, -9, -6, 6, 0], [0, -4, -6, -4, 0], (.12, .79),
              origin=a, insertion=b+6*front)
    elif group == 'Adductor':
        # Leave the pubic arch and open onto the posteromedial femur.
        # Continue to the adductor tubercle, never through the joint.
        shaft('magnus', volumes[0], (.074, .943),
              [-55, -44, -43, -42, -42, -43, -48, -49, -32],
              [12, -19, -22, -24, -24, -22, -18, -14, -6],
              [5, 19, 29, 36, 36, 32, 21, 10, 3], [4, 14, 22, 23, 21, 17, 13, 7, 3],
              [69, 85, 82, 94, 82], [0, -3, -5, -6, 0], (.053, .84),
              origin=hip+np.array([4., -42., -38.]))
    elif group == 'Hamstring':
        # The popliteal fossa stays open. The two medial tendons turn
        # towards the tibia while biceps approaches the fibular head.
        medial = knee-27*outer+.061*(ankle-knee)-15*front
        fibula = knee+29*outer+.067*(ankle-knee)-9*front
        shaft('semimembranosus', volumes[0], (.06, 1.06),
              [-13, -5, -1, 1, -1, -8, -17, -26, -25], [-24, -24, -22, -20, -19, -22, -25, -22, -15],
              [4, 9, 14, 16, 17, 18, 18, 11, 4], [3, 7, 11, 14, 16, 17, 14, 8, 3],
              [-28, -25, -16, 7], [0, 3, 5, 0], (.11, .86), insertion=medial)
        shaft('semitendinosus', volumes[1], (.03, 1.098),
              [-24, -23, -18, -13, -13, -23, -38, -40, -31], [-37, -56, -70, -73, -68, -55, -43, -14, 4],
              [5, 13, 16, 17, 16, 11, 6, 3, 2], [4, 12, 16, 17, 15, 10, 5, 3, 2],
              [-27, -13, 13, 43], [0, 4, 3, 0], (.07, .70),
              insertion=knee+.105*(ankle-knee)-25.6*outer+6*front)
        shaft('biceps long head', volumes[2], (.015, 1.064),
              [-14, 5, 20, 24, 26, 30, 33, 34, 30], [-38, -39, -43, -45, -43, -41, -34, -23, -13],
              [5, 11, 16, 17, 16, 14, 10, 6, 3], [4, 9, 14, 15, 14, 12, 9, 5, 2],
              [32, 14, 10, -4], [0, 4, 3, 0], (.10, .80), insertion=fibula-5*front)
        shaft('biceps short head', volumes[3], (.34, 1.06),
              [31, 35, 38, 39, 38, 36, 32], [-9, -13, -14, -13, -13, -11, -9],
              [4, 10, 13, 14, 11, 6, 3], [2, 8, 11, 11, 9, 6, 2],
              [-30, -13, 4], [0, 3, 0], (.08, .81), insertion=fibula+2*outer)
    elif group == 'Calf':
        # Distinct heads over the soleus, then adjacent tendon ribbons.
        # The calcaneus follows the measured foot, including heel elevation.
        shaft('soleus', volumes[0], (.097, 1.09),
              [4, 1, 0, -1, -3, -4, -4, -4, 0], [-25, -26, -27, -28, -29, -28, -26, -29, -42],
              [12, 25, 30, 30, 27, 22, 14, 7, 5], [5, 12, 16, 17, 16, 14, 10, 5, 2],
              [-4, 1, 3, 0], [0, 7, 10, 6, 0], (.038, .72), shin=True, insertion=b+3*front)
        for i, label in enumerate(('medial gastroc', 'lateral gastroc')):
            sign = 2*i-1
            shaft(label, volumes[i+1], (-.046, 1.09),
                  [sign*d for d in (13, 17, 22, 22, 16, 9, 5, 4, 4)],
                  [-24, -42, -57, -63, -60, -51, -46, -45, -45],
                  [5, 14, 19, 19, 15, 8, 4, 3, 3] if not i else [5, 12, 16, 15, 9, 5, 3, 3, 3],
                  [4, 12, 16, 15, 11, 5, 3, 2, 2] if not i else [4, 11, 14, 12, 6, 3, 2, 2, 2],
                  [0, sign*18, sign*12, 0], [0, 6, 3, 0], (.06, .55 if not i else .47),
                  shin=True, origin=knee-.05*(knee-hip)+sign*11*lateral-25*anterior,
                  insertion=b+sign*4*outer-2*front)
    elif group == 'Tibialis':
        # Start beside the tibial crest, pass anterior to the ankle,
        # then turn medially to the measured midfoot attachment.
        shaft('tibialis anterior', 94.39*myo.BODY_KG/66.22, (.10, 1.09),
              [24, 21, 19, 17, 14, 8, 2, -6, -16], [13, 19, 21, 21, 20, 17, 21, 25, 35],
              [5, 12, 14, 12, 8, 4, 2, 2, 2], [3, 9, 10, 9, 6, 3, 2, 2, 2],
              [-45, -34, -19, -4], [0, -3, -2, 0], (.053, .62),
              shin=True, insertion=b)
    elif group == 'Brevis':
        # Short fan from the pubic ramus to the proximal linea aspera.
        # Broad face deep to gracilis and in front of adductor magnus.
        shaft('adductor brevis', ref, (.055, .33),
              [-60, -49, -39, -37, -33, -17, -16], [52, 43, 36, 26, 14, 4, -7],
              [10, 22, 23, 20, 13, 7, 4], [6, 13, 15, 13, 7.5, 5, 3],
              [22, 18, -18, 2], [0, 3, 4, 0], (.06, .89),
              origin=a, insertion=b+6*anterior+lateral)
    elif group == 'Gracilis':
        # Thin, superficial medial strap towards the pes anserinus.
        shaft('gracilis', ref, (.06, 1.105),
              [-67, -71, -70, -70, -70, -68, -68, -65, -53, -42, -25],
              [62, 36, 13, -7, -12, -17, -18, -17, -14, -7, 8],
              [6, 11, 13, 13, 12, 10, 8, 6, 4, 3, 2],
              [4, 6, 6, 5, 4, 4, 4, 3, 2, 1.5, 1.5],
              [38, 72, 85, 91, 71], [0, 2, 3, 1, 0], (.05, .73),
              origin=a-2*lateral, insertion=b-8*outer-5*front)
    elif group == 'Fibularis':
        # Lateral compartment passes behind the outer ankle before
        # turning forward to the lateral border of the foot.
        shaft('fibularis', ref, (.11, 1.15),
              [31, 39, 41, 39, 36, 33, 31, 28, 24, 22, 24, 30, 30],
              [-7, -5, -4, -3, -4, -5, -7, -10, -12, -13, -17, 7, 90],
              [4, 10, 14, 16, 15, 12, 10, 8, 5, 3, 3, 3, 2],
              [3, 7, 9, 10, 10, 9, 7, 5, 4, 3, 2, 2, 2],
              [-27, -71, -75, -40, 0], [0, -2, -3, -1, 0], (.053, .69),
              shin=True, origin=a+12*outer, insertion=b)
    elif group == 'TibPosterior':
        # Deep to soleus, then behind the medial ankle into the arch.
        shaft('tibialis posterior', ref, (.17, 1.11),
              [-8, -25, -28, -29, -29, -28, -24, -23, -23, -25, -27, -24, -22],
              [-14, -5, -3, -2, -2, -3, -4, -8, -11, -13, -15, 7, 52],
              [5, 11, 14, 15, 14, 12, 10, 7, 4, 3, 3, 3, 2],
              [3, 6, 8, 9, 9, 8, 7, 5, 3, 2, 2, 2, 2],
              [-20, 8, 3, -14, -32], [0, 2, 3, 1, 0], (.046, .68),
              shin=True, origin=a-15*outer, insertion=b)
    elif group == 'Sartorius':
        # Cross in front of the extensors, turn over the medial border
        # of the thigh, then bend behind the condyle to the pes anserinus.
        shaft('sartorius', volumes[0], (-.23, 1.10),
              [30, 27, 20, 1, -24, -50, -66, -69, -69, -61, -43, -25],
              [58, 83, 76, 73.5, 79, 66, 40, 22, 13, 0, 2, 10],
              [5, 9, 11, 12, 13, 13, 12, 12, 10, 7, 4, 4],
              [2, 6, 8, 10, 10, 9, 7, 4, 4, 4, 3, 2],
              [-18, 6, 33, 67, 95, 103, 82], [0, -2, -3, -2, 0], (.05, .84),
              origin=a+14*anterior, insertion=b-3*outer)
    elif group == 'TFL':
        # Keep the short belly anterior to the greater trochanter. The
        # flattened tract continues down the outside of lateralis.
        shaft('tensor and iliotibial tract', volumes[0], (-.24, 1.06),
              [35, 69, 76, 80, 88, 94, 97, 94, 86, 74, 58, 40, 26],
              [50, 54, 44, 28, 18, 11, 9, 7, 4, 3, 4, 7, 11],
              [5, 12, 16, 17, 16, 12, 12, 12, 11, 10, 10, 9, 6],
              [2, 6, 8, 7, 4, 1, .8, .8, .7, .7, .8, 1, 1.5],
              [-25, -49, -77, -92, -82, -68], [0, -3, -2, -1, 0], (.048, .345),
              origin=a+20*lateral+18*anterior, insertion=b+2.5*outer)
    elif group == 'GluteMin':
        add('deep iliac fan', volumes[0], [20, 43, 48, 42, 29, 16, 8],
            [9, 13, depth, depth, 13, 8, 4], axis=(1, 0, 0), line=(hip+[0, 0, 1], hip),
            twist=[-3, -5, -12], arch=[0, 4, 5, 3, 0], tendon=(.036, .867),
            curved_center=_through(myo, a, hip+[19, 24, 87], hip+[20, 23, 59],
                                   hip+[17, 20, 35], hip+[12, 23, 8], b))
    elif group == 'GluteMax':
        add('superficial fan', volumes[0], [30, 50, 61, 62, 57, 45, 30, 13],
            [9, 16, 23, 26, 26, 21, 14, 6], line=(hip+[0, 0, 1], hip),
            twist=[7, 17, 26, 45, 62], arch=[0, 8, 17, 11, 0], tendon=(.036, .91),
            curved_center=_through(myo, a+[0, 8, 30], hip+[-78, -15, 81], hip+[-86, -8, 42],
                                   hip+[-88, -2, 0], hip+[-77, 10, -47], b+15*lateral-26*anterior+.05*(knee-hip)))
    elif group == 'GluteMed':
        add('iliac fan', volumes[0], [34, 57, 62, 56, 43, 29, 13],
            [10, 15, depth, depth, 14, 9, 3], axis=(1, 0, 0), line=(hip+[0, 0, 1], hip),
            twist=[4, 7, 2], arch=[4, 11, 10, 7, 0], tendon=(.04, .90),
            curved_center=_through(myo, a+[10, 28, 0], hip+[11, 55, 110], hip+[13, 54, 74],
                                   hip+[11, 50, 42], hip+[5, 50, 9], b+17*lateral-7*anterior))
    elif group == 'Iliopsoas':
        # One measured compartment. The wide iliac section turns into the
        # narrow psoas tendon medial to the hip, behind rectus femoris.
        add('iliacus and psoas', volumes[0], [9, 14, 20, 29, 31, 23, 10, 4],
            [7, 14, 18, 19, 20, 16, 8, 3], line=(hip+[0, 0, 1], hip),
            twist=[-20, -16, 18, 39], arch=[0, 4, -5, 0], tendon=(.047, .87),
            curved_center=_through(myo, a, [33, 32, 29], [35, 39, -21], hip+[34, -34, 87],
                                   hip+[34, -33, 42], hip+[28, -29, 4], b))
    else:
        raise ValueError('Missing lower-limb compartment '+group)


def _through(myo, *points):
    return np.hstack([myo.interp(values) for values in np.asarray(points).T])
