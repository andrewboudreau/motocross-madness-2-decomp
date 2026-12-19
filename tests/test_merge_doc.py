"""tools/merge_doc.py folds a doc into another and rewrites every reference."""
import subprocess
import unittest
from pathlib import Path
from tempfile import TemporaryDirectory

from tools import merge_doc

DST = '''# Follow camera

## Overview

See [the tick](FOLLOW_TICK.md#functional-build-review) and FOLLOW_TICK.md.
'''

SRC = '''# FollowCamera::Tick

Intro, [below](#functional-build-review).

## Overview

Text.

## Functional build review

Done.
'''


def git(root: Path, *args: str) -> None:
    subprocess.run(['git', *args], cwd=root, check=True, capture_output=True)


class MergeDocTest(unittest.TestCase):
    def setUp(self):
        self.tmp = TemporaryDirectory()
        self.root = Path(self.tmp.name).resolve()
        (self.root / 'docs').mkdir()
        (self.root / 'tools').mkdir()
        (self.root / 'docs' / 'FOLLOW.md').write_bytes(DST.replace('\n', '\r\n').encode())
        (self.root / 'docs' / 'FOLLOW_TICK.md').write_text(SRC, encoding='utf-8', newline='')
        (self.root / 'docs' / 'OTHER.md').write_text(
            '[FOLLOW_TICK.md](FOLLOW_TICK.md), [x](docs/FOLLOW_TICK.md#overview), '
            '[FOLLOW_TICK](FOLLOW_TICK.md), FOLLOW_TICK.mdx stays, OLD_FOLLOW_TICK.md stays.\n', encoding='utf-8', newline='')
        (self.root / 'tools' / 'reader.py').write_text(
            "DOC = 'docs/FOLLOW_TICK.md'\n", encoding='utf-8', newline='')
        git(self.root, 'init', '-q')
        git(self.root, 'add', '.')
        git(self.root, '-c', 'user.name=t', '-c', 'user.email=t@example.invalid', 'commit', '-qm', 'fixture')
        self.saved = merge_doc.ROOT
        merge_doc.ROOT = self.root

    def tearDown(self):
        merge_doc.ROOT = self.saved
        self.tmp.cleanup()

    def run_merge(self, *extra):
        return merge_doc.main(['docs/FOLLOW_TICK.md', 'docs/FOLLOW.md', *extra])

    def read(self, name: str) -> str:
        return (self.root / name).read_bytes().decode()

    def test_dry_run_changes_nothing(self):
        before = {p: p.read_bytes() for p in self.root.rglob('*') if p.is_file() and '.git' not in p.parts}
        self.run_merge()
        after = {p: p.read_bytes() for p in self.root.rglob('*') if p.is_file() and '.git' not in p.parts}
        self.assertEqual(before, after)

    def test_merge(self):
        self.run_merge('--write')
        self.assertFalse((self.root / 'docs' / 'FOLLOW_TICK.md').exists())
        merged = self.read('docs/FOLLOW.md')
        self.assertIn('\r\n', merged, 'the destination keeps its line ends')
        merged = merged.replace('\r\n', '\n')
        # The section is appended with its headings one level deeper; the
        # destination's anchors are unchanged and the repeat is numbered.
        self.assertIn('## FollowCamera::Tick\n', merged)
        self.assertIn('### Overview\n', merged)
        self.assertIn('### Functional build review\n', merged)
        self.assertTrue(merged.startswith('# Follow camera\n\n## Overview\n'))
        # Links into the moved text become anchors of the merged doc.
        self.assertIn('See [the tick](#functional-build-review) and FOLLOW.md#followcameratick.', merged)
        self.assertIn('Intro, [below](#functional-build-review).', merged)
        other = self.read('docs/OTHER.md')
        self.assertEqual(
            other,
            '[FOLLOW.md](FOLLOW.md#followcameratick), [x](docs/FOLLOW.md#overview-1), '
            '[FOLLOW](FOLLOW.md#followcameratick), FOLLOW_TICK.mdx stays, OLD_FOLLOW_TICK.md stays.\n')
        # A Python file may hold a path: it gets the doc, not an anchor.
        self.assertEqual(self.read('tools/reader.py'), "DOC = 'docs/FOLLOW.md'\n")

    def test_title(self):
        self.run_merge('--title', 'Tick', '--write')
        merged = self.read('docs/FOLLOW.md').replace('\r\n', '\n')
        self.assertIn('## Tick\n', merged)
        self.assertIn('FOLLOW.md#tick', self.read('docs/OTHER.md'))

    def test_rename(self):
        merge_doc.main(['docs/FOLLOW_TICK.md', 'docs/TICK.md', '--write'])
        self.assertFalse((self.root / 'docs' / 'FOLLOW_TICK.md').exists())
        self.assertEqual(self.read('docs/TICK.md'), SRC)
        self.assertEqual(
            self.read('docs/OTHER.md'),
            '[TICK.md](TICK.md), [x](docs/TICK.md#overview), [TICK](TICK.md), '
            'FOLLOW_TICK.mdx stays, OLD_FOLLOW_TICK.md stays.\n')
        merged = self.read('docs/FOLLOW.md').replace('\r\n', '\n')
        self.assertIn('See [the tick](TICK.md#functional-build-review) and TICK.md.', merged)
        self.assertEqual(self.read('tools/reader.py'), "DOC = 'docs/TICK.md'\n")

    def test_rename_into_folder(self):
        # The moved doc links to a sibling and to itself; a second move follows it.
        (self.root / 'docs' / 'FOLLOW_TICK.md').write_text(
            SRC + '\n[follow](FOLLOW.md), [self](FOLLOW_TICK.md#overview), [web](https://x.invalid/a.md).\n',
            encoding='utf-8', newline='')
        (self.root / 'docs' / 'SIB.md').write_text('# Sib\n\n[tick](FOLLOW_TICK.md)\n', encoding='utf-8', newline='')
        git(self.root, 'add', '.')
        merge_doc.main(['docs/FOLLOW_TICK.md', 'docs/sub/TICK.md', '--write'])
        moved = self.read('docs/sub/TICK.md')
        self.assertIn('[follow](../FOLLOW.md), [self](#overview), [web](https://x.invalid/a.md).', moved)
        self.assertEqual(
            self.read('docs/OTHER.md'),
            '[TICK.md](sub/TICK.md), [x](docs/sub/TICK.md#overview), [TICK](sub/TICK.md), '
            'FOLLOW_TICK.mdx stays, OLD_FOLLOW_TICK.md stays.\n')
        self.assertEqual(self.read('tools/reader.py'), "DOC = 'docs/sub/TICK.md'\n")
        merge_doc.main(['docs/SIB.md', 'docs/sub/SIB.md', '--write'])
        self.assertEqual(self.read('docs/sub/SIB.md'), '# Sib\n\n[tick](TICK.md)\n')

    def test_refuses_same_doc(self):
        with self.assertRaises(SystemExit):
            merge_doc.main(['docs/FOLLOW.md', 'docs/FOLLOW.md'])


if __name__ == '__main__':
    unittest.main()
