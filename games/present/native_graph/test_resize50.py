"""Synthetic coverage for the diagnostic's dispatch ambiguity analysis."""
import tempfile
import os
from pathlib import Path
import unittest
from resize50 import audit_dispatch, audit_images, candidates, parse, resize_manifest


class AuditTest(unittest.TestCase):
    def test_binding_and_candidate_intersection(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "graph.txt"
            path.write_text(
                "image A rgba8 64 32 newer\n"
                "image B rgba8 32 16 work\n"
                "pass s1 4 2 # sample\n"
                "bind 0 block\n"
                "bind 1 read A clamp linear\n"
                "bind 2 write B\n", encoding="ascii")
            graph = parse(path)
            result, count = candidates([graph, graph])
            self.assertEqual(count["s1", "write", 0], 2)
            self.assertIn(8, result["s1", "write", 0])
            self.assertIn(16, result["s1", "read", 0])

    def test_write_before_pass_rejected(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "graph.txt"
            path.write_text("bind 1 write A\n", encoding="ascii")
            with self.assertRaises(ValueError):
                parse(path)

    @unittest.skipUnless(os.environ.get("OF_NGP_KIT"), "private kit unavailable")
    def test_pinned_4k_roundtrip_and_candidate_structure(self):
        data = Path(os.environ["OF_NGP_KIT"]) / "data"
        for flow in (25, 33, 50):
            source = data / f"pack_3840x2160_f{flow}.txt"
            self.assertEqual(resize_manifest(source,3840,2160,flow).encode(), source.read_bytes())
            count, failures = audit_dispatch(source)
            self.assertGreater(count, 0)
            self.assertEqual(failures, [])
            self.assertEqual(audit_images(source)[1:], ([], []))
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "candidate.txt"
            for width, height in ((1920,1080),(2560,1440)):
                path.write_text(resize_manifest(data / "pack_3840x2160_f33.txt",width,height),
                                encoding="ascii")
                images, passes = parse(path)
                self.assertEqual(images["NEWER"], (width,height))
                self.assertEqual(len(passes), 602)
                self.assertEqual(audit_dispatch(path)[1], [])


if __name__ == "__main__":
    unittest.main()
