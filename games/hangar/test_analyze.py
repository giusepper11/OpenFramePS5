"""Synthetic flip records only. No hardware result is produced."""
from contextlib import redirect_stdout
from io import StringIO
import struct
import unittest
from analyze import analyze


def synthetic():
    data = bytearray(struct.pack("<4sIII",b"OSP1",1436,200,0))
    tag = 0
    for profile in range(1,5):
        for frame in range(180):
            sample = tag*16667 + 1000
            for mid in ((1,0) if frame else (0,)):
                tag += 1
                event = tag*16667
                record = [tag,3,profile,mid,int(not frame),sample,event-200,event+100,
                          0,event,event*1000,tag]+[0]*12+[(event+100)*1000]
                data.extend(struct.pack("<25Q",*record))
    return data


class TraceTest(unittest.TestCase):
    def test_tour(self):
        output = StringIO()
        with redirect_stdout(output):
            analyze(synthetic(),10**9)
        self.assertEqual(output.getvalue().count("real 30.00 fps  shown 60.00 fps"),4)

    def test_inconsistent(self):
        for offset in (12,16+16,16+72,16+88):
            data = synthetic()
            data[offset] ^= 1 if offset!=88 else 128
            with self.assertRaises(ValueError):
                analyze(data,10**9)


if __name__ == "__main__":
    unittest.main()
