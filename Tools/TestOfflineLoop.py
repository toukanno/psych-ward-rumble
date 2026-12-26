"""Offline loop regression tests. All sources and reports live in temporary fixtures."""
import contextlib
import io
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

import OfflineGraphicsLoop as loop
import GraphicsBuildLoop as builds

PASSING='''import unittest
class Fixture(unittest.TestCase):
    def test_math(self):
        self.assertEqual(2+3,5)
if __name__=="__main__":unittest.main()
'''

def sample_ledger(done=False):
    rows=["集計: SOURCE=0, BASE=0, WAIT=0, OPEN=%d, DONE=%d。" % ((0,200) if done else (200,0))]
    for n in range(1,201):
        note="DONE | Saved/QA/frame.png" if done else "OPEN | review required"
        rows.append(f"| {n:03d} | 課題 {n} | {note} |")
    return "\n".join(rows)+"\n"

class OfflineLoop(unittest.TestCase):
    def setUp(self):
        temp=tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root=Path(temp.name)
        (self.root/"Tools").mkdir()
        for name in ("Build.cmd","Play.cmd","Package.cmd","Ward.uproject"):
            (self.root/name).touch()
        self.ledger=self.root/"GRAPHICS_TASKS.md"
        self.fixture=self.root/"Tools/TestFixture.py"
        self.ledger.write_text(sample_ledger(),encoding="utf8")
        self.fixture.write_text(PASSING,encoding="utf8")
        for key,value in (("ROOT",self.root),("LOG",self.root/"logs"),("TESTS",("TestFixture.py",))):
            p=patch.object(loop,key,value)
            p.start()
            self.addCleanup(p.stop)
        silent=contextlib.redirect_stdout(io.StringIO())
        silent.__enter__()
        self.addCleanup(silent.__exit__,None,None,None)

    def fake_release(self,cmd,**kwargs):
        self.assertIn("--local",cmd)
        self.assertNotIn("--cloud",cmd)
        self.assertIn("--graphics-preview",cmd)
        stage=self.root/'Saved/Release/Ward03-Local-TEST'
        saved=stage/'VisualQA/Saved'
        saved.mkdir(parents=True)
        (saved/'VisualQAComplete.txt').write_text('180')
        (stage/'DetailComparison.json').write_text('{}')
        Path(cmd[-1]).write_text(str(stage),encoding='utf8')

    def test_build_uses_exact_stage_and_previous_neck_images(self):
        ref=self.root/'before'
        with patch.object(builds,'ROOT',self.root),patch.object(builds.subprocess,'run',side_effect=self.fake_release), \
             patch.object(builds,'compare_stages',return_value={'count':343,'captureCount':865,
                          'missingFromBaseline':['DetailAfter','DetailBefore','DoorQA','ThrowQA','TorsoQA']}) as compare:
            current=builds.run_build(ref)
        self.assertEqual(current,self.root/'Saved/Release/Ward03-Local-TEST')
        compare.assert_called_once_with(ref,current)
        run=next((self.root/'Saved/GraphicsBuilds').iterdir())
        self.assertEqual(json.loads((run/'comparison.json').read_text(encoding='utf8'))['count'],343)
        report=json.loads((run/'report.json').read_text(encoding='utf8'))
        self.assertTrue(report['visualReviewRequired'])
        self.assertEqual((report['captureCount'],report['comparisonCount']),(865,343))
        self.assertIn('DoorQA',report['missingFromBaseline'])
        self.assertIn('ThrowQA',report['missingFromBaseline'])
        self.assertIn('TorsoQA',report['missingFromBaseline'])

    def test_markers_alone_never_establish_baseline(self):
        with patch.object(builds,'ROOT',self.root),patch.object(builds.subprocess,'run',side_effect=self.fake_release):
            self.assertIsNone(builds.run_build())
        log=next((self.root/'Saved/GraphicsBuilds').glob('*/report.json'))
        self.assertFalse(json.loads(log.read_text(encoding='utf8'))['buildAndCapturesVerified'])

    def test_previous_receipt_is_rejected(self):
        old=self.root/'Saved/Release/Ward03-Local-STALE'
        old.mkdir(parents=True)
        def stale(cmd,**kwargs):
            Path(cmd[-1]).write_text(str(old),encoding='utf8')
        with patch.object(builds,'ROOT',self.root),patch.object(builds.subprocess,'run',side_effect=stale), \
             patch.object(builds,'stage_captures') as validate:
            self.assertIsNone(builds.run_build())
            validate.assert_not_called()

    def test_edit_during_comparison_does_not_replace_baseline(self):
        with patch.object(builds,'ROOT',self.root),patch.object(builds.subprocess,'run',side_effect=self.fake_release), \
             patch.object(builds,'fingerprint',side_effect=['A','A','B']), \
             patch.object(builds,'compare_stages',return_value={'count':865,'captureCount':865,'missingFromBaseline':[]}):
            self.assertIsNone(builds.run_build(self.root/'before'))
        log=next((self.root/'Saved/GraphicsBuilds').glob('*/report.json'))
        self.assertIn('during image comparison',json.loads(log.read_text(encoding='utf8'))['failure'])

    def test_build_in_progress_edit_excluded_from_baseline(self):
        with patch.object(builds,'ROOT',self.root),patch.object(builds.subprocess,'run',side_effect=self.fake_release), \
             patch.object(builds,'fingerprint',side_effect=['A','B']),patch.object(builds,'compare_stages') as compare:
            self.assertIsNone(builds.run_build(self.root/'before'))
        compare.assert_not_called()
        log=next((self.root/'Saved/GraphicsBuilds').glob('*/report.json'))
        self.assertFalse(json.loads(log.read_text(encoding='utf8'))['buildAndCapturesVerified'])

    def test_watch_keeps_last_success_after_failure(self):
        ref=self.root/'first'
        with patch.object(sys,'argv',['build','--watch']),patch.object(builds,'ROOT',self.root), \
             patch.object(builds,'run_build',side_effect=[ref,None,None]) as execute, \
             patch.object(builds,'wait_for_edit',side_effect=[None,None,KeyboardInterrupt]), \
             patch.object(builds.time,'sleep'):
            with self.assertRaises(KeyboardInterrupt):builds.main()
        self.assertEqual([item.args[0] for item in execute.call_args_list],[None,ref,ref])

    def test_scan_changes_are_watched_when_available(self):
        initial=loop.fingerprint(self.root)
        art=self.root/"Art"
        art.mkdir()
        (art/"Scan7.png").write_bytes(b"unrelated")
        self.assertEqual(loop.fingerprint(self.root),initial)
        for i in (0,1,2,3,4,5,6,8,9):
            previous=loop.fingerprint(self.root)
            path=art/f"Scan{i}.png"
            path.write_bytes(b"test fixture")
            current=loop.fingerprint(self.root)
            self.assertNotEqual(current,previous)
            path.write_bytes(b"edited")
            self.assertNotEqual(loop.fingerprint(self.root),current)

    def test_cast_and_base_material_are_watched_but_generated_files_are_not(self):
        previous=loop.fingerprint(self.root)
        content=self.root/"Content"
        (content/"Real").mkdir(parents=True)
        (content/"Real/M_WardFaceSeamV1_1.uasset").write_bytes(b"generated")
        self.assertEqual(loop.fingerprint(self.root),previous)
        for asset in ("M_Ward.uasset","Real/WardCast4_Head.uasset"):
            path=content/asset
            path.write_bytes(b"fixture")
            changed=loop.fingerprint(self.root)
            self.assertNotEqual(changed,previous)
            path.write_bytes(b"updated")
            self.assertNotEqual(loop.fingerprint(self.root),changed)
            path.unlink()
            self.assertEqual(loop.fingerprint(self.root),previous)

    def test_report_matches_watched_source(self):
        report=loop.run_once()
        self.assertTrue(report["passed"])
        self.assertFalse(report["ue_build_verified"])
        self.assertFalse(report["visual_review_verified"])
        self.assertEqual(report["test_counts"]["passed"],1)
        self.assertEqual(report["test_counts"]["skipped"],0)
        self.assertEqual(report["tasks"]["OPEN"],200)
        for path in (loop.LOG/"last.json",loop.LOG/report["timestamp"]/"report.json"):
            self.assertEqual(json.loads(path.read_text(encoding="utf8")),report)

    def test_skipped_test_is_not_counted_as_pass(self):
        self.fixture.write_text(PASSING.replace("    def test_math",
            '    @unittest.skip("compiler missing")\n    def test_native(self):pass\n    def test_math'),encoding="utf8")
        report=loop.run_once()
        self.assertFalse(report["passed"])
        self.assertEqual(report["tests"][0]["returncode"],0)
        self.assertEqual(report["test_counts"]["ran"],2)
        self.assertEqual(report["test_counts"]["skipped"],1)
        self.assertEqual(report["test_counts"]["passed"],1)
        self.assertEqual(report["test_counts"]["incomplete_suites"],1)

    def test_sources_for_ledger_entries(self):
        draft=sample_ledger().replace('SOURCE=0','SOURCE=1').replace('OPEN=200','OPEN=199')
        draft=draft.replace('OPEN | review required','SOURCE | 頭部形状の検査 ／ `TestFixture.py`・`Build.cmd`',1)
        self.ledger.write_text(draft,encoding='utf8')
        self.assertEqual(loop.ledger(self.root)['SOURCE'],1)
        for bad in (draft.replace('TestFixture.py','Missing.py'),draft.replace('`','')):
            self.ledger.write_text(bad,encoding='utf8')
            with self.assertRaisesRegex(RuntimeError,'Task 001'):loop.ledger(self.root)

    def test_header_must_match_rows(self):
        for text in (sample_ledger().replace("OPEN=200","OPEN=199"),
                     sample_ledger().replace("SOURCE=0","BASE=0"),
                     sample_ledger().replace("集計:",""),
                     sample_ledger().replace("| 199 |","| 198 |"),
                     sample_ledger().replace("| 197 | 課題 197 | OPEN | review required |",""),
                     sample_ledger(True).replace("Saved/QA/frame.png","unchecked",1)):
            self.ledger.write_text(text,encoding="utf8")
            with self.assertRaises(RuntimeError):loop.ledger(self.root)
        report=loop.run_once()
        self.assertFalse(report["passed"])
        self.assertTrue(report["diagnostics"])
        self.assertIsNone(report["tasks"]["DONE"])

    def test_watch_survives_partial_saves(self):
        self.fixture.write_text("def broken(",encoding="utf8")
        def edit(delay):
            self.assertEqual(delay,2)
            if self.fixture.read_text(encoding="utf8")!=PASSING:
                self.fixture.write_text(PASSING,encoding="utf8")
                self.ledger.write_text("incomplete",encoding="utf8")
            else:
                self.ledger.write_text(sample_ledger(True),encoding="utf8")
        with patch.object(sys,"argv",["loop","--watch"]),patch.object(loop,"sleep",side_effect=edit) as wait:
            self.assertEqual(loop.main(),0)
            self.assertEqual(wait.call_count,2)
        reports=[json.loads(p.read_text(encoding="utf8")) for p in sorted(loop.LOG.glob("*/report.json"))]
        self.assertEqual([r["passed"] for r in reports],[False,False,True])
        self.assertIn("SyntaxError",reports[0]["diagnostics"][0])
        self.assertIn("200 unique tasks",reports[1]["diagnostics"][0])

    def test_watch_survives_missing_file_during_replace(self):
        with patch.object(loop,"fingerprint",side_effect=[FileNotFoundError("saving"),"changed"]), \
             patch.object(loop,"sleep") as wait:
            loop.wait_for_edit("previous")
            wait.assert_called_once_with(2)

    def test_timeout_and_bad_exit_are_incomplete(self):
        for problem in (subprocess.TimeoutExpired("fixture",180),OSError("mock failed process")):
            with patch.object(loop.subprocess,"run",side_effect=problem):
                report=loop.run_once()
            self.assertFalse(report["passed"])
            self.assertEqual(report["test_counts"]["unreported_suites"],1)
            self.assertIsNone(report["test_counts"]["passed"])
            self.assertIn(type(problem).__name__,report["tests"][0]["error"])
        self.fixture.write_text(PASSING.replace("2+3,5","2+3,4"),encoding="utf8")
        report=loop.run_once()
        self.assertFalse(report["passed"])
        self.assertEqual(report["test_counts"]["failures"],1)
        self.assertIsNone(report["test_counts"]["passed"])

    def test_source_change_during_run_rejects_green_suite(self):
        with patch.object(loop,"fingerprint",side_effect=["before","after"]):
            report=loop.run_once()
        self.assertFalse(report["stable_source"])
        self.assertFalse(report["passed"])

if __name__=="__main__":unittest.main()
