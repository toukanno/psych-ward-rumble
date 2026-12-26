"""一体型モデルの顔・横顔・後頭部UVを、実際の原画9枚で検査する。"""
from pathlib import Path
import subprocess
import tempfile
import unittest

from PIL import Image
from TestAnatomy import COMPILER, TOOLS, compile_test


class PortraitProjection(unittest.TestCase):
    @unittest.skipUnless(COMPILER,"C++ compiler unavailable")
    def test_visible_portrait_texels(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder=Path(tmp)
            exe=compile_test(folder,"TestFallbackProjection.cpp")
            # 一時ファイルのみ。画像をリサイズ・補正せず、原画のRGB値を渡す。
            with (folder/"PortraitRGB.bin").open("wb") as raw:
                for name in ("WardMenV1","WardWomenV1","WardMenV2"):
                    with Image.open(TOOLS.parent/"Art"/(name+".png")) as image:
                        self.assertEqual(image.size,(1254,1254),name)
                        raw.write(image.convert("RGB").tobytes())
                for scan in (0,8,2,5,6,9):
                    with Image.open(TOOLS.parent/"Art"/f"Scan{scan}.png") as image:
                        self.assertEqual(image.size,(1254,1254) if scan in (0,2) else (1774,887),scan)
                        raw.write(image.convert("RGB").tobytes())
            result=subprocess.run([str(exe)],cwd=folder,capture_output=True,text=True,timeout=60)
            if result.returncode:
                self.fail(f"Portrait projection failed ({result.returncode})\n{result.stdout}{result.stderr}")
            print(result.stdout,end="")


if __name__=="__main__":
    unittest.main()
