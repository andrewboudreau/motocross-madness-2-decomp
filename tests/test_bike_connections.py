"""Bike, rider and Wrecker callers joined to their providers.

Retail facts and native checks, one section per join; a section's name is
the item suffix of its pins (tests/pins.json):
- bike_contact: Bike contact allocation/removal joins the actual CollisionPoint providers.
- bike_math: Bike's real focus-point caller uses naturally emitted canonical vector COMDATs.
- bike_modifier: Existing modifier providers retain model and modifier receiver boundaries.
- bike_motion: Bike rider-motion provider and existing TU-local zero-vector connections.
- bike_network: KrustyBike's actual transport, recorder and race-owner call boundaries.
- bike_node: Bike model views join existing scene-node providers without changing bodies.
- bike_text: Complete bike text callers, emitted providers, and bounded native ownership.
- bike_wrecker: Native proof that Bike's real callers link to the existing Wrecker bodies.
- rider_motion_start: Rider motion-start joins preserve full caller objects and the primary receiver.
- wrecker_constraint: Exact Wrecker constraint calls and finite actual probe/allocation behavior.
- wrecker_model: Verify Wrecker's complete callers, typed layouts and real provider closure.
"""
from __future__ import annotations
import hashlib
import json
import os
import struct
import subprocess
import sys
import tempfile
import unittest
import re
from pathlib import Path
from unittest.mock import patch
from mcm2tool.coff import CoffObject
from mcm2tool.pe import PEImage
from mcm2tool.pin_registry import check_pin, key as pin_key, near_miss
from mcm2tool.resolved_match import match_object
from mcm2tool.toolchain import find_child_ci, find_vc6_bin, infer_vc98_root, sha256_file
from tools.match import compare
from tools.run_calibration import CASES
from object_views import (function_text as bike_modifier_function_text, extract,
    function_text as wrecker_constraint_function_text, whole_object)
from collections import Counter
from mcm2tool.rtti import parse_rtti
from test_scene_connections import PROVIDERS as OLD_PROVIDERS, function_text as bike_motion_function_text
from test_vehicle_connections import cases as gearbox_cases, fingerprint
from tools.build_game import ROOT as TOOL_ROOT


