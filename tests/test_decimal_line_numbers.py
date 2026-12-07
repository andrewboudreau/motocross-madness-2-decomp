"""tools/decimal_line_numbers.py: a hex line number beside a file name becomes decimal, and nothing else changes."""
from __future__ import annotations

import contextlib
import io
import json
import tempfile
import unittest
from pathlib import Path

from tools import decimal_line_numbers as D


def rewritten(text: str, macros: set[str] = frozenset()) -> str:
    """`text` after one run; the run must keep every value and leave nothing for a second one."""
    new = D.apply_edits(text, D.plan_text(text, set(macros)))
    problem = D.check_result('src/x.cpp', text, new, set(macros))
    assert problem is None, problem
    return new


class LineNumberTests(unittest.TestCase):
    def test_new_and_the_debug_allocators(self):
        self.assertEqual(rewritten('p = new (__FILE__, 0x4e) Thing(1);\n'),
                         'p = new (__FILE__, 78) Thing(1);\n')
        self.assertEqual(rewritten('q = DebugCalloc(1, 0x10, __FILE__, 0x99f);\n'),
                         'q = DebugCalloc(1, 0x10, __FILE__, 2463);\n')

    def test_a_file_path_literal_and_a_file_macro(self):
        self.assertEqual(rewritten('DebugFree(p, "D:\\\\aardvark\\\\VC\\\\krusty2\\\\Light.cpp", 0x13c);\n'),
                         'DebugFree(p, "D:\\\\aardvark\\\\VC\\\\krusty2\\\\Light.cpp", 316);\n')
        text = '#define CC_FILE "D:\\\\x\\\\Cc.cpp"\nDebugFree(p, CC_FILE, 0x20);\n'
        macros = D.file_macros(text)
        self.assertEqual(macros, {'CC_FILE'})
        self.assertEqual(rewritten(text, macros), text.replace('0x20', '32'))

    def test_a_line_number_on_the_next_line_and_a_suffix(self):
        self.assertEqual(rewritten('DebugFree(p, __FILE__,\n          0x10u);\n'),
                         'DebugFree(p, __FILE__,\n          16u);\n')

    def test_what_is_not_a_line_number_stays(self):
        for text in ('DebugMalloc(0x100, __FILE__, 212);\n',          # the size, before the file
                     'f(__FILE__, 0x10 + n);\n',                       # an expression, not a literal
                     'f(name, 0x10);\n',                               # no file argument
                     'f("x.txt", 0x10);\n',                            # not a source file
                     '// new (__FILE__, 0x10)\n',                      # a comment
                     's = "__FILE__, 0x10";\n'):                       # a string
            with self.subTest(text=text):
                self.assertEqual(D.plan_text(text, set()), [])

    def test_crlf_and_latin1_bytes_are_kept(self):
        text = 'p = new (__FILE__, 0xa) T; // caf\xe9\r\nq = 1;\r\n'
        self.assertEqual(rewritten(text), 'p = new (__FILE__, 10) T; // caf\xe9\r\nq = 1;\r\n')

    def test_a_changed_value_is_refused(self):
        self.assertIsNotNone(D.check_result('src/x.cpp', 'f(__FILE__, 0x10);\n', 'f(__FILE__, 17);\n', set()))


class LineNumberCommandTests(unittest.TestCase):
    def tree(self, files: dict[str, str]) -> Path:
        root = Path(self.enterContext(tempfile.TemporaryDirectory()))
        for name, text in files.items():
            (root / name).parent.mkdir(parents=True, exist_ok=True)
            (root / name).write_bytes(text.encode('latin-1'))
        return root

    def run_tool(self, root: Path, *args: str) -> tuple[int, str]:
        out = io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(io.StringIO()):
            status = D.main(['--root', str(root), *args])
        return status, out.getvalue()

    def test_dry_run_apply_exclude_json_and_a_macro_from_a_header(self):
        header = '#define AB_FILE "D:\\\\x\\\\Ab.cpp"\r\n'
        body = '#include "Ab.h"\r\np = new (__FILE__, 0x1f) T;\r\nDebugFree(p, AB_FILE, 0x20);\r\n'
        root = self.tree({'src/Ab.h': header, 'src/Ab.cpp': body, 'src/Cd.cpp': body})
        status, out = self.run_tool(root)
        self.assertEqual(status, 0)
        self.assertIn('would rewrite 4 line numbers in 2 files', out)
        self.assertEqual((root / 'src/Ab.cpp').read_bytes().decode('latin-1'), body)     # a dry run
        report = root / 'report.json'
        status, out = self.run_tool(root, '--apply', '--exclude', 'Cd.cpp', '--json', str(report))
        self.assertEqual(status, 0)
        self.assertIn('rewrote 2 line numbers in 1 files (1 files excluded)', out)
        self.assertEqual((root / 'src/Ab.cpp').read_bytes(),
                         b'#include "Ab.h"\r\np = new (__FILE__, 31) T;\r\nDebugFree(p, AB_FILE, 32);\r\n')
        data = json.loads(report.read_text(encoding='utf-8'))
        self.assertEqual(data['file_macros'], ['AB_FILE'])
        self.assertEqual(data['edits']['src/Ab.cpp'], [{'line': 2, 'old': '0x1f', 'new': '31'},
                                                       {'line': 3, 'old': '0x20', 'new': '32'}])
        status, out = self.run_tool(root, 'src/Ab.cpp')
        self.assertIn('would rewrite 0 line numbers in 0 files', out)


if __name__ == '__main__':
    unittest.main()
