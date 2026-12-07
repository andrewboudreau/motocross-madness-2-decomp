"""tools/brace_own_line.py: each signature shape gets its `{` on a line of its own, and nothing else moves."""
from __future__ import annotations

import contextlib
import io
import json
import tempfile
import unittest
from pathlib import Path

from tools import brace_own_line as B
from tools import style_lint


def moved(text: str) -> str:
    """`text` after one run; the run must be token-neutral and leave nothing for a second one."""
    new = B.apply_edits(text, B.plan_text(text))
    assert B.check_result('src/x.cpp', text, new) is None, B.check_result('src/x.cpp', text, new)
    return new


class BraceShapeTests(unittest.TestCase):
    def test_a_one_line_signature(self):
        self.assertEqual(moved('int F(int a) {\n    return a;\n}\n'),
                         'int F(int a)\n{\n    return a;\n}\n')

    def test_a_member_function_in_a_class_takes_the_signatures_indent(self):
        text = ('class Engine {\n'
                'public:\n'
                '    int Get() const {\n'
                '        return rpm;\n'
                '    }\n'
                '    int rpm;\n'
                '};\n')
        self.assertEqual(moved(text), ('class Engine {\n'
                                       'public:\n'
                                       '    int Get() const\n'
                                       '    {\n'
                                       '        return rpm;\n'
                                       '    }\n'
                                       '    int rpm;\n'
                                       '};\n'))

    def test_an_access_specifier_on_the_signature_line_is_not_its_start(self):
        self.assertEqual(moved('struct S {\n  public: S() {\n    }\n};\n'),
                         'struct S {\n  public: S()\n  {\n    }\n};\n')

    def test_const_and_throw(self):
        self.assertEqual(moved('int Engine::Get() const {\n    return 1;\n}\n'),
                         'int Engine::Get() const\n{\n    return 1;\n}\n')
        self.assertEqual(moved('void K(void) throw() {\n}\n'), 'void K(void) throw()\n{\n}\n')

    def test_a_constructor_with_an_initializer_list(self):
        self.assertEqual(moved('Engine::Engine(int flags) : GameObject(flags), rpm(0) {\n    Reset();\n}\n'),
                         'Engine::Engine(int flags) : GameObject(flags), rpm(0)\n{\n    Reset();\n}\n')

    def test_an_initializer_list_on_its_own_line_indents_the_brace_like_the_signature(self):
        text = ('    Engine::Engine(int flags)\n'
                '        : GameObject(flags) {\n'
                '        Reset();\n'
                '    }\n')
        self.assertEqual(moved(text), ('    Engine::Engine(int flags)\n'
                                       '        : GameObject(flags)\n'
                                       '    {\n'
                                       '        Reset();\n'
                                       '    }\n'))

    def test_a_multi_line_signature(self):
        text = ('void Register(AgeEntry* entry,\n'
                '              void* owner, int size) {\n'
                '    entry->owner = owner;\n'
                '}\n')
        self.assertEqual(moved(text), ('void Register(AgeEntry* entry,\n'
                                       '              void* owner, int size)\n'
                                       '{\n'
                                       '    entry->owner = owner;\n'
                                       '}\n'))

    def test_a_template_function_starts_at_its_template_line(self):
        self.assertEqual(moved('  template <class T>\n  T Max(T a, T b) {\n    return a < b ? b : a;\n  }\n'),
                         '  template <class T>\n  T Max(T a, T b)\n  {\n    return a < b ? b : a;\n  }\n')

    def test_a_returned_array_pointer(self):
        self.assertEqual(moved('char (*Names(int n))[16] {\n    return 0;\n}\n'),
                         'char (*Names(int n))[16]\n{\n    return 0;\n}\n')

    def test_a_comment_after_the_brace_stays_on_the_braces_line(self):
        self.assertEqual(moved('int F() {   // the frame count\n    return 1;\n}\n'),
                         'int F()\n{   // the frame count\n    return 1;\n}\n')
        self.assertEqual(moved('int F() { /* one */\n    return 1;\n}\n'),
                         'int F()\n{ /* one */\n    return 1;\n}\n')

    def test_a_comment_before_the_brace_stays_on_the_signature_line(self):
        self.assertEqual(moved('int F() /* frames */ {\n    return 1;\n}\n'),
                         'int F() /* frames */\n{\n    return 1;\n}\n')

    def test_crlf_line_endings_are_kept(self):
        self.assertEqual(moved('int F() {\r\n    return 1;\r\n}\r\n'), 'int F()\r\n{\r\n    return 1;\r\n}\r\n')
        # a file that mixes them keeps each line's own ending
        self.assertEqual(moved('int F() {\n    return 1;\r\n}\r\n'), 'int F()\n{\n    return 1;\r\n}\r\n')

    def test_what_the_lint_does_not_count_stays(self):
        text = ('int H() { return 2; }\n'               # a one-line body
                'int G()\n'                             # already on its own line
                '{\n'
                '    if (a) {\n'                        # control blocks
                '        for (;;) {\n'
                '        }\n'
                '    }\n'
                '    return 1;\n'
                '}\n'
                'struct S : public B {\n'               # class, namespace, initializer braces
                '    int a;\n'
                '};\n'
                'namespace n {\n'
                'int table[] = {\n'
                '    1,\n'
                '};\n'
                '}\n'
                'extern "C" {\n'
                'int K();\n'
                '}\n'
                '#define BODY() { \\\n'                 # a body inside a macro
                '    return 1; }\n'
                'enum E {\n'
                '    E0,\n'
                '};\n')
        self.assertEqual(B.plan_text(text), [])

    def test_the_tool_moves_exactly_what_the_lint_counts(self):
        text = ('int F(int a) {\n    return a;\n}\n'
                'struct S {\n    S() : a(0) {\n    }\n    int Get() const {\n        return a;\n    }\n'
                '    int a;\n};\n'
                'void K(void) throw() {\n}\n')
        counted = [f.line for f in style_lint.scan_text('src/x.cpp', text) if f.rule == 'brace-same-line']
        self.assertEqual([edit.line for edit in B.plan_text(text)], counted)
        self.assertEqual(len(counted), 4)
        self.assertEqual([f for f in style_lint.scan_text('src/x.cpp', moved(text)) if f.rule == 'brace-same-line'],
                         [])

    def test_a_second_run_changes_nothing(self):
        once = moved('int F() {\n    return 1;\n}\nS::S() : a(0) {\n}\n')
        self.assertEqual(B.plan_text(once), [])
        self.assertEqual(B.apply_edits(once, B.plan_text(once)), once)

    def test_a_changed_line_or_a_token_change_is_refused(self):
        text = 'int F() {\n    return 1;\n}\n'
        edits = B.plan_text(text)
        with self.assertRaises(ValueError):
            B.apply_edits('int Fxy() {\n    return 1;\n}\n', edits)
        self.assertIn('tokens changed', B.check_result('src/x.cpp', text, text.replace('return 1', 'return 2')))
        self.assertIn('second run', B.check_result('src/x.cpp', text, text))

    def test_a_lone_carriage_return_is_refused(self):
        with self.assertRaises(ValueError):
            B.plan_text('int F() {\r    return 1;\r}\r')


