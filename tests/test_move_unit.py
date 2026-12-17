"""tools/move_unit.py: every reference kind, byte-exact line endings, refusals."""
from __future__ import annotations

import contextlib
import io
import json
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

from tools import move_unit
from tools.move_unit import MoveError, plan_moves

# Written with CRLF line endings (the tracked sources' working-tree form) unless listed here.
LF = {'docs/MENU.md', 'tests/test_menuui.py'}

FILES = {
    'config/game_build.json': json.dumps({
        'includes': ['src/core', 'src/game'], 'source_roots': ['src'],
        'included_sources': [{'path': 'src/game/Included.cpp'}]}) + '\n',
    'src/game/MenuUi.cpp': (
        '// MenuUi.cpp -- the dialogs\n'
        '#include "MenuUi.h"\n'
        '#include "Shared.h"\n'
        'const char *MenuFile() { return __FILE__; }\n'),
    'src/game/MenuUi.h': 'struct UIMenu { int x; };\n',
    'src/game/MenuUi.bindings.json': '{\n  "__FILE__:menuui.cpp": "0x0056a000"\n}\n',
    'src/game/Shared.h': '#pragma once\n',
    'src/game/Other.cpp': '#include "MenuUi.h"\n#include "ChaseCamera.h"\n#include "Included.cpp"\n',
    'src/game/Included.cpp': 'int included;\n',
    'src/game/ChaseCamera.cpp': '#include "ChaseCamera.h"\nChaseCamera::ChaseCamera() {}\n',
    'src/game/ChaseCamera.h': 'class ChaseCamera { public: ChaseCamera(); };\n',
    'src/game/ChaseCamera.bindings.json': '{\n  "__FILE__:chasecamera.cpp": "0x0056b000"\n}\n',
    'src/game/targets.json': '[\n  {"source": "MenuUi.cpp", "bindings": "MenuUi.bindings.json"}\n]\n',
    'src/core/garage/Scooter.cpp': (
        '#include "garage/Scooter.h"\n#include "../../game/Shared.h"\nint bike;\n'),
    'src/core/garage/Scooter.h': '#include "ScooterCore.h"\nstruct Scooter : ScooterCore {};\n',
    'src/core/garage/ScooterCore.h': 'struct ScooterCore {};\n',
    'src/core/garage/Scooter.bindings.json': (
        '{\n  "??_C@_0FC@DCJC@Z?3?2home?2user?2motocross?9madness?92@": "0x0056d3ac",\n'
        '  "??_C@_0BF@ONAN@C?3?2temp?2TM_debug?4txt?$AA@": "0x00574c70"\n}\n'),   # a data path: no finding
    'src/core/garage/targets.json': (
        '[\n  {"source": "Scooter.cpp", "bindings": "Scooter.bindings.json"}\n]\n'),
    'src/core/Lap.cpp': '#include "garage/Scooter.h"\nint race;\n',
    'samples/menuui/targets.json': '[\n  {"source": "../../src/game/MenuUi.cpp"}\n]\n',
    'samples/menuui/Probe.cpp': '#include "MenuUi.h"\n// a probe of src/game/MenuUi.cpp\n',
    'config/calibration_cases.json': (
        '[\n'
        '  {"source": "src/game/MenuUi.cpp", "bindings": "src/game/MenuUi.bindings.json"}\n'
        ']\n'),
    'tools/emu_cases/menu_case.py': "SOURCE = 'src/game/MenuUi.cpp'\n",
    'tests/test_menuui.py': (
        "SOURCE = ROOT / 'src/game' / 'MenuUi.cpp'\n"
        "STEM = 'src/game/MenuUi' + '.cpp'\n"
        "UNITS = {'MenuUi': 1, 'ChaseCamera': 2, 'Scooter': 3}\n"
        "TAIL = b'/MenuUi.cpp'\n"
        "HEADER = '#include \"garage/Scooter.h\"\\n'\n"
        "LITERAL = 'garage/Scooter.h'\n"
        "VEHICLES = 'src/core/garage/' + 'Scooter' + '.cpp'\n"
        "PINS = ROOT / 'tests/fixtures/menu_objects.json'\n"),
    'tests/fixtures/menu_objects.json': '{"objects": {"src/game/MenuUi.cpp": {"sha256": "00"}}}\n',
    'docs/MENU.md': (
        '# Game UI\n'
        '\n'
        'Source: [MenuUi.cpp](../src/game/MenuUi.cpp); see game/MenuUi.cpp.\n'
        'MenuUi.cpp was renamed from UIMenu.cpp.\n'
        'Retail: D:\\aardvark\\VC\\krusty2\\menuui.cpp and D:\\aardvark\\VC\\krusty2\\Scooter.cpp.\n'
        'The camera is chasecamera.cpp in retail; the bike is garage/Scooter.cpp.\n'
        'Windows also opens src/game/chasecamera.cpp, not src/core/chasecamera.cpp; scooter.cpp is prose.\n'
        'Planned: src/core/MenuUi.cpp, src/core/Scooter.cpp.\n'),   # whole paths of no file: not ours
}

