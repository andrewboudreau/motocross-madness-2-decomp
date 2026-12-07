"""tools/style_lint.py: each rule on synthetic snippets, the lexer, the baseline and its ratchet."""
from __future__ import annotations

import contextlib
import io
import json
import subprocess
import tempfile
import unittest
from pathlib import Path

from tools import style_lint

ROOT = Path(__file__).resolve().parents[1]
GIT = ['git', '-c', 'user.name=t', '-c', 'user.email=t@example.invalid', '-c', 'core.autocrlf=false']


def fired(text: str, path: str = 'src/x.cpp') -> set[tuple[str, int]]:
    """(rule, line) of each finding in `text`, scanned as file `path`."""
    return {(f.rule, f.line) for f in style_lint.scan_text(path, text)}


def lines_of(rule: str, text: str, path: str = 'src/x.cpp') -> list[int]:
    return sorted(line for fired_rule, line in fired(text, path) if fired_rule == rule)


def comment_rules(comment: str) -> set[str]:
    """The rules a `// comment` after a statement fires."""
    return {rule for rule, _ in fired(f'int a; // {comment}\n')}


class LexTests(unittest.TestCase):
    def test_comments_and_literals_leave_the_code_with_its_lines(self):
        lexed = style_lint.lex('int a; // one\r\n/* two\r\n   three */ int b = "x // y";\r\n'
                               'char c = \'"\';\r\n')
        self.assertEqual(lexed.comments, {1: 'one', 2: 'two', 3: 'three'})
        self.assertEqual(lexed.code[0].rstrip(), 'int a;')
        self.assertEqual(lexed.code[2].strip(), 'int b = "      ";')
        self.assertEqual(lexed.code[3], "char c = ' ';")
        self.assertEqual(len(lexed.code), 5)

    def test_a_backslash_newline_continues_a_line_comment(self):
        lexed = style_lint.lex('// one \\\ntwo\nint x;\n')
        self.assertEqual(lexed.comments, {1: 'one \\', 2: 'two'})
        self.assertEqual(lexed.code[1].strip(), '')
        self.assertEqual(lexed.code[2], 'int x;')

    def test_a_tag_is_kept_apart_from_the_comments(self):
        lexed = style_lint.lex('int f(); //! nonmatching: order\n// plain\n/* //! not a tag */\n')
        self.assertEqual(lexed.tags, {1: '//! nonmatching: order'})
        self.assertEqual(lexed.comments, {2: 'plain', 3: '//! not a tag'})

    def test_literals_and_comments_hide_code_from_the_code_rules(self):
        text = ('const char* s = "reinterpret_cast<int*> field_0x40 #pragma once";\n'
                '// reinterpret_cast<int*>(p) field_0x40 UnknownThing\n'
                '/* UnknownThing */ int ok;\n'
                "char q = '\\'';\n")
        self.assertEqual(fired(text), set())

    def test_a_line_counts_once_per_rule(self):
        findings = style_lint.scan_text('src/x.cpp',
                                        'int a; // 0x004a9d20 and 0x004a9d30, +0x14 and +0x18\n')
        self.assertEqual([(f.rule, f.line, f.text) for f in findings],
                         [('addr-comment', 1, '0x004a9d20'), ('offset-comment', 1, '+0x14')])
        self.assertEqual(lines_of('addr-comment', '/*\n * 0x004a9d20\n * 0x004a9d30\n */\n'), [2, 3])


class CommentRuleTests(unittest.TestCase):
    def assertFires(self, rule, *comments):
        for comment in comments:
            with self.subTest(comment=comment):
                self.assertIn(rule, comment_rules(comment))

    def assertQuiet(self, rule, *comments):
        for comment in comments:
            with self.subTest(comment=comment):
                self.assertNotIn(rule, comment_rules(comment))

    def test_addr_comment(self):
        self.assertFires('addr-comment', '0x004a9d20: replays a delta', 'calls 0x4a9d20',
                         'RTTI vtable 0x0055177C', 'see 4ba300/4ba320', 'at 00527A20')
        self.assertQuiet('addr-comment', '0x10 bytes', 'image base 0x400000', '0x00690000 is past it',
                         'count 123456', 'count 456789', 'colour 0x80', 'id 4ba3001', 'v1.4ba300')

    def test_offset_comment(self):
        self.assertFires('offset-comment', '+0x20 second contact point', 'reads this+12', '[ecx+0x28]',
                         '(+0)', 'slot 23', 'Slot 4 (ret 0x3c)', 'a 0x2c-byte record', '0x1c bytes',
                         '0x14', '0x14, the timer', '0x14  the timer')
        self.assertQuiet('offset-comment', 'x + 1 wraps', 'adds 12 to the total', '0x14 is the size',
                         'slots are free', 'two bytes', 'C++ style')

    def test_status_comment(self):
        self.assertFires('status-comment', 'Status: near miss', 'strict exact',
                         'Not exact (276 of 1759 bytes)', 'byte-exact', '(67/342)', 'aligned 215',
                         '330 -> 340', 'EXACT', '3 forms tried', 'matches retail',
                         'retail keeps the sum in ebx', 'VC6 merges the two tails',
                         'retail: fld then fxch', 'retail pushes ecx first')
        self.assertQuiet('status-comment', 'the exact class', 'exact for unit vectors', 'an exact match',
                         '1/2 of the width', 'frame 3/4', 'retail ignores the argument',
                         'keeps the sum in a register', 'the retail game')


