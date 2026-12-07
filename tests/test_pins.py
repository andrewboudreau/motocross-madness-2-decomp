"""tests/pins.json, mcm2tool/pin_registry.py and tools/pins.py: one registry of pinned values."""
from __future__ import annotations

import contextlib
import importlib.util
import io
import json
import os
import re
import shutil
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

from mcm2tool import pin_registry as reg
from tools import pins

ROOT = Path(__file__).resolve().parents[1]
RETAIL_SHA256 = '31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874'
VALUE = {'sections': 3, 'relocations': 7, 'sha256': 'ab' * 32}


def synthetic(pins_=None) -> dict:
    return {'about': 'synthetic', 'groups': {'demo': {'how': 'a synthetic value'}},
            'pins': pins_ if pins_ is not None else {
                'demo:src/a.cpp': {'covers': ['src/a.cpp'], 'tests': ['tests/test_demo.py'], 'value': VALUE}}}


def write(root: Path, files: dict[str, str]) -> None:
    for name, text in files.items():
        path = root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding='utf-8')


def run_tool(*argv, root: Path = ROOT) -> tuple[int, str, str]:
    out, err = io.StringIO(), io.StringIO()
    with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
        code = pins.main(list(argv), root=root)
    return code, out.getvalue(), err.getvalue()


class FormatTests(unittest.TestCase):
    def test_keys(self):
        self.assertEqual(reg.key('resolved', 'src/a.cpp', 0x4aa210), 'resolved:src/a.cpp:0x4aa210')
        self.assertEqual(reg.key('race_event', 'src/a.cpp', '?f@@YAXXZ'), 'race_event:src/a.cpp:?f@@YAXXZ')
        self.assertEqual(reg.group_of('demo:src/a.cpp#candidate'), 'demo')
        for bad in ('demo', ':src/a.cpp', 'demo:'):
            with self.assertRaises(reg.PinError):
                reg.group_of(bad)

    def test_validate_rejects_malformed_registries(self):
        reg.validate(synthetic())
        entry = synthetic()['pins']['demo:src/a.cpp']
        cases = {
            'a JSON object with a "pins" object': [],
            'a group is an object with a "how" text': {'groups': {'demo': {}}, 'pins': {}},
            'is not described under "groups"': synthetic({'other:src/a.cpp': entry}),
            'an entry is an object with a "value"': synthetic({'demo:src/a.cpp': {'covers': []}}),
            'unknown fields': synthetic({'demo:src/a.cpp': {**entry, 'sha256': 'x'}}),
            'covers is a list of paths': synthetic({'demo:src/a.cpp': {**entry, 'covers': 'src/a.cpp'}}),
            'is not <group>:<item>': synthetic({'demo': entry}),
        }
        for message, data in cases.items():
            with self.subTest(message), self.assertRaisesRegex(reg.PinError, re.escape(message)):
                reg.validate(data)

    def test_near_miss_value(self):
        result = {'candidate_size': 120, 'strict_match': {'matching_positions': 117}, 'strict_exact': False}
        self.assertEqual(reg.near_miss(result, 'cd'), {'candidate_size': 120, 'matching_positions': 117,
                                                       'sha256': 'cd'})

    def test_dumps_is_sorted_one_line_per_field_and_round_trips(self):
        data = synthetic({
            'demo:src/b.cpp': {'value': [1, 2], 'tests': ['tests/test_b.py'], 'covers': ['src/b.cpp']},
            'demo:src/a.cpp': {'covers': ['src/a.cpp'], 'value': VALUE, 'note': 'ä'},
        })
        text = reg.dumps(data)
        self.assertEqual(json.loads(text), data)
        self.assertLess(text.index('"demo:src/a.cpp"'), text.index('"demo:src/b.cpp"'))
        self.assertIn('      "value": [1, 2]\n', text)        # fields in ENTRY_FIELDS order, values compact
        self.assertLess(text.index('"tests": ["tests/test_b.py"]'), text.index('"value": [1, 2]'))
        self.assertIn('"note": "ä"', text)

    def test_save_keeps_the_line_endings_and_load_rereads(self):
        with tempfile.TemporaryDirectory() as td:
            path = Path(td) / 'pins.json'
            reg.save(synthetic(), path)
            self.assertNotIn(b'\r\n', path.read_bytes())
            self.assertEqual(reg.load(path), synthetic())
            path.write_bytes(path.read_bytes().replace(b'\n', b'\r\n'))
            changed = synthetic()
            changed['pins']['demo:src/a.cpp']['value'] = 'new value'
            reg.save(changed, path)
            raw = path.read_bytes()
            self.assertEqual(raw.count(b'\r\n'), raw.count(b'\n'))
            self.assertEqual(reg.pinned('demo:src/a.cpp', path), 'new value')
            with self.assertRaises(reg.PinError):
                reg.save({'pins': {'nogroup': {'value': 1}}}, path)


