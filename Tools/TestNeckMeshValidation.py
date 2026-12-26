import struct
import unittest
from NeckMeshValidation import read_head

def mesh(points=((0,0,0),(1,0,0),(0,1,0)), triangles=((0,1,2),)):
    return (struct.pack("<ii",len(points),len(triangles)) +
            b"".join(struct.pack("<fff",*p) for p in points) +
            b"".join(struct.pack("<iii",*t) for t in triangles))

class HeadMeshTests(unittest.TestCase):
    def test_valid(self):
        positions, triangles = read_head(mesh())
        self.assertEqual(len(positions),3)
        self.assertEqual(triangles,[(0,1,2)])
    def test_bad_header(self):
        for data in (b"",struct.pack("<ii",-1,1),struct.pack("<ii",100001,1)):
            with self.assertRaises(ValueError): read_head(data)
    def test_length(self):
        for data in (mesh()[:-1],mesh()+b"x"):
            with self.assertRaisesRegex(ValueError,"byte length"): read_head(data)
    def test_nonfinite(self):
        for x in (float("nan"),float("inf")):
            with self.assertRaisesRegex(ValueError,"non-finite"): read_head(mesh(((x,0,0),(1,0,0),(0,1,0))))
    def test_bad_indices(self):
        for t in ((0,1,3),(-1,1,2),(0,0,2)):
            with self.assertRaisesRegex(ValueError,"triangle indices"): read_head(mesh(triangles=(t,)))

if __name__=="__main__":
    unittest.main()
