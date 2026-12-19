"""Race state, events and overlay callers joined to their providers.

Retail facts and native checks, one section per join; a section's name is
the item suffix of its pins (tests/pins.json):
- chat_overlay: Check the race's chat pointer against retail calls and real COFF providers.
- nextbike: Canonical race iterator connections preserve full callers and pointer ABI.
- race_control: Existing race-control providers, complete callers, and primary-pointer routes.
- race_detail: Race-view detail calls preserve full objects and execute the actual model route.
- race_event: Race clocks and sound-option messages use existing event providers.
- race_state: Race receiver connections, complete bodies, and native received-state providers.
- race_tree: Race switches call the complete canonical named-descendant providers.
"""
from __future__ import annotations
import os
import struct
import subprocess
import sys
import tempfile
import unittest
import hashlib
import json
from pathlib import Path
from mcm2tool.coff import CoffObject
from mcm2tool.pe import PEImage
from mcm2tool.toolchain import sha256_file, find_child_ci, find_vc6_bin, infer_vc98_root
from unittest.mock import patch
from mcm2tool.pin_registry import check_pin, key as pin_key, near_miss
from mcm2tool.resolved_match import match_object
from tools.match import compare
from tools.run_calibration import (CASES as NEXTBIKE_CASES, CASES as RACE_CONTROL_CASES,
    CASES as RACE_DETAIL_CASES, CASES as RACE_EVENT_CASES, CASES as RACE_STATE_CASES)
from tools.unit_source import function_definition
from mcm2tool.rtti import parse_rtti
from tools.build_game import ROOT as TOOL_ROOT
from object_views import function_text, whole_object, extract
from collections import Counter
from types import SimpleNamespace
from test_vehicle_connections import cases as physics_cases, fingerprint as physics_fingerprint
from test_scene_connections import PARTIAL as previous_partials


# --- chat_overlay: Check the race's chat pointer against retail calls and real COFF providers.
ROOT = Path(__file__).resolve().parents[1]
EXE = Path(os.environ.get('MCM2_EXE', ROOT / 'work/game/mcm2.exe'))


@unittest.skipUnless(os.environ.get('VC6_ROOT') and EXE.is_file(),
                     'requires VC6_ROOT and the private retail EXE')