MENU = ('src/game/MenuUi.cpp', 'src/game/menuui.cpp')
CHASE = ('src/game/ChaseCamera.cpp', 'src/game/ChaseCam.cpp')
SCOOTER = ('src/core/garage/Scooter.cpp', 'src/core/Scooter.cpp')

# A sibling unit whose code joins MenuUi.cpp (--merge), and a second one for batches.
MERGE_FILES = {
    **FILES,
    'src/game/MenuUi.cpp': FILES['src/game/MenuUi.cpp'] + '// The parts came from MenuParts.cpp.\n',
    'src/game/MenuParts.cpp': '// MenuParts.cpp\n#include "MenuParts.h"\nint MenuParts::Count() { return 2; }\n',
    'src/game/MenuParts.h': 'class MenuParts { public: int Count(); };\n',
    'src/game/MenuParts.bindings.json': (
        '{\n  "__FILE__:menuparts.cpp": "0x0056a000",\n  "?Count@MenuParts@@QAEHXZ": "0x00401000"\n}\n'),
    'src/game/MenuBits.cpp': '// MenuBits.cpp\nint menuBits;\n',
    'src/game/targets.json': (
        '[\n  {"source": "MenuUi.cpp", "bindings": "MenuUi.bindings.json"},\n'
        '  {"source": "MenuParts.cpp", "bindings": "MenuParts.bindings.json"}\n]\n'),
    'tests/test_menuparts.py': (
        "SOURCES = (\n"
        "    'src/game/MenuUi.cpp',\n"
        "    'src/game/MenuParts.cpp',\n"
        ")\n"
        "CASE = {'source': 'src/game/MenuParts.cpp', 'bindings': 'src/game/MenuParts.bindings.json'}\n"
        "PROVIDERS = [('MenuParts', 0x401000)]\n"
        "PATHS = [ROOT / f'src/game/{owner}.cpp' for owner, _ in PROVIDERS]\n"
        "PIECES = ['src/game/MenuParts.cpp', 'src/game/MenuBits.cpp']\n"),
    'docs/MENU_PARTS.md': (
        'Source: [MenuParts.cpp](../src/game/MenuParts.cpp).\n'
        'MenuParts.cpp holds the parts of MenuUi.cpp.\n'
        'MenuParts.cpp and MenuBits.cpp were slices.\n'),
    'tests/pins.json': (
        '{\n  "pins": {\n    "obj:src/game/MenuUi.cpp": 1,\n    "obj:src/game/MenuParts.cpp": 2\n  }\n}\n'),
    'config/units.json': (
        '{"units": [\n  {"path": "src/game/MenuParts.cpp", "planned": "src/game/MenuParts.cpp"}\n]}\n'),
}
PARTS = ('src/game/MenuParts.cpp', 'src/game/MenuUi.cpp')
BITS = ('src/game/MenuBits.cpp', 'src/game/MenuUi.cpp')


def raw(path: str, files: dict = FILES) -> bytes:
    text = files[path]
    return (text if path in LF else text.replace('\n', '\r\n')).encode('latin-1')


def git(root: Path, *args: str) -> str:
    return subprocess.run(['git', *args], cwd=root, check=True, capture_output=True, text=True).stdout


def make_repo(td: str, files: dict = FILES) -> Path:
    root = Path(td)
    git(root, 'init', '-q')
    git(root, 'config', 'core.autocrlf', 'false')
    for path in files:
        (root / path).parent.mkdir(parents=True, exist_ok=True)
        (root / path).write_bytes(raw(path, files))
    git(root, 'add', '-A')
    return root