class CodeRuleTests(unittest.TestCase):
    def test_placeholder_name(self):
        text = ('struct S {\n'
                '    int field_0x40;\n'                         # 2
                '    char pad_0x10[4];\n'                       # 3
                '    int unused2;\n'                            # 4
                '    virtual void UnknownVirtualSlot28();\n'    # 5
                '    virtual void Slot3() = 0;\n'               # 6
                '    int padding_width;\n'
                '    bool isUnknown;\n'
                '    int SlotCount;\n'
                '    int d3d_field_0x1f4;\n'                    # 10
                '    int unusedCount;\n'
                '};\n'
                '#define UNKNOWN_GARAGE_SETTINGS 3\n')          # 13
        self.assertEqual(lines_of('placeholder-name', text), [2, 3, 4, 5, 6, 10, 13])
        findings = style_lint.scan_text('src/x.cpp', 'int field_0x4, pad_0x8, field_0x4;\n')
        self.assertEqual([(f.rule, f.text) for f in findings], [('placeholder-name', 'field_0x4, pad_0x8')])

    def test_reinterpret_cast(self):
        text = ('int* p = reinterpret_cast<int*>(q);\n'
                'int my_reinterpret_cast(int);\n'
                'const char* s = "reinterpret_cast";\n'
                '// reinterpret_cast\n')
        self.assertEqual(fired(text), {('reinterpret-cast', 1)})

    def test_brace_same_line_flags_function_definitions_only(self):
        text = ('int F(int a) {\n'                      # 1 flagged
                '    if (a) {\n'
                '        for (;;) {\n'
                '        }\n'
                '    }\n'
                '    return a;\n'
                '}\n'
                'int G()\n'                             # 8 the brace on its own line
                '{\n'
                '    return 1;\n'
                '}\n'
                'int H() { return 2; }\n'               # 12 a one-line body
                'struct S : public B {\n'
                '    S() : a(0) {\n'                    # 14 flagged
                '    }\n'
                '    int Get() const {\n'               # 16 flagged
                '        return a;\n'
                '    }\n'
                '    int a;\n'
                '};\n'
                'namespace n {\n'
                'int table[] = {\n'
                '    1,\n'
                '};\n'
                'extern "C" {\n'
                'void K(void) throw() {\n'              # 26 flagged
                '}\n'
                '}\n'
                '}\n'
                '#define BODY() {\n'
                'enum E {\n'
                '    E0,\n'
                '};\n'
                'char (*Names(int n))[16] {\n'          # 34 flagged
                '    return 0;\n'
                '}\n')
        self.assertEqual(lines_of('brace-same-line', text), [1, 14, 16, 26, 34])

    def test_signature_line_braces_give_the_brace_and_the_signatures_first_line(self):
        text = ('class S {\n'
                'public:\n'
                '    S()\n'
                '        : a(0) {\n'                    # the brace on line 4; the signature from line 3
                '    }\n'
                '};\n'
                '#define X 1\n'
                'void F(int a,\n'
                '       int b) {  // body\n'
                '}\n')
        braces = style_lint.signature_line_braces(style_lint.lex(text).code)
        self.assertEqual([(b.line, b.column, b.head_line, b.signature) for b in braces],
                         [(4, 15, 3, ': a(0)'), (9, 14, 8, 'int b)')])

    def test_pragma_once(self):
        text = '#pragma once\n#  pragma   once\n// #pragma once\nint a;\n'
        self.assertEqual(lines_of('pragma-once', text), [1, 2])

    def test_include_guard(self):
        def problem(text, path='src/CameraState.h'):
            return style_lint.guard_problem(path, style_lint.lex(text).code)

        guarded = '#ifndef CAMERA_STATE_H\n#define CAMERA_STATE_H\nint f();\n#endif\n'
        self.assertIsNone(problem(guarded))
        self.assertIsNone(problem('#ifndef CAMERASTATE_H\n#define CAMERASTATE_H\n#endif\n'))
        self.assertIsNone(problem('// CameraState: the view\n#pragma once\n' + guarded))
        self.assertIsNone(problem('#ifndef CAMERA_STATE_H\n#define CAMERA_STATE_H\n#ifdef X\n'
                                  'int f();\n#endif\n#endif // CAMERA_STATE_H\n'))
        self.assertEqual(problem('#pragma once\nint f();\n'),
                         (2, 'no #ifndef CAMERA_STATE_H guard around the file'))
        self.assertEqual(problem('#ifndef MCM2_CAMERA_STATE_H\n#define MCM2_CAMERA_STATE_H\n#endif\n'),
                         (1, 'guard MCM2_CAMERA_STATE_H does not spell CameraState.h; '
                             'expected CAMERA_STATE_H'))
        self.assertEqual(problem('#ifndef CAMERA_STATE_H\n#define CAMERA_STATE_H\n#endif\nint f();\n'),
                         (3, 'the #ifndef CAMERA_STATE_H guard closes before the end of the file'))
        self.assertEqual(problem('#ifndef CAMERA_STATE_H\n#define CAMERA_STATE_H\nint f();\n'),
                         (1, 'the #ifndef CAMERA_STATE_H guard is not closed'))
        self.assertEqual(problem('#ifndef CAMERA_STATE_H\nint f();\n#endif\n'),
                         (1, '#ifndef CAMERA_STATE_H is not followed by #define CAMERA_STATE_H'))
        self.assertEqual(problem(''), (1, 'no #ifndef CAMERA_STATE_H guard'))
        # only headers are checked; a #pragma once header counts under both rules
        self.assertEqual(fired('int f();\n', 'src/CameraState.cpp'), set())
        self.assertEqual(fired('#pragma once\nint f();\n', 'src/CameraState.h'),
                         {('pragma-once', 1), ('include-guard', 2)})
        self.assertEqual(style_lint.guard_name('src/D3DIMSoultreeCharacter.h'), 'D3DIM_SOULTREE_CHARACTER_H')
        spelt = {'Math3D.h': 'MATH3D_H', 'Vec3Ops.h': 'VEC3_OPS_H', 'Krusty3DObjects.h': 'KRUSTY3D_OBJECTS_H',
                 'PCInputDevice.h': 'PC_INPUT_DEVICE_H', 'GR_BitString.h': 'GR_BIT_STRING_H',
                 'VCRfile.h': 'VCR_FILE_H', 'soultree.h': 'SOULTREE_H'}
        self.assertEqual({name: style_lint.guard_name('src/' + name) for name in spelt}, spelt)

    def test_find_guard_gives_the_guard_lines(self):
        code = style_lint.lex('// Math3D.h\n#ifndef MCM2_PHYSICS_COMMON_MATH3D_H\n'
                              '#define MCM2_PHYSICS_COMMON_MATH3D_H\nint f();\n#endif\n').code
        guard, problem = style_lint.find_guard('src/Math3D.h', code)
        self.assertEqual(guard, style_lint.Guard('MCM2_PHYSICS_COMMON_MATH3D_H', 2, 3, 5))
        self.assertEqual(problem, (2, 'guard MCM2_PHYSICS_COMMON_MATH3D_H does not spell Math3D.h; '
                                      'expected MATH3D_H'))
        self.assertEqual(style_lint.find_guard('src/Math3D.h', ['#ifndef MATH3D_H', '#define MATH3D_H',
                                                                '#endif']),
                         (style_lint.Guard('MATH3D_H', 1, 2, 3), None))
        self.assertEqual(style_lint.find_guard('src/Math3D.h', ['#pragma once', 'int f();']),
                         (None, (2, 'no #ifndef MATH3D_H guard around the file')))

    def test_tag_format(self):
        good = ('//! nonmatching: register order -> VC6_MATCHING.md#near-misses\n'
                '//! asm\n'
                '//! codegen: VC6 hoists the load\n'
                '//! retail-quirk: 0x004a9d20 reads one past the end -> docs/QUIRKS.md\n'
                '//! order -> ORIGINAL_UNITS.md#order\n')
        self.assertEqual(fired(good), set())    # a tag is not checked by the comment rules
        kinds = 'nonmatching|asm|retail-quirk|codegen|order'
        cases = {'//!': 'empty tag',
                 '//!nonmatching': 'no space after //!',
                 '//! todo: later': f"kind 'todo' is not {kinds}",
                 '//! Nonmatching': f"kind 'Nonmatching' is not {kinds}",
                 '//! order:': 'empty note after the colon',
                 '//! asm -> somewhere': "reference 'somewhere' is not DOC.md#anchor"}
        for tag, message in cases.items():
            with self.subTest(tag=tag):
                self.assertEqual(style_lint.tag_problem(tag), message)
                self.assertEqual(fired(f'int a; {tag}\n'), {('tag-format', 1)})


