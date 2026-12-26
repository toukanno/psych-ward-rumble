"""Offline contact-sheet tests reuse the small synthetic release-gate fixtures."""
from html.parser import HTMLParser
import json
from pathlib import Path
import shutil
import tempfile
import unittest
from unittest.mock import patch
from urllib.parse import unquote
from zipfile import ZipFile

import GraphicsReview as review
import TestSteamGate
import VisualQA
from ReleaseEvidence import COMIC_SHOTS


class Index(HTMLParser):
    def __init__(self, path):
        super().__init__()
        self.images, self.links, self.headings = [], [], []
        self.feed(path.read_text(encoding="utf-8"))

    def handle_starttag(self, tag, attrs):
        attr = dict(attrs)
        if tag == "img":
            self.images.append(attr)
        elif tag == "a":
            self.links.append(attr["href"])
        elif tag == "h2":
            self.headings.append(attr["id"])
        elif tag in ("base", "script", "iframe", "form"):
            raise AssertionError(tag)


class Review(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name).resolve()
        self.stage = self.root / "Ward & QA"
        self.previous = self.root / "前回 #1"
        size = patch.object(VisualQA, "SIZE", (24, 16))
        size.start()
        self.addCleanup(size.stop)
        TestSteamGate.Gate().visual_fixture(self.stage)

    def test_offline_relative_index(self):
        page = review.generate(self.stage)
        html = page.read_text(encoding="utf-8")
        self.assertIn('lang="ja"', html)
        self.assertIn("目視確認が必要", html)
        self.assertIn("Ward &amp; QA", html)
        self.assertNotIn(str(self.stage), html)
        self.assertNotIn("https:", html)
        index = Index(page)
        self.assertEqual(index.headings, list(review.SUITES))
        self.assertEqual(len(index.images), 386)
        for item in index.images:
            self.assertTrue(item["alt"])
            self.assertEqual(item["loading"], "lazy")
            self.assertIn(item["src"], index.links)
            self.assertTrue((self.stage / unquote(item["src"])).is_file())

    def add_gameplay(self):
        from Release import gameplay_manifest
        from TestRelease import Gates
        case = Gates()
        case.setUp()
        self.addCleanup(case.doCleanups)
        saved = self.stage / "Test/Saved"
        shutil.copytree(case.saved, saved)
        (saved.parent / "manifest.json").write_text(json.dumps(gameplay_manifest(saved)))
        return saved

    def test_export_original_frames(self):
        self.add_gameplay()
        report = dict(run="abc", engine="5.9.0", sourceSHA256="0" * 64)
        archive = review.export_frames(self.stage, self.root, report)
        with ZipFile(archive) as bundle:
            self.assertIsNone(bundle.testzip())
            metadata = json.loads(bundle.read("Review.json"))
            self.assertTrue(metadata["visualReviewRequired"])
            self.assertEqual(len(metadata["screenshots"]), 56)
            self.assertEqual(len(bundle.namelist()), len(metadata["screenshots"]) + 3)
            self.assertTrue({f"Test/{name}.png" for name in COMIC_SHOTS} <= set(bundle.namelist()))
            for row in metadata["screenshots"]:
                name = Path(row["file"])
                path = self.stage / name.parent / "Saved/Screenshots/Windows" / name.name
                self.assertEqual(bundle.read(row["file"]), path.read_bytes())
                if "portrait" in row:
                    self.assertEqual(row["uniform"], (0,1,2,0,0,0)[row["portrait"]])
                    self.assertIn(row["view"], ("right", "right-45", "front", "left-45", "left"))

    def test_gameplay_review_and_matching_conditions(self):
        from Release import gameplay_manifest
        saved = self.add_gameplay()
        page = review.generate(self.stage)
        self.assertEqual(len(Index(page).images), 412)
        html = page.read_text(encoding="utf8")
        self.assertIn("カーテン", html)
        for name in COMIC_SHOTS:
            self.assertIn(review.LABELS[name], html)
        shutil.copytree(self.stage, self.previous)
        self.assertEqual(len(Index(review.generate(self.stage, self.previous)).images), 824)
        (saved / "Runtime.txt").write_text("5.9.0 D3D12")
        with self.assertRaisesRegex(ValueError, "Capture manifest mismatch: Test"):
            review.generate(self.stage)
        (saved.parent / "manifest.json").write_text(json.dumps(gameplay_manifest(saved)))
        self.assertEqual(len(Index(review.generate(self.stage, self.previous)).images), 798)

    def test_legacy_gameplay_baseline_pairs_only_the_original_views(self):
        self.add_gameplay()
        shutil.copytree(self.stage, self.previous)
        manifest = self.previous / "Test/manifest.json"
        data = json.loads(manifest.read_text())
        original = []
        for row in data["screenshots"]:
            if row["mode"] in COMIC_SHOTS:
                (self.previous / "Test/Saved" / row["file"]).unlink()
            else:
                original.append(row)
        self.assertEqual(len(original), 20)
        data.update(count=len(original), screenshots=original)
        manifest.write_text(json.dumps(data))
        index = Index(review.generate(self.stage, self.previous))
        self.assertEqual(len(index.images), 412 + 386 + len(original))
        for name in COMIC_SHOTS:
            matches = [item for item in index.images if item["src"].endswith(f"/{name}.png")]
            self.assertEqual(len(matches), 1)
            self.assertIn("今回", matches[0]["alt"])

    def test_matching_previous_views(self):
        shutil.copytree(self.stage, self.previous)
        page = review.generate(self.stage, self.previous)
        index = Index(page)
        self.assertEqual(len(index.images), 772)
        self.assertIn("%20%231/", index.images[0]["src"])
        self.assertIn("前回", index.images[0]["alt"])
        self.assertIn("今回", index.images[1]["alt"])
        for item in index.images:
            self.assertTrue((self.stage / unquote(item["src"])).is_file())

    def test_previous_portraits_only(self):
        saved = self.previous / "VisualQA/Saved"
        shutil.copytree(self.stage / "VisualQA/Saved", saved)
        page = review.generate(self.stage, saved)
        self.assertEqual(len(Index(page).images), 602)

    def test_previous_pose_metadata_must_match(self):
        shutil.copytree(self.stage, self.previous)
        manifest = self.previous / "HandQA/manifest.json"
        data = json.loads(manifest.read_text())
        data["screenshots"][0]["pose"] = "other"
        manifest.write_text(json.dumps(data))
        self.assertEqual(len(Index(review.generate(self.stage, self.previous)).images), 771)

    def test_untrusted_paths_rejected(self):
        manifest = self.stage / "VisualQA/manifest.json"
        data = json.loads(manifest.read_text())
        for path in ("../danger.png", "https://example.invalid/x.png", "C:/test.png",
                     r"Screenshots\Windows\..\x.png", 'Screenshots/Windows/"><script>.png'):
            data["screenshots"][0]["file"] = path
            manifest.write_text(json.dumps(data))
            with self.assertRaises(ValueError):
                review.generate(self.stage)
        self.assertFalse((self.stage / "GraphicsReview.html").exists())

    def test_different_drive_keeps_original_bytes(self):
        shot = next((self.stage / "VisualQA/Saved/Screenshots/Windows").glob("*.png"))
        digest = review.hashlib.sha256(shot.read_bytes()).hexdigest()
        with patch.object(review.os.path, "relpath", side_effect=ValueError("different drive")):
            tag = review.picture(self.stage, shot, "比較", digest)
        name = "Previous-" + digest + ".png"
        self.assertIn(name, tag)
        self.assertEqual((self.stage / name).read_bytes(), shot.read_bytes())

    def test_current_digest_and_previous_digest_verified(self):
        shutil.copytree(self.stage, self.previous)
        for root in (self.previous, self.stage):
            manifest = root / "VisualQA/manifest.json"
            data = json.loads(manifest.read_text())
            data["screenshots"][0]["sha256"] = "a" * 64
            manifest.write_text(json.dumps(data))
            with self.assertRaises(ValueError):
                review.generate(self.stage, self.previous)

    def test_link_to_external_image_rejected(self):
        shot = next((self.stage / "VisualQA/Saved/Screenshots/Windows").glob("*.png"))
        target = shot.replace(self.root / "elsewhere.png")
        try:
            shot.symlink_to(target)
        except OSError:
            self.skipTest("Symbolic link creation not available")
        with self.assertRaisesRegex(ValueError, "Link outside"):
            review.generate(self.stage)


if __name__ == "__main__":
    unittest.main()
