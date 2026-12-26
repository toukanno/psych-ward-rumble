"""実際のステージ生成式を最小限の記録用 Part に通す。UE の描画判定は行わない。"""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

TOOLS = Path(__file__).resolve().parent
SOURCE = TOOLS.parent / "Source" / "Ward"
MODE = (SOURCE / "WardMode.cpp").read_text(encoding="utf8")
BAYS = (SOURCE / "Bays.inl").read_text(encoding="utf8")


def section(code, begin, end):
    start = code.index(begin)
    return code[start:code.index(end, start)]


class Interior(unittest.TestCase):
    def test_collision_and_cutaway(self):
        self.assertIn('#include "WardInterior.h"', MODE)
        self.assertNotIn('WardInterior::', BAYS.split('void AWardHUD::BuildBays()')[0])
        self.assertIn('X > 110 - Margin', BAYS)
        self.assertIn('X > 255 - Margin', BAYS)
        self.assertIn('Ceiling->SetActorHiddenInGame(!Mode || !ShoulderView)', MODE)
        self.assertIn('C->SetCollisionEnabled(ECollisionEnabled::NoCollision)', MODE)

    def test_floor_batches(self):
        block = section(MODE, "for (int Checker = 0;", "B({0, 0, 1185}")
        self.assertIn("X = -16; X < 10;", block)
        self.assertIn("Y = -14; Y < 14;", block)
        self.assertIn("WardInterior::Guides", block)
        self.assertIn("S * WardInterior::GuideY", block)
        self.assertIn("(Span.Right - Span.Left) * .01", block)
        for mesh in ("Tiles", "LaneTrim"):
            self.assertIn(f"{mesh}->SetCollisionEnabled(ECollisionEnabled::NoCollision)", block)
            self.assertIn(f"{mesh}->SetCastShadow(false)", block)
            self.assertEqual(block.count(f"{mesh}->AddInstance("), 1)

    @unittest.skipUnless(shutil.which("c++"), "C++ compiler unavailable")
    def test_linen(self):
        block = section(BAYS, "// Linen surface", "UMaterialInstanceDynamic *Fabric")
        self.assertIn("if (!Series)", block)
        self.assertEqual(block.count("Sheets->CreateMeshSection_LinearColor("), 1)
        self.assertIn("Sheets->SetCollisionEnabled(ECollisionEnabled::NoCollision)", block)
        self.assertIn("WardLinen::Build(i,Door(i).X,i<3?-1.:1.", block)
        self.assertNotIn("0x98b1b5", MODE)
        self.assertIn("WardInterior::MattressWidth,WardInterior::CoverLength,4", BAYS)
        with tempfile.TemporaryDirectory() as temp:
            exe = Path(temp) / "TestLinen.exe"
            subprocess.run([shutil.which("c++"), "-std=c++17", "-Wall", "-Wextra", "-Werror",
                            str(TOOLS / "TestLinen.cpp"), "-o", str(exe)], check=True)
            subprocess.run([str(exe)], check=True)

    @unittest.skipUnless(shutil.which("c++"), "C++ compiler unavailable")
    def test_stage_layout(self):
        # UEの親コンポーネント参照だけを所有者IDに置換し、番号・看板の文字や座標は実式を使う。
        windows = section(MODE, "for (int S : {-1, 1})\n    {\n        double Y = S * 1310.", "Ceiling = Root();")
        windows = windows[:windows.index("auto Ray =")] + windows.split("DayRays.Add(Ray);", 1)[1]
        generation = "\n".join((
            section(MODE, "auto Sign = [&]", "B({WardInterior::FloorCenter"),
            section(MODE, "B({WardInterior::FloorCenter", "// Cook the instanced"),
            section(MODE, "B({0, 0, 1185}", "// Glazed nurses"),
            windows,
            section(MODE, "Part(Ceiling, {-250, 0,", "for (int J = -2; J <= 2; J++)"),
            section(MODE, "// Wall-mounted signage", "for (int X = -1; X <= 1; X++)"),
            section(BAYS, "for (int i = 0; i < 6;", "if (WearMaterial)"),
            section(BAYS, "Box(0, -18, 267,", "// Linen surface"),
        ))
        for owner in ("Room", "Dividers"):
            generation = generation.replace(owner+"->GetRootComponent()", owner)
        with tempfile.TemporaryDirectory() as temp:
            folder = Path(temp)
            doors = section(BAYS, "constexpr double Threshold", "int Bay(") + section(BAYS, "V Door(", "V ViaDoor(")
            (folder / "StageDoors.inl").write_text(doors, encoding="utf8")
            (folder / "StageGeometry.inl").write_text(generation, encoding="utf8")
            exe = folder / "TestInterior.exe"
            subprocess.run([shutil.which("c++"), "-std=c++17", "-Wall", "-Wextra", "-Werror",
                            "-I", temp, str(TOOLS / "TestInterior.cpp"), "-o", str(exe)], check=True)
            subprocess.run([str(exe)], check=True)


if __name__ == "__main__":
    unittest.main()