class BaselineTests(unittest.TestCase):
    def load(self, text):
        with tempfile.TemporaryDirectory() as td:
            path = Path(td) / 'baseline.json'
            path.write_text(text, encoding='utf-8')
            return style_lint.load_baseline(path)

    def test_malformed_baselines_are_rejected(self):
        cases = [('[]', '"files" must map'),
                 ('{"files": {"src/a.cpp": 3}}', 'must be an object'),
                 (r'{"files": {"src\\a.cpp": {}}}', 'repository-relative'),
                 ('{"files": {"src/a.cpp": {"no-such-rule": 1}}}', "unknown rule 'no-such-rule'"),
                 ('{"files": {"src/a.cpp": {"addr-comment": -1}}}', 'must be a count'),
                 ('{"files": {"src/a.cpp": {"addr-comment": true}}}', 'must be a count'),
                 ('{', 'Expecting')]
        for text, message in cases:
            with self.subTest(text=text):
                with self.assertRaisesRegex(style_lint.InputError, message):
                    self.load(text)
        self.assertEqual(self.load('{"files": {"src/a.cpp": {"addr-comment": 0}}}'), {'src/a.cpp': {}})

    def test_the_committed_baseline_loads(self):
        baseline = style_lint.load_baseline(style_lint.BASELINE)
        self.assertTrue(baseline)
        self.assertTrue(all(name.startswith('src/') for name in baseline))

    def test_every_rule_is_documented(self):
        doc = (ROOT / 'docs/STYLE_LINT.md').read_text(encoding='utf-8')
        for rule in style_lint.RULES:
            with self.subTest(rule=rule.id):
                self.assertIn(f'`{rule.id}`', doc)
                self.assertIn(f'  {rule.id:<17} {rule.description}', style_lint.__doc__)