class BraceCommandTests(unittest.TestCase):
    def tree(self, files: dict[str, str]) -> Path:
        root = Path(self.enterContext(tempfile.TemporaryDirectory()))
        for name, text in files.items():
            (root / name).parent.mkdir(parents=True, exist_ok=True)
            (root / name).write_bytes(text.encode('latin-1'))
        return root

    def run_tool(self, root: Path, *args: str) -> tuple[int, str]:
        out = io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(io.StringIO()):
            status = B.main(['--root', str(root), *args])
        return status, out.getvalue()

    def test_dry_run_apply_exclude_and_json(self):
        body = 'int F() {\r\n    return 1;\r\n}\r\nint G() {\r\n    return 2;\r\n}\r\n'
        root = self.tree({'src/a/One.cpp': body, 'src/a/Two.h': body, 'src/b/Two.h': body,
                          'src/c/Three.cpp': body + '// caf\xe9\r\n'})
        status, out = self.run_tool(root)
        self.assertEqual(status, 0)
        self.assertIn('would move 8 braces in 4 files', out)
        self.assertEqual((root / 'src/a/One.cpp').read_bytes().decode('latin-1'), body)   # a dry run
        report = root / 'report.json'
        status, out = self.run_tool(root, 'src', '--apply', '--exclude', 'Two.h', '--exclude', 'src/c',
                                    '--json', str(report))
        self.assertEqual(status, 0)
        self.assertIn('moved 2 braces in 1 files (3 files excluded)', out)
        self.assertEqual((root / 'src/a/One.cpp').read_bytes(),
                         b'int F()\r\n{\r\n    return 1;\r\n}\r\nint G()\r\n{\r\n    return 2;\r\n}\r\n')
        self.assertEqual((root / 'src/b/Two.h').read_bytes().decode('latin-1'), body)
        data = json.loads(report.read_text(encoding='utf-8'))
        self.assertEqual(data['edits']['src/a/One.cpp']['inserted_after'], [1, 4])
        status, out = self.run_tool(root, '--apply', '--exclude', 'Two.h')
        self.assertIn('moved 2 braces in 1 files', out)            # Three.cpp; its byte \xe9 kept
        self.assertTrue((root / 'src/c/Three.cpp').read_bytes().endswith(b'// caf\xe9\r\n'))
        status, out = self.run_tool(root, '--exclude', 'Two.h')
        self.assertIn('would move 0 braces in 0 files', out)


if __name__ == '__main__':
    unittest.main()
