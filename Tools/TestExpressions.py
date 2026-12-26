"""MorphBake.inl と同じ2層の合成データで検査。実際の人物素材は変更しない。"""
import math
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

import Expressions as app


HIGH=[(0.,0.,0.),(1.,0.,0.),(2.,0.,0.)]
LOW=[HIGH[0]]*5998+[HIGH[1]]
SHAPES=[(7,[(1,.25,.5,.75),(2,1.,1.,1.)]),(3,[])]


def layer(points,shapes=()):
    raw=bytearray(struct.pack('<ii',len(points),len(shapes)))
    for p in points:raw+=struct.pack('<fff',*p)
    for channel,offsets in shapes:
        raw+=struct.pack('<ii',channel,len(offsets))
        for delta in offsets:raw+=struct.pack('<ifff',*delta)
    return raw


def image(high=HIGH,shapes=SHAPES,low=LOW,low_shapes=()):
    return struct.pack('<i',2)+layer(high,shapes)+layer(low,low_shapes)


def correction(style):
    # LOD0 頂点1だけが LOD2 に残る。座標順と符号、空チャンネルの保持も比較。
    return (struct.pack('<iiiii',0x57415244,style,2,7,1)+
            struct.pack('<ifff',5998,.25,.75,-.5)+struct.pack('<ii',3,0))


class ExpressionsTests(unittest.TestCase):
    def setUp(self):
        folder=tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root=Path(folder.name)
        override=patch.object(app,'root',self.root)
        override.start()
        self.addCleanup(override.stop)
        for name in ('Saved','Content/Real','Content/WardData'):
            (self.root/name).mkdir(parents=True)
        self.source(-1).write_bytes(image(shapes=[]))

    def source(self,style):return self.root/'Saved'/f'Expression{style}.bin'
    def dest(self,style):return self.root/'Content/WardData'/f'Corrections{style}.bin'

    def add_cast(self,style):
        dna=self.root/'Content/Real'/f'WardCast{style}_Head.uasset'
        dna.write_bytes(b'dna')
        self.source(style).write_bytes(image())
        return dna

    def test_valid_roundtrip_and_optional_heads(self):
        app.check()
        for i in (0,5):self.add_cast(i)
        app.bake()
        app.check()
        for i in (0,5):self.assertEqual(self.dest(i).read_bytes(),correction(i))
        self.assertFalse(self.dest(1).exists())

    def test_truncated_complete_record_and_trailing_bytes(self):
        raw=image(low_shapes=[(8,[(1,1.,1.,1.),(0,.5,.5,.5)])])
        for bad in (raw[:3],raw[:11],raw[:-1],raw[:-16],raw+b'!',struct.pack('<i',3)+raw[4:]):
            self.source(0).write_bytes(bad)
            with self.assertRaises(ValueError):list(app.layers(0))

    def test_input_ranges_and_nonfinite_values(self):
        for head in ((0,0),(-1,0),(100001,0),(1,-1),(1,4097)):
            self.source(0).write_bytes(struct.pack('<iii',2,*head))
            with self.assertRaises(ValueError):list(app.layers(0))
        for bad in (image(high=[(math.inf,0.,0.)]),image(low=LOW[:-1]),
                    image(low=LOW[:-1]+[(math.nan,1.,1.)]),
                    image(shapes=[(-1,[])]),image(shapes=[(1,[(0,0.,0.,1.)]*4)]),
                    image(shapes=[(1,[(3,1.,1.,1.)])]),image(shapes=[(1,[(2,math.nan,0.,0.)])]),
                    image(low_shapes=[(1,[(-1,1.,1.,1.)])]),image(low_shapes=[(1,[(0,1.,math.inf,1.)])])):
            self.source(0).write_bytes(bad)
            with self.assertRaises(ValueError):list(app.layers(0))

    def test_bad_second_character_preserves_all_files(self):
        for i in (0,5):
            self.add_cast(i)
            self.dest(i).write_bytes(correction(i))
        # 1人目は変更があるため、先に上書きされると検出できる。
        self.source(0).write_bytes(image(shapes=[(4,[(1,1.,1.,1.)])]))
        for bad in (None,image()[:-16],image(shapes=[]),image(high=HIGH+[HIGH[0]]),
                    image(shapes=[(1,[(2,1.,1.,1.)])])):
            if bad is None:self.source(5).unlink()
            else:self.source(5).write_bytes(bad)
            with self.assertRaises((FileNotFoundError,ValueError)):app.bake()
            for i in (0,5):self.assertEqual(self.dest(i).read_bytes(),correction(i))
            self.assertEqual(len(list(self.dest(0).parent.iterdir())),2)

    def test_reference_matching(self):
        for first in ((.041,0.,0.),(100.,0.,0.)):
            self.source(-1).write_bytes(image(shapes=[],low=[first]+LOW[1:]))
            with self.assertRaisesRegex(ValueError,'reference match'):app.bake()

    def test_check_missing_stale_and_malformed(self):
        dna=self.add_cast(3)
        dest=self.dest(3)
        with self.assertRaises(FileNotFoundError):app.check()
        raw=correction(3)
        dest.write_bytes(raw)
        os.utime(dest,(1000000000,1000000000))
        with self.assertRaisesRegex(ValueError,'older'):app.check()
        os.utime(dna,(1000000000,1000000000))
        app.check()
        for bad in (raw[:3],raw[:-16],raw+b'!',correction(2),bytes(4)+raw[4:],
                    raw[:8]+struct.pack('<i',4097),raw[:12]+struct.pack('<iiii',3,0,4,0),
                    raw[:20]+struct.pack('<i',5999)+raw[24:],
                    raw[:24]+bytes(12)+raw[36:],
                    raw[:24]+struct.pack('<f',math.nan)+raw[28:]):
            dest.write_bytes(bad)
            with self.assertRaises(ValueError):app.check()
            self.assertEqual(dest.read_bytes(),bad)

    def test_optimized_cli_enforces_checks(self):
        script=self.root/'Tools/Expressions.py'
        script.parent.mkdir()
        shutil.copyfile(app.__file__,script)
        self.add_cast(0)

        def run(*args):
            return subprocess.run([sys.executable,'-B','-O',str(script),*args],capture_output=True)

        self.assertEqual(run('--check').returncode,1)
        self.assertEqual(run().returncode,0)
        self.assertEqual(run('--check').returncode,0)
        self.source(0).write_bytes(image()+b'!')
        failed=run()
        self.assertEqual(failed.returncode,1)
        self.assertIn(b'trailing bytes',failed.stderr)
        self.assertEqual(self.dest(0).read_bytes(),correction(0))


if __name__=='__main__':
    unittest.main()
