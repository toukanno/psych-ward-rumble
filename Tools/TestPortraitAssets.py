"""UE の外で旧版の残ったプロジェクトへの素材追加と再実行を検査する。"""
from pathlib import Path
import re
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

    def test_profile_material_upgrade_and_rerun(self):
        # V3 が存在していても6人の新マテリアルを生成し、旧版は保持する。
        current = {REAL + f"M_WardFaceSeamV4_{i}" for i in range(6)}
        old = {name.replace("V4_", "V3_") for name in current}
        self.assets.update(old)
        self.assets.difference_update(current)
        self.generate()
        self.assertEqual(self.created, current | {REAL + name for name in self.updated})
        self.assertTrue(old.issubset(self.assets))
        profiles = [call.args[0] for call in self.editor.load_asset.call_args_list
                    if call.args[0].removeprefix(REAL) in VerifyGraphics59.PROFILES]
        self.assertEqual(profiles, [REAL + "Ward" + suffix for suffix in
                         ("MenV1","WomenV1","MenV1","MenV2","MenV2","WomenV1") for _ in range(2)])
        self.created.clear()
        self.generate()
        self.assertFalse(self.created)

    def test_missing_side_photo_blocks_material_creation(self):
        self.assets.remove(REAL + "WardWomenV1")
        self.assets.remove(REAL + "M_WardFaceSeamV4_1")
        with self.assertRaisesRegex(RuntimeError, "WardWomenV1"):
            self.generate()

    def test_failed_groom_stops_build(self):
        self.editor.WardMode.build_ward_groom.side_effect = lambda *_: False
        with self.assertRaisesRegex(RuntimeError, "Hair0_V2"):
            self.generate()

    def test_repair_only_missing_texture_dependencies(self):
        self.generate()
        self.created.clear()
        missing = {name for name in VerifyGraphics59.REAL if name.startswith("T_")}
        for name in missing:
            self.assets.remove(REAL + name)
            group = "Skin" if name == "T_SkinMicroNormal" else "Eye"
            self.assets.add(f"/MetaHumanCharacter/Lookdev_UHM/{group}/Textures/{name}")
        tools = self.editor.AssetToolsHelpers.get_asset_tools.return_value
        tools.duplicate_asset.side_effect = self.create
        self.generate()
        self.generate()
        self.assertEqual(self.created, {REAL + name for name in missing})
        self.assertEqual(tools.duplicate_asset.call_count, 3)

    def test_build_guards_include_scans_and_texture_dependencies(self):
        build = (TOOLS.parent / "Build.cmd").read_text(encoding="utf8")
        scans = re.search(r'set "WARD_SCANS=([^"]+)"',build).group(1).split()
        self.assertEqual({"Scan"+n for n in scans}, set(VerifyGraphics59.SCANS))
        textures = re.search(r'set "WARD_FACE_TEXTURES=([^"]+)"',build).group(1).split()
        self.assertEqual(set(textures), {n for n in VerifyGraphics59.REAL if n.startswith("T_")})
        for phase in build.split("if defined WARD_REFRESH ("):
            self.assertIn("%WARD_FACE_TEXTURES%",phase)
            for prefix in ("Scan", "M_Scan"):
                self.assertIn(rf'for %%i in (%WARD_SCANS%) do if not exist "%~dp0Content\Real\{prefix}%%i.uasset"',phase)


if __name__ == "__main__":
    unittest.main()
