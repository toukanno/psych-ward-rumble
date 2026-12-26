import tempfile, unittest
from pathlib import Path
from CompareBench import load, compare
class Compare(unittest.TestCase):
    def test_compare(self):
        with tempfile.TemporaryDirectory() as folder:
            path=Path(folder)/"bench.csv"
            head="Hair,Frames,MedianFrameMs,MeanFPS,Low1PctFPS\n"
            path.write_text(head+"".join(f"{h},240,10,100,60\n" for h in (0,1) for _ in range(3)))
            a=load(path)
            path.write_text(head+"".join(f"{h},240,8,125,75\n" for h in (0,1) for _ in range(3)))
            b=load(path)
            self.assertEqual(len(compare(a,b)),6)
            self.assertAlmostEqual(compare(a,b)[0][-1],-20)
            self.assertAlmostEqual(compare(a,b)[1][-1],25)
            path.write_text(head+"0,240,0,100,60\n")
            with self.assertRaises(ValueError):load(path)
if __name__=="__main__":unittest.main()
