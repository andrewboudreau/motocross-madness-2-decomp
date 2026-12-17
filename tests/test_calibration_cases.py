import json
import unittest
from pathlib import Path

from mcm2tool.calibration import CASES_PATH, KEYS, _no_duplicate_keys, dump_cases, load_cases

ROOT = Path(__file__).resolve().parent.parent
REQUIRED = ('name', 'source', 'symbol', 'target_va', 'target_size')


class CalibrationCaseListTests(unittest.TestCase):
    def test_no_case_repeats_a_key(self):
        # json.loads keeps only the later of two equal keys, which would drop a
        # field silently; the loader refuses instead.
        with self.assertRaises(ValueError):
            json.loads('[{"symbol": "a", "symbol": "b"}]',
                       object_pairs_hook=_no_duplicate_keys)
        self.assertTrue(load_cases(ROOT))

    def test_every_case_names_its_target(self):
        for case in load_cases(ROOT):
            missing = [k for k in REQUIRED if k not in case]
            self.assertFalse(missing, f'{case.get("name")}: missing {missing}')
            self.assertFalse(set(case) - set(KEYS), f'{case["name"]}: unknown keys')
            int(case['target_va'], 16)
            self.assertTrue((ROOT / case['source']).is_file(), case['source'])

    def test_file_is_in_canonical_form(self):
        # One layout, so that an edit by hand or by a tool diffs as itself.
        text = (ROOT / CASES_PATH).read_text(encoding='utf-8')
        self.assertEqual(text.replace('\r\n', '\n'), dump_cases(load_cases(ROOT)))


if __name__ == '__main__':
    unittest.main()
