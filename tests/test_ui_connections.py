"""GUI, UI animation, input and cache-manager callers joined to their providers.

Retail facts and native checks, one section per join; a section's name is
the item suffix of its pins (tests/pins.json):
- gui: Check shared GUI layouts, real caller symbols, and retail setup ABI.
- uianim: Two UIAnim call boundaries preserve whole objects and the actual texture getter.
- input_provider: Input handlers retain complete strict bodies and call the real predicate.
- age_manager: Shared cache-manager ABI, strict callers and native production lifecycle.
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
from mcm2tool.pin_registry import check_pin
from mcm2tool.rtti import parse_rtti
from tools.match import compare
from tools.run_calibration import CASES as UIANIM_CASES, CASES as AGE_MANAGER_CASES
from test_edit_box_on_char import extract
from test_edit_box_draw import signature
from object_views import whole_object


# --- gui: Check shared GUI layouts, real caller symbols, and retail setup ABI.
ROOT = Path(__file__).resolve().parents[1]
EXE = Path(os.environ.get('MCM2_EXE', ROOT / 'work/game/mcm2.exe'))


@unittest.skipUnless(os.environ.get('VC6_ROOT') and EXE.is_file(),
                     'requires VC6_ROOT and private retail EXE')
class GuiConnectionTests(unittest.TestCase):
    def test_shared_layouts_callers_and_setup_boundary(self):
        self.assertEqual(sha256_file(EXE),
                         '31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874')
        retail = PEImage(EXE)
        # Create allocates the full manager, then calls SetUp and AppendSibling.
        self.assertEqual(retail.bytes_at_va(0x498a07, 5), bytes.fromhex('68e0030000'))
        for site, target in ((0x498a29, 0x485190), (0x498a6b, 0x4853b0),
                             (0x498a73, 0x469130)):
            instruction = retail.bytes_at_va(site, 5)
            self.assertEqual(instruction[0], 0xe8)
            self.assertEqual(site + 5 + struct.unpack('<i', instruction[1:])[0], target)
        # SetUp pops ten arguments; AppendSibling consumes the returned object
        # and the -1 pushed before the SetUp argument list.
        self.assertEqual(retail.bytes_at_va(0x4857ea, 3), bytes.fromhex('c22800'))
        sources = {name: f'src/krusty2/{name}.cpp' for name in (
            'GUIManager', 'krustyui', 'bikerace', 'EventManager', 'trkgame',
            'dlgprocs', 'OptionProcs', 'SelectGamePicProcs', 'TrackOverlay')}
        sources.update({'layout': 'tests/fixtures/gui_layout.cpp'})
        with tempfile.TemporaryDirectory(prefix='mcm2-gui-') as directory:
            objects = {}
            for name, source in sources.items():
                path = Path(directory) / (name + '.obj')
                result = subprocess.run([
                    sys.executable, str(ROOT / 'tools/compile.py'),
                    str(ROOT / source), '-o', str(path), '--vc6-root',
                    os.environ['VC6_ROOT'], '--profile', 'vc6_o2_mt'],
                    cwd=ROOT, capture_output=True, text=True, encoding='latin-1',
                    env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                objects[name] = CoffObject(path)
            def imports(obj):
                return {obj.symbol_by_index[r.symbol_index].name for r in obj.relocations
                        if obj.symbol_by_index[r.symbol_index].section_number == 0}
            providers = {s.name for s in objects['GUIManager'].symbols
                         if s.storage_class == 2 and s.section_number > 0}
            production = set().union(*(imports(obj) for name, obj in objects.items()
                                      if name not in ('GUIManager', 'layout')))
            connected = {
                '?ShowCursors@GUIManager@@QAEXH@Z',
                '?GetUser@GUIManager@@QAEPAVGUIUser@@H@Z',
                '?CreateCursors@GUIManager@@QAEXPBDH@Z',
                '?ReleaseBackground@GUIManager@@QAEXXZ',
                '?EnableWindowClipper@GUIManager@@QAEHH@Z',
                '?FindInputDialog@GUIManager@@QAEPAVUIDialog@@XZ',
                '?CloseDialogResource@GUIManager@@QAEXXZ',
                '?OpenDialogResource@GUIManager@@QAEHPBD@Z',
            }
            self.assertTrue(connected <= production)
            self.assertTrue(connected <= providers)
            # The canonical provider now supplies the shared dialog entry.
            self.assertIn('?ShowDialog@GUIManager@@QAEPAVUIDialog@@PAV2@HHPAUCameraRect@@0HPBDH@Z', production)
            self.assertIn('?ShowDialog@GUIManager@@QAEPAVUIDialog@@PAV2@HHPAUCameraRect@@0HPBDH@Z', providers)
            startup = {
                '??0GUIManager@@QAE@H@Z',
                '?SetUp@GUIManager@@QAEPAV1@PAVRenderTarget@@PAVPalette8@@PAVTextureMapManager@@PAVBackgroundImage@@HPAVSoundGroup@@PBDF5H@Z',
                '?AcceptDevice@GUIUser@@QAEHPAVGUIInputDevice@@@Z',
                '?ForgetDevices@GUIUser@@QAEXXZ',
            }
            self.assertTrue(startup <= imports(objects['krustyui']))
            self.assertTrue(startup <= providers)
            self.assertIn('?AppendSibling@GameObject@@QAEHPAV1@H@Z',
                          imports(objects['krustyui']))
            for obj in objects.values():
                self.assertFalse(any('KrustyUIGuiManager' in name for name in imports(obj)))


# --- uianim: Two UIAnim call boundaries preserve whole objects and the actual texture getter.
SOURCES = ('src/krusty2/GUIManager.cpp', 'src/krusty2/dlgprocs.cpp')
FILENAMES = SOURCES + ('src/krusty2/ContainerList.h',)
GETTER = '?GetCurrentTexture@UIAnim@@QAEPAVTextureMap@@XZ'
ADVANCE = '?AdvancePastSounds@UIAnim@@QAEPAVTextureMap@@XZ'
RENAMES = {'?GetCurrentTexture@DialogUIAnimView@@QAEHXZ': GETTER,
           '?AdvancePastSounds@CursorUIAnimView@@QAEHXZ': ADVANCE}


def pin(rows):
    return dict(sections=len(rows), relocations=sum(len(row[3]) for row in rows),
                sha256=hashlib.sha256(json.dumps(rows).encode()).hexdigest())


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires authentic VC6 and hash-pinned private retail')
class UIAnimConnectionsTests(unittest.TestCase):
    def test_full_objects_receiver_chain_and_actual_getter(self):
        import capstone
        image_path = Path(os.environ['MCM2_EXE']).resolve()
        image = PEImage(image_path)
        self.assertEqual(hashlib.sha256(image.data).hexdigest(),
                         '31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874')
        expected = json.loads((ROOT/'tests/fixtures/uianim_connection_objects.json').read_text())
        self.assertEqual(expected['renames'], RENAMES)
        decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        decoder.detail = True
        def decode(address, size):
            code = list(decoder.disasm(image.bytes_at_va(address, size), address))
            self.assertEqual(sum(i.size for i in code), size)
            return code
        def instruction(address, size, mnemonic, operands):
            code = decode(address, size)
            self.assertEqual([(i.mnemonic, i.op_str) for i in code], [(mnemonic, operands)])
        classes = {c.name: c for c in parse_rtti(image)}
        anim = classes['UIAnim']
        self.assertEqual([(t.complete_object_locator_va, t.object_offset, t.vtables)
                          for t in anim.vtable_records], [(0x55c410, 0, [0x552ccc])])
        self.assertEqual([(b.name, b.mdisp, b.pdisp) for b in anim.bases],
                         [('UIAnim', 0, -1), ('BaseObject', 0, -1)])
        self.assertEqual(image.bytes_at_va(anim.bases[0].type_va+8, 14), b'.?AVUIAnim@@\0\0')
        # Actual allocation -> primary constructor -> image table -> named section.
        for args in (
            (0x46ba94, 5, 'push', '0xf8'),
            (0x46ba99, 5, 'call', '0x4a3010'),
            (0x46baba, 2, 'mov', 'ecx, eax'),
            (0x46babc, 5, 'call', '0x472e30'),
            (0x46bad5, 7, 'mov', 'dword ptr [ebp + ecx*4 + 0x18c], eax'),
            (0x46bc49, 7, 'mov', 'eax, dword ptr [ebp + edx*4 + 0x18c]'),
            (0x46bc50, 6, 'mov', 'dword ptr [ecx + 0xa00], eax'),
            (0x472e51, 6, 'mov', 'dword ptr [esi], 0x552ccc'),
            (0x46e9f6, 7, 'mov', 'eax, dword ptr [edi + eax*4 + 0xa00]'),
            # Both default animation and per-control MouseAnim preserve that pointer.
            (0x46b545, 5, 'call', '0x46e9a0'),
            (0x46b54a, 6, 'mov', 'dword ptr [ebp + 0x95c], eax'),
            (0x46da6f, 7, 'lea', 'eax, [esp + 0x2004]'),
            (0x46da81, 5, 'push', '0x56b838'),
            (0x46da8d, 5, 'call', '0x4b7ec0'),
            (0x46e55d, 7, 'lea', 'eax, [esp + 0x2004]'),
            (0x46e567, 5, 'call', '0x46e9a0'),
            (0x46e56c, 6, 'mov', 'dword ptr [ebx + 0x180], eax'),
            (0x46f033, 6, 'mov', 'eax, dword ptr [edi + 0x180]'),
            (0x46f03d, 6, 'mov', 'eax, dword ptr [esi + 0x95c]'),
            (0x46f043, 1, 'push', 'eax'),
            (0x46f044, 5, 'call', '0x487fb0'),
            (0x488000, 5, 'call', '0x485150'),
            (0x485156, 3, 'mov', 'dword ptr [ecx + 0x5c], eax'),
            (0x485173, 3, 'mov', 'ecx, dword ptr [esi + 0x5c]'),
            (0x48517a, 5, 'call', '0x4730b0'),
            (0x48517f, 3, 'mov', 'dword ptr [esi + 0x38], eax'),
            # Loading dialog: named UIAnim -> raw EAX texture -> existing bar API.
            (0x4511b0, 5, 'push', '0x569d94'),
            (0x4511b7, 5, 'call', '0x46e9a0'),
            (0x4511bd, 2, 'mov', 'ecx, eax'),
            (0x4511bf, 5, 'call', '0x472f90'),
            (0x4511c4, 1, 'push', 'eax'),
            (0x4511c7, 5, 'call', '0x47b3d0'),
        ): instruction(*args)
        self.assertEqual(image.bytes_at_va(0x569d94, 8), b'BlueBar\0')
        self.assertEqual(image.bytes_at_va(0x56b838, 10), b'MouseAnim\0')
        with tempfile.TemporaryDirectory(prefix='mcm2-uianim-') as directory:
            output = Path(directory)
            compiler = Path(os.environ['VC6_ROOT'])
            def compile_source(source, name, includes=False):
                path = output/(name+'.obj')
                command = [sys.executable, str(ROOT/'tools/compile.py'), str(source),
                           '-o', str(path), '--vc6-root', str(compiler), '--profile', 'vc6_o2_mt']
                if includes:
                    command += ['--include', str(ROOT/'src/krusty2')]
                run = subprocess.run(command, cwd=ROOT, capture_output=True, text=True, encoding='latin1')
                self.assertEqual(run.returncode, 0, run.stdout+run.stderr)
                return path, CoffObject(path)
            strict = sections = relocations = 0
            for n, source in enumerate(SOURCES):
                _, obj = compile_source(ROOT/source, 'consumer'+str(n))
                rows = whole_object(obj, FILENAMES, normalize_paths=True)
                check_pin(self, 'uianim:' + source, pin(rows))
                sections += len(rows)
                relocations += sum(len(row[3]) for row in rows)
                for case in UIANIM_CASES:
                    if case['source'] != source:
                        continue
                    result = compare(image, obj, case['symbol'], int(case['target_va'], 0),
                                     case['target_size'], ROOT/Path(source).with_suffix('.bindings.json'))
                    self.assertTrue(result['strict_exact'], result)
                    strict += 1
                cursor = source == 'src/krusty2/GUIManager.cpp'
                wanted = ADVANCE if cursor else GETTER
                imports = {s.name for s in obj.symbols if s.storage_class == 2 and s.section_number == 0}
                self.assertIn(wanted, imports)
                self.assertFalse(imports & set(RENAMES))
                caller = '?RenderPost3D@GUICursor@@UAEHXZ' if cursor else '?HandleEvent@LoadingDlg@@UAEXPAUDialogEvent@@@Z'
                entry = obj.find_symbol(caller)
                _, _, calls = obj.symbol_extent(entry)
                self.assertEqual([(r.virtual_address-entry.value, r.type) for r in calls
                                  if obj.symbol_by_index[r.symbol_index].name == wanted],
                                 [(11 if cursor else 416, 20)])
            check_pin(self, 'object_totals:tests/test_ui_connections.py:uianim',
                      dict(sections=sections, relocations=relocations))
            _, provider = compile_source(ROOT/'src/krusty2/gameui.cpp', 'provider')
            for symbol, address, size in (
                ('??0UIAnim@@QAE@PAX0@Z', 0x472e30, 82),
                (GETTER, 0x472f90, 20), (ADVANCE, 0x4730b0, 46),
                ('?Advance@UIAnim@@QAEPAVUIFrame@@XZ', 0x472fe0, 200),
                ('?FindSectionObject@UIDialog@@QAEPAVSound@@PBD@Z', 0x46e9a0, 109),
            ):
                self.assertTrue(compare(image, provider, symbol, address, size,
                    ROOT/'src/krusty2/gameui.bindings.json')['strict_exact'])
                strict += 1
            source = output/'getter.cpp'
            # NULL as VC98's headers define it in C++ (the unit has it from <stdio.h>).
            source.write_text('#ifndef NULL\n#define NULL 0\n#endif\n#include "GameUi.h"\n' + extract(
                (ROOT/'src/krusty2/gameui.cpp').read_text(),
                'TextureMap* UIAnim::GetCurrentTexture(') + '\n')
            getter_path, getter = compile_source(source, 'getter', True)
            self.assertEqual(signature(getter, GETTER), signature(provider, GETTER))
            self.assertTrue(compare(image, getter, GETTER, 0x472f90, 20,
                ROOT/'src/krusty2/gameui.bindings.json')['strict_exact'])
            strict += 1
            self.assertFalse([s for s in getter.symbols if s.storage_class == 2 and s.section_number == 0])
            self.assertFalse([s for s in getter.sections if not s.name.startswith('.debug')
                              and (s.name.startswith('.CRT') or s.characteristics & 0xc0)])
            fixture_path, _ = compile_source(ROOT/'tests/fixtures/uianim_getter_compare.cpp', 'fixture', True)
            executable = output/'getter.exe'
            result = subprocess.run([str(find_child_ci(find_vc6_bin(compiler), 'link.exe')),
                '/nologo', '/subsystem:console', '/base:0x100000', '/fixed', '/opt:ref',
                '/out:'+str(executable), '/libpath:'+str(find_child_ci(infer_vc98_root(compiler), 'lib')),
                str(getter_path), str(fixture_path), 'kernel32.lib'],
                cwd=ROOT, capture_output=True, text=True, encoding='latin1')
            self.assertEqual(result.returncode, 0, result.stdout+result.stderr)
            result = subprocess.run([str(executable), str(image_path)], capture_output=True, text=True, timeout=30)
            self.assertEqual(result.returncode, 0, result.stdout+result.stderr)
            self.assertEqual(result.stdout.strip(),
                'UIAnim GetCurrentTexture: 3067 cases, 41 independently checked AV; no storage writes')
            check_pin(self, 'case_count:tests/test_ui_connections.py:uianim', strict)
        print(f'{strict} strict checks; three whole objects; two retail calls; '+result.stdout.strip())


# --- input_provider: Input handlers retain complete strict bodies and call the real predicate.
PREDICATE = '?TestInputEvent@@YAHHHPBUControlEvent@@H@Z'
CASES = (
    ('src/krusty2/CollisionObject.cpp', '?OnControlPress@CollisionObject@@', 0x434970, 153, 3),
    ('src/krusty2/Terrain.cpp', '?OnControlPress@Terrain@@', 0x508850, 276, 3),
    ('src/krusty2/VisibilityQuadTree.cpp', '?OnControlPress@VisibilityQuadTree@@', 0x52eec0, 135, 2),
    ('src/krusty2/SoultreeQuadTreeRenderer.cpp', '?OnControlPress@SoultreeQuadTreeRenderer@@', 0x5048d0, 101, 1),
    ('src/krusty2/ControlInterface.cpp', PREDICATE, 0x43caa0, 63, 0),
    ('src/krusty2/KeyboardDevice.cpp', '?ModifierHolds@KeyboardDevice@@', 0x48a240, 139, 0),
)


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires native VC6 and the private retail image')
class InputProviderConnectionsTests(unittest.TestCase):
    def test_complete_callers_and_actual_input_provider(self):
        import capstone
        reference = Path(os.environ['MCM2_EXE']).resolve()
        self.assertEqual(hashlib.sha256(reference.read_bytes()).hexdigest(),
                         '31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874')
        retail = PEImage(reference)
        decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        decoder.detail = True
        compiler = Path(os.environ['VC6_ROOT']).resolve()
        with tempfile.TemporaryDirectory(prefix='mcm2-input-provider-') as directory:
            output = Path(directory)
            paths = {}
            fixture = 'tests/fixtures/input_provider_compare.cpp'
            for source in [case[0] for case in CASES] + [fixture]:
                obj = output / (Path(source).stem + '.obj')
                result = subprocess.run([sys.executable, str(ROOT / 'tools/compile.py'), str(ROOT / source),
                    '-o', str(obj), '--vc6-root', str(compiler), '--profile', 'vc6_o2_mt',
                    '--include', str(ROOT / 'src/krusty2'), *(['--extra', '/Od'] if source == fixture else [])],
                    cwd=ROOT, capture_output=True, text=True, encoding='latin-1',
                    env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                paths[source] = obj
            for source, symbol, address, size, calls in CASES:
                obj = CoffObject(paths[source])
                entry = obj.find_symbol(symbol)
                self.assertEqual(entry.function_size, size)
                self.assertTrue(compare(retail, obj, symbol, address, size,
                                        (ROOT / source).with_suffix('.bindings.json'))['strict_exact'])
                code = list(decoder.disasm(retail.bytes_at_va(address, size), address))
                self.assertEqual(sum(i.size for i in code), size)
                if calls:
                    _, _, relocations = obj.symbol_extent(entry)
                    self.assertEqual(sum(r.type == 0x14 and obj.symbol_by_index[r.symbol_index].name == PREDICATE
                                         for r in relocations), calls)
                    self.assertEqual(sum(i.mnemonic == 'call' and i.operands[0].type == capstone.x86.X86_OP_IMM
                                         and i.operands[0].imm == 0x43caa0 for i in code), calls)
                    self.assertFalse(any(s.section_number == 0 and (s.name.startswith('?CheckKey@@') or
                                         s.name == '?TestInputEvent@@YAHHHHH@Z') for s in obj.symbols))
            # Link only these complete ordinary C++ bodies. Compare both extracted
            # bodies strictly as well as the full production objects above.
            bodies = []
            for source, signature in ((CASES[4][0], 'int TestInputEvent('),
                                      (CASES[5][0], 'int KeyboardDevice::ModifierHolds(')):
                text = (ROOT / source).read_text()
                start = text.index(signature)
                end = text.index('{', start) + 1
                depth = 1
                while depth:
                    depth += (text[end] == '{') - (text[end] == '}')
                    end += 1
                bodies.append(text[start:end])
            extracted = output / 'input_provider.cpp'
            extracted.write_text('#include "TrackGame.h"\n#include "KeyboardDevice.h"\n#include "InputModifier.h"\n' + '\n'.join(bodies))
            native = output / 'input_provider.obj'
            result = subprocess.run([sys.executable, str(ROOT / 'tools/compile.py'), str(extracted),
                '-o', str(native), '--vc6-root', str(compiler), '--include', str(ROOT / 'src/krusty2')], cwd=ROOT, capture_output=True, text=True, encoding='latin-1')
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            obj = CoffObject(native)
            for source, symbol, address, size, _ in CASES[4:]:
                self.assertEqual(obj.find_symbol(symbol).function_size, size)
                self.assertTrue(compare(retail, obj, symbol, address, size,
                                        (ROOT / source).with_suffix('.bindings.json'))['strict_exact'])
            linker = find_child_ci(find_vc6_bin(compiler), 'link.exe')
            libraries = find_child_ci(infer_vc98_root(compiler), 'lib')
            executable = output / 'input.exe'
            result = subprocess.run([str(linker), '/nologo', '/subsystem:console', '/base:0x100000', '/fixed',
                '/opt:ref', f'/out:{executable}', f'/libpath:{libraries}',
                str(native), str(paths[fixture]), 'kernel32.lib'],
                cwd=ROOT, capture_output=True, text=True, encoding='latin-1')
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            result = subprocess.run([str(executable), str(reference)], capture_output=True, text=True, timeout=30)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertIn('6720 complete event and modifier cases match', result.stdout)
            print(result.stdout.strip())


# --- age_manager: Shared cache-manager ABI, strict callers and native production lifecycle.
AGE_MANAGER_SOURCES = (
    'src/krusty2/Terrain.cpp',
    'src/krusty2/Griddraw.cpp', 'src/krusty2/Grid1.cpp',
    'src/krusty2/TerrainShadow.cpp',
    'src/krusty2/AgeManager.cpp',
    'src/krusty2/EcoSystem.cpp',
)
REGISTER = '?Register@AgeManager@@QAEXPAUAgeEntry@@P6AHPAXH@Z1HH@Z'
UNREGISTER = '?Unregister@AgeManager@@QAEXPAUAgeEntry@@@Z'
MARK = '?MarkUsed@AgeManager@@QAEXPAUAgeEntry@@@Z'
EVICT = '?EvictStale@AgeManager@@QAEHH@Z'


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires native VC6 and the private retail image')
class AgeManagerConnectionsTests(unittest.TestCase):
    def test_full_providers_callers_layout_and_native_lifecycle(self):
        import capstone
        reference = Path(os.environ['MCM2_EXE'])
        expected = json.loads((ROOT / 'config/private_bundle_expected.json').read_text())
        self.assertEqual(hashlib.sha256(reference.read_bytes()).hexdigest(), expected['mcm2_sha256'])
        retail = PEImage(reference)
        with tempfile.TemporaryDirectory(prefix='mcm2-age-manager-') as directory:
            output = Path(directory)
            layout = output / 'layout.cpp'
            layout.write_text('\n'.join([
                '#include "' + (ROOT / path).as_posix() + '"' for path in (
                    'src/krusty2/Terrain.h', 'src/krusty2/Grid1.h')
            ]) + '\n#include <stddef.h>\n' + '\n'.join(
                'typedef char Check%d[(%s) ? 1 : -1];' % (n, condition)
                for n, condition in enumerate((
                    'sizeof(AgeManager) == 0x14', 'sizeof(AgeEntry) == 0x14',
                    'offsetof(Terrain, textureAgeManager) == 0xc84',
                    'offsetof(Terrain, meshAgeManager) == 0xc88',
                    'offsetof(Grid1Terrain, textureAgeManager) == 0xc84',
                    'offsetof(GridTerrain, ageManager) == 0xc88',
                    'offsetof(GridNodeDrawData, ageEntry) == 0x144',
                    'offsetof(Grid1NodeExtra, ageEntry) == 0x14',
                    'offsetof(Grid1BlockTexture, ageEntry) == 8',
                ))) + '\ntypedef int (*Callback)(void*, int);\n'
                'Callback bufferCallback = EvictNodeBuffers;\nCallback textureCallback = EvictNodeTexture;\n')
            fixture = 'tests/fixtures/age_manager_callbacks.cpp'
            paths, objects = {}, {}
            for source in (*AGE_MANAGER_SOURCES, fixture, str(layout)):
                path = output / (Path(source).stem + '.obj')
                args = [sys.executable, str(ROOT / 'tools/compile.py'), str(ROOT / source),
                        '-o', str(path), '--vc6-root', os.environ['VC6_ROOT'], '--profile', 'vc6_o2_mt']
                if source == AGE_MANAGER_SOURCES[3]:
                    args += ['--include', str(ROOT / 'src/krusty2')]
                result = subprocess.run(args, cwd=ROOT, capture_output=True, text=True, encoding='latin-1',
                                        env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                objects[source], paths[source] = CoffObject(path), path
            cases = [(c['source'], c['symbol'], int(c['target_va'], 0), c['target_size'], ROOT / c['bindings'])
                     for c in AGE_MANAGER_CASES if c['source'] in AGE_MANAGER_SOURCES]
            for base in ('src/krusty2', 'samples/physics'):
                for manifest in (ROOT / base).rglob('targets.json'):
                    for target in json.loads(manifest.read_text()):
                        if 'source' not in target or target.get('expect') == 'partial':
                            continue
                        source = (manifest.parent / target['source']).resolve().relative_to(ROOT).as_posix()
                        if source in AGE_MANAGER_SOURCES and target.get('bindings'):
                            cases.append((source, target['candidate_symbol_contains'], int(target['target_va'], 0),
                                          target['target_size'], manifest.parent / target['bindings']))
            cases = list(dict.fromkeys(cases))
            for source, symbol, va, size, bindings in cases:
                self.assertTrue(compare(retail, objects[source], symbol, va, size, bindings)['strict_exact'],
                                (source, symbol))
            self.assertGreaterEqual(len(cases), 170)
            provider = objects[AGE_MANAGER_SOURCES[4]]
            provider_cases = [c for c in AGE_MANAGER_CASES if c['source'] == AGE_MANAGER_SOURCES[4]]
            check_pin(self, 'case_count:tests/test_ui_connections.py:age_manager', len(provider_cases))
            for case in provider_cases:
                entry = provider.find_symbol(case['symbol'])
                self.assertIn(entry.extent_source, ('coff_function_aux', 'codeview_proc'))
                self.assertEqual(provider.symbol_extent(entry)[1], case['target_size'])
            imports = {s.name for s in provider.symbols if s.storage_class == 2 and s.section_number == 0}
            self.assertEqual(imports, {'?DebugRealloc@@YAPAXPAXIPBDH@Z', '?DebugFree@@YAXPAXPBDH@Z', '_qsort'})
            required = {
                AGE_MANAGER_SOURCES[0]: {'??0AgeManager@@QAE@XZ', '??1AgeManager@@QAE@XZ', EVICT},
                AGE_MANAGER_SOURCES[1]: {REGISTER, UNREGISTER, MARK},
                AGE_MANAGER_SOURCES[2]: {REGISTER, MARK}, AGE_MANAGER_SOURCES[3]: {MARK},
            }
            for source, names in required.items():
                obj = objects[source]
                undefined = {s.name for s in obj.symbols if s.storage_class == 2 and s.section_number == 0}
                self.assertTrue(names <= undefined, (source, names - undefined))
                self.assertFalse(any('@TerrainOwned@@' in name or '@GridAgeManager@@' in name
                                     or '@GridAgeEntry@@' in name for name in undefined), source)
                for name in names:
                    self.assertGreater(provider.find_symbol(name).section_number, 0)
            # Both changed callbacks are ordinary cdecl definitions. Their
            # unused context argument requires no new instruction or wrapper.
            for source, symbol, va, size in (
                (AGE_MANAGER_SOURCES[1], '?EvictNodeBuffers@@YAHPAXH@Z', 0x47ecc0, 231),
                (AGE_MANAGER_SOURCES[2], '?EvictNodeTexture@@YAHPAXH@Z', 0x47ca00, 56),
            ):
                self.assertEqual(objects[source].find_symbol(symbol).function_size, size)
                self.assertTrue(compare(retail, objects[source], symbol, va, size,
                                       ROOT / Path(source).with_suffix('.bindings.json'))['strict_exact'])
            decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
            decoder.detail = True
            code = list(decoder.disasm(retail.bytes_at_va(0x4011b0, 150), 0x4011b0))
            indirect = [(n, i) for n, i in enumerate(code) if i.mnemonic == 'call'
                        and i.operands[0].type == capstone.x86.X86_OP_MEM]
            self.assertEqual(len(indirect), 1)
            n, call = indirect[0]
            self.assertEqual(call.operands[0].mem.disp, 4)
            # The native callback asserts both actual owner and all context
            # bits (including negative values), and observes accounting before
            # the manager applies the saved-size debit.
            self.assertEqual([i.mnemonic for i in code[n-2:n]], ['push', 'push'])
            compiler = Path(os.environ['VC6_ROOT'])
            linker = find_child_ci(find_vc6_bin(compiler), 'link.exe')
            libraries = find_child_ci(infer_vc98_root(compiler), 'lib')
            executable = output / 'age.exe'
            result = subprocess.run([str(linker), '/nologo', '/subsystem:console', f'/out:{executable}',
                f'/libpath:{libraries}', str(paths[AGE_MANAGER_SOURCES[4]]), str(paths[fixture]), 'kernel32.lib'],
                cwd=ROOT, capture_output=True, text=True, encoding='latin-1')
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            result = subprocess.run([str(executable)], capture_output=True, text=True, timeout=30)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertIn('AgeManager: 2308 native allocation, lifetime, callback and accounting cases passed', result.stdout)
            print('%d full strict caller/provider checks; %s' % (len(cases), result.stdout.strip()))


if __name__ == '__main__':
    unittest.main()