class CheckPinTests(unittest.TestCase):
    def setUp(self):
        self.td = tempfile.TemporaryDirectory()
        self.path = Path(self.td.name) / 'pins.json'
        reg.save(synthetic(), self.path)

    def tearDown(self):
        self.td.cleanup()

    def test_equal_value_passes(self):
        reg.check_pin(self, 'demo:src/a.cpp', dict(VALUE), self.path)
        reg.check_pin(self, 'demo:src/a.cpp', VALUE, self.path)
        reg.check_pin(None, 'demo:src/a.cpp', VALUE, self.path)

    def test_difference_names_the_key_and_the_repin_command(self):
        with self.assertRaises(AssertionError) as caught:
            reg.check_pin(self, 'demo:src/a.cpp', {**VALUE, 'relocations': 8}, self.path)
        message = str(caught.exception)
        self.assertIn("pin 'demo:src/a.cpp'", message)
        self.assertIn('covers src/a.cpp', message)
        self.assertIn("'relocations': 8", message)           # unittest's difference stays in the message
        self.assertIn('PYTHONPATH=. python tools/pins.py --update demo:src/a.cpp', message)
        with self.assertRaises(AssertionError):
            reg.check_pin(None, 'demo:src/a.cpp', 'other', self.path)

    def test_unknown_key_says_how_to_record_it(self):
        with self.assertRaises(AssertionError) as caught:
            reg.check_pin(self, 'demo:src/b.cpp', 1, self.path)
        self.assertIn("pin 'demo:src/b.cpp' is not in", str(caught.exception))
        self.assertIn('--update demo:src/b.cpp --test tests/test_pins.py', str(caught.exception))
        with self.assertRaises(reg.PinError):
            reg.check_pin(self, 'no-group', 1, self.path)

    def test_record_mode_appends_every_value_and_never_fails(self):
        record = Path(self.td.name) / 'record.jsonl'
        with patch.dict(os.environ, {reg.RECORD_ENV: str(record)}):
            reg.check_pin(self, 'demo:src/a.cpp', ('changed', 1), self.path)
            reg.check_pin(self, 'demo:src/new.cpp', 2, self.path)
        lines = reg.read_records(record)
        self.assertEqual([(line['key'], line['value']) for line in lines],
                         [('demo:src/a.cpp', ['changed', 1]), ('demo:src/new.cpp', 2)])
        self.assertEqual({line['module'] for line in lines}, {'tests/test_pins.py'})
        self.assertTrue(lines[0]['test'].endswith('test_record_mode_appends_every_value_and_never_fails'))

    def test_registry_override_and_lookups(self):
        with patch.dict(os.environ, {reg.REGISTRY_ENV: str(self.path)}):
            reg.check_pin(self, 'demo:src/a.cpp', VALUE)
            self.assertEqual(reg.pinned('demo:src/a.cpp'), VALUE)
            self.assertEqual(reg.keys('demo'), ['demo:src/a.cpp'])
            self.assertEqual(reg.keys('dem'), [])


