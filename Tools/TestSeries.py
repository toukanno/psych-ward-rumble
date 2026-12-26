import unittest
from pathlib import Path
from unittest.mock import patch
import subprocess
import CheckSeries

class SeriesTests(unittest.TestCase):
    def setUp(self):
        self.rows=[dict(Run=i,Variant=j,Job=i%3,Patient=7,Medical=4,Seconds=33)
                   for i in range(30) for j in range(3)]

    def test_timeout_draw(self):
        self.rows[0].update(Patient=2,Medical=2,Seconds=90)
        self.assertEqual(CheckSeries.validate(self.rows)['draw'],1)

    def test_missing_result(self):
        with self.assertRaises(ValueError):CheckSeries.validate(self.rows[:-1])

    def test_impossible_end(self):
        for changes in (dict(Patient=5),dict(Seconds='nan'),dict(Medical=7),dict(Run=1),dict(Job=1)):
            with self.subTest(changes=changes),self.assertRaises(ValueError):
                CheckSeries.validate([dict(self.rows[0],**changes)]+self.rows[1:])

    @patch.object(subprocess,'run',side_effect=subprocess.TimeoutExpired('Ward',240))
    def test_frozen(self,runner):
        with self.assertRaises(subprocess.TimeoutExpired):CheckSeries.run(Path('Ward-Win64-Shipping.exe'))
        self.assertEqual(runner.call_args.kwargs['timeout'],240)

if __name__=='__main__':unittest.main()