def run(*argv: str) -> tuple[int, str, str]:
    out, err = io.StringIO(), io.StringIO()
    with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
        code = move_unit.main(list(argv))
    return code, out.getvalue(), err.getvalue()


def changes(plan) -> set[tuple[str, str, str, str]]:
    return {(e.kind, e.path, e.old, e.new) for e in plan.edits}


@unittest.skipUnless(shutil.which('git'), 'git is needed for a synthetic repository')
class PlanTest(unittest.TestCase):
    """Dry runs over one synthetic repository (nothing is applied)."""

    @classmethod
    def setUpClass(cls):
        cls.td = tempfile.TemporaryDirectory()
        cls.root = make_repo(cls.td.name)

    @classmethod
    def tearDownClass(cls):
        cls.td.cleanup()

    def test_case_only_rename_rewrites_every_kind(self):
        plan = plan_moves(self.root, [MENU])
        self.assertEqual(plan.moves, {
            'src/game/MenuUi.cpp': 'src/game/menuui.cpp',
            'src/game/MenuUi.bindings.json': 'src/game/menuui.bindings.json'})
        self.assertEqual(changes(plan), {
            ('manifest', 'src/game/targets.json', 'MenuUi.cpp', 'menuui.cpp'),
            ('manifest', 'src/game/targets.json', 'MenuUi.bindings.json', 'menuui.bindings.json'),
            ('manifest', 'samples/menuui/targets.json', '../../src/game/MenuUi.cpp',
             '../../src/game/menuui.cpp'),
            ('doc-link', 'docs/MENU.md', '../src/game/MenuUi.cpp', '../src/game/menuui.cpp'),
            ('repo-path', 'config/calibration_cases.json', 'src/game/MenuUi.cpp', 'src/game/menuui.cpp'),
            ('repo-path', 'config/calibration_cases.json', 'src/game/MenuUi.bindings.json',
             'src/game/menuui.bindings.json'),
            ('repo-path', 'tools/emu_cases/menu_case.py', 'src/game/MenuUi.cpp',
             'src/game/menuui.cpp'),
            ('repo-path', 'tests/fixtures/menu_objects.json', 'src/game/MenuUi.cpp',
             'src/game/menuui.cpp'),
            ('repo-path', 'samples/menuui/Probe.cpp', 'src/game/MenuUi.cpp', 'src/game/menuui.cpp'),
            ('repo-stem', 'tests/test_menuui.py', 'src/game/MenuUi', 'src/game/menuui'),
            ('basename', 'src/game/MenuUi.cpp', 'MenuUi.cpp', 'menuui.cpp'),
            ('basename', 'tests/test_menuui.py', 'MenuUi.cpp', 'menuui.cpp'),
            ('basename', 'docs/MENU.md', 'MenuUi.cpp', 'menuui.cpp'),
            ('stem', 'tests/test_menuui.py', 'MenuUi', 'menuui'),
            ('path-suffix', 'docs/MENU.md', 'game/MenuUi.cpp', 'game/menuui.cpp'),
            ('path-suffix', 'tests/test_menuui.py', '/MenuUi.cpp', '/menuui.cpp'),
        })
        # the history line is reported, the retail D:\ path and the same-name header are not
        self.assertEqual([(f.path, f.line, f.kind) for f in plan.unclassified], [('docs/MENU.md', 4, 'basename')])
        self.assertEqual(plan.notes, ['link order unchanged for menuui.cpp (after Lap.cpp)'])
        self.assertEqual(plan.pins, ['tests/fixtures/menu_objects.json (tests/test_menuui.py)'])

    def test_rename_rekeys_file_literal_and_reports_class_stems(self):
        plan = plan_moves(self.root, [CHASE])
        self.assertEqual(sorted(plan.moves.values()), [
            'src/game/ChaseCam.bindings.json', 'src/game/ChaseCam.cpp'])
        self.assertEqual(changes(plan), {
            ('file-key', 'src/game/ChaseCamera.bindings.json', 'chasecamera.cpp', 'chasecam.cpp')})
        found = sorted((f.path, f.line, f.kind) for f in plan.unclassified)
        self.assertEqual(found, [('docs/MENU.md', 6, 'loose-case'),   # a bare name, but the name changes
                                 ('docs/MENU.md', 7, 'loose-case'),   # a path Windows resolves
                                 ('tests/test_menuui.py', 3, 'stem')])
        # ChaseCamera is a class too: only an explicit policy rewrites the literal
        everything = plan_moves(self.root, [CHASE], stem_literals='all', pins=False)
        self.assertIn(('stem', 'tests/test_menuui.py', 'ChaseCamera', 'ChaseCam'), changes(everything))
        nothing = plan_moves(self.root, [MENU], stem_literals='none', pins=False)
        self.assertNotIn('stem', {e.kind for e in nothing.edits})
        self.assertIn(('tests/test_menuui.py', 'stem'), {(f.path, f.kind) for f in nothing.unclassified})

    def test_folder_move_respells_includes_and_manifests(self):
        plan = plan_moves(self.root, [SCOOTER], pins=False)
        self.assertEqual(sorted(plan.moves.values()), [
            'src/core/Scooter.bindings.json', 'src/core/Scooter.cpp', 'src/core/Scooter.h'])
        self.assertEqual(changes(plan), {
            ('manifest', 'src/core/garage/targets.json', 'Scooter.cpp', '../Scooter.cpp'),
            ('manifest', 'src/core/garage/targets.json', 'Scooter.bindings.json',
             '../Scooter.bindings.json'),
            ('include', 'src/core/garage/Scooter.cpp', 'garage/Scooter.h', 'Scooter.h'),
            ('include', 'src/core/garage/Scooter.cpp', '../../game/Shared.h',
             '../game/Shared.h'),
            ('include', 'src/core/garage/Scooter.h', 'ScooterCore.h', 'garage/ScooterCore.h'),
            ('include', 'src/core/Lap.cpp', 'garage/Scooter.h', 'Scooter.h'),
            ('include', 'tests/test_menuui.py', 'garage/Scooter.h', 'Scooter.h'),   # in a #include string
            # a tail names the file from src/core/; the new spelling does too
            ('path-suffix', 'docs/MENU.md', 'garage/Scooter.cpp', 'Scooter.cpp'),
        })
        self.assertEqual(sum(e.path == 'tests/test_menuui.py' for e in plan.edits), 2)   # and the bare literal
        found = sorted((f.path, f.kind) for f in plan.unclassified)
        self.assertEqual(found, [
            ('src/core/garage/Scooter.bindings.json', 'path-literal'),   # ??_C@ of a build path
            ('tests/test_menuui.py', 'stem'), ('tests/test_menuui.py', 'stem'),  # paths built from 'Scooter'
        ])
        # a tail whose folder the new path leaves cannot keep its frame
        away = plan_moves(self.root, [(SCOOTER[0], 'samples/shed/Scooter.cpp')], pins=False)
        self.assertIn(('docs/MENU.md', 'path-tail'), {(f.path, f.kind) for f in away.unclassified})

    def test_whole_folder_rewrites_the_folder_prefix(self):
        folder = 'src/core/garage/'
        pairs = [(folder + 'Scooter.cpp', 'src/core/shed/Scooter.cpp'),
                 (folder + 'ScooterCore.h', 'src/core/shed/ScooterCore.h'),
                 (folder + 'targets.json', 'src/core/shed/targets.json')]
        plan = plan_moves(self.root, pairs, pins=False)
        self.assertEqual(len(plan.moves), 5)
        got = changes(plan)
        self.assertIn(('dir-prefix', 'tests/test_menuui.py', 'src/core/garage', 'src/core/shed'), got)
        self.assertIn(('include', 'src/core/Lap.cpp', 'garage/Scooter.h', 'shed/Scooter.h'), got)
        self.assertIn(('path-suffix', 'docs/MENU.md', 'garage/Scooter.cpp', 'shed/Scooter.cpp'), got)
        self.assertNotIn('manifest', {e.kind for e in plan.edits})   # the manifest moves with its sources
        self.assertNotIn('stem', {f.kind for f in plan.unclassified})   # 'Scooter' still builds the path

    def test_link_order_change_is_noted(self):
        plan = plan_moves(self.root, [('src/core/Lap.cpp', 'src/core/ALap.cpp')], pins=False)
        self.assertEqual(plan.notes, ['link order changes: ALap.cpp now links after nothing '
                                      '(was after ChaseCamera.cpp)'])

    def test_refusals(self):
        refused = {
            'destination exists': [('src/game/MenuUi.cpp', 'src/game/Other.cpp')],
            'not a tracked file': [('src/game/Missing.cpp', 'src/game/Found.cpp')],
            'did you mean src/game/MenuUi.cpp': [('src/game/menuui.cpp', 'src/x/y.cpp')],
            'both move to': [(MENU[0], 'src/game/Same.cpp'), (CHASE[0], 'src/game/Same.cpp')],
            'the suffix must stay the same': [('src/game/MenuUi.cpp', 'src/game/MenuUi.c')],
            'another build unit has the basename': [('src/core/Lap.cpp', 'src/core/garage/other.cpp')],
            'outside the repository': [('src/core/Lap.cpp', '../Lap.cpp')],
            'same': [('src/core/Lap.cpp', 'src/core/Lap.cpp')],
        }
        for message, pairs in refused.items():
            with self.subTest(message), self.assertRaisesRegex(MoveError, message):
                plan_moves(self.root, pairs, pins=False)
        code, out, err = run(*MENU[:1], 'src/game/Other.cpp', '--root', str(self.root))
        self.assertEqual((code, out), (2, ''))
        self.assertIn('refused: destination exists', err)

    def test_untracked_files_are_neither_moved_nor_scanned(self):
        extra = self.root / 'src/game/Scratch.cpp'
        extra.write_bytes(b'// src/game/MenuUi.cpp\n')
        try:
            with self.assertRaisesRegex(MoveError, 'not a tracked file'):
                plan_moves(self.root, [('src/game/Scratch.cpp', 'src/game/S.cpp')], pins=False)
            plan = plan_moves(self.root, [MENU], pins=False)
            self.assertNotIn('src/game/Scratch.cpp', plan.files_edited())
        finally:
            extra.unlink()

    def test_dry_run_and_refused_apply_change_nothing(self):
        before = {p: (self.root / p).read_bytes() for p in FILES}
        listed = git(self.root, 'ls-files')
        code, out, _ = run(*MENU, '--root', str(self.root))
        self.assertEqual(code, 0)
        self.assertIn('move_unit: 2 file(s) move, 16 edit(s) in 9 file(s), 1 unclassified', out)
        code, out, err = run(*MENU, '--apply', '--root', str(self.root))
        self.assertEqual(code, 1)
        self.assertIn('not applied: 1 unclassified', err)
        code, out, _ = run(*MENU, '--json', '--root', str(self.root))
        data = json.loads(out)
        self.assertEqual(data['edit_counts']['repo-path'], 5)
        self.assertEqual(len(data['unclassified']), 1)
        self.assertEqual({p: (self.root / p).read_bytes() for p in FILES}, before)
        self.assertEqual(git(self.root, 'ls-files'), listed)

    def test_batch_file_forms(self):
        with tempfile.TemporaryDirectory() as td:
            listed, mapped, bad = Path(td, 'a.json'), Path(td, 'b.json'), Path(td, 'c.json')
            listed.write_text(json.dumps([list(MENU)]))
            mapped.write_text(json.dumps(dict([MENU])))
            bad.write_text(json.dumps([MENU[0]]))
            self.assertEqual(move_unit.load_batch(listed), [MENU])
            self.assertEqual(move_unit.load_batch(mapped), [MENU])
            with self.assertRaises(MoveError):
                move_unit.load_batch(bad)


