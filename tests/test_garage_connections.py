"""Garage scene and shadow callers joined to their providers.

Retail facts and native checks, one section per join; a section's name is
the item suffix of its pins (tests/pins.json):
- garage_light: Native caller/provider and retail inheritance proof for garage lights.
- garage_material: Garage material replacement retains the primary model receiver and full caller objects.
- garage_preview: Garage character and plate-painter calls join complete existing providers.
- garage_setter: Garage scene setter calls retain complete bytes and canonical primary receivers.
- garage_shadow: Garage shadow calls preserve complete bodies and use existing providers.
- shadow_getter: Shadow matrix/bounds calls use complete scene providers without changing partials.
"""
from __future__ import annotations
import json
import os
import subprocess
import sys
import tempfile
import unittest
import hashlib
import struct
from pathlib import Path
from mcm2tool.coff import CoffObject
from mcm2tool.pe import PEImage
from mcm2tool.rtti import parse_rtti
from mcm2tool.toolchain import sha256_file, find_child_ci, find_vc6_bin, infer_vc98_root
from tools.match import compare
from mcm2tool.pin_registry import check_pin, key as pin_key, near_miss
from tools.run_calibration import CASES
from test_edit_box_on_char import extract
from test_edit_box_draw import signature
from test_ui_connections import pin, FILENAMES
from object_views import whole_object, function_text
from unittest.mock import patch
from mcm2tool.resolved_match import match_object


# --- garage_light: Native caller/provider and retail inheritance proof for garage lights.
ROOT = Path(__file__).resolve().parents[1]
EXE = Path(os.environ.get('MCM2_EXE', ROOT / 'work/game/mcm2.exe'))
PROVIDERS = {
    '??0LightEmitter@@QAE@H@Z': (0x49deb0, 227),
    '?Create@LightEmitter@@QAEPAV1@PAVRenderTarget@@HIPBUVector3@@1MHHPAVTextureMapManager@@PBDH@Z': (0x49e230, 348),
    '??0LightManager@@QAE@H@Z': (0x49e390, 78),
    '?AddLight@LightManager@@QAEXPAVLightEmitter@@@Z': (0x49e470, 23),
}


@unittest.skipUnless(os.environ.get('VC6_ROOT') and EXE.is_file(),
                     'requires authentic VC6_ROOT and private retail EXE')
class GarageLightConnectionTests(unittest.TestCase):
    def test_complete_garage_caller_joins_existing_light_providers(self):
        expected = json.loads((ROOT / 'config/private_bundle_expected.json').read_text())
        self.assertEqual(sha256_file(EXE), expected['mcm2_sha256'])
        retail = PEImage(EXE)
        classes = {c.name: c for c in parse_rtti(retail)}
        for name, vtable in [('LightEmitter', 0x5550cc), ('LightManager', 0x555144)]:
            cls = classes[name]
            self.assertTrue(any(r.object_offset == 0 and vtable in r.vtables
                                for r in cls.vtable_records))
            base = next(b for b in cls.bases if b.name == 'GameObject')
            self.assertEqual((base.mdisp, base.pdisp), (0, -1))
        sources = {
            'KrustyUI': 'src/krusty2/krustyui.cpp',
            'LightEmitter': 'src/krusty2/LightEmitter.cpp',
            'layout': 'tests/fixtures/garage_light_connections.cpp',
        }
        with tempfile.TemporaryDirectory(prefix='mcm2-garage-lights-') as directory:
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
            caller = objects['KrustyUI']
            imports = {caller.symbol_by_index[r.symbol_index].name for r in caller.relocations
                       if caller.symbol_by_index[r.symbol_index].section_number == 0}
            self.assertTrue(set(PROVIDERS) <= imports)
            self.assertFalse(any('UnknownKrustyUILight' in s.name for s in caller.symbols))
            proof = compare(retail, caller, '?BuildGarageScene@KrustyUI@@QAEXH@Z',
                            0x498cf0, 3114, ROOT / 'src/krusty2/krustyui.bindings.json')
            self.assertTrue(proof['strict_exact'], proof)
            for symbol, (address, size) in PROVIDERS.items():
                proof = compare(retail, objects['LightEmitter'], symbol, address, size,
                                ROOT / 'src/krusty2/LightEmitter.bindings.json')
                self.assertTrue(proof['strict_exact'], proof)
            # Native base conversions must preserve both null and nonnull addresses.
            for symbol in ('?GarageEmitterBase@@YAPAVGameObject@@PAVLightEmitter@@@Z',
                           '?GarageManagerBase@@YAPAVGameObject@@PAVLightManager@@@Z'):
                obj = objects['layout']
                entry = next(s for s in obj.symbols if s.name == symbol)
                section = obj.sections[entry.section_number - 1]
                start = section.raw_ptr + entry.value
                self.assertEqual(entry.function_size, 5)
                self.assertEqual(obj.data[start:start + 5], bytes.fromhex('8b442404c3'))


# --- garage_material: Garage material replacement retains the primary model receiver and full caller objects.
SOURCES = ('src/krusty2/dlgprocs.cpp', 'src/krusty2/ProCircuitProcs.cpp')
RENDER = 'src/krusty2/D3DIMSoulTree.cpp'
GARAGE = 'src/krusty2/krustyui.cpp'
CHARACTER = 'src/krusty2/D3DIMSoultreeMotnctrl.cpp'
MATERIAL = 'src/krusty2/SoultreeMaterial.cpp'
PROVIDER = '?ReplaceMaterialTexture@D3DIMSoultreeObject@@QAEHHPBDPAUTextureContext@@@Z'
OLD = '?ReplaceMaterialTexture@DialogSoultreeObjectView@@QAEXHPBDPAPAVTextureMapManager@@@Z'
OTHER_OLD = '?ReplaceMaterialTexture@UnknownProCircuitSkinned@@QAEXHPBDPAPAVTextureMapManager@@@Z'
CALLER = '?RenderPre3D@SPBikeRiderDlg@@UAEHXZ'
OTHER_CALLER = '?RenderPre3D@PCCentralBikeRiderDlg@@UAEHXZ'


