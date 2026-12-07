"""tools/doc_lint.py: Markdown parsing, GitHub anchors, references and skips, hints, the baseline
and its ratchet, on synthetic text and throwaway repositories."""
from __future__ import annotations

import contextlib
import io
import json
import subprocess
import tempfile
import unittest
from pathlib import Path

from tools import doc_lint

ROOT = Path(__file__).resolve().parents[1]
GIT = ['git', '-c', 'user.name=t', '-c', 'user.email=t@example.invalid', '-c', 'core.autocrlf=false']
TOP = {'src', 'tools', 'docs', 'tests', 'config', 'samples', 'runtime', '.github'}


def refs(text: str, doc: str = 'docs/A.md') -> list[tuple]:
    """(line, source, target, paths, anchor) of each reference `text` makes as file `doc`."""
    return [(r.line, r.source, r.target, r.paths, r.anchor)
            for r in doc_lint.references(doc, text, TOP)]


def paths(text: str, doc: str = 'docs/A.md') -> list[tuple[str, ...]]:
    return [r.paths for r in doc_lint.references(doc, text, TOP)]


def anchors(text: str) -> list[str]:
    return doc_lint.anchors(doc_lint.lines_of(text))


class MarkdownTests(unittest.TestCase):
    def test_code_spans_pair_backtick_runs(self):
        spans = doc_lint.code_spans('a `one` b ``two ` x`` c \\`not` d')
        self.assertEqual([content for _, _, content in spans], ['one', 'two ` x'])
        self.assertEqual(doc_lint.code_spans('`` `x` ``'), [(0, 9, '`x`')])
        self.assertEqual(doc_lint.code_spans('``a` unmatched'), [])
        self.assertEqual(doc_lint.code_spans('`a\nb`'), [(0, 5, 'a b')])

    def test_blocks_skip_front_matter_and_fenced_code(self):
        text = ('---\ntitle: `tools/x.py`\n---\n'      # 1-3 front matter
                '# Head\n'                              # 4
                'para one\nstill one\n'                 # 5-6
                '\n'
                '- item a\n  more a\n'                  # 8-9
                '- item b\n'                            # 10
                '| c | d |\n'                           # 11
                '```\ncode\n```\n'                      # 12-14
                '~~~~\n```\nstill code\n~~~~\n'         # 15-18
                'last\n')                               # 19
        self.assertEqual(doc_lint.blocks(doc_lint.lines_of(text)),
                         [(4, '# Head'), (5, 'para one\nstill one'), (8, '- item a\n  more a'),
                          (10, '- item b'), (11, '| c | d |'), (19, 'last')])

    def test_links_images_and_code_spans_are_found_with_their_lines(self):
        text = ('See [a](x.md), ![i](img/p.png "title"), [<b>](<sp ace.md>), [`[c]`](y.md#Part)\n'
                'and `[no](link.md)`. [![badge](b.svg)](z.md) [two\n'
                'lines](w.md) `tools/t.py`\r\n')
        self.assertEqual(refs(text), [
            (1, 'link', 'x.md', ('docs/x.md',), None),
            (1, 'link', 'img/p.png', ('docs/img/p.png',), None),
            (1, 'link', 'sp ace.md', ('docs/sp ace.md',), None),
            (1, 'link', 'y.md#Part', ('docs/y.md',), 'Part'),
            (2, 'link', 'b.svg', ('docs/b.svg',), None),
            (2, 'link', 'z.md', ('docs/z.md',), None),
            (3, 'link', 'w.md', ('docs/w.md',), None),
            (3, 'code', 'tools/t.py', ('tools/t.py',), None)])

    def test_references_in_fenced_code_and_front_matter_are_not_read(self):
        text = ('---\nsee: `tools/a.py`\n---\n'
                '```bash\npython tools/b.py  # [c](c.md)\n```\n'
                '    ```\n    `tools/d.py`\n    ```\n'
                '`tools/e.py`\n')
        self.assertEqual(paths(text), [('tools/e.py',)])


