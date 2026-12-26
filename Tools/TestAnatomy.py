"""製品の胴・四肢の生成式をそのままコンパイルし、描画前のメッシュを検査する。"""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

TOOLS=Path(__file__).resolve().parent
SOURCE=TOOLS.parent/'Source/Ward'


def extracted(code):
    def block(start,end):
        a=code.index(start)
        return code[a:code.index(end,a)]
    # 三角形の分割、服の起伏、LODの選択をテスト用に再実装しない。
    return (block('struct FWardSurface','} // namespace')+'\n'+
            block('void FContender::SelectTorso','void FContender::SkinArms'))


def compile_test(folder):
    mode=(SOURCE/'WardMode.cpp').read_text(encoding='utf8')
    (folder/'GameAnatomy.inl').write_text(extracted(mode),encoding='utf8')
    exe=folder/'Anatomy.exe'
    subprocess.run([shutil.which('c++'),'-std=c++17','-Wall','-Wextra','-Werror',
                    '-I',str(folder),'-I',str(SOURCE),str(TOOLS/'TestAnatomy.cpp'),'-o',str(exe)],check=True)
    return exe


class GameAnatomy(unittest.TestCase):
    @unittest.skipUnless(shutil.which('c++'),'C++ compiler unavailable')
    def test_game_anatomy_generation(self):
        with tempfile.TemporaryDirectory() as tmp:
            subprocess.run([str(compile_test(Path(tmp)))],check=True)


if __name__=='__main__':unittest.main()
