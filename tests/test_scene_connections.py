"""Scene graph, model and motion callers joined to their providers.

Retail facts and native checks, one section per join; a section's name is
the item suffix of its pins (tests/pins.json):
- character_motion: Existing Character motion providers retain primary receivers and caller bytes.
- motion_stream: Verify motion loaders import the supplied stream and resource implementations.
- scene_motion: Scene restart keeps complete callers and executes the existing motion providers.
- scene_profiler: Production COFF and retail proof for scene profiling provider connections.
- render_node: Prove inherited render helpers reach complete, existing Soultree providers.
- soultree_hierarchy: Rendering hierarchy calls share the actual scene providers and primary slots.
- model_construction: Existing model construction and scene helpers preserve primary/base boundaries.
- model_render_state: Primary model render-state calls use complete existing source providers.
- d3dim_vtable: Seven existing D3DIM primary virtual providers through the physics view.
- resource: Native ABI/provider proof for shared scene and resource-manager declarations.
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
from pathlib import Path
from unittest.mock import patch
from mcm2tool.coff import CoffObject
from mcm2tool.pe import PEImage
from mcm2tool.pin_registry import check_pin, key as pin_key, near_miss
from mcm2tool.resolved_match import match_object
from mcm2tool.toolchain import find_child_ci, find_vc6_bin, infer_vc98_root, sha256_file
from tools.match import compare
from tools.run_calibration import CASES
from object_views import function_text, extract, whole_object
from collections import Counter
from mcm2tool.rtti import parse_rtti
from test_character_motion_start import complete
from tools.build_game import ROOT as TOOL_ROOT


# --- character_motion: Existing Character motion providers retain primary receivers and caller bytes.
ROOT = Path(__file__).resolve().parents[1]
SOURCES = ('src/krusty2/Bike.cpp', 'src/krusty2/bikerace.cpp',
           'src/krusty2/krustyui.cpp', 'src/krusty2/Motnctrl.cpp')
FIND = '?FindMotion@Character@@QAEPAUMotion@@PBDH@Z'
SET = '?SetMotionByName@Character@@QAEXPBD@Z'
PROVIDERS = (
    ('Motion* MotionManager::Find(', '?Find@MotionManager@@QAEPAUMotion@@PBDH@Z', 0x4a6290, 63),
    ('Motion* Character::FindMotion(', FIND, 0x4a6b30, 24),
    ('void Character::SetMotionByName(', SET, 0x4a8b10, 33),
    ('void Character::SetMotion(', '?SetMotion@Character@@QAEXPAUMotion@@@Z', 0x4a8b40, 27),
)
# Full resolved candidates captured before this connection, pinned in tests/pins.json
# as resolved:SOURCE:0xVA. These hashes guard preservation, including four complete bikerace.cpp near misses and the four Motnctrl.cpp
# ones, not fidelity.
PARTIAL = [
    ('src/krusty2/Bike.cpp', 'ApplyCollisionEvent@Bike', 4215184, 2874),
    ('src/krusty2/Bike.cpp', 'DistributeContactForce@Bike', 4219072, 1678),
    ('src/krusty2/Bike.cpp', 'SelectRiderPose@Bike', 4221664, 2396),
    ('src/krusty2/Bike.cpp', 'UpdateRiderPose@Bike', 4224064, 485),
    ('src/krusty2/Bike.cpp', 'ComputeSlideAngle@Bike', 4243456, 1015),
    ('src/krusty2/Bike.cpp', 'IntegrateSteerTorque@Bike', 4236576, 2272),
    ('src/krusty2/Bike.cpp', 'LoadBike@Bike', 4225472, 6745),
    ('src/krusty2/bikerace.cpp', '?NextCameraTarget@BikeRace@@', 4321744, 881),
    ('src/krusty2/bikerace.cpp', '?WriteRelativePositions@BikeRace@@', 4329712, 2940),
    ('src/krusty2/bikerace.cpp', '?Create@BikeRace@@', 4292304, 6745),
    ('src/krusty2/bikerace.cpp', '?CreateRacers@BikeRace@@', 4299120, 13428),
    ('src/krusty2/Motnctrl.cpp', '?LoadVue@MotionManager@@', 4873792, 1090),
    ('src/krusty2/Motnctrl.cpp', '?AdvanceMotionInterpolated@Character@@UAEHMHPBH@Z', 4878528, 3327),
    ('src/krusty2/Motnctrl.cpp', '?RotatePose@@', 4881856, 523),
    ('src/krusty2/Motnctrl.cpp', '?ApplyFourMotionBlendAtPhase@Character@@QAEXHHHHMMM@Z', 4886608, 2138),
]


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires native VC6 and the private retail image')
class CharacterMotionConnectionsTests(unittest.TestCase):
    def test_provider_closure_full_callers_and_native_motion_state(self):
        import capstone
        reference = Path(os.environ['MCM2_EXE'])
        expected = json.loads((ROOT / 'config/private_bundle_expected.json').read_text())
        self.assertEqual(hashlib.sha256(reference.read_bytes()).hexdigest(), expected['mcm2_sha256'])
        retail = PEImage(reference)
        # Decode primary D3DIMSoultreeCharacter RTTI, including Character's
        # nonvirtual zero-offset base. GameObject is a distinct virtual base.
        locator, = struct.unpack('<I', retail.bytes_at_va(0x551530 - 4, 4))
        _, offset, _, descriptor, hierarchy = struct.unpack('<5I', retail.bytes_at_va(locator, 20))
        self.assertEqual(offset, 0)
        self.assertEqual(retail.bytes_at_va(descriptor + 8, 40).split(b'\0')[0], b'.?AVD3DIMSoultreeCharacter@@')
        _, _, count, array = struct.unpack('<4I', retail.bytes_at_va(hierarchy, 16))
        bases = {}
        for pointer in struct.unpack('<' + 'I' * count, retail.bytes_at_va(array, count * 4)):
            descriptor, _, mdisp, pdisp, vdisp, _ = struct.unpack('<2I3iI', retail.bytes_at_va(pointer, 24))
            bases[retail.bytes_at_va(descriptor + 8, 40).split(b'\0')[0]] = (mdisp, pdisp, vdisp)
        self.assertEqual(bases[b'.?AVCharacter@@'], (0, -1, 0))
        self.assertNotEqual(bases[b'.?AVGameObject@@'][1], -1)
        decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        decoder.detail = True
        for address, size, constructors in ((0x4079c0, 6745, 1), (0x498cf0, 3114, 3),
                                             (0x417ed0, 6745, 1)):
            code = list(decoder.disasm(retail.bytes_at_va(address, size), address))
            calls = [i.operands[0].imm for i in code if i.mnemonic == 'call'
                     and i.operands[0].type == capstone.x86.X86_OP_IMM]
            self.assertEqual(calls.count(0x4455b0), constructors)
        with tempfile.TemporaryDirectory(prefix='mcm2-character-motion-') as directory:
            output = Path(directory)
            extracted = output / 'motion_routes.cpp'
            text = (ROOT / SOURCES[3]).read_text()
            extracted.write_text('#include <string.h>\n#include "Motnctrl.h"\n'
                'extern MotionManager* g_pMotionManager;\n' + '\n\n'.join(
                    function_text(text, signature) for signature, _, _, _ in PROVIDERS))
            fixture = 'tests/fixtures/character_motion_routes.cpp'
            objects, paths = {}, {}
            for source in (*SOURCES, str(extracted), fixture):
                path = output / (Path(source).stem + '.obj')
                command = [sys.executable, str(ROOT / 'tools/compile.py'), str(ROOT / source), '-o', str(path),
                           '--vc6-root', os.environ['VC6_ROOT'], '--profile', 'vc6_o2_mt']
                if source in (SOURCES[0], SOURCES[3], str(extracted), fixture):
                    command += ['--include', str(ROOT / 'src/krusty2')]
                result = subprocess.run(command, cwd=ROOT, capture_output=True, text=True, encoding='latin-1',
                                        env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                objects[source], paths[source] = CoffObject(path), path
            bindings_path = ROOT / Path(SOURCES[3]).with_suffix('.bindings.json')
            for _, symbol, va, size in PROVIDERS:
                for source in (SOURCES[3], str(extracted)):
                    obj = objects[source]
                    self.assertEqual((obj.find_symbol(symbol).function_size, obj.find_symbol(symbol).extent_source),
                                     (size, 'coff_function_aux'))
                    self.assertTrue(compare(retail, obj, symbol, va, size, bindings_path)['strict_exact'], symbol)
            for source, symbol, retired in (
                (SOURCES[0], FIND, '?FindMotion@BikeA5C4@@QAEHPBDH@Z'),
                (SOURCES[1], SET, '?SetMotionByName@BikeRaceD3DIMSoultreeCharacterView@@QAEXPBD@Z'),
                (SOURCES[2], SET, '?SetMotionByName@KrustyUID3DIMSoultreeCharacterView@@QAEXPBD@Z')):
                obj = objects[source]
                imports = {s.name for s in obj.symbols if s.section_number == 0}
                self.assertIn(symbol, imports)
                self.assertNotIn(retired, imports)
                self.assertIn(symbol, {obj.symbol_by_index[r.symbol_index].name for r in obj.relocations if r.type == 20})
            body, size, relocs = objects[fixture].symbol_extent(objects[fixture].find_symbol('CharacterBase'))
            self.assertEqual((body, size, relocs), (bytes.fromhex('8b442404c3'), 5, []))
            cases = [(c['source'], c['symbol'], int(c['target_va'], 0), c['target_size'], ROOT / c['bindings'])
                     for c in CASES if c['source'] in SOURCES]
            for base in ('src/krusty2', 'samples/physics'):
                for manifest in (ROOT / base).rglob('targets.json'):
                    for target in json.loads(manifest.read_text()):
                        if 'source' not in target or not target.get('bindings'):
                            continue
                        source = (manifest.parent / target['source']).resolve().relative_to(ROOT).as_posix()
                        if source in SOURCES:
                            cases.append((source, target['candidate_symbol_contains'], int(target['target_va'], 0),
                                          target['target_size'], manifest.parent / target['bindings']))
            partial = set(PARTIAL)
            for source, symbol, va, size in PARTIAL:
                if source == SOURCES[1]:
                    cases.append((source, symbol, va, size, (ROOT / source).with_suffix('.bindings.json')))
            strict_count = partial_count = 0
            for source, symbol, va, size, bindings_path in dict.fromkeys(cases):
                obj = objects[source]
                result = compare(retail, obj, symbol, va, size, bindings_path)
                key = (source, symbol, va, size)
                if key not in partial:
                    self.assertTrue(result['strict_exact'], key)
                    strict_count += 1
                else:
                    bindings = {k: int(v, 0) for k, v in json.loads(bindings_path.read_text()).items()}
                    with patch('mcm2tool.resolved_match.compare_bytes',
                               lambda original, candidate: {'digest': hashlib.sha256(candidate).hexdigest()}):
                        resolved = match_object(obj, symbol, va, b'', bindings)
                    check_pin(self, pin_key('resolved', source, va), near_miss(result, resolved['digest']))
                    partial_count += 1
            check_pin(self, 'case_count:tests/test_scene_connections.py:character_motion', partial_count)
            compiler = Path(os.environ['VC6_ROOT'])
            linker = find_child_ci(find_vc6_bin(compiler), 'link.exe')
            libraries = find_child_ci(infer_vc98_root(compiler), 'lib')
            executable = output / 'motion_routes.exe'
            result = subprocess.run([str(linker), '/nologo', '/subsystem:console', f'/out:{executable}',
                f'/libpath:{libraries}', str(paths[str(extracted)]), str(paths[fixture]), 'kernel32.lib'],
                cwd=ROOT, capture_output=True, text=True, encoding='latin-1')
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            result = subprocess.run([str(executable)], capture_output=True, text=True, timeout=30)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertIn('Character motion: 3840 lookup, state and missing-name cases passed', result.stdout)
            print('%d strict checks and %d complete partial fingerprints; %s' %
                  (strict_count, partial_count, result.stdout.strip()))


# --- motion_stream: Verify motion loaders import the supplied stream and resource implementations.
@unittest.skipUnless(os.environ.get('VC6_ROOT'), 'requires VC6_ROOT')
class MotionStreamConnectionTests(unittest.TestCase):
    def test_motion_loaders_reference_existing_providers(self):
        sources = {
            'motion': 'src/krusty2/Motnctrl.cpp',
            'd3d': 'src/krusty2/D3DIMSoultreeMotnctrl.cpp',
            'stream': 'src/krusty2/FileStream.cpp',
            'resources': 'src/krusty2/ResourceManager.cpp',
            'parameters': 'src/krusty2/Parameterblocks.cpp',
        }
        with tempfile.TemporaryDirectory(prefix='mcm2-motion-stream-') as directory:
            objects = {}
            for name, source in sources.items():
                path = Path(directory) / (name + '.obj')
                result = subprocess.run([
                    sys.executable, str(ROOT / 'tools/compile.py'),
                    str(ROOT / source), '-o', str(path),
                    '--vc6-root', os.environ['VC6_ROOT'], '--profile', 'vc6_o2_mt',
                    '--include', str(ROOT / 'src/krusty2'),
                ], cwd=ROOT, capture_output=True, text=True, encoding='latin-1',
                    env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                objects[name] = CoffObject(path)

            def imports(obj):
                return {obj.symbol_by_index[r.symbol_index].name
                        for r in obj.relocations
                        if obj.symbol_by_index[r.symbol_index].section_number == 0}

            stream_calls = {
                '??0FileStream@@QAE@PAVResourceManager@@@Z',
                '??1FileStream@@QAE@XZ',
                '?Open@FileStream@@QAEHPBD0H@Z',
                '?SetBufferSize@FileStream@@QAEHH@Z',
                '?Read@FileStream@@QAEHPAXHH@Z',
                '?ReadLine@FileStream@@QAEHPADH@Z',
            }
            resource_calls = {
                '?g_ResourceManager@@3PAVResourceManager@@A',
                '?FindItem@ResourceManager@@QAEPAVResourceItem@@PBDH@Z',
                '?FindItemByObject@ResourceManager@@QAEPAXPAX@Z',
                '?SetItemObject@ResourceManager@@QAEXPAX0@Z',
                '?AddLooseFile@ResourceManager@@QAEHPBD0@Z',
            }
            parameter_calls = {
                '??0ParameterBlock@@QAE@XZ',
                '??1ParameterBlock@@QAE@XZ',
                '?Attach@ParameterBlock@@QAEXPAVFileStream@@HH@Z',
                '?SelectSection@ParameterBlock@@QAEHPBD@Z',
                '?ReadString@ParameterBlock@@QAEHPBDPADH@Z',
                '?GetString@ParameterBlock@@QAEHPBD0PADH@Z',
                '?GetInt@ParameterBlock@@QAEHPBDHPAH@Z',
                '?GetFloat@ParameterBlock@@QAEHPBDMPAM@Z',
            }
            motion_imports = imports(objects['motion']) | imports(objects['d3d'])
            self.assertTrue(stream_calls | resource_calls | parameter_calls <= motion_imports)
            supplied = {s.name for name in ('stream', 'resources', 'parameters')
                        for s in objects[name].symbols
                        if s.storage_class == 2 and s.section_number > 0}
            self.assertTrue(stream_calls | resource_calls | parameter_calls <= supplied)
            seek = '?Seek@FileStream@@QAEHHHH@Z'
            self.assertIn(seek, imports(objects['motion']))
            self.assertIn(seek, supplied)
            parameter_dependencies = {
                seek,
                '?Tell@FileStream@@QAEHXZ',
                '?ReadLine@FileStream@@QAEHPADH@Z',
                '?FindItem@ResourceManager@@QAEPAVResourceItem@@PBDH@Z',
                '?AddArchive@ResourceManager@@QAEPAVFileStream@@PBDH@Z',
                '?AddLooseFile@ResourceManager@@QAEHPBD0@Z',
            }
            self.assertTrue(parameter_dependencies <= imports(objects['parameters']))
            # AddArchive is supplied by the explicitly reviewed nonexact
            # candidate; the other resource methods have canonical providers.
            self.assertTrue(parameter_dependencies <= supplied)
            # SelectSection naturally emits the recursive accessor's shared
            # out-of-line copy, in addition to inlining its outer steps.
            reset = '?ResetTextMode@FileStream@@QAEXXZ'
            self.assertTrue(any(s.name == reset and s.section_number > 0
                                for s in objects['parameters'].symbols))
            self.assertFalse(any('UnknownParameterStream' in s.name or
                                 'UnknownParameterArchive' in s.name
                                 for s in objects['parameters'].symbols))
            for name in ('motion', 'd3d'):
                self.assertFalse(any(alias in symbol.name
                                     for symbol in objects[name].symbols
                                     for alias in ('ArchiveFile@@', 'OwnerRegistry@@',
                                                   'OwnerEntry@@', 'g_pOwnerRegistry@@',
                                                   'SltFile@@')))


# --- scene_motion: Scene restart keeps complete callers and executes the existing motion providers.
SCENE = 'src/krusty2/SceneManager.cpp'
MOTION = 'src/krusty2/Motnctrl.cpp'
FIXTURE = 'tests/fixtures/scene_motion_compare.cpp'
# RestartEntry's two Character calls, made directly on the entry's CollisionCharacter.
CHARACTER_CALLS = ('?SetMotion@Character@@QAEXPAUMotion@@@Z', '?AdvanceMotion@Character@@QAEHMHPBH@Z')


def object_fingerprint(obj, root, renames=None):
    """Retain every nondebug byte and destination, normalizing only file prefixes.

    Local labels resolve to the unchanged nondebug section and exact offset.
    A complete __FILE__ string and its generated string symbol are checkout-relative;
    no arbitrary strings, executable bytes or relocation addends are replaced.
    """
    renames = renames or {}
    prefix = str(root).replace('\\', '/') + '/'
    def filename(data):
        value, separator, tail = data.partition(b'\0')
        name = value.decode('latin1').replace('\\', '/')
        if separator and name.lower().startswith(prefix.lower()):
            suffix = name[len(prefix):]
            if suffix in (SCENE, 'src/krusty2/ContainerList.h'):
                return ('source:' + suffix).encode() + separator + tail
        return data
    def name(symbol):
        if symbol.name.startswith('??_C@') and symbol.section_number > 0:
            section = obj.sections[symbol.section_number - 1]
            data = obj.data[section.raw_ptr + symbol.value:section.raw_ptr + section.raw_size]
            normalized = filename(data)
            if normalized != data:
                return normalized.split(b'\0')[0].decode()
        return symbol.name
    sections = [s for s in obj.sections if not s.name.startswith('.debug')]
    keys = {s.index: tuple(sorted(name(t) for t in obj.symbols
             if t.section_number == s.index and t.storage_class == 2))
             or ('section', n, s.name) for n, s in enumerate(sections)}
    def target(symbol):
        if symbol.section_number > 0:
            return ('defined', keys[symbol.section_number], symbol.value)
        return ('external', renames.get(symbol.name, symbol.name), symbol.value, symbol.section_number)
    rows = []
    for section in sections:
        data = (obj.data[section.raw_ptr:section.raw_ptr + section.raw_size]
                if section.raw_ptr else bytes(section.raw_size))
        relocs = [(r.virtual_address, r.type, target(obj.symbol_by_index[r.symbol_index]))
                  for r in obj.relocations if r.section_number == section.index]
        rows.append((keys[section.index], section.name, section.characteristics, filename(data).hex(), relocs))
    return {'sections': len(rows), 'relocations': sum(len(row[4]) for row in rows),
            'sha256': hashlib.sha256(json.dumps(rows).encode()).hexdigest()}


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires authentic native VC6 and the private retail image')
class SceneMotionConnectionsTests(unittest.TestCase):
    def test_complete_callers_producers_and_native_restart(self):
        import capstone
        from tools.run_calibration import CASES
        image = Path(os.environ['MCM2_EXE']).resolve()
        self.assertEqual(hashlib.sha256(image.read_bytes()).hexdigest(),
                         '31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874')
        retail = PEImage(image)
        word = lambda va: struct.unpack('<I', retail.bytes_at_va(va, 4))[0]
        for table, col, offset in ((0x55110c, 0x55af38, 0), (0x55109c, 0x55aeb0, 0x268)):
            self.assertEqual(word(table - 4), col)
            self.assertEqual(word(col + 4), offset)
            self.assertEqual(retail.bytes_at_va(word(col + 12) + 8, 40).split(b'\0')[0],
                             b'.?AVCollisionCharacter@@')
        character = next(c for c in parse_rtti(retail) if c.name == 'CollisionCharacter')
        self.assertEqual([(b.name, b.mdisp, b.pdisp, b.vdisp) for b in character.bases],
                         [('CollisionCharacter', 0, -1, 0), ('D3DIMSoultreeCharacter', 0, -1, 0),
                          ('Character', 0, -1, 0), ('GameObject', 0, 4, 4), ('BaseObject', 0, 4, 4)])
        decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        def decoded(va, size):
            instructions = list(decoder.disasm(retail.bytes_at_va(va, size), va))
            self.assertEqual(sum(i.size for i in instructions), size)
            return {i.address: (i.mnemonic, i.op_str) for i in instructions}
        producer = decoded(0x4edfe0, 5335)
        # The animation reader stores the constructor's primary result in entry+4,
        # then obtains the actual Motion pointer from that same receiver.
        for va, expected in {
            0x4ee6de: ('call', '0x4318d0'),
            0x4ee704: ('mov', 'dword ptr [ecx + ebx + 4], eax'),
            0x4ee726: ('call', '0x4319c0'),
            0x4eeaee: ('call', '0x4a6b30'),
            0x4eeb00: ('mov', 'dword ptr [edx + esi*4], eax'),
        }.items():
            self.assertEqual(producer[va], expected)
        caller = decoded(0x4eb040, 280)
        for va, expected in {
            0x4eb08e: ('mov', 'edi, dword ptr [eax + 4]'),
            0x4eb0ee: ('push', 'ecx'), 0x4eb0ef: ('mov', 'ecx, edi'),
            0x4eb0f1: ('call', '0x4a8b40'), 0x4eb0fa: ('push', '0'),
            0x4eb0fc: ('push', '0'), 0x4eb0fe: ('push', 'edx'),
            0x4eb0ff: ('mov', 'ecx, edi'),
            0x4eb101: ('mov', 'dword ptr [edi + 0x10], 0'),
            0x4eb108: ('call', '0x4a6bb0'),
            0x4eb117: ('mov', 'dword ptr [edx + esi + 0x18], eax'),
        }.items():
            self.assertEqual(caller[va], expected)
        with tempfile.TemporaryDirectory(prefix='mcm2-scene-motion-') as directory:
            output = Path(directory)
            extracted = {
                'restart': '#include "SceneManager.h"\n#include "CarProcedural.h"\n#include "CollisionCharacter.h"\n' +
                    extract(ROOT/SCENE, 'int Scene::RestartEntry('),
                'motion': '#include "Motnctrl.h"\n' + '\n'.join(extract(ROOT/MOTION, start) for start in (
                    'int AdvanceLooping(', 'inline void ClampFloat(', 'inline float SmoothStep(',
                    'inline void BlendPose(', 'int Character::AdvanceMotion(', 'void Character::SetMotion(')),
            }
            math = ['src/krusty2/' + name + '.cpp' for name in
                    ('VectorCalls', 'CrossProduct', 'Mechanics', 'FastMath')]
            jobs = [(source, ROOT/source) for source in (SCENE, MOTION, *math, FIXTURE)]
            for key, value in extracted.items():
                path = output/(key+'.cpp')
                path.write_text(value+'\n')
                jobs.append((key, path))
            paths, objects = {}, {}
            for index, (key, source) in enumerate(jobs):
                obj = output/('unit%d.obj' % index)
                result = subprocess.run([sys.executable, str(ROOT/'tools/compile.py'), str(source), '-o', str(obj),
                    '--vc6-root', os.environ['VC6_ROOT'], '--profile', 'vc6_o2_mt',
                    '--include', str(ROOT/'src/krusty2')],
                    cwd=ROOT, capture_output=True, text=True, encoding='latin1',
                    env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout+result.stderr)
                paths[key], objects[key] = obj, CoffObject(obj)
            check_pin(self, 'scene_motion:' + SCENE, object_fingerprint(objects[SCENE], ROOT))
            imports = {s.name for s in objects[SCENE].symbols if s.section_number == 0}
            self.assertTrue(set(CHARACTER_CALLS) <= imports)
            self.assertFalse([name for name in imports if 'SceneCollisionCharacterView' in name])
            strict = 0
            cases = [c for c in CASES if c['source'] == SCENE]
            check_pin(self, 'case_count:tests/test_scene_connections.py:scene_motion', len(cases))
            for case in cases:
                result = compare(retail, objects[SCENE], case['symbol'], int(case['target_va'], 0),
                                 case['target_size'], ROOT/case['bindings'])
                self.assertTrue(result['strict_exact'], result)
                self.assertEqual(result['candidate_size'], case['target_size'])
                strict += 1
            for original, key, symbol, va, size in (
                (SCENE, 'restart', '?RestartEntry@Scene@@', 0x4eb040, 280),
                (MOTION, 'motion', '?SetMotion@Character@@', 0x4a8b40, 27),
                (MOTION, 'motion', '?AdvanceMotion@Character@@', 0x4a6bb0, 1293),
                (MOTION, 'motion', '?AdvanceLooping@@', 0x4a56d0, 121),
            ):
                for source in (original, key):
                    result = compare(retail, objects[source], symbol, va, size,
                                     (ROOT/original).with_suffix('.bindings.json'))
                    self.assertTrue(result['strict_exact'], result)
                    self.assertEqual(result['candidate_size'], size)
                    strict += 1
                self.assertEqual(complete(objects[original], symbol), complete(objects[key], symbol))
            entry = objects[SCENE].find_symbol('?RestartEntry@Scene@@')
            _, _, relocs = objects[SCENE].symbol_extent(entry)
            joined = [(0x4eb040+r.virtual_address-entry.value-1,
                       objects[SCENE].symbol_by_index[r.symbol_index].name)
                      for r in relocs if r.type == 20 and
                      objects[SCENE].symbol_by_index[r.symbol_index].name in CHARACTER_CALLS]
            self.assertEqual(joined, list(zip((0x4eb0f1, 0x4eb108), CHARACTER_CALLS)))
            # This is the sole reference patch: original AdvanceLooping's CRT
            # conversion calls the authentic VC6 _ftol in the test executable.
            self.assertEqual(decoded(0x4a56d0, 121)[0x4a56ed], ('call', '0x534a88'))
            compiler = Path(os.environ['VC6_ROOT'])
            executable = output/'scene-motion.exe'
            result = subprocess.run([str(find_child_ci(find_vc6_bin(compiler), 'link.exe')), '/nologo',
                '/subsystem:console', '/base:0x100000', '/fixed', '/out:'+str(executable),
                '/libpath:'+str(find_child_ci(infer_vc98_root(compiler), 'lib')),
                *(str(paths[key]) for key in ('restart', 'motion', *math, FIXTURE)), 'kernel32.lib'],
                cwd=ROOT, capture_output=True, text=True, encoding='latin1')
            self.assertEqual(result.returncode, 0, result.stdout+result.stderr)
            result = subprocess.run([str(executable), str(image)], capture_output=True, text=True, timeout=60)
            self.assertEqual(result.returncode, 0, result.stdout+result.stderr)
            self.assertEqual(result.stdout.strip(), 'Scene motion: 62215 state, frame, callback and fault cases passed')
            print('%d strict checks; two complete objects; two primary calls; %s' % (strict, result.stdout.strip()))


# --- scene_profiler: Production COFF and retail proof for scene profiling provider connections.
EXE = Path(os.environ.get('MCM2_EXE', ROOT / 'work/game/mcm2.exe'))
SCENE_PROFILER_SOURCES = {
    'visibility': 'src/krusty2/VisibilityQuadTree.cpp',
    'soultree': 'src/krusty2/SoultreeQuadTreeRenderer.cpp',
    'terrain': 'src/krusty2/Terrain.cpp',
    'overlay': 'src/krusty2/DebugOverlay.cpp',
    'peak': 'src/krusty2/PeakHold.cpp',
    'clock': 'src/krusty2/PCGame.cpp',
    'layout': 'tests/fixtures/scene_profiler_layout.cpp',
}
SCENE_PROFILER_PROVIDERS = (
    ('overlay', '?Print@DebugOverlay@@QAAXHPBDZZ', 0x447f40, 94),
    ('overlay', '?Title@DebugOverlay@@QAAXHPBDZZ', 0x447fa0, 94),
    ('peak', '??0PeakHold@@QAE@I@Z', 0x4cb670, 30),
    ('peak', '?Peak@PeakHold@@QAEHXZ', 0x4cb690, 28),
    ('peak', '?Record@PeakHold@@QAEXH@Z', 0x4cb6b0, 43),
    ('clock', '?ReadClock@@YAIXZ', 0x4bfa80, 29),
)


@unittest.skipUnless(os.environ.get('VC6_ROOT') and EXE.is_file(),
                     'requires authentic VC6_ROOT and private retail EXE')
class SceneProfilerConnectionTests(unittest.TestCase):
    def test_production_callers_providers_and_timer_storage(self):
        expected = json.loads((ROOT / 'config/private_bundle_expected.json').read_text())
        self.assertEqual(sha256_file(EXE), expected['mcm2_sha256'])
        retail = PEImage(EXE)
        classes = {c.name: c for c in parse_rtti(retail)}
        for derived, base in (('TrackGame', 'Game'), ('DebugOverlay', 'GameObject')):
            relation = next(b for b in classes[derived].bases if b.name == base)
            self.assertEqual((relation.mdisp, relation.pdisp), (0, -1))

        with tempfile.TemporaryDirectory(prefix='mcm2-scene-profiler-') as directory:
            objects = {}
            for name, source in SCENE_PROFILER_SOURCES.items():
                path = Path(directory) / (name + '.obj')
                result = subprocess.run([
                    sys.executable, str(ROOT / 'tools/compile.py'), str(ROOT / source),
                    '-o', str(path), '--vc6-root', os.environ['VC6_ROOT'],
                    '--profile', 'vc6_o2_mt', '--include', str(ROOT / 'src/krusty2'),
                ], cwd=ROOT, capture_output=True, text=True, encoding='latin-1',
                    env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                objects[name] = CoffObject(path)

            imports = {}
            for name in ('visibility', 'soultree', 'terrain'):
                obj = objects[name]
                imports[name] = {obj.symbol_by_index[r.symbol_index].name
                                 for r in obj.relocations
                                 if obj.symbol_by_index[r.symbol_index].section_number == 0}
                self.assertFalse(any(old in s for s in imports[name] for old in
                                     ('VisibilityStat@@', 'TerrainDebugOverlay@@',
                                      'SoultreeLogLine@@', 'SoultreeSetLineName@@',
                                      'LogLine@@', 'SetLineName@@', '?ReadClock@@YAHXZ')))
            for owner, symbol, address, size in SCENE_PROFILER_PROVIDERS:
                callers = ('visibility', 'soultree', 'terrain') if owner == 'overlay' else ('visibility',)
                for caller in callers:
                    self.assertIn(symbol, imports[caller])
                definitions = [s for o in objects.values() for s in o.symbols
                               if s.name == symbol and s.storage_class == 2 and s.section_number > 0]
                self.assertEqual(len(definitions), 1, symbol)
                proof = compare(retail, objects[owner], symbol, address, size,
                                ROOT / Path(SCENE_PROFILER_SOURCES[owner]).with_suffix('.bindings.json'))
                self.assertTrue(proof['strict_exact'], proof)

            # Includes complete variadic callers and the actual static initializer.
            for owner, symbol, address, size in (
                ('visibility', '?PrepareGeometry@VisibilityQuadTree', 0x52ef50, 252),
                ('visibility', '_$E9', 0x52d330, 16),
                ('soultree', 'Render3D@SoultreeQuadTreeRenderer', 0x504570, 166),
            ):
                proof = compare(retail, objects[owner], symbol, address, size,
                                ROOT / Path(SCENE_PROFILER_SOURCES[owner]).with_suffix('.bindings.json'))
                self.assertTrue(proof['strict_exact'], proof)

            # Terrain slot 14 is exact, but sensitive to the declaration count before it
            # (docs/compiler/OPERAND_ORDER.md section 2): a header edit can exchange the two
            # relocation targets at offsets 2200 and 2205 (3171 matching positions).
            proof = compare(retail, objects['terrain'], '?Render3D@Terrain@@', 0x506220, 3173,
                            ROOT / Path(SCENE_PROFILER_SOURCES['terrain']).with_suffix('.bindings.json'))
            self.assertEqual((proof['strict_match']['matching_positions'],
                              [(m['offset'], m['retail'], m['candidate']) for m in proof['strict_match']['mismatches']]),
                             (3173, []), proof)

            # Guard the production global, not merely a separately compiled size probe:
            # retail initializer passes 0x68ab90; its constructor writes +0,+4,+8.
            obj = objects['visibility']
            timer = next(s for s in obj.symbols
                         if s.name == '?g_visibilityTickStat@@3VPeakHold@@A')
            section = obj.sections[timer.section_number - 1]
            self.assertEqual(section.name, '.bss')
            self.assertTrue(section.characteristics & 0x80000000)
            self.assertLessEqual(timer.value + 12, section.raw_size)
            neighbors = [s.value for s in obj.symbols if s.section_number == timer.section_number
                         and s.value > timer.value and not s.name.startswith('.')]
            self.assertTrue(all(value >= timer.value + 12 for value in neighbors))


# --- render_node: Prove inherited render helpers reach complete, existing Soultree providers.
RENDER_NODE_PROVIDERS = {
    '?SetAxesPtr@SoultreeObject@@QAEXPBUVec3@@0HH@Z': (0x4fbd70, 733),
    '?SetPosition@SoultreeObject@@QAEXABUVec3@@@Z': (0x4fc660, 38),
    '?Rotate@SoultreeObject@@QAEXUVec3@@M@Z': (0x4fceb0, 465),
    '?GetSubtreeBounds@SoultreeObject@@QAEXPAUVec3@@0@Z': (0x4fe850, 74),
}
CALLERS = ('D3DIMSoulTree', 'ArcadeObject', 'Krusty3DObjects', 'LightEmitter')


@unittest.skipUnless(os.environ.get('VC6_ROOT') and EXE.is_file(),
                     'requires VC6_ROOT and private retail image')
class RenderNodeConnections(unittest.TestCase):
    def test_complete_callers_and_inherited_provider_imports(self):
        expected = json.loads((ROOT / 'config/private_bundle_expected.json').read_text())
        self.assertEqual(sha256_file(EXE), expected['mcm2_sha256'])
        retail = PEImage(EXE)
        cls = next(c for c in parse_rtti(retail) if c.name == 'D3DIMSoultreeObject')
        for name, offset in (('SoultreeObject', 0), ('GameObject', 12)):
            relation = next(b for b in cls.bases if b.name == name)
            self.assertEqual((relation.mdisp, relation.pdisp), (offset, -1))
        self.assertEqual({r.object_offset for r in cls.vtable_records}, {0, 12})

        sources = {name: 'src/krusty2/' + name + '.cpp' for name in CALLERS}
        sources.update({'soultree': 'src/krusty2/soultree.cpp',
                        'layout': 'tests/fixtures/render_node_layout.cpp'})
        with tempfile.TemporaryDirectory(prefix='mcm2-render-node-') as temp:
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

            def imports(obj):
                return {obj.symbol_by_index[r.symbol_index].name for r in obj.relocations
                        if obj.symbol_by_index[r.symbol_index].section_number == 0}

            names = set().union(*(imports(objects[name]) for name in CALLERS))
            self.assertTrue(set(RENDER_NODE_PROVIDERS) <= names)
            for method in ('SetAxesPtr', 'SetPosition', 'Rotate', 'GetSubtreeBounds'):
                self.assertFalse(any(s.startswith('?' + method + '@D3DIMSoultreeObject@@')
                                     for s in names))
            # Those two distinct unresolved boundaries are deliberately unchanged.
            self.assertIn('?SetPositionVec3@SoultreeObject@@QAEXUVector3@@@Z', names)
            self.assertIn('?Scale@SoultreeObject@@QAEXMMM@Z', names)
            definitions = {s.name for s in objects['soultree'].symbols
                           if s.section_number > 0 and s.storage_class == 2}
            self.assertTrue(set(RENDER_NODE_PROVIDERS) <= definitions)
            for symbol, (va, size) in RENDER_NODE_PROVIDERS.items():
                result = compare(retail, objects['soultree'], symbol, va, size,
                                 ROOT / 'src/krusty2/soultree.bindings.json')
                self.assertTrue(result['strict_exact'], result)

            by_source = {source: name for name, source in sources.items()}
            matched = 0
            for case in CASES:
                if case['source'] not in by_source:
                    continue
                result = compare(retail, objects[by_source[case['source']]], case['symbol'],
                                 int(case['target_va'], 0), case['target_size'],
                                 ROOT / case['bindings'])
                self.assertTrue(result['strict_exact'], result)
                matched += 1
            self.assertGreaterEqual(matched, 125)


# --- soultree_hierarchy: Rendering hierarchy calls share the actual scene providers and primary slots.
MODEL = 'src/krusty2/D3DIMSoulTree.cpp'
NODE = 'src/krusty2/soultree.cpp'
METHODS = (
    ('LoadHierarchy', 2, 0x4fdc00, 433, 0x43f950, 1257),
    ('LoadHierarchyFromParameters', 3, 0x4fddc0, 605, 0x43fe40, 543),
    ('ResetLocalMatrices', 6, 0x4fec70, 83, 0x4450c0, 280),
    ('CloneFrom', 7, 0x4feb10, 24, 0x444560, 1234),
    ('CopySubtree', 8, 0x4feb30, 252, 0x444b60, 263),
)


@unittest.skipUnless(os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires authentic VC6 and the private retail image')
class SoultreeHierarchyConnectionsTests(unittest.TestCase):
    def test_complete_providers_callers_and_primary_dispatch(self):
        import capstone
        image = Path(os.environ['MCM2_EXE']).resolve()
        self.assertEqual(hashlib.sha256(image.read_bytes()).hexdigest(),
            '31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874')
        retail = PEImage(image)
        classes = {c.name: c for c in parse_rtti(retail)}
        for name in ('SoultreeObject', 'D3DIMSoultreeObject'):
            self.assertEqual({v.object_offset for v in classes[name].vtable_records}, {0, 12})
            base = next(b for b in classes[name].bases if b.name == 'GameObject')
            self.assertEqual((base.mdisp, base.pdisp), (12, -1))
        base = next(b for b in classes['D3DIMSoultreeObject'].bases if b.name == 'SoultreeObject')
        self.assertEqual((base.mdisp, base.pdisp), (0, -1))
        decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        decoder.detail = True
        with tempfile.TemporaryDirectory(prefix='mcm2-hierarchy-') as directory:
            objects = {}
            layout = 'tests/fixtures/soultree_hierarchy_layout.cpp'
            jobs = [(s, s, []) for s in (MODEL, NODE)]
            jobs += [('render_layout', layout, []), ('physics_layout', layout, ['--extra', '/DPHYSICS_VIEW'])]
            for index, (key, source, extra) in enumerate(jobs):
                path = Path(directory) / ('unit%d.obj' % index)
                result = subprocess.run([sys.executable, str(ROOT / 'tools/compile.py'), str(ROOT / source),
                    '-o', str(path), '--vc6-root', os.environ['VC6_ROOT'], '--profile', 'vc6_o2_mt',
                    '--include', str(ROOT / 'src/krusty2'), *extra], cwd=ROOT, capture_output=True,
                    text=True, encoding='latin1', env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                objects[key] = CoffObject(path)
            # Verify every selected complete canonical body, not just changed calls.
            cases = [(c['source'], c['symbol'], int(c['target_va'], 0), c['target_size'])
                     for c in CASES if c['source'] in (MODEL, NODE)]
            manifest = ROOT / 'src/krusty2/targets.json'
            for target in json.loads(manifest.read_text()):
                if (manifest.parent / target['source']).resolve() == ROOT / NODE and target.get('expect') != 'partial':
                    cases.append((NODE, target['candidate_symbol_contains'], int(target['target_va'], 0), target['target_size']))
            strict = 0
            for source, symbol, va, size in dict.fromkeys(cases):
                self.assertTrue(compare(retail, objects[source], symbol, va, size,
                    (ROOT / source).with_suffix('.bindings.json'))['strict_exact'], symbol)
                strict += 1
            for method, slot, base_va, base_size, derived_va, derived_size in METHODS:
                for source, class_name, va, size, table, suffix in (
                    (NODE, 'SoultreeObject', base_va, base_size, 0x557c18, 'QuadTreeObject'),
                    (MODEL, 'D3DIMSoultreeObject', derived_va, derived_size, 0x5513ec, 'QuadTreeObject')):
                    obj = objects[source]
                    entry = obj.find_symbol('?' + method + '@' + class_name + '@@')
                    self.assertEqual((entry.function_size, entry.extent_source), (size, 'coff_function_aux'))
                    self.assertEqual(struct.unpack('<I', retail.bytes_at_va(table + slot * 4, 4))[0], va)
                    vtable = obj.find_symbol('??_7' + class_name + '@@6B' + suffix + '@@@')
                    reloc = next(r for r in obj.relocations if r.section_number == vtable.section_number
                                 and r.virtual_address == vtable.value + slot * 4)
                    self.assertEqual(obj.symbol_by_index[reloc.symbol_index].name, entry.name)
                caller = objects[MODEL].find_symbol('?' + method + '@D3DIMSoultreeObject@@')
                _, _, relocs = objects[MODEL].symbol_extent(caller)
                target = objects[NODE].find_symbol('?' + method + '@SoultreeObject@@').name
                self.assertEqual(sum(r.type == 0x14 and objects[MODEL].symbol_by_index[r.symbol_index].name == target
                                     for r in relocs), 1)
                decoded = list(decoder.disasm(retail.bytes_at_va(derived_va, derived_size), derived_va))
                self.assertEqual(sum(i.size for i in decoded), derived_size)
                self.assertEqual(sum(i.mnemonic == 'call' and i.operands[0].type == capstone.x86.X86_OP_IMM
                                     and i.operands[0].imm == base_va for i in decoded), 1)
            loader = objects[NODE].find_symbol('?LoadHierarchy@SoultreeObject@@')
            _, _, relocs = objects[NODE].symbol_extent(loader)
            calls = Counter(objects[NODE].symbol_by_index[r.symbol_index].name for r in relocs if r.type == 0x14)
            self.assertEqual(calls['?Read@FileStream@@QAEHPAXHH@Z'], 11)
            self.assertFalse(any('SoultreeFileStream' in s.name for s in objects[NODE].symbols))
            # Independent compiler views must dispatch through the same primary
            # slots without applying the secondary GameObject adjustment.
            for method, slot in (('Load', 2), ('Parameters', 3), ('Reset', 6), ('Clone', 7), ('Copy', 8)):
                extents = []
                for key in ('render_layout', 'physics_layout'):
                    obj = objects[key]
                    body, size, relocs = obj.symbol_extent(obj.find_symbol('_DispatchHierarchy' + method))
                    self.assertFalse(relocs)
                    extents.append((body, size))
                    instructions = list(decoder.disasm(body, 0))
                    dispatch = [i for i in instructions if i.mnemonic in ('call', 'jmp')]
                    self.assertEqual(len(dispatch), 1)
                    self.assertEqual(dispatch[0].operands[0].type, capstone.x86.X86_OP_MEM)
                    self.assertEqual(dispatch[0].operands[0].mem.disp, slot * 4)
                self.assertEqual(*extents)
            for key in ('render_layout', 'physics_layout'):
                obj = objects[key]
                self.assertEqual(obj.symbol_extent(obj.find_symbol('_HierarchyGameBase')),
                                 (bytes.fromhex('b80c000000c3'), 6, []))
            for source, symbol, va, size in json.loads(
                    (ROOT / 'tests/fixtures/soultree_hierarchy_partials.json').read_text())['functions']:
                obj = objects[source]
                bindings = {k: int(v, 0) for k, v in json.loads((ROOT / source).with_suffix('.bindings.json').read_text()).items()}
                with patch('mcm2tool.resolved_match.compare_bytes',
                           lambda original, candidate: {'digest': hashlib.sha256(candidate).hexdigest()}):
                    resolved = match_object(obj, symbol, va, b'', bindings)
                check_pin(self, pin_key('resolved_body', source, va),
                          {'function_size': obj.find_symbol(symbol).function_size, 'sha256': resolved['digest']})
            print('%d strict bodies; five base connections, eleven stream reads, five dual-view dispatch slots and two full partial fingerprints' % strict)


# --- model_construction: Existing model construction and scene helpers preserve primary/base boundaries.
CAR = 'src/krusty2/CarProcedural.cpp'
MODEL_CONSTRUCTION_MOTION = 'src/krusty2/D3DIMSoultreeMotnctrl.cpp'
MODEL_CONSTRUCTION_PARTIAL = MODEL  # DrawCurrentLod and PrepareGeometry, not exact, in the unit
MODEL_CONSTRUCTION_SOURCES = (CAR, MODEL_CONSTRUCTION_MOTION, MODEL, NODE)
HELPERS = (
    ('Vec3* SoultreeObject::GetPosition(', '?GetPosition@SoultreeObject@@QAEPAUVec3@@PAU2@@Z', 0x4fc970, 33),
    ('SoultreeObject* SoultreeObject::FindByName(', '?FindByName@SoultreeObject@@QAEPAV1@PBD@Z', 0x4fdae0, 84),
    ('void SoultreeObject::GetLocalBounds(', '?GetLocalBounds@SoultreeObject@@QAEXPAUVec3@@0@Z', 0x4fe0a0, 74),
)
CONSTRUCTOR = '??0D3DIMSoultreeObject@@QAE@H@Z'
# Complete candidate fingerprints of the unit's two nonexact bodies (renewed when
# they moved in from the sample in the bring-up copy's linked form), pinned in
# tests/pins.json as resolved_body:SOURCE:0xVA.
# Same-path baseline/current object proof additionally checks all section bytes,
# attributes and relocation destinations, including the jump table in DrawCurrentLod.
PARTIALS = (
    ('?PrepareGeometry@D3DIMSoultreeObject@@UAEHXZ', 0x443aa0),
    ('?DrawCurrentLod@D3DIMSoultreeObject@@QAEXXZ', 0x440f30),
)


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires native VC6 and the private retail image')
class ModelConstructionConnectionsTests(unittest.TestCase):
    def test_complete_callers_providers_and_native_node_boundaries(self):
        import capstone
        image = Path(os.environ['MCM2_EXE'])
        self.assertEqual(hashlib.sha256(image.read_bytes()).hexdigest(),
                         json.loads((ROOT / 'config/private_bundle_expected.json').read_text())['mcm2_sha256'])
        retail = PEImage(image)
        for table, expected_offset in ((0x5513ec, 0), (0x55137c, 12)):
            locator, = struct.unpack('<I', retail.bytes_at_va(table - 4, 4))
            _, offset, _, descriptor, hierarchy = struct.unpack('<5I', retail.bytes_at_va(locator, 20))
            self.assertEqual(offset, expected_offset)
            self.assertEqual(retail.bytes_at_va(descriptor + 8, 48).split(b'\0')[0], b'.?AVD3DIMSoultreeObject@@')
            _, _, count, array = struct.unpack('<4I', retail.bytes_at_va(hierarchy, 16))
            bases = {}
            for pointer in struct.unpack('<' + 'I' * count, retail.bytes_at_va(array, count * 4)):
                td, _, mdisp, pdisp, vdisp, _ = struct.unpack('<2I3iI', retail.bytes_at_va(pointer, 24))
                bases[retail.bytes_at_va(td + 8, 48).split(b'\0')[0]] = (mdisp, pdisp, vdisp)
            self.assertEqual(bases[b'.?AVSoultreeObject@@'], (0, -1, 0))
            self.assertEqual(bases[b'.?AVGameObject@@'], (12, -1, 0))
        decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        decoder.detail = True
        with tempfile.TemporaryDirectory(prefix='mcm2-model-connections-') as directory:
            output = Path(directory)
            extracted = output / 'soultree.cpp'
            extracted.write_text('#include <string.h>\n'
                '#include "Math3D.h"\n' + '\n\n'.join(
                    function_text((ROOT / NODE).read_text(), row[0]) for row in HELPERS))
            fixture = 'tests/fixtures/model_node_routes.cpp'
            layout = 'tests/fixtures/model_connection_layout.cpp'
            jobs = [(p, p, []) for p in (*MODEL_CONSTRUCTION_SOURCES, str(extracted), fixture)]
            jobs += [('layout', layout, []), ('motion_layout', layout, ['--extra', '/DMOTION_VIEW'])]
            objects, paths = {}, {}
            for number, (key, source, extra) in enumerate(jobs):
                path = output / ('unit%d.obj' % number)
                args = [sys.executable, str(ROOT / 'tools/compile.py'), str(ROOT / source), '-o', str(path),
                        '--vc6-root', os.environ['VC6_ROOT'], '--profile', 'vc6_o2_mt']
                if source in (MODEL_CONSTRUCTION_MOTION, NODE, str(extracted), fixture) or key == 'motion_layout':
                    args += ['--include', str(ROOT / 'src/krusty2')]
                result = subprocess.run(args + extra, cwd=ROOT, capture_output=True, text=True,
                    encoding='latin1', env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                objects[key], paths[key] = CoffObject(path), path
            for _, symbol, va, size in HELPERS:
                for key in (NODE, str(extracted)):
                    obj = objects[key]
                    entry = obj.find_symbol(symbol)
                    self.assertEqual((entry.function_size, entry.extent_source), (size, 'coff_function_aux'))
                    self.assertTrue(compare(retail, obj, symbol, va, size,
                                            (ROOT / NODE).with_suffix('.bindings.json'))['strict_exact'], (key, symbol))
            self.assertEqual(objects[MODEL].find_symbol(CONSTRUCTOR).function_size, 275)
            self.assertTrue(compare(retail, objects[MODEL], CONSTRUCTOR, 0x43f160, 275,
                                    (ROOT / MODEL).with_suffix('.bindings.json'))['strict_exact'])
            for key in ('layout', 'motion_layout'):
                for symbol in ('_LocalModelSecondary', '_CanonicalModelSecondary'):
                    self.assertEqual(objects[key].symbol_extent(objects[key].find_symbol(symbol)),
                                     (bytes.fromhex('b80c000000c3'), 6, []))
            # Four actual allocation/constructor boundaries, and the complete
            # Car and render call paths. Assert the emitted and retail direct calls.
            callers = (
                (CAR, 'Create@CarProcedural', 0x42f600, 1020,
                 ((CONSTRUCTOR, 0x43f160, 1), (HELPERS[0][1], 0x4fc970, 1),
                  (HELPERS[1][1], 0x4fdae0, 7), (HELPERS[2][1], 0x4fe0a0, 1))),
                (MODEL_CONSTRUCTION_MOTION, 'BuildModel@D3DIMSoultreeCharacter', 0x445a70, 1021,
                 ((CONSTRUCTOR, 0x43f160, 2),)),
                (MODEL_CONSTRUCTION_MOTION, 'CopyModelFrom@D3DIMSoultreeCharacter', 0x445ec0, 248,
                 ((CONSTRUCTOR, 0x43f160, 1),)),
                (MODEL, 'ComputeSubtreeBounds@D3DIMSoultreeObject', 0x4434b0, 243,
                 ((HELPERS[2][1], 0x4fe0a0, 1),)),
            )
            for source, symbol, va, size, wanted in callers:
                obj = objects[source]
                self.assertTrue(compare(retail, obj, symbol, va, size,
                                        (ROOT / source).with_suffix('.bindings.json'))['strict_exact'], symbol)
                _, _, relocs = obj.symbol_extent(obj.find_symbol(symbol))
                calls = Counter(obj.symbol_by_index[r.symbol_index].name for r in relocs if r.type == 0x14)
                code = list(decoder.disasm(retail.bytes_at_va(va, size), va))
                self.assertEqual(sum(i.size for i in code), size)
                direct = Counter(i.operands[0].imm for i in code if i.mnemonic == 'call'
                                 and i.operands[0].type == capstone.x86.X86_OP_IMM)
                for target, address, count in wanted:
                    self.assertEqual(calls[target], count)
                    self.assertEqual(direct[address], count)
                if source != MODEL:
                    self.assertEqual(sum(i.mnemonic == 'push' and i.operands[0].type == capstone.x86.X86_OP_IMM
                                         and i.operands[0].imm == 0x2d8 for i in code), wanted[0][2])
            cases = [(c['source'], c['symbol'], int(c['target_va'], 0), c['target_size'], c['bindings'])
                     for c in CASES if c['source'] in MODEL_CONSTRUCTION_SOURCES]
            for manifest in ('src/krusty2/targets.json',):
                for target in json.loads((ROOT / manifest).read_text()):
                    if 'source' not in target or not target.get('bindings') or target.get('expect') == 'partial':
                        continue
                    source = (Path(manifest).parent / target['source']).as_posix()
                    if source in MODEL_CONSTRUCTION_SOURCES:
                        cases.append((source, target['candidate_symbol_contains'], int(target['target_va'], 0),
                                      target['target_size'], (Path(manifest).parent / target['bindings']).as_posix()))
            strict = 0
            for source, symbol, va, size, binding in dict.fromkeys(cases):
                self.assertTrue(compare(retail, objects[source], symbol, va, size, ROOT / binding)['strict_exact'],
                                (source, symbol, va, size))
                strict += 1
            bindings = {k: int(v, 0) for k, v in json.loads((ROOT / MODEL_CONSTRUCTION_PARTIAL).with_suffix('.bindings.json').read_text()).items()}
            for symbol, va in PARTIALS:
                with patch('mcm2tool.resolved_match.compare_bytes',
                           lambda original, candidate: {'digest': hashlib.sha256(candidate).hexdigest()}):
                    result = match_object(objects[MODEL_CONSTRUCTION_PARTIAL], symbol, va, b'', bindings)
                check_pin(self, pin_key('resolved_body', MODEL_CONSTRUCTION_PARTIAL, va),
                          {'function_size': objects[MODEL_CONSTRUCTION_PARTIAL].find_symbol(symbol).function_size, 'sha256': result['digest']})
            compiler = Path(os.environ['VC6_ROOT'])
            linker = find_child_ci(find_vc6_bin(compiler), 'link.exe')
            libraries = find_child_ci(infer_vc98_root(compiler), 'lib')
            executable = output / 'model_nodes.exe'
            result = subprocess.run([str(linker), '/nologo', '/subsystem:console', f'/out:{executable}',
                f'/libpath:{libraries}', str(paths[str(extracted)]), str(paths[fixture]), 'kernel32.lib'],
                cwd=ROOT, capture_output=True, text=True, encoding='latin1')
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            result = subprocess.run([str(executable)], capture_output=True, text=True, timeout=30)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertIn('Model nodes: 17416 lookup, position and bounds cases passed', result.stdout)
            print('%d strict cases, two complete partial fingerprints, three dual-strict native helpers; %s' %
                  (strict, result.stdout.strip()))


# --- model_render_state: Primary model render-state calls use complete existing source providers.
MODEL_RENDER_STATE_SOURCES = ('src/krusty2/Bike.cpp', 'src/krusty2/Vehicle.cpp',
    'src/krusty2/KrustyBike.cpp', 'src/krusty2/bikerace.cpp',
    'src/krusty2/krustyui.cpp', 'src/krusty2/SceneManager.cpp',
    'src/krusty2/SoulTreePhysics.cpp',
    MODEL, NODE)
MODEL_RENDER_STATE_PROVIDERS = (
    ('SetUseLighting', 'int value', 0x4444c0, 23),
    ('ClearScreenRects', '', 0x4444e0, 55),
    ('SetLod', 'int lod', 0x444d00, 56),
    ('SetLowestLod', 'int lod', 0x444d40, 32),
    ('SetLodThreshold', 'float value', 0x444d60, 19),
    ('ApplyLodSettings', 'int index', 0x4451e0, 81),
)
RENAMES = {
    '?SetUseLighting@' + view + '@@QAEXH@Z': '?SetUseLighting@D3DIMSoultreeObject@@QAEXH@Z'
    for view in ('BikeA1A0', 'KrustyUISoultreeObjectView', 'SceneSoultreeObjectView', 'SoultreeD3DNode')}
RENAMES.update({
    '?ClearScreenRects@BikeA1A0@@QAEXXZ': '?ClearScreenRects@D3DIMSoultreeObject@@QAEXXZ',
    '?Method_004444E0@VehSceneNodeView@@QAEXXZ': '?ClearScreenRects@D3DIMSoultreeObject@@QAEXXZ',
    '?SetLod@KbXform@@QAEXH@Z': '?SetLod@D3DIMSoultreeObject@@QAEXH@Z',
    '?SetLowestLod@KbXform@@QAEXH@Z': '?SetLowestLod@D3DIMSoultreeObject@@QAEXH@Z',
    '?ApplyLodSettings@SceneSoultreeObjectView@@QAEXH@Z': '?ApplyLodSettings@D3DIMSoultreeObject@@QAEXH@Z',
})


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires native VC6 and the private retail image')
class ModelRenderStateConnectionsTests(unittest.TestCase):
    def test_complete_callers_and_native_state_boundaries(self):
        image = Path(os.environ['MCM2_EXE'])
        self.assertEqual(hashlib.sha256(image.read_bytes()).hexdigest(),
            json.loads((ROOT / 'config/private_bundle_expected.json').read_text())['mcm2_sha256'])
        retail = PEImage(image)
        classes = {c.name: c for c in parse_rtti(retail)}
        model = classes['D3DIMSoultreeObject']
        self.assertEqual({r.object_offset for r in model.vtable_records}, {0, 12})
        for name, offset in (('SoultreeObject', 0), ('GameObject', 12)):
            relation = next(b for b in model.bases if b.name == name)
            self.assertEqual((relation.mdisp, relation.pdisp), (offset, -1))
        relation = next(b for b in classes['SoultreePhysicsObject'].bases if b.name == 'D3DIMSoultreeObject')
        self.assertEqual((relation.mdisp, relation.pdisp), (0x21c, -1))
        evidence = json.loads((ROOT / 'tests/fixtures/model_render_state_partials.json').read_text())
        with tempfile.TemporaryDirectory(prefix='mcm2-model-state-') as directory:
            output = Path(directory)
            extracted = output / 'D3DIMSoulTree.cpp'
            extracted.write_text('#include "' + (ROOT / MODEL).with_suffix('.h').as_posix() + '"\n' +
                '\n\n'.join(function_text((ROOT / MODEL).read_text(), 'void D3DIMSoultreeObject::' + name + '(')
                             for name, _, _, _ in MODEL_RENDER_STATE_PROVIDERS) + '\n\n' +
                function_text((ROOT / NODE).read_text(), 'void SoultreeObject::SetFlag14c('))
            fixture = 'tests/fixtures/model_render_state.cpp'
            layout = 'tests/fixtures/model_state_layout.cpp'
            jobs = [(p, p, []) for p in (*MODEL_RENDER_STATE_SOURCES, str(extracted), fixture)]
            jobs += [('layout', layout, []), ('physics_layout', layout, ['--extra', '/DPHYSICS_VIEW'])]
            objects, paths = {}, {}
            for number, (key, source, extra) in enumerate(jobs):
                path = output / ('unit%d.obj' % number)
                args = [sys.executable, str(ROOT / 'tools/compile.py'), str(ROOT / source), '-o', str(path),
                    '--vc6-root', os.environ['VC6_ROOT'], '--profile', 'vc6_o2_mt']
                if '/krusty2/' in source or '/physics/' in source or key == 'physics_layout':
                    args += ['--include', str(ROOT / 'src/krusty2')]
                result = subprocess.run(args + extra, cwd=ROOT, capture_output=True, text=True,
                    encoding='latin1', env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                objects[key], paths[key] = CoffObject(path), path
            for name, _, va, size in MODEL_RENDER_STATE_PROVIDERS:
                symbol = '?' + name + '@D3DIMSoultreeObject@@'
                for key in (MODEL, str(extracted)):
                    entry = objects[key].find_symbol(symbol)
                    self.assertEqual((entry.function_size, entry.extent_source), (size, 'coff_function_aux'))
                    self.assertTrue(compare(retail, objects[key], symbol, va, size,
                        (ROOT / MODEL).with_suffix('.bindings.json'))['strict_exact'], (key, symbol))
            for key in (NODE, str(extracted)):
                symbol = '?SetFlag14c@SoultreeObject@@QAEXXZ'
                self.assertEqual(objects[key].find_symbol(symbol).function_size, 11)
                self.assertTrue(compare(retail, objects[key], symbol, 0x4fdb40, 11,
                    (ROOT / NODE).with_suffix('.bindings.json'))['strict_exact'])
            for key in ('layout', 'physics_layout'):
                self.assertEqual(objects[key].symbol_extent(objects[key].find_symbol('_ModelGameBase')),
                    (bytes.fromhex('b80c000000c3'), 6, []))
            self.assertEqual(objects['physics_layout'].symbol_extent(objects['physics_layout'].find_symbol('_PhysicsModelBase')),
                (bytes.fromhex('b81c020000c3'), 6, []))
            imported = set()
            counts = []
            for source in MODEL_RENDER_STATE_SOURCES[:7]:
                obj = objects[source]
                names = [obj.symbol_by_index[r.symbol_index].name for r in obj.relocations if r.type == 0x14]
                counts.append(sum(name in RENAMES.values() for name in names))
                imported.update(names)
                self.assertFalse(set(names) & RENAMES.keys(), source)
            # The two Load branches share one emitted SetLod call site. bikerace.cpp's
            # 27 are SetDetailLevel's six ApplyLodSettings, Create's three 0x004444c0
            # calls, and the camera's StartFollowing (inlined three times in AimCamera)
            # with two SetLod and four SetLowestLod calls each.
            self.assertEqual(counts, [2, 1, 7, 27, 3, 7, 2])
            self.assertTrue(set(RENAMES.values()) <= imported)
            cases = [(c['source'], c['symbol'], int(c['target_va'], 0), c['target_size'], ROOT / c['bindings'])
                     for c in CASES if c['source'] in MODEL_RENDER_STATE_SOURCES]
            for base in ('src/krusty2', 'samples/physics'):
                for manifest in (ROOT / base).rglob('targets.json'):
                    for target in json.loads(manifest.read_text()):
                        if not target.get('source') or not target.get('bindings'): continue
                        source = (manifest.parent / target['source']).resolve().relative_to(ROOT).as_posix()
                        if source in MODEL_RENDER_STATE_SOURCES:
                            cases.append((source, target['candidate_symbol_contains'], int(target['target_va'], 0),
                                          target['target_size'], manifest.parent / target['bindings']))
            partial = {tuple(row) for row in evidence['partials']}
            for source, symbol, va, size in evidence['partials']:
                cases.append((source, symbol, va, size, (ROOT / source).with_suffix('.bindings.json')))
            strict = preserved = 0
            for source, symbol, va, size, binding in dict.fromkeys(cases):
                result = compare(retail, objects[source], symbol, va, size, binding)
                key = (source, symbol, va, size)
                if key not in partial:
                    self.assertTrue(result['strict_exact'], key); strict += 1
                else:
                    with patch('mcm2tool.resolved_match.compare_bytes',
                               lambda original, candidate: {'digest': hashlib.sha256(candidate).hexdigest()}):
                        resolved = match_object(objects[source], symbol, va, b'',
                            {k: int(v, 0) for k, v in json.loads(binding.read_text()).items()})
                    check_pin(self, pin_key('resolved', source, va), near_miss(result, resolved['digest'])); preserved += 1
            check_pin(self, 'case_count:tests/test_scene_connections.py:model_render_state', preserved)
            for source, symbol, va in evidence['additional_functions']:
                bindings = {k: int(v, 0) for k, v in json.loads((ROOT / source).with_suffix('.bindings.json').read_text()).items()}
                with patch('mcm2tool.resolved_match.compare_bytes',
                           lambda original, candidate: {'digest': hashlib.sha256(candidate).hexdigest()}):
                    resolved = match_object(objects[source], symbol, va, b'', bindings)
                check_pin(self, pin_key('resolved_body', source, va),
                          {'function_size': objects[source].find_symbol(symbol).function_size, 'sha256': resolved['digest']})
            compiler = Path(os.environ['VC6_ROOT'])
            linker = find_child_ci(find_vc6_bin(compiler), 'link.exe')
            libraries = find_child_ci(infer_vc98_root(compiler), 'lib')
            executable = output / 'model_state.exe'
            result = subprocess.run([str(linker), '/nologo', '/subsystem:console', f'/out:{executable}',
                f'/libpath:{libraries}', str(paths[str(extracted)]), str(paths[fixture]), 'kernel32.lib'],
                cwd=ROOT, capture_output=True, text=True, encoding='latin1')
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            result = subprocess.run([str(executable)], capture_output=True, text=True, timeout=30)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertIn('Model render state: 29040 complete storage cases passed', result.stdout)
            print('%d strict cases, 28 complete candidate fingerprints, seven dual-strict helpers; %s' %
                  (strict, result.stdout.strip()))


# --- d3dim_vtable: Seven existing D3DIM primary virtual providers through the physics view.
SOUL='src/krusty2/SoulTreePhysics.cpp'
D3DIM_VTABLE_PROVIDERS=(0x43f950,0x43fe40,0x4440a0,0x444140,0x4450c0,0x444560,0x444b60)

@unittest.skipUnless(os.name=='nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),'requires authentic VC6 and private retail')
class D3dimVtableConnections(unittest.TestCase):
 def test_complete_providers_tables_offsets_and_dispatch(self):
  import capstone
  image=Path(os.environ['MCM2_EXE']);self.assertEqual(hashlib.sha256(image.read_bytes()).hexdigest(),'31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874')
  pe=PEImage(image);word=lambda va:struct.unpack('<I',pe.bytes_at_va(va,4))[0]
  # Raw COLs distinguish the D3DIM primary from both kinds of GameObject.
  for name,table,col,offset in (('D3DIMSoultreeObject',0x5513ec,0x55b2b8,0),('D3DIMSoultreeObject',0x55137c,0x55b248,12),('SoultreePhysicsObject',0x557f54,0x55f168,0),('SoultreePhysicsObject',0x557f28,0x55f118,0x21c),('SoultreePhysicsObject',0x557eb8,0x55f100,0x228),('SoultreePhysicsObject',0x557e48,0x55f0e8,0x4f8)):
   self.assertEqual(word(table-4),col);self.assertEqual(word(col+4),offset)
   self.assertEqual(pe.bytes_at_va(word(col+12)+8,80).split(b'\0')[0],('.?AV'+name+'@@').encode())
  for table in (0x5513ec,0x557f28):self.assertEqual(struct.unpack('<7I',pe.bytes_at_va(table+8,28)),D3DIM_VTABLE_PROVIDERS)
  classes={c.name:c for c in parse_rtti(pe)}
  for cls,base,offset in (('D3DIMSoultreeObject','SoultreeObject',0),('D3DIMSoultreeObject','GameObject',12),('SoultreePhysicsObject','D3DIMSoultreeObject',0x21c),('SoultreePhysicsObject','GameObject',0x228)):
   self.assertTrue(any(b.name==base and b.mdisp==offset and b.pdisp==-1 for b in classes[cls].bases))
  md=capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_32)
  instructions={i.address:(i.mnemonic,i.op_str)for va,size in ((0x43f160,275),(0x5037c0,194))for i in md.disasm(pe.bytes_at_va(va,size),va)}
  expected={0x43f169:('mov','esi, ecx'),0x43f16c:('call','0x4fb2b0'),0x43f17b:('mov','dword ptr [esi], 0x5513ec'),0x43f183:('mov','dword ptr [esi + 0xc], 0x55137c'),0x43f269:('mov','eax, esi'),0x43f270:('ret','4'),0x5037e0:('mov','esi, ecx'),0x5037f5:('lea','ecx, [esi + 0x4f8]'),0x503817:('call','0x500aa0'),0x503820:('lea','edi, [esi + 0x21c]'),0x503827:('mov','ecx, edi'),0x503829:('call','0x43f160'),0x503831:('mov','dword ptr [esi], 0x557f54'),0x503837:('mov','dword ptr [edi], 0x557f28'),0x50383d:('mov','dword ptr [esi + 0x228], 0x557eb8'),0x50384a:('mov','dword ptr [ecx + esi + 4], 0x557e48'),0x50386e:('mov','dword ptr [esi + 8], eax'),0x503871:('mov','eax, esi'),0x50387f:('ret','8')}
  for va,row in expected.items():self.assertEqual(instructions[va],row,hex(va))
  pins=json.loads((ROOT/'tests/fixtures/d3dim_vtable_objects.json').read_text())
  with tempfile.TemporaryDirectory(prefix='mcm2-d3dim-vtable-')as directory:
   out=Path(directory);compiled={};paths={};vc=Path(os.environ['VC6_ROOT'])
   def compile_source(source,key=None,flag=None):
    key=key or source
    if key in compiled:return compiled[key]
    obj=out/('%d.obj'%len(compiled));cmd=[sys.executable,str(TOOL_ROOT/'tools/compile.py'),str(ROOT/source),'-o',str(obj),'--vc6-root',str(vc),'--profile','vc6_o2_mt','--include',str(ROOT/'src/krusty2')]
    if flag:cmd+=['--extra',flag]
    r=subprocess.run(cmd,capture_output=True,text=True,encoding='latin1',env={**os.environ,'PYTHONPATH':str(TOOL_ROOT)})
    self.assertEqual(r.returncode,0,r.stdout+r.stderr);compiled[key]=CoffObject(obj);paths[key]=obj;return compiled[key]
   for source in pins['objects']:
    obj=compile_source(source)
    rows = whole_object(obj, tuple(pins['filenames']), (ROOT,))
    actual=dict(sections=len(rows),relocations=sum(len(r[-1])for r in rows),sha256=hashlib.sha256(json.dumps(rows,separators=(',',':')).encode()).hexdigest())
    check_pin(self,'d3dim_vtable:'+source,actual)
   strict=0
   for row in pins['strict']:
    obj=compile_source(row['source']);r=compare(pe,obj,row['symbol'],int(row['target_va'],16),row['target_size'],ROOT/row['bindings'])
    self.assertTrue(r['strict_exact'],(row,r));strict+=1
    if int(row['target_va'],16)in D3DIM_VTABLE_PROVIDERS:
     slot=D3DIM_VTABLE_PROVIDERS.index(int(row['target_va'],16));returns=[i.op_str for i in md.disasm(pe.bytes_at_va(int(row['target_va'],16),row['target_size']),int(row['target_va'],16))if i.mnemonic=='ret']
     self.assertEqual(returns,[['4'],[''],['4'],[''],[''],['4','4'],['8']][slot])
   check_pin(self,'case_count:tests/test_scene_connections.py:d3dim_vtable',strict)
   for source,symbol,va,extent in pins['partials']:
    binding=ROOT/source.replace('.cpp','.bindings.json');obj=compiled[source];r=compare(pe,obj,symbol,va,extent,binding)
    with patch('mcm2tool.resolved_match.compare_bytes',lambda a,b:{'digest':hashlib.sha256(b).hexdigest()}):resolved=match_object(obj,symbol,va,b'',{k:int(v,0)for k,v in json.loads(binding.read_text()).items()})
    check_pin(self,pin_key('resolved',source,va),near_miss(r,resolved['digest']))
   obj=compiled[SOUL];table=obj.find_symbol('??_7SoultreePhysicsObject@@6BQuadTreeObject@@@')
   for slot,(old,new)in enumerate(pins['renames'].items(),2):
    self.assertFalse(any(s.name==old for s in obj.symbols))
    rel=[r for r in obj.relocations if obj.symbol_by_index[r.symbol_index].name==new]
    self.assertEqual([(r.section_number,r.virtual_address-table.value,r.type)for r in rel],[(table.section_number,slot*4,6)])
   # Fixture-only nonvirtual observers test both real declaration views. They
   # do not stand in for provider behavior or execute game hierarchy loading.
   fixture='tests/fixtures/d3dim_physics_dispatch.cpp'
   for key,flag in (('physics','/DPHYSICS_VIEW'),('render','/DRENDER_VIEW'),('observer',None)):compile_source(fixture,key,flag)
   for key,name in (('physics','_PhysicsDispatch'),('render','_RenderDispatch')):
    raw,_,_=compiled[key].symbol_extent(compiled[key].find_symbol(name))
    ins=list(md.disasm(raw,0));indirect=[i.op_str for i in ins if i.mnemonic in ('call','jmp')and '['in i.op_str and ('eax'in i.op_str or 'edx'in i.op_str)]
    for offset in (8,12,16,20,24,28,32):self.assertTrue(any(('+ '+hex(offset)+']')in s or ('+ '+str(offset)+']')in s for s in indirect),(key,offset,indirect))
   exe=out/'dispatch.exe';r=subprocess.run([str(find_child_ci(find_vc6_bin(vc),'link.exe')),'/nologo','/subsystem:console','/opt:ref','/out:'+str(exe),'/libpath:'+str(find_child_ci(infer_vc98_root(vc),'lib')),*(str(paths[k])for k in ('physics','render','observer')),'kernel32.lib'],capture_output=True,text=True,encoding='latin1')
   self.assertEqual(r.returncode,0,r.stdout+r.stderr)
   r=subprocess.run([str(exe)],capture_output=True,text=True,timeout=30);self.assertEqual(r.returncode,0,r.stdout+r.stderr)
   self.assertEqual(r.stdout.strip(),'896 cross-view dispatch cases preserve primary receiver and argument bits')
   print(f'{strict} strict checks; seven complete objects; two unchanged partials; seven table entries; '+r.stdout.strip())


# --- resource: Native ABI/provider proof for shared scene and resource-manager declarations.
RESOURCE_PROVIDERS = {
    '??0ResourceManager@@QAE@XZ': (0x4e8e80, 22),
    '??1ResourceManager@@QAE@XZ': (0x4e8ea0, 159),
    '?FindItem@ResourceManager@@QAEPAVResourceItem@@PBDH@Z': (0x4e9360, 133),
    '?AddLooseFile@ResourceManager@@QAEHPBD0@Z': (0x4e9430, 640),
    '?AddObject@ResourceManager@@QAEHPBDPAX@Z': (0x4e96b0, 383),
    '?SetItemObject@ResourceManager@@QAEXPAX0@Z': (0x4e9010, 31),
    '?RemoveArchiveItems@ResourceManager@@QAEHPAVFileStream@@@Z': (0x4e9830, 194),
}


@unittest.skipUnless(os.environ.get('VC6_ROOT') and EXE.is_file(),
                     'requires authentic VC6_ROOT and private retail EXE')
class ResourceConnectionTests(unittest.TestCase):
    def test_real_callers_join_strict_providers_and_scene_lifecycle(self):
        expected = json.loads((ROOT / 'config/private_bundle_expected.json').read_text())
        self.assertEqual(hashlib.sha256(EXE.read_bytes()).hexdigest(), expected['mcm2_sha256'])
        retail = PEImage(EXE)
        sources = {name: f'src/krusty2/{name}.cpp' for name in (
            'ResourceManager', 'SceneManager', 'Texmap', 'PCAudio',
            'Palette8', 'Quantize', 'gameui', 'EcoSystem', 'krustyui')}
        sources['layout'] = 'tests/fixtures/resource_connections.cpp'
        with tempfile.TemporaryDirectory(prefix='mcm2-resource-connections-') as directory:
            objects = {}
            for name, source in sources.items():
                obj = Path(directory) / (name + '.obj')
                result = subprocess.run([
                    sys.executable, str(ROOT / 'tools/compile.py'), str(ROOT / source),
                    '-o', str(obj), '--vc6-root', os.environ['VC6_ROOT'],
                    '--profile', 'vc6_o2_mt', '--include', str(ROOT / 'src/krusty2'),
                ], cwd=ROOT, capture_output=True, text=True, encoding='latin-1',
                    env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                objects[name] = CoffObject(obj)
            def imports(obj):
                return {obj.symbol_by_index[r.symbol_index].name for r in obj.relocations
                        if obj.symbol_by_index[r.symbol_index].section_number == 0}
            callers = set().union(*(imports(obj) for name, obj in objects.items()
                                    if name not in ('ResourceManager', 'layout')))
            self.assertTrue(set(RESOURCE_PROVIDERS) <= callers)
            for symbol, (address, size) in RESOURCE_PROVIDERS.items():
                proof = compare(retail, objects['ResourceManager'], symbol, address, size,
                                ROOT / 'src/krusty2/ResourceManager.bindings.json')
                self.assertTrue(proof['strict_exact'], proof)
            scene = imports(objects['SceneManager'])
            self.assertTrue(set(list(RESOURCE_PROVIDERS)[:2]) <= scene)
            for name, obj in objects.items():
                self.assertFalse(any('UnknownSceneResourceManager' in s.name or
                                     'UnknownResourceEntry@@' in s.name for s in obj.symbols), name)
                self.assertNotIn('?SetItemObject@ResourceManager@@QAEXPAXH@Z', imports(obj))
                self.assertNotIn('?AddObject@ResourceManager@@QAEXPBDH@Z', imports(obj))


if __name__ == '__main__':
    unittest.main()
