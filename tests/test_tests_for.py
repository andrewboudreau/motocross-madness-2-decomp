"""tools/tests_for.py: a change selects the tests that name it, its includers, pins and helpers."""
from __future__ import annotations

import contextlib
import io
import json
import tempfile
import unittest
from pathlib import Path

from mcm2tool.include_graph import IncludeGraph, reaching
from tools import tests_for

ROOT = Path(__file__).resolve().parents[1]

FILES = {
    'config/game_build.json': json.dumps({'includes': ['src/x']}),
    'src/x/Common.h': 'int common;\n',
    'src/x/Foo.cpp': '#include "Common.h"\nint foo;\n',
    'src/x/Foo.bindings.json': '{}\n',
    'src/x/MyFoo.cpp': 'int myfoo;\n',
    'src/x/Bar.cpp': 'int bar;\n',
    'src/x/Baz.cpp': 'int baz;\n',
    'src/x/Qux.cpp': 'int qux;\n',
    'tests/fixtures/b_objects.json': json.dumps({'partials': [['src/x/Bar.cpp', '?bar@@3HA', 4096, 4]]}),
    'tests/fixtures/d_one.json': json.dumps({'source': 'src/x/Qux.cpp'}),
    'tests/fixtures/probe.cpp': '#include "Common.h"\nint probe;\n',
    'tests/conftest.py': 'SOURCE = "src/x/Bar.cpp"\n',
    'tests/test_a.py': 'SOURCE = ROOT / "src/x/Foo.cpp"\n',
    'tests/test_b.py': 'PINS = ROOT / "tests/fixtures/b_objects.json"\n',
    'tests/test_c.py': 'import os, helper_c\n',
    'tests/helper_c.py': "SOURCE = 'src/x/Baz.cpp'\n",
    'tests/test_d.py': "path = ROOT / f'tests/fixtures/d_{name}.json'\n",
    'tests/test_e.py': "FIXTURE = 'tests/fixtures/probe.cpp'\n",
    'tests/test_f.py': 'import test_a as views\n',
    'tests/test_g.py': 'from tools.mytool import run\n',
    'tests/test_h.py': 'from tools import other, mytool\n',
    'tests/test_i.py': 'import sys\nsys.path.insert(0, "tools")\nimport mytool  # noqa: E402\n',
    'tests/test_j.py': 'from tools import (\n    other,\n    mytool as m,\n)\n',
    'tests/helper_k.py': 'from helper_c import SOURCE\n',
    'tests/test_k.py': 'import helper_k\n',
    'tests/test_unrelated.py': "SOURCE = 'src/x/MyFoo.cpp'\n",
    'tests/test_emu_diff.py': 'pass\n',
    'tools/emu_cases/case_foo.py': "SOURCE = 'src/x/Foo.cpp'\n",
    'tools/mytool.py': 'def run(): pass\n',
    'tools/wrapper.py': "from tools import mytool\nUNIT = 'src/x/Qux.cpp'  # tools are not name-matched\n",
    'tests/test_l.py': 'from tools.wrapper import go\n',
    'mcm2tool/base.py': 'X = 1\n',
    'mcm2tool/user.py': 'from .base import X\n',
    'tests/test_m.py': 'from mcm2tool.user import X\n',
    'src/x/Stem.cpp': 'int stem;\n',
    'src/x/Other.cpp': 'int other;\n',
    'tests/test_n.py': "UNITS = (('Stem', 0x1000),)\nSOURCES = ['src/x/' + u[0] + '.cpp' for u in UNITS]\n",
    'tests/test_o.py': 'NAME = "Other"\npath = ROOT / f\'src/x/{NAME}.cpp\'\n',
    'tests/test_p.py': "CLASS = 'Stem'  # quoted, but this text joins no suffix to a name\n",
}


class SyntheticRepositoryTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.td = tempfile.TemporaryDirectory()
        cls.root = Path(cls.td.name)
        for name, text in FILES.items():
            path = cls.root / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(text, encoding='utf-8')

    @classmethod
    def tearDownClass(cls):
        cls.td.cleanup()

    def select(self, *changed):
        return tests_for.tests_for_paths(list(changed), self.root)

    def test_source_selects_namers_and_importers_of_namers(self):
        got = self.select('src/x/Foo.cpp')
        self.assertEqual(sorted(got), ['tests/test_a.py', 'tests/test_emu_diff.py', 'tests/test_f.py'])
        self.assertEqual(got['tests/test_a.py'], ['names src/x/Foo.cpp'])
        self.assertEqual(got['tests/test_f.py'], ['imports tests/test_a.py'])
        self.assertEqual(got['tests/test_emu_diff.py'], ['emu cases case_foo'])

    def test_whole_file_names_only(self):
        self.assertNotIn('tests/test_a.py', self.select('src/x/MyFoo.cpp'))
        self.assertEqual(list(self.select('src/x/MyFoo.cpp')), ['tests/test_unrelated.py'])

    def test_quoted_stem_joined_to_a_suffix_names_the_file(self):
        # tests/test_startup_default_methods.py builds 'src/krusty2/' + p[0] + '.cpp'
        # from a table of unit stems such as 'ZoneInterfaceLifetime'.
        self.assertEqual(self.select('src/x/Stem.cpp'), {'tests/test_n.py': ['names src/x/Stem.cpp']})
        self.assertEqual(self.select('src/x/Other.cpp'), {'tests/test_o.py': ['names src/x/Other.cpp']})

    def test_header_reaches_includers_and_fixture_sources(self):
        got = self.select('src/x/Common.h')
        self.assertEqual(sorted(got), ['tests/test_a.py', 'tests/test_e.py', 'tests/test_emu_diff.py',
                                       'tests/test_f.py'])
        self.assertIn('names src/x/Foo.cpp (includes src/x/Common.h)', got['tests/test_a.py'])
        self.assertIn('names tests/fixtures/probe.cpp (includes src/x/Common.h)', got['tests/test_e.py'])

    def test_fixture_that_names_a_source_selects_its_tests(self):
        self.assertEqual(self.select('src/x/Bar.cpp'),
                         {'tests/test_b.py': ['fixture tests/fixtures/b_objects.json names src/x/Bar.cpp']})

    def test_fixture_template(self):
        self.assertEqual(self.select('src/x/Qux.cpp'),
                         {'tests/test_d.py': ['fixture tests/fixtures/d_one.json names src/x/Qux.cpp']})

    def test_helper_modules_and_helper_chains(self):
        why = ['imports tests/helper_c.py, which names src/x/Baz.cpp']
        self.assertEqual(self.select('src/x/Baz.cpp'), {'tests/test_c.py': why, 'tests/test_k.py': why})
        self.assertEqual(self.select('tests/helper_c.py'), {'tests/test_c.py': ['imports tests/helper_c.py'],
                                                            'tests/test_k.py': ['imports tests/helper_c.py']})

    def test_bindings_sidecar_stands_for_its_unit(self):
        got = self.select('src/x/Foo.bindings.json')
        self.assertIn('names src/x/Foo.cpp (includes src/x/Foo.bindings.json)', got['tests/test_a.py'])

    def test_python_module_selects_importers_in_every_import_form(self):
        got = self.select('tools/mytool.py')
        self.assertEqual(sorted(got), ['tests/test_g.py', 'tests/test_h.py', 'tests/test_i.py',
                                       'tests/test_j.py', 'tests/test_l.py'])
        self.assertEqual(got['tests/test_l.py'], ['imports tools/mytool.py'])
        self.assertEqual(list(self.select('mcm2tool/base.py')), ['tests/test_m.py'])

    def test_changed_test_and_emu_case(self):
        got = self.select('tests/test_a.py')
        self.assertEqual(got['tests/test_a.py'][0], 'changed')
        self.assertIn('tests/test_f.py', got)
        self.assertEqual(self.select('tools/emu_cases/case_foo.py'),
                         {'tests/test_emu_diff.py': ['changed emu cases case_foo']})

    def test_regex(self):
        got = tests_for.tests_for_regex(r'Ba[rz]\.cpp', self.root)
        self.assertEqual(sorted(got), ['tests/test_b.py', 'tests/test_c.py', 'tests/test_k.py'])
        self.assertEqual(got['tests/test_b.py'], ["fixture tests/fixtures/b_objects.json names 'Bar.cpp'"])


REGISTRY = {'groups': {'demo': {'how': 'a synthetic value'}}, 'pins': {
    'demo:src/x/Foo.cpp': {'covers': ['src/x/Foo.cpp'], 'tests': ['tests/test_a.py'], 'value': 1},
    'demo:src/x/Bar.cpp': {'covers': ['src/x/Bar.cpp'], 'tests': ['tests/test_b.py', 'tests/test_gone.py'],
                           'value': 2},
}}
PIN_FILES = {
    'config/game_build.json': json.dumps({'includes': ['src/x']}),
    'src/x/Common.h': 'int common;\n',
    'src/x/Foo.cpp': '#include "Common.h"\nint foo;\n',
    'src/x/Bar.cpp': 'int bar;\n',
    'tests/pins.json': json.dumps(REGISTRY),
    'tests/test_a.py': "check_pin(self, 'demo:' + SOURCE, value)\n",     # names no source
    'tests/test_b.py': "check_pin(self, 'demo:' + SOURCE, value)\n",
    'tests/test_c.py': 'import test_a\n',
    'tests/test_d.py': '# a comment that names tests/pins.json\n',
}


class PinRegistryTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.td = tempfile.TemporaryDirectory()
        cls.root = Path(cls.td.name)
        for name, text in PIN_FILES.items():
            path = cls.root / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(text, encoding='utf-8')

    @classmethod
    def tearDownClass(cls):
        cls.td.cleanup()

    def select(self, *changed):
        return tests_for.tests_for_paths(list(changed), self.root)

    def test_covered_source_selects_the_pin_tests_and_their_importers(self):
        self.assertEqual(self.select('src/x/Foo.cpp'),
                         {'tests/test_a.py': ['pin demo:src/x/Foo.cpp covers src/x/Foo.cpp'],
                          'tests/test_c.py': ['imports tests/test_a.py']})
        # A listed module that is gone is not reported.
        self.assertEqual(self.select('src/x/Bar.cpp'),
                         {'tests/test_b.py': ['pin demo:src/x/Bar.cpp covers src/x/Bar.cpp']})

    def test_header_selects_the_pins_of_its_includers(self):
        got = self.select('src/x/Common.h')
        self.assertEqual(got['tests/test_a.py'], ['pin demo:src/x/Foo.cpp covers src/x/Foo.cpp (includes src/x/Common.h)'])
        self.assertNotIn('tests/test_b.py', got)

    def test_registry_change_selects_the_tests_of_changed_keys(self):
        before = json.loads(json.dumps(REGISTRY))
        before['pins']['demo:src/x/Bar.cpp']['value'] = 3
        before['pins']['demo:src/x/Old.cpp'] = {'covers': [], 'tests': ['tests/test_c.py'], 'value': 0}
        self.assertEqual(tests_for.changed_pins(self.root, json.dumps(before)),
                         {'demo:src/x/Bar.cpp': ['tests/test_b.py', 'tests/test_gone.py'],
                          'demo:src/x/Old.cpp': ['tests/test_c.py']})
        self.assertEqual(tests_for.changed_pins(self.root, json.dumps(REGISTRY)), {})
        # This root has no git history: every key counts as changed. A test that only
        # names tests/pins.json is not selected by the name.
        got = self.select('tests/pins.json')
        self.assertEqual(sorted(got), ['tests/test_a.py', 'tests/test_b.py', 'tests/test_c.py'])
        self.assertEqual(got['tests/test_b.py'], ['tests/pins.json changes pin demo:src/x/Bar.cpp'])

    def test_regex_searches_registry_entries(self):
        got = tests_for.tests_for_regex(r'Bar\.cpp', self.root)
        self.assertEqual(got, {'tests/test_b.py': ["pin demo:src/x/Bar.cpp in tests/pins.json matches 'Bar.cpp'"]})


class IncludeGraphTests(unittest.TestCase):
    def test_quoted_includes_resolve_like_cl(self):
        files = {
            'g/a.cpp': '#include "sub/b.h"\n#include <sys.h>\n',
            'g/sub/b.h': '#include "c.h"\n#  include "d.h"\n',
            'g/c.h': '',                   # found through the includer's directory
            'g/sub/d.h': '', 'g/d.h': '',  # next to b.h wins
            'inc/sys.h': '#include "deep.h"\n',
            'inc/deep.h': '',
            'g/unused.h': '',
        }
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            for name, text in files.items():
                (root / name).parent.mkdir(parents=True, exist_ok=True)
                (root / name).write_text(text)
            graph = IncludeGraph(root, ['inc'])
            closure = {Path(p).relative_to(Path(graph.root)).as_posix().lower()
                       for p in graph.closure(root / 'g/a.cpp')}
            self.assertEqual(closure, {'g/sub/b.h', 'g/c.h', 'g/sub/d.h', 'inc/sys.h', 'inc/deep.h'})
            self.assertEqual(reaching(graph, ['g/a.cpp', 'g/unused.h'], ['inc/deep.h']),
                             {'g/a.cpp': frozenset({'inc/deep.h'})})


class RepositoryTests(unittest.TestCase):
    def test_every_pin_selects_the_tests_that_check_it(self):
        pins = tests_for.registry_pins(ROOT)
        self.assertGreaterEqual(len(pins), 200)
        changed = sorted({source for entry in pins.values() for source in entry['covers']})
        selected = tests_for.tests_for_paths(changed)
        checked = 0
        for key, entry in pins.items():
            for test in entry['tests']:
                self.assertTrue(any(why.startswith(f'pin {key} covers ') for why in selected.get(test, [])),
                                (key, test))
                checked += 1
        self.assertGreaterEqual(checked, len(pins))

    def test_include_closure_of_a_canonical_unit(self):
        graph = IncludeGraph(ROOT, json.loads((ROOT / 'config/game_build.json').read_text())['includes'])
        hits = reaching(graph, ['src/krusty2/SceneManager.cpp'], ['src/krusty2/SceneManager.h'])
        self.assertEqual(hits, {'src/krusty2/SceneManager.cpp': frozenset({'src/krusty2/SceneManager.h'})})

    def test_command_line(self):
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            code = tests_for.main(['--json', 'tests/test_tests_for.py'])
        self.assertEqual(code, 0)
        self.assertEqual(json.loads(out.getvalue())['tests']['tests/test_tests_for.py'][0], 'changed')


if __name__ == '__main__':
    unittest.main()
