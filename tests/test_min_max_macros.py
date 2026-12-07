"""tools/min_max_macros.py: only a ternary that is exactly WINDEF.H's min or max becomes the macro."""
from __future__ import annotations

import contextlib
import io
import tempfile
import unittest
from pathlib import Path

from tools import min_max_macros as M


def rewritten(text: str, swapped: bool = False) -> str:
    new, _ = M.rewrite(text, swapped)
    assert M.check_result('src/x.cpp', new, swapped) is None
    return new


class MacroOrderTests(unittest.TestCase):
    def test_the_two_macro_order_forms(self):
        self.assertEqual(rewritten('x = a < b ? a : b;\n'), 'x = min(a, b);\n')
        self.assertEqual(rewritten('x = a > b ? a : b;\n'), 'x = max(a, b);\n')

    def test_operands_keep_their_text(self):
        self.assertEqual(rewritten('n = rect->right < Target()->width ? rect->right : Target()->width;\n'),
                         'n = min(rect->right, Target()->width);\n')
        self.assertEqual(rewritten('v = -s[0] > 0 ? -s[0] : 0;\n'), 'v = max(-s[0], 0);\n')

    def test_a_parenthesised_condition_and_a_grouping_parenthesis(self):
        self.assertEqual(rewritten('w = (weight < 1.0f) ? weight : 1.0f;\n'), 'w = min(weight, 1.0f);\n')
        self.assertEqual(rewritten('return (a < b ? a : b);\n'), 'return min(a, b);\n')
        self.assertEqual(rewritten('r = (dt < k ? dt : k) / t;\n'), 'r = min(dt, k) / t;\n')

    def test_a_call_and_a_control_statement_keep_their_parenthesis(self):
        self.assertEqual(rewritten('Set(p, (i > 1.0f) ? i : 1.0f);\n'), 'Set(p, max(i, 1.0f));\n')
        self.assertEqual(rewritten('f(a < b ? a : b);\n'), 'f(min(a, b));\n')
        self.assertEqual(rewritten('if (a < b ? a : b) g();\n'), 'if (min(a, b)) g();\n')

    def test_swapped_forms_need_the_option(self):
        text = 'n = len > 0x31 ? 0x31 : len;\nm = a < b ? b : a;\n'
        self.assertEqual(rewritten(text), text)
        self.assertEqual(rewritten(text, swapped=True), 'n = min(0x31, len);\nm = max(b, a);\n')

    def test_nested_ternaries_settle(self):
        self.assertEqual(rewritten('c ? a < b ? a : b : d;\n'), 'c ? min(a, b) : d;\n')
        self.assertEqual(rewritten('x > (a < b ? a : b) ? x : (a < b ? a : b);\n'), 'max(x, min(a, b));\n')

    def test_crlf_is_kept(self):
        self.assertEqual(rewritten('x = a < b ? a : b;\r\ny = 1;\r\n'), 'x = min(a, b);\r\ny = 1;\r\n')


class NotTheMacroTests(unittest.TestCase):
    def test_what_stays(self):
        for text in ('x = p && a < b ? a : b;\n',             # the condition is p && (a < b)
                     'x = a == c < b ? a : b;\n',             # == binds more loosely
                     'x = a < b ? a : b ? d : e;\n',          # the else part is b ? d : e
                     'x = a < b ? a : b = c;\n',              # the else part is b = c
                     'x = a <= b ? a : b;\n',                 # not the macro at equality
                     'x = a >= b ? a : b;\n',
                     'x = a < b ? a : c;\n',                  # other results
                     'x = a < a ? a : a;\n',
                     'x = a < b ? a + 1 : b;\n',
                     'x = static_cast<int>(a) < b ? static_cast<int>(a) : b;\n',
                     'x = f(c > 0) < b ? f(c > 0) : b;\n',    # a second comparison
                     '#define LO(a, b) a < b ? a : b\n',      # a macro body
                     '// x = a < b ? a : b;\n'):
            with self.subTest(text=text):
                self.assertEqual(M.plan_text(text, swapped=True), [])


class CommandTests(unittest.TestCase):
    def test_dry_run_apply_and_the_sdk_folder(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory()))
        body = 'int F(int a, int b)\r\n{\r\n    return a < b ? a : b;\r\n}\r\n'
        for name in ('src/krusty2/A.cpp', 'src/sdk/B.h'):
            (root / name).parent.mkdir(parents=True, exist_ok=True)
            (root / name).write_bytes(body.encode('latin-1'))
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            self.assertEqual(M.main(['--root', str(root)]), 0)
        self.assertIn('would rewrite 1 ternaries in 1 files (1 files skipped)', out.getvalue())
        with contextlib.redirect_stdout(io.StringIO()):
            self.assertEqual(M.main(['--root', str(root), '--apply']), 0)
        self.assertEqual((root / 'src/krusty2/A.cpp').read_bytes(),
                         b'int F(int a, int b)\r\n{\r\n    return min(a, b);\r\n}\r\n')
        self.assertEqual((root / 'src/sdk/B.h').read_bytes().decode('latin-1'), body)


if __name__ == '__main__':
    unittest.main()