@unittest.skipUnless(shutil.which('git'), 'git is needed for a synthetic repository')
class ApplyTest(unittest.TestCase):
    """--apply in a fresh synthetic repository each time."""

    def setUp(self):
        self.td = tempfile.TemporaryDirectory()
        self.root = make_repo(self.td.name)

    def tearDown(self):
        self.td.cleanup()

    def test_case_only_rename_keeps_line_endings_byte_exact(self):
        code, out, err = run(*MENU, '--apply', '--allow-unclassified', '--root', str(self.root))
        self.assertEqual(code, 0, err)
        self.assertIn('applied 2 move(s), rewrote 9 file(s)', out)
        tracked = git(self.root, 'ls-files', 'src/game').split()
        self.assertIn('src/game/menuui.cpp', tracked)
        self.assertIn('src/game/menuui.bindings.json', tracked)
        self.assertNotIn('src/game/MenuUi.cpp', tracked)
        self.assertIn('menuui.cpp', {p.name for p in (self.root / 'src/game').iterdir()})
        self.assertEqual((self.root / 'src/game/menuui.cpp').read_bytes(),
                         raw('src/game/MenuUi.cpp').replace(b'// MenuUi.cpp', b'// menuui.cpp'))
        self.assertEqual((self.root / 'src/game/targets.json').read_bytes(),
                         b'[\r\n  {"source": "menuui.cpp", "bindings": "menuui.bindings.json"}\r\n]\r\n')
        self.assertEqual((self.root / 'docs/MENU.md').read_bytes(), raw('docs/MENU.md').replace(
            b'[MenuUi.cpp](../src/game/MenuUi.cpp); see game/MenuUi.cpp',
            b'[menuui.cpp](../src/game/menuui.cpp); see game/menuui.cpp'))
        test = (self.root / 'tests/test_menuui.py').read_bytes()
        self.assertNotIn(b'\r', test)
        self.assertIn(b"'src/game' / 'menuui.cpp'", test)
        self.assertIn(b"UNITS = {'menuui': 1, 'ChaseCamera': 2, 'Scooter': 3}", test)
        for path in FILES:
            new = path.replace('MenuUi.cpp', 'menuui.cpp').replace('MenuUi.bindings', 'menuui.bindings')
            data = (self.root / new).read_bytes()
            self.assertEqual(data.count(b'\r\n'), raw(path).count(b'\r\n'), path)
            self.assertEqual(data.count(b'\n'), raw(path).count(b'\n'), path)
        # the move is complete: planning it again finds nothing to do
        with self.assertRaisesRegex(MoveError, 'not a tracked file'):
            plan_moves(self.root, [MENU], pins=False)

    def test_folder_move_applies_and_resolves(self):
        code, out, err = run(*SCOOTER, '--apply', '--allow-unclassified', '--root', str(self.root))
        self.assertEqual(code, 0, err)
        self.assertEqual((self.root / 'src/core/Scooter.cpp').read_bytes(),
                         b'#include "Scooter.h"\r\n#include "../game/Shared.h"\r\nint bike;\r\n')
        self.assertEqual((self.root / 'src/core/Scooter.h').read_bytes(),
                         b'#include "garage/ScooterCore.h"\r\nstruct Scooter : ScooterCore {};\r\n')
        self.assertFalse((self.root / 'src/core/garage/Scooter.cpp').exists())
        manifest = json.loads((self.root / 'src/core/garage/targets.json').read_bytes())
        self.assertTrue((self.root / 'src/core/garage' / manifest[0]['source']).resolve().is_file())


