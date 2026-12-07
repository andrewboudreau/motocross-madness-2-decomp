"""tools/null_pointer_constants.py: a reported null pointer `0` becomes `NULL`, and nothing else changes."""
from __future__ import annotations

import os
import shutil
import tempfile
import unittest
from pathlib import Path

from tools import null_pointer_constants as N


class RewriteTests(unittest.TestCase):
    def test_reported_zeros_become_null(self):
        text = 'void F(Item** list, int count)\n{\n    *list = 0;\n    count = 0;\n}\n'
        edits, kept = N.plan_text(text, {(3, 13)})
        self.assertEqual(edits, [(3, 13)])
        self.assertFalse(kept)
        new = N.apply_edits(text, edits)
        self.assertEqual(new, text.replace('*list = 0', '*list = NULL'))
        self.assertIsNone(N.check_result('src/x.cpp', text, new, edits))

    def test_spots_that_are_not_a_plain_zero_stay(self):
        text = ('#define CLEAR(p) p = 0\n'
                'p = NULL;\n'
                'q = 0L;\n'
                'r = 0;\n')
        edits, kept = N.plan_text(text, {(1, 22), (2, 5), (3, 5), (4, 1), (4, 5)})
        self.assertEqual(edits, [(4, 5)])
        self.assertEqual(kept, {'inside a directive': 1, 'NULL already': 1, 'spelled 0L': 1,
                                'spelled r': 1})

    def test_a_spot_no_token_starts_at_is_counted(self):
        edits, kept = N.plan_text('p = 0;\n', {(1, 2)})
        self.assertEqual((edits, dict(kept)), ([], {'no token starts there': 1}))

    def test_crlf_and_several_zeros_on_a_line(self):
        text = 'Set(0, 0, 0);\r\nx = 1;\r\n'
        new = N.apply_edits(text, [(1, 5), (1, 11)])
        self.assertEqual(new, 'Set(NULL, 0, NULL);\r\nx = 1;\r\n')
        self.assertIsNone(N.check_result('src/x.cpp', text, new, [(1, 5), (1, 11)]))

    def test_an_unplanned_change_is_refused(self):
        text = 'p = 0;\nn = 0;\n'
        new = 'p = NULL;\nn = NULL;\n'
        self.assertIn("'0' became 'NULL'", N.check_result('src/x.cpp', text, new, [(1, 5)]))

    def test_diagnostics_are_read_as_repository_spots(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        output = (f'{root / "src" / "A.cpp"}:12:17: warning: use nullptr [modernize-use-nullptr]\n'
                  f'{root / "src" / "A.cpp"}:12:17: warning: use nullptr [modernize-use-nullptr]\n'
                  'C:\\VC98\\INCLUDE\\WINDEF.H:3:1: warning: use nullptr [modernize-use-nullptr]\n'
                  f'{root / "src" / "B.h"}:4:2: warning: something else [other-check]\n')
        self.assertEqual(N.spots(output, root), {('src/A.cpp', 12, 17)})


@unittest.skipUnless(shutil.which('clang-tidy') and os.environ.get('VC6_ROOT'),
                     'needs clang-tidy and VC6_ROOT')
class ClangTidyTests(unittest.TestCase):
    def test_clang_tidy_tells_pointer_zeros_from_integer_zeros(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        (root / 'src').mkdir()
        (root / 'src' / 'A.cpp').write_text('struct Node { Node* next; int count; };\n'
                                            'Node* Reset(Node* node)\n'
                                            '{\n'
                                            '    node->next = 0;\n'
                                            '    node->count = 0;\n'
                                            '    return 0;\n'
                                            '}\n', encoding='utf-8')
        include = str(Path(os.environ['VC6_ROOT']) / 'VC98' / 'INCLUDE')
        output = N.run_unit(N.clang_tidy(), root, 'src/A.cpp', include, [])
        self.assertEqual(N.spots(output, root), {('src/A.cpp', 4, 18), ('src/A.cpp', 6, 12)})


if __name__ == '__main__':
    unittest.main()
