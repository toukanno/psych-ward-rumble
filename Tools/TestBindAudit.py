"""Head.py 互換の合成バイナリで、首と参照骨格の検査を再現。実データは変更しない。"""
import json
import math
from pathlib import Path
import struct
import tempfile
import unittest

from BindAudit import audit_bind


class BindTests(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.path=Path(tmp.name)/'Bind.bin'
        self.rim=list(reversed(range(50)))
        self.points=[(math.cos(k*math.pi/25),math.sin(k*math.pi/25),147.) for k in range(50)]
        self.points.append((0.,0.,162.))
        h=math.sqrt(.5)
        self.bones=[(-1,b'root\0',(1.,2.,145.,0.,0.,h,h)),
                    (0,b'neck_01\0',(3.,0.,2.,h,0.,0.,h)),
                    (1,b'head\0',(0.,1.,0.,0.,0.,0.,1.))]
        self.weights=[[(1,.25),(2,.75)] for _ in self.points]

    def pack(self):
        data=bytearray(struct.pack('<ii',len(self.bones),len(self.weights)))
        for parent,name,transform in self.bones:
            data+=struct.pack('<ii',parent,len(name))+name+struct.pack('<7f',*transform)
        for links in self.weights:
            data+=struct.pack('<i',len(links))
            for item in links:data+=struct.pack('<if',*item)
        return data

    def run_audit(self,data=None):
        self.path.write_bytes(self.pack() if data is None else data)
        return audit_bind(self.path,self.points,self.rim)

    def test_rotated_parent_and_rim_order(self):
        report=self.run_audit()
        json.dumps(report,allow_nan=False)
        self.assertEqual(report['warnings'],[])
        self.assertEqual(report['weightedRimVertices'],50)
        self.assertEqual([v['vertex'] for v in report['rimVertices']],self.rim)
        self.assertEqual([b['sumWeight'] for b in report['rimInfluenceBones']],[37.5,12.5])
        for kind,expected in [('neck',(1.,5.,147.)),('head',(1.,5.,148.))]:
            position=report['namedCandidates'][kind][0]['referenceCm']
            for a,b in zip(position,expected):self.assertAlmostEqual(a,b)

    def test_warnings_do_not_replace_weights(self):
        self.weights[0]=[]
        self.weights[1]=[(0,0.)]
        self.weights[2]=[(1,.2),(1,.4)]
        self.bones[2]=(-1,b'forehead\0',(0.,0.,1.,0.,0.,0.,2.))
        report=self.run_audit()
        self.assertEqual(report['unweightedVertices'],2)
        self.assertEqual(report['weightedRimVertices'],48)
        self.assertEqual(report['nonUnitWeightVertices'],1)
        self.assertEqual(report['namedCandidates']['head'],[])
        self.assertGreaterEqual(len(report['warnings']),5)
        self.assertAlmostEqual(report['rimVertices'][-3]['weightSum'],.6)

    def test_truncation_mismatch_and_trailing_bytes(self):
        data=self.pack()
        for variant in (data[:3],data[:21],data[:-1],data+b'\0',struct.pack('<ii',1,52)):
            with self.assertRaises(ValueError):self.run_audit(variant)
        self.rim[-1]=self.rim[0]
        with self.assertRaises(ValueError):self.run_audit()

    def test_hierarchy_and_transforms(self):
        for parent,rot in ((2,(0.,0.,0.,1.)),(-2,(0.,0.,0.,1.)),(1,(0.,0.,0.,0.)),(1,(0.,0.,0.,math.inf))):
            self.bones[2]=(parent,b'head\0',(0.,0.,1.,*rot))
            with self.assertRaises(ValueError):self.run_audit()

    def test_invalid_influences(self):
        for links in ([(3,1.)],[(-1,1.)],[(1,math.nan)],[(1,-.1)],[(1,1.4)],[(2,.01)]*65):
            self.weights[-1]=links
            with self.assertRaises(ValueError):self.run_audit()


if __name__=='__main__':
    unittest.main()
