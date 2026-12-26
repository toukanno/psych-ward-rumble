"""表情補正の生成はUEのエクスポート結果を再現した一時データで検査する。"""
from pathlib import Path
import runpy
import struct
import sys
import tempfile
import unittest
from unittest.mock import MagicMock, patch

import Expressions


class ExpressionAssets(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.saved = self.root/'Saved'
        self.content = self.root/'Content'
        self.out = self.content/'WardData'/'Corrections2.bin'
        for path in (self.saved, self.out.parent, self.content/'Real'):
            path.mkdir(parents=True)
        self.dna = self.content/'Real'/'WardCast2_Head.uasset'
        self.dna.touch()
        self.editor = MagicMock()
        self.editor.Paths.project_content_dir.return_value = str(self.content)
        self.assets = {'/Game/Real/MisakiBob_V2', '/Game/Real/WardCast2_Head'}
        self.editor.EditorAssetLibrary.does_asset_exist.side_effect = self.assets.__contains__
        self.editor.WardMode.bake_expressions.return_value = True

    def export(self):
        with patch.dict(sys.modules, unreal=self.editor):
            runpy.run_path(str(Path(__file__).with_name('BakeFaces.py')))

    def test_failed_export_never_falls_back_to_previous_result(self):
        for failed in (-1, 2):
            stale = self.saved/f'Expression{failed}.bin'
            stale.write_bytes(b'old')
            self.editor.WardMode.bake_expressions.side_effect = lambda i: i != failed
            with self.assertRaisesRegex(RuntimeError, f'Expression{failed}.bin'):
                self.export()
            self.assertEqual(stale.read_bytes(), b'old')

    def test_unrecognized_head_and_local_only(self):
        self.assets.remove('/Game/Real/WardCast2_Head')
        with self.assertRaisesRegex(RuntimeError, 'WardCast2_Head'):
            self.export()
        self.dna.unlink()
        self.editor.WardMode.bake_expressions.reset_mock()
        self.export()
        self.editor.WardMode.bake_expressions.assert_called_once_with(-1)

    def test_complete_lod2_and_invalid_buffers(self):
        vertices = b''.join(struct.pack('<fff', n,0,0) for n in range(5999))
        layer = struct.pack('<ii',5999,0)+vertices
        reference = struct.pack('<i',2)+layer*2
        prefix = struct.pack('<iii',2,5999,1)+vertices+struct.pack('<ii',7,1)
        def shot(i,x):
            return prefix+struct.pack('<ifff',i,x,2,3)+layer
        (self.saved/'Expression-1.bin').write_bytes(reference)
        path = self.saved/'Expression2.bin'
        valid = shot(1,1)
        with patch.object(Expressions,'root',self.root):
            path.write_bytes(valid)
            Expressions.bake()
            result = self.out.read_bytes()
            self.assertEqual(struct.unpack('<iiiiiifff', result),
                             (0x57415244,2,1,7,1,1,1,3,-2))
            for broken in (valid[:-12], valid+b'!', shot(5999,1), shot(1,float('nan'))):
                path.write_bytes(broken)
                with self.assertRaises(ValueError):
                    Expressions.bake()
                self.assertEqual(self.out.read_bytes(),result)


if __name__ == '__main__':
    unittest.main()