def material_object(obj):
    # Reuse the complete-section representation, extending only its explicit
    # filename allowlist for the two added caller paths.
    return whole_object(obj, FILENAMES + SOURCES[1:], normalize_paths=True)


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires authentic native VC6 and hash-pinned retail')
class GarageMaterialConnectionsTests(unittest.TestCase):
    def test_whole_objects_primary_receiver_and_actual_replacement(self):
        import capstone
        image_path = Path(os.environ['MCM2_EXE']).resolve()
        image = PEImage(image_path)
        self.assertEqual(hashlib.sha256(image.data).hexdigest(),
                         '31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874')
        expected = json.loads((ROOT/'tests/fixtures/garage_material_objects.json').read_text())
        self.assertEqual(expected['renames'], {OLD: PROVIDER, OTHER_OLD: PROVIDER})
        decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        decoder.detail = True

        def decode(va, size):
            code = list(decoder.disasm(image.bytes_at_va(va, size), va))
            self.assertEqual(sum(i.size for i in code), size)
            return code

        # Type names/COL and primary/secondary offsets are checked independently
        # of the source spelling of the old plateTexture field.
        classes = {c.name: c for c in parse_rtti(image)}
        model = classes['D3DIMSoultreeObject']
        for table, offset in ((0x5513ec, 0), (0x55137c, 12)):
            locator, = struct.unpack('<I', image.bytes_at_va(table-4, 4))
            _, actual, _, descriptor, _ = struct.unpack('<5I', image.bytes_at_va(locator, 20))
            self.assertEqual(actual, offset)
            self.assertEqual(image.bytes_at_va(descriptor+8, len(b'.?AVD3DIMSoultreeObject@@')), b'.?AVD3DIMSoultreeObject@@')
        for name, offset in (('SoultreeObject', 0), ('GameObject', 12)):
            base = next(b for b in model.bases if b.name == name)
            self.assertEqual((base.mdisp, base.pdisp), (offset, -1))
        character = classes['D3DIMSoultreeCharacter']
        self.assertTrue(any(t.object_offset == 0 and 0x551530 in t.vtables
                            for t in character.vtable_records))
        self.assertEqual(image.bytes_at_va(character.bases[0].type_va+8, len(b'.?AVD3DIMSoultreeCharacter@@')),
                         b'.?AVD3DIMSoultreeCharacter@@')
        self.assertEqual(struct.unpack('<I', image.bytes_at_va(0x551530, 4))[0], 0x445a70)
        code = {i.address: (i.mnemonic, i.op_str) for va, size in
                ((0x498cf0, 3114), (0x445a70, 1021), (0x44ffc0, 257), (0x4d77d0, 236)) for i in decode(va, size)}
        for va, instruction in {
            0x499548: ('push', '0x240'), 0x49956e: ('call', '0x4455b0'),
            0x499577: ('mov', 'dword ptr [ebp + 0x46c], eax'),
            0x4995a7: ('call', 'dword ptr [edx + 0x2c]'),
            0x4996d5: ('push', '0x240'), 0x4996f7: ('call', '0x4455b0'),
            0x499709: ('mov', 'dword ptr [ecx + edi + 0xc0], eax'),
            0x499741: ('call', 'dword ptr [eax + 0x2c]'),
            0x445b29: ('call', '0x43f160'),
            0x445b45: ('mov', 'dword ptr [ebp + 0x1a0], eax'),
            0x445b6a: ('mov', 'eax, dword ptr [ebp + 0x1a0]'),
            0x445b74: ('add', 'eax, 0xc'),
            0x450035: ('mov', 'ecx, dword ptr [eax + edx*8 + 0xc0]'),
            0x45003c: ('mov', 'ecx, dword ptr [ecx + 0x1a0]'),
            0x450042: ('call', '0x444c70'),
            0x450047: ('mov', 'dword ptr [esi + 0x7f84], 0'),
            0x45009e: ('mov', 'eax, dword ptr [edi + 0x46c]'),
            0x4500a6: ('mov', 'ecx, dword ptr [eax + 0x1a0]'),
            0x4500ac: ('call', '0x444c70'),
            0x4500b1: ('mov', 'dword ptr [esi + 0x7f88], 0'),
            0x4d782c: ('mov', 'ecx, dword ptr [eax + edx*8 + 0xc0]'),
            0x4d7833: ('mov', 'ecx, dword ptr [ecx + 0x1a0]'),
            0x4d7839: ('call', '0x444c70'),
            0x4d783e: ('mov', 'dword ptr [esi + 0x7f84], 0'),
            0x4d7895: ('mov', 'eax, dword ptr [edi + 0x46c]'),
            0x4d789d: ('mov', 'ecx, dword ptr [eax + 0x1a0]'),
            0x4d78a3: ('call', '0x444c70'),
            0x4d78a8: ('mov', 'dword ptr [esi + 0x7f88], 0'),
        }.items(): self.assertEqual(code[va], instruction)
        caller = decode(0x44ffc0, 257)
        self.assertEqual([i.address for i in caller if i.mnemonic == 'call' and i.op_str == '0x444c70'],
                         [0x450042, 0x4500ac])
        # The pointer-valued third argument remains exactly TrackGame+1c. EAX's
        # int return is ignored. The full provider only reads arguments1 and2.
        self.assertEqual([i.address for i in caller if i.mnemonic == 'add' and i.op_str == 'edx, 0x1c'],
                         [0x45001d, 0x450090])
        circuit_caller = decode(0x4d77d0, 236)
        self.assertEqual([i.address for i in circuit_caller
                          if i.mnemonic == 'call' and i.op_str == '0x444c70'],
                         [0x4d7839, 0x4d78a3])
        self.assertEqual([i.address for i in circuit_caller
                          if i.mnemonic == 'add' and i.op_str == 'edx, 0x1c'],
                         [0x4d7814, 0x4d7887])
        provider_code = decode(0x444c70, 133)
        self.assertEqual([(i.address, i.op_str) for i in provider_code if i.mnemonic == 'ret'],
                         [(0x444c84, '0xc'), (0x444c9e, '0xc'), (0x444cf2, '0xc')])
        self.assertEqual([(i.address, i.op_str) for i in provider_code if 'esp +' in i.op_str],
                         [(0x444c71, 'ebx, dword ptr [esp + 8]'),
                          (0x444ca2, 'ebp, dword ptr [esp + 0x14]')])
        self.assertEqual([(i.address, i.op_str) for i in provider_code if i.mnemonic == 'call'],
                         [(0x444cc5, '0x534b10'), (0x444ce4, '0x4ff620')])
        with tempfile.TemporaryDirectory(prefix='mcm2-garage-material-') as directory:
            output = Path(directory)
            compiler = Path(os.environ['VC6_ROOT'])

            def compile_source(source, name, includes=()):
                obj = output/(name+'.obj')
                command = [sys.executable, str(ROOT/'tools/compile.py'), str(source), '-o', str(obj),
                           '--vc6-root', str(compiler), '--profile', 'vc6_o2_mt']
                for include in includes: command += ['--include', str(ROOT/include)]
                result = subprocess.run(command, cwd=ROOT, capture_output=True, text=True, encoding='latin1')
                self.assertEqual(result.returncode, 0, result.stdout+result.stderr)
                return obj, CoffObject(obj)

            strict = 0
            for n, source in enumerate(SOURCES):
                _, obj = compile_source(ROOT/source, 'consumer'+str(n))
                check_pin(self, 'garage_material:' + source, pin(material_object(obj)))
                for case in CASES:
                    if case['source'] != source: continue
                    self.assertTrue(compare(image, obj, case['symbol'], int(case['target_va'], 0),
                        case['target_size'], ROOT/Path(source).with_suffix('.bindings.json'))['strict_exact'])
                    strict += 1
                imports = {s.name for s in obj.symbols if s.section_number == 0 and s.storage_class == 2}
                self.assertIn(PROVIDER, imports)
                self.assertFalse(imports & {OLD, OTHER_OLD})
                symbol = obj.find_symbol(CALLER if n < 1 else OTHER_CALLER)
                _, size, relocs = obj.symbol_extent(symbol)
                self.assertEqual(size, 257 if n < 1 else 236)
                self.assertEqual([(r.virtual_address-symbol.value, r.type) for r in relocs
                                  if obj.symbol_by_index[r.symbol_index].name == PROVIDER],
                                 [(131, 20), (237, 20)] if n < 1 else [(106, 20), (212, 20)])
            objects = {}
            for n, source in enumerate((RENDER, GARAGE, CHARACTER, MATERIAL)):
                _, objects[source] = compile_source(ROOT/source, 'provider'+str(n),
                    ('src/krusty2',) if source == CHARACTER else ())
            for source, symbol, va, size in (
                (RENDER, PROVIDER, 0x444c70, 133),
                (RENDER, '??0D3DIMSoultreeObject@@QAE@H@Z', 0x43f160, 275),
                (GARAGE, '?BuildGarageScene@KrustyUI@@QAEXH@Z', 0x498cf0, 3114),
                (CHARACTER, '??0D3DIMSoultreeCharacter@@QAE@H@Z', 0x4455b0, 195),
                (CHARACTER, '?BuildModel@D3DIMSoultreeCharacter@@UAEXXZ', 0x445a70, 1021),
                (MATERIAL, '?LoadTexture@SoultreeMaterial@@QAEXXZ', 0x4ff620, 948),
            ):
                obj = objects[source]
                self.assertEqual(obj.symbol_extent(obj.find_symbol(symbol))[1], size)
                self.assertTrue(compare(image, obj, symbol, va, size,
                                       ROOT/Path(source).with_suffix('.bindings.json'))['strict_exact'])
                strict += 1
            extracted = output/'replace.cpp'
            extracted.write_text('#include "D3DIMSoulTree.h"\n#include "SoultreeMaterial.h"\n#include <string.h>\n'+
                extract((ROOT/RENDER).read_text(), 'int D3DIMSoultreeObject::ReplaceMaterialTexture(')+'\n')
            native_path, native = compile_source(extracted, 'replace', ('src/krusty2',))
            self.assertEqual(signature(native, PROVIDER), signature(objects[RENDER], PROVIDER))
            self.assertTrue(compare(image, native, PROVIDER, 0x444c70, 133,
                                   ROOT/Path(RENDER).with_suffix('.bindings.json'))['strict_exact'])
            strict += 1
            self.assertEqual({s.name for s in native.symbols if s.section_number == 0 and s.storage_class == 2},
                             {'_strncpy', '?LoadTexture@SoultreeMaterial@@QAEXXZ'})
            self.assertFalse([s for s in native.sections if not s.name.startswith('.debug')
                              and (s.name.startswith('.CRT') or s.characteristics & 0xc0)])
            fixture_path, _ = compile_source(ROOT/'tests/fixtures/garage_material_compare.cpp',
                                             'fixture', ('src/krusty2',))
            executable = output/'compare.exe'
            result = subprocess.run([str(find_child_ci(find_vc6_bin(compiler), 'link.exe')),
                '/nologo', '/subsystem:console', '/base:0x100000', '/fixed', '/opt:ref',
                '/out:'+str(executable), '/libpath:'+str(find_child_ci(infer_vc98_root(compiler), 'lib')),
                str(native_path), str(fixture_path), 'kernel32.lib'],
                cwd=ROOT, capture_output=True, text=True, encoding='latin1')
            self.assertEqual(result.returncode, 0, result.stdout+result.stderr)
            result = subprocess.run([str(executable), str(image_path)], capture_output=True, text=True, timeout=30)
            self.assertEqual(result.returncode, 0, result.stdout+result.stderr)
            self.assertEqual(result.stdout.strip(),
                             'ReplaceMaterialTexture: 11589 cases, 69 AV, 1080 scripted throws')
        check_pin(self, 'case_count:tests/test_garage_connections.py:garage_material', strict)
        print('%d strict checks; three whole objects; three calls; %s' % (strict, result.stdout.strip()))