class AnchorTests(unittest.TestCase):
    def test_github_slugs(self):
        text = ('# Finish plan\n'
                '## W8. Docs, tests and the finish (L)\n'
                '## The `tools/x.py` tool\n'
                '## [Linked](a.md) _emphasis_ and **bold**\n'
                '## Repeat\n'
                '## Repeat\n'
                '## Repeat-1\n'
                '### Closing hashes ###\n'
                'Setext title\n'
                '------------\n'
                '\n'
                '---\n'
                '```bash\n# not a heading\n```\n'
                '#hashtag is not a heading\n'
                '## Caf\u00e9 \u2013 menu\n'
                '## Vec3 &amp; `Vector3` and snake_case\n')
        self.assertEqual(anchors(text), [
            'finish-plan', 'w8-docs-tests-and-the-finish-l', 'the-toolsxpy-tool',
            'linked-emphasis-and-bold', 'repeat', 'repeat-1', 'repeat-1-1', 'closing-hashes',
            'setext-title', 'caf\u00e9--menu', 'vec3--vector3-and-snake_case'])

    def test_front_matter_is_not_a_setext_heading(self):
        self.assertEqual(anchors('---\nname: x\n---\n# Body\n'), ['body'])


class ReferenceTests(unittest.TestCase):
    def test_links_resolve_against_the_citing_folder(self):
        text = ('[a](../tools/x.py) [b](sub/c.md#d) [r](/config/y.json) [s](#here) '
                '[u](a%20b.md) [o](../../out.md) [t](../tools/)\n')
        self.assertEqual([(r[2], r[3], r[4]) for r in refs(text)], [
            ('../tools/x.py', ('tools/x.py',), None),
            ('sub/c.md#d', ('docs/sub/c.md',), 'd'),
            ('/config/y.json', ('config/y.json',), None),
            ('#here', ('docs/A.md',), 'here'),
            ('a%20b.md', ('docs/a b.md',), None),
            ('../../out.md', ('../out.md',), None),
            ('../tools/', ('tools',), None)])

    def test_urls_placeholders_and_local_locations_are_skipped(self):
        text = ('[w](https://x.org/a.md) [m](mailto:a@b.c) [h](//host/x.md) [g](*.md) '
                '[p](<name>.md) [l](../work/x.md) [an](../analysis/y.json)\n'
                '`tools/*.py` `src/<unit>.cpp` `src/{a,b}.cpp` `src/build-XXXX/x` `src/...` '
                '`tools/$NAME.py` `tools/%NAME%.py` `tools/a.py|b.py` `.claude/worktrees/x/a.md` '
                '`work/x.json` `analysis/y.json` `generated/z.cpp` `src/__pycache__/x.pyc`\n')
        self.assertEqual(refs(text), [])

    def test_code_spans_that_are_repository_paths(self):
        text = ('`tools/x.py --fast` `src/a.cpp:123` `src/b.cpp:12-30` `docs/B.md#part` '
                '`.github/workflows/ci.yml` `config/` `python tools/y.py` `Terrain.cpp` '
                '`notes/z.md` `C:\\docs\\x.md` `tools/z.py`,\n')
        self.assertEqual(paths(text), [('tools/x.py',), ('src/a.cpp',), ('src/b.cpp',),
                                       ('docs/B.md',), ('.github/workflows/ci.yml',), ('config',),
                                       ('tools/z.py',)])

    def test_a_bare_doc_name_is_looked_up_beside_its_citer_then_at_the_root_then_in_docs(self):
        self.assertEqual(paths('`NAMING.md`', 'docs/A.md'), [('docs/NAMING.md', 'NAMING.md')])
        self.assertEqual(paths('`NAMING.md#tiers`', 'src/x/README.md'),
                         [('src/x/NAMING.md', 'NAMING.md', 'docs/NAMING.md')])
        self.assertEqual(paths('`README.md`', 'README.md'), [('README.md', 'docs/README.md')])


