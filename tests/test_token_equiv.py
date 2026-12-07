"""tools/token_equiv.py: comment/whitespace edits are equivalent, any code-token edit is caught."""
from __future__ import annotations

import contextlib
import io
import json
import re
import subprocess
import tempfile
import unittest
from pathlib import Path

from tools.token_equiv import compare_text, integer_value, main, tokenize
from tools import token_equiv

ROOT = Path(__file__).resolve().parents[1]


def same(old: str, new: str, values: bool = False) -> bool:
    return compare_text('t.cpp', old, new, values).status == 'equivalent'


class TokenizerTests(unittest.TestCase):
    def texts(self, source):
        return [t.text for t in tokenize(source)]

    def test_comments_and_whitespace_vanish(self):
        self.assertEqual(self.texts('int  a = 1; // trailing\n/* block\n */ int b;'),
                         ['int', 'a', '=', '1', ';', 'int', 'b', ';'])

    def test_literals_keep_comment_markers_and_escapes(self):
        self.assertEqual(self.texts(r'''s = "a // b /* c"; c = '\''; t = "q\"r";'''),
                         ['s', '=', '"a // b /* c"', ';', 'c', '=', r"'\''", ';', 't', '=', r'"q\"r"', ';'])

    def test_prefixed_literals_are_one_token(self):
        self.assertEqual(self.texts('L"w" u8"x" U\'y\' L "z"'), ['L"w"', 'u8"x"', "U'y'", 'L', '"z"'])

    def test_maximal_munch(self):
        self.assertEqual(self.texts('a+++b'), ['a', '++', '+', 'b'])
        self.assertEqual(self.texts('x>>=1'), ['x', '>>=', '1'])

    def test_continuation_splices_inside_a_token(self):
        self.assertEqual(self.texts('in\\\nt a;'), ['int', 'a', ';'])
        self.assertEqual(self.texts('in\\\r\nt a;'), ['int', 'a', ';'])

    def test_directive_ends_with_its_own_token(self):
        self.assertEqual(self.texts('#define A 1\nint x;'),
                         ['#', 'define', 'A', '1', token_equiv.EOL, 'int', 'x', ';'])

    def test_header_name_is_one_token(self):
        self.assertEqual(self.texts('#include <sys/a b.h>\n'), ['#', 'include', '<sys/a b.h>', token_equiv.EOL])

    def test_positions_are_physical(self):
        tokens = tokenize('a\\\n  b\n\tc')
        self.assertEqual([(t.text, t.line, t.column) for t in tokens], [('a', 1, 1), ('b', 2, 3), ('c', 3, 2)])

    def test_unterminated_quote_stops_at_the_line_end(self):
        self.assertEqual(self.texts("#error don't\nint x;"),
                         ['#', 'error', 'don', "'t", token_equiv.EOL, 'int', 'x', ';'])

    def test_integer_values(self):
        self.assertEqual(integer_value('0x1c9'), (457, False, ''))
        self.assertEqual(integer_value('457UL'), (457, True, 'l'))
        self.assertEqual(integer_value('010'), (8, False, ''))
        self.assertEqual(integer_value('0x10i64'), (16, False, 'i64'))
        for text in ('08', '1e5', '1.0', '0x', '12q'):
            self.assertIsNone(integer_value(text), text)


class EquivalenceTests(unittest.TestCase):
    def test_comment_whitespace_and_line_ending_edits_are_equivalent(self):
        old = 'int f(int a)\n{\n    return a + 1; // one\n}\n'
        new = '/* header */\r\nint f( int a ) {\r\n\treturn a+1;\r\n}\r\n\r\n'
        self.assertTrue(same(old, new))

    def test_one_token_change_is_caught_with_both_positions(self):
        old = 'int f(int a)\n{\n    return a + b;\n}\n'
        new = '// moved down\nint f(int a)\n{\n    return a - b;\n}\n'
        result = compare_text('f.cpp', old, new)
        self.assertEqual(result.status, 'different')
        self.assertEqual(result.difference['index'], 9)
        self.assertEqual(result.difference['old'], {'token': '+', 'line': 3, 'column': 14})
        self.assertEqual(result.difference['new'], {'token': '-', 'line': 4, 'column': 14})

    def test_comment_markers_inside_strings_are_code(self):
        self.assertFalse(same('s = "a // b";', 's = "a ";'))
        self.assertFalse(same('s = "/* x */";', 's = "";'))

    def test_splitting_or_joining_directive_lines_is_a_change(self):
        self.assertFalse(same('#define A 1\nint x;', '#define A 1 int x;'))
        self.assertTrue(same('#define A \\\n    1\nint x;', '#define A 1\nint x;'))
        # a comment is whitespace before the directive ends
        self.assertTrue(same('#define A /* a\n b */ 1\nint x;', '#define A 1\nint x;'))

    def test_function_like_macro_spacing(self):
        self.assertFalse(same('#define F(x) x\n', '#define F (x) x\n'))
        self.assertTrue(same('#define F/**/(x) x\n', '#define F (x) x\n'))
        self.assertTrue(same('#define F(x) x\n', '#  define F(x)  x // c\n'))

    def test_header_name_spelling(self):
        self.assertFalse(same('#include <a b.h>\n', '#include <ab.h>\n'))
        self.assertTrue(same('#include <a.h>\n', '# include  <a.h> /* c */\n'))

    def test_line_sensitive_tokens(self):
        old = 'int a = __LINE__;\n'
        result = compare_text('t.cpp', old, '\n' + old)
        self.assertEqual(result.status, 'different')
        self.assertEqual(result.difference['old']['note'], '__LINE__-sensitive')
        macro = '#define HERE __LINE__\n#define HERE2 (HERE + 1)\nint a = HERE2;\n'
        self.assertFalse(same(macro, macro.replace('int a', '\nint a')))
        # the definition alone may move; its expansion is what reaches the object
        unused = 'int b;\n#define HERE __LINE__\n'
        self.assertTrue(same(unused, '\n' + unused))
        self.assertTrue(same('int a = 1;\n', '\n\nint a = 1;\n'))

    def test_integer_values_compare_equal_only_with_values(self):
        self.assertFalse(same('x = 0x1c9;', 'x = 457;'))
        self.assertTrue(same('x = 0x1c9;', 'x = 457;', values=True))
        self.assertTrue(same('x = 010;', 'x = 8;', values=True))
        self.assertFalse(same('x = 457u;', 'x = 0x1c9;', values=True))
        self.assertFalse(same('x = 1.0;', 'x = 1.00;', values=True))
        self.assertFalse(same('x = 456;', 'x = 0x1c9;', values=True))

    def test_maximal_munch_spacing_is_a_change(self):
        self.assertFalse(same('a+ ++b;', 'a++ +b;'))

    def test_files_present_on_one_side(self):
        self.assertEqual(compare_text('t.cpp', None, 'int a;').status, 'only-new')
        self.assertEqual(compare_text('t.cpp', 'int a;', None).status, 'only-old')


