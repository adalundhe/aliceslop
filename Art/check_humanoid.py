"""Run with NumPy Python or Blender in factory startup. No scene access."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

import numpy as np

ART = Path(__file__).resolve().parent
sys.path.insert(0, str(ART))
import humanoid_axial as axial
from humanoid_effort import Effort, Motion, resist


class Axial(unittest.TestCase):
    def setUp(self):
        self.profile = axial.read(ART / 'Anatomy' / 'Nell.json')
        # A sagittal test spine keeps left and right an exact mirror.
        u = np.linspace(0., 1., len(axial.names(self.profile))+1)
        self.joints = np.column_stack((7*np.sin(2*np.pi*u), 0*u, 360*u))
        self.pose = axial.response(self.profile, self.joints)

    def test_mirror_and_oblique_twist(self):
        for pair in self.profile['pairs']:
            left, right = (self.pose[pair['name']+s] for s in ('.L', '.R'))
            np.testing.assert_allclose(left*[-1, 1, -1], right, atol=1.e-12)
        self.assertGreater(self.pose['Internal oblique.L'][:, 2].sum(), 0)
        self.assertLess(self.pose['External oblique.L'][:, 2].sum(), 0)

    def test_moment_arms(self):
        # At constant pull, longer lever arms scale torque in proportion.
        # Moving the whole character to a different world origin changes nothing.
        larger = deepcopy(self.profile)
        for pair in larger['pairs']:
            for end in ('base', 'tip'):
                pair[end] = [x*1.25 for x in pair[end]]
        moved = axial.response(larger, 1.25*self.joints + [80, -32, 125])
        for k, response in self.pose.items():
            self.assertGreater(np.linalg.norm(response), 0)
            np.testing.assert_allclose(moved[k], response*1.25, atol=1.e-12)

    def test_rejected_profiles(self):
        for invalid in ({'unit': 'cm'}, {'gain': 0}, {'pairs': []}):
            self.assertRaises(ValueError, axial.validate, {**self.profile, **invalid})
        self.assertRaises(ValueError, axial.response, self.profile, self.joints[:-1])
        self.joints[2] = self.joints[1]
        self.assertRaises(ValueError, axial.response, self.profile, self.joints)
        self.profile['zones'][0]['compliance'][1] = np.nan
        self.assertRaises(ValueError, axial.validate, self.profile)


class Work(unittest.TestCase):
    def test_shared_range_and_brace(self):
        limits = np.array([20., 40., 30.])
        request = np.array([10., -20., 12.])
        for single in np.diag(request):
            self.assertEqual(resist(single, limits), (tuple(single), 0.))
        free, reaction = resist(request, limits)
        braced, stiff = resist(request, limits, preload=1.)
        self.assertTrue(0 < reaction < stiff < 1)
        self.assertTrue(0 < braced[0] < free[0] < request[0])
        np.testing.assert_allclose(braced/request, braced[0]/request[0])
        extreme, _ = resist(request*3, limits)
        self.assertLess(np.linalg.norm(extreme/limits), 1.)
        self.assertRaises(ValueError, resist, [1, 2], [0, 2])

    def test_static_cost_direction_and_recovery(self):
        loads = [Motion()] + [Motion(tension=.55, shortening=v) for v in (0., -.6, .6)]
        states = [Effort() for _ in loads]
        for state, load in zip(states, loads):
            for _ in range(120):
                state.advance(1/60, load)
        for name in ('demand', 'ventilation', 'depth', 'rate'):
            values = [getattr(s, name) for s in states]
            self.assertTrue(np.all(np.diff(values) > 0), (name, values))
        tired = states[-1]
        peak = tired.demand
        for _ in range(60):
            tired.advance(1/60, Motion())
        self.assertTrue(0 < tired.fast < tired.demand < peak)

    def test_voice_and_hold(self):
        state = Effort(phase=.18, volume=.21)
        for _ in range(20):
            self.assertEqual(state.advance(1/60, Motion(hold=1., tension=.5)), (.21, 0.))
        self.assertEqual(state.phase, .18)
        self.assertGreater(state.demand, 0)
        for _ in range(18):
            before = state.volume
            volume, rate = state.advance(1/60, Motion(voice=1.))
            self.assertTrue(0 < volume < before)
            self.assertAlmostEqual(rate, (volume-before)*60)
        self.assertRaises(ValueError, state.advance, .5, Motion())


if __name__ == '__main__':
    suite = unittest.TestSuite(unittest.defaultTestLoader.loadTestsFromTestCase(cls)
                               for cls in (Axial, Work))
    if not unittest.TextTestRunner(verbosity=2).run(suite).wasSuccessful():
        raise AssertionError('Humanoid checks failed')