# --- garage_preview: Garage character and plate-painter calls join complete existing providers.
GARAGE_PREVIEW_SOURCES = tuple('src/krusty2/' + name + '.cpp' for name in (
    'krustyui', 'dlgprocs', 'ProCircuitProcs', 'SelectGamePicProcs', 'ProCircuit', 'BikeNumberPainter')) + (
    'src/krusty2/bikerace.cpp',
    'src/krusty2/D3DIMSoultreeMotnctrl.cpp', 'src/krusty2/Motnctrl.cpp')
GARAGE_PREVIEW_CHARACTER = '??0D3DIMSoultreeCharacter@@QAE@H@Z'
ADVANCE = '?AdvanceMotion@Character@@QAEHMHPBH@Z'
PAINTER = '??0BikeNumberPainter@@QAE@PAVTextureMapManager@@@Z'
DESTROY = '??1BikeNumberPainter@@QAE@XZ'
PAINT = '?PaintNumber@BikeNumberPainter@@QAEXPAVD3DIMSoultreeObject@@H@Z'
GARAGE_PREVIEW_PROVIDERS = ((GARAGE_PREVIEW_CHARACTER, 0x4455b0, 195, GARAGE_PREVIEW_SOURCES[7]), (ADVANCE, 0x4a6bb0, 1293, GARAGE_PREVIEW_SOURCES[8]),
             (PAINTER, 0x417500, 97, GARAGE_PREVIEW_SOURCES[5]), (DESTROY, 0x417570, 7, GARAGE_PREVIEW_SOURCES[5]),
             (PAINT, 0x417670, 1157, GARAGE_PREVIEW_SOURCES[5]))