class CanonicalSourceTests(unittest.TestCase):
    def test_comment_edit_passes_and_one_flipped_token_fails(self):
        text = (ROOT / 'src/reconstructed/AuralScape.cpp').read_bytes().decode('latin-1')
        self.assertTrue(same(text, '/* a new comment\n   on two lines */\n' + text.replace('\r\n', '\n')))
        tokens = tokenize(text)
        k = next(i for i, t in enumerate(tokens) if t.text == '<' and t.directive < 0)
        starts = [0] + [m.end() for m in re.finditer(r'\r\n|\r|\n', text)]
        offset = starts[tokens[k].line - 1] + tokens[k].column - 1
        self.assertEqual(text[offset], '<')
        result = compare_text('AuralScape.cpp', text, text[:offset] + '<=' + text[offset + 1:])
        self.assertEqual(result.status, 'different')
        self.assertEqual((result.difference['index'], result.difference['old']['token'],
                          result.difference['new']['token']), (k, '<', '<='))


class CommandLineTests(unittest.TestCase):
    def tree(self, files: dict[str, str]) -> Path:
        td = tempfile.TemporaryDirectory()
        self.addCleanup(td.cleanup)
        root = Path(td.name)
        for name, text in files.items():
            (root / name).parent.mkdir(parents=True, exist_ok=True)
            (root / name).write_bytes(text.encode('latin-1'))
        return root

    def run_main(self, argv):
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            code = main(argv)
        return code, out.getvalue()

    def test_dirs_mode(self):
        old = self.tree({'a.cpp': 'int a = 1;\n', 'sub/b.h': '#define B 2\n', 'notes.txt': 'x'})
        new = self.tree({'a.cpp': '// note\nint a = 1;\n', 'sub/b.h': '#define B 3\n', 'notes.txt': 'y'})
        code, out = self.run_main(['--dirs', str(old), str(new)])
        self.assertEqual(code, 1)
        self.assertIn('equivalent  a.cpp', out)
        self.assertIn("DIFFERENT   sub/b.h: token 3: old '2' at 1:11, new '3' at 1:11", out)
        code, out = self.run_main(['--dirs', str(old), str(new), '--json', 'a.cpp'])
        self.assertEqual(code, 0)
        self.assertEqual(json.loads(out)['files'], [{'path': 'a.cpp', 'status': 'equivalent', 'tokens': 5}])

    def test_rev_mode_reads_git(self):
        root = self.tree({'src/a.cpp': 'int a = 1;\n', 'src/b.txt': 'x\n'})
        def git(*args):
            subprocess.run(['git', *args], cwd=root, check=True, capture_output=True)
        git('init', '-q')
        git('-c', 'user.name=t', '-c', 'user.email=t@example.invalid', 'add', '.')
        git('-c', 'user.name=t', '-c', 'user.email=t@example.invalid', 'commit', '-q', '-m', 'base')
        (root / 'src/a.cpp').write_bytes(b'/* c */ int a = 1;\n')
        (root / 'src/b.txt').write_bytes(b'y\n')
        self.assertEqual(token_equiv.changed_files('HEAD', root=root), ['src/a.cpp'])
        self.assertEqual(token_equiv.git_text('HEAD', 'src/a.cpp', root=root), 'int a = 1;\n')
        self.assertIsNone(token_equiv.git_text('HEAD', 'src/missing.cpp', root=root))


if __name__ == '__main__':
    unittest.main()
