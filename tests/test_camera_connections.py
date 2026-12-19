"""Camera and shared math callers joined to their providers.

Retail facts and native checks, one section per join; a section's name is
the item suffix of its pins (tests/pins.json):
- camera_wrecker_math: Complete camera/Wrecker callers connect to existing native math providers.
- math_call: Existing camera, matrix, bike and BVH calls join exact shared providers.
- frozen_camera: The existing frozen camera uses its actual constructor, storage and cleanup.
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
from mcm2tool.pin_registry import check_pin, key as pin_key, near_miss
from mcm2tool.toolchain import sha256_file
from tools.match import compare
from tools.run_calibration import CASES
from collections import Counter
from unittest.mock import patch
from mcm2tool.resolved_match import match_object
from test_ecosystem_connections import view


# --- camera_wrecker_math: Complete camera/Wrecker callers connect to existing native math providers.
ROOT = Path(__file__).resolve().parents[1]
EXE = Path(os.environ.get('MCM2_EXE', ROOT / 'work/game/mcm2.exe'))
CROSS = '?CrossProductCall@@YA?AUVec3@@ABU1@0@Z'
NORMALIZE = '?Vec3Normalize@@YA?AUVec3@@ABU1@@Z'
CTOR = '??0Vec3@@QAE@MMM@Z'


@unittest.skipUnless(os.environ.get('VC6_ROOT') and EXE.is_file(),
                     'requires authentic VC6_ROOT and private retail EXE')
class CameraWreckerMathConnections(unittest.TestCase):
    def test_complete_callers_layout_and_provider_closure(self):
        expected = json.loads((ROOT / 'config/private_bundle_expected.json').read_text())
        self.assertEqual(sha256_file(EXE), expected['mcm2_sha256'])
        retail = PEImage(EXE)
        sources = {name: 'src/krusty2/' + name + '.cpp'
                   for name in ('FollowCam', 'wrecker', 'CrossProduct', 'Mechanics')}
        sources['layout'] = 'tests/fixtures/camera_wrecker_math_layout.cpp'
        with tempfile.TemporaryDirectory(prefix='mcm2-camera-wrecker-math-') as directory:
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

            empty_bindings = Path(directory) / 'empty.json'
            empty_bindings.write_text('{}')
            for name, symbol, va, size in (
                ('CrossProduct', CROSS, 0x515600, 91),
                ('Mechanics', NORMALIZE, 0x5087b0, 150),
                ('wrecker', CTOR, 0x404e60, 25),
            ):
                obj = objects[name]
                entry = obj.find_symbol(symbol)
                self.assertGreater(entry.section_number, 0)
                self.assertEqual(entry.extent_source, 'coff_function_aux')
                self.assertEqual(entry.function_size, size)
                bindings = ROOT / Path(sources[name]).with_suffix('.bindings.json')
                proof = compare(retail, obj, symbol, va, size,
                                bindings if bindings.exists() else empty_bindings)
                self.assertTrue(proof['strict_exact'], proof)

            def calls(name, symbol):
                obj = objects[name]
                caller = obj.find_symbol(symbol)
                return {obj.symbol_by_index[r.symbol_index].name for r in obj.relocations
                        if r.section_number == caller.section_number and r.type == 0x14
                        and caller.value <= r.virtual_address < caller.value + caller.function_size}

            self.assertIn(CROSS, calls('FollowCam',
                '?BuildOrientationBasis@FollowCamera@@UAEXPAUVector3@@0@Z'))
            self.assertTrue({CROSS, NORMALIZE, CTOR} <= calls('wrecker', '?Tick@Wrecker@@UAEHM@Z'))
            former = {'?CrossProduct@@YA?AUVector3@@ABU1@0@Z',
                      '?WreckerCrossCall@@YA?AUVector3@@ABU1@0@Z',
                      '?WreckerNormalizeCall@@YA?AUVector3@@ABU1@@Z'}
            for name in ('FollowCam', 'wrecker'):
                self.assertFalse(former & {s.name for s in objects[name].symbols})
            # Tick uses the shared constructor; only the two near misses call
            # it through the call-only Vector3Call view.
            view = '??0Vector3Call@@QAE@MMM@Z'
            self.assertNotIn(view, calls('wrecker', '?Tick@Wrecker@@UAEHM@Z'))
            self.assertIn(view, calls('wrecker', '?SprayContactParticles@Wrecker@@QAEXUVector3@@00M@Z'))

            counts = {'FollowCam': 0, 'wrecker': 0}
            for case in CASES:
                name = Path(case['source']).stem
                if name not in counts or case['source'] != sources[name]:
                    continue
                proof = compare(retail, objects[name], case['symbol'],
                                int(case['target_va'], 0), case['target_size'], ROOT / case['bindings'])
                self.assertTrue(proof['strict_exact'], proof)
                counts[name] += 1
            self.assertGreaterEqual(counts['FollowCam'], 38)
            self.assertGreaterEqual(counts['wrecker'], 28)

            # The unit's remaining near miss. Preserve its partial comparison honestly.
            for symbol, va, size in (
                ('?PushProbesOutOfBox@Wrecker@@', 0x5329e0, 1312),
            ):
                proof = compare(retail, objects['wrecker'], symbol, va, size,
                                ROOT / 'src/krusty2/wrecker.bindings.json')
                self.assertFalse(proof['strict_exact'])
                check_pin(self, pin_key('score', sources['wrecker'], va),
                          {'size': proof['candidate_size'], 'strict': proof['strict_match']['matching_positions']})


# --- math_call: Existing camera, matrix, bike and BVH calls join exact shared providers.
DOT = '?Vec3DotCall@@YAMPBUVec3@@0@Z'
SCALE = '?Vec3ScaleCall@@YAPAUVec3@@PAU1@PBU1@M@Z'
SUBTRACT = '?Vec3SubtractCall@@YAPAUVec3@@PAU1@PBU1@1@Z'
SOURCES = (
    'src/krusty2/Camera.cpp', 'src/krusty2/FollowCam.cpp',
    'src/krusty2/MatrixUtil.cpp', 'src/krusty2/wrecker.cpp',
    'src/krusty2/Bike.cpp', 'src/krusty2/BoundingBoxTree.cpp',
)
# Complete relocation-resolved candidates captured before the connections, pinned in
# tests/pins.json as resolved:SOURCE:0xVA. These protect existing partial functions;
# they are not retail-match claims.
PARTIAL = [
    ('src/krusty2/Bike.cpp', 'ApplyCollisionEvent@Bike', 4215184, 2874),
    ('src/krusty2/Bike.cpp', 'DistributeContactForce@Bike', 4219072, 1678),
    ('src/krusty2/Bike.cpp', 'SelectRiderPose@Bike', 4221664, 2396),
    ('src/krusty2/Bike.cpp', 'UpdateRiderPose@Bike', 4224064, 485),
    ('src/krusty2/Bike.cpp', 'ComputeSlideAngle@Bike', 4243456, 1015),
    ('src/krusty2/Bike.cpp', 'IntegrateSteerTorque@Bike', 4236576, 2272),
    ('src/krusty2/Bike.cpp', 'LoadBike@Bike', 4225472, 6745),
    ('src/krusty2/wrecker.cpp', '?PushProbesOutOfBox@Wrecker@@', 5450208, 1312),
    ('src/krusty2/BoundingBoxTree.cpp', '?BoxCapsuleOverlap@@', 4348160, 4314),
    ('src/krusty2/BoundingBoxTree.cpp', '?BoxTriangleQuery@@', 4352992, 2576),
    ('src/krusty2/BoundingBoxTree.cpp', '?SegmentTriangleQuery@@', 4357136, 1101),
    ('src/krusty2/BoundingBoxTree.cpp', '?TreeTreeQueryNodes@@', 4358368, 2160),
    ('src/krusty2/BoundingBoxTree.cpp', '?SegmentSegmentDistance@@', 4367936, 1471),
]


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires native VC6 and the private retail image')
class MathCallConnectionsTests(unittest.TestCase):
    def test_actual_callers_complete_providers_and_unchanged_partial_functions(self):
        retail_path = Path(os.environ['MCM2_EXE'])
        expected = json.loads((ROOT / 'config/private_bundle_expected.json').read_text())
        self.assertEqual(hashlib.sha256(retail_path.read_bytes()).hexdigest(), expected['mcm2_sha256'])
        retail = PEImage(retail_path)
        sources = (*SOURCES, 'src/krusty2/VectorCalls.cpp', 'tests/fixtures/camera_wrecker_math_layout.cpp')
        with tempfile.TemporaryDirectory(prefix='mcm2-math-call-connections-') as directory:
            objects = {}
            for source in sources:
                path = Path(directory) / (Path(source).stem + '.obj')
                result = subprocess.run([
                    sys.executable, str(ROOT / 'tools/compile.py'), str(ROOT / source),
                    '-o', str(path), '--vc6-root', os.environ['VC6_ROOT'],
                    '--profile', 'vc6_o2_mt', '--include', str(ROOT / 'src/krusty2'),
                ], cwd=ROOT, capture_output=True, text=True, encoding='latin-1',
                    env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                objects[source] = CoffObject(path)

            provider = objects['src/krusty2/VectorCalls.cpp']
            for symbol, va, size in ((DOT, 0x40ae30, 29), (SCALE, 0x5015b0, 69),
                                     (SUBTRACT, 0x421d00, 69)):
                entry = provider.find_symbol(symbol)
                self.assertGreater(entry.section_number, 0)
                self.assertEqual(entry.function_size, size)
                self.assertEqual(entry.extent_source, 'coff_function_aux')
                body, extent, relocations = provider.symbol_extent(entry)
                self.assertEqual(extent, size)
                self.assertEqual(body, retail.bytes_at_va(va, size))
                self.assertEqual(relocations, [])
            expected_imports = {
                SOURCES[0]: {DOT}, SOURCES[1]: {DOT, SCALE},
                SOURCES[2]: {DOT, SCALE}, SOURCES[3]: {SCALE},
                SOURCES[4]: {DOT, SCALE, SUBTRACT}, SOURCES[5]: {DOT},
            }
            retired = {'?Vec3Dot@@YAMPBUVector3@@0@Z',
                       '?Vec3ScaleCall@@YA?AUVector3@@ABU1@M@Z',
                       '?Vec3Scale@@YA?AUVector3@@ABU1@M@Z',
                       '?BikeVec3Dot@@YAMABUVec3@@0@Z',
                       '?Vec3Dot@@YAMABUVec3@@0@Z',
                       '?BikeVec3Sub@@YA?AUVec3@@ABU1@0@Z',
                       '?BikeVec3Scale@@YA?AUVec3@@ABU1@M@Z'}
            # wrecker.cpp's two near misses keep their by-value scale view;
            # no other function of the unit calls it.
            by_value_scale = '?Vec3ScaleCall@@YA?AUVector3@@ABU1@M@Z'
            near_misses = {'?PushProbesOutOfBox@Wrecker@@QAEXM@Z',
                           '?SprayContactParticles@Wrecker@@QAEXUVector3@@00M@Z'}
            wrecker = objects[SOURCES[3]]
            callers = set()
            for symbol in wrecker.symbols:
                if symbol.storage_class != 2 or symbol.section_number <= 0 or not symbol.function_size:
                    continue
                _, _, relocs = wrecker.symbol_extent(symbol)
                if any(wrecker.symbol_by_index[r.symbol_index].name == by_value_scale for r in relocs):
                    callers.add(symbol.name)
            self.assertEqual(callers, near_misses)
            # BoundingBoxTree.cpp's near misses (and their normalise helper) keep the
            # by-value dot view; none of the unit's exact functions calls it.
            by_value_dot = '?Vec3Dot@@YAMABUVec3@@0@Z'
            query = objects[SOURCES[5]]
            callers = set()
            for symbol in query.symbols:
                if symbol.storage_class != 2 or symbol.section_number <= 0 or not symbol.function_size:
                    continue
                _, _, relocs = query.symbol_extent(symbol)
                if any(query.symbol_by_index[r.symbol_index].name == by_value_dot for r in relocs):
                    callers.add(symbol.name)
            self.assertEqual(callers, {'?BoxCapsuleOverlap@@YAHPBUVec3@@00MMPBUMatrix4@@@Z',
                                       '?BoxTriangleQuery@@YAHPBUVec3@@0PBUQueryTriangle@@PBUMatrix4@@@Z',
                                       '?TreeTreeQueryNodes@@YAHPAUQueryTreeNode@@0H@Z',
                                       '?SegmentSegmentDistance@@YAMPBUVec3@@000@Z',
                                       '?Vec3NormalizeInline@@YA?AUVec3@@ABU1@@Z'})
            for source, wanted in expected_imports.items():
                obj = objects[source]
                imports = {symbol.name for symbol in obj.symbols
                           if symbol.storage_class == 2 and symbol.section_number == 0}
                self.assertTrue(wanted <= imports, (source, wanted - imports))
                allowed = {SOURCES[3]: {by_value_scale}, SOURCES[5]: {by_value_dot}}.get(source, set())
                self.assertFalse((retired - allowed) & imports, (source, retired & imports))
                calls = {obj.symbol_by_index[r.symbol_index].name
                         for r in obj.relocations if r.type == 0x14}
                self.assertTrue(wanted <= calls)

            # All nine new connections belong to the complete steering-torque
            # partial below. Its existing resolved fingerprint also preserves
            # the result-buffer addresses, cleanup and post-call vector copies.
            bike = objects[SOURCES[4]]
            _, _, relocs = bike.symbol_extent(bike.find_symbol('IntegrateSteerTorque@Bike'))
            calls = Counter(bike.symbol_by_index[r.symbol_index].name for r in relocs
                            if r.type == 0x14 and bike.symbol_by_index[r.symbol_index].name in (SCALE, SUBTRACT))
            self.assertEqual(calls, Counter({SUBTRACT: 5, SCALE: 4}))
            import capstone
            decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
            retail_calls = Counter(i.op_str for i in decoder.disasm(retail.bytes_at_va(0x40a520, 2272), 0x40a520)
                                   if i.mnemonic == 'call' and i.op_str in ('0x421d00', '0x5015b0'))
            self.assertEqual(retail_calls, Counter({'0x421d00': 5, '0x5015b0': 4}))

            cases = [(c['source'], c['symbol'], int(c['target_va'], 0), c['target_size'],
                      ROOT / c['bindings']) for c in CASES if c['source'] in SOURCES]
            for manifest in (ROOT / 'src/krusty2').rglob('targets.json'):
                for target in json.loads(manifest.read_text()):
                    if 'source' not in target:
                        continue
                    source = (manifest.parent / target['source']).resolve().relative_to(ROOT).as_posix()
                    if source in SOURCES:
                        cases.append((source, target['candidate_symbol_contains'],
                                      int(target['target_va'], 0), target['target_size'],
                                      manifest.parent / target['bindings']))
            partial_keys = {(source, va) for source, symbol, va, size in PARTIAL}
            strict = 0
            for source, symbol, va, size, bindings in dict.fromkeys(cases):
                if (source, va) in partial_keys:
                    continue
                result = compare(retail, objects[source], symbol, va, size, bindings)
                self.assertTrue(result['strict_exact'], (source, symbol, result))
                strict += 1
            self.assertGreaterEqual(strict, 209)

            for source, symbol, va, size in PARTIAL:
                bindings_path = (ROOT / source).with_suffix('.bindings.json')
                obj = objects[source]
                result = compare(retail, obj, symbol, va, size, bindings_path)
                bindings = {key: int(value, 0) for key, value in json.loads(bindings_path.read_text()).items()}
                # Capture the complete resolved object body, using the same
                # independently bound relocation machinery as the byte gate.
                with patch('mcm2tool.resolved_match.compare_bytes',
                           lambda original, candidate: {'digest': hashlib.sha256(candidate).hexdigest()}):
                    resolved = match_object(obj, symbol, va, b'', bindings)
                check_pin(self, pin_key('resolved', source, va), near_miss(result, resolved['digest']))


# --- frozen_camera: The existing frozen camera uses its actual constructor, storage and cleanup.
SOURCE = 'src/krusty2/VisibilityQuadTree.cpp'
FROZEN_CAMERA_CTOR = '??0PCCamera@@QAE@H@Z'
DTOR = '??1PCCamera@@UAE@XZ'
GLOBAL = '?g_frozenCamera@@3VPCCamera@@A'


def pin(rows):
    return dict(sections=len(rows), relocations=sum(len(row[3]) for row in rows),
                sha256=hashlib.sha256(json.dumps(rows).encode()).hexdigest())


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires authentic VC6 and hash-pinned private retail')
class FrozenCameraConnectionsTests(unittest.TestCase):
    def test_complete_lifecycle_crt_storage_and_preserved_callers(self):
        import capstone
        image = PEImage(Path(os.environ['MCM2_EXE']))
        self.assertEqual(hashlib.sha256(image.data).hexdigest(),
                         '31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874')
        expected = json.loads((ROOT/'tests/fixtures/frozen_camera_objects.json').read_text())
        self.assertEqual(expected['renames'], {
            '??0VisibilityCamera@@QAE@H@Z': FROZEN_CAMERA_CTOR,
            '??1VisibilityCamera@@QAE@XZ': DTOR,
            '?g_frozenCamera@@3UVisibilityCamera@@A': GLOBAL,
        })
        with tempfile.TemporaryDirectory(prefix='mcm2-frozen-camera-') as directory:
            output = Path(directory)
            objects = {}
            for name, source in (
                ('consumer', SOURCE), ('provider', 'src/krusty2/PCCamera.cpp'),
                ('layout', 'tests/fixtures/frozen_camera_layout.cpp'),
            ):
                path = output/(name+'.obj')
                run = subprocess.run([
                    sys.executable, str(ROOT/'tools/compile.py'), str(ROOT/source), '-o', str(path),
                    '--vc6-root', os.environ['VC6_ROOT'], '--profile', 'vc6_o2_mt',
                    '--include', str(ROOT/'src/krusty2'),
                ], cwd=ROOT, capture_output=True, text=True, encoding='latin1')
                self.assertEqual(run.returncode, 0, run.stdout+run.stderr)
                objects[name] = CoffObject(path)
            consumer, provider, layout = (objects[n] for n in ('consumer', 'provider', 'layout'))
            rows, filenames = view(consumer, normalize_paths=(ROOT,))
            self.assertEqual([name for _, name in filenames], [SOURCE])
            check_pin(self, 'frozen_camera:' + SOURCE, pin(rows))
            indexed = {row[0]: row for row in rows}
            added = ('named', ((DTOR, 0),))
            destructor = indexed[added]
            section = consumer.section(consumer.find_symbol(DTOR).section_number)
            self.assertEqual((section.name, section.raw_size), ('.text', 16))
            self.assertEqual(destructor[2], 'e900000000'+'90'*11)
            self.assertEqual(destructor[3], [(1, 20, ('external', '??1Camera@@UAE@XZ', 0, 0))])
            cleanup = ('named', (('_$E5', 0),))
            old_cleanup = indexed[cleanup]
            self.assertEqual(len(old_cleanup[3]), 2)
            self.assertEqual(old_cleanup[3][1], (6, 20, ('defined', added, 0)))
            # Reverse only the independently verified definition resolution. No
            # bytes, addends or other target identities are omitted from the pin.
            indexed[cleanup] = old_cleanup[:3] + ([old_cleanup[3][0],
                (6, 20, ('external', DTOR, 0, 0))],)
            del indexed[added]
            original = sorted(indexed.values(), key=lambda row: repr(row[0]))
            check_pin(self, 'frozen_camera:' + SOURCE + '#before_joined', pin(original))
            bindings = ROOT/Path(SOURCE).with_suffix('.bindings.json')
            manifest = ROOT/'src/krusty2/targets.json'
            targets = json.loads(manifest.read_text())
            selected = [target for target in targets if (manifest.parent/target['source']).resolve() == ROOT/SOURCE]
            check_pin(self, 'case_count:tests/test_camera_connections.py:frozen_camera#selected', len(selected))
            strict = 0
            for target in selected:
                result = compare(image, consumer, target['candidate_symbol_contains'],
                                 int(target['target_va'], 0), target['target_size'], bindings)
                self.assertTrue(result['strict_exact'], result)
                strict += 1
            self.assertTrue(compare(image, consumer, DTOR, 0x4624d0, 5, bindings)['strict_exact'])
            strict += 1
            for symbol, va, size in ((FROZEN_CAMERA_CTOR, 0x4bed80, 25), (DTOR, 0x4624d0, 5)):
                result = compare(image, provider, symbol, va, size, ROOT/'src/krusty2/Camera.bindings.json')
                self.assertTrue(result['strict_exact'], result)
                strict += 1
            for obj in (consumer, provider):
                data, size, rels = obj.symbol_extent(obj.find_symbol(DTOR))
                self.assertEqual((data, size), (b'\xe9\0\0\0\0', 5))
                self.assertEqual([(r.virtual_address, r.type, obj.symbol_by_index[r.symbol_index].name)
                                  for r in rels], [(1, 20, '??1Camera@@UAE@XZ')])
            imported = {s.name for s in consumer.symbols if s.storage_class == 2 and s.section_number == 0}
            self.assertIn(FROZEN_CAMERA_CTOR, imported)
            self.assertNotIn(DTOR, imported)
            self.assertFalse(set(expected['renames']) & imported)
            glob = consumer.find_symbol(GLOBAL)
            bss = consumer.section(glob.section_number)
            # The unit also defines the clipper's empty target object and the 16-vertex
            # debug box strip (0x208 bytes) that the Group1_Globals bring-up held.
            # TestBox's s_boxCorners (8 x 0x20 bytes) joined the unit's .bss ahead of the camera,
            # and so did the query time and the two debug toggles (VisibilityControlState.cpp's).
            self.assertEqual((glob.value, bss.name, bss.raw_size, bss.raw_ptr), (856, '.bss', 1420, 0))
            self.assertTrue(bss.characteristics & 0x80000000)
            self.assertLessEqual(glob.value+0x220, bss.raw_size)
            crt = next(s for s in consumer.sections if s.name == '.CRT$XCU')
            self.assertEqual((crt.raw_size, crt.reloc_count), (32, 8))
            crtrels = [r for r in consumer.relocations if r.section_number == crt.index]
            self.assertEqual([(r.virtual_address, r.type, consumer.symbol_by_index[r.symbol_index].name)
                              for r in crtrels], [(n*4, 6, name) for n, name in enumerate(
                                  ('_$E2', '_$E7', '_$E10', '_$E13', '_$E16', '_$E19', '_$E22', '_$E25'))])
            self.assertEqual(consumer.data[crt.raw_ptr:crt.raw_ptr+32], bytes(32))
            for symbol, expected_bytes in (
                ('?FrozenCameraPrimary@@', b'\x8b\x44\x24\x04\xc3'),
                ('?FrozenCameraLayout@@', b'\xb8\x04\x00\x00\x00\xc3'),
            ):
                data, size, rels = layout.symbol_extent(layout.find_symbol(symbol))
                self.assertEqual(data, expected_bytes)
                self.assertFalse(rels)
        word = lambda va: struct.unpack('<I', image.bytes_at_va(va, 4))[0]
        self.assertEqual(word(0x566558), 0x52d2e0)
        self.assertEqual(struct.unpack('<5I', image.bytes_at_va(0x55e190, 20)),
                         (0, 0, 0, 0x566b48, 0x55e180))
        self.assertEqual(image.bytes_at_va(0x566b50, 16).split(b'\0')[0], b'.?AVPCCamera@@')
        self.assertEqual(word(0x555da0), 0x55e190)
        self.assertEqual(word(0x55e188), 4)
        array = word(0x55e18c)
        for index, name in enumerate(('PCCamera', 'Camera', 'GameObject', 'BaseObject')):
            descriptor = word(array+4*index)
            td, count, mdisp, pdisp, vdisp, attributes = struct.unpack('<IIiiiI', image.bytes_at_va(descriptor, 24))
            self.assertEqual((mdisp, pdisp, vdisp, attributes), (0, -1, 0, 0))
            self.assertEqual(image.bytes_at_va(td+8, 40).split(b'\0')[0], ('.?AV'+name+'@@').encode())
        section = image.section_for_rva(0x68a968-image.image_base)
        offset = 0x68a968-image.image_base-section.virtual_address
        self.assertGreaterEqual(offset, section.raw_size)
        self.assertLessEqual(offset+0x220, section.virtual_size)
        self.assertTrue(section.characteristics & 0x80000000)
        # Exhaustive explicit base-address references, not a claim about indirect accesses.
        sites, start = [], 0
        while (found := image.data.find(struct.pack('<I', 0x68a968), start)) >= 0:
            sites.append(image.offset_to_va(found))
            start = found+1
        self.assertEqual(sites, [0x52d2f3, 0x52d311, 0x52ef2d, 0x52ef65])
        decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        instructions = {}
        for va, size in ((0x4bed80, 25), (0x4624d0, 5), (0x52d2e0, 10), (0x52d2f0, 13),
                         (0x52d300, 12), (0x52d310, 10), (0x52eec0, 135), (0x52ef50, 252)):
            decoded = list(decoder.disasm(image.bytes_at_va(va, size), va))
            self.assertEqual(sum(i.size for i in decoded), size)
            instructions.update({i.address: (i.mnemonic, i.op_str) for i in decoded})
        for va, expected_ins in {
            0x4bed88: ('call', '0x42e340'), 0x4bed8d: ('mov', 'dword ptr [esi], 0x555da4'),
            0x4bed96: ('ret', '4'), 0x4624d0: ('jmp', '0x42f020'),
            0x52d2e0: ('call', '0x52d2f0'), 0x52d2e5: ('jmp', '0x52d300'),
            0x52d2f0: ('push', '1'), 0x52d2f2: ('mov', 'ecx, 0x68a968'),
            0x52d2f7: ('call', '0x4bed80'), 0x52d300: ('push', '0x52d310'),
            0x52d305: ('call', '0x535430'), 0x52d310: ('mov', 'ecx, 0x68a968'),
            0x52d315: ('jmp', '0x4624d0'), 0x52ef27: ('mov', 'ecx, 0x88'),
            0x52ef2c: ('mov', 'edi, 0x68a968'),
            0x52ef34: ('rep movsd', 'dword ptr es:[edi], dword ptr [esi]'),
            0x52ef64: ('mov', 'eax, 0x68a968'),
        }.items():
            self.assertEqual(instructions[va], expected_ins)
        check_pin(self, 'case_count:tests/test_camera_connections.py:frozen_camera', strict)
        print(f'Frozen camera: {strict} strict checks; 89 old sections/395 relocations; '
              'one exact implicit destructor; actual CRT/storage/primary-layout proof')


if __name__ == '__main__':
    unittest.main()
