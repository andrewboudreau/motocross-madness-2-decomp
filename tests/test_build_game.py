from pathlib import Path
import subprocess
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

import struct

from tools.build_game import (ROOT, UNIT_FOLDER, check_source_dir, compile_flags,
                             compile_source, header_hashes, link_game, through_source_dir,
                             named_imports, response_file, run_command, source_files,
                             undecorate_imports, valid_object)


class GameBuildTests(unittest.TestCase):
    def test_source_dir_renames_only_the_units_and_keeps_retails_spelling(self):
        folder = Path('retail/krusty2')
        self.assertEqual(through_source_dir(UNIT_FOLDER, folder), folder)
        self.assertEqual(through_source_dir(UNIT_FOLDER / 'Net.cpp', folder), folder / 'Net.cpp')
        self.assertEqual(through_source_dir(UNIT_FOLDER / 'D3DIMSoulTree.cpp', folder).name,
                         'D3DIMSoulTree.CPP')
        self.assertEqual(through_source_dir(ROOT / 'src/sdk', folder), ROOT / 'src/sdk')
        self.assertEqual(through_source_dir(UNIT_FOLDER / 'Net.cpp', None), UNIT_FOLDER / 'Net.cpp')

    def test_source_dir_must_be_the_unit_folder_itself(self):
        check_source_dir(UNIT_FOLDER)
        with tempfile.TemporaryDirectory() as tmp:
            for wrong in (Path(tmp), Path(tmp) / 'missing'):
                with self.assertRaises(ValueError):
                    check_source_dir(wrong)

    def test_source_dir_compiles_as_named(self):
        for folder in (None, Path('retail/krusty2')):
            with tempfile.TemporaryDirectory() as tmp, \
                    patch('tools.build_game.run_command', return_value={'returncode': 1}) as run:
                compile_source(UNIT_FOLDER / 'Net.cpp', Path(tmp), Path('vc6'), [UNIT_FOLDER],
                               'vc6_o2_mt', {}, (), folder)
            command = run.call_args[0][0]
            self.assertEqual('--as-named' in command, folder is not None)
            self.assertEqual(command[2], str((folder or UNIT_FOLDER) / 'Net.cpp'))
            self.assertEqual(command[command.index('--include') + 1], str(folder or UNIT_FOLDER))

    def test_header_inventory_covers_candidate_helpers_and_detects_changes(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            names = ('src/shared.h', 'samples/camera/Support.h',
                     'samples/shared/Math.inl', 'samples/shared/Types.HPP')
            for name in (*names, 'samples/probe.cpp', 'work/private.h'):
                path = root / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text('first')
            before = header_hashes(root)
            self.assertEqual(set(before), set(names))
            helper = 'samples/camera/Support.h'
            (root / helper).write_text('changed')
            after = header_hashes(root)
            self.assertNotEqual(before.pop(helper), after.pop(helper))
            self.assertEqual(before, after)

    def test_data_only_providers_are_valid_but_empty_and_wrong_machine_objects_are_not(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / 'globals.obj'
            path.write_bytes(b'object validated by COFF parser')
            data = SimpleNamespace(machine=0x14c, symbols=[], sections=[
                SimpleNamespace(raw_size=16, characteristics=0x40)])
            with patch('tools.build_game.CoffObject', return_value=data):
                self.assertTrue(valid_object(path))
                data.machine = 0x8664
                self.assertFalse(valid_object(path))
                data.machine = 0x14c
                data.sections = []
                self.assertFalse(valid_object(path))
                data.symbols = [SimpleNamespace(storage_class=2, section_number=0, value=4)]
                self.assertTrue(valid_object(path))

    def test_source_discovery_includes_both_trees_and_preserves_duplicate_basenames(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            for name in ('src/reconstructed/Bike.cpp', 'src/krusty2/Bike.cpp',
                         'src/krusty2/Main.cpp', 'samples/probe.cpp'):
                path = root / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text('')
            sources = source_files(root, {'source_roots': ['src']})
            self.assertEqual([p.relative_to(root).as_posix() for p in sources], [
                'src/krusty2/Bike.cpp', 'src/reconstructed/Bike.cpp',
                'src/krusty2/Main.cpp'])

    def test_included_sources_compile_only_inside_their_owner(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / 'src/a').mkdir(parents=True)
            (root / 'src/b').mkdir(parents=True)
            (root / 'src/a/Body.cpp').write_text('void f() {}\n')
            (root / 'src/b/Owner.cpp').write_text('#include "../a/Body.cpp"\n')
            (root / 'src/b/Other.cpp').write_text('')
            fragment = {'path': 'src/a/Body.cpp', 'included_by': 'src/b/Owner.cpp', 'reason': 'test'}
            spec = {'source_roots': ['src'], 'included_sources': [fragment]}
            self.assertEqual([p.relative_to(root).as_posix() for p in source_files(root, spec)],
                             ['src/b/Other.cpp', 'src/b/Owner.cpp'])
            fragment['included_by'] = 'src/b/Other.cpp'
            with self.assertRaisesRegex(ValueError, 'does not #include'):
                source_files(root, spec)
            fragment['included_by'] = 'src/b/Missing.cpp'
            with self.assertRaisesRegex(ValueError, 'two compiled sources'):
                source_files(root, spec)
            fragment['included_by'] = 'src/b/Owner.cpp'
            fragment['reason'] = ''
            with self.assertRaisesRegex(ValueError, 'lacks a reason'):
                source_files(root, spec)
            # A quoted include also resolves through the configured include paths.
            fragment['reason'] = 'test'
            (root / 'src/b/Owner.cpp').write_text('#include "a/Body.cpp"\n')
            with self.assertRaisesRegex(ValueError, 'does not #include'):
                source_files(root, spec)
            spec['includes'] = ['src']
            self.assertEqual([p.relative_to(root).as_posix() for p in source_files(root, spec)],
                             ['src/b/Other.cpp', 'src/b/Owner.cpp'])

    def test_missing_sources_fail(self):
        with tempfile.TemporaryDirectory() as tmp:
            with self.assertRaisesRegex(ValueError, r'no C\+\+ sources'):
                source_files(Path(tmp), {'source_roots': ['missing']})

    def test_only_explicit_reviewed_candidates_are_added(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / 'samples').mkdir()
            (root / 'samples/approved.cpp').write_text('')
            (root / 'samples/unreviewed.cpp').write_text('')
            candidate = {'path': 'samples/approved.cpp', 'status': 'reviewed-nonexact',
                         'reason': 'Complete implementation with different allocation',
                         'evidence': 'docs/review.md'}
            spec = {'source_roots': [], 'candidate_sources': [candidate]}
            self.assertEqual(source_files(root, spec), [root / candidate['path']])
            candidate['extra_flags'] = ['/QIfist']
            self.assertEqual(source_files(root, spec), [root / candidate['path']])
            candidate['extra_flags'] = ['/QIfist', '/Op']
            self.assertEqual(source_files(root, spec), [root / candidate['path']])
            candidate['extra_flags'] = ['/QIfist', '/Op', '/Oy-']
            self.assertEqual(source_files(root, spec), [root / candidate['path']])
            # /Oy- stands for the frame of the inline fistp helper: never alone,
            # never repeated.
            for flags in ('/QIfist', ['/FIreplacement.h'], ['/Od'], [None], ['/Oy-'],
                          ['/Op', '/Oy-'], ['/QIfist', '/QIfist'], ['/QIfist', '/Oy'],
                          ['/QIfist', '/Oy-', '/Oy-']):
                candidate['extra_flags'] = flags
                with self.assertRaisesRegex(ValueError, 'compiler flags'):
                    source_files(root, spec)
            candidate.pop('extra_flags')
            candidate['status'] = 'partial'
            with self.assertRaisesRegex(ValueError, 'review evidence'):
                source_files(root, spec)
            candidate['path'] = 'samples/missing.cpp'
            with self.assertRaisesRegex(ValueError, 'existing samples'):
                source_files(root, spec)
            candidate['path'] = '../outside.cpp'
            with self.assertRaisesRegex(ValueError, 'escapes repository'):
                source_files(root, spec)

    def test_bringup_flags_name_reviewed_bringup_units_only(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            for name in ('src/bringup/Unit.cpp', 'src/krusty2/Canon.cpp', 'samples/s.cpp'):
                (root / name).parent.mkdir(parents=True, exist_ok=True)
                (root / name).write_text('')
            entry = {'path': 'src/bringup/Unit.cpp', 'extra_flags': ['/QIfist'],
                     'reason': 'every float-to-int conversion is a fistp site'}
            candidate = {'path': 'samples/s.cpp', 'status': 'reviewed-nonexact', 'reason': 'r',
                         'evidence': 'e', 'extra_flags': ['/QIfist']}
            spec = {'source_roots': ['src'], 'candidate_sources': [candidate],
                    'bringup_flags': [entry]}
            self.assertEqual(compile_flags(root, spec),
                             {(root / 'samples/s.cpp').resolve(): ('/QIfist',),
                              (root / 'src/bringup/Unit.cpp').resolve(): ('/QIfist',)})
            self.assertEqual(compile_flags(root, {'candidate_sources': []}), {})
            entry['extra_flags'] = ['/QIfist', '/Oy-']
            self.assertEqual(compile_flags(root, spec)[(root / 'src/bringup/Unit.cpp').resolve()],
                             ('/QIfist', '/Oy-'))
            for flags in ('/QIfist', [], ['/Oy-'], None, ['/QIfist', '/Op'],
                          ['/QIfist', '/Oy-', '/Oy-'], ['/Oy-', '/Oy-']):
                entry['extra_flags'] = flags
                with self.assertRaisesRegex(ValueError, 'compiler flags'):
                    compile_flags(root, spec)
            entry['extra_flags'] = ['/QIfist']
            entry['reason'] = ''
            with self.assertRaisesRegex(ValueError, 'reason'):
                compile_flags(root, spec)
            entry['reason'] = 'r'
            for path in ('src/krusty2/Canon.cpp', 'samples/s.cpp', 'src/bringup/Missing.cpp'):
                entry['path'] = path
                with self.assertRaisesRegex(ValueError, 'existing src/bringup'):
                    compile_flags(root, spec)
            entry['path'] = '../outside.cpp'
            with self.assertRaisesRegex(ValueError, 'escapes repository'):
                compile_flags(root, spec)
            entry['path'] = 'src/bringup/Unit.cpp'
            spec['bringup_flags'] = [entry, dict(entry)]
            with self.assertRaisesRegex(ValueError, 'twice'):
                compile_flags(root, spec)

    def test_candidate_flags_reach_only_the_selected_compilation_and_report(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            source = root / 'candidate.cpp'
            source.write_text('void candidate() {}')
            def recorded(command, cwd, env, log):
                return {'command': command, 'returncode': 0, 'log': str(log)}
            with patch('tools.build_game.ROOT', root), \
                 patch('tools.build_game.run_command', side_effect=recorded), \
                 patch('tools.build_game.valid_object', return_value=True):
                selected = compile_source(source, root / 'build', root, [], 'vc6_o2_mt', {}, ('/QIfist',))
                ordinary = compile_source(source, root / 'build', root, [], 'vc6_o2_mt', {})
            self.assertTrue(selected['compiled'] and ordinary['compiled'])
            self.assertEqual(selected['command'][-2:], ['--extra', '/QIfist'])
            self.assertNotIn('--extra', ordinary['command'])
            self.assertEqual(selected['source_sha256'], ordinary['source_sha256'])

    def test_failed_link_does_not_accept_existing_executable(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / 'mcm2.exe').write_bytes(b'stale output')
            with patch('tools.build_game.find_vc6_bin', return_value=root), \
                 patch('tools.build_game.find_child_ci', return_value=root / 'link.exe'), \
                 patch('tools.build_game.executable_command', return_value=['link.exe']), \
                 patch('tools.build_game.windows_path', side_effect=lambda p, r: str(p)), \
                 patch('tools.build_game.run_command', return_value={'returncode': 1120}):
                result = link_game(root, [], [], root, 'windows', {})
            self.assertFalse(result['linked'])
            self.assertIsNone(result['executable'])
            response = (root / 'link.rsp').read_text()
            self.assertIn('/SUBSYSTEM:WINDOWS', response)
            self.assertNotIn('/FORCE', response)
            self.assertNotIn('/ENTRY', response)

    def test_response_file_quotes_paths_and_rejects_argument_injection(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / 'link.rsp'
            response_file(path, ['path with spaces/Main.obj', '/SUBSYSTEM:WINDOWS'])
            self.assertEqual(path.read_text(),
                             '"path with spaces/Main.obj"\n"/SUBSYSTEM:WINDOWS"\n')
            with self.assertRaises(ValueError):
                response_file(path, ['input.obj\n/FORCE'])

    def test_process_failures_keep_diagnostics(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            failure = subprocess.CompletedProcess([], 2, 'source.cpp\n', 'error C2001\n')
            with patch('tools.build_game.subprocess.run', return_value=failure):
                result = run_command(['cl'], root, {}, root / 'compile.log')
            self.assertEqual(result['returncode'], 2)
            self.assertIn('error C2001', (root / 'compile.log').read_text())
            with patch('tools.build_game.subprocess.run', side_effect=OSError('cannot start')):
                result = run_command(['cl'], root, {}, root / 'start.log')
            self.assertEqual(result['returncode'], -1)
            self.assertIn('cannot start', (root / 'start.log').read_text())

    def test_named_imports_become_undecorated_names_keeping_the_hint(self):
        def member(symbol: bytes, hint: int) -> bytes:
            # IMPORT_OBJECT_HEADER as VC6 LIB writes it: code, import by ordinal.
            names = symbol + b'\0DINPUT.dll\0'
            body = struct.pack('<HHHHIIHH', 0, 0xffff, 0, 0x14c, 0, len(names), hint, 0) + names
            header = b'DINPUT.dll/     ' + b' ' * 32 + str(len(body)).ljust(10).encode() + b'`\n'
            return header + body + b'\n' * (len(body) & 1)

        with tempfile.TemporaryDirectory() as tmp:
            definition = Path(tmp) / 'dinput.def'
            definition.write_text('LIBRARY DINPUT.dll\n; a comment @9\nEXPORTS\n'
                                  '    DirectInputCreateEx@20 @1\n    Other@4 @7 NONAME\n')
            library = Path(tmp) / 'dinput.lib'
            library.write_bytes(b'!<arch>\n' + member(b'_DirectInputCreateEx@20', 1)
                                + member(b'_Other@4', 7))
            names = named_imports(definition)
            self.assertEqual(names, {'DirectInputCreateEx@20'})
            self.assertEqual(undecorate_imports(library, names), 1)
            data = library.read_bytes()
        first, second = 8 + 60, data.index(b'_Other@4') - 20
        self.assertEqual(struct.unpack_from('<HH', data, first + 16), (1, 3 << 2))
        self.assertEqual(struct.unpack_from('<HH', data, second + 16), (7, 0))


if __name__ == '__main__':
    unittest.main()
