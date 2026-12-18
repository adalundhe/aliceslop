"""Upper-limb sections in Nell's mirrored anatomical frame, in millimetres.

Each row places the centre at a fraction of the bone, then offsets it
laterally and anteriorly. Width and depth are seed radii. nell_myology.add
fits the closed volume without moving the centres or the tendon insertions.
"""
import numpy as np


def compartments(group, add, a, b, shoulder, elbow, wrist, ref, thumb_vector):
    import nell_myology as myo

    def unit(v):
        if np.linalg.norm(v) < 1.e-6:
            raise ValueError('Missing anatomical direction for '+group)
        return myo.norm(v)

    h = unit(elbow-shoulder)
    f = unit(wrist-elbow)
    side = unit(np.array([0., 1., 0.])-h*h[1])
    front = np.cross(h, side)
    # The flexion plane locates the cubital fossa even with the left hand
    # across the body. Ease from the shoulder frame to that plane distally.
    hinge = unit(np.cross(f, h))
    bend = np.degrees(np.arctan2(hinge@front, hinge@side))

    def sweep(label, share, path, width, depth, *, roll=0., arch=0.,
              tendon=(.05, .88), start=None, end=None, line=None, axis=None):
        arm = group != 'Forearm'
        root, tip, lateral, anterior = ((shoulder, elbow, side, front) if arm
                                       else (elbow, wrist, hinge, np.cross(f, hinge)))
        t, x, y = np.asarray(path, float).T
        # Register the distal radius under the thumb. The ulna stays
        # opposite it, as in the radius/ulna loft in nell_muscle_landmarks.
        s = np.clip((t-.06)/(.84 if arm else .65), 0., 1.)
        angles = (bend if arm else pronation)*s*s*(3.-2.*s)
        angle = np.radians(angles)
        p = root+t[:, None]*(tip-root)
        p += (x*np.cos(angle)-y*np.sin(angle))[:, None]*lateral
        p += (x*np.sin(angle)+y*np.cos(angle))[:, None]*anterior
        if start is not None:
            anchors = np.atleast_2d(start)
            p[:len(anchors)] = anchors
        if end is not None:
            p[-1] = end
        curve = np.hstack([myo.interp(coord) for coord in p.T])
        add(label, ref*share, width, depth, line=(root, tip) if line is None else line,
            axis=lateral if axis is None else axis, curved_center=curve,
            twist=(angles+roll).tolist(), arch=arch, tendon=tendon)

    if group == 'Deltoid':
        # A U-shaped origin wraps the head from the lateral clavicle to
        # the scapular spine. Concave inner faces cradle the humeral head.
        sweep('clavicular', .30,
              [(-.07,-10,6),(-.02,3,22),(.065,12,30),(.16,18,30),
               (.26,18,25),(.37,16,16),(.46,13,7),(.49,12,4)],
              [12,17,22,22,18,13,8,4], [3,7,12,13,12,8,5,2],
              start=a+front*6, end=b+front*3, roll=[-10,-16,-24,-33,-38,-46,-58,-64],
              arch=[-1,-4,-6,-7,-6,-3,-1,0], tendon=(.025,.90))
        sweep('acromial', .38,
              [(-.056,5,0),(-.03,20,1),(.028,31,2),(.11,36,3),
               (.205,34,3),(.315,28,2),(.42,19,2),(.50,12,1)],
              [13,19,24,27,25,19,12,4], [3,6,10,13,13,11,7,2],
              end=b, roll=[82,86,90,90,90,86,80,78],
              arch=[1,4,8,10,9,6,3,0], tendon=(.02,.91))
        sweep('spinal', .32,
              [(-.083,-19,-18),(-.025,-2,-22),(.051,11,-29),(.14,16,-30),
               (.24,18,-25),(.344,16,-16),(.438,14,-7),(.49,12,0)],
              [17,21,24,24,20,15,9,4], [3,6,10,12,12,10,5,2],
              end=b-front*4, roll=[11,12,21,31,35,40,53,64],
              arch=[1,3,5,7,6,4,2,0], tendon=(.035,.90))
    elif group == 'Biceps':
        # Long tendon passes anteriorly through the intertubercular groove.
        # The short head descends from the coracoid, medial to the long.
        sweep('long head', .52,
              [(-.045,-6,5),(.02,4,20),(.16,5,20),(.32,6,23),(.51,8,27),
               (.68,8,29),(.81,6,26),(.90,4,21),(1.,0,0)],
              [2,3,4,8,11,11,8,4,2], [2,2,3,8,12,12,9,4,2],
              end=b, roll=-12, tendon=(.21,.835))
        sweep('short head', .48,
              [(-.04,-13,21),(.11,-10,19),(.29,-7,22),(.46,-7,26),
               (.63,-8,29),(.78,-7,26),(.89,-4,22),(1.,0,0)],
              [3,6,9,11,11,8,5,2], [2,5,9,12,11,8,4,2],
              start=shoulder+[26.,-14.,11.], end=b-2.*hinge, roll=11, tendon=(.095,.81))
    elif group == 'Brachialis':
        sweep('deep humeral flexor', 1.,
              [(.48,0,8),(.55,0,14),(.65,1,17),(.76,0,18),
               (.85,-2,17),(.92,-4,15),(1.,-7,9)],
              [9,19,24,25,24,18,6], [3,6,9,10,9,6,3],
              start=a, end=b, arch=[-2,-9,-13,-14,-12,-6,0], tendon=(.04,.87))
    elif group == 'Coracobrachialis':
        sweep('coracoid to medial humerus', 1.,
              [(-.04,-12,20),(.08,-15,11),(.18,-16,8),(.32,-16,6),
               (.43,-13,4),(.53,-10,0)],
              [3,6,9,9,6,2], [2,6,8,8,6,2], start=a, end=b, roll=52, tendon=(.08,.88))
    elif group == 'Triceps':
        # Medial head below the radial groove. Long and lateral heads
        # flank its deep belly and flatten into a shared olecranon sheet.
        sweep('medial head', .22,
              [(.40,0,-9),(.51,1,-14),(.66,1,-16),(.78,0,-17),
               (.88,-2,-16),(.96,-3,-13),(1.,0,0)],
              [6,13,18,21,20,11,6], [2,5,8,9,8,5,2],
              end=b, arch=[2,4,6,7,6,2,0], tendon=(.05,.91))
        sweep('long head', .45,
              [(.03,-14,-15),(.17,-15,-10),(.29,-15,-12),(.43,-16,-14),
               (.59,-15,-16),(.73,-14,-18),(.86,-11,-18),(.97,-5,-17),(1.,0,0)],
              [4,12,17,20,22,21,15,7,4], [3,8,10,11,11,9,6,3,2],
              start=a, end=b-3.*hinge, roll=[-20,-28,-38,-49,-53,-57,-46,-29,-18],
              arch=[0,2,5,7,7,7,4,1,0], tendon=(.08,.77))
        sweep('lateral head', .33,
              [(.13,7,-9),(.24,12,-12),(.36,15,-13),(.52,17,-14),
               (.67,16,-15),(.80,14,-15),(.92,8,-17),(1.,0,0)],
              [5,11,16,21,22,17,9,5], [3,7,11,11,10,7,4,2],
              end=b+4.*hinge, roll=[26,39,51,57,59,54,34,16],
              arch=[1,3,5,7,7,5,2,0], tendon=(.06,.75))
    elif group == 'Forearm':
        radial = unit(thumb_vector-f*(thumb_vector@f))
        volar = np.cross(f, radial)
        pronation = np.degrees(np.arctan2(radial@np.cross(f, hinge), radial@hinge))
        palm = b-np.array([5.,0.,-5.])
        # Riem et al., Table 3. Keep each measured region's share of the
        # supplied forearm budget, including the short rotators at both ends.
        def fore(label, ml, *args, **kw):
            sweep(label, ml/412.35, *args, **kw)

        # Deep plane, from proximal elbow to the short distal pronator.
        fore('anconeus', 7.11,
             [(0,17,-7),(.05,13,-14),(.12,6,-15),(.21,-4,-12),(.27,-8,-8)],
             [3,8,10,6,2], [2,5,6,4,1], roll=27, tendon=(.08,.91))
        fore('supinator', 12.59,
             [(.01,17,-4),(.07,17,-6),(.15,17,1),(.23,14,6),(.33,10,7)],
             [4,10,13,10,3], [2,5,7,5,2], roll=[46,68,92,117,140], arch=[0,3,4,3,0])
        fore('deep thumb and index extensors', 24.83,
             [(.22,-8,-6),(.35,-2,-12),(.48,4,-13),(.61,11,-11),
              (.75,14,-8),(.90,15,-6),(1.08,17,-6)],
             [4,8,10,10,7,4,2], [2,5,8,7,6,3,1], roll=19, tendon=(.07,.74))
        fore('flexor digitorum profundus', 65.92,
             [(.06,-8,5),(.17,-8,10),(.29,-5,11),(.44,-4,13),
              (.58,-3,13),(.72,-2,12),(.90,-2,10),(1.1,-2,8)],
             [6,12,15,16,15,13,8,7], [3,7,9,10,9,6,3,2],
             end=palm-2*radial+6*volar, arch=[0,-3,-3,-3,-1,0], tendon=(.035,.70))
        fore('flexor pollicis longus', 12.72,
             [(.22,8,6),(.37,11,10),(.51,13,12),(.66,14,12),(.88,11,11),(1.10,10,9)],
             [3,6,8,7,3,2], [2,5,6,6,2,1], end=palm+12*radial+7*volar,
             roll=-24, tendon=(.08,.72))
        pq = wrist-.145*(wrist-elbow)+8.*volar
        add('pronator quadratus', ref*6.30/412.35, [10,17,17,15,9], [2,4,5,4,2],
            line=(pq-14*radial, pq+13*radial), axis=f, tendon=(.045,.95))
        # The mobile wad crosses the lateral epicondyle from above. Use
        # an oblique plane here so the bent elbow has space for its belly.
        bridge = (elbow, elbow+f+.73*h)
        def ridge(t, x, y):
            return elbow-t*(elbow-shoulder)+x*hinge+y*np.cross(h, hinge)

        fore('brachioradialis', 44.74,
             [(-.20,13,0),(-.11,18,6),(-.04,23,10),(.14,26,14),(.31,25,14),
              (.46,24,10),(.62,21,6),(.79,18,3),(.96,16,2)],
             [3,6,10,12,12,10,6,3,2], [2,5,8,10,10,8,5,3,2],
             start=[ridge(.20,13,0),ridge(.11,18,6),ridge(.04,23,10)],
             line=bridge, roll=67, tendon=(.09,.69))
        fore('extensor carpi radialis', 42.97,
             [(-.115,16,0),(-.045,21,0),(.085,25,-2),(.26,26,-5),(.38,24,-8),
              (.54,21,-11),(.72,15,-12),(.92,11,-12),(1.1,8,-9)],
             [3,6,10,11,11,9,6,4,3], [2,5,9,10,9,7,4,3,1],
             start=[ridge(.115,16,0),ridge(.045,21,0)], end=palm+9*radial-8*volar,
             line=bridge, roll=55, tendon=(.08,.66))
        # Extensor surface. The central sheet becomes thin before the
        # retinaculum. The ulnar border is a separate, narrower path.
        fore('digit extensors', 31.26,
             [(0,16,-7),(.10,14,-15),(.24,10,-20),(.39,5,-20),
              (.54,3,-19),(.70,1,-15),(.91,0,-11),(1.1,0,-9)],
             [3,9,14,15,14,12,9,6], [2,4,6,6,5,3,2,1],
             end=palm-9*volar, arch=[0,3,4,4,2,0], tendon=(.09,.65))
        fore('extensor carpi ulnaris', 15.00,
             [(0,13,-10),(.12,-3,-16),(.24,-12,-15),(.42,-13,-13),
              (.61,-14,-10),(.82,-14,-8),(1.08,-14,-5)],
             [3,7,10,10,8,4,2], [2,4,5,5,4,2,1],
             end=palm-14*radial-5*volar, roll=-46, arch=[0,2,3,2,0], tendon=(.08,.71))
        # Superficial and intermediate anterior layers fan out from
        # the medial epicondyle. Pronator teres crosses to mid-radius.
        fore('pronator teres', 28.96,
             [(0,-17,5),(.07,-12,16),(.16,-5,21),(.27,5,20),(.37,14,15),(.47,17,6)],
             [4,10,12,12,8,3], [3,7,10,9,5,2], roll=-22, tendon=(.07,.84))
        fore('flexor digitorum superficialis', 48.36,
             [(0,-11,5),(.11,-8,11),(.24,-6,18),(.40,-4,22),
              (.55,-3,22),(.70,-2,18),(.88,-1,14),(1.10,-2,10)],
             [4,10,14,15,14,11,8,6], [2,6,7,8,7,4,2,1],
             end=palm-2*radial+11*volar, arch=[0,-3,-3,-3,-1,0], tendon=(.08,.70))
        fore('flexor carpi radialis and palmaris', 41.80,
             [(0,-17,5),(.10,-14,17),(.22,-4,26),(.36,5,27),
              (.51,10,23),(.69,10,17),(.90,8,14),(1.10,8,10)],
             [4,8,11,11,10,8,4,3], [2,6,8,9,8,5,2,1],
             end=palm+7*radial+11*volar, roll=-15, tendon=(.075,.65))
        fore('flexor carpi ulnaris', 29.79,
             [(0,-16,2),(.12,-18,5),(.25,-19,7),(.39,-19,8),
              (.55,-18,8),(.73,-15,8),(.91,-13,8),(1.06,-13,6)],
             [4,11,14,14,12,9,5,2], [3,5,6,6,5,4,2,1],
             end=palm-13*radial+7*volar, roll=65, arch=[0,-4,-4,-3,-1,0], tendon=(.05,.72))
    else:
        raise ValueError('No upper-limb sections for '+group)