class Repo:
    """A throwaway git repository."""

    def __init__(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.root = Path(self.tmp.name)

    def write(self, name, text):
        path = self.root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(text.encode('utf-8'))

    def git(self, *args):
        subprocess.run([*GIT, *args], cwd=self.root, check=True, capture_output=True)

    def commit(self, message='c'):
        self.git('add', '-A')
        self.git('commit', '-q', '-m', message)

    def cleanup(self):
        self.tmp.cleanup()


GUIDE = ('# Guide\n'
         '## Usage\n'
         'See [top](../README.md#top), [here](#usage), [typo](#usgae), [the tools](../tools/) and\n'
         '[bike](../src/BikeRace.cpp). Built: `tools/run.obj`. Twice: `tools/gone.py`, `tools/gone.py`.\n'
         '\n'
         '```bash\n'
         'python tools/not_checked.py\n'
         '```\n')


class TreeTests(unittest.TestCase):
    def setUp(self):
        self.repo = Repo()
        self.repo.write('README.md', '# Top\n[guide](docs/guide.md#usage), [missing](docs/missing.md)\n')
        self.repo.write('docs/guide.md', GUIDE)
        self.repo.write('src/bikerace.cpp', 'int x;\n')
        self.repo.write('tools/run.py', 'print(1)\n')
        self.repo.write('.gitignore', '*.obj\n')
        self.repo.git('init', '-q')
        self.repo.commit('base')
        self.repo.write('notes/untracked.md', '[x](nowhere.md)\n')

    def tearDown(self):
        self.repo.cleanup()

    def findings(self, tree=None):
        tree = tree or doc_lint.Tree(self.repo.root)
        return {doc: [(f.rule, f.line, f.target, f.path) for f in found]
                for doc, found in doc_lint.scan_tree(tree).items()}

    def test_dead_paths_and_anchors(self):
        self.assertEqual(self.findings(), {
            'README.md': [('dead-path', 2, 'docs/missing.md', 'docs/missing.md')],
            'docs/guide.md': [('dead-anchor', 3, '#usgae', 'docs/guide.md'),
                              ('dead-path', 4, '../src/BikeRace.cpp', 'src/BikeRace.cpp'),
                              ('dead-path', 4, 'tools/gone.py', 'tools/gone.py')]})

    def test_hints_name_the_likely_new_path_and_the_closest_anchor(self):
        self.repo.write('tools/old.py', ''.join(f'line {n}\n' for n in range(20)))
        self.repo.write('docs/extra.md', '`tools/old.py` [g](guide.md#usage) [l](../lib/thing.md)\n')
        self.repo.write('docs/sub/thing.md', '# Thing\n')
        self.repo.commit('old')
        self.repo.git('mv', 'tools/old.py', 'tools/new.py')
        self.repo.commit('rename')
        tree = doc_lint.Tree(self.repo.root)
        found = doc_lint.scan_tree(tree)
        described = [doc_lint.describe(doc, f) for doc in ('docs/extra.md', 'docs/guide.md')
                     for f in doc_lint.with_hints(tree, found[doc])]
        self.assertEqual(described, [
            'docs/extra.md:1: dead path: tools/old.py -> likely tools/new.py',
            'docs/extra.md:1: dead path: ../lib/thing.md (lib/thing.md) -> likely docs/sub/thing.md',
            'docs/guide.md:3: dead anchor: #usgae -> closest #usage',
            'docs/guide.md:4: dead path: ../src/BikeRace.cpp (src/BikeRace.cpp) -> likely src/bikerace.cpp',
            'docs/guide.md:4: dead path: tools/gone.py'])

    def test_an_ambiguous_name_gives_no_hint(self):
        self.repo.write('a/thing.md', 'x\n')
        self.repo.write('b/thing.md', 'y\n')
        self.repo.commit('two things')
        tree = doc_lint.Tree(self.repo.root)
        self.assertEqual(tree.likely_path('c/thing.md'), '')
        self.assertEqual(tree.likely_path('c/Run.py'), 'tools/run.py')

    def test_a_moved_folder_is_found_through_its_renamed_files(self):
        for name in ('one', 'two'):
            self.repo.write(f'samples/ui/{name}.cpp', ''.join(f'{name} {n}\n' for n in range(20)))
        self.repo.commit('samples')
        self.repo.git('mv', 'samples/ui', 'src/ui')
        self.repo.commit('promote')
        self.assertEqual(doc_lint.Tree(self.repo.root).likely_path('samples/ui'), 'src/ui')

    def test_without_git_every_file_on_disk_counts(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            (root / 'docs').mkdir()
            (root / 'docs/a.md').write_bytes(b'[b](b.md) [c](c.md) `docs/a.md`\n')
            (root / 'docs/b.md').write_bytes(b'# B\n')
            tree = doc_lint.Tree(root)
            self.assertFalse(tree.is_git)
            found = doc_lint.scan_tree(tree)
            self.assertEqual([(f.rule, f.path) for f in found['docs/a.md']], [('dead-path', 'docs/c.md')])
            self.assertEqual(found['docs/b.md'], [])


class BaselineTests(unittest.TestCase):
    def load(self, text):
        with tempfile.TemporaryDirectory() as td:
            path = Path(td) / 'baseline.json'
            path.write_text(text, encoding='utf-8')
            return doc_lint.load_baseline(path)

    def test_malformed_baselines_are_rejected(self):
        cases = [('[]', '"files" must map'),
                 ('{"files": {"docs/a.md": 3}}', 'must be an object'),
                 (r'{"files": {"docs\\a.md": {}}}', 'repository-relative'),
                 ('{"files": {"docs/a.md": {"no-such-rule": 1}}}', "unknown rule 'no-such-rule'"),
                 ('{"files": {"docs/a.md": {"dead-path": -1}}}', 'must be a count'),
                 ('{"files": {"docs/a.md": {"dead-path": true}}}', 'must be a count'),
                 ('{', 'Expecting')]
        for text, message in cases:
            with self.subTest(text=text):
                with self.assertRaisesRegex(doc_lint.InputError, message):
                    self.load(text)
        self.assertEqual(self.load('{"files": {"docs/a.md": {"dead-path": 0}}}'), {'docs/a.md': {}})

    def test_the_committed_baseline_loads(self):
        baseline = doc_lint.load_baseline(doc_lint.BASELINE)
        self.assertTrue(all(name.lower().endswith('.md') for name in baseline))

    def test_every_rule_is_documented(self):
        for rule in doc_lint.RULES:
            with self.subTest(rule=rule.id):
                self.assertIn(f'  {rule.id:<12} {rule.description}', doc_lint.__doc__)


class RatchetTests(unittest.TestCase):
    """docs/guide.md has a dead anchor and two dead paths, README.md one dead path."""

    def setUp(self):
        self.repo = Repo()
        self.root = self.repo.root
        self.baseline = self.root / 'config/doc_lint_baseline.json'
        self.repo.write('README.md', '# Top\n[guide](docs/guide.md#usage), [missing](docs/missing.md)\n')
        self.repo.write('docs/guide.md', GUIDE)
        self.repo.write('src/bikerace.cpp', 'int x;\n')
        self.repo.write('tools/run.py', 'print(1)\n')
        self.repo.write('.gitignore', '*.obj\n')
        self.repo.git('init', '-q')
        self.repo.git('add', '-A')
        code, out, err = self.main('--update', '--allow-increase')
        self.assertEqual(code, 0, err)
        self.repo.commit('base')

    def tearDown(self):
        self.repo.cleanup()

    def main(self, *args):
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = doc_lint.main(['--root', str(self.root), *args])
        return code, out.getvalue(), err.getvalue()

    def test_the_recorded_counts_pass(self):
        self.assertEqual(json.loads(self.baseline.read_text(encoding='utf-8'))['files'],
                         {'README.md': {'dead-path': 1},
                          'docs/guide.md': {'dead-path': 2, 'dead-anchor': 1}})
        code, out, err = self.main()
        self.assertEqual(code, 0, err)
        self.assertIn('doc-lint: PASS (4 dead references in 2 docs, none above '
                      'config/doc_lint_baseline.json)', out)

    def test_a_new_dead_reference_fails_and_its_line_is_named(self):
        self.repo.write('docs/guide.md', GUIDE + 'Also `tools/run.py` and `tools/new_gone.py`.\n')
        code, out, _ = self.main()
        self.assertEqual(code, 1)
        self.assertIn('docs/guide.md: dead-path 3 > 2 allowed\n'
                      '  docs/guide.md:9: dead path: tools/new_gone.py\n', out)
        self.assertNotIn('docs/guide.md:4:', out)
        self.assertIn('doc-lint: FAIL (1 count(s) above config/doc_lint_baseline.json in 1 doc(s)', out)
        code, out, _ = self.main('--json')
        self.assertEqual(code, 1)
        self.assertEqual(json.loads(out)['increases'],
                         [{'file': 'docs/guide.md', 'rule': 'dead-path', 'count': 3, 'allowed': 2,
                           'new': [{'rule': 'dead-path', 'line': 9, 'target': 'tools/new_gone.py',
                                    'path': 'tools/new_gone.py', 'hint': ''}]}])

    def test_a_new_dead_anchor_fails_with_the_closest_heading(self):
        self.repo.write('README.md', '# Top\n[guide](docs/guide.md#usage), [missing](docs/missing.md)\n'
                                     '[part](docs/guide.md#usages)\n')
        code, out, _ = self.main()
        self.assertEqual(code, 1)
        self.assertIn('README.md: dead-anchor 1 > 0 allowed\n'
                      '  README.md:3: dead anchor: docs/guide.md#usages -> closest #usage\n', out)

    def test_without_a_new_line_every_finding_of_the_rule_is_listed(self):
        self.baseline.write_text(json.dumps({'files': {'docs/guide.md': {'dead-path': 2, 'dead-anchor': 1}}}),
                                 encoding='utf-8')
        self.repo.commit('allow README.md nothing')
        code, out, _ = self.main()
        self.assertEqual(code, 1)
        self.assertIn('README.md: dead-path 1 > 0 allowed\n'
                      '  (no dead reference is on a line new since the baseline commit; all are listed)\n'
                      '  README.md:2: dead path: docs/missing.md\n', out)

    def test_a_new_doc_allows_nothing_and_untracked_docs_are_not_scanned(self):
        self.repo.write('docs/new.md', 'See [gone](gone.md).\n')
        self.assertEqual(self.main()[0], 0)
        self.repo.git('add', 'docs/new.md')
        code, out, _ = self.main()
        self.assertEqual(code, 1)
        self.assertIn('docs/new.md: dead-path 1 > 0 allowed\n'
                      '  docs/new.md:1: dead path: gone.md (docs/gone.md)\n', out)

    def test_a_reference_to_an_untracked_file_is_dead(self):
        self.repo.write('tools/gone.py', 'print(2)\n')
        code, out, _ = self.main()
        self.assertEqual(code, 0)
        self.assertNotIn('below the baseline', out)
        self.repo.git('add', 'tools/gone.py')
        code, out, _ = self.main()
        self.assertEqual(code, 0)
        self.assertIn('1 count(s) below the baseline, --update locks them in', out)

    def test_a_lower_count_passes_and_update_locks_it_in(self):
        self.repo.write('README.md', '# Top\n[guide](docs/guide.md#usage)\n')
        code, out, _ = self.main()
        self.assertEqual(code, 0)
        self.assertIn('1 count(s) below the baseline, --update locks them in', out)
        code, out, _ = self.main('--update')
        self.assertEqual(code, 0)
        self.assertIn('1 count(s) lowered, 0 raised, 1 doc(s) dropped', out)
        self.assertNotIn('README.md', self.baseline.read_text(encoding='utf-8'))
        self.assertEqual(self.main('--update'), (0, 'doc_lint_baseline.json unchanged\n', ''))

    def test_update_raises_a_count_only_with_allow_increase(self):
        self.repo.write('README.md', '# Top\n[a](docs/missing.md) [b](docs/also_missing.md)\n')
        before = self.baseline.read_bytes()
        code, _, err = self.main('--update')
        self.assertEqual(code, 1)
        self.assertIn('refusing to raise 1 count(s) without --allow-increase', err)
        self.assertIn('README.md: dead-path 1 -> 2', err)
        self.assertEqual(self.baseline.read_bytes(), before)
        self.assertEqual(self.main('--update', '--allow-increase')[0], 0)
        self.assertEqual(json.loads(self.baseline.read_text(encoding='utf-8'))['files']['README.md'],
                         {'dead-path': 2})
        self.assertEqual(self.main()[0], 0)

    def test_list_file_summary_and_json_reports(self):
        code, out, _ = self.main('--list')
        self.assertEqual(code, 0)
        self.assertEqual(out.splitlines()[:4], [
            'README.md:2: dead path: docs/missing.md',
            'docs/guide.md:3: dead anchor: #usgae -> closest #usage',
            'docs/guide.md:4: dead path: ../src/BikeRace.cpp (src/BikeRace.cpp) -> likely src/bikerace.cpp',
            'docs/guide.md:4: dead path: tools/gone.py'])
        code, out, _ = self.main('--file', str(self.root / 'docs/guide.md'))
        self.assertEqual(code, 0)
        self.assertEqual(out.splitlines()[3], 'docs/guide.md: dead-path 2/2, dead-anchor 1/1 (count/allowed)')
        code, out, _ = self.main('--summary')
        self.assertEqual(code, 0)
        self.assertRegex(out, r'dead-path +3 +3 +\+0 ')
        self.assertIn('2 of 2 docs have dead references', out)
        code, out, _ = self.main('--json', '--list')
        report = json.loads(out)
        self.assertTrue(report['ok'])
        self.assertEqual(report['docs_scanned'], 2)
        self.assertEqual(report['totals'], {'dead-path': 3, 'dead-anchor': 1})
        self.assertEqual(report['findings']['docs/guide.md'][0],
                         {'rule': 'dead-anchor', 'line': 3, 'target': '#usgae', 'path': 'docs/guide.md',
                          'hint': '#usage'})
        self.assertEqual(list(report['rules']), list(doc_lint.RULE_IDS))

    def test_bad_input_exits_2(self):
        self.assertEqual(self.main('--allow-increase')[0], 2)
        self.assertEqual(self.main('--update', '--file', 'README.md')[0], 2)
        self.assertEqual(self.main('--file', str(self.root / 'docs/none.md'))[0], 2)
        self.assertEqual(self.main('--file', str(self.root / 'tools/run.py'))[0], 2)
        self.baseline.write_text('{"files": {"README.md": {"no-such-rule": 1}}}', encoding='utf-8')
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
