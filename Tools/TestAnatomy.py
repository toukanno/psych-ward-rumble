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
            block('static void WardUseTorsoLOD','void AWardHUD::AnimateFace'))


COMPILER=next((shutil.which(name) for name in ("c++","g++","clang++","cl") if shutil.which(name)),None)


def compile_test(folder,test="TestAnatomy.cpp"):
    mode=(SOURCE/'WardMode.cpp').read_text(encoding='utf8')
    (folder/'GameAnatomy.inl').write_text(extracted(mode),encoding='utf8')
    exe=folder/(Path(test).stem+".exe")
    if Path(COMPILER).stem.lower()=="cl":
        args=["/std:c++17","/EHsc","/utf-8","/O1",f"/I{folder}",f"/I{TOOLS}",f"/I{SOURCE}",str(TOOLS/test),f"/Fe:{exe}"]
    else:
        args=["-std=c++17","-Wall","-Wextra","-Werror","-O1","-I",str(folder),"-I",str(TOOLS),
              "-I",str(SOURCE),str(TOOLS/test),"-o",str(exe)]
    subprocess.run([COMPILER,*args],cwd=folder,check=True,timeout=120)
    return exe


class GameAnatomy(unittest.TestCase):
    @unittest.skipUnless(COMPILER,'C++ compiler unavailable')
    def test_game_anatomy_generation(self):
        with tempfile.TemporaryDirectory() as tmp:
            subprocess.run([str(compile_test(Path(tmp)))],check=True)


if __name__=='__main__':unittest.main()
