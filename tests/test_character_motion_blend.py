"""Complete two-motion blend, actual math closure, and retained caller objects."""
import hashlib
from collections import Counter
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch
from mcm2tool.coff import CoffObject
from mcm2tool.pe import PEImage
from mcm2tool.toolchain import find_child_ci, find_vc6_bin, infer_vc98_root
from tools.match import compare
from tools.build_game import compile_source as game_compile
from test_edit_box_on_char import extract
from tools.unit_source import function_definition, include_lines
import test_eco_quadtree_connections as views
ROOT = Path(__file__).resolve().parents[1]
CANONICAL = 'src/krusty2/motion/Motnctrl.cpp'
BINDINGS = 'src/krusty2/motion/Motnctrl.bindings.json'
AGGREGATE = CANONICAL
POSE_MARKERS = ('inline void ClampFloat(', 'inline float InterpolatedLengthSquared(',
                'inline Vec3 InterpolatedUnitVector(')
SYMBOL = '?ApplyMotionBlendAtPhase@Character@@QAEXHHMM@Z'
INTERPOLATE = '?InterpolatePose@@YAXPAUCharacterPose@@00M@Z'
FILENAMES = ('src/krusty2/vehicle/Bike.cpp', 'src/krusty2/vehicle/KrustyBike.cpp', AGGREGATE)


def pose_helper_source():
    """InterpolatePose (0x4a8470) and its inline helpers, extracted from the canonical unit for
    console harnesses: the whole unit cannot link there (its initialisers need the game allocator)."""
    text = (ROOT/CANONICAL).read_text()
    return ('#include "motion/Motnctrl.h"\n'+'\n'.join(extract(text, marker) for marker in POSE_MARKERS)
            +'\n'+function_definition(text, 'InterpolatePose')+'\n')


def blend_source():
    """ApplyMotionBlendAtPhase (0x4a8c50) and its inline BlendFirst, extracted from the canonical
    unit with the two includes they need (the shape of the retired sample
    samples/physics/motion/CharacterMotionBlend.cpp), for the console harness."""
    text = (ROOT/CANONICAL).read_text()
    return ('#include "motion/Motnctrl.h"\n#include "math/FloatToIntFistp.h"\n\n'
            'void InterpolatePose(CharacterPose*, CharacterPose*, CharacterPose*, float);\n\n'
            + extract(text, 'static inline void BlendFirst(') + '\n\n'
            + function_definition(text, 'Character::ApplyMotionBlendAtPhase') + '\n')


PLAYBACK_PRELUDE = """extern "C" char* _strupr(char*);
void AxisAngleMatrix(Matrix4* m, float x, float y, float z, float angle);
int AdvanceClamped(Motion* motion, MotionPoseList** cursor, MotionPoseList** from, MotionPoseList** to,
                   float* time, float* weight);
void RotatePose(CharacterPose* src, CharacterPose* dst, Vec3 axis, float angle);
void PoseRotation(CharacterPose* a, CharacterPose* b, Vec3* axis, float* angle);
void InterpolatePose(CharacterPose* a, CharacterPose* b, CharacterPose* out, float t);
"""
PLAYBACK_MARKERS = ('inline void ClampFloat(', 'inline float SmoothStep(', 'inline float PoseDot(',
                    'inline float PoseLengthSquared(', 'inline Vec3 UnitVector(', 'inline void BlendPose7(',
                    'inline void BlendPose7B(', 'inline void ExtrapolatePose7(')
PLAYBACK_FUNCTIONS = ('MotionManager::LoadVue', 'Character::AdvanceMotionInterpolated', 'RotatePose',
                      'PoseRotation')


