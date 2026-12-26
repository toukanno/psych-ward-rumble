"""Numerical reference surfaces for the optional Head.bin probe."""
import json
import subprocess
import struct
import sys
import tempfile
import unittest
from pathlib import Path

from FaceLandmarks import measure, raster


def fixture():
    points, faces = [], []

    def grid(axis, heights, vertex):
        start = len(points)
        for j, z in enumerate(heights):
            for i, x in enumerate(axis):
                n = start+j*len(axis)+i
                points.append(vertex(x, z))
                if i and j:
                    faces.extend([(n-len(axis)-1, n-1, n), (n-len(axis)-1, n, n-len(axis))])

    grid([-3., -2., 0., 2., 3.], [155., 157.5, 160.],
         lambda x, z: (x, 9.+max(0., 2.-abs(x)-abs(z-157.5)), z))
    grid([-1., 1.], [152., 153., 153.5, 154., 155.],
         lambda x, z: (x, 9.+(.5 if z in (153., 154.) else 0.), z))
    for sign in (-1, 1):
        grid([-4.5, -4., 0., 4., 4.5], [155., 159., 163.],
             lambda y, z: (sign*(6.+max(0., 2.-.5*abs(y)-abs(z-159.))), y, z))
    return points, faces


class Measurements(unittest.TestCase):
    def test_distinct_crests_width_and_ear_symmetry(self):
        points, faces = fixture()
        result = measure(points, faces)
        self.assertTrue(result["coverageComplete"])
        self.assertTrue(result["visualReviewRequired"])
        self.assertFalse(result["geometryModified"])
        self.assertAlmostEqual(result["nose"]["projectionCm"], 2.)
        self.assertAlmostEqual(result["nose"]["halfHeightWidthCm"], 2.)
        self.assertAlmostEqual(result["nose"]["heightCm"], 157.5)
        for lip in result["lipSections"]:
            self.assertAlmostEqual(lip["crestSpacingCm"], 1.)
            self.assertAlmostEqual(lip["upperProjectionCm"], .5)
        self.assertEqual(result["ears"]["negativeX"], result["ears"]["positiveX"])
        self.assertAlmostEqual(result["ears"]["negativeX"]["halfHeightWidthCm"], 4.)
        self.assertAlmostEqual(result["earPeakSpanXCm"], 16.)

    def test_missing_ear_and_flat_mouth_not_reported_as_zero(self):
        points, faces = fixture()
        points = [(x, 9. if z < 155. else y, z) for x, y, z in points]
        faces = [t for t in faces if all(points[i][0] > -5. for i in t)]
        result = measure(points, faces)
        self.assertFalse(result["coverageComplete"])
        self.assertIsNone(result["earPeakSpanXCm"])
        self.assertFalse(result["ears"]["negativeX"]["available"])
        self.assertFalse(result["lipSections"][1]["available"])
        self.assertNotIn("crestSpacingCm", result["lipSections"][1])
        with self.assertRaises(ValueError):
            measure(points, [])

    def test_project_frontmost_and_discard_degenerate_triangles(self):
        pts = [(-1., depth, 151.+z) for depth in (7., 10.) for z in (0., 2.)]
        pts.extend([(1., 7., 151.), (1., 10., 151.)])
        triangles = [(0, 0, 1), (2, 3, 5), (0, 1, 4)]
        self.assertEqual(raster(pts, triangles, [0.], [152.]), [[10.]])

    def test_binary_cli(self):
        points, faces = fixture()
        with tempfile.TemporaryDirectory() as tmp:
            head = Path(tmp)/"Head.bin"
            head.write_bytes(struct.pack("<ii", len(points), len(faces))
                             + b"".join(struct.pack("<fff", *p) for p in points)
                             + b"".join(struct.pack("<iii", *t) for t in faces))
            result = subprocess.run([sys.executable, "-B", str(Path(__file__).with_name("FaceLandmarks.py")),
                                     str(head)], capture_output=True, check=True)
            self.assertTrue(json.loads(result.stdout)["coverageComplete"])


if __name__ == "__main__":
    unittest.main()
