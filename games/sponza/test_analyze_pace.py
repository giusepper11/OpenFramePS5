"""Synthetic paired tour for the offline timing checks."""
import struct
import unittest

import numpy as np

from analyze_pace import clock, read_trace


class Timing(unittest.TestCase):
    def setUp(self):
        rows = []
        for mode in (1, 3):
            for cam in range(1, 7):
                for frame in range(240):
                    t = len(rows)*20000
                    for mid in ((1, 0) if mode == 3 and frame else (0,)):
                        tag = len(rows)+1
                        flip = tag*20000
                        rows.append([tag, mode, cam, mid, int(frame == 0), t,
                                     flip-2000, flip+500, tag, flip, flip*2, tag,
                                     *([0]*12), (flip+500)*2])
        self.rows = np.array(rows, dtype="<u8")

    def load(self):
        return read_trace(struct.pack("<4sIII", b"OSP1", len(self.rows), 200, 0)
                          + self.rows.tobytes())

    def test_valid(self):
        self.assertTrue(np.all(np.diff(clock(self.load(), 2000000)) == 20000))

    def test_cut(self):
        self.rows[1440, 3] = 1
        self.assertRaises(ValueError, self.load)

    def test_holds(self):
        first = np.repeat(self.rows[:1440], 2, axis=0)
        first[1::2, 3] = 2
        self.rows = np.concatenate([first, self.rows[1440:]])
        tags = np.arange(1, 5755, dtype=np.uint64)
        self.rows[:, 0] = self.rows[:, 11] = tags
        self.rows[:, 6] = tags*20000-2000
        self.rows[:, 7] = tags*20000+500
        self.rows[:, 9] = tags*20000
        self.rows[:, 10] = tags*40000
        self.rows[:, 24] = tags*40000+1000
        data = self.load()
        actual = (data[:, 1] == 1) & (data[:, 3] != 2)
        self.assertTrue(np.all(np.diff(clock(data, 2000000)[actual]) == 40000))
        self.rows[1, 3] = 1
        self.assertRaises(ValueError, self.load)

    def test_bad_clock(self):
        self.rows[321, 10] = 0
        self.assertRaises(ValueError, clock, self.load(), 2000000)

    def test_disagreement(self):
        self.rows[987, 9] += 300
        self.assertRaises(ValueError, clock, self.load(), 2000000)

    def test_missing(self):
        self.rows = self.rows[:-1]
        self.assertRaises(ValueError, self.load)


if __name__ == "__main__":
    unittest.main()