class RatchetTests(unittest.TestCase):
    """A throwaway repository: src/a.cpp has one address comment, src/b.h a #pragma once."""

    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.root = Path(self.tmp.name)
        self.baseline = self.root / 'config/style_baseline.json'
        self.write('src/a.cpp', 'int a; // 0x004a9d20\n')
        self.write('src/b.h', '#pragma once\nint b;\n')
        self.write('src/notes.txt', 'field_0x40\n')
        self.git('init', '-q')
        self.git('add', '.')
        code, out, err = self.main('--update', '--allow-increase')
        self.assertEqual(code, 0, err)
        self.git('add', '.')
        self.git('commit', '-q', '-m', 'base')

    def tearDown(self):
        self.tmp.cleanup()

    def write(self, name, text):
        path = self.root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(text.encode('utf-8'))

    def git(self, *args):
        subprocess.run([*GIT, *args], cwd=self.root, check=True, capture_output=True)

    def main(self, *args):
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = style_lint.main(['--root', str(self.root), *args])
        return code, out.getvalue(), err.getvalue()

    def test_the_recorded_counts_pass(self):
        self.assertEqual(json.loads(self.baseline.read_text(encoding='utf-8'))['files'],
                         {'src/a.cpp': {'addr-comment': 1},
                          'src/b.h': {'pragma-once': 1, 'include-guard': 1}})
        code, out, err = self.main()
        self.assertEqual(code, 0, err)
        self.assertIn('style-lint: PASS (3 flagged lines in 2 files, none above '
                      'config/style_baseline.json)', out)

    def test_a_new_finding_fails_and_its_line_is_named(self):
        self.write('src/a.cpp', 'int a; // 0x004a9d20\nint b; // 0x004a9d30\n')
        code, out, _ = self.main()
        self.assertEqual(code, 1)
        self.assertIn('src/a.cpp: addr-comment 2 > 1 allowed\n  src/a.cpp:2: 0x004a9d30\n', out)
        self.assertNotIn('src/a.cpp:1:', out)
        self.assertIn('style-lint: FAIL (1 count(s) above config/style_baseline.json in 1 file(s)', out)
        code, out, _ = self.main('--json')
        self.assertEqual(code, 1)
        self.assertEqual(json.loads(out)['increases'],
                         [{'file': 'src/a.cpp', 'rule': 'addr-comment', 'count': 2, 'allowed': 1,
                           'new_lines': [{'line': 2, 'text': '0x004a9d30'}]}])

    def test_without_a_new_line_every_line_of_the_rule_is_listed(self):
        self.baseline.write_text(json.dumps({'files': {'src/a.cpp': {'addr-comment': 1}}}),
                                 encoding='utf-8')
        self.git('commit', '-q', '-am', 'allow src/b.h nothing')
        code, out, _ = self.main()
        self.assertEqual(code, 1)
        self.assertIn('src/b.h: pragma-once 1 > 0 allowed\n'
                      '  (no flagged line is new since the baseline commit; all are listed)\n'
                      '  src/b.h:1: #pragma once\n', out)
        self.assertIn('style-lint: FAIL (2 count(s) above', out)

    def test_a_new_file_allows_nothing_and_untracked_files_are_not_scanned(self):
        self.write('src/c.cpp', 'void F() {\n}\n')
        self.assertEqual(self.main()[0], 0)
        self.git('add', 'src/c.cpp')
        code, out, _ = self.main()
        self.assertEqual(code, 1)
        self.assertIn('src/c.cpp: brace-same-line 1 > 0 allowed\n  src/c.cpp:1: void F()\n', out)

    def test_a_lower_count_passes_and_update_locks_it_in(self):
        self.write('src/a.cpp', 'int a;\n')
        code, out, _ = self.main()
        self.assertEqual(code, 0)
        self.assertIn('1 count(s) below the baseline, --update locks them in', out)
        code, out, _ = self.main('--update')
        self.assertEqual(code, 0)
        self.assertIn('1 count(s) lowered, 0 raised, 1 file(s) dropped', out)
        self.assertNotIn('src/a.cpp', self.baseline.read_text(encoding='utf-8'))
        self.assertEqual(self.main('--update'), (0, 'style_baseline.json unchanged\n', ''))

    def test_update_raises_a_count_only_with_allow_increase(self):
        self.write('src/a.cpp', 'int a; // 0x004a9d20\nint b; // 0x004a9d30\n')
        before = self.baseline.read_bytes()
        code, _, err = self.main('--update')
        self.assertEqual(code, 1)
        self.assertIn('refusing to raise 1 count(s) without --allow-increase', err)
        self.assertIn('src/a.cpp: addr-comment 1 -> 2', err)
        self.assertEqual(self.baseline.read_bytes(), before)
        self.assertEqual(self.main('--update', '--allow-increase')[0], 0)
        self.assertEqual(json.loads(self.baseline.read_text(encoding='utf-8'))['files']['src/a.cpp'],
                         {'addr-comment': 2})
        self.assertEqual(self.main()[0], 0)

    def test_file_summary_and_json_reports(self):
        code, out, _ = self.main('--file', str(self.root / 'src/b.h'))
        self.assertEqual(code, 0)
        self.assertEqual(out.splitlines()[:3],
                         ['src/b.h:1: pragma-once: #pragma once',
                          'src/b.h:2: include-guard: no #ifndef B_H guard around the file',
                          'src/b.h: pragma-once 1/1, include-guard 1/1 (count/allowed)'])
        code, out, _ = self.main('--summary')
        self.assertEqual(code, 0)
        self.assertRegex(out, r'addr-comment +1 +1 +\+0 ')
        self.assertIn('2 of 2 files have findings', out)
        code, out, _ = self.main('--json')
        report = json.loads(out)
        self.assertTrue(report['ok'])
        self.assertEqual(report['files_scanned'], 2)
        self.assertEqual(report['totals']['pragma-once'], 1)
        self.assertEqual(list(report['rules']), list(style_lint.RULE_IDS))

    def test_bad_input_exits_2(self):
        self.assertEqual(self.main('--allow-increase')[0], 2)
        self.assertEqual(self.main('--update', '--file', 'src/a.cpp')[0], 2)
        self.assertEqual(self.main('--file', str(self.root / 'src/missing.cpp'))[0], 2)
        self.assertEqual(self.main('--file', str(self.root / 'src/notes.txt'))[0], 2)
        self.baseline.write_text('{"files": {"src/a.cpp": {"no-such-rule": 1}}}', encoding='utf-8')
        code, _, err = self.main()
        self.assertEqual(code, 2)
        self.assertIn("unknown rule 'no-such-rule'", err)
        self.assertEqual(self.main('--update')[0], 2)
        self.baseline.unlink()
        code, _, err = self.main()
        self.assertEqual(code, 2)
        self.assertIn('missing; create it with --update --allow-increase', err)


if __name__ == '__main__':
    unittest.main()