@unittest.skipUnless(shutil.which('git'), 'git is needed for a synthetic repository')
class MergePlanTest(unittest.TestCase):
    """--merge dry runs: a unit whose code joins a sibling."""

    @classmethod
    def setUpClass(cls):
        cls.td = tempfile.TemporaryDirectory()
        cls.root = make_repo(cls.td.name, MERGE_FILES)

    @classmethod
    def tearDownClass(cls):
        cls.td.cleanup()

    def test_merge_rewrites_references_and_reports_duplicates(self):
        plan = plan_moves(self.root, [PARTS], merge=True, pins=False)
        merged = {'src/game/MenuParts.cpp': 'src/game/MenuUi.cpp',
                  'src/game/MenuParts.bindings.json': 'src/game/MenuUi.bindings.json'}
        self.assertEqual((plan.moves, plan.merged), (merged, merged))   # the header stays
        self.assertEqual(changes(plan), {
            ('manifest', 'src/game/targets.json', 'MenuParts.cpp', 'MenuUi.cpp'),
            ('manifest', 'src/game/targets.json', 'MenuParts.bindings.json', 'MenuUi.bindings.json'),
            ('repo-path', 'tests/test_menuparts.py', 'src/game/MenuParts.cpp', 'src/game/MenuUi.cpp'),
            ('repo-path', 'tests/test_menuparts.py', 'src/game/MenuParts.bindings.json',
             'src/game/MenuUi.bindings.json'),
            ('doc-link', 'docs/MENU_PARTS.md', '../src/game/MenuParts.cpp', '../src/game/MenuUi.cpp'),
            ('basename', 'docs/MENU_PARTS.md', 'MenuParts.cpp', 'MenuUi.cpp'),
        })
        # the case line and PIECES change; line 1 and 3 of the doc (one merged file each)
        self.assertEqual(sorted(e.line for e in plan.edits if e.path != 'src/game/targets.json'),
                         [1, 1, 3, 5, 5, 8])
        found = [(f.path, f.line, f.kind) for f in plan.unclassified]
        self.assertEqual(found, [
            ('docs/MENU_PARTS.md', 2, 'merge'),         # the line names MenuUi.cpp already
            ('src/game/MenuUi.cpp', 5, 'merge'),        # inside the target
            ('tests/pins.json', 4, 'merge'),            # the key exists already
            ('tests/test_menuparts.py', 3, 'merge'),    # the SOURCES tuple names it already
            ('tests/test_menuparts.py', 6, 'stem'),     # a class name that builds a path
        ])
        reasons = {(f.path, f.line): f.reason for f in plan.unclassified}
        self.assertIn('tuple holding it names MenuUi.cpp already', reasons['tests/test_menuparts.py', 3])
        self.assertIn('line 7 builds a unit path from a name: where a class name reaches it, '
                      'map the class to its unit', reasons['tests/test_menuparts.py', 6])
        self.assertIn('the key obj:src/game/MenuUi.cpp exists already', reasons['tests/pins.json', 4])
        # the generated unit list is left to its tool
        self.assertEqual(plan.notes, ['link order: MenuParts.cpp goes; its code links in MenuUi.cpp',
                                      'config/units.json is generated: run tools/unit_manifest.py --write '
                                      'after the merge'])
        self.assertNotIn('src/game/MenuParts.bindings.json', plan.files_edited())   # merged away, not scanned

    def test_two_merges_into_one_target(self):
        plan = plan_moves(self.root, [PARTS, BITS], merge=True, pins=False)
        self.assertEqual(sorted(plan.merged), ['src/game/MenuBits.cpp', 'src/game/MenuParts.bindings.json',
                                               'src/game/MenuParts.cpp'])
        merges = sorted((f.path, f.line) for f in plan.unclassified if f.kind == 'merge')
        self.assertEqual(merges, [('docs/MENU_PARTS.md', 2), ('docs/MENU_PARTS.md', 3), ('docs/MENU_PARTS.md', 3),
                                  ('src/game/MenuUi.cpp', 5), ('tests/pins.json', 4), ('tests/test_menuparts.py', 3),
                                  ('tests/test_menuparts.py', 8), ('tests/test_menuparts.py', 8)])
        code, out, _ = run(*PARTS, '--merge', '--root', str(self.root))
        self.assertEqual(code, 0)
        self.assertIn('move_unit: 2 file(s) move or merge (2 into existing files)', out)
        self.assertIn('src/game/MenuParts.cpp -> src/game/MenuUi.cpp  (merge)', out)

    def test_merge_refusals(self):
        refused = {
            'merge target src/game/Gone.cpp is not a tracked file': [('src/game/MenuParts.cpp', 'src/game/Gone.cpp')],
            'only a unit': [('src/game/MenuParts.h', 'src/game/MenuUi.h')],
        }
        for message, pairs in refused.items():
            with self.subTest(message), self.assertRaisesRegex(MoveError, message):
                plan_moves(self.root, pairs, merge=True, pins=False)
        with self.assertRaisesRegex(MoveError, 'destination exists'):
            plan_moves(self.root, [PARTS], pins=False)   # a merge needs --merge