# Complete pre-change resolved bodies, pinned in tests/pins.json as resolved:SOURCE:0xVA;
# partial preservation is not source acceptance.
PARTIAL = [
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
class GaragePreviewConnectionsTests(unittest.TestCase):
    def test_complete_providers_callers_layout_and_painter_lifetime(self):
        import capstone
        image = Path(os.environ['MCM2_EXE'])
        self.assertEqual(hashlib.sha256(image.read_bytes()).hexdigest(),
                         json.loads((ROOT / 'config/private_bundle_expected.json').read_text())['mcm2_sha256'])
        retail = PEImage(image)
        # The primary Character receiver and virtual GameObject base are
        # distinct. Actual construction allocates 0x240, not the partial view.
        col, = struct.unpack('<I', retail.bytes_at_va(0x551530 - 4, 4))
        _, offset, _, descriptor, hierarchy = struct.unpack('<5I', retail.bytes_at_va(col, 20))
        self.assertEqual(offset, 0)
        self.assertEqual(retail.bytes_at_va(descriptor + 8, 40).split(b'\0')[0], b'.?AVD3DIMSoultreeCharacter@@')
        _, _, count, array = struct.unpack('<4I', retail.bytes_at_va(hierarchy, 16))
        bases = {}
        for pointer in struct.unpack('<' + 'I' * count, retail.bytes_at_va(array, 4 * count)):
            td, _, mdisp, pdisp, vdisp, _ = struct.unpack('<2I3iI', retail.bytes_at_va(pointer, 24))
            bases[retail.bytes_at_va(td + 8, 40).split(b'\0')[0]] = (mdisp, pdisp, vdisp)
        self.assertEqual(bases[b'.?AVCharacter@@'], (0, -1, 0))
        self.assertNotEqual(bases[b'.?AVGameObject@@'][1], -1)
        decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        decoder.detail = True
        code = list(decoder.disasm(retail.bytes_at_va(0x498cf0, 3114), 0x498cf0))
        self.assertEqual(sum(i.size for i in code), 3114)
        calls = [i.operands[0].imm for i in code if i.mnemonic == 'call'
                 and i.operands[0].type == capstone.x86.X86_OP_IMM]
        for va, count in ((0x4455b0, 3), (0x4a6bb0, 3), (0x417500, 1), (0x417670, 1), (0x417570, 1)):
            self.assertEqual(calls.count(va), count)
        self.assertEqual(sum(i.mnemonic == 'push' and i.operands[0].type == capstone.x86.X86_OP_IMM
                             and i.operands[0].imm == 0x240 for i in code), 3)
        with tempfile.TemporaryDirectory(prefix='mcm2-garage-preview-') as directory:
            output = Path(directory)
            fixture = 'tests/fixtures/garage_preview_lifetime.cpp'
            objects, paths = {}, {}
            for source in (*GARAGE_PREVIEW_SOURCES, fixture):
                path = output / (Path(source).stem + '.obj')
                command = [sys.executable, str(ROOT / 'tools/compile.py'), str(ROOT / source), '-o', str(path),
                           '--vc6-root', os.environ['VC6_ROOT'], '--profile', 'vc6_o2_mt']
                if '/krusty2/' in source:
                    command += ['--include', str(ROOT / 'src/krusty2')]
                result = subprocess.run(command, cwd=ROOT, capture_output=True, text=True, encoding='latin-1',
                                        env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                objects[source], paths[source] = CoffObject(path), path
            for symbol, va, size, source in GARAGE_PREVIEW_PROVIDERS:
                obj = objects[source]
                entry = obj.find_symbol(symbol)
                self.assertEqual((entry.function_size, entry.extent_source), (size, 'coff_function_aux'))
                self.assertTrue(compare(retail, obj, symbol, va, size,
                                       (ROOT / source).with_suffix('.bindings.json'))['strict_exact'])
            for source in (GARAGE_PREVIEW_SOURCES[0], GARAGE_PREVIEW_SOURCES[1], GARAGE_PREVIEW_SOURCES[2], GARAGE_PREVIEW_SOURCES[3], GARAGE_PREVIEW_SOURCES[6]):
                obj = objects[source]
                imports = {s.name for s in obj.symbols if s.section_number == 0}
                required = {PAINTER, DESTROY, PAINT}
                if source == GARAGE_PREVIEW_SOURCES[0]:
                    required |= {GARAGE_PREVIEW_CHARACTER, ADVANCE}
                self.assertTrue(required <= imports, (source, required - imports))
                self.assertFalse(any('UnknownKrustyUIPlatePainter' in s or 'AdvanceMotion@KrustyUID3DIMSoultreeCharacterView' in s
                                     or '??0UnknownKrustyUICharacter' in s or s == '?PaintNumber@BikeNumberPainter@@QAEXPAXH@Z'
                                     for s in imports), source)
            cases = [(c['source'], c['symbol'], int(c['target_va'], 0), c['target_size'], ROOT / c['bindings'])
                     for c in CASES if c['source'] in GARAGE_PREVIEW_SOURCES]
            for base in ('src/krusty2', 'samples/physics'):
                for manifest in (ROOT / base).rglob('targets.json'):
                    for target in json.loads(manifest.read_text()):
                        if 'source' not in target or not target.get('bindings'):
                            continue
                        source = (manifest.parent / target['source']).resolve().relative_to(ROOT).as_posix()
                        if source in GARAGE_PREVIEW_SOURCES:
                            cases.append((source, target['candidate_symbol_contains'], int(target['target_va'], 0),
                                          target['target_size'], manifest.parent / target['bindings']))
            partial = set(PARTIAL)
            cases += [(source, symbol, va, size, (ROOT / source).with_suffix('.bindings.json'))
                      for source, symbol, va, size in PARTIAL]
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
            check_pin(self, 'case_count:tests/test_garage_connections.py:garage_preview#strict', strict_count)
            check_pin(self, 'case_count:tests/test_garage_connections.py:garage_preview#partial', partial_count)
            compiler = Path(os.environ['VC6_ROOT'])
            linker = find_child_ci(find_vc6_bin(compiler), 'link.exe')
            libraries = find_child_ci(infer_vc98_root(compiler), 'lib')
            executable = output / 'garage_lifetime.exe'
            result = subprocess.run([str(linker), '/nologo', '/subsystem:console', f'/out:{executable}',
                f'/libpath:{libraries}', str(paths[GARAGE_PREVIEW_SOURCES[5]]), str(paths[fixture]), 'kernel32.lib'],
                cwd=ROOT, capture_output=True, text=True, encoding='latin-1')
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            result = subprocess.run([str(executable)], capture_output=True, text=True, timeout=30)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertIn('Garage painter: 192 resource, normal cleanup and exception lifetime cases passed', result.stdout)
            print(f'{strict_count} strict checks, {partial_count} complete partial fingerprints; ' + result.stdout.strip())


# --- garage_setter: Garage scene setter calls retain complete bytes and canonical primary receivers.
TREE = 'src/krusty2/soultree.cpp'
MATH = ('src/krusty2/VectorCalls.cpp', 'src/krusty2/CrossProduct.cpp', 'src/krusty2/FastMath.cpp')
BODIES = (
    ('void SoultreeObject::InvalidateWorldMatrix(', '?InvalidateWorldMatrix@SoultreeObject@@QAEXXZ', 0x4fb850, 45),
    ('void SoultreeObject::InvalidateSiblingChain(', '?InvalidateSiblingChain@SoultreeObject@@QAEXXZ', 0x4fb880, 50),
    ('void SoultreeObject::SetAxes(', '?SetAxes@SoultreeObject@@QAEXMMMMMMHH@Z', 0x4fbd10, 82),
    ('void SoultreeObject::SetAxesPtr(', '?SetAxesPtr@SoultreeObject@@QAEXPBUVec3@@0HH@Z', 0x4fbd70, 733),
    ('void SoultreeObject::SetPosition(const Vec3&', '?SetPosition@SoultreeObject@@QAEXABUVec3@@@Z', 0x4fc660, 38),
    ('void SoultreeObject::MarkSubtreeDirty(', '?MarkSubtreeDirty@SoultreeObject@@QAEXXZ', 0x4fdab0, 38))


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires authentic native VC6 and the private retail image')
class GarageSetterConnectionsTests(unittest.TestCase):
    def test_complete_callers_primary_layout_and_real_setter_closure(self):
        import capstone
        image = Path(os.environ['MCM2_EXE'])
        self.assertEqual(hashlib.sha256(image.read_bytes()).hexdigest(),
                         '31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874')
        retail = PEImage(image)
        classes = {c.name: c for c in parse_rtti(retail)}
        for name, offset in (('SoultreeObject', 0), ('GameObject', 12)):
            base = next(b for b in classes['D3DIMSoultreeObject'].bases if b.name == name)
            self.assertEqual((base.mdisp, base.pdisp), (offset, -1))
        decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        instructions = list(decoder.disasm(retail.bytes_at_va(0x498cf0, 3114), 0x498cf0))
        for target, sites in ((0x4fc660, (0x499414, 0x4995dc, 0x499774)),
                              (0x4fbd10, (0x49943b, 0x499603, 0x499795))):
            self.assertEqual(tuple(i.address for i in instructions if i.mnemonic == 'call'
                                   and i.op_str == hex(target)), sites)
        for site in (0x49943b, 0x499603, 0x499795):
            at = next(n for n, i in enumerate(instructions) if i.address == site)
            window = instructions[at-11:at]
            self.assertEqual([i.op_str for i in window if i.mnemonic == 'push'][-8:],
                             ['1', '0', '0', '0x3f800000', '0', '0xbf800000', '0', '0'])
            self.assertTrue(any(i.mnemonic == 'mov' and i.op_str.endswith('+ 0x1a0]') for i in window))
        # The model producer stores the constructor's primary pointer at +1a0;
        # only the separate GameObject attachment adjusts it by +0xc.
        producer = {i.address: (i.mnemonic, i.op_str) for i in decoder.disasm(
            retail.bytes_at_va(0x445a70, 1021), 0x445a70)}
        self.assertEqual(producer[0x445b29], ('call', '0x43f160'))
        self.assertEqual(producer[0x445b45], ('mov', 'dword ptr [ebp + 0x1a0], eax'))
        self.assertEqual(producer[0x445b6a], ('mov', 'eax, dword ptr [ebp + 0x1a0]'))
        self.assertEqual(producer[0x445b74], ('add', 'eax, 0xc'))
        with tempfile.TemporaryDirectory(prefix='mcm2-garage-setters-') as directory:
            output = Path(directory)
            text = (ROOT / TREE).read_text()
            extracted = output / 'setters.cpp'
            extracted.write_text('#include "Math3D.h"\n' +
                function_text(text, 'static inline Vec3 Normalized(') + '\n' + '\n\n'.join(
                    function_text(text, signature) for signature, _, _, _ in BODIES))
            layout = output / 'layout.cpp'
            # The caller builds its garage models as the real D3DIMSoultreeCharacter;
            # check that class rather than an invented test layout.
            caller = (ROOT / GARAGE).read_text()
            self.assertIn('new(__FILE__, 372) D3DIMSoultreeCharacter(1)', caller)
            self.assertNotIn('SoultreeCharacterView', caller)
            layout.write_text('#include <stddef.h>\n#include "D3DIMSoulTree.h"\n'
                '#include "D3DIMSoultreeCharacter.h"\n'
                'typedef char ModelOffset[(offsetof(D3DIMSoultreeCharacter,modelNode)==0x1a0)?1:-1];\n'
                'typedef char LocalOffset[(offsetof(SoultreeObject,localMatrix)==0xb8)?1:-1];\n'
                'typedef char ValidOffset[(offsetof(SoultreeObject,worldValid)==0x138)?1:-1];\n'
                'typedef char DirtyOffset[(offsetof(SoultreeObject,subtreeDirty)==0x18c)?1:-1];\n'
                'extern "C" void* GarageModelPrimary(void* p) { return static_cast<SoultreeObject*>(reinterpret_cast<D3DIMSoultreeObject*>(p)); }\n'
                'extern "C" void* GarageGameObject(void* p) { return static_cast<GameObject*>(reinterpret_cast<D3DIMSoultreeObject*>(p)); }\n')
            fixture = 'tests/fixtures/garage_setter_routes.cpp'
            sources = (GARAGE, TREE, RENDER, CHARACTER, *MATH)
            objects, paths = {}, {}
            for index, source in enumerate((*sources, str(extracted), str(layout), fixture)):
                obj = output / ('unit%d.obj' % index)
                command = [sys.executable, str(ROOT / 'tools/compile.py'), str(ROOT / source), '-o', str(obj),
                           '--vc6-root', os.environ['VC6_ROOT'], '--profile', 'vc6_o2_mt']
                # Reconstructed callers intentionally compile without a project include
                # override, matching run_calibration rather than hiding header problems.
                if source in (TREE, CHARACTER, *MATH, str(extracted), fixture):
                    command += ['--include', str(ROOT / 'src/krusty2')]
                if source == str(layout):
                    command += ['--include', str(ROOT / 'src/krusty2')]
                result = subprocess.run(command, cwd=ROOT, capture_output=True, text=True,
                                        encoding='latin1', env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                objects[source], paths[source] = CoffObject(obj), obj
            for _, symbol, va, size in BODIES:
                for source in (TREE, str(extracted)):
                    obj = objects[source]
                    self.assertEqual(obj.symbol_extent(obj.find_symbol(symbol))[1], size)
                    self.assertTrue(compare(retail, obj, symbol, va, size,
                                           (ROOT / TREE).with_suffix('.bindings.json'))['strict_exact'], (source, symbol))
            imports = {s.name for s in objects[GARAGE].symbols if s.section_number == 0}
            self.assertIn(BODIES[2][1], imports)
            self.assertIn(BODIES[4][1], imports)
            self.assertFalse(any('KrustyUISoultreeObjectView@@' in name for name in imports))
            self.assertIn('?Init@ProjectedShadow@@QAEPAV1@PAVPCRenderTarget@@PAVTextureMapManager@@@Z', imports)
            cases = [(c['source'], c['symbol'], int(c['target_va'], 0), c['target_size'], ROOT / c['bindings'])
                     for c in CASES if c['source'] in sources]
            for base in ('src/krusty2', 'samples/physics'):
                for manifest in (ROOT / base).rglob('targets.json'):
                    for target in json.loads(manifest.read_text()):
                        if not target.get('source') or not target.get('bindings') or target.get('expect') == 'partial':
                            continue
                        source = (manifest.parent / target['source']).resolve().relative_to(ROOT).as_posix()
                        if source in sources:
                            cases.append((source, target['candidate_symbol_contains'], int(target['target_va'], 0),
                                          target['target_size'], manifest.parent / target['bindings']))
            strict = 0
            for source, symbol, va, size, binding in dict.fromkeys(cases):
                self.assertTrue(compare(retail, objects[source], symbol, va, size, binding)['strict_exact'],
                                (source, symbol, va))
                strict += 1
            # KrustyUI::Create (0x4988a0) is one of the strict krustyui.cpp cases.
            self.assertIn((GARAGE, '?Create@KrustyUI@@QAEPAVGameObject@@PAVRenderTarget@@H@Z', 0x4988a0, 1104),
                          [case[:4] for case in cases])
            compiler = Path(os.environ['VC6_ROOT'])
            linker = find_child_ci(find_vc6_bin(compiler), 'link.exe')
            libraries = find_child_ci(infer_vc98_root(compiler), 'lib')
            executable = output / 'garage_setters.exe'
            result = subprocess.run([str(linker), '/nologo', '/subsystem:console', f'/out:{executable}',
                f'/libpath:{libraries}', *(str(paths[s]) for s in (str(extracted), str(layout), fixture, *MATH)),
                'kernel32.lib'], cwd=ROOT, capture_output=True, text=True, encoding='latin1')
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            result = subprocess.run([str(executable)], capture_output=True, text=True, timeout=30)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertIn('Garage setters: 8192 actual setter, alias, axes and cache cases passed', result.stdout)
            print('%d full strict cases, 12 dual-strict setter/helper checks; %s' %
                  (strict, result.stdout.strip()))


# --- garage_shadow: Garage shadow calls preserve complete bodies and use existing providers.
GARAGE_SHADOW_SOURCES = ('src/krusty2/krustyui.cpp',
           'src/krusty2/ProjectedShadow.cpp', 'src/krusty2/D3DIMSoultreeShadow.cpp',
           'src/krusty2/gameobj.cpp')
ROUTES = (
    ('??0ProjectedShadow@@QAE@H@Z', 0x4da570, 331, GARAGE_SHADOW_SOURCES[1]),
    ('??0D3DIMSoultreeShadow@@QAE@H@Z', 0x446840, 67, GARAGE_SHADOW_SOURCES[2]),
    ('?Attach@D3DIMSoultreeShadow@@', 0x4468b0, 58, GARAGE_SHADOW_SOURCES[2]),
    ('?AddCaster@ProjectedShadow@@', 0x4dab00, 135, GARAGE_SHADOW_SOURCES[1]),
    ('?SetShadowStrength@ProjectedShadow@@', 0x4dace0, 336, GARAGE_SHADOW_SOURCES[1]),
    ('?SetShadowGrey@ProjectedShadow@@', 0x4dae30, 31, GARAGE_SHADOW_SOURCES[1]),
    ('?SetLight@ProjectedShadow@@', 0x4dae50, 365, GARAGE_SHADOW_SOURCES[1]))
NATIVE = (
    ('void ProjectedShadow::AddCaster(', '?AddCaster@ProjectedShadow@@', 0x4dab00, 135, GARAGE_SHADOW_SOURCES[1]),
    ('void ProjectedShadow::AddReceiver(', '?AddReceiver@ProjectedShadow@@', 0x4daba0, 167, GARAGE_SHADOW_SOURCES[1]),
    ('void ProjectedShadow::ResizeVertexBuffer(', '?ResizeVertexBuffer@ProjectedShadow@@', 0x4dac50, 138, GARAGE_SHADOW_SOURCES[1]),
    ('void ProjectedShadow::SetShadowStrength(', '?SetShadowStrength@ProjectedShadow@@', 0x4dace0, 336, GARAGE_SHADOW_SOURCES[1]),
    ('void ProjectedShadow::SetShadowGrey(', '?SetShadowGrey@ProjectedShadow@@', 0x4dae30, 31, GARAGE_SHADOW_SOURCES[1]),
    ('int ProjectedShadow::SetLight(', '?SetLight@ProjectedShadow@@', 0x4dae50, 365, GARAGE_SHADOW_SOURCES[1]),
    ('D3DIMSoultreeShadow* D3DIMSoultreeShadow::Attach(', '?Attach@D3DIMSoultreeShadow@@', 0x4468b0, 58, GARAGE_SHADOW_SOURCES[2]),
    ('GameObject* GameObject::SetRenderContext(', '?SetRenderContext@GameObject@@', 0x4692f0, 12, GARAGE_SHADOW_SOURCES[3]))


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires native VC6 and the private retail image')
class GarageShadowConnectionsTests(unittest.TestCase):
    def test_complete_providers_callers_and_native_boundaries(self):
        import capstone
        image = Path(os.environ['MCM2_EXE'])
        self.assertEqual(hashlib.sha256(image.read_bytes()).hexdigest(),
                         json.loads((ROOT / 'config/private_bundle_expected.json').read_text())['mcm2_sha256'])
        retail = PEImage(image)
        # Both actual objects have their GameObject primary base at zero.
        for vtable, name, required in ((0x5575c8, b'.?AVProjectedShadow@@', (b'.?AVGameObject@@',)),
                (0x55156c, b'.?AVD3DIMSoultreeShadow@@', (b'.?AVShadowReceiver@@', b'.?AVGameObject@@'))):
            col, = struct.unpack('<I', retail.bytes_at_va(vtable - 4, 4))
            _, offset, _, td, hierarchy = struct.unpack('<5I', retail.bytes_at_va(col, 20))
            self.assertEqual(offset, 0)
            self.assertEqual(retail.bytes_at_va(td + 8, 40).split(b'\0')[0], name)
            _, _, count, array = struct.unpack('<4I', retail.bytes_at_va(hierarchy, 16))
            bases = {}
            for pointer in struct.unpack('<' + 'I' * count, retail.bytes_at_va(array, count * 4)):
                td, _, mdisp, pdisp, vdisp, _ = struct.unpack('<2I3iI', retail.bytes_at_va(pointer, 24))
                bases[retail.bytes_at_va(td + 8, 40).split(b'\0')[0]] = (mdisp, pdisp, vdisp)
            for base in required:
                self.assertEqual(bases[base], (0, -1, 0))
        decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        decoder.detail = True
        code = list(decoder.disasm(retail.bytes_at_va(0x498cf0, 3114), 0x498cf0))
        self.assertEqual(sum(i.size for i in code), 3114)
        calls = [i.operands[0].imm for i in code if i.mnemonic == 'call'
                 and i.operands[0].type == capstone.x86.X86_OP_IMM]
        for _, address, _, _ in ROUTES:
            self.assertEqual(calls.count(address), 2 if address == 0x4dab00 else 1)
        for allocation in (0x134, 0x48):
            self.assertIn(allocation, [i.operands[0].imm for i in code if i.mnemonic == 'push'
                                      and i.operands[0].type == capstone.x86.X86_OP_IMM])
        with tempfile.TemporaryDirectory(prefix='mcm2-garage-shadow-') as directory:
            output = Path(directory)
            extracted = output / 'shadow_routes.cpp'
            texts = {source: (ROOT / source).read_text() for source in GARAGE_SHADOW_SOURCES}
            text = texts[GARAGE_SHADOW_SOURCES[1]]
            vector = text[text.index('struct ShadowConstVec3'):text.index('};', text.index('struct ShadowConstVec3')) + 2]
            extracted.write_text('#include "D3DIMSoultreeShadow.h"\n#include "ShadowCamera.h"\n'
                                 '#include "D3DIMSoulTree.h"\n' + vector + '\n' +
                function_text(text, 'static inline ShadowVec3 ShadowNormalize(') + '\n' + '\n\n'.join(
                    function_text(texts[source], signature) for signature, _, _, _, source in NATIVE))
            fixture = 'tests/fixtures/garage_shadow_routes.cpp'
            objects, paths = {}, {}
            for source in (*GARAGE_SHADOW_SOURCES, str(extracted), fixture):
                path = output / (Path(source).stem + '.obj')
                command = [sys.executable, str(ROOT / 'tools/compile.py'), str(ROOT / source), '-o', str(path),
                           '--vc6-root', os.environ['VC6_ROOT'], '--profile', 'vc6_o2_mt']
                if source in (*GARAGE_SHADOW_SOURCES[1:3], str(extracted), fixture):
                    command += ['--include', str(ROOT / 'src/krusty2')]
                result = subprocess.run(command, cwd=ROOT, capture_output=True, text=True, encoding='latin-1',
                                        env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                objects[source], paths[source] = CoffObject(path), path
            for symbol, address, size, source in ROUTES:
                obj = objects[source]
                self.assertEqual(obj.symbol_extent(obj.find_symbol(symbol))[1], size)
                self.assertTrue(compare(retail, obj, symbol, address, size,
                                       (ROOT / source).with_suffix('.bindings.json'))['strict_exact'], symbol)
            imports = {s.name for s in objects[GARAGE_SHADOW_SOURCES[0]].symbols if s.section_number == 0}
            for symbol, _, _, source in ROUTES:
                self.assertIn(objects[source].find_symbol(symbol).name, imports)
            self.assertIn('?Init@ProjectedShadow@@QAEPAV1@PAVPCRenderTarget@@PAVTextureMapManager@@@Z', imports)
            # Test extraction has no substituted function statements. Only its
            # compiler-generated __FILE__ literal relocation has a new name.
            bindings = {}
            for source in GARAGE_SHADOW_SOURCES[1:]:
                bindings.update(json.loads((ROOT / source).with_suffix('.bindings.json').read_text()))
            bindings['__FILE__'] = '0x00571fd8'
            extracted_object = objects[str(extracted)]
            for symbol in extracted_object.symbols:
                if symbol.section_number > 0 and symbol.storage_class == 2:
                    sec = extracted_object.section(symbol.section_number)
                    raw = extracted_object.data[sec.raw_ptr + symbol.value:sec.raw_ptr + sec.raw_size]
                    if raw.split(b'\0')[0].endswith(b'shadow_routes.cpp'):
                        bindings[symbol.name] = '0x00571fd8'
            extracted_bindings = output / 'shadow_routes.bindings.json'
            extracted_bindings.write_text(json.dumps(bindings))
            for _, symbol, address, size, source in NATIVE:
                for obj, binding in ((objects[source], (ROOT / source).with_suffix('.bindings.json')),
                                     (extracted_object, extracted_bindings)):
                    self.assertEqual(obj.symbol_extent(obj.find_symbol(symbol))[1], size)
                    self.assertTrue(compare(retail, obj, symbol, address, size, binding)['strict_exact'], symbol)
            for symbol in ('_ShadowPrimary', '_ReceiverPrimary'):
                body, size, relocs = objects[fixture].symbol_extent(objects[fixture].find_symbol(symbol))
                self.assertEqual((body, size, relocs), (bytes.fromhex('8b442404c3'), 5, []))
            cases = [(c['source'], c['symbol'], int(c['target_va'], 0), c['target_size'], ROOT / c['bindings'])
                     for c in CASES if c['source'] in GARAGE_SHADOW_SOURCES]
            manifest = ROOT / 'src/krusty2/targets.json'
            for target in json.loads(manifest.read_text()):
                source = (manifest.parent / target['source']).resolve().relative_to(ROOT).as_posix()
                if source in GARAGE_SHADOW_SOURCES and target.get('expect') != 'partial':
                    cases.append((source, target['candidate_symbol_contains'], int(target['target_va'], 0),
                                  target['target_size'], manifest.parent / target['bindings']))
            strict = 0
            for source, symbol, address, size, binding in dict.fromkeys(cases):
                self.assertTrue(compare(retail, objects[source], symbol, address, size, binding)['strict_exact'],
                                (source, symbol, address))
                strict += 1
            compiler = Path(os.environ['VC6_ROOT'])
            linker = find_child_ci(find_vc6_bin(compiler), 'link.exe')
            libraries = find_child_ci(infer_vc98_root(compiler), 'lib')
            executable = output / 'shadow_routes.exe'
            result = subprocess.run([str(linker), '/nologo', '/subsystem:console', f'/out:{executable}',
                f'/libpath:{libraries}', str(paths[str(extracted)]), str(paths[fixture]), 'kernel32.lib'],
                cwd=ROOT, capture_output=True, text=True, encoding='latin-1')
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            result = subprocess.run([str(executable)], capture_output=True, text=True, timeout=30)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertIn('Garage shadow: 3776 receiver, caster, color and light boundary cases passed', result.stdout)
            print('%d strict caller/provider cases, 16 dual-strict native body checks; %s' %
                  (strict, result.stdout.strip()))


# --- shadow_getter: Shadow matrix/bounds calls use complete scene providers without changing partials.
SHADOW = 'src/krusty2/D3DIMSoultreeShadow.cpp'
COLLISION = 'src/krusty2/CollisionObject.cpp'
# AccumulateBounds builds its upper corner through Vec3Call, whose body is
# BoundingBoxTree.cpp's.
CONSTRUCTOR = 'src/krusty2/BoundingBoxTree.cpp'
SHADOW_GETTER_BODIES = (
    ('void SoultreeObject::UpdateWorldMatrix(', '?UpdateWorldMatrix@SoultreeObject@@QAEXXZ', 0x4fb4f0, 858),
    ('void SoultreeObject::GetMatrixIn(', '?GetMatrixIn@SoultreeObject@@QAEXPAV1@PAUMatrix4@@@Z', 0x4fca80, 494),
    ('Vec3 SoultreeObject::LocalToWorldDirection(', '?LocalToWorldDirection@SoultreeObject@@QAE?AUVec3@@ABU2@@Z', 0x4fd5c0, 150),
    ('Vec3 SoultreeObject::LocalToWorldPoint(', '?LocalToWorldPoint@SoultreeObject@@QAE?AUVec3@@ABU2@@Z', 0x4fd660, 168),
    ('void SoultreeObject::UpdateSubtreeBounds(', '?UpdateSubtreeBounds@SoultreeObject@@QAEXXZ', 0x4fe0f0, 483),
    ('void SoultreeObject::AccumulateBounds(', '?AccumulateBounds@SoultreeObject@@QAEXPAHPAUVec3@@1PBUMatrix4@@@Z', 0x4fe2e0, 1390),
    ('void SoultreeObject::GetSubtreeBounds(', '?GetSubtreeBounds@SoultreeObject@@QAEXPAUVec3@@0@Z', 0x4fe850, 74))
INLINE = ('static inline void SetIdentity(', 'static inline void MatrixProduct(',
          'static inline void TransposeRotation(', 'static inline void RotateByRowsTo(',
          'static inline float AbsValue(', 'static inline float MinValue(', 'static inline float MaxValue(',
          'static inline void FramePointTo(')
# Slots 29 and 30 moved in from samples/physics/shadow/D3DIMSoultreeShadowNearMisses.cpp.
# Their near-miss fingerprints are pinned in tests/pins.json as resolved:SHADOW:0xVA.
PARTIALS = (
    ('?NeedsShadowRender@D3DIMSoultreeShadow@@UAEHXZ', 0x446c30, 771),
    ('?BuildShadowVertices@D3DIMSoultreeShadow@@UAEXXZ', 0x446f40, 1524))


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires authentic native VC6 and the private retail image')
class ShadowGetterConnectionsTests(unittest.TestCase):
    def test_complete_callers_providers_and_native_scene_closure(self):
        import capstone
        image = Path(os.environ['MCM2_EXE'])
        self.assertEqual(hashlib.sha256(image.read_bytes()).hexdigest(),
                         '31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874')
        retail = PEImage(image)
        classes = {c.name: c for c in parse_rtti(retail)}
        for name, offset in (('SoultreeObject', 0), ('GameObject', 12)):
            base = next(b for b in classes['D3DIMSoultreeObject'].bases if b.name == name)
            self.assertEqual((base.mdisp, base.pdisp), (offset, -1))
        decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        def instructions(va, size):
            return {i.address: (i.mnemonic, i.op_str) for i in decoder.disasm(retail.bytes_at_va(va, size), va)}
        garage = instructions(0x498cf0, 3114)
        self.assertEqual(garage[0x499504], ('mov', 'ecx, dword ptr [edx + 0x1a0]'))
        self.assertEqual(garage[0x49950d], ('push', 'ecx'))
        self.assertEqual(garage[0x499511], ('call', '0x4468b0'))
        self.assertEqual(instructions(0x4468b0, 58)[0x4468db], ('mov', 'dword ptr [esi + 0x2c], ecx'))
        for va, size, first, second in ((0x4468f0, 767, 0x44691f, 0x446937),
                                       (0x446c30, 771, 0x446c63, 0x446c7b)):
            calls = instructions(va, size)
            self.assertEqual(calls[first], ('call', '0x4fca80'))
            self.assertEqual(calls[second], ('call', '0x4fe850'))
        with tempfile.TemporaryDirectory(prefix='mcm2-shadow-getters-') as directory:
            output = Path(directory)
            text = (ROOT / TREE).read_text()
            node = output / 'node.cpp'
            node.write_text('#include <string.h>\n#include "Math3D.h"\n#include "Vec3Call.h"\n'
                'void CollisionMatrixMultiply(Matrix4*,const Matrix4*,const Matrix4*);\n' +
                '\n'.join(function_text(text, signature) for signature in INLINE) + '\n' +
                function_text((ROOT / CONSTRUCTOR).read_text(), 'Vec3Call::Vec3Call(') + '\n' +
                '\n'.join(function_text(text, signature) for signature, _, _, _ in SHADOW_GETTER_BODIES))
            matrix = output / 'matrix.cpp'
            matrix.write_text('#include "Math3D.h"\n' + function_text((ROOT / COLLISION).read_text(),
                              'void CollisionMatrixMultiply('))
            layout = output / 'layout.cpp'
            layout.write_text('#include <stddef.h>\n#include "Vec3.h"\n'
                '#include "Matrix4.h"\n#include "SoultreeObject.h"\n'
                'struct ShadowVec3 { float x,y,z; };\n'
                'typedef char MatrixSize[(sizeof(Matrix4)==64)?1:-1];\n'
                'typedef char Translation[(offsetof(Matrix4,_41)==48)?1:-1];\n'
                'typedef char LastComponent[(offsetof(Matrix4,_44)==60)?1:-1];\n')
            fixture = 'tests/fixtures/shadow_getter_routes.cpp'
            sources = (SHADOW, TREE, COLLISION)
            paths, objects = {}, {}
            for index, source in enumerate((*sources, str(node), str(matrix), str(layout), fixture)):
                path = output / ('unit%d.obj' % index)
                result = subprocess.run([sys.executable, str(ROOT / 'tools/compile.py'), str(ROOT / source), '-o', str(path),
                    '--vc6-root', os.environ['VC6_ROOT'], '--profile', 'vc6_o2_mt', '--include', str(ROOT / 'src/krusty2')],
                    cwd=ROOT, capture_output=True, text=True, encoding='latin1', env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                paths[source], objects[source] = path, CoffObject(path)
            for _, symbol, va, size in SHADOW_GETTER_BODIES:
                for source in (TREE, str(node)):
                    obj = objects[source]
                    self.assertEqual(obj.symbol_extent(obj.find_symbol(symbol))[1], size, (source, symbol))
                    self.assertTrue(compare(retail, obj, symbol, va, size,
                                           (ROOT / TREE).with_suffix('.bindings.json'))['strict_exact'], (source, symbol))
            for source in (COLLISION, str(matrix)):
                obj = objects[source]
                self.assertEqual(obj.symbol_extent(obj.find_symbol('?CollisionMatrixMultiply@@'))[1], 532)
                self.assertTrue(compare(retail, obj, '?CollisionMatrixMultiply@@', 0x436500, 532,
                                       (ROOT / COLLISION).with_suffix('.bindings.json'))['strict_exact'])
            for source in (SHADOW,):
                imports = {s.name for s in objects[source].symbols if s.section_number == 0}
                self.assertIn(SHADOW_GETTER_BODIES[1][1], imports)
                self.assertIn(SHADOW_GETTER_BODIES[-1][1], imports)
                self.assertFalse(any('GetMatrixIn@D3DIMShadowCasterView' in s or 'GetBounds@D3DIMShadowCasterView' in s for s in imports))
            strict = 0
            manifest = ROOT / 'src/krusty2/targets.json'
            for source in (SHADOW, TREE):
                for target in json.loads(manifest.read_text()):
                    if (manifest.parent / target['source']).resolve() != ROOT / source or target.get('expect') == 'partial':
                        continue
                    self.assertTrue(compare(retail, objects[source], target['candidate_symbol_contains'],
                        int(target['target_va'], 0), target['target_size'], manifest.parent / target['bindings'])['strict_exact'], target)
                    strict += 1
            binding = (ROOT / SHADOW).with_suffix('.bindings.json')
            for symbol, va, size in PARTIALS:
                result = compare(retail, objects[SHADOW], symbol, va, size, binding)
                with patch('mcm2tool.resolved_match.compare_bytes',
                           lambda original, candidate: {'digest': hashlib.sha256(candidate).hexdigest()}):
                    resolved = match_object(objects[SHADOW], symbol, va, b'',
                        {k: int(v, 0) for k, v in json.loads(binding.read_text()).items()})
                check_pin(self, pin_key('resolved', SHADOW, va), near_miss(result, resolved['digest']))
            compiler = Path(os.environ['VC6_ROOT'])
            exe = output / 'shadow_getters.exe'
            result = subprocess.run([str(find_child_ci(find_vc6_bin(compiler), 'link.exe')), '/nologo', '/subsystem:console',
                f'/out:{exe}', f'/libpath:{find_child_ci(infer_vc98_root(compiler), "lib")}',
                *(str(paths[s]) for s in (str(node), str(matrix), fixture)), 'kernel32.lib'], cwd=ROOT,
                capture_output=True, text=True, encoding='latin1')
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            result = subprocess.run([str(exe)], capture_output=True, text=True, timeout=30)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertIn('Shadow scene getters: 6144 real matrix, bounds, cache and alias cases passed', result.stdout)
            print('%d strict cases, 16 dual-strict getter/helper checks, two full partial fingerprints; %s' %
                  (strict, result.stdout.strip()))


if __name__ == '__main__':
    unittest.main()