class SelectionTests(unittest.TestCase):
    FILES = {
        'config/game_build.json': json.dumps({'includes': ['src/x']}),
        'src/x/Common.h': 'int common;\n',
        'src/x/Foo.cpp': '#include "Common.h"\nint foo;\n',
        'src/x/Bar.cpp': 'int bar;\n',
        'src/x/Unused.cpp': 'int unused;\n',
    }
    PINS = {
        'demo:src/x/Foo.cpp': {'covers': ['src/x/Foo.cpp'], 'tests': ['tests/test_one.py'], 'value': 1},
        'demo:src/x/Bar.cpp:0x401000': {'covers': ['src/x/Bar.cpp'], 'tests': ['tests/test_two.py'], 'value': 2},
        'demo:src/x/Bar.cpp#candidate': {'covers': ['src/x/Bar.cpp'], 'tests': ['tests/test_one.py'], 'value': 3},
    }

    @classmethod
    def setUpClass(cls):
        cls.td = tempfile.TemporaryDirectory()
        cls.root = Path(cls.td.name)
        write(cls.root, cls.FILES)
        cls.data = synthetic(cls.PINS)

    @classmethod
    def tearDownClass(cls):
        cls.td.cleanup()

    def test_keys_and_globs(self):
        self.assertEqual(reg.match_keys(self.data, ['demo:src/x/Foo.cpp', 'demo:*Bar*', 'nope:*']),
                         (['demo:src/x/Bar.cpp#candidate', 'demo:src/x/Bar.cpp:0x401000', 'demo:src/x/Foo.cpp'],
                          ['nope:*']))

    def test_paths_select_covering_keys_through_includes(self):
        self.assertEqual(reg.keys_for_paths(self.data, ['src/x/Common.h'], self.root),
                         {'demo:src/x/Foo.cpp': ['src/x/Common.h']})
        self.assertEqual(sorted(reg.keys_for_paths(self.data, [str(self.root / 'src/x/Bar.cpp')], self.root)),
                         ['demo:src/x/Bar.cpp#candidate', 'demo:src/x/Bar.cpp:0x401000'])
        self.assertEqual(sorted(reg.keys_for_paths(self.data, ['SRC/x/bar.CPP'], self.root)),
                         ['demo:src/x/Bar.cpp#candidate', 'demo:src/x/Bar.cpp:0x401000'])

    def test_tool_selection(self):
        keys, problems = pins.select(self.data, ['nope:*'], ['src/x/Unused.cpp', 'src/x/Common.h'],
                                     ['tests/test_two.py'], self.root)
        self.assertEqual(keys, ['demo:src/x/Bar.cpp:0x401000', 'demo:src/x/Foo.cpp'])
        self.assertEqual(problems, ['nope:*: no such pin', 'src/x/Unused.cpp: no pin covers it'])
        self.assertEqual(pins.select(self.data)[0], sorted(self.PINS))
        self.assertEqual(pins.modules_of(self.data, ['demo:src/x/Foo.cpp'], ['tests/test_three.py']),
                         ['tests/test_one.py', 'tests/test_three.py'])


class ToolCommandLineTests(unittest.TestCase):
    def setUp(self):
        self.td = tempfile.TemporaryDirectory()
        self.root = Path(self.td.name)
        self.path = self.root / 'tests/pins.json'
        self.path.parent.mkdir()
        reg.save(synthetic(), self.path)

    def tearDown(self):
        self.td.cleanup()

    def test_list(self):
        code, out, _ = run_tool('--list', root=self.root)
        self.assertEqual(code, 0)
        self.assertEqual(out.splitlines(), ['demo:src/a.cpp', '    covers src/a.cpp', '    tests  tests/test_demo.py'])
        code, out, err = run_tool('--list', '--json', 'demo:*', 'none:*', root=self.root)
        self.assertEqual(json.loads(out), synthetic()['pins'])
        self.assertIn('warning: none:*: no such pin', err)

    def test_check_and_update_need_the_compiler(self):
        before = self.path.read_bytes()
        environment = {k: v for k, v in os.environ.items() if k != 'VC6_ROOT'}
        with patch.dict(os.environ, environment, clear=True):
            for mode in ('--check', '--update'):
                code, _, err = run_tool(mode, root=self.root)
                self.assertEqual(code, 2, mode)
                self.assertIn('VC6_ROOT', err)
        self.assertEqual(self.path.read_bytes(), before)


