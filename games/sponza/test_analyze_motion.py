"""Synthetic controls for the motion capture metrics."""
import unittest

import numpy as np

from analyze_motion import clip_stats, measure, object_masks, paired_errors, region_errors


class MotionTests(unittest.TestCase):
    def test_object_separation(self):
        old = np.full((4, 20, 3), 220, np.uint8)
        p, r, n = (old.copy() for _ in range(3))
        p[:, :4] = r[:, 2:6] = n[:, 4:8] = 20
        p[:, -1] = 189  # Weak endpoint differences should be ignored.
        obj, cleared = object_masks(p, r, old, old)
        self.assertFalse(np.any(obj & cleared))
        np.testing.assert_equal(region_errors(obj, p, r, n, r), [16, 1600, 0, 1600, 1600])
        np.testing.assert_equal(region_errors(cleared, p, r, n, r), [8, 1600, 0, 0, 800])
        rows = paired_errors(p, r, r, (obj, cleared))
        np.testing.assert_equal(rows, [[80, 9972, 0], [16, 4800, 0], [8, 4800, 0]])

    def test_invalid_background(self):
        a = np.zeros((5, 5, 3), np.uint8)
        self.assertRaises(ValueError, object_masks, a, a, a, a)
        self.assertRaises(ValueError, object_masks, a, a, a, 255-a)

    def test_center_clip(self):
        frames = np.arange(62, dtype=np.uint8)[:, None, None, None]
        self.assertEqual(clip_stats(frames), (0, 1, 1))
        frames[2::2] = frames[1:-1:2]
        self.assertEqual(clip_stats(frames), (30, 0, 2))

    def test_stationary(self):
        a = np.full((120, 240, 3), 255, np.uint8)
        scores, count, shift, _, _ = measure(a, a, a, a)
        self.assertEqual(count, 0)
        self.assertEqual(shift, (0, 0))
        self.assertFalse(scores.any())

    def test_moving_edge(self):
        a = np.zeros((120, 240, 3), np.uint8)
        b = a.copy()
        b[:, 120:] = 200
        ref = a.copy()
        ref[:, 180:] = 200
        mid = np.roll(ref, 2, axis=1)
        mid[:, :2] = 0
        scores, count, shift, xy, errors = measure(a, mid, b, ref)
        self.assertEqual(count, 120 * 120)
        self.assertEqual(shift, (2, 0))
        self.assertEqual(xy, (120, 0))
        np.testing.assert_allclose(scores[0], [50, 200 / 120, 50, 50])
        np.testing.assert_allclose(errors, scores[1] / count)

    def test_pool_before_differencing(self):
        a = np.zeros((120, 120, 3), np.uint8)
        a[:, ::2] = 255
        scores, _, _, _, _ = measure(a, 255 - a, a, a)
        self.assertEqual(scores[0, 1], 255)
        self.assertEqual(scores[2, 1], 0)


if __name__ == "__main__":
    unittest.main()