# --- bike_contact: Bike contact allocation/removal joins the actual CollisionPoint providers.
ROOT = Path(__file__).resolve().parents[1]
BIKE = 'src/krusty2/Bike.cpp'
POINT = 'src/krusty2/CollisionPoint.cpp'
ADD = '?AddCollisionPoint@@YAPAVCollisionPoint@@HPAPAV1@PBUCollisionVec3@@PAVCollisionContactOwner@@MPAHMH@Z'
REMOVE = '?RemoveCollisionPoint@@YAXPAPAVCollisionPoint@@PAV1@PAH@Z'
# Whole resolved baseline bodies, including the nonexact loader, pinned in
# tests/pins.json as resolved:SOURCE:0xVA. These guard preservation, not retail
# fidelity or source acceptance of the partials.
PARTIAL = [
    ('ApplyCollisionEvent@Bike', 4215184, 2874),
    ('DistributeContactForce@Bike', 4219072, 1678),
    ('SelectRiderPose@Bike', 4221664, 2396),
    ('UpdateRiderPose@Bike', 4224064, 485),
    ('ComputeSlideAngle@Bike', 4243456, 1015),
    ('IntegrateSteerTorque@Bike', 4236576, 2272),
    ('LoadBike@Bike', 4225472, 6745),
]


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires native VC6 and the private retail image')
class BikeContactConnectionsTests(unittest.TestCase):
    def test_complete_provider_objects_callers_and_native_contacts(self):
        import capstone
        image = Path(os.environ['MCM2_EXE'])
        self.assertEqual(hashlib.sha256(image.read_bytes()).hexdigest(),
                         json.loads((ROOT / 'config/private_bundle_expected.json').read_text())['mcm2_sha256'])
        retail = PEImage(image)
        # Tire's CollisionPoint is a secondary base, not its primary pointer.
        col, = struct.unpack('<I', retail.bytes_at_va(0x5584fc - 4, 4))
        _, offset, _, descriptor, hierarchy = struct.unpack('<5I', retail.bytes_at_va(col, 20))
        self.assertEqual(offset, 0xb8)
        self.assertEqual(retail.bytes_at_va(descriptor + 8, 40).split(b'\0')[0], b'.?AVTire@@')
        _, _, count, array = struct.unpack('<4I', retail.bytes_at_va(hierarchy, 16))
        bases = {}
        for pointer in struct.unpack('<' + 'I' * count, retail.bytes_at_va(array, count * 4)):
            td, _, mdisp, pdisp, vdisp, _ = struct.unpack('<2I3iI', retail.bytes_at_va(pointer, 24))
            bases[retail.bytes_at_va(td + 8, 40).split(b'\0')[0]] = (mdisp, pdisp, vdisp)
        self.assertEqual(bases[b'.?AVCollisionPoint@@'], (0xb8, -1, 0))
        col, = struct.unpack('<I', retail.bytes_at_va(0x5511d8 - 4, 4))
        _, offset, _, descriptor, _ = struct.unpack('<5I', retail.bytes_at_va(col, 20))
        self.assertEqual(offset, 0)
        self.assertEqual(retail.bytes_at_va(descriptor + 8, 40).split(b'\0')[0], b'.?AVCollisionPoint@@')
        decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        decoder.detail = True
        for address, size, callee, expected_calls in ((0x4079c0, 6745, 0x43a330, 3),
                (0x409a10, 276, 0x43a5e0, 2), (0x43a330, 565, 0x4a3010, 1)):
            instructions = list(decoder.disasm(retail.bytes_at_va(address, size), address))
            self.assertEqual(sum(i.size for i in instructions), size)
            calls = [i for i in instructions if i.mnemonic == 'call'
                     and i.operands[0].type == capstone.x86.X86_OP_IMM and i.operands[0].imm == callee]
            self.assertEqual(len(calls), expected_calls)
            if address == 0x43a330:
                self.assertEqual(calls[0].address, 0x43a350)
                self.assertEqual([i.address for i in instructions if i.mnemonic == 'call'], [0x43a350])
                self.assertTrue(any(i.mnemonic == 'push' and i.operands[0].type == capstone.x86.X86_OP_IMM
                                    and i.operands[0].imm == 0xc4 for i in instructions))
        with tempfile.TemporaryDirectory(prefix='mcm2-bike-contact-') as directory:
            output = Path(directory)
            fixture = 'tests/fixtures/bike_contact_compare.cpp'
            objects, paths = {}, {}
            for source in (BIKE, POINT, fixture):
                path = output / (Path(source).stem + '.obj')
                command = [sys.executable, str(ROOT / 'tools/compile.py'), str(ROOT / source), '-o', str(path),
                           '--vc6-root', os.environ['VC6_ROOT'], '--profile', 'vc6_o2_mt',
                           '--include', str(ROOT / 'src/krusty2')]
                if source == fixture:
                    command += ['--extra', '/Od']
                result = subprocess.run(command, cwd=ROOT, capture_output=True, text=True, encoding='latin-1',
                                        env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                objects[source], paths[source] = CoffObject(path), path
            for symbol, address, size in ((ADD, 0x43a330, 565), (REMOVE, 0x43a5e0, 85)):
                entry = objects[POINT].find_symbol(symbol)
                self.assertEqual((entry.function_size, entry.extent_source), (size, 'coff_function_aux'))
                self.assertTrue(compare(retail, objects[POINT], symbol, address, size,
                                       (ROOT / POINT).with_suffix('.bindings.json'))['strict_exact'])
            imports = {s.name for s in objects[BIKE].symbols if s.section_number == 0}
            self.assertTrue({ADD, REMOVE} <= imports)
            self.assertFalse(any('BikeAddContactPoint' in s or 'BikeRemoveCollisionPoint' in s for s in imports))
            for caller, symbol, count in (('LoadBike@Bike', ADD, 3), ('??1Bike@@UAE@XZ', REMOVE, 2)):
                _, _, relocs = objects[BIKE].symbol_extent(objects[BIKE].find_symbol(caller))
                self.assertEqual(sum(r.type == 20 and objects[BIKE].symbol_by_index[r.symbol_index].name == symbol
                                     for r in relocs), count)
            partial = set(PARTIAL)
            strict_count = partial_count = 0
            for manifest in ('src/krusty2/targets.json',):
                for target in json.loads((ROOT / manifest).read_text()):
                    if 'source' not in target or not target.get('bindings'):
                        continue
                    source = (Path(manifest).parent / target['source']).as_posix()
                    if source not in objects:
                        continue
                    symbol, address, size = target['candidate_symbol_contains'], int(target['target_va'], 0), target['target_size']
                    bindings_path = ROOT / Path(manifest).parent / target['bindings']
                    result = compare(retail, objects[source], symbol, address, size, bindings_path)
                    key = (symbol, address, size)
                    if source == BIKE and key in partial:
                        with patch('mcm2tool.resolved_match.compare_bytes',
                                   lambda original, candidate: {'digest': hashlib.sha256(candidate).hexdigest()}):
                            resolved = match_object(objects[source], symbol, address, b'',
                                {k: int(v, 0) for k, v in json.loads(bindings_path.read_text()).items()})
                        check_pin(self, pin_key('resolved', source, address), near_miss(result, resolved['digest']))
                        partial_count += 1
                    else:
                        self.assertTrue(result['strict_exact'], (source, symbol))
                        strict_count += 1
            check_pin(self, 'case_count:tests/test_bike_connections.py:bike_contact', partial_count)
            compiler = Path(os.environ['VC6_ROOT'])
            linker = find_child_ci(find_vc6_bin(compiler), 'link.exe')
            libraries = find_child_ci(infer_vc98_root(compiler), 'lib')
            executable = output / 'contacts.exe'
            result = subprocess.run([str(linker), '/nologo', '/subsystem:console', '/base:0x100000', '/fixed',
                '/opt:ref', f'/out:{executable}', f'/libpath:{libraries}', str(paths[POINT]), str(paths[fixture]), 'kernel32.lib'],
                cwd=ROOT, capture_output=True, text=True, encoding='latin-1')
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            result = subprocess.run([str(executable), str(image)], capture_output=True, text=True, timeout=30)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertIn('Bike contacts: 13056 allocation, capacity, layout, removal and failure cases match', result.stdout)
            print('%d strict provider/caller checks, %d complete partial fingerprints; %s' %
                  (strict_count, partial_count, result.stdout.strip()))


# --- bike_math: Bike's real focus-point caller uses naturally emitted canonical vector COMDATs.
EXE = Path(os.environ.get('MCM2_EXE', ROOT / 'work/game/mcm2.exe'))
VECTORS = (
    ('??0Vec3@@QAE@MMM@Z', 0x404e60, 25),
    ('??H@YA?AUVec3@@ABU0@0@Z', 0x421cb0, 69),
    ('??G@YA?AUVec3@@ABU0@0@Z', 0x421d00, 69),
)


@unittest.skipUnless(os.environ.get('VC6_ROOT') and EXE.is_file(),
                     'requires authentic VC6_ROOT and private retail EXE')
class BikeMathConnectionTests(unittest.TestCase):
    def test_complete_caller_and_canonical_comdat_providers(self):
        expected = json.loads((ROOT / 'config/private_bundle_expected.json').read_text())
        self.assertEqual(sha256_file(EXE), expected['mcm2_sha256'])
        retail = PEImage(EXE)
        sources = ('src/krusty2/Bike.cpp', 'src/krusty2/CollisionObject.cpp')
        with tempfile.TemporaryDirectory(prefix='mcm2-bike-math-') as directory:
            objects = {}
            for source in sources:
                output = Path(directory) / (Path(source).stem + '.obj')
                result = subprocess.run([
                    sys.executable, str(ROOT / 'tools/compile.py'), str(ROOT / source),
                    '-o', str(output), '--vc6-root', os.environ['VC6_ROOT'],
                    '--profile', 'vc6_o2_mt', '--include', str(ROOT / 'src/krusty2'),
                ], cwd=ROOT, capture_output=True, text=True, encoding='latin-1',
                    env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                objects[source] = CoffObject(output)

            # Both actual TUs emit the same complete inline COMDAT implementations.
            # Nothing supplies a second body under the former Bike-specific names.
            for source, obj in objects.items():
                for symbol, address, size in VECTORS:
                    entry = obj.find_symbol(symbol)
                    self.assertEqual(entry.function_size, size)
                    self.assertTrue(obj.sections[entry.section_number - 1].characteristics & 0x1000)
                    result = compare(retail, obj, symbol, address, size,
                                     ROOT / Path(source).with_suffix('.bindings.json'))
                    self.assertTrue(result['strict_exact'], result)

            obj = objects[sources[0]]
            self.assertFalse(any('BikeOolVec3' in s.name or 'BikeVec3Add@@' in s.name
                                 for s in obj.symbols))
            caller = obj.find_symbol('?ComputeRotationPivot@Bike@@UAEPAUVec3@@PAU2@M@Z')
            calls = [obj.symbol_by_index[r.symbol_index].name for r in obj.relocations
                     if r.section_number == caller.section_number and r.type == 0x14
                     and caller.value <= r.virtual_address < caller.value + caller.function_size]
            for symbol, _, _ in VECTORS:
                self.assertIn(symbol, calls)
            matched = 0
            manifest = ROOT / 'src/krusty2/targets.json'
            for target in json.loads(manifest.read_text()):
                if ((manifest.parent / target['source']).resolve() != ROOT / sources[0]
                        or target.get('expect', 'exact') != 'exact'):
                    continue
                result = compare(retail, obj, target['candidate_symbol_contains'],
                                 int(target['target_va'], 0), target['target_size'],
                                 manifest.parent / target['bindings'])
                self.assertTrue(result['strict_exact'], result)
                matched += 1
            self.assertGreaterEqual(matched, 51)


# --- bike_modifier: Existing modifier providers retain model and modifier receiver boundaries.
SOURCES = ('src/krusty2/KrustyBike.cpp',
           'src/krusty2/GhostMod.cpp', 'src/krusty2/MorphBastardModifier.cpp',
           'src/krusty2/D3DIMSoultreeModifier.cpp', 'src/krusty2/D3DIMSoulTree.cpp')
NATIVE = ((SOURCES[1], 'void GhostMod1::StartFade(', '?StartFade@GhostMod1@@', 0x47bbf0, 46),
          (SOURCES[3], 'void D3DIMSoultreeModifier::AddObject(', '?AddObject@D3DIMSoultreeModifier@@', 0x4452f0, 104),
          (SOURCES[3], 'void D3DIMSoultreeModifier::RemoveObject(', '?RemoveObject@D3DIMSoultreeModifier@@', 0x445360, 115),
          (SOURCES[4], 'void D3DIMSoultreeObject::AddModifier(', '?AddModifier@D3DIMSoultreeObject@@', 0x444d80, 84),
          (SOURCES[4], 'void D3DIMSoultreeObject::RemoveModifier(', '?RemoveModifier@D3DIMSoultreeObject@@', 0x444de0, 145),
          (SOURCES[4], 'void D3DIMSoultreeObject::AddSecondModifier(', '?AddSecondModifier@D3DIMSoultreeObject@@', 0x444eb0, 84),
          (SOURCES[4], 'void D3DIMSoultreeObject::RemoveSecondModifier(', '?RemoveSecondModifier@D3DIMSoultreeObject@@', 0x444f10, 145))
# Near misses pinned in tests/pins.json as resolved:SOURCE:0xVA.
BIKE_MODIFIER_PARTIAL = [
    ('src/krusty2/KrustyBike.cpp', 'IsSpeedGainBelowLimit@KrustyBike', 4790688, 229),
    ('src/krusty2/KrustyBike.cpp', 'FindPlacement@KrustyBike', 4791568, 1296),
    ('src/krusty2/KrustyBike.cpp', 'SendStateDelta@KrustyBike', 4795088, 2315),
    ('src/krusty2/KrustyBike.cpp', 'InterpolateNetworkState@KrustyBike', 4798048, 8545),
    ('src/krusty2/KrustyBike.cpp', 'UpdateRiderPose@KrustyBike', 4779680, 2920),
    ('src/krusty2/KrustyBike.cpp', 'SelectRiderPose@KrustyBike', 4776928, 2744),
]


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires native VC6 and the private retail image')
class BikeModifierConnectionsTests(unittest.TestCase):
    def test_complete_providers_callers_and_native_boundaries(self):
        import capstone
        image = Path(os.environ['MCM2_EXE'])
        self.assertEqual(hashlib.sha256(image.read_bytes()).hexdigest(),
                         json.loads((ROOT / 'config/private_bundle_expected.json').read_text())['mcm2_sha256'])
        retail = PEImage(image)
        for table, name, game_offset in ((0x553d70, b'.?AVGhostMod1@@', 0),
                (0x555230, b'.?AVMorphBastardModifier@@', 0),
                (0x5513ec, b'.?AVD3DIMSoultreeObject@@', 12)):
            col, = struct.unpack('<I', retail.bytes_at_va(table - 4, 4))
            _, offset, _, td, hierarchy = struct.unpack('<5I', retail.bytes_at_va(col, 20))
            self.assertEqual(offset, 0)
            self.assertEqual(retail.bytes_at_va(td + 8, 48).split(b'\0')[0], name)
            _, _, count, array = struct.unpack('<4I', retail.bytes_at_va(hierarchy, 16))
            bases = {}
            for pointer in struct.unpack('<' + 'I' * count, retail.bytes_at_va(array, count * 4)):
                td, _, mdisp, pdisp, vdisp, _ = struct.unpack('<2I3iI', retail.bytes_at_va(pointer, 24))
                bases[retail.bytes_at_va(td + 8, 48).split(b'\0')[0]] = (mdisp, pdisp, vdisp)
            self.assertEqual(bases[b'.?AVGameObject@@'], (game_offset, -1, 0))
        decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        decoder.detail = True
        code = list(decoder.disasm(retail.bytes_at_va(0x48fc80, 5384), 0x48fc80))
        calls = [i.operands[0].imm for i in code if i.mnemonic == 'call' and i.operands[0].type == capstone.x86.X86_OP_IMM]
        for address in (0x47bb20, 0x4a3150, 0x444eb0):
            self.assertEqual(calls.count(address), 1)
        pushes = [i.operands[0].imm for i in code if i.mnemonic == 'push' and i.operands[0].type == capstone.x86.X86_OP_IMM]
        self.assertIn(0x48, pushes)
        self.assertIn(0x58, pushes)
        with tempfile.TemporaryDirectory(prefix='mcm2-bike-modifier-') as directory:
            output = Path(directory)
            extracted = []
            for source in dict.fromkeys(row[0] for row in NATIVE):
                path = output / Path(source).name
                header = (ROOT / source).with_suffix('.h')
                path.write_text('#include "' + header.as_posix() + '"\n#include "' +
                    (ROOT / 'src/krusty2/D3DIMSoultreeModifier.h').as_posix() + '"\n#include "' +
                    (ROOT / 'src/krusty2/DebugAlloc.h').as_posix() + '"\n'
                    '#define GHOST_MOD_NONE 3.402823466e+38F\n' + '\n\n'.join(
                        bike_modifier_function_text((ROOT / source).read_text(), row[1]) for row in NATIVE if row[0] == source))
                extracted.append((source, str(path)))
            fixtures = ('tests/fixtures/bike_modifier_routes.cpp', 'tests/fixtures/bike_modifier_layouts.cpp')
            objects, paths = {}, {}
            for number, source in enumerate((*SOURCES, *(p for _, p in extracted), *fixtures)):
                path = output / ('unit%d.obj' % number)
                args = [sys.executable, str(ROOT / 'tools/compile.py'), str(ROOT / source), '-o', str(path),
                        '--vc6-root', os.environ['VC6_ROOT'], '--profile', 'vc6_o2_mt']
                if '/krusty2/' in source or '/physics/' in source or source == fixtures[1]:
                    args += ['--include', str(ROOT / 'src/krusty2')]
                result = subprocess.run(args, cwd=ROOT, capture_output=True, text=True, encoding='latin1',
                                        env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                objects[source], paths[source] = CoffObject(path), path
            for source, path in extracted:
                binding = (ROOT / source).with_suffix('.bindings.json')
                for _, _, symbol, va, size in (row for row in NATIVE if row[0] == source):
                    for obj in (objects[source], objects[path]):
                        entry = obj.find_symbol(symbol)
                        self.assertEqual((entry.function_size, entry.extent_source), (size, 'coff_function_aux'))
                        self.assertTrue(compare(retail, obj, symbol, va, size, binding)['strict_exact'], symbol)
            for source, symbol, va, size in ((SOURCES[1], '??0GhostMod1@@QAE@H@Z', 0x47bb20, 33),
                    (SOURCES[2], '??0MorphBastardModifier@@QAE@H@Z', 0x4a3150, 48)):
                self.assertTrue(compare(retail, objects[source], symbol, va, size,
                                       (ROOT / source).with_suffix('.bindings.json'))['strict_exact'])
            imports = {s.name for s in objects[SOURCES[0]].symbols if s.section_number == 0}
            wanted = ('??0GhostMod1@@', '??0MorphBastardModifier@@', '?StartFade@GhostMod1@@',
                      '?AddModifier@D3DIMSoultreeObject@@', '?RemoveModifier@D3DIMSoultreeObject@@',
                      '?AddSecondModifier@D3DIMSoultreeObject@@')
            for name in wanted:
                self.assertEqual(sum(s.startswith(name) for s in imports), 1)
            self.assertFalse(any('Modifier@KbXform' in s or 'StartFade@KbObj128' in s or
                                 '??0KbGhostMod' in s or '??0KbMorphMod' in s for s in imports))
            self.assertTrue(any(s.startswith('?LoadParameterFile@MorphBastardModifier@@') for s in imports))
            for name in ('_GhostPrimary', '_MorphPrimary'):
                self.assertEqual(objects[fixtures[1]].symbol_extent(objects[fixtures[1]].find_symbol(name)),
                                 (bytes.fromhex('8b442404c3'), 5, []))
            cases = [(c['source'], c['symbol'], int(c['target_va'], 0), c['target_size'], c['bindings'])
                     for c in CASES if c['source'] in SOURCES]
            for manifest in ('src/krusty2/targets.json',):
                for target in json.loads((ROOT / manifest).read_text()):
                    if 'source' not in target or not target.get('bindings'): continue
                    source = (Path(manifest).parent / target['source']).as_posix()
                    if source in SOURCES:
                        cases.append((source, target['candidate_symbol_contains'], int(target['target_va'], 0),
                                      target['target_size'], (Path(manifest).parent / target['bindings']).as_posix()))
            partial = set(BIKE_MODIFIER_PARTIAL)
            strict = preserved = 0
            for source, symbol, va, size, binding in dict.fromkeys(cases):
                result = compare(retail, objects[source], symbol, va, size, ROOT / binding)
                key = (source, symbol, va, size)
                if key not in partial:
                    self.assertTrue(result['strict_exact'], key); strict += 1
                else:
                    with patch('mcm2tool.resolved_match.compare_bytes',
                               lambda original, candidate: {'digest': hashlib.sha256(candidate).hexdigest()}):
                        resolved = match_object(objects[source], symbol, va, b'',
                            {k: int(v, 0) for k, v in json.loads((ROOT / binding).read_text()).items()})
                    check_pin(self, pin_key('resolved', source, va), near_miss(result, resolved['digest'])); preserved += 1
            check_pin(self, 'case_count:tests/test_bike_connections.py:bike_modifier', preserved)
            compiler = Path(os.environ['VC6_ROOT'])
            linker = find_child_ci(find_vc6_bin(compiler), 'link.exe')
            libraries = find_child_ci(infer_vc98_root(compiler), 'lib')
            executable = output / 'modifiers.exe'
            result = subprocess.run([str(linker), '/nologo', '/subsystem:console', f'/out:{executable}',
                f'/libpath:{libraries}', *(str(paths[p]) for _, p in extracted),
                *(str(paths[p]) for p in fixtures), 'kernel32.lib'], cwd=ROOT, capture_output=True,
                text=True, encoding='latin1')
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            result = subprocess.run([str(executable)], capture_output=True, text=True, timeout=30)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertIn('Bike modifiers: 3712 attachment, removal and fade boundary cases passed', result.stdout)
            print('%d strict checks, %d complete partial fingerprints, 14 dual-strict body checks; %s' %
                  (strict, preserved, result.stdout.strip()))


# --- bike_motion: Bike rider-motion provider and existing TU-local zero-vector connections.
CALLERS = ('src/krusty2/KrustyBike.cpp',)
MOTION = 'src/krusty2/Motnctrl.cpp'
PROVIDERS = (*OLD_PROVIDERS,
    ('void Character::ApplyFullPoseList(', '?ApplyFullPoseList@Character@@QAEXPAUMotionPoseList@@PBH@Z', 0x4a8ac0, 59),
    ('void Character::ApplyRestPose(', '?ApplyRestPose@Character@@QAEXXZ', 0x4a8b00, 15))
CONNECTED = (PROVIDERS[1], PROVIDERS[3], PROVIDERS[5])


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires authentic native VC6 and the private retail image')
class BikeMotionConnectionsTests(unittest.TestCase):
    def test_complete_callers_motion_closure_and_local_storage(self):
        import capstone
        image = Path(os.environ['MCM2_EXE']).resolve()
        self.assertEqual(hashlib.sha256(image.read_bytes()).hexdigest(),
                         '31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874')
        retail = PEImage(image)
        decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        decoder.detail = True
        classes = {c.name: c for c in parse_rtti(retail)}
        relation = next(b for b in classes['D3DIMSoultreeCharacter'].bases if b.name == 'Character')
        self.assertEqual((relation.mdisp, relation.pdisp, relation.vdisp), (0, -1, 0))
        self.assertNotEqual(next(b for b in classes['D3DIMSoultreeCharacter'].bases if b.name == 'GameObject').pdisp, -1)
        # Bike::Load constructs the rider's actual primary object; existing
        # complete caller proofs retain its subsequent store and use at +5c4.
        loader = list(decoder.disasm(retail.bytes_at_va(0x4079c0, 6745), 0x4079c0))
        self.assertEqual(sum(i.mnemonic == 'call' and i.op_str == '0x4455b0' for i in loader), 1)
        partials = {tuple(row) for row in json.loads(
            (ROOT / 'tests/fixtures/vehicle_gearbox_partials.json').read_text())['partials'] if row[0] in CALLERS}
        with tempfile.TemporaryDirectory(prefix='mcm2-bike-motion-') as directory:
            output = Path(directory)
            motion_source = output / 'motion_routes.cpp'
            motion_source.write_text('#include <string.h>\n#include "Motnctrl.h"\n'
                'extern MotionManager* g_pMotionManager;\n' + '\n\n'.join(
                bike_motion_function_text((ROOT / MOTION).read_text(), signature) for signature, _, _, _ in PROVIDERS))
            zero_source = output / 'bike_zero.cpp'
            zero_source.write_text('#include "KrustyBike.h"\n#include "Math3D.h"\n' +
                bike_motion_function_text((ROOT / CALLERS[0]).read_text(), 'Vec3 KrustyBike::ComputeDriveTorque(') +
                '\nextern "C" const Vec3* BikeLocalZero() { return &kVec3Zero; }\n')
            fixture = 'tests/fixtures/bike_motion_routes.cpp'
            paths, objects = {}, {}
            for index, source in enumerate((*CALLERS, MOTION, str(motion_source), str(zero_source), fixture)):
                obj = output / ('unit%d.obj' % index)
                result = subprocess.run([sys.executable, str(ROOT / 'tools/compile.py'), str(ROOT / source),
                    '-o', str(obj), '--vc6-root', os.environ['VC6_ROOT'], '--profile', 'vc6_o2_mt',
                    '--include', str(ROOT / 'src/krusty2')], cwd=ROOT, capture_output=True, text=True,
                    encoding='latin1', env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                paths[source], objects[source] = obj, CoffObject(obj)
            for _, symbol, va, size in PROVIDERS:
                for source in (MOTION, str(motion_source)):
                    obj = objects[source]
                    self.assertEqual((obj.find_symbol(symbol).function_size, obj.find_symbol(symbol).extent_source),
                                     (size, 'coff_function_aux'))
                    self.assertTrue(compare(retail, obj, symbol, va, size,
                        ROOT / 'src/krusty2/Motnctrl.bindings.json')['strict_exact'], symbol)
            for source in (*CALLERS, str(zero_source)):
                obj = objects[source]
                binding = ROOT / (CALLERS[0] if source == str(zero_source) else source)
                binding = binding.with_suffix('.bindings.json')
                self.assertTrue(compare(retail, obj, '_$E1', 0x4911a0, 60, binding)['strict_exact'])
                zero = obj.find_symbol('_kVec3Zero')
                section = obj.sections[zero.section_number - 1]
                self.assertEqual(zero.storage_class, 3)
                self.assertEqual(section.name, '.bss')
                self.assertTrue(section.characteristics & 0x80000000)  # writable, initialized at startup
                initializer = obj.find_symbol('_$E1')
                _, _, relocs = obj.symbol_extent(initializer)
                self.assertEqual([(r.virtual_address - initializer.value, obj.symbol_by_index[r.symbol_index].name)
                                  for r in relocs], [(40, '_kVec3Zero'), (46, '_kVec3Zero'), (52, '_kVec3Zero')])
                self.assertTrue(compare(retail, obj, '_$E2', 0x491190, 5, binding)['strict_exact'])
                thunk = obj.find_symbol('_$E2')
                self.assertEqual([(r.virtual_address - thunk.value, obj.symbol_by_index[r.symbol_index].name)
                    for r in obj.symbol_extent(thunk)[2]], [(1, '_$E1')])
                self.assertEqual(sum(obj.symbol_by_index[r.symbol_index].name == '_$E2' and
                    obj.sections[r.section_number - 1].name == '.CRT$XCU' for r in obj.relocations), 1)
                self.assertFalse(any('g_kbZeroVec' in s.name for s in obj.symbols))
                self.assertTrue(compare(retail, obj, 'ComputeDriveTorque@KrustyBike', 0x491ca0, 103, binding)['strict_exact'])
            addresses = {symbol: va for _, symbol, va, _ in CONNECTED}
            rows = [r for r in gearbox_cases() if r[0] in CALLERS]
            manifest = ROOT / 'src/krusty2/targets.json'
            for target in json.loads(manifest.read_text()):
                if ((manifest.parent / target['source']).resolve() == ROOT / MOTION and target.get('bindings')
                        and target.get('expect') == 'exact'):
                    rows.append((MOTION, target['candidate_symbol_contains'], int(target['target_va'], 0),
                                 target['target_size'],
                                 (manifest.parent / target['bindings']).relative_to(ROOT).as_posix()))
            strict = preserved = 0
            calls = {}
            for source, symbol, va, size, binding in dict.fromkeys(rows):
                obj = objects[source]
                result = compare(retail, obj, symbol, va, size, ROOT / binding)
                key = (source, symbol, va, size)
                if key in partials:
                    check_pin(self, pin_key('gearbox', source, va), near_miss(result, fingerprint(obj, symbol)))
                    preserved += 1
                else:
                    self.assertTrue(result['strict_exact'], key)
                    strict += 1
                if source in CALLERS:
                    entry = obj.find_symbol(symbol)
                    _, _, relocs = obj.symbol_extent(entry)
                    connected = Counter(obj.symbol_by_index[r.symbol_index].name for r in relocs
                        if r.type == 0x14 and obj.symbol_by_index[r.symbol_index].name in addresses)
                    original = Counter(i.operands[0].imm for i in decoder.disasm(retail.bytes_at_va(va, size), va)
                        if i.mnemonic == 'call' and i.operands[0].type == capstone.x86.X86_OP_IMM)
                    for name, count in connected.items():
                        self.assertEqual(original[addresses[name]], count, key)
                        calls[(source, entry.name, name)] = count
            self.assertEqual(preserved, len(partials))
            for source, count in zip(CALLERS, (66,)):
                self.assertEqual(sum(n for (s, _, _), n in calls.items() if s == source), count)
                self.assertFalse(any(any(old in s.name for old in ('FindMotion@KbA5C4', 'SetMotion@KbA5C4',
                    'ApplyRestPose@KbA5C4')) for s in objects[source].symbols))
            compiler = Path(os.environ['VC6_ROOT'])
            executable = output / 'routes.exe'
            result = subprocess.run([str(find_child_ci(find_vc6_bin(compiler), 'link.exe')), '/nologo',
                '/subsystem:console', f'/out:{executable}', f'/libpath:{find_child_ci(infer_vc98_root(compiler), "lib")}',
                *(str(paths[key]) for key in (str(motion_source), str(zero_source), fixture)), 'kernel32.lib'],
                cwd=ROOT, capture_output=True, text=True, encoding='latin1')
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            result = subprocess.run([str(executable)], capture_output=True, text=True, timeout=30)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertEqual(result.stdout.splitlines(), [
                'Character motion: 3840 lookup, state and missing-name cases passed',
                'Bike rest pose: 576 actual helper and callback cases passed',
                'Bike motion handles: 256 direct pointer round trips passed',
                'Bike local zero: 256 actual caller storage and return guards passed'])
            print('%d strict bodies, %d complete partial fingerprints, 41 production motion calls; 4928 native cases passed' % (strict, preserved))


# --- bike_network: KrustyBike's actual transport, recorder and race-owner call boundaries.
BIKE_NETWORK_PROVIDERS = (
    ('Net', 'NetworkInterface::Send', '?Send@NetworkInterface@@', 0x4ac830, 145, 20),
    ('recorder', 'VCRInterface::QueueRecord', '?QueueRecord@VCRInterface@@', 0x4e8720, 240, 16),
    ('EventManager', 'EventManager::FindRaceMode', '?FindRaceMode@EventManager@@', 0x45d2b0, 53, 0))


def function_text(source, name):
    text = source.read_text()
    match = re.search(r'^[^\n;{}]*\b' + re.escape(name) + r'\([^;{}]*\)\s*\{', text, re.M)
    if not match:
        raise AssertionError(name)
    end, depth = match.end(), 1
    while depth:
        depth += (text[end] == '{') - (text[end] == '}')
        end += 1
    return text[match.start():end] + '\n'


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires authentic native VC6 and the private retail image')
class BikeNetworkConnectionsTests(unittest.TestCase):
    def test_callers_complete_providers_and_native_boundaries(self):
        import capstone
        image = Path(os.environ['MCM2_EXE']).resolve()
        self.assertEqual(hashlib.sha256(image.read_bytes()).hexdigest(),
                         '31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874')
        retail = PEImage(image)
        decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        decoder.detail = True
        classes = {c.name: c for c in parse_rtti(retail)}
        for derived, base in (('KrustyVCR', 'VCRInterface'), ('VCRInterface', 'GameObject'),
                              ('EventManager', 'GameObject'), ('NetworkInterface', 'NetworkInterface')):
            relation = next(b for b in classes[derived].bases if b.name == base)
            self.assertEqual((relation.mdisp, relation.pdisp, relation.vdisp), (0, -1, 0))
        partials = {tuple(row) for row in json.loads(
            (ROOT / 'tests/fixtures/vehicle_gearbox_partials.json').read_text())['partials']
            if row[0] in CALLERS}
        with tempfile.TemporaryDirectory(prefix='mcm2-bike-network-') as directory:
            output = Path(directory)
            paths, objects = {}, {}
            def compile_source(source, key):
                obj = output / ('unit%d.obj' % len(paths))
                result = subprocess.run([sys.executable, str(ROOT / 'tools/compile.py'), str(source),
                    '-o', str(obj), '--vc6-root', os.environ['VC6_ROOT'], '--profile', 'vc6_o2_mt',
                    '--include', str(ROOT / 'src/krusty2')], cwd=ROOT, capture_output=True,
                    text=True, encoding='latin1', env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                paths[key], objects[key] = obj, CoffObject(obj)
            for source in (*CALLERS, *(f'src/krusty2/{p[0]}.cpp' for p in BIKE_NETWORK_PROVIDERS),
                           'src/krusty2/VCR.cpp', 'tests/fixtures/bike_network_layout.cpp',
                           'tests/fixtures/bike_network_boundaries.cpp'):
                compile_source(ROOT / source, source)
            addresses = {}
            for stem, name, symbol, va, size, popped in BIKE_NETWORK_PROVIDERS:
                source = ROOT / f'src/krusty2/{stem}.cpp'
                headers = [stem + '.h']
                if stem == 'recorder':
                    headers += ['VCR.h']
                if stem == 'EventManager':
                    headers += ['TrackGame.h']
                if stem == 'Net':
                    headers += ['NetMessageType.h']
                extracted = output / (stem + '.cpp')
                extracted.write_text('#define WIN32_LEAN_AND_MEAN\n#include <string.h>\n' + ''.join(
                    '#include "%s"\n' % (ROOT / 'src/krusty2' / header).as_posix()
                    for header in headers) + function_text(source, name))
                compile_source(extracted, stem)
                for key in (stem, f'src/krusty2/{stem}.cpp'):
                    obj = objects[key]
                    entry = obj.find_symbol(symbol)
                    self.assertEqual((entry.function_size, entry.extent_source), (size, 'coff_function_aux'))
                    self.assertTrue(compare(retail, obj, symbol, va, size,
                        source.with_suffix('.bindings.json'))['strict_exact'], key)
                    addresses[entry.name] = va
                instructions = list(decoder.disasm(retail.bytes_at_va(va, size), va))
                self.assertEqual(sum(i.size for i in instructions), size)
                returns = [i for i in instructions if i.mnemonic == 'ret']
                self.assertTrue(returns)
                self.assertTrue(all((i.operands[0].imm if i.operands else 0) == popped for i in returns))
            rows = [row for row in gearbox_cases() if row[0] in CALLERS]
            rows += [(c['source'], c['symbol'], int(c['target_va'], 0), c['target_size'], c['bindings'])
                     for c in CASES if c['source'] in
                     {f'src/krusty2/{p[0]}.cpp' for p in BIKE_NETWORK_PROVIDERS} | {'src/krusty2/VCR.cpp'}]
            strict = preserved = 0
            calls = Counter()
            for source, symbol, va, size, binding in dict.fromkeys(rows):
                obj = objects[source]
                result = compare(retail, obj, symbol, va, size, ROOT / binding)
                key = (source, symbol, va, size)
                if key in partials:
                    check_pin(self, pin_key('gearbox', source, va), near_miss(result, fingerprint(obj, symbol)))
                    preserved += 1
                else:
                    self.assertTrue(result['strict_exact'], key)
                    strict += 1
                if source in CALLERS:
                    entry = obj.find_symbol(symbol)
                    _, _, relocs = obj.symbol_extent(entry)
                    connected = Counter(obj.symbol_by_index[r.symbol_index].name for r in relocs
                        if r.type == 0x14 and obj.symbol_by_index[r.symbol_index].name in addresses)
                    original = Counter(i.operands[0].imm for i in decoder.disasm(retail.bytes_at_va(va, size), va)
                        if i.mnemonic == 'call' and i.operands[0].type == capstone.x86.X86_OP_IMM)
                    for name, count in connected.items():
                        self.assertEqual(original[addresses[name]], count, key)
                    # A symbol can occur more than once in the target manifests.
                    for name, count in connected.items():
                        calls[(source, entry.name, name)] = count
            self.assertEqual(preserved, len(partials))
            self.assertEqual(sum(n for (s, _, _), n in calls.items() if s == CALLERS[0]), 12)
            for source in CALLERS:
                self.assertFalse(any(any(old in s.name for old in
                    ('Send@KbGameCfg', 'QueueRecord@KbRecorder', 'FindRaceMode@KbSession'))
                    for s in objects[source].symbols))
            # Actual setter forwards the recorder's primary pointer unchanged.
            setter = list(decoder.disasm(retail.bytes_at_va(0x496e20, 16), 0x496e20))
            self.assertEqual([(i.mnemonic, i.op_str) for i in setter[:3]],
                             [('mov', 'eax, dword ptr [esp + 4]'),
                              ('mov', 'dword ptr [ecx + 0x13fc], eax'), ('ret', '4')])
            # The collision-record caller deliberately queues one byte even
            # though its preceding transport call passes a twelve-byte packet.
            packet_call = list(decoder.disasm(retail.bytes_at_va(0x49264b, 18), 0x49264b))
            self.assertEqual([(i.mnemonic, i.op_str) for i in packet_call],
                [('lea', 'edx, [esp + 8]'), ('push', '1'), ('push', 'edx'), ('push', 'eax'),
                 ('push', '0x87'), ('call', '0x4e8720')])
            compiler = Path(os.environ['VC6_ROOT'])
            executable = output / 'boundaries.exe'
            result = subprocess.run([str(find_child_ci(find_vc6_bin(compiler), 'link.exe')), '/nologo',
                '/subsystem:console', f'/out:{executable}', f'/libpath:{find_child_ci(infer_vc98_root(compiler), "lib")}',
                *(str(paths[key]) for key in ('Net', 'recorder', 'EventManager', 'src/krusty2/VCR.cpp',
                    'tests/fixtures/bike_network_layout.cpp', 'tests/fixtures/bike_network_boundaries.cpp')),
                'kernel32.lib'], cwd=ROOT, capture_output=True, text=True, encoding='latin1')
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            result = subprocess.run([str(executable)], capture_output=True, text=True, timeout=30)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertEqual(result.stdout.strip(), 'Bike network: 4896 native send, recorder and race-owner cases passed')
            print('%d strict bodies, %d complete partial fingerprints, eight production calls; %s' %
                  (strict, preserved, result.stdout.strip()))


# --- bike_node: Bike model views join existing scene-node providers without changing bodies.
BIKE_NODE_SOURCES = ('src/krusty2/Bike.cpp', 'src/krusty2/KrustyBike.cpp',
           'src/krusty2/soultree.cpp')
FIND = '?FindByName@SoultreeObject@@QAEPAV1@PBD@Z'
BOUNDS = '?GetSubtreeBounds@SoultreeObject@@QAEXPAUVec3@@0@Z'
MATRIX = '?SetMatrixIn@SoultreeObject@@QAEXPAV1@PAUMatrix4@@@Z'
# Complete relocation-resolved bodies captured before connecting these callers, pinned
# in tests/pins.json as resolved:SOURCE:0xVA. They preserve existing nonexact
# bodies, not establish retail byte identity.
BIKE_NODE_PARTIAL = [
    ('src/krusty2/Bike.cpp', 'ApplyCollisionEvent@Bike', 4215184, 2874),
    ('src/krusty2/Bike.cpp', 'DistributeContactForce@Bike', 4219072, 1678),
    ('src/krusty2/Bike.cpp', 'SelectRiderPose@Bike', 4221664, 2396),
    ('src/krusty2/Bike.cpp', 'UpdateRiderPose@Bike', 4224064, 485),
    ('src/krusty2/Bike.cpp', 'ComputeSlideAngle@Bike', 4243456, 1015),
    ('src/krusty2/Bike.cpp', 'IntegrateSteerTorque@Bike', 4236576, 2272),
    ('src/krusty2/Bike.cpp', 'LoadBike@Bike', 4225472, 6745),
    ('src/krusty2/soultree.cpp', 'SetMatrixIn', 5224640, 1096),
    ('src/krusty2/KrustyBike.cpp', 'IsSpeedGainBelowLimit@KrustyBike', 4790688, 229),
    ('src/krusty2/KrustyBike.cpp', 'FindPlacement@KrustyBike', 4791568, 1296),
    ('src/krusty2/KrustyBike.cpp', 'SendStateDelta@KrustyBike', 4795088, 2315),
    ('src/krusty2/KrustyBike.cpp', 'InterpolateNetworkState@KrustyBike', 4798048, 8545),
    ('src/krusty2/KrustyBike.cpp', 'UpdateRiderPose@KrustyBike', 4779680, 2920),
]


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires native VC6 and the private retail image')
class BikeNodeConnectionsTests(unittest.TestCase):
    def test_actual_callers_providers_and_all_partial_bodies(self):
        import capstone
        reference = Path(os.environ['MCM2_EXE'])
        expected = json.loads((ROOT / 'config/private_bundle_expected.json').read_text())
        self.assertEqual(hashlib.sha256(reference.read_bytes()).hexdigest(), expected['mcm2_sha256'])
        retail = PEImage(reference)
        # The real rendered node's primary SoultreeObject pointer is unchanged;
        # its GameObject pointer is distinct and must not cross this boundary.
        for locator, offset in ((0x55b2b8, 0), (0x55b248, 0xc)):
            _, actual, _, descriptor, _ = struct.unpack('<5I', retail.bytes_at_va(locator, 20))
            self.assertEqual(actual, offset)
            self.assertEqual(retail.bytes_at_va(descriptor + 8, 40).split(b'\0')[0], b'.?AVD3DIMSoultreeObject@@')
        decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        decoder.detail = True
        instructions = list(decoder.disasm(retail.bytes_at_va(0x4079c0, 6745), 0x4079c0))
        self.assertEqual(sum(i.size for i in instructions), 6745)
        decoded = {i.address: i for i in instructions}
        self.assertEqual(decoded[0x407c6c].mnemonic, 'call')
        self.assertEqual(decoded[0x407c6c].operands[0].imm, 0x4455b0)
        self.assertEqual(decoded[0x407c84].op_str, 'dword ptr [ebp + 0x5c4], eax')

        with tempfile.TemporaryDirectory(prefix='mcm2-bike-nodes-') as directory:
            objects = {}
            fixture = 'tests/fixtures/bike_node_layout.cpp'
            for source in (*BIKE_NODE_SOURCES, fixture):
                path = Path(directory) / (Path(source).stem + '.obj')
                result = subprocess.run([sys.executable, str(ROOT / 'tools/compile.py'), str(ROOT / source),
                    '-o', str(path), '--vc6-root', os.environ['VC6_ROOT'], '--profile', 'vc6_o2_mt',
                    '--include', str(ROOT / 'src/krusty2')], cwd=ROOT, capture_output=True,
                    text=True, encoding='latin-1', env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                objects[source] = CoffObject(path)
            provider = objects[BIKE_NODE_SOURCES[2]]
            for symbol, va, extent in ((FIND, 0x4fdae0, 84), (BOUNDS, 0x4fe850, 74)):
                entry = provider.find_symbol(symbol)
                self.assertEqual((entry.function_size, entry.extent_source), (extent, 'coff_function_aux'))
                self.assertTrue(compare(retail, provider, symbol, va, extent,
                                       ROOT / 'src/krusty2/soultree.bindings.json')['strict_exact'])
            # SetMatrixIn and its transpose COMDAT moved in from samples/physics/helpers/SoultreeMatrix.cpp.
            matrix = provider
            self.assertGreater(matrix.find_symbol(MATRIX).section_number, 0)
            # Matrix body remains reviewed nonexact (its PARTIAL row pins its size and
            # body); test_soultree_transform_behavior independently executes it against
            # retail in 86,016 scenarios.
            transpose = matrix.find_symbol('TransposeRotation3x3')
            body, extent, relocations = matrix.symbol_extent(transpose)
            self.assertEqual((body, extent, relocations), (retail.bytes_at_va(0x4fefb0, 41), 41, []))
            retired = {'?FindByName@BikeA1A0@@QAEHPBD@Z',
                       '?GetSubtreeBounds@BikeA1A0@@QAEXPAUVec3@@0@Z',
                       '?SetMatrixIn@BikeA1A0@@QAEXHPAUMatrix4@@@Z'}
            for source, required in ((BIKE_NODE_SOURCES[0], {FIND, BOUNDS, MATRIX}),
                                     (BIKE_NODE_SOURCES[1], {MATRIX})):
                obj = objects[source]
                imports = {s.name for s in obj.symbols if s.storage_class == 2 and s.section_number == 0}
                self.assertTrue(required <= imports, (source, required - imports))
                self.assertFalse(retired & imports, source)
                calls = {obj.symbol_by_index[r.symbol_index].name for r in obj.relocations if r.type == 0x14}
                self.assertTrue(required <= calls, source)
            probe = objects[fixture]
            entry = probe.find_symbol('?RiderModel@@YAPAVSoultreeObject@@PAVD3DIMSoultreeCharacter@@@Z')
            body, extent, relocations = probe.symbol_extent(entry)
            self.assertEqual(body, bytes.fromhex('8b4424048b80a0010000c3'))
            self.assertEqual(relocations, [])
            cases = []
            for base in ('src/krusty2', 'samples/physics'):
                for manifest in (ROOT / base).rglob('targets.json'):
                    for target in json.loads(manifest.read_text()):
                        if 'source' not in target:
                            continue
                        source = (manifest.parent / target['source']).resolve().relative_to(ROOT).as_posix()
                        if source in BIKE_NODE_SOURCES and target.get('expect') != 'partial' and target.get('bindings'):
                            cases.append((source, target['candidate_symbol_contains'], int(target['target_va'], 0),
                                          target['target_size'], manifest.parent / target['bindings']))
            for source, symbol, va, size, bindings in dict.fromkeys(cases):
                self.assertTrue(compare(retail, objects[source], symbol, va, size, bindings)['strict_exact'],
                                (source, symbol))
            self.assertGreaterEqual(len(dict.fromkeys(cases)), 189)
            for source, symbol, va, size in BIKE_NODE_PARTIAL:
                bindings_path = (ROOT / source).with_suffix('.bindings.json')
                obj = objects[source]
                result = compare(retail, obj, symbol, va, size, bindings_path)
                bindings = {key: int(value, 0) for key, value in json.loads(bindings_path.read_text()).items()}
                with patch('mcm2tool.resolved_match.compare_bytes',
                           lambda original, candidate: {'digest': hashlib.sha256(candidate).hexdigest()}):
                    resolved = match_object(obj, symbol, va, b'', bindings)
                check_pin(self, pin_key('resolved', source, va), near_miss(result, resolved['digest']))


# --- bike_text: Complete bike text callers, emitted providers, and bounded native ownership.
BIKE_TEXT_PROVIDERS = (
    ('TrackOverlay', 'TextQueueMessage::TextQueueMessage(const char* text, float duration)', '??0TextQueueMessage@@QAE@PBDM@Z', 0x51b200, 68),
    ('TrackOverlay', 'TextQueueMessage::TextQueueMessage(const TextQueueMessage& other)', '??0TextQueueMessage@@QAE@ABV0@@Z', 0x51b250, 74),
    ('TrackOverlay', 'void TextQueueOverlay::ReplaceHeadMessage(TextQueueMessage* message)', '?ReplaceHeadMessage@TextQueueOverlay@@', 0x51b540, 146),
    ('EventManager', 'TextQueueOverlay* EventManager::FindTextQueue()', '?FindTextQueue@EventManager@@', 0x45d340, 78),
    ('trkgame', 'int TrackGame::LoadResourceString(int id, char* buffer, int size)', '?LoadResourceString@TrackGame@@', 0x521970, 189))


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires authentic native VC6 and the private retail image')
class BikeTextConnectionsTests(unittest.TestCase):
    def test_complete_callers_providers_and_native_text_boundaries(self):
        import capstone
        image = Path(os.environ['MCM2_EXE']).resolve()
        self.assertEqual(hashlib.sha256(image.read_bytes()).hexdigest(),
                         '31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874')
        retail = PEImage(image)
        decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        decoder.detail = True
        classes = {c.name: c for c in parse_rtti(retail)}
        for derived, base in (('TextQueueOverlay', 'GameObject'), ('EventManager', 'GameObject'), ('TrackGame', 'Game')):
            relation = next(b for b in classes[derived].bases if b.name == base)
            self.assertEqual((relation.mdisp, relation.pdisp, relation.vdisp), (0, -1, 0))
        creation = {i.address: (i.mnemonic, i.op_str) for i in decoder.disasm(
            retail.bytes_at_va(0x4e0ade, 0x58), 0x4e0ade)}
        for address, instruction in {0x4e0af8: ('call', '0x51b2a0'),
            0x4e0b14: ('mov', 'dword ptr [esi + 0x6c], eax'), 0x4e0b28: ('call', '0x51b320'),
            0x4e0b2f: ('mov', 'dword ptr [esi + 0x6c], eax')}.items():
            self.assertEqual(creation[address], instruction)
        partials = {tuple(row) for row in json.loads(
            (ROOT / 'tests/fixtures/vehicle_gearbox_partials.json').read_text())['partials'] if row[0] in CALLERS}
        with tempfile.TemporaryDirectory(prefix='mcm2-bike-text-') as directory:
            output = Path(directory)
            paths, objects = {}, {}
            def compile_source(source, key):
                obj = output / ('unit%d.obj' % len(paths))
                result = subprocess.run([sys.executable, str(ROOT / 'tools/compile.py'), str(source),
                    '-o', str(obj), '--vc6-root', os.environ['VC6_ROOT'], '--profile', 'vc6_o2_mt',
                    '--include', str(ROOT / 'src/krusty2')], cwd=ROOT, capture_output=True,
                    text=True, encoding='latin1', env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                paths[key], objects[key] = obj, CoffObject(obj)
            provider_sources = tuple(dict.fromkeys(f'src/krusty2/{p[0]}.cpp' for p in BIKE_TEXT_PROVIDERS))
            fixtures = ('tests/fixtures/bike_text_layout.cpp', 'tests/fixtures/bike_text_boundaries.cpp')
            for source in (*CALLERS, *provider_sources, *fixtures):
                compile_source(ROOT / source, source)
            for stem in dict.fromkeys(p[0] for p in BIKE_TEXT_PROVIDERS):
                source = ROOT / f'src/krusty2/{stem}.cpp'
                target = output / (stem + '.cpp')
                prefix = '#include <stdio.h>\n#include <string.h>\n' + ''.join(
                    '#include "%s"\n' % (ROOT / 'src/krusty2' / h).as_posix()
                    for h in ('TrackGame.h', 'EventManager.h', 'RaceView.h', 'DebugAlloc.h'))
                if stem == 'trkgame':
                    prefix += 'extern "C" __declspec(dllimport) int __stdcall LoadStringA(void*,unsigned int,char*,int);\n'
                target.write_text(prefix + ''.join(extract(source, p[1]) for p in BIKE_TEXT_PROVIDERS if p[0] == stem))
                compile_source(target, stem)
            addresses = {}
            for stem, _, symbol, va, size in BIKE_TEXT_PROVIDERS:
                for key in (stem, f'src/krusty2/{stem}.cpp'):
                    obj = objects[key]
                    entry = obj.find_symbol(symbol)
                    self.assertEqual((entry.function_size, entry.extent_source), (size, 'coff_function_aux'))
                    result = compare(retail, obj, symbol, va, size, ROOT / f'src/krusty2/{stem}.bindings.json')
                    self.assertTrue(result['strict_exact'], (key, symbol, result))
                addresses[entry.name] = va
            rows = [r for r in gearbox_cases() if r[0] in CALLERS]
            rows += [(c['source'], c['symbol'], int(c['target_va'], 0), c['target_size'], c['bindings'])
                     for c in CASES if c['source'] in provider_sources]
            strict = preserved = 0
            calls = {}
            for source, symbol, va, size, binding in dict.fromkeys(rows):
                obj = objects[source]
                result = compare(retail, obj, symbol, va, size, ROOT / binding)
                key = (source, symbol, va, size)
                if key in partials:
                    check_pin(self, pin_key('gearbox', source, va), near_miss(result, fingerprint(obj, symbol)))
                    preserved += 1
                else:
                    self.assertTrue(result['strict_exact'], key)
                    strict += 1
                if source in CALLERS:
                    entry = obj.find_symbol(symbol)
                    _, _, relocs = obj.symbol_extent(entry)
                    connected = Counter(obj.symbol_by_index[r.symbol_index].name for r in relocs
                        if r.type == 0x14 and obj.symbol_by_index[r.symbol_index].name in addresses)
                    original = Counter(i.operands[0].imm for i in decoder.disasm(retail.bytes_at_va(va, size), va)
                        if i.mnemonic == 'call' and i.operands[0].type == capstone.x86.X86_OP_IMM)
                    for name, count in connected.items():
                        self.assertEqual(original[addresses[name]], count, key)
                        calls[(source, entry.name, name)] = count
            self.assertEqual(preserved, len(partials))
            for source in CALLERS:
                self.assertEqual(sum(n for (s, _, _), n in calls.items() if s == source), 18)
                self.assertFalse(any(any(old in s.name for old in ('GetStringText@KbGame', 'FindTextQueue@KbSession',
                    'ReplaceHeadMessage@KbMsgSink', '??0KbMessage@@')) for s in objects[source].symbols))
            compiler = Path(os.environ['VC6_ROOT'])
            executable = output / 'boundaries.exe'
            result = subprocess.run([str(find_child_ci(find_vc6_bin(compiler), 'link.exe')), '/nologo',
                '/subsystem:console', f'/out:{executable}', f'/libpath:{find_child_ci(infer_vc98_root(compiler), "lib")}',
                *(str(paths[key]) for key in ('TrackOverlay', 'EventManager', 'trkgame', *fixtures)),
                'kernel32.lib', 'user32.lib'], cwd=ROOT, capture_output=True, text=True, encoding='latin1')
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            result = subprocess.run([str(executable)], capture_output=True, text=True, timeout=30)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertEqual(result.stdout.strip(), 'Bike text: 4704 native message, queue, owner and resource cases passed')
            print('%d strict bodies, %d complete partial fingerprints, 18 production calls; %s' %
                  (strict, preserved, result.stdout.strip()))


# --- bike_wrecker: Native proof that Bike's real callers link to the existing Wrecker bodies.
BIKE_WRECKER_PROVIDERS = {
    '??0Wrecker@@': (0x52ff90, 261),
    '?SetupWrecker@Wrecker@@': (0x530190, 36),
    '?AddContactAnimation@Wrecker@@': (0x5305b0, 60),
    '?AddRandomAnimation@Wrecker@@': (0x5305f0, 60),
    '?AddIndexedAnimation@Wrecker@@': (0x530630, 65),
    '?AddIgnoredObject@Wrecker@@': (0x530680, 82),
    '?StartAnimatedWreck@Wrecker@@': (0x532220, 230),
    '?StartTumble@Wrecker@@': (0x532310, 372),
    '?EndWreck@Wrecker@@': (0x5327c0, 193),
    '?SetPushBox@Wrecker@@': (0x5328b0, 73),
    '?AddProbe@Wrecker@@': (0x532900, 210),
}


@unittest.skipUnless(os.environ.get('VC6_ROOT') and EXE.is_file(),
                     'requires authentic VC6_ROOT and private retail EXE')
class BikeWreckerConnectionTests(unittest.TestCase):
    def test_callers_complete_bodies_layout_and_providers(self):
        expected = json.loads((ROOT / 'config/private_bundle_expected.json').read_text())
        self.assertEqual(sha256_file(EXE), expected['mcm2_sha256'])
        retail = PEImage(EXE)
        classes = {c.name: c for c in parse_rtti(retail)}
        wrecker = classes['Wrecker']
        self.assertTrue(any(r.object_offset == 0 and 0x558e24 in r.vtables
                            for r in wrecker.vtable_records))
        for name in ('GraphicsTest', 'GameObject', 'BaseObject'):
            base = next(b for b in wrecker.bases if b.name == name)
            self.assertEqual((base.mdisp, base.pdisp), (0, -1))
        # Bike's front/rear wheel pointers are complete Tire objects. Their
        # CollisionObject base has no adjustment at the ignore-list boundary.
        base = next(b for b in classes['Tire'].bases if b.name == 'CollisionObject')
        self.assertEqual((base.mdisp, base.pdisp), (0, -1))
        sources = {
            'Bike': 'src/krusty2/Bike.cpp',
            'KrustyBike': 'src/krusty2/KrustyBike.cpp',
            'Wrecker': 'src/krusty2/wrecker.cpp',
            'layout': 'tests/fixtures/bike_wrecker_connections.cpp',
        }
        with tempfile.TemporaryDirectory(prefix='mcm2-bike-wrecker-') as directory:
            objects = {}
            for name, source in sources.items():
                path = Path(directory) / (name + '.obj')
                result = subprocess.run([
                    sys.executable, str(ROOT / 'tools/compile.py'), str(ROOT / source),
                    '-o', str(path), '--vc6-root', os.environ['VC6_ROOT'],
                    '--profile', 'vc6_o2_mt', '--include', str(ROOT / 'src/krusty2'),
                ], cwd=ROOT, capture_output=True, text=True, encoding='latin-1',
                    env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                objects[name] = CoffObject(path)
            callers = set()
            for name in ('Bike', 'KrustyBike'):
                obj = objects[name]
                callers.update(obj.symbol_by_index[r.symbol_index].name for r in obj.relocations
                               if obj.symbol_by_index[r.symbol_index].section_number == 0)
                self.assertFalse(any('BikeA604@@' in s.name or 'KbA604@@' in s.name
                                     for s in obj.symbols))
            for prefix, (address, size) in BIKE_WRECKER_PROVIDERS.items():
                provider = objects['Wrecker']
                entries = [s for s in provider.symbols if s.name.startswith(prefix)
                           and s.storage_class == 2 and s.section_number > 0]
                self.assertEqual(len(entries), 1, prefix)
                symbol = entries[0].name
                self.assertIn(symbol, callers)
                proof = compare(retail, provider, symbol, address, size,
                                ROOT / 'src/krusty2/wrecker.bindings.json')
                self.assertTrue(proof['strict_exact'], proof)
            for name, symbol, address, size in (
                ('Bike', '?CreateWrecker@Bike@@UAEXXZ', 0x409420, 1516),
                ('Bike', '?EvaluateCrash@Bike@@UAEHMMHM@Z', 0x409b30, 1374),
                ('KrustyBike', '?CreateWrecker@KrustyBike@@UAEXXZ', 0x4912d0, 624),
            ):
                proof = compare(retail, objects[name], symbol, address, size,
                                ROOT / f'src/krusty2/{name}.bindings.json')
                self.assertTrue(proof['strict_exact'], proof)
            obj = objects['layout']
            symbol = next(s for s in obj.symbols
                          if s.name == '?BikeWreckerBase@@YAPAVGameObject@@PAVWrecker@@@Z')
            section = obj.sections[symbol.section_number - 1]
            start = section.raw_ptr + symbol.value
            self.assertEqual(symbol.function_size, 5)
            self.assertEqual(obj.data[start:start + 5], bytes.fromhex('8b442404c3'))


# --- rider_motion_start: Rider motion-start joins preserve full caller objects and the primary receiver.
START='?ApplyMotionAtPhase@Character@@QAEXHM@Z'
RETIRED={'?ApplyMotionAtPhase@BikeA5C4@@QAEXHM@Z','?ApplyMotionAtPhase@KbA5C4@@QAEXHM@Z'}
# Both blend-call views preserve the complete objects under the proven Character destination.
# Values: the number of direct START calls; the complete objects are pinned in
# tests/pins.json as rider_motion_start:SOURCE.
RIDER_MOTION_START_SOURCES={
 # Emitter joins preserve every prior byte/target under the verified constructor and Spark setter names.
 'src/krusty2/Bike.cpp':3,
 # Verified collision/debug-overlay connections change only three external names.
 'src/krusty2/KrustyBike.cpp':8,
}

def view(obj, normalize_paths=()):
    """Complete sections and destinations, with known source paths made portable."""
    sections = [section for section in obj.sections if not section.name.startswith('.debug')]
    prefixes = [str(path).replace('\\', '/') + '/' for path in normalize_paths]

    def filename(data):
        value, separator, tail = data.partition(b'\0')
        text = value.decode('latin1').replace('\\', '/')
        for prefix in prefixes:
            if separator and text.lower().startswith(prefix.lower()) and text[len(prefix):] in RIDER_MOTION_START_SOURCES:
                suffix = text[len(prefix):]
                return ('source:' + suffix).encode() + separator + tail, suffix
        return data, None

    def symbol_name(symbol):
        if symbol.name.startswith('??_C@') and symbol.section_number > 0:
            section = obj.sections[symbol.section_number - 1]
            data = obj.data[section.raw_ptr + symbol.value:section.raw_ptr + section.raw_size]
            normalized, suffix = filename(data)
            if suffix:
                return normalized.split(b'\0')[0].decode()
        return symbol.name

    keys, anonymous = {}, {}
    for section in sections:
        labels = tuple(sorted((symbol_name(symbol), symbol.value) for symbol in obj.symbols
                              if symbol.section_number == section.index and
                              (symbol.storage_class == 2 or symbol.type == 32)))
        if labels:
            keys[section.index] = ('named', labels)
        else:
            ordinal = anonymous.get(section.name, 0)
            anonymous[section.name] = ordinal + 1
            keys[section.index] = ('anonymous', section.name, ordinal)
    assert len(set(keys.values())) == len(keys)

    def target(symbol):
        if symbol.section_number > 0:
            return ('defined', keys[symbol.section_number], symbol.value)
        return ('external', symbol.name, symbol.value, symbol.section_number)

    rows, filenames = [], []
    for section in sections:
        data = (obj.data[section.raw_ptr:section.raw_ptr + section.raw_size]
                if section.raw_ptr else bytes(section.raw_size))
        data, suffix = filename(data)
        if suffix:
            filenames.append((keys[section.index], suffix))
        relocations = [(relocation.virtual_address, relocation.type,
                        target(obj.symbol_by_index[relocation.symbol_index]))
                       for relocation in obj.relocations if relocation.section_number == section.index]
        rows.append((keys[section.index], section.characteristics, data.hex(), relocations))
    return sorted(rows, key=lambda row: repr(row[0])), filenames


@unittest.skipUnless(os.name=='nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires authentic native VC6 and private retail')
class RiderMotionStartConnectionsTests(unittest.TestCase):
    def test_complete_callers_primary_receiver_and_real_import(self):
        import capstone
        image=Path(os.environ['MCM2_EXE']).resolve()
        self.assertEqual(hashlib.sha256(image.read_bytes()).hexdigest(),
                         '31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874')
        retail=PEImage(image)
        word=lambda va:struct.unpack('<I',retail.bytes_at_va(va,4))[0]
        self.assertEqual(word(0x55152c),0x55b368)
        self.assertEqual(word(0x55b368+4),0)
        self.assertEqual(retail.bytes_at_va(word(0x55b368+12)+8,40).split(b'\0')[0],b'.?AVD3DIMSoultreeCharacter@@')
        character=next(c for c in parse_rtti(retail) if c.name=='D3DIMSoultreeCharacter')
        bases={b.name:(b.mdisp,b.pdisp,b.vdisp)for b in character.bases}
        self.assertEqual(bases['Character'],(0,-1,0))
        self.assertEqual(bases['GameObject'],(0,4,4))
        self.assertEqual(word(0x5514bc),0x55b328)
        self.assertEqual(word(0x55b328+4),532)
        decoder=capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_32)
        decoded={i.address:(i.mnemonic,i.op_str)for va,size in ((0x4079c0,6745),(0x48e280,339))
                 for i in decoder.disasm(retail.bytes_at_va(va,size),va)}
        for va,expected in {
            0x407c6c:('call','0x4455b0'),0x407c84:('mov','dword ptr [ebp + 0x5c4], eax'),
            0x4092f8:('mov','ecx, dword ptr [ebp + 0x670]'),0x4092fe:('push','0x3f000000'),
            0x409303:('push','ecx'),0x409304:('mov','ecx, dword ptr [ebp + 0x5c4]'),
            0x40930a:('call','0x4a8bf0'),0x48e399:('mov','ecx, dword ptr [esi + 0x6a4]'),
            0x48e39f:('push','0x3f000000'),0x48e3a4:('push','ecx'),
            0x48e3a5:('mov','ecx, dword ptr [esi + 0x5c4]'),0x48e3b5:('call','0x4a8bf0'),
        }.items():self.assertEqual(decoded[va],expected)
        with tempfile.TemporaryDirectory(prefix='mcm2-rider-start-') as directory:
            for index,(source,count) in enumerate(RIDER_MOTION_START_SOURCES.items()):
                output=Path(directory)/('unit%d.obj'%index)
                result=subprocess.run([sys.executable,str(ROOT/'tools/compile.py'),str(ROOT/source),'-o',str(output),
                    '--vc6-root',os.environ['VC6_ROOT'],'--profile','vc6_o2_mt','--include',str(ROOT/'src/krusty2')],
                    cwd=ROOT,capture_output=True,text=True,encoding='latin1',env={**os.environ,'PYTHONPATH':str(ROOT)})
                self.assertEqual(result.returncode,0,result.stdout+result.stderr)
                obj=CoffObject(output);rows,filenames=view(obj,(ROOT,))
                self.assertTrue(all(suffix in RIDER_MOTION_START_SOURCES for _,suffix in filenames))
                check_pin(self,'rider_motion_start:'+source,{'sections':len(rows),'relocations':sum(len(r[3])for r in rows),
                          'sha256':hashlib.sha256(json.dumps(rows).encode()).hexdigest()})
                imports={s.name for s in obj.symbols if s.section_number==0}
                self.assertIn(START,imports);self.assertFalse(imports&RETIRED)
                calls=[r for r in obj.relocations if not obj.sections[r.section_number-1].name.startswith('.debug')
                       and obj.symbol_by_index[r.symbol_index].name==START]
                self.assertEqual(len(calls),count);self.assertTrue(all(r.type==20 for r in calls))
                if source!='src/krusty2/Bike.cpp':
                    self.assertTrue(compare(retail,obj,'LookBackAtNearestRival',0x48e280,339,
                        ROOT/Path(source).with_suffix('.bindings.json'))['strict_exact'])
            print('One strict 339-byte caller; two complete objects, 514 sections, 2548 relocations; primary rider imports preserved')


# --- wrecker_constraint: Exact Wrecker constraint calls and finite actual probe/allocation behavior.
CALLER = 'src/krusty2/wrecker.cpp'
PROVIDER = 'src/krusty2/ConstraintMethodCollisionModel.cpp'
# The canonical ConstraintMethodCollisionModel calls wrecker.cpp makes; each
# must be imported once by the caller and defined by PROVIDER.
CONSTRAINT_CALLS = (
    '??0ConstraintMethodCollisionModel@@QAE@H@Z',
    '?SetBody@ConstraintMethodCollisionModel@@QAEXPAVPhysicsBody@@HPBD@Z',
    '?AddProbePoint@ConstraintMethodCollisionModel@@QAEXUVec3@@PAVSoultreeObject@@@Z',
)
FILENAMES = (CALLER,)
HEADERS = {CALLER: 'src/krusty2/Wrecker.h',
           PROVIDER: 'src/krusty2/ConstraintMethodCollisionModel.h'}
CRT_NAMES = {'_FixtureMalloc': '_malloc', '_FixtureFree': '_free', '_FixtureMsize': '__msize'}


def rewrite(value, names):
    if isinstance(value, str): return names.get(value, value)
    if isinstance(value, (list, tuple)): return [rewrite(v, names) for v in value]
    return value


def object_view(obj):
    return whole_object(obj, FILENAMES, (ROOT,))


def pin(obj):
    rows = object_view(obj)
    return {'sections': len(rows), 'relocations': sum(len(r[-1]) for r in rows),
            'sha256': hashlib.sha256(json.dumps(rows, separators=(',', ':')).encode()).hexdigest()}


def function(obj, symbol, filenames=()):
    body, _, relocs = obj.symbol_extent(obj.find_symbol(symbol))
    records = []
    for reloc in relocs:
        target = obj.symbol_by_index[reloc.symbol_index]
        name = CRT_NAMES.get(target.name, target.name)
        if name.startswith('??_C@') and target.section_number > 0:
            sec = obj.section(target.section_number)
            value = obj.data[sec.raw_ptr + target.value:sec.raw_ptr + sec.raw_size].split(b'\0')[0]
            if value.decode('latin1').replace('\\', '/') in filenames:
                name = 'the-exact-enumerated-source-filename'
        records.append((reloc.virtual_address, reloc.type, name))
    return body, records


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires authentic VC6 and private retail image')
class WreckerConstraintConnections(unittest.TestCase):
    def test_complete_bodies_receivers_and_actual_probe_append(self):
        import capstone
        exe = Path(os.environ['MCM2_EXE'])
        self.assertEqual(hashlib.sha256(exe.read_bytes()).hexdigest(),
                         '31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874')
        image = PEImage(exe)
        md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32); md.detail = True
        def decode(va, size):
            result = list(md.disasm(image.bytes_at_va(va, size), va))
            self.assertEqual(sum(i.size for i in result), size)
            return result
        classes = {c.name: c for c in parse_rtti(image)}
        for name, table, col, offset in (
            ('ConstraintMethodCollisionModel', 0x551260, 0x55b0f8, 0),
            ('ConstraintMethodCollisionModel', 0x5511f0, 0x55b098, 12),
            ('PhysicsRigidBody', 0x556ec0, 0x55e558, 0),
            ('SoultreeObject', 0x557c18, 0x55f030, 0)):
            self.assertEqual(struct.unpack('<I', image.bytes_at_va(table-4, 4))[0], col)
            words = struct.unpack('<5I', image.bytes_at_va(col, 20))
            self.assertEqual(words[1], offset)
            self.assertEqual(image.bytes_at_va(words[3]+8, 80).split(b'\0')[0], ('.?AV'+name+'@@').encode())
        for cls, base, offset in (('ConstraintMethodCollisionModel', 'CollisionObject', 0),
                                 ('ConstraintMethodCollisionModel', 'GameObject', 12),
                                 ('PhysicsRigidBody', 'PhysicsBody', 0), ('SoultreeObject', 'GameObject', 12)):
            relation = next(b for b in classes[cls].bases if b.name == base)
            self.assertEqual((relation.mdisp, relation.pdisp), (offset, -1))
        instructions = {i.address: (i.mnemonic, i.op_str) for va, size in
                        ((0x5301c0,995), (0x532900,210), (0x43b8d0,121), (0x43b9e0,85),
                         (0x43c7f0,139), (0x4cc120,160), (0x4cbdf0,17)) for i in decode(va,size)}
        expected = {
            0x530276: ('push','0x2a8'), 0x530297: ('call','0x4cc120'),
            0x5302a3: ('mov','dword ptr [ebx + 0x40], eax'),
            0x4cc147: ('mov','dword ptr [esi], 0x556ec0'),
            0x5302c4: ('mov','edx, dword ptr [edx + 0x1a0]'),
            0x5302cc: ('push','edx'), 0x5302cd: ('call','dword ptr [eax + 0x70]'),
            0x4cbdf8: ('mov','dword ptr [ecx + 0x234], eax'),
            0x5302e3: ('push','0x10c'), 0x5302e8: ('call','0x4a3010'),
            0x530300: ('push','1'), 0x530302: ('mov','ecx, eax'), 0x530304: ('call','0x43b8d0'),
            0x530310: ('lea','ecx, [eax + 0xc]'), 0x530313: ('mov','dword ptr [ebx + 0x38], eax'),
            0x530324: ('mov','ecx, dword ptr [ebx + 0x40]'), 0x530328: ('push','1'),
            0x53032a: ('push','ecx'), 0x53032b: ('mov','ecx, dword ptr [ebx + 0x38]'),
            0x53032e: ('call','0x43b9e0'), 0x53033a: ('add','eax, 0xc'),
            0x43b920: ('mov','dword ptr [esi], 0x551260'), 0x43b926: ('mov','dword ptr [esi + 0xc], 0x5511f0'),
            0x43b9f1: ('mov','dword ptr [esi + 0xc4], eax'),
            0x43b9fd: ('mov','eax, dword ptr [eax + 0x234]'),
            0x43ba1c: ('mov','ecx, dword ptr [eax + 0x234]'),
            0x532900: ('mov','eax, dword ptr [esp + 0x10]'), 0x532909: ('push','eax'),
            0x532921: ('mov','ecx, dword ptr [esi + 0x38]'), 0x532924: ('call','0x43c7f0'),
            0x43c81a: ('mov','ecx, dword ptr [esp + 0x24]'),
            0x43c82a: ('mov','dword ptr [edx + eax + 0xc], ecx'),
            0x43c80a: ('shl','eax, 5'), 0x43c878: ('ret','0x10'),
        }
        for va, value in expected.items(): self.assertEqual(instructions[va], value, hex(va))
        self.assertEqual(struct.unpack('<I', image.bytes_at_va(0x556ec0+28*4,4))[0], 0x4cbdf0)
        bike = decode(0x409420,1516)
        find_indices = [n for n,i in enumerate(bike) if (i.mnemonic,i.op_str)==('call','0x4fdae0')]
        self.assertEqual(len(find_indices),15)
        self.assertEqual(sum((i.mnemonic,i.op_str)==('call','0x532900') for i in bike),15)
        # Each finder result is pushed unchanged as the node argument before any
        # EAX write. The legacy int parameter carries a pointer, not an index.
        for n in find_indices:
            j=n+1
            while (bike[j].mnemonic,bike[j].op_str)!=('push','eax'):
                self.assertNotIn(capstone.x86.X86_REG_EAX,bike[j].regs_access()[1]); j+=1
                self.assertLess(j,n+4)
        with tempfile.TemporaryDirectory(prefix='mcm2-wrecker-constraint-') as directory:
            out=Path(directory); objects={}; paths={}
            def compile_source(source,label,include_project=True):
                source=Path(source); source=source if source.is_absolute() else ROOT/source
                dest=out/(label+'.obj')
                command=[sys.executable,str(TOOL_ROOT/'tools/compile.py'),str(source),'-o',str(dest),
                    '--vc6-root',os.environ['VC6_ROOT'],'--profile','vc6_o2_mt']
                if include_project:
                    command+=['--include',str(ROOT/'src/krusty2')]
                run=subprocess.run(command,
                    cwd=TOOL_ROOT,capture_output=True,text=True,env={**os.environ,'PYTHONPATH':str(TOOL_ROOT)})
                self.assertEqual(run.returncode,0,run.stdout+run.stderr)
                objects[label]=CoffObject(dest);paths[label]=dest;return objects[label]
            for label,source in (('caller',CALLER),('provider',PROVIDER),
                ('bike','src/krusty2/Bike.cpp'),('rigid','src/krusty2/PhysicsRigidBody.cpp'),
                ('body','src/krusty2/PhysicsBody.cpp'),
                ('scene','src/krusty2/soultree.cpp'),('allocator','src/krusty2/MemTag.cpp')):
                # These callers also belong to standalone calibration, where
                # their shared header must resolve without project include flags.
                compile_source(source,label,include_project=label!='caller')
            check_pin(self,'wrecker_constraint:'+CALLER,pin(objects['caller']))
            merged=(ROOT/CALLER).with_suffix('.bindings.json');binding=json.loads(merged.read_text())
            strict=0
            for case in CASES:
                if case['source']!=CALLER:continue
                self.assertTrue(compare(image,objects['caller'],case['symbol'],int(case['target_va'],0),case['target_size'],merged)['strict_exact'],case)
                strict+=1
            manifest=ROOT/'src/krusty2/targets.json'
            for case in json.loads(manifest.read_text()):
                if (manifest.parent/case['source']).resolve()!=ROOT/PROVIDER or case.get('expect')=='partial':continue
                self.assertTrue(compare(image,objects['provider'],case['candidate_symbol_contains'],int(case['target_va'],0),case['target_size'],(ROOT/PROVIDER).with_suffix('.bindings.json'))['strict_exact'],case);strict+=1
            for symbol,va,size in (('?PushProbesOutOfBox@Wrecker@@',0x5329e0,1312),):
                result=compare(image,objects['caller'],symbol,va,size,merged)
                with patch('mcm2tool.resolved_match.compare_bytes',lambda original,candidate:{'digest':hashlib.sha256(candidate).hexdigest()}):
                    value=match_object(objects['caller'],symbol,va,b'',{k:int(v,0) for k,v in binding.items()})
                check_pin(self,pin_key('resolved',CALLER,va),near_miss(result,value['digest']))
            for label,symbol,va,size,binding_path in (
                ('bike','?CreateWrecker@Bike@@',0x409420,1516,'src/krusty2/Bike.bindings.json'),
                ('rigid','??0PhysicsRigidBody@@',0x4cc120,160,'src/krusty2/PhysicsRigidBody.bindings.json'),
                ('scene','?FindByName@SoultreeObject@@',0x4fdae0,84,'src/krusty2/soultree.bindings.json'),
                ('body','?SetNode@PhysicsBody@@',0x4cbdf0,17,'src/krusty2/PhysicsBody.bindings.json')):
                self.assertTrue(compare(image,objects[label],symbol,va,size,ROOT/binding_path)['strict_exact'],symbol);strict+=1
            imports=[objects['caller'].symbol_by_index[r.symbol_index].name for r in objects['caller'].relocations]
            for target in CONSTRAINT_CALLS:self.assertEqual(imports.count(target),1)
            for target in CONSTRAINT_CALLS:self.assertGreater(objects['provider'].find_symbol(target).section_number,0)
            for source,label,signature,symbol,va,size,file_va in (
                (CALLER,'append','void Wrecker::AddProbe(', '?AddProbe@Wrecker@@',0x532900,210,0x575ab8),
                (PROVIDER,'probe','void ConstraintMethodCollisionModel::AddProbePoint(', '?AddProbePoint@ConstraintMethodCollisionModel@@',0x43c7f0,139,0x568818)):
                src=out/(label+'.cpp');src.write_text('#include "'+str(ROOT/HEADERS[source]).replace('\\','/')+'"\n#include "ConstraintMethodCollisionModel.h"\n#include "DebugAlloc.h"\n'+wrecker_constraint_function_text((ROOT/source).read_text(),signature)+'\n')
                obj=compile_source(src,label)
                filenames=(str(src).replace('\\','/'),str(ROOT/source).replace('\\','/'))
                self.assertEqual(function(obj,symbol,filenames),function(objects['caller' if label=='append' else 'provider'],symbol,filenames))
                values=json.loads((ROOT/source).with_suffix('.bindings.json').read_text())
                values['__FILE__:'+src.name]=hex(file_va)
                for s in obj.symbols:
                    if s.name.startswith('??_C@') and s.section_number>0:
                        sec=obj.section(s.section_number);value=obj.data[sec.raw_ptr+s.value:sec.raw_ptr+sec.raw_size].split(b'\0')[0].decode('latin1').replace('\\','/')
                        if value==str(src).replace('\\','/'):values[s.name]=hex(file_va)
                bp=out/(label+'.json');bp.write_text(json.dumps(values))
                result=compare(image,obj,symbol,va,size,bp);self.assertTrue(result['strict_exact'],result);strict+=1
            boundary=out/'MemTagBoundary.cpp';boundary.write_text('#define malloc FixtureMalloc\n#define free FixtureFree\n#define _msize FixtureMsize\n#include "'+str(ROOT/'src/krusty2/MemTag.cpp').replace('\\','/')+'"\n')
            wrapped=compile_source(boundary,'boundary')
            self.assertEqual(rewrite(object_view(wrapped),CRT_NAMES),rewrite(object_view(objects['allocator']),CRT_NAMES))
            for symbol,va,size in (('?DebugMalloc@@',0x4a2e20,57),('?DebugFree@@',0x4a2e60,96),('?DebugRealloc@@',0x4a2ec0,256),('?DebugMemcpy@@',0x4a3120,35)):
                self.assertTrue(compare(image,objects['allocator'],symbol,va,size,ROOT/'src/krusty2/MemTag.bindings.json')['strict_exact'],symbol)
                self.assertEqual(function(objects['allocator'],symbol),function(wrapped,symbol));strict+=1
            compile_source('tests/fixtures/wrecker_constraint_probe.cpp','fixture')
            vc6=Path(os.environ['VC6_ROOT']);binary=out/'probe.exe'
            run=subprocess.run([str(find_child_ci(find_vc6_bin(vc6),'link.exe')),'/nologo','/subsystem:console',
                '/out:'+str(binary),'/libpath:'+str(find_child_ci(infer_vc98_root(vc6),'lib')),
                *(str(paths[k]) for k in ('append','probe','boundary','fixture')),'kernel32.lib'],cwd=TOOL_ROOT,capture_output=True,text=True)
            self.assertEqual(run.returncode,0,run.stdout+run.stderr)
            run=subprocess.run([str(binary)],capture_output=True,text=True,timeout=30)
            self.assertEqual(run.returncode,0,run.stdout+run.stderr)
            self.assertEqual(run.stdout.strip(),'Wrecker probes: 2568 cases, 8 independently modeled access faults')
            check_pin(self,'case_count:tests/test_bike_connections.py:wrecker_constraint',strict)
            print('%d strict checks; two complete objects and partials; %s'%(strict,run.stdout.strip()))


# --- wrecker_model: Verify Wrecker's complete callers, typed layouts and real provider closure.
WRECKER_MODEL_PROVIDERS = {
    0x4a8ac0, 0x4a8b10, 0x4a8b40, 0x4a8b80,
    0x4fc690, 0x4fc740, 0x4fc890, 0x4fc9a0,
    0x4fca80, 0x4fcc70, 0x4fd660, 0x4fd710, 0x4fe850,
}
# Imported providers that soultree.cpp now defines as near misses (SetMatrixIn moved in
# from samples/physics/helpers/SoultreeMatrix.cpp; reviewed nonexact, 1075/1096).
NONEXACT = {
    '?SetMatrixIn@SoultreeObject@@QAEXPAV1@PAUMatrix4@@@Z',
}


@unittest.skipUnless(os.environ.get('VC6_ROOT') and EXE.is_file(),
                     'requires VC6_ROOT and private retail image')
class WreckerModelConnections(unittest.TestCase):
    def test_complete_callers_layouts_and_provider_imports(self):
        self.assertEqual(sha256_file(EXE),
                         '31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874')
        image = PEImage(EXE)
        sources = {
            'wrecker': 'src/krusty2/wrecker.cpp',
            'soultree': 'src/krusty2/soultree.cpp',
            'motion': 'src/krusty2/Motnctrl.cpp',
            'layout': 'tests/fixtures/wrecker_model_layout.cpp',
        }
        with tempfile.TemporaryDirectory(prefix='mcm2-wrecker-models-') as temp:
            objects = {}
            for name, source in sources.items():
                output = Path(temp) / (name + '.obj')
                result = subprocess.run([
                    sys.executable, str(ROOT / 'tools/compile.py'), str(ROOT / source),
                    '-o', str(output), '--vc6-root', os.environ['VC6_ROOT'],
                    '--profile', 'vc6_o2_mt', '--include', str(ROOT / 'src/krusty2'),
                ], cwd=ROOT, capture_output=True, text=True, encoding='latin-1',
                    env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                objects[name] = CoffObject(output)

            callers = [case for case in CASES if case['source'] == sources['wrecker']]
            self.assertGreaterEqual(len(callers), 28)
            for case in callers:
                result = compare(image, objects['wrecker'], case['symbol'],
                                 int(case['target_va'], 0), case['target_size'],
                                 ROOT / case['bindings'])
                self.assertTrue(result['strict_exact'], result)
            folded = compare(image, objects['wrecker'],
                             '?Render3D@Wrecker@@UAEHXZ', 0x4de400, 5,
                             ROOT / 'src/krusty2/wrecker.bindings.json')
            self.assertTrue(folded['strict_exact'], folded)

            caller = objects['wrecker']
            imports = {caller.symbol_by_index[r.symbol_index].name for r in caller.relocations
                       if caller.symbol_by_index[r.symbol_index].section_number == 0}
            self.assertFalse(any('@UnknownWreckerSkeleton@@' in name
                                 or '@UnknownWreckerCharacter@@' in name for name in imports))
            self.assertTrue(NONEXACT <= imports)
            definitions = {s.name for name in ('soultree', 'motion')
                           for s in objects[name].symbols
                           if s.section_number > 0 and s.storage_class == 2}
            self.assertTrue(NONEXACT <= definitions)

            matched = set()
            target_file = ROOT / 'src/krusty2/targets.json'
            for name in ('soultree', 'motion'):
                for case in json.loads(target_file.read_text()):
                    va = int(case['target_va'], 0)
                    if va not in WRECKER_MODEL_PROVIDERS or (target_file.parent / case['source']).resolve() != ROOT / sources[name]:
                        continue
                    result = compare(image, objects[name], case['candidate_symbol_contains'],
                                     va, case['target_size'], target_file.parent / case['bindings'])
                    self.assertTrue(result['strict_exact'], result)
                    self.assertIn(result['symbol'], imports)
                    self.assertIn(result['symbol'], definitions)
                    matched.add(va)
            self.assertEqual(matched, WRECKER_MODEL_PROVIDERS)


if __name__ == '__main__':
    unittest.main()