@unittest.skipUnless(shutil.which('git'), 'git is needed for a synthetic repository')
class MergeApplyTest(unittest.TestCase):
    """--merge --apply in a fresh synthetic repository."""

    def setUp(self):
        self.td = tempfile.TemporaryDirectory()
        self.root = make_repo(self.td.name, MERGE_FILES)

    def tearDown(self):
        self.td.cleanup()

    def test_merge_applies_once_the_code_has_moved(self):
        before = {p: (self.root / p).read_bytes() for p in MERGE_FILES}
        code, out, err = run(*PARTS, '--merge', '--apply', '--allow-unclassified', '--root', str(self.root))
        self.assertEqual(code, 2)
        self.assertIn('src/game/MenuParts.cpp still holds code (int MenuParts::Count() { return 2; })', err)
        self.assertEqual({p: (self.root / p).read_bytes() for p in MERGE_FILES}, before)
        # the definition has gone to MenuUi.cpp: only a comment and the include are left
        (self.root / PARTS[0]).write_bytes(b'// MenuParts.cpp\r\n#include "MenuParts.h"\r\n')
        code, out, err = run(*PARTS, '--merge', '--apply', '--allow-unclassified', '--root', str(self.root))
        self.assertEqual(code, 0, err)
        self.assertIn('applied 0 move(s) and 2 merge(s), rewrote 4 file(s)', out)
        tracked = git(self.root, 'ls-files', 'src/game').split()
        self.assertNotIn('src/game/MenuParts.cpp', tracked)
        self.assertNotIn('src/game/MenuParts.bindings.json', tracked)
        self.assertIn('src/game/MenuParts.h', tracked)
        self.assertFalse((self.root / PARTS[0]).exists())
        # the target's lines stay; MenuParts.cpp's __FILE__ key goes (the target has one)
        self.assertEqual((self.root / 'src/game/MenuUi.bindings.json').read_bytes(),
                         b'{\r\n  "__FILE__:menuui.cpp": "0x0056a000",\r\n'
                         b'  "?Count@MenuParts@@QAEHXZ": "0x00401000"\r\n}\r\n')
        self.assertEqual((self.root / 'src/game/targets.json').read_bytes(),
                         raw('src/game/targets.json', MERGE_FILES).replace(b'"MenuParts.', b'"MenuUi.'))
        test = (self.root / 'tests/test_menuparts.py').read_bytes()
        self.assertIn(b"    'src/game/MenuParts.cpp',\r\n", test)   # reported, left alone
        self.assertIn(b"CASE = {'source': 'src/game/MenuUi.cpp', 'bindings': 'src/game/MenuUi.bindings.json'}",
                      test)
        for path in ('src/game/MenuUi.cpp', 'tests/pins.json', 'config/units.json'):
            self.assertEqual((self.root / path).read_bytes(), raw(path, MERGE_FILES), path)

    def test_a_union_that_adds_nothing_leaves_the_target_alone(self):
        (self.root / PARTS[0]).write_bytes(b'// MenuParts.cpp\r\n')
        (self.root / 'src/game/MenuParts.bindings.json').write_bytes(b'{"__FILE__:menuparts.cpp": "0x0056a000"}')
        code, out, err = run(*PARTS, '--merge', '--apply', '--allow-unclassified', '--root', str(self.root))
        self.assertEqual(code, 0, err)
        self.assertIn('applied 0 move(s) and 2 merge(s), rewrote 3 file(s)', out)
        self.assertEqual((self.root / 'src/game/MenuUi.bindings.json').read_bytes(),
                         raw('src/game/MenuUi.bindings.json', MERGE_FILES))
        self.assertFalse((self.root / 'src/game/MenuParts.bindings.json').exists())