MODULE_ONE = '''import unittest
from pathlib import Path
from mcm2tool.pin_registry import check_pin
ROOT = Path(__file__).resolve().parents[1]


class One(unittest.TestCase):
    def test_values(self):
        check_pin(self, 'demo:src/a.cpp', 'a')
        check_pin(self, 'demo:src/b.cpp', 'b')
        check_pin(self, 'demo:src/d.cpp', 'd')
        check_pin(self, 'demo:src/e.cpp', ROOT.name)    # depends on the checkout path
        check_pin(self, 'demo:src/f.cpp', 'f')          # not in the registry
'''
MODULE_TWO = '''import unittest
from mcm2tool.pin_registry import check_pin


@unittest.skip('needs the private retail image')
class Two(unittest.TestCase):
    def test_value(self):
        check_pin(self, 'demo:src/c.cpp', 'c')
'''
MODULE_THREE = '''import unittest
from mcm2tool.pin_registry import check_pin


class Three(unittest.TestCase):
    def test_value(self):
        check_pin(self, 'demo:src/d.cpp', 'D')
'''


@unittest.skipUnless(importlib.util.find_spec('pytest'), 'tools/pins.py runs the test modules with pytest')
class ToolEndToEndTests(unittest.TestCase):
    """tools/pins.py on a synthetic tree: real test-module runs, no compiler (VC6_ROOT is only located)."""

    def setUp(self):
        self.td = tempfile.TemporaryDirectory()
        self.root = Path(self.td.name) / 'checkout'
        write(self.root, {'tests/test_one.py': MODULE_ONE, 'tests/test_two.py': MODULE_TWO,
                          'tests/test_three.py': MODULE_THREE, 'mcm2tool/__init__.py': ''})
        shutil.copyfile(ROOT / 'mcm2tool/pin_registry.py', self.root / 'mcm2tool/pin_registry.py')
        one, two, three = 'tests/test_one.py', 'tests/test_two.py', 'tests/test_three.py'
        self.path = self.root / 'tests/pins.json'
        reg.save(synthetic({
            'demo:src/a.cpp': {'covers': ['src/a.cpp'], 'tests': [one], 'value': 'a'},
            'demo:src/b.cpp': {'covers': ['src/b.cpp'], 'tests': [one], 'value': 'old b'},
            'demo:src/c.cpp': {'covers': ['src/c.cpp'], 'tests': [two], 'value': 'c'},
            'demo:src/d.cpp': {'covers': ['src/d.cpp'], 'tests': [one, three], 'value': 'd'},
            'demo:src/e.cpp': {'covers': ['src/e.cpp'], 'tests': [one], 'value': 'checkout'},
        }), self.path)
        compiler = Path(self.td.name) / 'vc6'
        compiler.mkdir()
        self.environment = patch.dict(os.environ, {'VC6_ROOT': str(compiler)})
        self.environment.start()

    def tearDown(self):
        self.environment.stop()
        self.td.cleanup()

    def statuses(self, out: str) -> dict[str, str]:
        found = re.findall(r'^(ok|CHANGED|CONFLICT|PATH|MISSING|NEW) +(\S+?)(?:: .*)?$', out, re.M)
        return {key: status for status, key in found}

    def test_check_reports_every_kind_of_status(self):
        code, out, _ = run_tool('--check', '--second-root', root=self.root)
        self.assertEqual(code, 1)
        self.assertEqual(self.statuses(out), {'demo:src/a.cpp': 'ok', 'demo:src/b.cpp': 'CHANGED',
                                              'demo:src/c.cpp': 'MISSING', 'demo:src/d.cpp': 'CONFLICT',
                                              'demo:src/e.cpp': 'PATH'})
        self.assertIn('CHANGED  demo:src/b.cpp: "old b" -> "b"', out)
        self.assertIn('needs the private retail image', out)     # why c was not computed
        self.assertIn('tests/test_three.py computes "D"', out)
        # One root: the path-dependent value is current here.
        code, out, _ = run_tool('--check', 'demo:src/e.cpp', root=self.root)
        self.assertEqual((code, self.statuses(out)), (0, {'demo:src/e.cpp': 'ok'}))

    def test_update_writes_changes_and_refuses_the_rest(self):
        code, out, _ = run_tool('--update', root=self.root)
        self.assertEqual(code, 1)
        self.assertIn('demo:src/b.cpp: "old b" -> "b"', out)
        for key, status in (('c', 'MISSING'), ('d', 'CONFLICT'), ('e', 'PATH')):
            self.assertIn(f'not updated: demo:src/{key}.cpp: {status}', out)
        data = reg.load(self.path)
        self.assertEqual({k: e['value'] for k, e in data['pins'].items()},
                         {'demo:src/a.cpp': 'a', 'demo:src/b.cpp': 'b', 'demo:src/c.cpp': 'c',
                          'demo:src/d.cpp': 'd', 'demo:src/e.cpp': 'checkout'})
        self.assertNotIn('demo:src/f.cpp', data['pins'])         # new keys need --test
        code, out, _ = run_tool('--update', '--test', 'tests/test_one.py', '--covers', 'src/f.cpp', '--one-root',
                                'demo:src/[abf].cpp', root=self.root)
        self.assertEqual(code, 1)                                 # d still conflicts
        self.assertIn('demo:src/f.cpp: new -> "f"', out)
        entry = reg.load(self.path)['pins']['demo:src/f.cpp']
        self.assertEqual(entry, {'covers': ['src/f.cpp'], 'tests': ['tests/test_one.py'], 'value': 'f'})


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires authentic VC6 and the private retail image')
class CompilerTests(unittest.TestCase):
    def test_a_real_pin_checks_out(self):
        code, out, err = run_tool('--check', 'texture_lzw:src/reconstructed/PCTextureMap.cpp', '--jobs', '1')
        self.assertEqual(code, 0, out + err)
        self.assertIn('ok       texture_lzw:src/reconstructed/PCTextureMap.cpp', out)


class RepositoryTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.data = reg.load()

    def test_registry_is_canonical(self):
        text = reg.REGISTRY.read_bytes().decode('utf-8').replace('\r\n', '\n')
        self.assertEqual(text, reg.dumps(self.data), 'rewrite it with mcm2tool.pin_registry.save')

    def test_entries_name_their_sources_and_tests(self):
        texts = {}
        for key, entry in self.data['pins'].items():
            with self.subTest(key):
                self.assertTrue(entry.get('covers') and entry.get('tests'))
                path = re.split(r'[:#]', key.partition(':')[2])[0]
                self.assertIn(path, entry['covers'])
                for source in entry['covers']:
                    self.assertTrue((ROOT / source).is_file(), source)
                for test in entry['tests']:
                    if test not in texts:
                        texts[test] = (ROOT / test).read_text(encoding='utf-8')
                    self.assertIn('pin_registry import', texts[test], test)
                    self.assertIn(reg.group_of(key), texts[test], test)
        used = {reg.group_of(key) for key in self.data['pins']}
        self.assertEqual(used, set(self.data['groups']))

    # Modules that call check_pin over a list that is empty today.
    UNLISTED = {'tests/test_bike_race_debug_state.py': 'race_event pins of BikeRace.cpp near misses; none remain'}

    def test_every_pinning_test_is_listed(self):
        listed = {test for entry in self.data['pins'].values() for test in entry['tests']}
        pinning = {path.relative_to(ROOT).as_posix() for path in (ROOT / 'tests').glob('test_*.py')
                   if path.name != Path(__file__).name
                   and 'from mcm2tool.pin_registry import' in path.read_text(encoding='utf-8')}
        self.assertEqual(pinning - listed, set(self.UNLISTED))
        self.assertFalse(set(self.UNLISTED) & listed, 'list it no longer in UNLISTED')

    def test_fixtures_hold_no_digests(self):
        digest = re.compile(r'\b[0-9a-f]{64}\b')
        for path in sorted((ROOT / 'tests/fixtures').rglob('*.json')):
            found = set(digest.findall(path.read_text(encoding='utf-8'))) - {RETAIL_SHA256}
            self.assertFalse(found, f'{path.name}: pinned values belong in tests/pins.json')


if __name__ == '__main__':
    unittest.main()