def playback_source():
    """The unit's near misses LoadVue (0x4a5e40), slot 7 (0x4a70c0) and its helpers RotatePose and
    PoseRotation, with their inline helpers, extracted from the canonical unit for console harnesses
    (tools/unit_source.py): the whole unit cannot link there."""
    text = (ROOT/CANONICAL).read_text(encoding='latin1')
    return '\n'.join(include_lines(ROOT/CANONICAL) + [PLAYBACK_PRELUDE]
                     + [extract(text, marker) for marker in PLAYBACK_MARKERS]
                     + [function_definition(text, name) for name in PLAYBACK_FUNCTIONS]) + '\n'


def complete(obj, name):
    entry = obj.find_symbol(name)
    raw, size, rels = obj.symbol_extent(entry)
    return raw, size, [(r.virtual_address-entry.value, r.type,
                       obj.symbol_by_index[r.symbol_index].name) for r in rels]


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires authentic native VC6 and pinned private retail')
class CharacterMotionBlendTests(unittest.TestCase):
    def test_complete_blend_with_actual_math_and_observed_fault_order(self):
        import capstone
        image = Path(os.environ['MCM2_EXE']).resolve()
        self.assertEqual(hashlib.sha256(image.read_bytes()).hexdigest(),
                         '31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874')
        pe = PEImage(image)
        md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        md.detail = True
        instructions = list(md.disasm(pe.bytes_at_va(0x4a8c50, 1011), 0x4a8c50))
        self.assertEqual(sum(i.size for i in instructions), 1011)
        self.assertEqual([(i.address, i.op_str) for i in instructions if i.mnemonic == 'ret'], [(0x4a9040, '0x10')])
        self.assertEqual(pe.bytes_at_va(0x4a9043, 13), b'\x90'*13)
        addresses = {i.address for i in instructions}
        for instruction in instructions:
            if instruction.group(capstone.CS_GRP_JUMP):
                self.assertEqual(instruction.operands[0].type, capstone.x86.X86_OP_IMM)
                self.assertIn(instruction.operands[0].imm, addresses)
        calls = [(i.address, i.op_str) for i in instructions if i.mnemonic == 'call']
        self.assertEqual([x for x in calls if not x[1].startswith('0x')], [(0x4a901c, 'dword ptr [edx + 0x10]')])
        direct = [int(target, 16) for _, target in calls if target.startswith('0x')]
        self.assertEqual(set(direct), {0x4a8930, 0x421d00, 0x5015b0, 0x421cb0, 0x5087b0, 0x515600, 0x4a8470})
        self.assertEqual(direct.count(0x4a8470), 2)
        ops = {i.address: (i.mnemonic, i.op_str) for i in instructions}
        for address, operation in {
            0x4a8c8d: ('fistp', 'dword ptr [eax]'),
            0x4a8c92: ('mov', 'dword ptr [ecx + 0x18], edx'),
            0x4a8ca9: ('mov', 'dword ptr [ecx + 0x1c], edi'),
            0x4a8cac: ('mov', 'edi, dword ptr [edx + 0xa4]'),
            0x4a8ce3: ('lea', 'eax, [ebp + 8]'),
            0x4a8d04: ('fistp', 'dword ptr [eax]'),
            0x4a901f: ('mov', 'ecx, dword ptr [edi + 0x1c]'),
            0x4a9029: ('mov', 'edx, dword ptr [ecx + 8]'),
        }.items():
            self.assertEqual(ops[address], operation)
        locator, = struct.unpack('<I', pe.bytes_at_va(0x551530-4, 4))
        _, offset, _, descriptor, hierarchy = struct.unpack('<5I', pe.bytes_at_va(locator, 20))
        self.assertEqual(offset, 0)
        self.assertEqual(pe.bytes_at_va(descriptor+8, 48).split(b'\0')[0], b'.?AVD3DIMSoultreeCharacter@@')
        _, _, count, array = struct.unpack('<4I', pe.bytes_at_va(hierarchy, 16))
        bases = {}
        for pointer in struct.unpack('<'+'I'*count, pe.bytes_at_va(array, count*4)):
            descriptor, _, mdisp, pdisp, vdisp, _ = struct.unpack('<2I3iI', pe.bytes_at_va(pointer, 24))
            bases[pe.bytes_at_va(descriptor+8, 48).split(b'\0')[0]] = (mdisp, pdisp, vdisp)
        self.assertEqual(bases[b'.?AVCharacter@@'], (0, -1, 0))
        self.assertNotEqual(bases[b'.?AVGameObject@@'][1], -1)
        caller = {i.address: (i.mnemonic, i.op_str) for i in md.disasm(pe.bytes_at_va(0x407440, 485), 0x407440)}
        self.assertEqual(caller[0x4075b0], ('mov', 'ecx, dword ptr [esi + 0x5c4]'))
        self.assertEqual(caller[0x4075b7], ('call', '0x4a8c50'))
        self.assertEqual(caller[0x4075d4], ('lea', 'ecx, [esi + 0x21c]'))
        self.assertEqual(caller[0x4075da], ('call', '0x4a8c50'))
        loader = {i.address: (i.mnemonic, i.op_str) for i in md.disasm(pe.bytes_at_va(0x4079c0, 6745), 0x4079c0)}
        self.assertEqual(loader[0x407c6a], ('mov', 'ecx, eax'))
        self.assertEqual(loader[0x407c6c], ('call', '0x4455b0'))
        self.assertEqual(loader[0x407c84], ('mov', 'dword ptr [ebp + 0x5c4], eax'))
        compiler = Path(os.environ['VC6_ROOT']).resolve()
        pins = json.loads((ROOT/'tests/fixtures/character_motion_blend_objects.json').read_text())
        self.assertEqual(tuple(pins['filenames']), FILENAMES)
        with tempfile.TemporaryDirectory(prefix='mcm2-character-blend-') as temporary:
            output = Path(temporary)
            objects, paths = {}, {}
            def compile_file(source, name, flags=()):
                source = Path(source)
                if not source.is_absolute(): source = ROOT/source
                obj = output/(name+'.obj')
                run = subprocess.run([sys.executable, str(ROOT/'tools/compile.py'), str(source), '-o', str(obj),
                    '--vc6-root', str(compiler), '--profile', 'vc6_o2_mt', '--include', str(ROOT/'src/krusty2'),
                    '--include', str(ROOT/'src/krusty2/vehicle'),
                    *[item for flag in flags for item in ('--extra', flag)]], capture_output=True, text=True, encoding='latin1',
                    env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(run.returncode, 0, run.stdout+run.stderr)
                paths[name], objects[name] = obj, CoffObject(obj)
                return objects[name]
            for index, (source, pin) in enumerate(pins['objects'].items()):
                obj = compile_file(source, 'old'+str(index))
                with patch.object(views, 'FILENAMES', FILENAMES): rows = views.whole_object(obj, (ROOT,))
                self.assertEqual(dict(sections=len(rows), relocations=sum(len(row[-1]) for row in rows),
                    sha256=hashlib.sha256(json.dumps(rows, separators=(',', ':')).encode()).hexdigest()), pin, source)
            blend = output/'blend.cpp'
            blend.write_text(blend_source())
            candidate = compile_file(blend, 'candidate')
            helper = output/'pose.cpp'
            helper.write_text(pose_helper_source())
            compile_file(helper, 'pose')
            compile_file(CANONICAL, 'canonical')
            compile_file('src/reconstructed/FastMath.cpp', 'fast')
            compile_file('src/reconstructed/VectorCalls.cpp', 'vectors')
            compile_file('src/reconstructed/Math3D.cpp', 'math')
            compile_file('src/reconstructed/CrossProduct.cpp', 'cross')
            compile_file('tests/fixtures/character_motion_blend_compare.cpp', 'fixture', ('/Od', '/Op'))
            # BlendFirst is inlined into the method, as retail expands the first interpolation in place.
            self.assertEqual(complete(candidate, SYMBOL)[1], 988)
            self.assertFalse([symbol for symbol in candidate.symbols if symbol.name.startswith('?BlendFirst@@')])
            # FloatToIntFistp (src/krusty2/math/FloatToIntFistp.h) expands retail's two inline
            # fistp conversions in place; no conversion helper or __ftol remains.
            self.assertFalse([symbol for symbol in candidate.symbols
                              if 'FloatToInt' in symbol.name or symbol.name == '__ftol'])
            body = list(md.disasm(complete(candidate, SYMBOL)[0], 0))
            self.assertEqual([i.op_str for i in body if i.mnemonic == 'fistp'], ['dword ptr [eax]']*2)
            # Retail 0x4a8c50 makes the same 22 vector calls and two InterpolatePose calls; its two
            # CharacterPose constructor calls (0x4a8930) have no counterpart here.
            self.assertEqual(Counter(name.split('@@')[0] for _, kind, name in complete(candidate, SYMBOL)[2] if kind == 20),
                Counter({'?Vec3SubtractCall': 3, '?Vec3ScaleCall': 9, '?Vec3AddCall': 6,
                         '?Vec3Normalize': 2, '?CrossProductCall': 2, '?InterpolatePose': 2}))
            bss = [section for section in candidate.sections if section.name == '.bss']
            crt = [section for section in candidate.sections if section.name == '.CRT$XCU']
            self.assertEqual([(section.raw_size, section.characteristics) for section in bss], [(60, 0xc0400080)])
            self.assertEqual([(section.raw_size, section.characteristics) for section in crt], [(16, 0xc0300040)])
            self.assertEqual([(r.virtual_address, candidate.symbol_by_index[r.symbol_index].name)
                for r in candidate.relocations if r.section_number == crt[0].index],
                [(0, '_$E2'), (4, '_$E5'), (8, '_$E8'), (12, '_$E11')])
            self.assertEqual({symbol.name: symbol.value for symbol in candidate.symbols if symbol.name.startswith('_kVec3')},
                             {'_kVec3Zero': 0, '_kVec3XAxis': 32, '_kVec3YAxis': 48, '_kVec3ZAxis': 16})

            self.assertEqual(complete(objects['pose'], INTERPOLATE), complete(objects['canonical'], INTERPOLATE))
            strict = 0
            for name, symbol, va, extent, binding in (
                ('pose', INTERPOLATE, 0x4a8470, 1205, 'src/krusty2/motion/Motnctrl.bindings.json'),
                ('canonical', INTERPOLATE, 0x4a8470, 1205, 'src/krusty2/motion/Motnctrl.bindings.json'),
                ('pose', '??0Vec3@@QAE@MMM@Z', 0x404e60, 25, None),
                ('pose', '??H@YA?AUVec3@@ABU0@0@Z', 0x421cb0, 69, None),
                ('pose', '??D@YA?AUVec3@@ABU0@M@Z', 0x5015b0, 69, None),
                ('pose', '?CrossProduct@@YA?AUVec3@@ABU1@0@Z', 0x515600, 91, None),
                ('vectors', '?Vec3AddCall@@', 0x421cb0, 69, None),
                ('vectors', '?Vec3SubtractCall@@', 0x421d00, 69, None),
                ('vectors', '?Vec3ScaleCall@@', 0x5015b0, 69, None),
                ('vectors', '?Vec3DotCall@@', 0x40ae30, 29, None),
                ('cross', '?CrossProductCall@@', 0x515600, 91, None),
                ('math', '?Vec3Normalize@@', 0x5087b0, 150, 'src/reconstructed/Math3D.bindings.json'),
                ('fast', '?FastInvSqrt@@', 0x460c00, 107, 'src/reconstructed/FastMath.bindings.json'),
                ('fast', '?InitFastInvSqrtTable@@', 0x460bb0, 74, 'src/reconstructed/FastMath.bindings.json'),
            ):
                report = compare(pe, objects[name], symbol, va, extent, ROOT/(binding or BINDINGS))
                self.assertTrue(report.get('strict_exact'), report)
                strict += 1
            self.assertEqual(strict, 14)
            # Header-injected constants/CRT functions are real emitted overhead, not retail TU ownership.
            for symbol in ('_$E2', '_$E1', '_$E5', '_$E4', '_$E8', '_$E7', '_$E11', '_$E10'):
                self.assertEqual(complete(candidate, symbol), complete(objects['math'], symbol))
            spec = json.loads((ROOT/'config/game_build.json').read_text())
            # The game build's command for the canonical unit emits the same method body.
            built = game_compile(ROOT/CANONICAL, output/'game-command', compiler, [ROOT/p for p in spec['includes']],
                spec['profile'], {**os.environ, 'PYTHONPATH': str(ROOT)}, ())
            self.assertTrue(built['compiled'], Path(built['log']).read_text())
            self.assertEqual(complete(candidate, SYMBOL), complete(CoffObject(built['object']), SYMBOL))
            linker = find_child_ci(find_vc6_bin(compiler), 'link.exe')
            library = find_child_ci(infer_vc98_root(compiler), 'lib')
            def execute(label, body='candidate', pose='pose'):
                exe = output/(label+'.exe')
                run = subprocess.run([str(linker), '/nologo', '/subsystem:console', '/base:0x100000', '/fixed', '/opt:ref',
                    '/out:'+str(exe), '/libpath:'+str(library), *[str(paths[name]) for name in (body, pose, 'fixture', 'fast', 'vectors', 'math', 'cross')], 'kernel32.lib'],
                    capture_output=True, text=True, encoding='latin1')
                self.assertEqual(run.returncode, 0, run.stdout+run.stderr)
                return subprocess.run([str(exe), str(image)], capture_output=True, text=True, timeout=60)
            run = execute('correct')
            self.assertEqual(run.returncode, 0, run.stdout+run.stderr)
            self.assertEqual(run.stdout.strip(), 'Blend initial: 576692 cases, 51240 frame-boundary AV, 176 pose-boundary AV')
            # Three current-harness controls distinguish actual first-path math, helper dot association,
            # and the conversion exception backend. Each must fail a specific independent comparison.
            negative = output/'all-helper.cpp'
            source = blend_source()
            self.assertEqual(source.count('BlendFirst(&firstFrame'), 1)
            negative.write_text(source.replace('BlendFirst(&firstFrame', 'InterpolatePose(&firstFrame'))
            compile_file(negative, 'all-helper')
            control = execute('source-control', 'all-helper')
            self.assertEqual(control.returncode, 3, control.stdout+control.stderr)
            self.assertIn('Mismatch seed1 ca1 cb1 phase0 w0', control.stdout)
            dot = output/'old-dot.cpp'
            self.assertEqual(helper.read_text().count('return Vec3DotCall(&v, &v);'), 1)
            dot.write_text(helper.read_text().replace('return Vec3DotCall(&v, &v);', 'return DotProduct(v, v);'))
            compile_file(dot, 'old-dot')
            control = execute('dot-control', pose='old-dot')
            self.assertEqual(control.returncode, 3, control.stdout+control.stderr)
            self.assertIn('Mismatch seed1 ca1 cb1 phase0 w1', control.stdout)
            # The conversion backend: a plain cast truncates through __ftol where retail's fistp
            # rounds under the current control word.
            backend = output/'cast-backend.cpp'
            self.assertEqual(source.count('FloatToIntFistp(position - 0.5f, &frameIndex);'), 2)
            backend.write_text(source.replace('FloatToIntFistp(position - 0.5f, &frameIndex);',
                                              'frameIndex = (int)(position - 0.5f);'))
            compile_file(backend, 'old-backend')
            control = execute('backend-control', 'old-backend')
            self.assertEqual(control.returncode, 3, control.stdout+control.stderr)
            self.assertIn('Mismatch seed0 ca1 cb3 phase5 w0', control.stdout)
            print('14 strict helpers; three whole-object pins; '+run.stdout.strip()+'; three required negative controls fail')


if __name__ == '__main__':
    unittest.main()