class ChatOverlayConnectionTests(unittest.TestCase):
    def test_race_pointer_layout_and_chat_providers(self):
        self.assertEqual(sha256_file(EXE),
                         '31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874')
        retail = PEImage(EXE)
        for call, target in ((0x41f5b1, 0x51da30), (0x41f675, 0x51dce0),
                             (0x41f731, 0x51dd10), (0x41e135, 0x51dd40),
                             (0x420440, 0x51dd70),
                             (0x4e090a, 0x51cda0)):
            with self.subTest(call=hex(call)):
                instruction = retail.bytes_at_va(call, 5)
                self.assertEqual(instruction[0], 0xe8)
                self.assertEqual(call + 5 + struct.unpack('<i', instruction[1:])[0], target)
        # Constructor installs ChatOverlay's primary vtable. The event allocates
        # 0x3e0 bytes; the race reads this pointer at +0x19c and writes +0x3dc.
        self.assertEqual(retail.bytes_at_va(0x51cdfc, 6), bytes.fromhex('c70654885500'))
        self.assertEqual(retail.bytes_at_va(0x4e08e4, 5), bytes.fromhex('68e0030000'))
        self.assertEqual(retail.bytes_at_va(0x41f59d, 6), bytes.fromhex('8b8e9c010000'))
        self.assertEqual(retail.bytes_at_va(0x41f658, 6), bytes.fromhex('8999dc030000'))

        with tempfile.TemporaryDirectory(prefix='mcm2-chat-connections-') as directory:
            directory = Path(directory)
            fixture = directory / 'layout.cpp'
            fixture.write_text('''#include "BikeRace.h"
#include "TrackOverlay.h"
#include <stddef.h>
typedef char ChatSize[(sizeof(ChatOverlay) == 0x3e0) ? 1 : -1];
typedef char TypingOffset[(offsetof(ChatOverlay, typingEnabled) == 0x3dc) ? 1 : -1];
typedef char RaceChatOffset[(offsetof(BikeRace, chatOverlay) == 0x19c) ? 1 : -1];
ChatOverlay* RaceChat(BikeRace* race) { return race->chatOverlay; }
''')
            objects = {}
            for name, source in (
                    ('layout', fixture),
                    ('race', ROOT / 'src/krusty2/bikerace.cpp'),
                    ('overlay', ROOT / 'src/krusty2/TrackOverlay.cpp')):
                output = directory / (name + '.obj')
                result = subprocess.run([
                    sys.executable, str(ROOT / 'tools/compile.py'), str(source),
                    '-o', str(output), '--vc6-root', os.environ['VC6_ROOT'],
                    '--profile', 'vc6_o2_mt',
                    '--include', str(ROOT / 'src/krusty2'),
                ], cwd=ROOT, capture_output=True, text=True, encoding='latin-1',
                    env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                objects[name] = CoffObject(output)
            race = objects['race']
            imports = {race.symbol_by_index[r.symbol_index].name for r in race.relocations
                       if race.symbol_by_index[r.symbol_index].section_number == 0}
            providers = {s.name for s in objects['overlay'].symbols
                         if s.storage_class == 2 and s.section_number > 0}
            methods = {
                '?HandleChatKey@ChatOverlay@@QAEHHPAH@Z',
                '?HandleChatInput@ChatOverlay@@QAEHPAUControlEvent@@PAUInputButtonState@@PAH@Z',
                '?ShowInputLine@ChatOverlay@@QAEXXZ',
                '?HideInputLine@ChatOverlay@@QAEXXZ',
                '?AddMessage@ChatOverlay@@QAEXPBDHH@Z',
            }
            self.assertTrue(methods <= imports)
            self.assertTrue(methods <= providers)
            self.assertFalse(any('UnknownBikeRaceOverlay19c' in s.name for s in race.symbols))


# --- nextbike: Canonical race iterator connections preserve full callers and pointer ABI.
SYMBOL = '?NextBike@BikeRace@@QAEPAVKrustyBike@@PAH@Z'
SOURCES = (
    'src/krusty2/EventManager.cpp', 'src/krusty2/MPFollow.cpp',
    'src/krusty2/racesnd.cpp', 'src/krusty2/RaceStatus.cpp',
    'src/krusty2/TrackOverlay.cpp', 'src/krusty2/Krusty3DObjects.cpp',
    'src/krusty2/KrustyBike.cpp', 'src/krusty2/bikerace.cpp',
)
# Complete resolved candidates captured before connecting the calls, pinned in
# tests/pins.json as resolved:SOURCE:0xVA. These preserve partial functions; they do
# not assert retail byte identity. The picker (0x004a9d20) left this list when it
# matched and moved into MPFollow.cpp; its calibration case now checks it strictly
# (docs/FOLLOWRACER.md). All other rows retain their prior hashes.
PARTIAL = [
    ('src/krusty2/MPFollow.cpp', '?SetFollowedRacer@TrackGameViewOwner@@QAEXPAVKrustyBike@@0H@Z', 4890240, 272),
    ('src/krusty2/KrustyBike.cpp', 'IsSpeedGainBelowLimit@KrustyBike', 4790688, 229),
    ('src/krusty2/KrustyBike.cpp', 'FindPlacement@KrustyBike', 4791568, 1296),
    ('src/krusty2/KrustyBike.cpp', 'SendStateDelta@KrustyBike', 4795088, 2315),
    ('src/krusty2/KrustyBike.cpp', 'InterpolateNetworkState@KrustyBike', 4798048, 8545),
    ('src/krusty2/KrustyBike.cpp', 'UpdateRiderPose@KrustyBike', 4779680, 2920),
]


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires native VC6 and the private retail image')
class NextBikeConnectionsTests(unittest.TestCase):
    def test_real_callers_provider_layout_and_iterator(self):
        retail_path = Path(os.environ['MCM2_EXE'])
        expected = json.loads((ROOT / 'config/private_bundle_expected.json').read_text())
        self.assertEqual(hashlib.sha256(retail_path.read_bytes()).hexdigest(), expected['mcm2_sha256'])
        retail = PEImage(retail_path)
        # Retail primary COL and every base PMD prove this boundary has no
        # adjustment. This says nothing about returned racers' virtual bases.
        col = struct.unpack('<5I', retail.bytes_at_va(0x55ac68, 20))
        self.assertEqual(col, (0, 0, 0, 0x567ab0, 0x55ac58))
        _, _, count, array = struct.unpack('<4I', retail.bytes_at_va(col[4], 16))
        self.assertEqual(count, 4)
        names = []
        for pointer in struct.unpack('<4I', retail.bytes_at_va(array, 16)):
            descriptor, _, mdisp, pdisp, vdisp, _ = struct.unpack('<2I3iI', retail.bytes_at_va(pointer, 24))
            self.assertEqual((mdisp, pdisp, vdisp), (0, -1, 0))
            names.append(retail.bytes_at_va(descriptor + 8, 40).split(b'\0')[0])
        self.assertEqual(names, [b'.?AVBikeRace@@', b'.?AVGraphicsTest@@', b'.?AVGameObject@@', b'.?AVBaseObject@@'])
        # A returned KrustyBike primary pointer must not be adjusted to either
        # its secondary character subobject or its virtual GameObject base.
        for locator, offset in ((0x55d078, 0), (0x55d008, 0x21c), (0x55cff0, 0x160c)):
            fields = struct.unpack('<5I', retail.bytes_at_va(locator, 20))
            self.assertEqual((fields[1], fields[3]), (offset, 0x56d0a8))

        with tempfile.TemporaryDirectory(prefix='mcm2-nextbike-') as directory:
            output = Path(directory)
            # Extract the unchanged function, then independently prove both
            # this execution object and the full production TU against retail.
            text = (ROOT / SOURCES[-1]).read_text()
            extracted = output / 'iterator.cpp'
            extracted.write_text('#include "BikeRaceCore.h"\n#include "TrackGame.h"\n#include "RaceMode.h"\n'
                                 + function_definition(text, 'BikeRace::NextBike') + '\n')
            # Separate headers intentionally keep the partial views separate;
            # matching selected offsets does not assert complete type identity.
            layouts = []
            for name, header, assertions in (
                ('event', 'KrustyBikeCore.h"\n#include "BikeRaceCore.h','offsetof(BikeRace, localRacer) == 0x38 && offsetof(KrustyBike, position) == 0xc && offsetof(KrustyBike, race) == 0x740'),
                ('visual', 'Krusty3DObjects.h', 'offsetof(VisualCue, cueView) == 0xa8 && offsetof(VisualCue, cueRacers) == 0xcc'),
                ('bike', 'KrustyBike.h', 'offsetof(KrustyBike, race) == 0x740 && sizeof(KrustyBike) == 0x1638'),
                ('canonical', 'BikeRace.h', 'offsetof(BikeRace, replayTime) == 0x1b8 && offsetof(BikeRace, localRacer) == 0x38'),
            ):
                layout = output / (name + '_layout.cpp')
                layout.write_text(f'#include "{header}"\n#include <stddef.h>\ntypedef char Layout[({assertions}) ? 1 : -1];\n')
                layouts.append(str(layout))
            sources = tuple(dict.fromkeys((*SOURCES, *(row[0] for row in PARTIAL)))) + (
                       'tests/fixtures/nextbike_iterator.cpp', str(extracted), *layouts)
            objects = {}
            paths = {}
            for source in sources:
                path = output / (Path(source).stem + '.obj')
                result = subprocess.run([
                    sys.executable, str(ROOT / 'tools/compile.py'), str(ROOT / source),
                    '-o', str(path), '--vc6-root', os.environ['VC6_ROOT'],
                    '--profile', 'vc6_o2_mt', '--include', str(ROOT / 'src/krusty2'),
                ], cwd=ROOT, capture_output=True, text=True, encoding='latin-1',
                    env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                objects[source] = CoffObject(path)
                paths[source] = path
            bindings_path = ROOT / 'src/krusty2/bikerace.bindings.json'
            for source in (SOURCES[-1], str(extracted)):
                obj = objects[source]
                entry = obj.find_symbol(SYMBOL)
                self.assertEqual((entry.function_size, entry.extent_source), (162, 'coff_function_aux'))
                self.assertTrue(compare(retail, obj, SYMBOL, 0x4204e0, 162, bindings_path)['strict_exact'])
                _, extent, relocations = obj.symbol_extent(entry)
                self.assertEqual(extent, 162)
                self.assertEqual({obj.symbol_by_index[r.symbol_index].name for r in relocations},
                                 {'?LpGame@@3PAVTrackGame@@A'})

            retired = {
                '?NextBike@KbRace@@QAEPAVKrustyBike@@PAH@Z',
                '?NextBike@EventBikeRaceView@@QAEPAVKrustyBike@@PAH@Z',
                '?NextBike@StatsBikeRaceView@@QAEPAVKrustyBike@@PAH@Z',
                '?NextBike@VisualCueBikeRaceView@@QAEPAUVisualCueKrustyBikeView@@PAH@Z',
            }
            for source in SOURCES[:-1]:
                obj = objects[source]
                imports = {s.name for s in obj.symbols if s.storage_class == 2 and s.section_number == 0}
                self.assertIn(SYMBOL, imports, source)
                self.assertFalse(retired & imports, source)
                self.assertIn(SYMBOL, {obj.symbol_by_index[r.symbol_index].name
                                      for r in obj.relocations if r.type == 0x14})
            partial = {row[1] for row in PARTIAL}
            cases = [(c['source'], c['symbol'], int(c['target_va'], 0), c['target_size'], ROOT / c['bindings'])
                     for c in NEXTBIKE_CASES if c['source'] in SOURCES and c['symbol'] not in partial]
            for manifest in (ROOT / 'src/krusty2').rglob('targets.json'):
                for target in json.loads(manifest.read_text()):
                    if 'source' not in target or target.get('expect') == 'partial':
                        continue
                    source = (manifest.parent / target['source']).resolve().relative_to(ROOT).as_posix()
                    if source in SOURCES:
                        cases.append((source, target['candidate_symbol_contains'], int(target['target_va'], 0),
                                      target['target_size'], manifest.parent / target['bindings']))
            for source, symbol, va, size, bindings in dict.fromkeys(cases):
                result = compare(retail, objects[source], symbol, va, size, bindings)
                self.assertTrue(result['strict_exact'], (source, symbol, result))
            self.assertGreaterEqual(len(dict.fromkeys(cases)), 338)
            for source, symbol, va, size in PARTIAL:
                bindings_path = (ROOT / source).with_suffix('.bindings.json')
                obj = objects[source]
                result = compare(retail, obj, symbol, va, size, bindings_path)
                bindings = {key: int(value, 0) for key, value in json.loads(bindings_path.read_text()).items()}
                with patch('mcm2tool.resolved_match.compare_bytes',
                           lambda original, candidate: {'digest': hashlib.sha256(candidate).hexdigest()}):
                    resolved = match_object(obj, symbol, va, b'', bindings)
                check_pin(self, pin_key('resolved', source, va), near_miss(result, resolved['digest']))

            compiler_root = Path(os.environ['VC6_ROOT'])
            linker = find_child_ci(find_vc6_bin(compiler_root), 'link.exe')
            libraries = find_child_ci(infer_vc98_root(compiler_root), 'lib')
            executable = output / 'iterator.exe'
            result = subprocess.run([str(linker), '/nologo', '/subsystem:console',
                f'/out:{executable}', f'/libpath:{libraries}', str(paths[str(extracted)]),
                str(paths['tests/fixtures/nextbike_iterator.cpp']), 'kernel32.lib'],
                cwd=ROOT, capture_output=True, text=True, encoding='latin-1')
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            result = subprocess.run([str(executable)], capture_output=True, text=True, timeout=30)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertIn('14400 iterator cases passed', result.stdout)


# --- race_control: Existing race-control providers, complete callers, and primary-pointer routes.
RACE_CONTROL_SOURCES = (
    'src/krusty2/EventManager.cpp', 'src/krusty2/InGameProcs.cpp',
    'src/krusty2/dlgprocs.cpp', 'src/krusty2/QuarryStuntEvent.cpp',
    'src/krusty2/bikerace.cpp',
)
PROVIDERS = {
    '?HandlePlayerLeft@BikeRace@@QAEXH@Z': (0x420590, 189),
    '?ToggleReplayPause@BikeRace@@QAEXH@Z': (0x41f550, 60),
    '?RestartRace@BikeRace@@QAEXHPAD0@Z': (0x420650, 1194),
    '?SaveReplay@BikeRace@@QAEXPAD0@Z': (0x420b00, 207),
    '?ResetStartCountdown@BikeRace@@QAEXXZ': (0x421050, 158),
}
# The old aggregate failed compilation: its ShowDialog parent argument still
# cast `this` to int. These complete hashes were captured in a private baseline
# with ONLY that required UIDialog* correction, before changing race calls.
# They are not a claim that the unmodified old aggregate compiled.
# SPBikeRiderDlg::Tick 0x44fae0 left this list when it became exact (the
# rotation-angle casts), and SPRaceInfoDlg/MPRaceInfoDlg::HandleEvent
# 0x4507a0/0x4513a0 when they did (the loop-scoped time and best buffers);
# their strict cases are in run_calibration.py. The hashes are pinned in
# tests/pins.json as resolved:src/krusty2/dlgprocs.cpp:0xVA.
RACE_CONTROL_PARTIAL = (
    ('?HandleEvent@MainDlg@@UAEXPAUDialogEvent@@@Z', 0x44b200, 5232),
)


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires native VC6 and the private retail image')
class RaceControlConnectionsTests(unittest.TestCase):
    def test_complete_callers_providers_lifecycle_and_routes(self):
        import capstone
        reference = Path(os.environ['MCM2_EXE'])
        expected = json.loads((ROOT / 'config/private_bundle_expected.json').read_text())
        self.assertEqual(hashlib.sha256(reference.read_bytes()).hexdigest(), expected['mcm2_sha256'])
        retail = PEImage(reference)
        decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        decoder.detail = True
        # The real loader constructs BikeRace, stores the primary pointer at
        # event+34, calls its setup and retains the returned primary pointer.
        decoded = {i.address: i for i in decoder.disasm(retail.bytes_at_va(0x4df9fb, 0xd1), 0x4df9fb)}
        self.assertEqual(decoded[0x4df9ff].operands[0].imm, 0x417c30)
        self.assertEqual(decoded[0x4dfa08].op_str, 'dword ptr [ebp + 0x34], eax')
        self.assertEqual(decoded[0x4dfabb].op_str, 'ecx, dword ptr [ebp + 0x34]')
        self.assertEqual(decoded[0x4dfabf].operands[0].imm, 0x417ed0)
        self.assertEqual(decoded[0x4dfac6].op_str, 'dword ptr [ebp + 0x34], eax')
        # BikeRace's own inheritance, read from its RTTI.
        col = struct.unpack('<5I', retail.bytes_at_va(0x55ac68, 20))
        self.assertEqual(col, (0, 0, 0, 0x567ab0, 0x55ac58))
        _, _, count, array = struct.unpack('<4I', retail.bytes_at_va(col[4], 16))
        self.assertEqual(count, 4)
        for pointer in struct.unpack('<4I', retail.bytes_at_va(array, 16)):
            _, _, mdisp, pdisp, vdisp, _ = struct.unpack('<2I3iI', retail.bytes_at_va(pointer, 24))
            self.assertEqual((mdisp, pdisp, vdisp), (0, -1, 0))
        # ExitDlg's provisional three-int declaration actually receives an
        # int mode and two literal null pointer arguments, with unchanged ECX.
        self.assertEqual(retail.bytes_at_va(0x4888ad, 8), bytes.fromhex('6a006a006a018bc8'))
        # The unrelated stale sample cast passes the original MainDlg receiver
        # as ShowDialog's parent. Retail saves ECX in EBP and pushes it without
        # adjustment; MainDlg publicly derives directly from UIDialog.
        self.assertEqual(retail.bytes_at_va(0x44b226, 2), bytes.fromhex('8be9'))
        self.assertEqual(retail.bytes_at_va(0x44b360, 1), b'\x55')
        sites = {0x45f8fb: 0x420590, 0x45d026: 0x420b00, 0x4888b5: 0x420650,
                 0x488e94: 0x41f550, 0x488e9d: 0x41f550, 0x488eef: 0x41f550,
                 0x488f5b: 0x41f550, 0x488fc8: 0x41f550, 0x489031: 0x41f550,
                 0x489094: 0x41f550, 0x4890e0: 0x41f550, 0x48912c: 0x41f550,
                 0x4510e1: 0x421050, 0x4e1e3c: 0x420590, 0x4e1ed1: 0x420590}
        for address, target in sites.items():
            call = next(decoder.disasm(retail.bytes_at_va(address, 5), address))
            self.assertEqual((call.mnemonic, call.operands[0].imm), ('call', target))

        with tempfile.TemporaryDirectory(prefix='mcm2-race-controls-') as directory:
            output = Path(directory)
            extracted = output / 'routes.cpp'
            pieces = ['#include "' + (ROOT / 'src/krusty2' / h).as_posix() + '"\n'
                      for h in ('BikeRaceCore.h', 'EventManager.h', 'TrackGame.h')]
            for source, name in (
                (RACE_CONTROL_SOURCES[0], 'EventManager::FindRaceView'),
                (RACE_CONTROL_SOURCES[4], 'BikeRace::ToggleReplayPause'),
            ):
                pieces.append(function_definition((ROOT / source).read_text(), name) + '\n')
            extracted.write_text(''.join(pieces))
            fixture = 'tests/fixtures/race_control_routes.cpp'
            objects, paths = {}, {}
            for source in (*RACE_CONTROL_SOURCES, str(extracted), fixture):
                path = output / (Path(source).stem + '.obj')
                # No extra physics include path except for the quarry unit,
                # whose loader includes krusty2 headers (its calibration
                # cases and the game build pass both directories).
                includes = (['--include', str(ROOT / 'src/krusty2')]
                            if source == 'src/krusty2/QuarryStuntEvent.cpp' else [])
                result = subprocess.run([sys.executable, str(ROOT / 'tools/compile.py'), str(ROOT / source),
                    '-o', str(path), '--vc6-root', os.environ['VC6_ROOT'], '--profile', 'vc6_o2_mt', *includes],
                    cwd=ROOT, capture_output=True, text=True, encoding='latin-1',
                    env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                objects[source], paths[source] = CoffObject(path), path
            provider = objects[RACE_CONTROL_SOURCES[4]]
            for symbol, (va, size) in PROVIDERS.items():
                entry = provider.find_symbol(symbol)
                self.assertEqual((entry.function_size, entry.extent_source), (size, 'coff_function_aux'))
                self.assertTrue(compare(retail, provider, symbol, va, size,
                                       ROOT / 'src/krusty2/bikerace.bindings.json')['strict_exact'])
            for symbol, va, size, bindings in (
                ('?FindRaceView@EventManager@@QAEPAVBikeRace@@XZ', 0x45d2f0, 78,
                 'src/krusty2/EventManager.bindings.json'),
                ('?ToggleReplayPause@BikeRace@@QAEXH@Z', 0x41f550, 60,
                 'src/krusty2/bikerace.bindings.json'),
            ):
                obj = objects[str(extracted)]
                self.assertEqual(obj.find_symbol(symbol).function_size, size)
                self.assertTrue(compare(retail, obj, symbol, va, size, ROOT / bindings)['strict_exact'])
            required = ({'HandlePlayerLeft', 'SaveReplay'}, {'ToggleReplayPause', 'RestartRace'},
                        {'ResetStartCountdown'}, {'HandlePlayerLeft'})
            for source, methods in zip(RACE_CONTROL_SOURCES, required):
                obj = objects[source]
                imports = {s.name for s in obj.symbols if s.storage_class == 2 and s.section_number == 0}
                calls = {obj.symbol_by_index[r.symbol_index].name for r in obj.relocations if r.type == 20}
                for symbol in PROVIDERS:
                    method = symbol.split('@')[0][1:]
                    if method in methods:
                        self.assertIn(symbol, imports)
                        self.assertIn(symbol, calls)
                # The retired EventBikeRaceView names must not come back.
                self.assertFalse(any('EventBikeRaceView' in name for name in imports), source)
            cases = [c for c in RACE_CONTROL_CASES if c['source'] in RACE_CONTROL_SOURCES]
            for case in cases:
                self.assertTrue(compare(retail, objects[case['source']], case['symbol'],
                    int(case['target_va'], 0), case['target_size'], ROOT / case['bindings'])['strict_exact'], case)
            check_pin(self, 'case_count:tests/test_race_connections.py:race_control', len(cases))
            bindings_path = ROOT / 'src/krusty2/dlgprocs.bindings.json'
            bindings = {key: int(value, 0) for key, value in json.loads(bindings_path.read_text()).items()}
            obj = objects[RACE_CONTROL_SOURCES[2]]
            for symbol, va, size in RACE_CONTROL_PARTIAL:
                result = compare(retail, obj, symbol, va, size, bindings_path)
                with patch('mcm2tool.resolved_match.compare_bytes',
                           lambda original, candidate: {'digest': hashlib.sha256(candidate).hexdigest()}):
                    resolved = match_object(obj, symbol, va, b'', bindings)
                check_pin(self, pin_key('resolved', RACE_CONTROL_SOURCES[2], va), near_miss(result, resolved['digest']))
            compiler = Path(os.environ['VC6_ROOT'])
            linker = find_child_ci(find_vc6_bin(compiler), 'link.exe')
            libraries = find_child_ci(infer_vc98_root(compiler), 'lib')
            executable = output / 'routes.exe'
            result = subprocess.run([str(linker), '/nologo', '/subsystem:console', f'/out:{executable}',
                f'/libpath:{libraries}', str(paths[str(extracted)]), str(paths[fixture]), 'kernel32.lib'],
                cwd=ROOT, capture_output=True, text=True, encoding='latin-1')
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            result = subprocess.run([str(executable)], capture_output=True, text=True, timeout=30)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertIn('Race control: 993 exact-provider route and pause cases passed', result.stdout)
            print(f'{len(cases)} strict comparisons and one complete partial fingerprint preserved; ' + result.stdout.strip())


# --- race_detail: Race-view detail calls preserve full objects and execute the actual model route.
CALLER='src/krusty2/QuarryStuntEvent.cpp'
RACE='src/krusty2/bikerace.cpp'
MODEL='src/krusty2/D3DIMSoulTree.cpp'
STATE='src/krusty2/GraphicsState.cpp'
OLD='?SetDetailLevel@EventBikeRaceView@@QAEXH@Z'
NEW='?SetDetailLevel@BikeRace@@QAEXH@Z'
RACE_DETAIL_PROVIDERS=((RACE,NEW,0x423790,240,'void BikeRace::SetDetailLevel('),
 (MODEL,'?ApplyLodSettings@D3DIMSoultreeObject@@QAEXH@Z',0x4451e0,81,'void D3DIMSoultreeObject::ApplyLodSettings('),
 (MODEL,'?SetLodThreshold@D3DIMSoultreeObject@@QAEXM@Z',0x444d60,19,'void D3DIMSoultreeObject::SetLodThreshold('),
 (MODEL,'?SetUseLighting@D3DIMSoultreeObject@@QAEXH@Z',0x4444c0,23,'void D3DIMSoultreeObject::SetUseLighting('))
FILENAMES=(CALLER,)

def object_pin(obj):
 rows = whole_object(obj, FILENAMES, (ROOT,))
 return dict(sections=len(rows),relocations=sum(len(r[-1])for r in rows),sha256=hashlib.sha256(json.dumps(rows,separators=(',',':')).encode()).hexdigest())

def function(obj,symbol):
 body,size,rels=obj.symbol_extent(obj.find_symbol(symbol))
 return body,[(r.virtual_address,r.type,obj.symbol_by_index[r.symbol_index].name)for r in rels]

@unittest.skipUnless(os.name=='nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),'requires authentic VC6 and retail image')
class RaceDetailConnections(unittest.TestCase):
 def test_complete_receivers_calls_and_actual_route(self):
  import capstone
  exe=Path(os.environ['MCM2_EXE'])
  self.assertEqual(hashlib.sha256(exe.read_bytes()).hexdigest(),'31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874')
  image=PEImage(exe);md=capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_32)
  def decode(va,size):
   ins=list(md.disasm(image.bytes_at_va(va,size),va));self.assertEqual(sum(i.size for i in ins),size);return ins
  # Literal RTTI proves primary BikeRace, not equivalence of its provisional view.
  col=struct.unpack('<5I',image.bytes_at_va(0x55ac68,20))
  self.assertEqual(col,(0,0,0,0x567ab0,0x55ac58))
  self.assertEqual(struct.unpack('<I',image.bytes_at_va(0x550d24-4,4))[0],0x55ac68)
  self.assertEqual(image.bytes_at_va(col[3]+8,32).split(b'\0')[0],b'.?AVBikeRace@@')
  classes={c.name:c for c in parse_rtti(image)}
  self.assertEqual({v.object_offset for v in classes['BikeRace'].vtable_records},{0})
  for base in classes['BikeRace'].bases:self.assertEqual((base.mdisp,base.pdisp),(0,-1))
  listing={i.address:(i.mnemonic,i.op_str)for va,size in ((0x4de590,7952),(0x417c30,632),(0x417ed0,6745),(0x4e0ce0,1980),(0x423790,240))for i in decode(va,size)}
  for va,value in {
   0x4df9db:('push','0x400'),0x4df9e0:('call','0x4a3010'),0x4df9fd:('mov','ecx, eax'),
   0x417c5a:('mov','dword ptr [esi], 0x550d24'),0x417ef3:('mov','ebp, ecx'),0x41990c:('mov','eax, ebp'),0x419926:('ret','0x24'),
   0x4df9ff:('call','0x417c30'),0x4dfa08:('mov','dword ptr [ebp + 0x34], eax'),
   0x4dfabb:('mov','ecx, dword ptr [ebp + 0x34]'),0x4dfabf:('call','0x417ed0'),
   0x4dfac6:('mov','dword ptr [ebp + 0x34], eax'),
   0x4e128a:('mov','ecx, dword ptr [esi + 0x34]'),0x4e128d:('push','edi'),0x4e128e:('call','0x423790'),
   0x4e139b:('mov','ecx, dword ptr [esi + 0x34]'),0x4e139e:('push','edi'),0x4e139f:('call','0x423790'),
   0x423798:('mov','edi, ecx'),0x4237bb:('mov','ebx, dword ptr [esp + 0x10]'),
   0x4237c0:('mov','ecx, dword ptr [ecx + 0x3bc]'),0x4237cf:('mov','eax, dword ptr [edx + 0x5c4]'),
   0x4237d5:('mov','ecx, dword ptr [eax + 0x1a0]'),0x42387d:('ret','4')}.items():self.assertEqual(listing[va],value,hex(va))
  with tempfile.TemporaryDirectory(prefix='mcm2-race-detail-')as directory:
   out=Path(directory);objects={};paths={}
   def compile(source,label,includes=True):
    source=Path(source);source=source if source.is_absolute()else ROOT/source
    dest=out/(label+'.obj');args=[sys.executable,str(TOOL_ROOT/'tools/compile.py'),str(source),'-o',str(dest),'--vc6-root',os.environ['VC6_ROOT'],'--profile','vc6_o2_mt']
    if includes:args+=['--include',str(ROOT/'src/krusty2')]
    run=subprocess.run(args,cwd=TOOL_ROOT,capture_output=True,text=True,env={**os.environ,'PYTHONPATH':str(TOOL_ROOT)})
    self.assertEqual(run.returncode,0,run.stdout+run.stderr);objects[label]=CoffObject(dest);paths[label]=dest;return objects[label]
   for source in (CALLER,RACE,MODEL,STATE):compile(source,source.replace('/','_'))
   def obj(source):return objects[source.replace('/','_')]
   check_pin(self,'race_detail:'+CALLER,object_pin(obj(CALLER)))
   strict=0
   for c in RACE_DETAIL_CASES:
    if c['source']!=CALLER:continue
    self.assertTrue(compare(image,obj(CALLER),c['symbol'],int(c['target_va'],0),c['target_size'],ROOT/c['bindings'])['strict_exact'],c);strict+=1
   self.assertTrue(compare(image,obj(RACE),'??0BikeRace@@QAE@H@Z',0x417c30,632,(ROOT/RACE).with_suffix('.bindings.json'))['strict_exact']);strict+=1
   caller=obj(CALLER);names=[caller.symbol_by_index[r.symbol_index].name for r in caller.relocations]
   self.assertNotIn(OLD,names);self.assertEqual(names.count(NEW),3)  # the detail-down and detail-up keys, and the loader 0x004de590
   # Complete extraction is byte/relocation identical before native execution.
   for label,source in (('race',RACE),('model',MODEL)):
    path=out/(label+'.cpp')
    prefix='#include "'+(ROOT/'src/krusty2/BikeRace.h').as_posix()+'"\n#include "'+(ROOT/'src/krusty2/D3DIMSoulTree.h').as_posix()+'"\n'+'#include "'+(ROOT/'src/krusty2/KrustyBikeCore.h').as_posix()+'"\n'+'#include "'+(ROOT/'src/krusty2/RaceMode.h').as_posix()+'"\n'
    path.write_text(prefix+'\n'.join(function_text((ROOT/source).read_text(),signature)for src,_,_,_,signature in RACE_DETAIL_PROVIDERS if src==source)+'\n')
    compile(path,label)
   for source,symbol,va,size,_ in RACE_DETAIL_PROVIDERS:
    label='race'if source==RACE else'model'
    self.assertEqual(function(objects[label],symbol),function(obj(source),symbol))
    for candidate in (obj(source),objects[label]):
     self.assertEqual(candidate.find_symbol(symbol).function_size,size)
     self.assertTrue(compare(image,candidate,symbol,va,size,(ROOT/source).with_suffix('.bindings.json'))['strict_exact'],symbol);strict+=1
   storage=obj(STATE)
   for name,va in (('?g_NonBladeLodSettings@@',0x574428),('?g_BladeLodSettings@@',0x5744c8)):
    s=storage.find_symbol(name);sec=storage.section(s.section_number)
    self.assertEqual(storage.data[sec.raw_ptr+s.value:sec.raw_ptr+s.value+160],image.bytes_at_va(va,160))
    self.assertTrue(sec.characteristics&0x80000000)
   active=storage.find_symbol('?g_ActiveLodSettings@@');sec=storage.section(active.section_number)
   self.assertTrue(sec.characteristics&0x80);self.assertTrue(sec.characteristics&0x80000000)
   compile('tests/fixtures/race_detail_compare.cpp','fixture')
   vc6=Path(os.environ['VC6_ROOT']);binary=out/'probe.exe'
   run=subprocess.run([str(find_child_ci(find_vc6_bin(vc6),'link.exe')),'/nologo','/subsystem:console','/out:'+str(binary),'/libpath:'+str(find_child_ci(infer_vc98_root(vc6),'lib')),*(str(paths[k])for k in ('race','model',STATE.replace('/','_'),'fixture')),'kernel32.lib'],cwd=TOOL_ROOT,capture_output=True,text=True)
   self.assertEqual(run.returncode,0,run.stdout+run.stderr)
   run=subprocess.run([str(binary)],capture_output=True,text=True,timeout=30);self.assertEqual(run.returncode,0,run.stdout+run.stderr)
   self.assertEqual(run.stdout.strip(),'Race detail: 4520 cases, 200 independently modeled write faults')
   check_pin(self,'case_count:tests/test_race_connections.py:race_detail',strict)
   print('%d strict checks; one whole object; %s'%(strict,run.stdout.strip()))


# --- race_event: Race clocks and sound-option messages use existing event providers.
RACE_EVENT_SOURCES = tuple('src/krusty2/' + n + '.cpp' for n in
                ('bikerace', 'dlgprocs', 'racesnd', 'QuarryStuntEvent', 'EventManager', 'trkgame'))
RACE_EVENT_PROVIDERS = (('?ResetClock@BaseQuarryEvent@@QAEXXZ', 0x4e1f00, 9),
             ('?ShowOnOffMessage@BaseQuarryEvent@@QAEXHH@Z', 0x4e0c30, 175))


def cases():
    rows = [(c['source'], c['symbol'], int(c['target_va'], 0), c['target_size'], c['bindings'])
            for c in RACE_EVENT_CASES if c['source'] in RACE_EVENT_SOURCES]
    return list(dict.fromkeys(rows))


def fingerprint(obj, symbol):
    entry = obj.find_symbol(symbol)
    body, size, relocs = obj.symbol_extent(entry)
    def identity(target):
        # VC6 renumbers compiler-local labels when unrelated declarations are
        # added. Preserve the actual COFF section and offset (below), not the
        # disposable spelling; external/public symbol identities stay exact.
        if target.section_number > 0 and target.storage_class in (3, 6) and target.name.startswith(('$L', '$T')):
            return ('local-section', target.section_number)
        if target.name.startswith('??_C@') and target.section_number > 0:
            section = obj.sections[target.section_number - 1]
            value = obj.data[section.raw_ptr + target.value:section.raw_ptr + section.raw_size].split(b'\0')[0]
            filename = value.decode('latin1').replace('\\', '/')
            for source in RACE_EVENT_SOURCES:
                if filename.endswith('/' + source):
                    return 'source-filename:' + source
        return target.name
    targets = [(r.virtual_address - entry.value, r.type, identity(obj.symbol_by_index[r.symbol_index]),
                obj.symbol_by_index[r.symbol_index].value) for r in relocs]
    return hashlib.sha256(body + json.dumps(targets).encode()).hexdigest()


class RaceEventFingerprintTests(unittest.TestCase):
    def test_local_labels_preserve_destination_and_byte_identity(self):
        entry = SimpleNamespace(value=0)
        target = SimpleNamespace(name='$L100', section_number=3, storage_class=6, value=16)
        reloc = SimpleNamespace(virtual_address=1, type=6, symbol_index=1)
        obj = SimpleNamespace(find_symbol=lambda symbol: entry, symbol_by_index={1: target},
                              symbol_extent=lambda symbol: (b'\xa1\x00\x00\x00\x00', 5, [reloc]))
        original = fingerprint(obj, 'method')
        target.name = '$L109'
        self.assertEqual(fingerprint(obj, 'method'), original)
        target.value = 20
        self.assertNotEqual(fingerprint(obj, 'method'), original)
        target.value = 16
        target.section_number = 4
        self.assertNotEqual(fingerprint(obj, 'method'), original)
        target.section_number = 3
        obj.symbol_extent = lambda symbol: (b'\xa3\x00\x00\x00\x00', 5, [reloc])
        self.assertNotEqual(fingerprint(obj, 'method'), original)
        obj.symbol_extent = lambda symbol: (b'\xa1\x00\x00\x00\x00', 5, [reloc])
        target.section_number, target.storage_class, target.name = 0, 2, '?ExternalOne'
        external = fingerprint(obj, 'method')
        target.name = '?ExternalTwo'
        self.assertNotEqual(fingerprint(obj, 'method'), external)


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires authentic native VC6 and the private retail image')
class RaceEventConnectionsTests(unittest.TestCase):
    def test_complete_callers_providers_prefix_layout_and_clock_storage(self):
        import capstone
        image = Path(os.environ['MCM2_EXE']).resolve()
        self.assertEqual(hashlib.sha256(image.read_bytes()).hexdigest(),
                         '31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874')
        retail = PEImage(image)
        classes = {c.name: c for c in parse_rtti(retail)}
        for name, parent in (('BaseQuarryEvent', 'GameObject'), ('NationalRace', 'BaseQuarryEvent')):
            base = next(b for b in classes[name].bases if b.name == parent)
            self.assertEqual((base.mdisp, base.pdisp), (0, -1))
        decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        decoder.detail = True
        evidence = json.loads((ROOT / 'tests/fixtures/race_event_partials.json').read_text())
        partial_keys = {(r[0], r[1]) for r in evidence['partials']}
        with tempfile.TemporaryDirectory(prefix='mcm2-race-event-') as directory:
            output = Path(directory)
            # Extract the actual provider body, then require the extracted
            # emission and original production object to match the complete VA.
            text = (ROOT / RACE_EVENT_SOURCES[3]).read_text()
            start = text.index('void BaseQuarryEvent::ResetClock()')
            end = text.index('\n}', start) + 2
            reset = output / 'reset.cpp'
            reset.write_text('#include "BaseQuarryEvent.h"\n' + text[start:end] + '\n')
            fixture = 'tests/fixtures/race_event_boundaries.cpp'
            objects, paths = {}, {}
            for index, source in enumerate((*RACE_EVENT_SOURCES, str(reset), fixture)):
                obj = output / ('unit%d.obj' % index)
                result = subprocess.run([sys.executable, str(ROOT / 'tools/compile.py'), str(ROOT / source),
                    '-o', str(obj), '--vc6-root', os.environ['VC6_ROOT'], '--profile', 'vc6_o2_mt',
                    '--include', str(ROOT / 'src/krusty2')],
                    cwd=ROOT, capture_output=True, text=True, encoding='latin1', env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                objects[source], paths[source] = CoffObject(obj), obj
            addresses = {}
            for symbol, va, size in RACE_EVENT_PROVIDERS:
                obj = objects[RACE_EVENT_SOURCES[3]]
                self.assertEqual((obj.find_symbol(symbol).function_size, obj.find_symbol(symbol).extent_source),
                                 (size, 'coff_function_aux'))
                self.assertTrue(compare(retail, obj, symbol, va, size,
                                        ROOT / 'src/krusty2/QuarryStuntEvent.bindings.json')['strict_exact'])
                instructions = list(decoder.disasm(retail.bytes_at_va(va, size), va))
                self.assertEqual(sum(i.size for i in instructions), size)
                addresses[symbol] = va
            self.assertTrue(compare(retail, objects[str(reset)], RACE_EVENT_PROVIDERS[0][0], 0x4e1f00, 9,
                                    ROOT / 'src/krusty2/QuarryStuntEvent.bindings.json')['strict_exact'])
            clock = list(decoder.disasm(retail.bytes_at_va(0x4e1f00, 9), 0x4e1f00))
            stores = [i.operands[0] for i in clock if i.mnemonic == 'mov' and i.operands[0].type == capstone.x86.X86_OP_MEM]
            self.assertEqual([(i.mem.base, i.mem.disp, i.size) for i in stores],
                             [(capstone.x86.X86_REG_ECX, 0x70, 4), (capstone.x86.X86_REG_ECX, 0x74, 4)])
            strict = 0
            calls = Counter()
            for source, symbol, va, size, binding in cases():
                obj = objects[source]
                if (source, obj.find_symbol(symbol).name) not in partial_keys:
                    self.assertTrue(compare(retail, obj, symbol, va, size, ROOT / binding)['strict_exact'], (source, symbol))
                    strict += 1
                if source not in RACE_EVENT_SOURCES[:3]:
                    continue
                entry = obj.find_symbol(symbol)
                _, _, relocs = obj.symbol_extent(entry)
                connected = Counter(obj.symbol_by_index[r.symbol_index].name for r in relocs
                                    if r.type == 0x14 and obj.symbol_by_index[r.symbol_index].name in addresses)
                if connected:
                    instructions = list(decoder.disasm(retail.bytes_at_va(va, size), va))
                    original = Counter(i.operands[0].imm for i in instructions if i.mnemonic == 'call'
                                       and i.operands[0].type == capstone.x86.X86_OP_IMM)
                    for name, count in connected.items():
                        self.assertEqual(original[addresses[name]], count, (source, symbol, name))
                    calls.update(connected)
            self.assertEqual(calls, Counter({RACE_EVENT_PROVIDERS[0][0]: 4, RACE_EVENT_PROVIDERS[1][0]: 2}))
            for source, symbol in evidence['partials']:
                check_pin(self, pin_key('race_event', source, symbol),
                          {'function_size': objects[source].find_symbol(symbol).function_size,
                           'sha256': fingerprint(objects[source], symbol)})
            for source in RACE_EVENT_SOURCES:
                self.assertFalse(any(('ResetClock@TrackGameViewOwner' in s.name or
                                     'ShowOnOffMessage@TrackGameViewOwner' in s.name) for s in objects[source].symbols))
            self.assertEqual(objects[fixture].symbol_extent(objects[fixture].find_symbol('_EventPrimaryBase')),
                             (bytes.fromhex('33c0c3'), 3, []))
            compiler = Path(os.environ['VC6_ROOT'])
            executable = output / 'clock.exe'
            result = subprocess.run([str(find_child_ci(find_vc6_bin(compiler), 'link.exe')), '/nologo',
                '/subsystem:console', f'/out:{executable}', f'/libpath:{find_child_ci(infer_vc98_root(compiler), "lib")}',
                str(paths[str(reset)]), str(paths[fixture]), 'kernel32.lib'], cwd=ROOT,
                capture_output=True, text=True, encoding='latin1')
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            result = subprocess.run([str(executable)], capture_output=True, text=True, timeout=30)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertEqual(result.stdout.strip(), 'Race event clock: 256 full-storage cases passed')
            print('%d strict bodies, %d full partial fingerprints, six production calls; %s' %
                  (strict, len(evidence['partials']), result.stdout.strip()))


# --- race_state: Race receiver connections, complete bodies, and native received-state providers.
RACE_STATE_CALLER = 'src/krusty2/bikerace.cpp'
PROVIDER = 'src/krusty2/KrustyBike.cpp'
BODIES = (
    ('int KrustyBike::ReceivedPositionChanged()', '?ReceivedPositionChanged@KrustyBike@@QAEHXZ', 0x495c00, 151),
    ('void KrustyBike::ApplyStateDelta(', '?ApplyStateDelta@KrustyBike@@QAEXPBUKbNetDelta@@PAUKbNetState@@@Z', 0x4933e0, 634),
    ('void KrustyBike::SetNetRecorder(', '?SetNetRecorder@KrustyBike@@QAEXPAUKbRecorder@@@Z', 0x496e20, 13))


def race_state_cases():
    rows = [(c['source'], c['symbol'], int(c['target_va'], 0), c['target_size'], c['bindings'])
            for c in RACE_STATE_CASES if c['source'] == RACE_STATE_CALLER]
    rows += [r for r in physics_cases() if r[0] == PROVIDER]
    rows += [(s, n, v, z, s.replace(".cpp", ".bindings.json"))
             for s, n, v, z, *_ in previous_partials if s == RACE_STATE_CALLER]
    return list(dict.fromkeys(rows))


def race_state_fingerprint(obj, symbol):
    return race_fingerprint(obj, symbol) if "@BikeRace@@" in symbol else physics_fingerprint(obj, symbol)


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires authentic native VC6 and private retail image')
class RaceStateConnectionsTests(unittest.TestCase):
    def test_complete_callers_actual_providers_and_native_state(self):
        import capstone
        image = Path(os.environ['MCM2_EXE'])
        self.assertEqual(hashlib.sha256(image.read_bytes()).hexdigest(),
                         '31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874')
        retail = PEImage(image)
        decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        decoder.detail = True
        # Distinguish the returned racer primary pointer from its character and
        # virtual GameObject subobjects. This is not full provisional-view identity.
        for locator, offset in ((0x55d078, 0), (0x55d008, 0x21c), (0x55cff0, 0x160c)):
            fields = struct.unpack('<5I', retail.bytes_at_va(locator, 20))
            self.assertEqual((fields[1], fields[3]), (offset, 0x56d0a8))
        creation = list(decoder.disasm(retail.bytes_at_va(0x419970, 13428), 0x419970))
        decoded = {i.address: (i.mnemonic, i.op_str) for i in creation}
        constructor_sites = (0x419e09, 0x41a275, 0x41a78d, 0x41acb8, 0x41b1a8,
                             0x41b496, 0x41b862, 0x41bfcd, 0x41c7af)
        self.assertEqual(tuple(i.address for i in creation if i.mnemonic == 'call'
                              and i.op_str == '0x48fa60'), constructor_sites)
        for address in constructor_sites:
            n = next(n for n, i in enumerate(creation) if i.address == address)
            previous = creation[n-22:n]
            self.assertTrue(any(i.mnemonic == 'push' and i.op_str == '0x1638' for i in previous))
            self.assertTrue(any(i.mnemonic == 'call' and i.op_str == '0x4a3010' for i in previous))
            self.assertTrue(any(i.mnemonic == 'mov' and i.op_str == 'ecx, eax' for i in previous[-4:]))
        # Constructor returns its original primary ECX; no secondary-base adjustor.
        ctor = {i.address: (i.mnemonic, i.op_str) for i in decoder.disasm(
            retail.bytes_at_va(0x48fa60, 532), 0x48fa60)}
        self.assertEqual(ctor[0x48fa80], ('mov', 'esi, ecx'))
        self.assertEqual(ctor[0x48fc5f], ('mov', 'eax, esi'))
        self.assertEqual(ctor[0x48fc71], ('ret', '8'))
        # Every creation branch stores that return directly, or through unchanged
        # EDI, into the race's local pointer (+38) or arrays (+3c/+40).
        stores = {
            0x419e12: 'dword ptr [ebp + 0x38], eax',
            0x41a27e: 'edx, dword ptr [ebp + 0x40]',
            0x41a28e: 'dword ptr [edx + ebx*4 - 4], eax',
            0x41a79b: 'ecx, dword ptr [ebp + 0x3c]',
            0x41a7a3: 'dword ptr [ecx + esi*4], eax',
            0x41acc1: 'edx, dword ptr [ebp + 0x3c]',
            0x41acca: 'dword ptr [edx + ebx*4], eax',
            0x41b1ad: 'edi, eax', 0x41b1b3: 'ecx, dword ptr [ebp + 0x3c]',
            0x41b1bc: 'dword ptr [ecx + ebx*4], edi',
            0x41b4b3: 'dword ptr [ebp + 0x38], eax',
            0x41b86b: 'edx, dword ptr [ebp + 0x40]',
            0x41b873: 'dword ptr [edx], eax',
            0x41bfd6: 'ecx, dword ptr [ebp + 0x40]',
            0x41bfe1: 'dword ptr [ecx + ebx*4], eax',
            0x41c7b4: 'edi, eax', 0x41c7ba: 'ecx, dword ptr [ebp + 0x3c]',
            0x41c7c3: 'dword ptr [ecx + ebx*4], edi'}
        for address, operands in stores.items():
            self.assertEqual(decoded[address], ('mov', operands))
        for address, target in ((4319793, 0x495c00), (4329249, 0x496e20),
            (4329465, 0x496e20), (4326186, 0x4933e0), (4328013, 0x496e20),
            (4335476, 0x4933e0), (4335747, 0x4933e0)):
            call = next(decoder.disasm(retail.bytes_at_va(address, 5), address))
            self.assertEqual((call.mnemonic, call.operands[0].imm), ('call', target))
        partials = {tuple(row) for row in json.loads(
            (ROOT / 'tests/fixtures/race_state_partials.json').read_text())['partials']}
        with tempfile.TemporaryDirectory(prefix='mcm2-race-state-') as directory:
            output = Path(directory)
            paths, objects = {}, {}
            def compile_source(source, key, physics=False):
                obj = output / ('unit%d.obj' % len(paths))
                args = [sys.executable, str(ROOT / 'tools/compile.py'), str(source), '-o', str(obj),
                        '--vc6-root', os.environ['VC6_ROOT'], '--profile', 'vc6_o2_mt']
                if key == "fixture":
                    args += ["--extra", "/Op"]  # Oracle must honor its explicit float round trips.
                if physics:
                    args += ['--include', str(ROOT / 'src/krusty2')]
                result = subprocess.run(args, cwd=ROOT, capture_output=True, text=True,
                    encoding='latin1', env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                paths[key], objects[key] = obj, CoffObject(obj)
            for source in (RACE_STATE_CALLER, PROVIDER):
                compile_source(ROOT / source, source, source == PROVIDER)
            extracted = output / 'providers.cpp'
            extracted.write_text('#include "KrustyBike.h"\n' + ''.join(
                extract(ROOT / PROVIDER, signature) for signature, _, _, _ in BODIES))
            compile_source(extracted, 'native', True)
            compile_source(ROOT / 'tests/fixtures/race_state_providers.cpp', 'fixture', True)
            layout = output / 'layout.cpp'
            layout.write_text(''.join('#include "%s"\n' % (ROOT / name).as_posix() for name in (
                'src/krusty2/BikeRace.h', 'src/krusty2/KrustyBikeCore.h')) + '''
#include <stddef.h>
#define CHECK(n,x) typedef char n[(x)?1:-1]
CHECK(packet,sizeof(RacerDeltaMessage)==0x17 && offsetof(RacerDeltaMessage,racerIndex)==0x16);
CHECK(record,sizeof(ReceivedRacerState)==0x60 && offsetof(ReceivedRacerState,state)==0 && offsetof(ReceivedRacerState,messageFlags)==0x58 && offsetof(ReceivedRacerState,fresh)==0x5c);
''')
            compile_source(layout, 'layout')
            for _, symbol, va, size in BODIES:
                for key in (PROVIDER, 'native'):
                    entry = objects[key].find_symbol(symbol)
                    self.assertEqual((entry.function_size, entry.extent_source), (size, 'coff_function_aux'))
                    self.assertTrue(compare(retail, objects[key], symbol, va, size,
                        ROOT / PROVIDER.replace('.cpp', '.bindings.json'))['strict_exact'], (key, symbol))
            self.assertEqual({s.name for s in objects["native"].symbols
                if s.section_number == 0 and s.storage_class == 2 and s.value == 0},
                {"__ftol", "__fltused"})
            strict = preserved = 0
            totals = {RACE_STATE_CALLER: Counter()}
            addresses = {symbol: va for _, symbol, va, _ in BODIES}
            for source, symbol, va, size, binding in race_state_cases():
                obj = objects[source]
                result = compare(retail, obj, symbol, va, size, ROOT / binding)
                key = (source, symbol, va, size)
                if key in partials:
                    # BikeRace bodies take the race-event fingerprint, KrustyBike ones the gearbox one.
                    group = 'race_state' if '@BikeRace@@' in symbol else 'gearbox'
                    check_pin(self, pin_key(group, source, va), near_miss(result, race_state_fingerprint(obj, symbol)))
                    preserved += 1
                else:
                    self.assertTrue(result['strict_exact'], (key, result))
                    strict += 1
            # Count each compiled call once. SetNetRecorder's four are Create's ghost
            # VCR and the three replay/restart sites.
            for source in totals:
                obj = objects[source]
                for r in obj.relocations:
                    name = obj.symbol_by_index[r.symbol_index].name
                    if r.type == 0x14 and name in addresses:
                        totals[source][name] += 1
                self.assertEqual(totals[source], Counter({BODIES[0][1]: 1, BODIES[1][1]: 3, BODIES[2][1]: 4}))
            self.assertEqual(preserved, len(partials))
            compiler = Path(os.environ['VC6_ROOT'])
            executable = output / 'state.exe'
            result = subprocess.run([str(find_child_ci(find_vc6_bin(compiler), 'link.exe')), '/nologo',
                '/subsystem:console', f'/out:{executable}', f'/libpath:{find_child_ci(infer_vc98_root(compiler), "lib")}',
                str(paths['native']), str(paths['fixture']), 'kernel32.lib'], cwd=ROOT,
                capture_output=True, text=True, encoding='latin1')
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            result = subprocess.run([str(executable)], capture_output=True, text=True, timeout=30)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertEqual(result.stdout.strip(), 'Race state: 50496 native guarded provider cases passed')
            print('%d strict bodies, %d full partial fingerprints; %s' % (strict, preserved, result.stdout.strip()))
race_fingerprint = fingerprint


# --- race_tree: Race switches call the complete canonical named-descendant providers.
CASES = (
    ('src/krusty2/bikerace.cpp', '?Tick@BikeRace@@UAEHM@Z', 0x41d2b0, 5980),
    ('src/krusty2/gameobj.cpp', '?DisableByClassName@GameObject@@IAEXPBD@Z', 0x468dd0, 308),
    ('src/krusty2/gameobj.cpp', '?EnableByClassName@GameObject@@IAEXPBD@Z', 0x468f10, 308),
)


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires native VC6 and the private retail image')
class RaceTreeConnectionsTests(unittest.TestCase):
    def test_complete_caller_and_descendant_providers(self):
        import capstone
        reference = Path(os.environ['MCM2_EXE']).resolve()
        self.assertEqual(hashlib.sha256(reference.read_bytes()).hexdigest(),
                         '31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874')
        retail = PEImage(reference)
        decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        decoder.detail = True
        compiler = Path(os.environ['VC6_ROOT']).resolve()
        with tempfile.TemporaryDirectory(prefix='mcm2-race-tree-') as directory:
            paths = {}
            for source in dict.fromkeys(case[0] for case in CASES):
                obj = Path(directory) / (Path(source).stem + '.obj')
                result = subprocess.run([sys.executable, str(ROOT / 'tools/compile.py'), str(ROOT / source),
                    '-o', str(obj), '--vc6-root', str(compiler), '--profile', 'vc6_o2_mt',
                    '--include', str(ROOT / 'src/krusty2')], cwd=ROOT, capture_output=True, text=True,
                    encoding='latin-1', env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                paths[source] = obj
            for source, symbol, address, size in CASES:
                obj = CoffObject(paths[source])
                self.assertEqual(obj.find_symbol(symbol).function_size, size)
                self.assertTrue(compare(retail, obj, symbol, address, size,
                                        (ROOT / source).with_suffix('.bindings.json'))['strict_exact'])
            obj = CoffObject(paths[CASES[0][0]])
            _, _, relocations = obj.symbol_extent(obj.find_symbol(CASES[0][1]))
            # The full strict extent above includes trailing jump-table data.
            code_size = 0x41e9e2 - 0x41d2b0  # through the final ret 4
            code = list(decoder.disasm(retail.bytes_at_va(0x41d2b0, code_size), 0x41d2b0))
            self.assertEqual(sum(i.size for i in code), code_size)
            self.assertEqual((code[-1].mnemonic, code[-1].op_str), ('ret', '4'))
            for _, symbol, address, _ in CASES[1:]:
                self.assertEqual(sum(r.type == 0x14 and obj.symbol_by_index[r.symbol_index].name == symbol
                                     for r in relocations), 9)
                calls = [i for i in code if i.mnemonic == 'call' and
                         i.operands[0].type == capstone.x86.X86_OP_IMM and i.operands[0].imm == address]
                self.assertEqual(len(calls), 9)
                # Every original call loads the child-root primary pointer (+0x34)
                # into ECX without a secondary-base adjustment.
                for call in calls:
                    previous = code[code.index(call)-2:code.index(call)]
                    receiver = [i for i in previous if i.mnemonic == 'mov' and
                                i.operands[0].type == capstone.x86.X86_OP_REG and
                                i.operands[0].reg == capstone.x86.X86_REG_ECX]
                    self.assertEqual(len(receiver), 1)
                    operand = receiver[0].operands[1]
                    self.assertEqual(operand.type, capstone.x86.X86_OP_MEM)
                    self.assertEqual((operand.mem.disp, operand.mem.index), (0x34, 0))
                    self.assertIn(operand.mem.base, (capstone.x86.X86_REG_EAX,
                                                    capstone.x86.X86_REG_ECX, capstone.x86.X86_REG_EDX))
            self.assertFalse(any('UnknownBikeRaceRoot' in symbol.name for symbol in obj.symbols))


if __name__ == '__main__':
    unittest.main()
