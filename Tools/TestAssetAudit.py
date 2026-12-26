import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch
from PIL import Image
import AssetAudit


class Sources(unittest.TestCase):
    def test_size_and_missing_asset(self):
        with tempfile.TemporaryDirectory() as tmp, patch.object(AssetAudit,"DIMENSIONS",{"Scan0":(16,20)}):
            folder=Path(tmp)/"Art"
            folder.mkdir()
            path=folder/"Scan0.png"
            with self.assertRaises(FileNotFoundError): AssetAudit.scans(Path(tmp))
            Image.new("RGB",(16,20)).save(path)
            self.assertEqual(AssetAudit.scans(Path(tmp))["level0RGBA8Bytes"],1280)
            Image.new("RGB",(20,16)).save(path)
            with self.assertRaisesRegex(ValueError,"UV layout"): AssetAudit.scans(Path(tmp))

    def test_unavailable_is_not_zero(self):
        data=("Setting,Value\nr.Nanite,unavailable\nr.Nanite.ProjectEnabled,0\n"
             "r.TextureStreaming,1\nr.Streaming.PoolSize,-1\nr.MotionBlurQuality,2\nr.EyeAdaptationQuality,2\n")
        with tempfile.TemporaryDirectory() as tmp:
            path=Path(tmp)/"report.csv"
            path.write_text(data,encoding="utf-8-sig")
            result=AssetAudit.render_info(path)
            self.assertIsNone(result["r.Nanite"])
            self.assertEqual(result["r.Nanite.ProjectEnabled"],0)
            for text in (data+"r.Nanite,1\n",data.replace("r.Nanite,unavailable\n",""),data.replace("unavailable","NaN")):
                path.write_text(text)
                with self.assertRaises(ValueError): AssetAudit.render_info(path)


if __name__=="__main__":
    unittest.main()
