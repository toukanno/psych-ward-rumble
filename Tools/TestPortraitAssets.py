"""UE の外で旧版の残ったプロジェクトへの素材追加と再実行を検査する。"""
from pathlib import Path
import runpy
import sys
import unittest
from unittest.mock import MagicMock, patch

import VerifyGraphics59

TOOLS = Path(__file__).parent
REAL = "/Game/Real/"


class PortraitAssets(unittest.TestCase):
    def setUp(self):
        self.editor = MagicMock()
        self.updated = {"M_Cornea_V2", "MisakiBob_V2", "Hair6_V2"}
        self.updated.update(f"Hair{i}_V2" for i in range(5))
        self.updated.update(f"M_Fibre{i}_V2" for i in range(6))
        # 旧版のファイルと、すでに生成済みの新版以外の素材を模擬する。
        self.old = {REAL + name[:-3] for name in self.updated}
        self.assets = {REAL + name for name in VerifyGraphics59.REAL if name not in self.updated} | self.old
        self.created = set()
        self.editor.EditorAssetLibrary.does_asset_exist.side_effect = self.assets.__contains__
        self.editor.load_asset.side_effect = lambda path: path if path in self.assets else None
        self.editor.AssetToolsHelpers.get_asset_tools.return_value.create_asset.side_effect = self.create
        self.editor.WardMode.build_ward_groom.side_effect = self.groom

    def create(self, name, folder, *_):
        path = folder + "/" + name
        self.assertNotIn(path, self.assets)
        self.assets.add(path)
        self.created.add(path)
        return MagicMock()

    def groom(self, style, material):
        self.assertEqual(material, REAL + f"M_Fibre{style if style < 6 else 0}_V2")
        self.create("MisakiBob_V2" if style == 5 else f"Hair{style}_V2", "/Game/Real")
        return True

    def generate(self, script="Portrait.py"):
        with patch.dict(sys.modules, {"unreal": self.editor}):
            runpy.run_path(str(TOOLS / script))

    def test_upgrade_and_rerun(self):
        self.generate()
        self.assertEqual(self.created, {REAL + name for name in self.updated})
        self.assertTrue(self.old.issubset(self.assets))
        self.created.clear()
        self.generate()
        self.generate("BakeFaces.py")
        self.assertFalse(self.created)
        self.assets.remove(REAL + "MisakiBob_V2")
        self.generate("BakeFaces.py")
        self.assertEqual(self.created, {REAL + "MisakiBob_V2"})

    def test_failed_groom_stops_build(self):
        self.editor.WardMode.build_ward_groom.side_effect = lambda *_: False
        with self.assertRaisesRegex(RuntimeError, "Hair0_V2"):
            self.generate()


if __name__ == "__main__":
    unittest.main()
