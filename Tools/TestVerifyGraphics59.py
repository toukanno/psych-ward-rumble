"""Offline fixtures for the Windows graphics runner. These tests never launch Unreal."""
import csv
from contextlib import ExitStack, redirect_stdout, redirect_stderr
import io
from itertools import product
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import VerifyGraphics59 as verify


class Runner(unittest.TestCase):
    def setUp(self):
        self.stack = ExitStack()
        self.addCleanup(self.stack.close)
        self.stack.enter_context(redirect_stdout(io.StringIO()))
        self.stack.enter_context(redirect_stderr(io.StringIO()))
        self.root = Path(self.stack.enter_context(tempfile.TemporaryDirectory())).resolve()
        self.stage = self.root / "Saved/Release/stage"
        self.logs = self.root / "Saved/Graphics59"
        self.engine = self.root / "Engine"
        for folder in ("Art", "Content/Real", "Content/WardData", "Tools", "Source", "Engine/Build"):
            (self.root / folder).mkdir(parents=True)
        for name in verify.SCANS + verify.PROFILES:
            (self.root / f"Art/{name}.png").write_bytes(b"art")
        (self.root / "Ward.uproject").write_text("{}")
        (self.engine / "Build/Build.version").write_text("fixture")
        self.rig = self.root / "Content/Real/WardCast0_Head.uasset"
        self.rig.write_bytes(b"custom rig")
        self.scan = self.root / "Content/Real/Scan1.uasset"
        self.scan.write_bytes(b"old scan")

        def mock(target, key, **kw):
            return self.stack.enter_context(patch.object(target, key, **kw))

        mock(verify.sys, "platform", new="win32")
        mock(verify.Release, "find_engine", return_value=self.engine)
        self.version = mock(verify.Release, "read_engine_version", return_value=(5, 9, 1))
        self.preflight = mock(verify.Release, "preflight", return_value={"level0RGBA8Bytes": 1024})
        self.release = mock(verify.Release, "release", side_effect=self.build)
        self.simulate = mock(verify.Release, "release_suite", return_value=({}, {"0": {"matches": 90}}))
        self.run_tool = mock(verify.Release, "run", side_effect=self.measure)
        mock(verify.AssetAudit, "render_info", return_value={"r.Nanite": None})
        self.frames = mock(verify.GraphicsReview, "export_frames", return_value=self.logs / "Ward03-Review.zip")
        self.review = mock(verify.GraphicsReview, "generate", return_value=self.stage / "GraphicsReview.html")
        mock(verify.Release, "status")
        self.replay = mock(verify, "validate_replay")
        self.bundle = mock(verify.WindowsBundle, "publish", return_value={"archive":"bundle.zip","sha256":"a"*64})
        self.validate = mock(verify.VisualQA, "validate")
        self.compare = mock(verify.VisualQA, "compare", return_value={"count": 180, "visualReviewRequired": True})

    def build(self, args, on_stage):
        self.assertTrue(args.test_bundle)
        self.assertFalse(any((args.cloud, args.verify_cloud, args.rebuild_cast, args.test_local, args.steam)))
        self.assertEqual(self.rig.read_bytes(), b"custom rig")
        for name in verify.REAL:
            asset = self.root / "Content/Real" / (name + ".uasset")
            if not asset.exists():
                asset.write_bytes(b"generated")
        for name in ("Head.bin", "Bind.bin", "Corrections0.bin"):
            (self.root / "Content/WardData" / name).write_bytes(b"generated")
        on_stage(self.stage)
        for suite, count in (("VisualQA", 216), ("EnvironmentQA", 28), ("PoseQA", 90),
                             ("FacilityQA", 16), ("HandQA", 36), ("Test", len(verify.Release.GAMEPLAY_SHOTS))):
            folder = self.stage / suite
            folder.mkdir(parents=True, exist_ok=True)
            (folder / "manifest.json").write_text(json.dumps({
                "count": count, "captureValidated": True, "screenshots": [{}] * count}))
        return self.stage

    def measure(self, label, cmd, timeout):
        self.assertIn("--gpu-memory", cmd)
        self.assertEqual(cmd.count("--resolution"), 2)
        self.assertEqual(cmd.count("--quality"), 3)
        output = cmd[cmd.index("--output") + 1]
        with output.open("w", newline="") as f:
            writer = csv.writer(f)
            writer.writerow("Width Height Quality Hair Run Frames MedianFrameMs MedianGPUMs MeanFPS Low1PctFPS".split())
            for (w, h), quality, hair in product(verify.RESOLUTIONS, verify.QUALITIES, (1, 0)):
                writer.writerow([w, h, quality, hair, 1, 240, 20, "", 50, 40])
        (self.stage / "GraphicsBenchmark-DeviceMemory.csv").write_text("Status\nunavailable\n")

    def verify(self, baseline=None):
        result = verify.verify_once(self.root, baseline)
        for path in (self.logs / "last.json", self.logs / result["run"] / "report.json"):
            self.assertEqual(json.loads(path.read_text(encoding="utf-8")), result)
        self.assertTrue(result["visualReviewRequired"])
        return result

    def test_local_release_and_evidence(self):
        result = self.verify()
        self.assertEqual(result["state"], "passed_pending_visual_review", result)
        self.assertEqual(result["screenshots"]["Test"], 26)
        self.assertEqual(sum(result["screenshots"].values()), 412)
        self.assertEqual(result["seriesMatches"] + result["matrixMatches"], 180)
        self.assertEqual(result["benchmark"]["runs"], 12)
        self.assertFalse(result["benchmark"]["deviceWideSamplesAvailable"])
        self.preflight.assert_called_once_with(False)
        self.simulate.assert_called_once_with(self.stage)
        self.compare.assert_not_called()
        self.frames.assert_called_once()
        self.assertEqual(result["reviewArchive"], str(self.logs / "Ward03-Review.zip"))
        self.review.assert_called_once_with(self.stage, None)
        self.assertEqual(result["reviewPage"], "GraphicsReview.html")
        self.assertEqual(result["archive"], "bundle.zip")
        self.bundle.assert_called_once()
        self.replay.assert_called_once_with(self.stage/"Test/Saved/ReplayTrace.txt")
        self.assertIsNone(result["sourceCommit"])
        self.assertIsNone(result["sourceWorkingTreeDirty"])

    def test_git_source_is_in_reports_and_bundle_inputs(self):
        commit = "c" * 40
        with patch.object(verify, "git_source", return_value=(commit, True)):
            result = self.verify()
        self.assertEqual(result["sourceCommit"], commit)
        self.assertIs(result["sourceWorkingTreeDirty"], True)
        self.assertEqual(self.bundle.call_args.args[2]["sourceCommit"], commit)

    def test_git_head_change_prevents_zip(self):
        with patch.object(verify, "git_source", side_effect=[("a" * 40, False), ("b" * 40, False)]):
            result = self.verify()
        self.assertEqual(result["state"], "failed")
        self.assertIn("Git HEAD changed", result["error"]["message"])
        self.bundle.assert_not_called()

    def test_git_source_records_dirty_and_ignores_outer_repos(self):
        commit = "c" * 40
        with patch.object(verify.subprocess, "check_output",
                          side_effect=[f"{self.root}\n{commit}\n", "?? Source/Edit.cpp\n",
                                       f"{self.root.parent}\n{commit}\n", FileNotFoundError()]):
            self.assertEqual(verify.git_source(self.root), (commit, True))
            self.assertEqual(verify.git_source(self.root), (None, None))
            self.assertEqual(verify.git_source(self.root), (None, None))

    def test_git_status_failure_keeps_known_head(self):
        commit = "c" * 40
        with patch.object(verify.subprocess, "check_output",
                          side_effect=[f"{self.root}\n{commit}\n", OSError("unavailable")]):
            self.assertEqual(verify.git_source(self.root), (commit, None))

    def test_replay_failure_prevents_zip(self):
        self.replay.side_effect = ValueError("bad trace")
        result = self.verify()
        self.assertEqual(result["phase"], "validate_runtime")
        self.assertEqual(result["state"], "failed")
        self.bundle.assert_not_called()

    def test_legacy_gameplay_count_blocks_current_build(self):
        def old_build(*args, **kwargs):
            stage = self.build(*args, **kwargs)
            (stage / "Test/manifest.json").write_text(json.dumps({
                "count": 20, "captureValidated": True, "screenshots": [{}] * 20}))
            return stage
        self.release.side_effect = old_build
        result = self.verify()
        self.assertEqual(result["state"], "failed")
        self.assertIn("Incomplete capture: Test", result["error"]["message"])
        self.frames.assert_not_called()
        self.bundle.assert_not_called()

    def test_no_success_on_archive_error(self):
        self.bundle.side_effect = OSError("disk full")
        result = self.verify()
        self.assertEqual(result["phase"], "archive_test_build")
        self.assertEqual(result["state"], "failed")
        self.assertNotIn("archive",result)

    def test_backup_keeps_previous_inputs(self):
        result = self.verify()
        self.assertEqual((self.logs / result["run"] / "backup/Content/Real/Scan1.uasset").read_bytes(), b"old scan")
        self.assertEqual(self.scan.read_bytes(), b"generated")

    def test_previous_capture_comparison(self):
        previous = self.root / "previous/VisualQA/Saved"
        result = self.verify(previous)
        self.validate.assert_called_once_with(previous, baseline=True)
        self.compare.assert_called_once_with(previous, self.stage / "VisualQA/Saved")
        self.review.assert_called_once_with(self.stage, previous)
        self.assertEqual(json.loads((self.stage / result["comparison"]).read_text())["count"], 180)

    def test_asset_dependencies_and_missing_output(self):
        self.assertTrue(self.verify()["refreshGeneratedAssets"])
        self.assertFalse(self.verify()["refreshGeneratedAssets"])
        (self.root / "Source/Gameplay.cpp").write_text("// changed")
        self.assertFalse(self.verify()["refreshGeneratedAssets"])
        self.scan.unlink()
        self.assertTrue(self.verify()["refreshGeneratedAssets"])
        for path in ("Tools/Portrait.py", "Tools/Women.py", "Art/Scan1.png", "Art/WardWomenV1.png",
                     "Source/WardHair.inl", "Engine/Build/Build.version"):
            (self.root / path).write_text("updated")
            self.assertTrue(self.verify()["refreshGeneratedAssets"], path)
        (self.root/"Content/Real/M_WardWomenBodyV1_2.uasset").unlink()
        self.assertTrue(self.verify()["refreshGeneratedAssets"])
        self.assertEqual(self.release.call_count, 11)

    def test_failed_refresh_restores_profiles_faces_and_fallbacks(self):
        files=[self.root/"Content/Real"/(n+".uasset") for n in
               verify.PROFILES+verify.AssetAudit.FACE_MATERIALS+verify.AssetAudit.FALLBACK_MATERIALS]
        for path in files:
            path.write_bytes(b"old")
        with self.assertRaisesRegex(RuntimeError,"failed"):
            with verify.refresh_assets(self.root,self.logs/"backup"):
                for path in files:
                    self.assertFalse(path.exists())
                    path.write_bytes(b"partial")
                raise RuntimeError("failed")
        for path in files:
            self.assertEqual(path.read_bytes(),b"old")

    def test_missing_profile_stops_before_build(self):
        (self.root / "Art/WardMenV2.png").unlink()
        result = self.verify()
        self.assertEqual(result["state"], "failed")
        self.assertIn("WardMenV2.png", result["error"]["message"])
        self.release.assert_not_called()

    def test_rollback_keeps_originals_and_rigs(self):
        def fail(args, on_stage):
            self.assertFalse(self.scan.exists())
            self.scan.write_bytes(b"partial")
            (self.root / "Content/WardData/Bind.bin").write_bytes(b"partial")
            raise RuntimeError("editor failed")
        self.release.side_effect = fail
        result = self.verify()
        self.assertEqual(result["state"], "failed")
        self.assertEqual(result["error"]["message"], "editor failed")
        self.assertEqual(self.scan.read_bytes(), b"old scan")
        self.assertEqual(self.rig.read_bytes(), b"custom rig")
        self.assertFalse((self.root / "Content/WardData/Bind.bin").exists())
        self.simulate.assert_not_called()

    def test_broken_generation_stops_before_packaging(self):
        def missing(args, on_stage):
            on_stage(self.stage)
            self.fail("Incomplete assets reached packaging")
        self.release.side_effect = missing
        result = self.verify()
        self.assertEqual(result["state"], "failed")
        self.assertIn("Generated asset missing", result["error"]["message"])
        self.assertEqual(self.scan.read_bytes(), b"old scan")

    def test_mismatched_engine_never_launches_or_moves_assets(self):
        self.version.return_value = (5, 8, 1)
        self.assertEqual(self.verify()["state"], "failed")
        self.release.assert_not_called()
        self.assertEqual(self.scan.read_bytes(), b"old scan")

    def test_incomplete_benchmark_fails(self):
        def incomplete(*args, **kwargs):
            self.measure(*args, **kwargs)
            csv_path = self.stage / "GraphicsBenchmark.csv"
            csv_path.write_text("\n".join(csv_path.read_text().splitlines()[:-1]))
        self.run_tool.side_effect = incomplete
        result = self.verify()
        self.assertEqual(result["state"], "failed")
        self.assertIn("Missing benchmarks", result["error"]["message"])
        self.review.assert_not_called()

    def test_review_failure_recorded(self):
        self.review.side_effect = ValueError("Capture manifest mismatch")
        result = self.verify()
        self.assertEqual(result["state"], "failed")
        self.assertEqual(result["phase"], "review_index")
        self.bundle.assert_not_called()
        self.assertNotIn("reviewPage", result)

    def test_edit_during_simulation_invalidates_report(self):
        def edit(stage):
            (self.root / "Source/code.cpp").write_text("// edited")
            return {}, {"0": {"matches": 90}}
        self.simulate.side_effect = edit
        result = self.verify()
        self.assertEqual(result["state"], "failed")
        self.assertIn("Inputs changed", result["error"]["message"])

    def test_watch_failing_job_reruns_only_on_edit(self):
        ticks, runs = [], []

        def wait(seconds):
            ticks.append(seconds)
            if len(ticks) == 2:
                (self.root / "Tools/Portrait.py").write_text("changed")
            if len(ticks) == 4:
                raise KeyboardInterrupt

        def fail():
            runs.append(len(ticks))
            self.scan.write_bytes(bytes([len(runs)]))
            return 1

        with patch.object(verify.time, "sleep", side_effect=wait), self.assertRaises(KeyboardInterrupt):
            verify.watch(self.root, None, fail)
        self.assertEqual(runs, [0, 2])


if __name__ == "__main__":
    unittest.main()
