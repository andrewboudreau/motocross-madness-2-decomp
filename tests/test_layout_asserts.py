"""The class layouts in tests/fixtures/layout_asserts.cpp, compiled with VC6.

The fixture's typedefs get a negative array size, and the file fails to
compile, when a class's size or a member's offset differs from retail's. The
headers held these checks until W5 S7 moved them here. A copy with one offset
changed must fail, so a check that cannot fire is caught too.
"""
from __future__ import annotations

import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
FIXTURE = ROOT / 'tests/fixtures/layout_asserts.cpp'


def compile_fixture(source: Path, obj: Path) -> subprocess.CompletedProcess:
    return subprocess.run(
        [sys.executable, str(ROOT / 'tools/compile.py'), str(source), '-o', str(obj),
         '--vc6-root', os.environ['VC6_ROOT'], '--profile', 'vc6_o2_mt',
         '--include', str(ROOT / 'src/krusty2')],
        cwd=ROOT, capture_output=True, text=True, encoding='latin1',
        env={**os.environ, 'PYTHONPATH': str(ROOT)})


class LayoutAssertTextTests(unittest.TestCase):
    def test_the_headers_hold_no_layout_asserts(self):
        for path in sorted((ROOT / 'src/krusty2').glob('*.[ch]*')):
            text = path.read_text(encoding='latin-1')
            self.assertNotIn('typedef char', text.replace('typedef char*', ''), path.name)
            self.assertNotIn('offsetof(', text, path.name)

    def test_the_fixture_checks_every_class(self):
        text = FIXTURE.read_text(encoding='latin-1')
        self.assertEqual(text.count('VEH_CHECK_OFFSET(Vehicle,'), 61)
        for name in ('Vehicle', 'Bike', 'KrustyBike', 'Tire', 'CollisionPoint', 'CollisionObject',
                     'CollisionCharacter', 'GraphicsTest', 'SoultreeQuadTreeRenderer', 'Wrecker'):
            self.assertIn('sizeof(%s)' % name, text)


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT'), 'requires native VC6')
class LayoutAssertCompileTests(unittest.TestCase):
    def test_the_layouts_are_retail_and_a_wrong_one_fails(self):
        with tempfile.TemporaryDirectory() as tmp:
            tmp = Path(tmp)
            result = compile_fixture(FIXTURE, tmp / 'layout.obj')
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            wrong = tmp / 'layout_wrong.cpp'
            text = FIXTURE.read_text(encoding='latin-1')
            self.assertIn('crashState, 0x444)', text)
            wrong.write_text(text.replace('crashState, 0x444)', 'crashState, 0x448)'), encoding='latin-1')
            result = compile_fixture(wrong, tmp / 'layout_wrong.obj')
            self.assertNotEqual(result.returncode, 0, result.stdout + result.stderr)


if __name__ == '__main__':
    unittest.main()
