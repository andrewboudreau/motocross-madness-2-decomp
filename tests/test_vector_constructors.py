"""Complete constructor definitions preserve original call sites and float words."""
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

from mcm2tool.coff import CoffObject
from mcm2tool.pe import PEImage
from mcm2tool.pin_registry import check_pin, key as pin_key, near_miss
from mcm2tool.resolved_match import match_object
from mcm2tool.toolchain import find_child_ci, find_vc6_bin, infer_vc98_root
from tools.match import compare
from tools.run_calibration import CASES

ROOT = Path(__file__).resolve().parents[1]
VIEWS = (
    ('CollisionVec3', 'src/krusty2/CollisionVectorConstructor.cpp', 'src/krusty2/CollisionTypes.h'),
    ('Vec3Call', 'src/krusty2/BoundingBoxTree.cpp', 'src/krusty2/Vec3Call.h'),
)
# Units that construct through the shared views without defining them (W5 S7
# folded their own copies of the body onto Vec3Call and Vector3Call).
CALLERS = (
    ('src/krusty2/Bike.cpp', 'Vec3Call'),
    ('src/krusty2/CollisionObject.cpp', 'Vec3Call'),
    ('src/krusty2/soultree.cpp', 'Vec3Call'),
    ('src/krusty2/Vehicle.cpp', 'Vec3Call'),
    ('src/krusty2/Camera.cpp', 'Vector3Call'),
)
SOURCES = tuple(v[1] for v in VIEWS) + tuple(c[0] for c in CALLERS) + (
    'src/krusty2/CollisionPoint.cpp',
)
# Complete resolved fingerprints captured before adding any constructor bodies, pinned
# in tests/pins.json as resolved:SOURCE:0xVA.
# These preserve the existing partial candidates without asserting retail identity.
PARTIAL = [
    ('src/krusty2/Bike.cpp', 'ApplyCollisionEvent@Bike', 4215184, 2874),
    ('src/krusty2/Bike.cpp', 'DistributeContactForce@Bike', 4219072, 1678),
    ('src/krusty2/Bike.cpp', 'SelectRiderPose@Bike', 4221664, 2396),
    ('src/krusty2/Bike.cpp', 'UpdateRiderPose@Bike', 4224064, 485),
    ('src/krusty2/Bike.cpp', 'ComputeSlideAngle@Bike', 4243456, 1015),
    ('src/krusty2/Bike.cpp', 'IntegrateSteerTorque@Bike', 4236576, 2272),
    ('src/krusty2/Bike.cpp', 'LoadBike@Bike', 4225472, 6745),
    ('src/krusty2/CollisionObject.cpp', 'CollisionRelativeFrame', 4399712, 458),
    ('src/krusty2/CollisionObject.cpp', 'HullVsHullSwept', 4418288, 852),
    ('src/krusty2/CollisionObject.cpp', 'HullVsModel@', 4419152, 2205),
    ('src/krusty2/CollisionObject.cpp', 'HullVsModelSwept', 4421360, 707),
    ('src/krusty2/CollisionObject.cpp', 'ModelVsHull@', 4422688, 716),
    ('src/krusty2/CollisionObject.cpp', 'ModelVsHullSwept', 4423408, 906),
    ('src/krusty2/CollisionObject.cpp', 'ModelVsModel@', 4424320, 710),
    ('src/krusty2/CollisionObject.cpp', 'ModelVsModelSwept', 4425040, 783),
    ('src/krusty2/CollisionObject.cpp', 'UpdateModelBounds@CollisionObject', 4411056, 1885),
    ('src/krusty2/CollisionObject.cpp', 'SetTransform@CollisionObject', 4413488, 1676),
    ('src/krusty2/CollisionObject.cpp', 'SegmentTouchesObject', 4429856, 1493),
    ('src/krusty2/Vehicle.cpp', '??0Vehicle@@QAE@H@Z', 5396384, 745),
    ('src/krusty2/Vehicle.cpp', 'ApplyBodyContactImpulse@Vehicle', 5400016, 555),
    ('src/krusty2/Vehicle.cpp', 'UpdateLeanFromNormal@Vehicle', 5408416, 784),
    ('src/krusty2/Vehicle.cpp', 'SimulateFrame@Vehicle', 5417280, 3254),
    ('src/krusty2/Vehicle.cpp', '?ApplyWheelDriveAndFriction@Vehicle@@QAEXPAMPAUVec3@@1@Z', 5405216, 870),
    ('src/krusty2/BoundingBoxTree.cpp', '?BoxCapsuleOverlap@@', 4348160, 4314),
    ('src/krusty2/BoundingBoxTree.cpp', '?BoxTriangleQuery@@', 4352992, 2576),
    ('src/krusty2/BoundingBoxTree.cpp', '?SegmentTriangleQuery@@', 4357136, 1101),
    ('src/krusty2/BoundingBoxTree.cpp', '?TreeTreeQueryNodes@@', 4358368, 2160),
    ('src/krusty2/BoundingBoxTree.cpp', '?SegmentSegmentDistance@@', 4367936, 1471),
    ('src/krusty2/soultree.cpp', 'SetMatrixIn', 5224640, 1096),
    ('src/krusty2/soultree.cpp', '?Scale@SoultreeObject', 5231424, 630),
]


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires native VC6 and the private retail image')
class VectorConstructorTests(unittest.TestCase):
    def test_full_providers_callers_and_native_float_words(self):
        import capstone
        reference = Path(os.environ['MCM2_EXE'])
        expected = json.loads((ROOT / 'config/private_bundle_expected.json').read_text())
        self.assertEqual(hashlib.sha256(reference.read_bytes()).hexdigest(), expected['mcm2_sha256'])
        retail = PEImage(reference)
        body = retail.bytes_at_va(0x404e60, 25)
        decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        decoded = list(decoder.disasm(body, 0x404e60))
        self.assertEqual(sum(i.size for i in decoded), 25)
        self.assertEqual([i.mnemonic for i in decoded], ['mov'] * 7 + ['ret'])
        self.assertEqual(decoded[-1].op_str, '0xc')
        self.assertEqual(retail.bytes_at_va(0x404e79, 7), b'\x90' * 7)
        with tempfile.TemporaryDirectory(prefix='mcm2-vector-constructors-') as directory:
            output = Path(directory)
            declarations = ['#include "' + (ROOT / path).as_posix() + '"\n' for path in (
                'src/krusty2/Vec3.h', 'src/krusty2/MatrixUtil.h',
                'src/krusty2/CollisionTypes.h')]
            implementations = ['#include "vector_constructor_views.h"\n']
            for name, source, declaration_source in VIEWS[1:]:
                text = (ROOT / declaration_source).read_text()
                start = text.index('struct ' + name + ' :')
                end = text.index('\n};', start) + 3
                declarations.append(text[start:end] + '\n')
                text = (ROOT / source).read_text()
                start = text.index(name + '::' + name + '(float x_, float y_, float z_)')
                end = text.index('\n}', start) + 2
                implementations.append(text[start:end] + '\n')
            (output / 'vector_constructor_views.h').write_text(''.join(declarations))
            extracted = output / 'constructors.cpp'
            extracted.write_text(''.join(implementations))
            fixture = 'tests/fixtures/vector_constructor_bits.cpp'
            objects, paths = {}, {}
            for source in (*SOURCES, str(extracted), fixture):
                path = output / (Path(source).stem + '.obj')
                args = [sys.executable, str(ROOT / 'tools/compile.py'), str(ROOT / source),
                        '-o', str(path), '--vc6-root', os.environ['VC6_ROOT'], '--profile', 'vc6_o2_mt']
                if source.startswith(('src/krusty2/', 'samples/physics/')):
                    args += ['--include', str(ROOT / 'src/krusty2')]
                if source in (str(extracted), fixture):
                    args += ['--include', str(output)]
                result = subprocess.run(args, cwd=ROOT, capture_output=True, text=True, encoding='latin-1',
                                        env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                objects[source], paths[source] = CoffObject(path), path
            for name, source, _ in VIEWS:
                symbol = '??0' + name + '@@QAE@MMM@Z'
                # The complete production body and, for local declarations,
                # independently extracted execution body both match all bytes.
                sources = (source,) if name == 'CollisionVec3' else (source, str(extracted))
                for candidate in sources:
                    obj = objects[candidate]
                    entry = obj.find_symbol(symbol)
                    actual, extent, relocations = obj.symbol_extent(entry)
                    self.assertEqual((entry.function_size, entry.extent_source), (25, 'coff_function_aux'))
                    self.assertEqual((actual, extent, relocations), (body, 25, []))
                definitions = [candidate for candidate in SOURCES if candidate.startswith('src/')
                               and any(s.name == symbol and s.section_number > 0 and s.storage_class == 2
                                       for s in objects[candidate].symbols)]
                self.assertEqual(definitions, [source])
                if name != 'CollisionVec3':
                    self.assertIn(symbol, {objects[source].symbol_by_index[r.symbol_index].name
                                           for r in objects[source].relocations if r.type == 20})
            for source, name in CALLERS:
                symbol = '??0' + name + '@@QAE@MMM@Z'
                obj = objects[source]
                self.assertIn(symbol, {obj.symbol_by_index[r.symbol_index].name
                                       for r in obj.relocations if r.type == 20}, source)
                self.assertFalse(any(s.name == symbol and s.section_number > 0 for s in obj.symbols), source)
            shared = objects[VIEWS[0][1]]
            self.assertEqual({s.name for s in shared.symbols if s.storage_class == 2 and s.section_number > 0},
                             {'??0CollisionVec3@@QAE@MMM@Z'})
            self.assertEqual({s.name for s in shared.symbols if s.storage_class == 2 and s.section_number == 0},
                             {'__fltused'})  # compiler marker, no code relocation or game dependency
            for source in ('src/krusty2/CollisionObject.cpp', 'src/krusty2/CollisionPoint.cpp'):
                self.assertIn('??0CollisionVec3@@QAE@MMM@Z',
                              {s.name for s in objects[source].symbols if s.section_number == 0})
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
            check_pin(self, 'case_count:tests/test_vector_constructors.py#strict', strict_count)
            check_pin(self, 'case_count:tests/test_vector_constructors.py#partial', partial_count)
            compiler = Path(os.environ['VC6_ROOT'])
            linker = find_child_ci(find_vc6_bin(compiler), 'link.exe')
            libraries = find_child_ci(infer_vc98_root(compiler), 'lib')
            executable = output / 'constructors.exe'
            result = subprocess.run([str(linker), '/nologo', '/subsystem:console', f'/out:{executable}',
                f'/libpath:{libraries}', str(paths[VIEWS[0][1]]), str(paths[str(extracted)]),
                str(paths[fixture]), 'kernel32.lib'], cwd=ROOT, capture_output=True, text=True, encoding='latin-1')
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            result = subprocess.run([str(executable)], capture_output=True, text=True, timeout=30)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertIn('Vector constructors: 20640 raw-bit, placement and overlap cases passed', result.stdout)
            print(f'{strict_count} strict checks and {partial_count} complete partial fingerprints; ' + result.stdout.strip())


if __name__ == '__main__':
    unittest.main()
