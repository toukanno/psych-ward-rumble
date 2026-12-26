"""Offline scan checks. Synthetic samples are plain RGB tuples, no images are written."""
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

import ScanAudit as audit
import PortraitAudit


class ScanTests(unittest.TestCase):
    def test_portraits_and_collar_ramps(self):
        for i in PortraitAudit.SCANS:
            if not (audit.ROOT/"Art"/f"Scan{i}.png").is_file():self.skipTest("Portrait scan unavailable")
        report=PortraitAudit.audit()
        self.assertEqual(len(report["intervals"]),18)
        self.assertTrue(all(item["samples"]>0 and item["keyed"]==0 for item in report["intervals"].values()))
        self.assertFalse(report["gpuVerified"])
        self.assertEqual(len(report["rimChannelDeltas"]),3)
        self.assertLessEqual(report["maxRimChannelDelta"],2)
        source=(audit.ROOT/"Source/Ward/WardMode.cpp").read_text(encoding="utf8")
        self.assertIn("FirstRow=(ID==4 || ID==5)?3:0",source)
        self.assertIn("WardScan::Inset(Job,Section,Row[2],Back!=0)",source)
    def test_collar_matches_opposite_edges(self):
        # 左右を取り違えると同じサンプルでも100以上の差が出る。
        rgb={(1,5):(210,122,96),(4,5):(45,42,39),(8,6):(45,44,40),(9,6):(210,105,96)}
        self.assertEqual(PortraitAudit.join_deltas(rgb,(5,1,4),(6,8,9)),[17,2])

    def test_threshold_rejects_skin_and_red_badge(self):
        self.assertTrue(audit.magenta((241, 12, 240)))
        self.assertTrue(audit.magenta((182, 88, 186)))
        self.assertFalse(audit.magenta((174, 115, 104)))
        self.assertFalse(audit.magenta((248, 94, 146)))
        self.assertFalse(audit.magenta((180, 173, 178)))

    def test_texel_centres_and_filter_footprint(self):
        self.assertEqual(audit.texel_bounds(6.5, 9.5), (6, 9))
        self.assertEqual(audit.texel_bounds(6., 10.), (5, 10))
        self.assertEqual(audit.span(10, 50), (16., 44.))
        self.assertAlmostEqual(audit.span(20, 30)[0], 23.2)
        with self.assertRaises(ValueError):
            audit.texel_bounds(-1, 9)
        pixels = {(x, 1): (200, 14, 200) if x == 5 else (50, 50, 50) for x in range(5, 11)}
        self.assertEqual(audit.count_interval(pixels, 1, 6., 10.), (6, [5]))

    def test_separate_authored_and_intermediate_boundaries(self):
        group = [(400, 100, 150, 900, 940), (402, 110, 140, 880, 930)]
        front = list(audit.intervals(group, False))
        back = list(audit.intervals(group, True))
        self.assertEqual(front, [("authored", 400, 106, 144), ("interpolated", 401, 111, 139),
                                 ("authored", 402, 116, 134)])
        self.assertEqual(back[1], ("interpolated", 401, 896, 929))

    def test_vertical_filter_boundary_and_dynamic_inset(self):
        rows = [(395, 159, 256, 991, 1087), (400, 157, 232, 1013, 1088)]
        full = audit.profiles(audit.ROOT / "Source/Ward/Profiles.inl")
        offsets = audit.pads(audit.ROOT / "Source/Ward/WardScan.h", full)
        before = list(audit.intervals(rows, False, 0, 1))
        after = list(audit.intervals(rows, False, 0, 1, offsets))
        self.assertEqual(audit.texel_bounds(*before[2][2:])[1], 240)
        self.assertLess(audit.texel_bounds(*after[2][2:])[1], 235)
        envelope = [entry for entry in audit.filtered(after) if entry[0] == "filterEnvelope"]
        self.assertLess(audit.texel_bounds(*envelope[2][2:])[1], 235)
        for (job, section), group in full.items():
            for back in (False, True):
                bounds = audit.intervals(group, back, job, section, offsets)
                for _, _, lo, hi in bounds:
                    self.assertLess(lo, hi)
                    audit.texel_bounds(lo, hi)

    @unittest.skipUnless(shutil.which("c++"), "Native C++ compiler unavailable")
    def test_cpp_inset_lookup(self):
        # C++本体と監査用テーブルの引数順・左右・表裏の取り違えを検出。
        source = """
        #include "WardScan.h"
        int main() {
            for(const auto &row:WardScan::Pads) {
                auto pad=WardScan::Inset(row.Job,row.Section,row.Y,row.Back!=0);
                if(pad.Left!=row.Left || pad.Right!=row.Right) return 1;
            }
            for(int job=0;job<3;++job)for(int back=0;back<2;++back) {
                auto pad=WardScan::Inset(job,0,200,back!=0);
                if(pad.Left || pad.Right)return 2;
            }
            return 0;
        }
        """
        with tempfile.TemporaryDirectory() as directory:
            exe = Path(directory) / "test-insets"
            subprocess.run([shutil.which("c++"), "-std=c++17", "-x", "c++", "-",
                            "-I", str(audit.ROOT / "Source/Ward"), "-o", str(exe)],
                           input=source, text=True, check=True)
            subprocess.run([str(exe)], check=True)

    @unittest.skipUnless(all((audit.ROOT / "Art" / f"Scan{n}.png").is_file() for n in range(3)),
                         "Ward source scans absent from this checkout")
    def test_real_uniforms(self):
        results = audit.audit()
        self.assertEqual(len(results["scans"]), 3)
        for key, sections in results["scans"].items():
            self.assertEqual(set(sections), set(audit.NAMES))
            for name, modes in sections.items():
                for mode, row in modes.items():
                    with self.subTest(scan=key, section=name, mode=mode):
                        self.assertGreater(row["spans"], 0)
                        self.assertGreater(row["texels"], 0)
                        self.assertEqual(row["keyed"], 0, row["hits"])
        self.assertGreater(results["totals"]["interpolated"]["spans"], 0)
        self.assertTrue(results["visualReviewRequired"])
        self.assertFalse(results["gpuFilteringVerified"])


if __name__ == "__main__":
    unittest.main()