class UnionBindingsTest(unittest.TestCase):
    def test_union_appends_and_refuses_conflicts(self):
        target = '{\r\n  "__FILE__:menuui.cpp": "0x0056a000",\r\n  "a": "0x1"\r\n}\r\n'
        self.assertEqual(
            move_unit.union_bindings(target, '{"a": "0x00000001", "b": "0x2", "__FILE__:x.cpp": "0x5"}', 'MenuUi.cpp'),
            '{\r\n  "__FILE__:menuui.cpp": "0x0056a000",\r\n  "a": "0x1",\r\n  "b": "0x2"\r\n}\r\n')
        self.assertEqual(move_unit.union_bindings(target, '{"a": "0x1"}', 'MenuUi.cpp'), target)
        with self.assertRaisesRegex(MoveError, 'a is bound to 0x1 in the target and to 0x3'):
            move_unit.union_bindings(target, '{"a": "0x3"}', 'MenuUi.cpp')
        # a target without a __FILE__ key takes the merged one under its own name
        self.assertEqual(move_unit.union_bindings('{}\n', '{"__FILE__:x.cpp": "0x5"}', 'MenuUi.cpp'),
                         '{\n  "__FILE__:menuui.cpp": "0x5"\n}\n')

    def test_leftover_code_ignores_comments_and_preprocessor_lines(self):
        self.assertEqual(move_unit.leftover_code('// a\r\n/* b\r\n c */\r\n#include "x.h"\r\n#define M(a) \\\r\n  (a)\r\n'),
                         '')
        self.assertEqual(move_unit.leftover_code('// a\nint x;\n'), 'int x;')


if __name__ == '__main__':
    unittest.main()
