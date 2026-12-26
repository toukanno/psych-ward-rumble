"""Synthetic closed scalp and chin, with direct C++ comparison against WARD headers."""
import json
import math
from pathlib import Path
import re
import shutil
import struct
import subprocess
import tempfile
import unittest
from unittest.mock import patch

import BodyProportions as app
import CheckNeck


def fixture():
    ring=range(50)
    xyz=[(5.*math.sin(math.pi*i/25),depth*math.cos(math.pi*i/25),z)
         for z,depth in ((146.,4.),(151.5,10.)) for i in ring]
    xyz.extend([(0.,0.,171.),(.5,9.,150.),(0.,0.,188.)])
    triangles=[]
    for i in ring:
        j=(i+1)%50
        triangles.extend([(i,j,i+50),(i+50,j,j+50)])
        # 顎は閉じた三角形の内側の局所最小。頭頂の上の孤立頂点は描画に使わない。
        if i==0:triangles.extend([(50,51,101),(51,100,101),(100,50,101)])
        else:triangles.append((i+50,j+50,100))
    return xyz,triangles,list(ring)


class ProportionTests(unittest.TestCase):
    def test_surface_and_all_uniforms(self):
        points,faces,rim=fixture()
        data=app.measure(points,faces,rim)
        json.dumps(data,allow_nan=False)
        self.assertTrue(data['available'] and data['visualReviewRequired'])
        self.assertFalse(data['geometryModified'])
        self.assertEqual(data['crown']['vertex'],100)
        self.assertEqual(data['chinProxy']['vertex'],101)
        self.assertEqual({(r['profile'],r['uniform']) for r in data['rows']},
                         {(p,j) for p in range(6) for j in range(3)})
        for row in data['rows']:
            length=row['crownZCm']-row['chinProxyZCm']
            self.assertAlmostEqual(row['headLengthCm'],length)
            self.assertAlmostEqual(row['heightInHeads'],row['crownZCm']/length)
            self.assertGreater(row['chinProxyZCm'],row['neckRingCenterCm'][2])
        for p in range(6):
            ratios=[r['heightInHeads'] for r in data['rows'] if r['profile']==p]
            self.assertAlmostEqual(min(ratios),max(ratios))

    def test_missing_or_clipped_landmarks(self):
        points,faces,rim=fixture()
        for target,location,key in ((100,(0.,0.,163.),'crownZCm'),
                                    (101,(.5,7.,150.),'chinProxyZCm')):
            pts=points.copy()
            pts[target]=location
            data=app.measure(pts,faces,rim)
            self.assertFalse(data['available'])
            for row in data['rows']:
                self.assertIsNone(row[key])
                self.assertIsNone(row['heightInHeads'])
        self.assertFalse(app.measure(points,[t for t in faces if t!=(50,51,101)],rim)['available'])
        with self.assertRaisesRegex(ValueError,'neck seam'):app.measure(points,faces,rim[:-1])

    def test_binary_and_missing_file(self):
        points,faces,_=fixture()
        src=(app.SOURCE/'WardMode.cpp').read_text(encoding='utf8')
        rim=list(map(int,re.findall(r'\d+',src.split('int Rim[] = {')[1].split('}')[0])))
        # 実ファイルと同じ頂点番号を使用し、顔外の別パーツも混ぜる。
        xyz=[(0.,0.,0.)]*6002
        idx=rim+list(range(53))
        for i,p in enumerate(points):xyz[idx[i]]=p
        xyz[5999:]=[(0.,0.,200.),(0.,1.,200.),(1.,0.,200.)]
        triangles=[tuple(idx[i] for i in t) for t in faces]+[(5999,6000,6001)]
        with tempfile.TemporaryDirectory() as folder:
            path=Path(folder)/'Content/WardData/Head.bin'
            path.parent.mkdir(parents=True)
            missing=app.inspect_head(path)
            self.assertFalse(missing['available'])
            self.assertIn('Missing Head.bin',missing['reason'])
            path.write_bytes(struct.pack('<ii',len(xyz),len(triangles))+
                             b''.join(struct.pack('<fff',*p) for p in xyz)+
                             b''.join(struct.pack('<iii',*t) for t in triangles))
            data=app.inspect_head(path)
            self.assertTrue(data['available'])
            self.assertEqual(data['crown']['referenceCm'][2],171.)
            # 最小の参照骨格を添え、既存の検査の保存先にも同じ測定が残ることを確認する。
            path.with_name('Bind.bin').write_bytes(
                struct.pack('<iiii',1,len(xyz),-1,5)+b'head\0'+
                struct.pack('<7f',0.,0.,150.,0.,0.,0.,1.)+struct.pack('<iif',1,0,1.)*len(xyz))
            with patch.object(CheckNeck,'ROOT',Path(folder)):
                CheckNeck.verify_topology(src)
            report=json.loads((Path(folder)/'Saved/Release/MeshAudit.json').read_text(encoding='utf8'))
            self.assertEqual(report['bodyProportions'],json.loads(json.dumps(data)))

    def test_native_shape_scale_and_shoulders(self):
        compiler=shutil.which('c++')
        if not compiler:self.skipTest('C++ compiler unavailable')
        cpp=r"""
#include "WardScalp.h"
#include "WardSeam.h"
#include "WardBodyData.h"
#include "WardApparel.h"
#include <cstdio>
struct Point {
    double X,Y,Z;
    Point(double x,double y,double z):X(x),Y(y),Z(z){}
};
int main() {
    for(int p=0;p<6;++p) for(int j=0;j<3;++j) {
        const double s=WardSeam::Scale(j,p);
        const auto z=[&](double h){return 1036*s+WardScalp::Shape(Point(0.,0.,h),p).Z*s/.145;};
        const auto &arms=WardApparel::Limb[j];
        const double span=(arms[0].Shoulder-arms[1].Shoulder)*WardBody::Select(WardBody::Breadths,p)*s;
        std::printf("%.17g %.17g %.17g %.17g %.17g %.17g\n",
                    z(171.),z(150.),z(161.),(1036.-5.)*s,2*WardSeam::Width(p)*s,span);
    }
}
"""
        with tempfile.TemporaryDirectory() as folder:
            exe=Path(folder)/'check.exe'
            subprocess.run([compiler,'-Wall','-Wextra','-Werror','-std=c++17','-I',str(app.SOURCE),
                            '-x','c++','-','-o',str(exe)],input=cpp,text=True,check=True)
            lines=subprocess.check_output([str(exe)],text=True).splitlines()
        self.assertEqual(len(lines),18)
        for line,row in zip(lines,app.measure(*fixture())['rows']):
            s=app.scale(row['profile'],row['uniform'])
            values=[row['crownZCm'],row['chinProxyZCm'],1036*s+app.head_z(161.,row['profile'])*s/.145,
                    row['neckRingCenterCm'][2],row['neckRingWidthCm'],row['shoulderJointSpanCm']]
            self.assertEqual(len(line.split()),len(values))
            for value,expected in zip(values,map(float,line.split())):self.assertAlmostEqual(value,expected,places=10)


if __name__=='__main__':
    unittest.main()
