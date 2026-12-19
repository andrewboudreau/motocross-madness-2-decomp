"""Collision queries, shapes and scene traversal joined to their providers.

Retail facts and native checks, one section per join; a section's name is
the item suffix of its pins (tests/pins.json):
- bvh_vector: Complete BVH objects and native point-leaf calls use actual vector providers.
- collision_builder: Complete collision shape callers use the supplied matrix and BVH providers.
- collision: Check that scene collision calls import the supplied production methods.
- collision_point_scene: Contact vectors and primary scene receivers use existing source providers.
- collision_query: Complete collision callers connect to supplied query bodies without ABI drift.
- collision_query_state: Scene matrices and segment hits use the existing canonical query state.
- collision_scene: Collision ownership and scene traversal use existing complete providers.
- constraint_scene: Constraint scene calls preserve whole callers and use actual node providers.
- clipper_global: Six clipper declarations share one pointer; only VisibilityQuadTree.cpp defines it.
"""
from __future__ import annotations
import hashlib
import json
import os
import re
import subprocess
import sys
import tempfile
import unittest
import struct
from collections import Counter
from pathlib import Path
from mcm2tool.coff import CoffObject
from mcm2tool.pe import PEImage
from mcm2tool.pin_registry import check_pin, key as pin_key, near_miss
from mcm2tool.toolchain import find_child_ci, find_vc6_bin, infer_vc98_root
from tools.match import compare
from unittest.mock import patch
from mcm2tool.resolved_match import match_object
from tools.run_calibration import CASES
from mcm2tool.rtti import parse_rtti
from object_views import function_text as constraint_scene_function_text


# --- bvh_vector: Complete BVH objects and native point-leaf calls use actual vector providers.
ROOT = Path(__file__).resolve().parents[1]
QUERY = 'src/krusty2/BoundingBoxTree.cpp'
VECTOR = 'src/krusty2/VectorCalls.cpp'
LEFT = 'src/krusty2/VectorScaleLeft.cpp'
COLLISION = 'src/krusty2/CollisionObject.cpp'
FAST = 'src/krusty2/FastMath.cpp'
FIXTURE = 'tests/fixtures/bvh_vector_compare.cpp'
RENAMES = {
    '?Vec3Add@@YA?AUVec3@@ABU1@0@Z': '?Vec3AddCall@@YAPAUVec3@@PAU1@PBU1@1@Z',
    '?Vec3Sub@@YA?AUVec3@@ABU1@0@Z': '?Vec3SubtractCall@@YAPAUVec3@@PAU1@PBU1@1@Z',
    '?Vec3Scale@@YA?AUVec3@@ABU1@M@Z': '?Vec3ScaleCall@@YAPAUVec3@@PAU1@PBU1@M@Z',
    '?Vec3Length@@YAMABUVec3@@@Z': '?CollisionLength@@YAMPBUCollisionVec3@@@Z',
}


def definition(text, name):
    match = re.search(r'^[^\n;{}]*\b' + re.escape(name) + r'\([^;{}]*\)\s*\{', text, re.M)
    assert match, name
    depth, end = 1, match.end()
    while depth:
        depth += (text[end] == '{') - (text[end] == '}')
        end += 1
    return text[match.start():end]


def object_fingerprint(obj, renames=None):
    renames = renames or {}
    sections = [s for s in obj.sections if not s.name.startswith('.debug')]
    keys = {s.index: tuple(sorted(t.name for t in obj.symbols
                                  if t.section_number == s.index and t.storage_class == 2))
            or ('section', n, s.name) for n, s in enumerate(sections)}
    def target(symbol):
        if symbol.section_number > 0:
            return (keys[symbol.section_number], symbol.value)
        return ('external', renames.get(symbol.name, symbol.name), symbol.value, symbol.section_number)
    rows = []
    for section in sections:
        data = (obj.data[section.raw_ptr:section.raw_ptr + section.raw_size]
                if section.raw_ptr else bytes(section.raw_size))
        relocations = [(r.virtual_address, r.type, target(obj.symbol_by_index[r.symbol_index]))
                       for r in obj.relocations if r.section_number == section.index]
        rows.append((keys[section.index], section.name, section.characteristics, data.hex(), relocations))
    return {'sections': len(rows), 'relocations': sum(len(row[4]) for row in rows),
            'sha256': hashlib.sha256(json.dumps(rows).encode()).hexdigest()}


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires native VC6 and private retail image')
class BvhVectorConnectionsTests(unittest.TestCase):
    def test_complete_objects_providers_and_point_leaf_integration(self):
        import capstone
        image = Path(os.environ['MCM2_EXE']).resolve()
        self.assertEqual(hashlib.sha256(image.read_bytes()).hexdigest(),
                         '31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874')
        retail = PEImage(image)
        decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        decoder.detail = True
        with tempfile.TemporaryDirectory(prefix='mcm2-bvh-vectors-') as directory:
            output = Path(directory)
            query_text = (ROOT/QUERY).read_text()
            extracted = {
                'capsule': '#include "BoundingBoxTreeQuery.h"\n#include "CollisionPoint.h"\nstatic Vec3* s_vertices;\n' +
                    definition(query_text, 'Vec3Call::Vec3Call') + '\n' + definition(query_text, 'CapsuleTreeQuery'),
                'length': '#include "CollisionPoint.h"\n' +
                    definition((ROOT/COLLISION).read_text(), 'CollisionLength'),
            }
            paths, objects = {}, {}
            jobs = [(source, ROOT/source, []) for source in (QUERY, VECTOR, LEFT, COLLISION, FAST)]
            for key, text in extracted.items():
                path = output/(key+'.cpp')
                path.write_text(text+'\n')
                jobs.append((key, path, []))
            for index, (key, source, extra) in enumerate(jobs):
                obj = output/('unit%d.obj'%index)
                result = subprocess.run([sys.executable, str(ROOT/'tools/compile.py'), str(source), '-o', str(obj),
                    '--vc6-root', os.environ['VC6_ROOT'], '--profile', 'vc6_o2_mt',
                    '--include', str(ROOT/'src/krusty2'), *extra], cwd=ROOT, capture_output=True,
                    text=True, encoding='latin1', env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout+result.stderr)
                paths[key], objects[key] = obj, CoffObject(obj)
            check_pin(self, 'bvh_vector:' + QUERY, object_fingerprint(objects[QUERY]))
            imports = {s.name for s in objects[QUERY].symbols if s.section_number == 0}
            self.assertTrue(set(RENAMES.values()) <= imports)
            # Only the near miss SegmentSegmentDistance 0x0042a640 keeps its by-value call
            # views (link_aliases join them to the same providers); no other body uses them.
            functions = [s for s in objects[QUERY].symbols if s.section_number > 0 and s.type == 0x20]
            users = set()
            for r in objects[QUERY].relocations:
                if objects[QUERY].symbol_by_index[r.symbol_index].name in RENAMES:
                    users.add(max((f for f in functions if f.section_number == r.section_number
                                   and f.value <= r.virtual_address), key=lambda f: f.value).name)
            self.assertEqual(users, {'?SegmentSegmentDistance@@YAMPBUVec3@@000@Z'})
            strict = 0
            targets = []
            for base in ('src/krusty2', 'samples/physics/bvh'):
                manifest = ROOT/base/'targets.json'
                for target in json.loads(manifest.read_text()):
                    if not target.get('source') or not target.get('bindings'):
                        continue
                    source = (manifest.parent/target['source']).resolve().relative_to(ROOT).as_posix()
                    if source == QUERY and target.get('expect') == 'exact':
                        targets.append((source, target['candidate_symbol_contains'], int(target['target_va'], 0),
                                        target['target_size'], manifest.parent/target['bindings']))
            providers = [(VECTOR, '?Vec3AddCall@@', 0x421cb0, 69),
                         (VECTOR, '?Vec3SubtractCall@@', 0x421d00, 69),
                         (VECTOR, '?Vec3ScaleCall@@', 0x5015b0, 69),
                         (VECTOR, '?Vec3DotCall@@', 0x40ae30, 29),
                         (LEFT, '?Vec3ScaleLeft@@', 0x428090, 69),
                         (COLLISION, '?CollisionLength@@', 0x435ec0, 74),
                         (FAST, '?FastSqrt@@', 0x460b50, 85),
                         (FAST, '?InitFastSqrtTable@@', 0x460ae0, 97)]
            targets += [(source, symbol, va, size, (ROOT/source).with_suffix('.bindings.json'))
                        for source, symbol, va, size in providers]
            targets += [('capsule', '?CapsuleTreeQuery@@', 0x4298c0, 1436, (ROOT/QUERY).with_suffix('.bindings.json')),
                        ('capsule', '??0Vec3Call@@', 0x404e60, 25, (ROOT/QUERY).with_suffix('.bindings.json')),
                        ('length', '?CollisionLength@@', 0x435ec0, 74, (ROOT/COLLISION).with_suffix('.bindings.json'))]
            for source, symbol, va, size, bindings in dict.fromkeys(targets):
                result = compare(retail, objects[source], symbol, va, size, bindings)
                self.assertTrue(result['strict_exact'], (source, symbol, result))
                self.assertEqual(result['candidate_size'], size)
                strict += 1
            caller = objects[QUERY]
            entry = caller.find_symbol('?CapsuleTreeQuery@@')
            _, _, relocations = caller.symbol_extent(entry)
            names = Counter(caller.symbol_by_index[r.symbol_index].name for r in relocations if r.type==20)
            wanted = dict(zip(RENAMES.values(), (2, 8, 1, 1)))
            self.assertEqual({name: names[name] for name in wanted}, wanted)
            addresses = (0x421cb0, 0x421d00, 0x5015b0, 0x435ec0)
            instructions = list(decoder.disasm(retail.bytes_at_va(0x4298c0, 1436), 0x4298c0))
            self.assertEqual(sum(i.size for i in instructions), 1436)
            direct = Counter(i.operands[0].imm for i in instructions if i.mnemonic=='call' and
                             i.operands[0].type==capstone.x86.X86_OP_IMM)
            self.assertEqual({va: direct[va] for va in addresses}, dict(zip(addresses,(2,8,1,1))))
            # Only reference dependency calls are redirected. The full 1436-byte
            # caller and the actual candidate/extracted objects remain unchanged.
            patch_targets = {0x421cb0:'Vec3AddCall', 0x421d00:'Vec3SubtractCall', 0x5015b0:'Vec3ScaleCall',
                             0x435ec0:'CollisionLength', 0x40ae30:'Vec3DotCall', 0x428090:'Vec3ScaleLeft'}
            patches = ['static void InstallPatches() {']
            for instruction in instructions:
                if instruction.mnemonic=='call' and instruction.operands[0].type==capstone.x86.X86_OP_IMM:
                    va=instruction.operands[0].imm
                    if va in patch_targets:
                        name=patch_targets[va]
                        address='(float (__cdecl*)(const Vec3*,const Vec3*))Vec3DotCall' if va==0x40ae30 else name
                        patches.append('    PatchCall(0x%x, 0x%x, (void*)%s);'%(instruction.address,va,address))
            patches.append('}')
            (output/'bvh_vector_patches.h').write_text('\n'.join(patches)+'\n')
            fixture = output/'fixture.obj'
            result = subprocess.run([sys.executable, str(ROOT/'tools/compile.py'), str(ROOT/FIXTURE), '-o', str(fixture),
                '--vc6-root', os.environ['VC6_ROOT'], '--profile', 'vc6_o2_mt', '--include', str(ROOT/'src/krusty2'),
                '--include', str(output)], cwd=ROOT, capture_output=True, text=True, encoding='latin1',
                env={**os.environ, 'PYTHONPATH': str(ROOT)})
            self.assertEqual(result.returncode, 0, result.stdout+result.stderr)
            compiler=Path(os.environ['VC6_ROOT'])
            executable=output/'bvh.exe'
            result=subprocess.run([str(find_child_ci(find_vc6_bin(compiler),'link.exe')), '/nologo',
                '/subsystem:console', '/base:0x100000', '/fixed', '/opt:ref', '/out:'+str(executable),
                '/libpath:'+str(find_child_ci(infer_vc98_root(compiler),'lib')),
                *(str(paths[key]) for key in ('capsule','length',VECTOR,LEFT,FAST)), str(fixture), 'kernel32.lib'],
                cwd=ROOT, capture_output=True, text=True, encoding='latin1')
            self.assertEqual(result.returncode, 0, result.stdout+result.stderr)
            result=subprocess.run([str(executable),str(image)], capture_output=True, text=True, timeout=60)
            self.assertEqual(result.returncode, 0, result.stdout+result.stderr)
            self.assertEqual(result.stdout.strip(), 'BVH vectors: 36866 point-leaf and boundary cases passed')
            print('%d strict checks; two complete objects; twelve converted calls; %s'%(strict,result.stdout.strip()))


# --- collision_builder: Complete collision shape callers use the supplied matrix and BVH providers.
TREE = 'src/krusty2/BoundingBoxTreeBuild.cpp'
MATRIX = 'src/krusty2/MatrixUtil.cpp'
MODEL = 'src/krusty2/D3DIMSoulTree.cpp'
SCENE = 'src/krusty2/soultree.cpp'
PROVIDERS = (
    (MATRIX, '?IdentityMatrix@@YA?AUMatrix4@@XZ', 0x4a1410, 71),
    (TREE, '?BuildModelTriangleTree@@YAXPAUBoxTreeNode@@PAUMatrix4@@PAVTreeModelSource@@PAPAUTreeVec3@@PAVSoultreeObject@@H@Z', 0x42c8c0, 928),
    (TREE, '?BuildTriangleMeshTree@@YAXPAUBoxTreeNode@@PAUMatrix4@@PAUTreeVec3@@PBHHHH@Z', 0x42cc60, 831),
    (TREE, '?BuildModelPointTree@@YAXPAUBoxTreeNode@@PAUMatrix4@@PAVTreeModelSource@@PAVSoultreeObject@@@Z', 0x42d390, 1608),
    (TREE, '?BuildModelBoxTree@@YAXPAUBoxTreeNode@@PBUMatrix4@@PAUTreeVec3@@H@Z', 0x42dc90, 501),
    (MODEL, '?TransformVertexGroups@D3DIMSoultreeObject@@QAEXH@Z', 0x440d40, 486),
    (SCENE, '?GetMatrixIn@SoultreeObject@@QAEXPAV1@PAUMatrix4@@@Z', 0x4fca80, 494),
)
CALLERS = (
    ('SetModelShape@CollisionObject', 0x4324b0, 615, (0, 1, 3)),
    ('SetHullShape@CollisionObject', 0x432720, 214, (0, 1, 3)),
    ('SetTriangleMeshHullShape@CollisionObject', 0x4328b0, 231, (0, 2)),
    ('SetMeshShape@CollisionObject', 0x432ab0, 122, (4,)),
    ('ReadShape@CollisionObject', 0x439e10, 178, (0,)),
    ('ReadModelShape@CollisionObject', 0x43a050, 387, (0,)),
)


@unittest.skipUnless(os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires authentic VC6 and the private retail image')
class CollisionBuilderConnectionsTests(unittest.TestCase):
    def test_complete_shape_callers_and_tree_provider_boundaries(self):
        import capstone
        image = Path(os.environ['MCM2_EXE']).resolve()
        self.assertEqual(hashlib.sha256(image.read_bytes()).hexdigest(),
                         '31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874')
        retail = PEImage(image)
        decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        decoder.detail = True
        # ModelSource observes the primary scene pointer. The model's separate
        # GameObject base is +0xc and must not be introduced at this boundary.
        locator, = struct.unpack('<I', retail.bytes_at_va(0x5513ec - 4, 4))
        _, offset, _, descriptor, hierarchy = struct.unpack('<5I', retail.bytes_at_va(locator, 20))
        self.assertEqual(offset, 0)
        self.assertEqual(retail.bytes_at_va(descriptor + 8, 48).split(b'\0')[0], b'.?AVD3DIMSoultreeObject@@')
        _, _, count, array = struct.unpack('<4I', retail.bytes_at_va(hierarchy, 16))
        bases = {}
        for pointer in struct.unpack('<' + 'I' * count, retail.bytes_at_va(array, count * 4)):
            descriptor, _, mdisp, pdisp, vdisp, _ = struct.unpack('<2I3iI', retail.bytes_at_va(pointer, 24))
            bases[retail.bytes_at_va(descriptor + 8, 48).split(b'\0')[0]] = (mdisp, pdisp, vdisp)
        self.assertEqual(bases[b'.?AVSoultreeObject@@'], (0, -1, 0))
        self.assertEqual(bases[b'.?AVGameObject@@'], (12, -1, 0))
        with tempfile.TemporaryDirectory(prefix='mcm2-collision-builders-') as directory:
            objects = {}
            jobs = [(source, []) for source in (COLLISION, TREE, MATRIX, MODEL, SCENE)]
            fixture = 'tests/fixtures/collision_builder_layout.cpp'
            jobs += [(fixture, []), (fixture, ['--extra', '/DPHYSICS_VIEW'])]
            for index, (source, extra) in enumerate(jobs):
                path = Path(directory) / ('unit%d.obj' % index)
                result = subprocess.run([sys.executable, str(ROOT / 'tools/compile.py'), str(ROOT / source),
                    '-o', str(path), '--vc6-root', os.environ['VC6_ROOT'], '--profile', 'vc6_o2_mt',
                    '--include', str(ROOT / 'src/krusty2'), *extra], cwd=ROOT, capture_output=True,
                    text=True, encoding='latin-1', env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                objects[source] = CoffObject(path)
            for source, symbol, va, size in PROVIDERS:
                obj = objects[source]
                entry = obj.find_symbol(symbol)
                self.assertEqual((entry.function_size, entry.extent_source), (size, 'coff_function_aux'))
                self.assertTrue(compare(retail, obj, symbol, va, size,
                                        (ROOT / source).with_suffix('.bindings.json'))['strict_exact'], symbol)
            obj = objects[COLLISION]
            all_calls = Counter()
            for symbol, va, size, provider_indices in CALLERS:
                entry = obj.find_symbol(symbol)
                self.assertEqual((entry.function_size, entry.extent_source), (size, 'coff_function_aux'))
                self.assertTrue(compare(retail, obj, symbol, va, size,
                                        (ROOT / COLLISION).with_suffix('.bindings.json'))['strict_exact'], symbol)
                _, _, relocations = obj.symbol_extent(entry)
                calls = Counter(obj.symbol_by_index[r.symbol_index].name for r in relocations if r.type == 0x14)
                code = list(decoder.disasm(retail.bytes_at_va(va, size), va))
                self.assertEqual(sum(i.size for i in code), size)
                retail_calls = Counter(i.operands[0].imm for i in code if i.mnemonic == 'call'
                                       and i.operands[0].type == capstone.x86.X86_OP_IMM)
                for index in provider_indices:
                    _, target, address, _ = PROVIDERS[index]
                    self.assertEqual(calls[target], 1)
                    self.assertEqual(retail_calls[address], 1)
                    all_calls[target] += 1
            self.assertEqual(sum(all_calls.values()), 11)
            imports = {s.name for s in obj.symbols if s.section_number == 0}
            retired = ('?GetIdentityMatrix@@', '?BuildPointTree@@', '?BuildModelTriangleTree@@YAXPAX',
                       '?BuildTriangleMeshTree@@YAXPAX', '?BuildModelBoxTree@@YAXPAX')
            self.assertFalse(any(name.startswith(retired) for name in imports))
            tree = objects[TREE]
            _, _, relocations = tree.symbol_extent(tree.find_symbol(PROVIDERS[3][1]))
            calls = Counter(tree.symbol_by_index[r.symbol_index].name for r in relocations if r.type == 0x14)
            self.assertEqual(calls[PROVIDERS[5][1]], 1)
            self.assertEqual(calls[PROVIDERS[6][1]], 2)
            code = list(decoder.disasm(retail.bytes_at_va(0x42d390, 1608), 0x42d390))
            retail_calls = Counter(i.operands[0].imm for i in code if i.mnemonic == 'call'
                                   and i.operands[0].type == capstone.x86.X86_OP_IMM)
            self.assertEqual(retail_calls[0x440d40], 1)
            self.assertEqual(retail_calls[0x4fca80], 2)
            # GatherModelTriangles is BoundingBoxTreeBuild.cpp's one near miss.
            partial = objects[TREE]
            entry = partial.find_symbol('?GatherModelTriangles@@')
            self.assertEqual(entry.extent_source, 'coff_function_aux')
            result = compare(retail, partial, entry.name, 0x42c260, 1627,
                             (ROOT / TREE).with_suffix('.bindings.json'))
            self.assertFalse(result['strict_exact'])
            check_pin(self, pin_key('score', TREE, 0x42c260),
                      {'size': entry.function_size, 'strict': result['strict_match']['matching_positions']})


# --- collision: Check that scene collision calls import the supplied production methods.
@unittest.skipUnless(os.environ.get('VC6_ROOT'), 'requires VC6_ROOT')
class CollisionConnectionTests(unittest.TestCase):
    def test_arcade_and_picker_import_existing_collision_bodies(self):
        sources = {
            'collision': 'src/krusty2/CollisionObject.cpp',
            'arcade': 'src/krusty2/ArcadeObject.cpp',
            'picker': 'src/krusty2/ObjectPicker.cpp',
        }
        with tempfile.TemporaryDirectory(prefix='mcm2-collision-') as directory:
            objects = {}
            for name, source in sources.items():
                obj = Path(directory) / (name + '.obj')
                result = subprocess.run([
                    sys.executable, str(ROOT / 'tools/compile.py'),
                    str(ROOT / source), '-o', str(obj),
                    '--vc6-root', os.environ['VC6_ROOT'], '--profile', 'vc6_o2_mt',
                    '--include', str(ROOT / 'src/krusty2'),
                ], cwd=ROOT, capture_output=True, text=True, encoding='latin-1',
                    env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                objects[name] = CoffObject(obj)

            configure = '?Configure@CollisionObject@@QAEXPAVRenderTarget@@HHH@Z'
            expected = {
                configure,
                '?LoadShape@CollisionObject@@QAEXPAXPBD@Z',
                '?SetHullShape@CollisionObject@@QAEXPAXHHHH@Z',
                '?SetOwner@CollisionObject@@QAEXPAXH@Z',
            }
            supplied = {s.name for s in objects['collision'].symbols
                        if s.storage_class == 2 and s.section_number > 0}
            self.assertTrue(expected <= supplied)

            def imports(obj):
                return {obj.symbol_by_index[r.symbol_index].name
                        for r in obj.relocations
                        if obj.symbol_by_index[r.symbol_index].section_number == 0}

            self.assertTrue(expected <= imports(objects['arcade']))
            self.assertIn(configure, imports(objects['picker']))
            self.assertNotIn('?Configure@CollisionObject@@QAEXHHHH@Z', supplied)


# --- collision_point_scene: Contact vectors and primary scene receivers use existing source providers.
POINT = 'src/krusty2/CollisionPoint.cpp'
NODE = 'src/krusty2/soultree.cpp'
PART = 'src/krusty2/Mechanism.cpp'
DOT = '?Vec3DotCall@@YAMPBUVec3@@0@Z'
WORLD = '?LocalToWorldPoint@SoultreeObject@@QAE?AUVec3@@ABU2@@Z'
OLD_WORLD = '?LocalToWorldPoint@CollisionContactOwner@@QAEPAUCollisionVec3@@PAU2@PBU2@@Z'


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires authentic native VC6 and the private retail image')
class CollisionPointSceneConnectionsTests(unittest.TestCase):
    def test_source_providers_receivers_sret_and_native_contacts(self):
        import capstone
        retail_path = Path(os.environ['MCM2_EXE']).resolve()
        self.assertEqual(hashlib.sha256(retail_path.read_bytes()).hexdigest(),
                         '31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874')
        retail = PEImage(retail_path)
        decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        decoder.detail = True
        def instructions(va, size):
            result = list(decoder.disasm(retail.bytes_at_va(va, size), va))
            self.assertEqual(sum(i.size for i in result), size)
            return result
        # The receiver is the primary SoultreeObject, not its +12 GameObject.
        col, = struct.unpack('<I', retail.bytes_at_va(0x557c18 - 4, 4))
        _, offset, _, td, hierarchy = struct.unpack('<5I', retail.bytes_at_va(col, 20))
        self.assertEqual(offset, 0)
        self.assertEqual(retail.bytes_at_va(td + 8, 40).split(b'\0')[0], b'.?AVSoultreeObject@@')
        _, _, count, array = struct.unpack('<4I', retail.bytes_at_va(hierarchy, 16))
        bases = {}
        for pointer in struct.unpack('<' + 'I' * count, retail.bytes_at_va(array, count * 4)):
            td, _, mdisp, pdisp, vdisp, _ = struct.unpack('<2I3iI', retail.bytes_at_va(pointer, 24))
            bases[retail.bytes_at_va(td + 8, 48).split(b'\0')[0]] = (mdisp, pdisp, vdisp)
        self.assertEqual(bases[b'.?AVSoultreeObject@@'], (0, -1, 0))
        self.assertEqual(bases[b'.?AVGameObject@@'], (12, -1, 0))
        # Producer chain: constructor stores FindByName's returned pointer at
        # MovingPart+0x40. Bike passes that address twice, its model+0x3bc once.
        part = {i.address: i for i in instructions(0x4a23a0, 48)}
        self.assertEqual((part[0x4a23ac].mnemonic, part[0x4a23ac].op_str), ('call', '0x4fdae0'))
        self.assertEqual((part[0x4a23b4].mnemonic, part[0x4a23b4].op_str),
                         ('mov', 'dword ptr [esi + 0x40], eax'))
        bike = {i.address: i for i in instructions(0x4079c0, 6745)}
        for call in (0x4089c2, 0x4089fb, 0x408a38):
            self.assertEqual((bike[call].mnemonic, bike[call].op_str), ('call', '0x43a330'))
        for address, operands in ((0x4089a1, 'ecx, dword ptr [eax + 0x40]'),
                                  (0x4089e0, 'ecx, dword ptr [eax + 0x40]'),
                                  (0x408a0f, 'eax, dword ptr [ebp + 0x3bc]')):
            self.assertEqual((bike[address].mnemonic, bike[address].op_str), ('mov', operands))
        for address, register in ((0x4089b8, 'ecx'), (0x4089f1, 'ecx'), (0x408a2e, 'eax')):
            self.assertEqual((bike[address].mnemonic, bike[address].op_str), ('push', register))
        add = {i.address: i for i in instructions(0x43a330, 565)}
        self.assertEqual((add[0x43a548].mnemonic, add[0x43a548].op_str),
                         ('mov', 'ecx, dword ptr [esp + 0x18]'))
        self.assertEqual((add[0x43a550].mnemonic, add[0x43a550].op_str),
                         ('mov', 'dword ptr [eax + 4], ecx'))
        # Provider reads the point and hidden output from its two stack args,
        # preserves receiver in ESI, returns the output pointer, and pops 8.
        world = {i.address: i for i in instructions(0x4fd660, 168)}
        for address, mnemonic, operands in ((0x4fd664, 'mov', 'esi, ecx'),
            (0x4fd666, 'call', '0x4fb4f0'), (0x4fd66b, 'mov', 'eax, dword ptr [esp + 0x18]'),
            (0x4fd6df, 'mov', 'eax, dword ptr [esp + 0x14]'), (0x4fd705, 'ret', '8')):
            self.assertEqual((world[address].mnemonic, world[address].op_str), (mnemonic, operands))
        with tempfile.TemporaryDirectory(prefix='mcm2-contact-scene-') as directory:
            output = Path(directory)
            scene_source = output / 'scene_helpers.cpp'
            text = (ROOT / NODE).read_text()
            # Unchanged source extraction for a small native executable. Both
            # complete emitted methods must also match the full production TU
            # and retail; the inline matrix product is not a scripted callback.
            scene_source.write_text('#include "Vec3.h"\n#include "' +
                (ROOT / 'src/krusty2/Matrix4.h').as_posix() +
                '"\n#include "SoultreeObject.h"\n' +
                '\n'.join(definition(text, n) for n in
                          ('MatrixProduct', 'SoultreeObject::UpdateWorldMatrix', 'SoultreeObject::LocalToWorldPoint')) + '\n')
            fixture = 'tests/fixtures/collision_point_scene.cpp'
            objects, paths = {}, {}
            for index, source in enumerate((POINT, NODE, VECTOR, PART, str(scene_source), fixture)):
                path = output / ('unit%d.obj' % index)
                command = [sys.executable, str(ROOT / 'tools/compile.py'), str(ROOT / source), '-o', str(path),
                           '--vc6-root', os.environ['VC6_ROOT'], '--profile', 'vc6_o2_mt',
                           '--include', str(ROOT / 'src/krusty2')]
                if source == fixture:
                    command += ['--extra', '/Od']
                result = subprocess.run(command, cwd=ROOT, capture_output=True, text=True, encoding='latin1',
                                        env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                objects[source], paths[source] = CoffObject(path), path
            strict_count = 0
            manifest = ROOT / 'src/krusty2/targets.json'
            for target in json.loads(manifest.read_text()):
                if (manifest.parent / target['source']).resolve() != ROOT / POINT:
                    continue
                symbol, va, size = target['candidate_symbol_contains'], int(target['target_va'], 0), target['target_size']
                result = compare(retail, objects[POINT], symbol, va, size, (ROOT / POINT).with_suffix('.bindings.json'))
                self.assertTrue(result['strict_exact'], symbol)
                strict_count += 1
            for source, symbol, va, size in ((VECTOR, DOT, 0x40ae30, 29),
                    (NODE, WORLD, 0x4fd660, 168),
                    (NODE, '?UpdateWorldMatrix@SoultreeObject@@', 0x4fb4f0, 858),
                    (NODE, '?FindByName@SoultreeObject@@', 0x4fdae0, 84),
                    (PART, '??0MovingPart@@', 0x4a23a0, 48)):
                entry = objects[source].find_symbol(symbol)
                self.assertEqual((entry.function_size, entry.extent_source), (size, 'coff_function_aux'))
                self.assertTrue(compare(retail, objects[source], symbol, va, size,
                                       (ROOT / source).with_suffix('.bindings.json'))['strict_exact'], symbol)
                strict_count += 1
                if source == NODE and 'FindByName' not in symbol:
                    self.assertEqual(objects[str(scene_source)].find_symbol(symbol).function_size, size)
                    self.assertTrue(compare(retail, objects[str(scene_source)], symbol, va, size,
                                           (ROOT / NODE).with_suffix('.bindings.json'))['strict_exact'], symbol)
                    strict_count += 1
            imported = Counter(objects[POINT].symbol_by_index[r.symbol_index].name
                               for r in objects[POINT].relocations if r.type == 20)
            self.assertEqual(imported[DOT], 3)
            self.assertEqual(imported[WORLD], 2)
            self.assertEqual(imported[OLD_WORLD], 0)
            self.assertEqual(imported['?Vec3DotCall@@YAMPBUCollisionVec3@@0@Z'], 0)
            compiler = Path(os.environ['VC6_ROOT'])
            linker = find_child_ci(find_vc6_bin(compiler), 'link.exe')
            libraries = find_child_ci(infer_vc98_root(compiler), 'lib')
            executable = output / 'contact_scene.exe'
            result = subprocess.run([str(linker), '/nologo', '/subsystem:console', f'/out:{executable}',
                f'/libpath:{libraries}', *(str(paths[s]) for s in (POINT, VECTOR, str(scene_source), fixture)),
                'kernel32.lib'], cwd=ROOT, capture_output=True, text=True, encoding='latin1')
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            result = subprocess.run([str(executable)], capture_output=True, text=True, timeout=30)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertIn('Contact scene: 19541 native allocation, cache, transform and dot cases passed', result.stdout)
            print('%d complete strict checks; %s' % (strict_count, result.stdout.strip()))


# --- collision_query: Complete collision callers connect to supplied query bodies without ABI drift.
SOURCES = (COLLISION, QUERY, 'src/krusty2/CollisionCharacter.cpp',
           'src/krusty2/BoundingBoxTreeBuild.cpp')
COLLISION_QUERY_PROVIDERS = (
    ('TreeTreeQuery', 0x428950, 708, 5),
    ('TreeBoxOverlap', 0x428c20, 395, 4),
    ('SphereTreeQuery', 0x429570, 789, 2),
    ('SphereTreeQueryWithVertices', 0x429540, 48, 2),
    ('CapsuleTreeQueryWithVertices', 0x429890, 48, 4),
    ('GetPositionIn@SoultreeObject', 0x4fc9a0, 134, 3),
    ('SweptBoxOverlap', 0x424730, 891, 6),
    ('BoxSphereOverlap', 0x425750, 419, 2),
    ('GrowBoxByTransformedBox', 0x4290d0, 805, 2),
    ('Vec3TransformNormal', 0x42a450, 91, 5),
    ('Vec3TransformPoint', 0x42a510, 100, 3),
)


def function_text(text, name):
    match = re.search(r'^(?:inline )?(?:void|int) ' + re.escape(name) + r'\(', text, re.M)
    assert match, name
    start = text.index('{', match.end())
    depth, end = 1, start + 1
    while depth:
        depth += (text[end] == '{') - (text[end] == '}')
        end += 1
    return text[match.start():end]


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires authentic native VC6 and the private retail image')
class CollisionQueryConnectionsTests(unittest.TestCase):
    def test_complete_callers_providers_and_native_boundaries(self):
        import capstone
        image = Path(os.environ['MCM2_EXE']).resolve()
        self.assertEqual(hashlib.sha256(image.read_bytes()).hexdigest(),
                         '31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874')
        retail = PEImage(image)
        decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        decoder.detail = True
        evidence = json.loads((ROOT / 'tests/fixtures/collision_query_partials.json').read_text())
        # The node position receiver is the primary SoultreeObject pointer. The
        # separate GameObject base at +12 must not be applied to this call.
        locator, = struct.unpack('<I', retail.bytes_at_va(0x5513ec - 4, 4))
        _, offset, _, descriptor, hierarchy = struct.unpack('<5I', retail.bytes_at_va(locator, 20))
        self.assertEqual(offset, 0)
        self.assertEqual(retail.bytes_at_va(descriptor + 8, 48).split(b'\0')[0], b'.?AVD3DIMSoultreeObject@@')
        _, _, count, array = struct.unpack('<4I', retail.bytes_at_va(hierarchy, 16))
        bases = {}
        for pointer in struct.unpack('<' + 'I' * count, retail.bytes_at_va(array, count * 4)):
            td, _, mdisp, pdisp, vdisp, _ = struct.unpack('<2I3iI', retail.bytes_at_va(pointer, 24))
            bases[retail.bytes_at_va(td + 8, 48).split(b'\0')[0]] = (mdisp, pdisp, vdisp)
        self.assertEqual(bases[b'.?AVSoultreeObject@@'], (0, -1, 0))
        self.assertEqual(bases[b'.?AVGameObject@@'], (12, -1, 0))
        with tempfile.TemporaryDirectory(prefix='mcm2-collision-query-') as directory:
            output = Path(directory)
            extracted = output / 'query_helpers.cpp'
            text = (ROOT / QUERY).read_text()
            native_names = ('BoxSphereOverlap', 'GrowBoxByTransformedBox', 'Vec3TransformNormal', 'Vec3TransformPoint')
            extracted.write_text('#include "BoundingBoxTreeQuery.h"\n' +
                function_text(text, 'TransformPointGB') + '\n' +
                '\n'.join(function_text(text, name) for name in native_names) + '\n')
            fixture = 'tests/fixtures/collision_query_boundaries.cpp'
            jobs = [(source, source, []) for source in (*SOURCES, NODE, VECTOR, str(extracted), fixture)]
            jobs.append(('query_layout', fixture, ['--extra', '/DQUERY_LAYOUT']))
            objects, paths = {}, {}
            for index, (key, source, extra) in enumerate(jobs):
                obj = output / ('unit%d.obj' % index)
                result = subprocess.run([sys.executable, str(ROOT / 'tools/compile.py'), str(ROOT / source),
                    '-o', str(obj), '--vc6-root', os.environ['VC6_ROOT'], '--profile', 'vc6_o2_mt',
                    '--include', str(ROOT / 'src/krusty2'), *extra], cwd=ROOT, capture_output=True,
                    text=True, encoding='latin1', env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                objects[key], paths[key] = CoffObject(obj), obj
            # The complete SegmentTouchesObject partial below retains its
            # resolved fingerprint. These three calls now name their existing
            # pointer-view providers; the returned temporary remains alive for
            # the full expression that takes its const-reference address.
            segment = objects[COLLISION].find_symbol('SegmentTouchesObject')
            _, _, segment_relocs = objects[COLLISION].symbol_extent(segment)
            scalar_calls = Counter(objects[COLLISION].symbol_by_index[r.symbol_index].name
                                   for r in segment_relocs if r.type == 0x14)
            original_calls = Counter(i.operands[0].imm for i in
                decoder.disasm(retail.bytes_at_va(0x439820, 1493), 0x439820)
                if i.mnemonic == 'call' and i.operands[0].type == capstone.x86.X86_OP_IMM)
            for source, symbol, va, size, count in (
                (VECTOR, '?Vec3DotCall@@YAMPBUVec3@@0@Z', 0x40ae30, 29, 2),
                (COLLISION, '?CollisionLength@@YAMPBUCollisionVec3@@@Z', 0x435ec0, 74, 1),
            ):
                provider = objects[source].find_symbol(symbol)
                self.assertEqual((provider.function_size, provider.extent_source), (size, 'coff_function_aux'))
                self.assertTrue(compare(retail, objects[source], symbol, va, size,
                    (ROOT / source).with_suffix('.bindings.json'))['strict_exact'])
                self.assertEqual(scalar_calls[symbol], count)
                self.assertEqual(original_calls[va], count)
            self.assertFalse(any(s.name in ('?SegmentDot@@YAMABUVec3@@0@Z',
                '?SegmentLength@@YAMABUVec3@@@Z') for s in objects[COLLISION].symbols))
            imported = Counter(objects[COLLISION].symbol_by_index[r.symbol_index].name
                               for r in objects[COLLISION].relocations if r.type == 0x14)
            self.assertFalse(set(imported) & evidence['renames'].keys())
            for name, va, size, sites in COLLISION_QUERY_PROVIDERS:
                source = NODE if name.startswith('GetPositionIn') else QUERY
                symbol = '?' + name + '@@'
                entry = objects[source].find_symbol(symbol)
                self.assertEqual((entry.function_size, entry.extent_source), (size, 'coff_function_aux'))
                self.assertTrue(compare(retail, objects[source], symbol, va, size,
                                        (ROOT / source).with_suffix('.bindings.json'))['strict_exact'], name)
                self.assertEqual(imported[entry.name], sites, name)
                instructions = list(decoder.disasm(retail.bytes_at_va(va, size), va))
                self.assertEqual(sum(i.size for i in instructions), size)
                returns = [i for i in instructions if i.mnemonic == 'ret']
                if name.startswith('GetPositionIn'):
                    self.assertTrue(returns and all(i.op_str == '8' for i in returns))
                else:
                    self.assertTrue(all(not i.op_str for i in returns), name)
                if name in native_names:
                    other = objects[str(extracted)].find_symbol(symbol)
                    self.assertEqual((other.function_size, other.extent_source), (size, 'coff_function_aux'))
                    self.assertTrue(compare(retail, objects[str(extracted)], symbol, va, size,
                        (ROOT / source).with_suffix('.bindings.json'))['strict_exact'], name)
            self.assertEqual(sum(row[3] for row in COLLISION_QUERY_PROVIDERS), 38)
            cases = [(c['source'], c['symbol'], int(c['target_va'], 0), c['target_size'], ROOT / c['bindings'])
                     for c in CASES if c['source'] in SOURCES]
            for base in ('src/krusty2', 'samples/physics'):
                for manifest in (ROOT / base).rglob('targets.json'):
                    for target in json.loads(manifest.read_text()):
                        if not target.get('source') or not target.get('bindings'): continue
                        source = (manifest.parent / target['source']).resolve().relative_to(ROOT).as_posix()
                        if source in SOURCES:
                            cases.append((source, target['candidate_symbol_contains'], int(target['target_va'], 0),
                                          target['target_size'], manifest.parent / target['bindings']))
            partials = {tuple(row) for row in evidence['partials']}
            strict = preserved = 0
            checked_callers = set()
            addresses = {objects[NODE if name.startswith('GetPositionIn') else QUERY].find_symbol('?' + name + '@@').name: va
                         for name, va, _, _ in COLLISION_QUERY_PROVIDERS}
            for source, symbol, va, size, binding in dict.fromkeys(cases):
                result = compare(retail, objects[source], symbol, va, size, binding)
                if source == COLLISION:
                    entry = objects[source].find_symbol(symbol)
                    _, _, relocs = objects[source].symbol_extent(entry)
                    calls = Counter(objects[source].symbol_by_index[r.symbol_index].name
                                    for r in relocs if r.type == 0x14)
                    connected = {name: count for name, count in calls.items() if name in addresses}
                    if connected:
                        instructions = list(decoder.disasm(retail.bytes_at_va(va, size), va))
                        # Registered partial windows can include jump-table data
                        # after RET. Count direct calls without treating those
                        # legacy windows as independently proven CFG extents.
                        original = Counter(i.operands[0].imm for i in instructions if i.mnemonic == 'call'
                                           and i.operands[0].type == capstone.x86.X86_OP_IMM)
                        for name, count in connected.items():
                            self.assertEqual(original[addresses[name]], count, (symbol, name))
                        checked_callers.add(entry.name)
                key = (source, symbol, va, size)
                if key not in partials:
                    self.assertTrue(result['strict_exact'], key); strict += 1
                else:
                    with patch('mcm2tool.resolved_match.compare_bytes',
                               lambda original, candidate: {'digest': hashlib.sha256(candidate).hexdigest()}):
                        resolved = match_object(objects[source], symbol, va, b'',
                            {k: int(v, 0) for k, v in json.loads(binding.read_text()).items()})
                    check_pin(self, pin_key('resolved', source, va), near_miss(result, resolved['digest'])); preserved += 1
            check_pin(self, 'case_count:tests/test_collision_connections.py:collision_query#preserved', preserved)
            check_pin(self, 'case_count:tests/test_collision_connections.py:collision_query#checked_callers', len(checked_callers))
            compiler = Path(os.environ['VC6_ROOT'])
            linker = find_child_ci(find_vc6_bin(compiler), 'link.exe')
            libraries = find_child_ci(infer_vc98_root(compiler), 'lib')
            executable = output / 'query_boundaries.exe'
            result = subprocess.run([str(linker), '/nologo', '/subsystem:console', f'/out:{executable}',
                f'/libpath:{libraries}', str(paths[str(extracted)]), str(paths[fixture]), 'kernel32.lib'],
                cwd=ROOT, capture_output=True, text=True, encoding='latin1')
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            result = subprocess.run([str(executable)], capture_output=True, text=True, timeout=30)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertIn('Collision query boundaries: 10535 native cases passed', result.stdout)
            print('%d strict cases, %d complete partial fingerprints, 11 supplied providers, 38 call sites; %s' %
                  (strict, preserved, result.stdout.strip()))


# --- collision_query_state: Scene matrices and segment hits use the existing canonical query state.
CROSS = 'src/krusty2/CrossProduct.cpp'
STATE = '?g_CollisionBoxResult@@3PAUQueryHit@@A'
COLLISION_QUERY_STATE_MATRIX = '?GetMatrixIn@SoultreeObject@@QAEXPAV1@PAUMatrix4@@@Z'
SEGMENT = '?SegmentTreeQueryWithVertices@@YAHPBUVec3@@PAUQueryTreeNode@@PBUMatrix4@@PAU1@@Z'
HELPERS = (
    ('Vec3Call::Vec3Call', '??0Vec3Call@@QAE@MMM@Z', 0x404e60, 25),
    ('SegmentBoxOverlap', '?SegmentBoxOverlap@@', 0x4253b0, 924),
    ('PointInTriangle', '?PointInTriangle@@', 0x4278d0, 830),
    ('SegmentTreeQueryWithVertices', SEGMENT, 0x429e60, 33),
    ('SegmentTreeQuery', '?SegmentTreeQuery@@', 0x429e90, 712),
)


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires authentic native VC6 and the private retail image')
class CollisionQueryStateConnectionsTests(unittest.TestCase):
    def test_shared_pointer_and_actual_segment_hit_producer(self):
        import capstone
        image = Path(os.environ['MCM2_EXE']).resolve()
        self.assertEqual(hashlib.sha256(image.read_bytes()).hexdigest(),
                         '31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874')
        retail = PEImage(image)
        decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        decoder.detail = True
        address = 0x579058
        section = retail.section_for_rva(address - retail.image_base)
        self.assertTrue(section.characteristics & 0x80000000)
        offset = address - retail.image_base - section.virtual_address
        self.assertLessEqual(offset + 4, section.virtual_size)
        backed = min(4, max(0, section.raw_size - offset))
        self.assertEqual((retail.bytes_at_va(address, backed) if backed else b'') + bytes(4-backed), bytes(4))
        with tempfile.TemporaryDirectory(prefix='mcm2-query-state-') as directory:
            output = Path(directory)
            query_source = output / 'query_producer.cpp'
            text = (ROOT / QUERY).read_text()
            # These are the same source definitions, including the actual shared
            # pointer type. They are test-only extracted objects, not production
            # storage replacements or copied retail instructions.
            query_source.write_text('#include "BoundingBoxTreeQuery.h"\n' +
                'static Vec3* s_vertices;\nQueryHit* g_CollisionBoxResult;\n' +
                '\n'.join(definition(text, row[0]) for row in HELPERS) + '\n')
            setter_source = output / 'collision_setter.cpp'
            setter_source.write_text('#include "CollisionShapeTests.h"\n' +
                definition((ROOT / COLLISION).read_text(), 'SetCollisionBoxResult') + '\n')
            fixture = 'tests/fixtures/collision_query_state.cpp'
            objects, paths = {}, {}
            for index, source in enumerate((COLLISION, QUERY, NODE, CROSS, VECTOR,
                                             str(query_source), str(setter_source), fixture)):
                path = output / ('unit%d.obj' % index)
                result = subprocess.run([sys.executable, str(ROOT / 'tools/compile.py'), str(ROOT / source),
                    '-o', str(path), '--vc6-root', os.environ['VC6_ROOT'], '--profile', 'vc6_o2_mt',
                    '--include', str(ROOT / 'src/krusty2')], cwd=ROOT, capture_output=True,
                    text=True, encoding='latin1', env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                objects[source], paths[source] = CoffObject(path), path
            state = objects[QUERY].find_symbol(STATE)
            storage = next(s for s in objects[QUERY].sections if s.index == state.section_number)
            self.assertEqual(storage.name, '.bss')
            self.assertEqual(storage.raw_ptr, 0)
            self.assertTrue(storage.characteristics & 0x80000000)
            self.assertLessEqual(state.value + 4, storage.raw_size)
            self.assertEqual(sum(s.name == STATE and s.section_number > 0 for s in objects[QUERY].symbols), 1)
            imported = Counter(objects[COLLISION].symbol_by_index[r.symbol_index].name
                               for r in objects[COLLISION].relocations if r.type == 0x14)
            self.assertEqual(imported[COLLISION_QUERY_STATE_MATRIX], 4)
            self.assertEqual(imported[SEGMENT], 2)
            self.assertFalse(any('GetMatrixIn@CollisionSceneNode' in s.name or
                                 s.name == '?g_CollisionBoxResult@@3PAUCollisionBoxResult@@A'
                                 for s in objects[COLLISION].symbols))
            # Both scene calls remain complete at their existing extents; the
            # SetTransform and segment-query callers are also covered by the
            # separate whole-partial fingerprints in test_collision_query_connections.
            checks = ((NODE, COLLISION_QUERY_STATE_MATRIX, 0x4fca80, 494),
                      (COLLISION, 'SyncTransformFromNode', 0x435f10, 160),
                      (COLLISION, 'SetCollisionBoxResult', 0x439e00, 10))
            for source, symbol, va, size in checks:
                entry = objects[source].find_symbol(symbol)
                self.assertEqual((entry.function_size, entry.extent_source), (size, 'coff_function_aux'))
                self.assertTrue(compare(retail, objects[source], symbol, va, size,
                                        (ROOT / source).with_suffix('.bindings.json'))['strict_exact'], symbol)
            for _, symbol, va, size in HELPERS:
                for source in (QUERY, str(query_source)):
                    entry = objects[source].find_symbol(symbol)
                    self.assertEqual((entry.function_size, entry.extent_source), (size, 'coff_function_aux'))
                    self.assertTrue(compare(retail, objects[source], symbol, va, size,
                        (ROOT / QUERY).with_suffix('.bindings.json'))['strict_exact'], (source, symbol))
            self.assertTrue(compare(retail, objects[str(setter_source)], 'SetCollisionBoxResult', 0x439e00, 10,
                                   (ROOT / COLLISION).with_suffix('.bindings.json'))['strict_exact'])
            _, _, relocs = objects[str(setter_source)].symbol_extent(objects[str(setter_source)].find_symbol('SetCollisionBoxResult'))
            self.assertEqual([objects[str(setter_source)].symbol_by_index[r.symbol_index].name for r in relocs], [STATE])
            decoded = list(decoder.disasm(retail.bytes_at_va(0x439e00, 10), 0x439e00))
            writes = [i.operands[0] for i in decoded if i.mnemonic == 'mov' and
                      i.operands[0].type == capstone.x86.X86_OP_MEM and i.operands[0].mem.disp == address]
            self.assertEqual(len(writes), 1)
            self.assertEqual(writes[0].size, 4)
            self.assertTrue(compare(retail, objects[CROSS], '?CrossProductCall@@', 0x515600, 91,
                                   ROOT / 'src/krusty2/VectorCalls.bindings.json')['strict_exact'])
            self.assertTrue(compare(retail, objects[VECTOR], '?Vec3DotCall@@', 0x40ae30, 29,
                                   ROOT / 'src/krusty2/VectorCalls.bindings.json')['strict_exact'])
            compiler = Path(os.environ['VC6_ROOT'])
            linker = find_child_ci(find_vc6_bin(compiler), 'link.exe')
            libraries = find_child_ci(infer_vc98_root(compiler), 'lib')
            executable = output / 'query_state.exe'
            result = subprocess.run([str(linker), '/nologo', '/subsystem:console', f'/out:{executable}',
                f'/libpath:{libraries}', *(str(paths[s]) for s in (str(query_source), str(setter_source), CROSS, VECTOR, fixture)),
                'kernel32.lib'], cwd=ROOT, capture_output=True, text=True, encoding='latin1')
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            result = subprocess.run([str(executable)], capture_output=True, text=True, timeout=30)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertIn('Collision query state: 56448 native producer/consumer cases passed', result.stdout)
            print('Three connections, six dual-strict producer/helpers, actual math providers; ' + result.stdout.strip())


# --- collision_scene: Collision ownership and scene traversal use existing complete providers.
CALLER = 'src/krusty2/CollisionObject.cpp'
COLLISION_SCENE_PROVIDERS = (
    ('src/krusty2/BoundingBoxTree.cpp', '?FreeBoxTree@@YAXPAUQueryTreeNode@@@Z', 0x42a160, 52),
    ('src/krusty2/gameobj.cpp', '?AppendClassName@GameObject@@QAEXPAV1@@Z', 0x469ce0, 201),
    ('src/krusty2/soultree.cpp', '?CountNodes@SoultreeObject@@QAEHXZ', 0x4fda30, 46),
    ('src/krusty2/soultree.cpp', '?CollectDescendants@SoultreeObject@@QAEXPAHPAPAV1@@Z', 0x4fda60, 76),
    ('src/krusty2/D3DIMSoulTree.cpp', '?NodeMovesVertices@D3DIMSoultreeObject@@QAEHPAVSoultreeObject@@H@Z', 0x445060, 91),
)
CALLS = (
    ('CollisionHullShape_Free', 0x431da0, 71, {0: 2}),
    ('CollisionMeshShape_Free', 0x431e50, 32, {0: 1}),
    ('??0CollisionObject', 0x431e70, 346, {1: 1}),
    ('SetModelShape@CollisionObject', 0x4324b0, 615, {2: 1, 3: 1, 4: 2}),
    ('ReadModelShape@CollisionObject', 0x43a050, 387, {2: 1, 3: 1}),
)


@unittest.skipUnless(os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires authentic VC6 and the private retail image')
class CollisionSceneConnectionsTests(unittest.TestCase):
    def test_complete_callers_providers_and_secondary_base(self):
        import capstone
        image = Path(os.environ['MCM2_EXE']).resolve()
        self.assertEqual(hashlib.sha256(image.read_bytes()).hexdigest(),
                         '31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874')
        retail = PEImage(image)
        locator, = struct.unpack('<I', retail.bytes_at_va(0x551148 - 4, 4))
        _, offset, _, descriptor, hierarchy = struct.unpack('<5I', retail.bytes_at_va(locator, 20))
        self.assertEqual(offset, 12)
        self.assertEqual(retail.bytes_at_va(descriptor + 8, 40).split(b'\0')[0], b'.?AVCollisionObject@@')
        _, _, count, array = struct.unpack('<4I', retail.bytes_at_va(hierarchy, 16))
        bases = {}
        for pointer in struct.unpack('<' + 'I' * count, retail.bytes_at_va(array, count * 4)):
            td, _, mdisp, pdisp, vdisp, _ = struct.unpack('<2I3iI', retail.bytes_at_va(pointer, 24))
            bases[retail.bytes_at_va(td + 8, 40).split(b'\0')[0]] = (mdisp, pdisp, vdisp)
        self.assertEqual(bases[b'.?AVGraphicsTest@@'], (12, -1, 0))
        self.assertEqual(bases[b'.?AVGameObject@@'], (12, -1, 0))
        decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        decoder.detail = True
        with tempfile.TemporaryDirectory(prefix='mcm2-collision-scene-') as directory:
            objects = {}
            fixture = 'tests/fixtures/collision_scene_layout.cpp'
            jobs = [(source, []) for source in dict.fromkeys([CALLER, *(r[0] for r in COLLISION_SCENE_PROVIDERS), fixture])]
            jobs.append((fixture, ['--extra', '/DQUERY_VIEW']))
            for index, (source, extra) in enumerate(jobs):
                path = Path(directory) / ('unit%d.obj' % index)
                result = subprocess.run([sys.executable, str(ROOT / 'tools/compile.py'), str(ROOT / source),
                    '-o', str(path), '--vc6-root', os.environ['VC6_ROOT'], '--profile', 'vc6_o2_mt',
                    '--include', str(ROOT / 'src/krusty2'), *extra], cwd=ROOT, capture_output=True,
                    text=True, encoding='latin1', env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                if not extra:
                    objects[source] = CoffObject(path)
            obj = objects[fixture]
            self.assertEqual(obj.symbol_extent(obj.find_symbol('_CollisionGameObjectOffset')),
                             (bytes.fromhex('b80c000000c3'), 6, []))
            for source, symbol, va, size in COLLISION_SCENE_PROVIDERS:
                obj = objects[source]
                entry = obj.find_symbol(symbol)
                self.assertEqual((entry.function_size, entry.extent_source), (size, 'coff_function_aux'))
                self.assertTrue(compare(retail, obj, symbol, va, size,
                                        (ROOT / source).with_suffix('.bindings.json'))['strict_exact'], symbol)
            obj = objects[CALLER]
            for symbol, va, size, wanted in CALLS:
                entry = obj.find_symbol(symbol)
                self.assertEqual((entry.function_size, entry.extent_source), (size, 'coff_function_aux'))
                self.assertTrue(compare(retail, obj, symbol, va, size,
                                        (ROOT / CALLER).with_suffix('.bindings.json'))['strict_exact'], symbol)
                _, _, relocs = obj.symbol_extent(entry)
                calls = Counter(obj.symbol_by_index[r.symbol_index].name for r in relocs if r.type == 0x14)
                code = list(decoder.disasm(retail.bytes_at_va(va, size), va))
                self.assertEqual(sum(i.size for i in code), size)
                direct = Counter(i.operands[0].imm for i in code if i.mnemonic == 'call'
                                 and i.operands[0].type == capstone.x86.X86_OP_IMM)
                for index, count in wanted.items():
                    _, target, address, _ = COLLISION_SCENE_PROVIDERS[index]
                    self.assertEqual(calls[target], count)
                    self.assertEqual(direct[address], count)
            retired = ('?FreeBoxTree@@YAXPAX', '?AppendClassName@GraphicsTest',
                       '?CountNodes@CollisionSourceNode', '?CollectNodes@CollisionSourceNode',
                       '?Accepts@CollisionSourceNode')
            self.assertFalse(any(s.name.startswith(retired) for s in obj.symbols if s.section_number == 0))


# --- constraint_scene: Constraint scene calls preserve whole callers and use actual node providers.
CONSTRAINT_SCENE_CALLER = 'src/krusty2/ConstraintMethodCollisionModel.cpp'
CONSTRAINT_SCENE_TREE = 'src/krusty2/soultree.cpp'
CONSTRAINT_SCENE_MATRIX = 'src/krusty2/CollisionObject.cpp'
BIKE = 'src/krusty2/Bike.cpp'
WRECKER = 'src/krusty2/wrecker.cpp'
BODIES = (
    ('void SoultreeObject::UpdateWorldMatrix(', '?UpdateWorldMatrix@SoultreeObject@@QAEXXZ', 0x4fb4f0, 858),
    ('void SoultreeObject::InvalidateWorldMatrix(', '?InvalidateWorldMatrix@SoultreeObject@@QAEXXZ', 0x4fb850, 45),
    ('void SoultreeObject::InvalidateSiblingChain(', '?InvalidateSiblingChain@SoultreeObject@@QAEXXZ', 0x4fb880, 50),
    ('void SoultreeObject::SetPosition(const Vec3&', '?SetPosition@SoultreeObject@@QAEXABUVec3@@@Z', 0x4fc660, 38),
    ('void SoultreeObject::SetPositionInFrame(', '?SetPositionInFrame@SoultreeObject@@QAEXPAV1@PBUVec3@@@Z', 0x4fc740, 265),
    ('void SoultreeObject::GetPositionIn(', '?GetPositionIn@SoultreeObject@@QAEXPAV1@PAUVec3@@@Z', 0x4fc9a0, 134),
    ('Vec3 SoultreeObject::LocalToWorldPoint(', '?LocalToWorldPoint@SoultreeObject@@QAE?AUVec3@@ABU2@@Z', 0x4fd660, 168),
    ('Vec3 SoultreeObject::WorldToLocalPoint(', '?WorldToLocalPoint@SoultreeObject@@QAE?AUVec3@@ABU2@@Z', 0x4fd7f0, 285),
    ('void SoultreeObject::MarkSubtreeDirty(', '?MarkSubtreeDirty@SoultreeObject@@QAEXXZ', 0x4fdab0, 38))
INLINE = ('static inline void MatrixProduct(', 'static inline void TransposeRotation(',
          'static inline void InvertRigid(', 'static inline Vec3 TransformPoint(')
CONNECTED = (BODIES[4], BODIES[5], BODIES[6])


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires authentic native VC6 and the private retail image')
class ConstraintSceneConnectionsTests(unittest.TestCase):
    def test_complete_callers_receivers_and_actual_scene_routes(self):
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
        decoder.detail = True
        def decode(va, size):
            return list(decoder.disasm(retail.bytes_at_va(va, size), va))
        instructions = {i.address: (i.mnemonic, i.op_str) for va, size in (
            (0x4cbdf0, 17), (0x43c7f0, 130), (0x532900, 210), (0x5301c0, 995), (0x43ba70, 829))
                        for i in decode(va, size)}
        for va, operation in (
            (0x4cbdf8, ('mov', 'dword ptr [ecx + 0x234], eax')),
            (0x5302c4, ('mov', 'edx, dword ptr [edx + 0x1a0]')),
            (0x5302cc, ('push', 'edx')),
            (0x5302cd, ('call', 'dword ptr [eax + 0x70]')),
            (0x532900, ('mov', 'eax, dword ptr [esp + 0x10]')),
            (0x532909, ('push', 'eax')),
            (0x532924, ('call', '0x43c7f0')),
            (0x43c81a, ('mov', 'ecx, dword ptr [esp + 0x24]')),
            (0x43c82a, ('mov', 'dword ptr [edx + eax + 0xc], ecx')),
            (0x43bada, ('mov', 'ecx, dword ptr [edx + 0x234]')),
            (0x43bb8d, ('mov', 'ecx, dword ptr [eax + 0xc]'))):
            self.assertEqual(instructions[va], operation)
        self.assertEqual(struct.unpack('<I', retail.bytes_at_va(0x556e0c + 28*4, 4))[0], 0x4cbdf0)
        bone_calls = Counter(i.operands[0].imm for i in decode(0x409420, 1516)
                             if i.mnemonic == 'call' and i.operands[0].type == capstone.x86.X86_OP_IMM)
        self.assertEqual((bone_calls[0x4fdae0], bone_calls[0x532900]), (15, 15))
        with tempfile.TemporaryDirectory(prefix='mcm2-constraint-scene-') as directory:
            output = Path(directory)
            text = (ROOT / CONSTRAINT_SCENE_TREE).read_text()
            signatures = sorted((*INLINE, *(r[0] for r in BODIES)), key=text.index)
            node = output / 'node.cpp'
            node.write_text('#include <string.h>\n#include "Math3D.h"\n'
                'void CollisionMatrixMultiply(Matrix4*,const Matrix4*,const Matrix4*);\n' +
                '\n'.join(constraint_scene_function_text(text, signature) for signature in signatures) + '\n')
            matrix = output / 'matrix.cpp'
            matrix.write_text('#include "Math3D.h"\n' + constraint_scene_function_text((ROOT / CONSTRAINT_SCENE_MATRIX).read_text(),
                              'void CollisionMatrixMultiply('))
            fixture = 'tests/fixtures/constraint_scene_routes.cpp'
            objects, paths = {}, {}
            for index, source in enumerate((CONSTRAINT_SCENE_CALLER, CONSTRAINT_SCENE_TREE, CONSTRAINT_SCENE_MATRIX, BIKE, WRECKER, str(node), str(matrix), fixture)):
                obj = output / ('unit%d.obj' % index)
                result = subprocess.run([sys.executable, str(ROOT / 'tools/compile.py'), str(ROOT / source),
                    '-o', str(obj), '--vc6-root', os.environ['VC6_ROOT'], '--profile', 'vc6_o2_mt',
                    '--include', str(ROOT / 'src/krusty2')], cwd=ROOT, capture_output=True,
                    text=True, encoding='latin1', env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                objects[source], paths[source] = CoffObject(obj), obj
            for _, symbol, va, size in BODIES:
                for source in (CONSTRAINT_SCENE_TREE, str(node)):
                    self.assertEqual(objects[source].symbol_extent(objects[source].find_symbol(symbol))[1], size)
                    self.assertTrue(compare(retail, objects[source], symbol, va, size,
                                           (ROOT / CONSTRAINT_SCENE_TREE).with_suffix('.bindings.json'))['strict_exact'], (source, symbol))
            for source in (CONSTRAINT_SCENE_MATRIX, str(matrix)):
                self.assertTrue(compare(retail, objects[source], '?CollisionMatrixMultiply@@', 0x436500, 532,
                                       (ROOT / CONSTRAINT_SCENE_MATRIX).with_suffix('.bindings.json'))['strict_exact'])
            strict = 0
            manifest = ROOT / 'src/krusty2/targets.json'
            for target in json.loads(manifest.read_text()):
                if (manifest.parent / target['source']).resolve() != ROOT / CONSTRAINT_SCENE_CALLER or target.get('expect') == 'partial':
                    continue
                binding = (ROOT / CONSTRAINT_SCENE_CALLER).with_suffix('.bindings.json')
                self.assertTrue(compare(retail, objects[CONSTRAINT_SCENE_CALLER], target['candidate_symbol_contains'],
                    int(target['target_va'], 0), target['target_size'], binding)['strict_exact'], target)
                strict += 1
            for source, symbol, va, size in ((BIKE, '?CreateWrecker@Bike@@UAEXXZ', 0x409420, 1516),
                (WRECKER, '?CreateBodies@Wrecker@@QAEXPAVD3DIMSoultreeCharacter@@PBD@Z', 0x5301c0, 995),
                (WRECKER, '?AddProbe@Wrecker@@QAEXUVector3@@H@Z', 0x532900, 210)):
                self.assertTrue(compare(retail, objects[source], symbol, va, size,
                    (ROOT / source).with_suffix('.bindings.json'))['strict_exact'], symbol)
                strict += 1
            original = Counter(i.operands[0].imm for i in decode(0x43ba70, 829)
                               if i.mnemonic == 'call' and i.operands[0].type == capstone.x86.X86_OP_IMM)
            for source in (CONSTRAINT_SCENE_CALLER,):
                obj = objects[source]
                _, _, relocs = obj.symbol_extent(obj.find_symbol('Step@ConstraintMethodCollisionModel'))
                actual = Counter(obj.symbol_by_index[r.symbol_index].name for r in relocs if r.type == 0x14)
                for _, symbol, va, _ in CONNECTED:
                    self.assertEqual(actual[symbol], 1 if va == 0x4fd660 else 2)
                    self.assertEqual(actual[symbol], original[va])
            # No body calls the retired ConNode views; they use the connected
            # SoultreeObject providers.
            caller = objects[CONSTRAINT_SCENE_CALLER]
            for entry in caller.symbols:
                if entry.storage_class != 2 or entry.section_number <= 0 or not entry.function_size:
                    continue
                _, _, relocs = caller.symbol_extent(entry)
                self.assertFalse(any('@ConNode@@' in caller.symbol_by_index[r.symbol_index].name for r in relocs), entry.name)
            binding = (ROOT / CONSTRAINT_SCENE_CALLER).with_suffix('.bindings.json')
            symbol = '?ApplyContactImpulse@ConstraintMethodCollisionModel@@QAEXPAVPhysicsBody@@MUVec3@@11@Z'
            result = compare(retail, objects[CONSTRAINT_SCENE_CALLER], symbol, 0x43bdb0, 2619, binding)
            with patch('mcm2tool.resolved_match.compare_bytes',
                       lambda original, candidate: {'digest': hashlib.sha256(candidate).hexdigest()}):
                resolved = match_object(objects[CONSTRAINT_SCENE_CALLER], symbol, 0x43bdb0, b'',
                    {k: int(v, 0) for k, v in json.loads(binding.read_text()).items()})
            check_pin(self, pin_key('resolved', CONSTRAINT_SCENE_CALLER, 0x43bdb0), near_miss(result, resolved['digest']))
            compiler = Path(os.environ['VC6_ROOT'])
            executable = output / 'scene.exe'
            result = subprocess.run([str(find_child_ci(find_vc6_bin(compiler), 'link.exe')), '/nologo',
                '/subsystem:console', f'/out:{executable}', f'/libpath:{find_child_ci(infer_vc98_root(compiler), "lib")}',
                *(str(paths[s]) for s in (str(node), str(matrix), fixture)), 'kernel32.lib'], cwd=ROOT,
                capture_output=True, text=True, encoding='latin1')
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            result = subprocess.run([str(executable)], capture_output=True, text=True, timeout=30)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertEqual(result.stdout.strip(), 'Constraint scene routes: 32768 actual getter, placement, point, cache and alias cases passed')
            print('%d strict caller/producer bodies, 20 dual-strict helper checks, one complete partial; %s' %
                  (strict, result.stdout.strip()))


# --- clipper_global: Six clipper declarations share one pointer; only VisibilityQuadTree.cpp defines it.
CANONICAL = '?g_visibilityClipper@@3PAVVisibilityClipper@@A'
# The cell 0x00575a98 lies in VisibilityQuadTree.cpp's .data (after its __FILE__
# literal 0x00575a3c, before wrecker.cpp's 0x00575ab8), and its target 0x0068acd4
# lies between the unit's kVec3XAxis and kVec3YAxis in .bss. The target's type
# (an empty VisibilityClipper) is a best guess.
DEFINER = 'src/krusty2/VisibilityQuadTree.cpp'
CLIPPER_GLOBAL_SOURCES = (
    'src/krusty2/cubedraw.cpp',
    'src/krusty2/FollowCam.cpp',
    'src/krusty2/TrackOverlay.cpp',
    'src/krusty2/EcoSystem.cpp',
    'src/krusty2/Griddraw.cpp',
    'src/krusty2/D3DIMSoultreeShadow.cpp',
    'src/krusty2/VisibilityQuadTree.cpp',
    'src/krusty2/Terrain.cpp',
)
FILENAMES = CLIPPER_GLOBAL_SOURCES

def view(obj, normalize_paths=()):
    """Complete sections and destinations, with known source paths made portable."""
    sections = [section for section in obj.sections if not section.name.startswith('.debug')]
    prefixes = [str(path).replace('\\', '/') + '/' for path in normalize_paths]

    def filename(data):
        value, separator, tail = data.partition(b'\0')
        text = value.decode('latin1').replace('\\', '/')
        for prefix in prefixes:
            if separator and text.lower().startswith(prefix.lower()) and text[len(prefix):] in FILENAMES:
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


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires authentic VC6 and the private retail image')
class ClipperGlobalConnectionsTests(unittest.TestCase):
    def test_shared_import_complete_objects_and_retail_pointer_reads(self):
        import capstone
        image = Path(os.environ['MCM2_EXE']).resolve()
        self.assertEqual(hashlib.sha256(image.read_bytes()).hexdigest(),
                         '31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874')
        pe = PEImage(image)
        pins = json.loads((ROOT/'tests/fixtures/clipper_global_objects.json').read_text())
        references = json.loads((ROOT/'tests/fixtures/clipper_global_reads.json').read_text())
        decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        # Search every byte, rather than stopping a linear sweep at inline data.
        offsets = []
        start = 0
        needle = struct.pack('<I', 0x575a98)
        while True:
            offset = pe.data.find(needle, start)
            if offset < 0: break
            offsets.append(pe.offset_to_va(offset))
            start = offset + 1
        self.assertEqual(offsets, [int(row['instruction'], 0) + 2 for row in references])
        self.assertEqual(len(offsets), 46)
        for row in references:
            address = int(row['instruction'], 0)
            self.assertEqual(pe.bytes_at_va(address, 6), b'\x8b\x0d' + needle)
            instruction = next(decoder.disasm(pe.bytes_at_va(address, 6), address))
            self.assertEqual((instruction.mnemonic, instruction.op_str),
                             ('mov', 'ecx, dword ptr [0x575a98]'))
            call_address, target = row['next_call']
            call_address = int(call_address, 0)
            instruction = next(decoder.disasm(pe.bytes_at_va(call_address, 5), call_address))
            self.assertEqual((instruction.mnemonic, instruction.op_str), ('call', target))
        self.assertEqual(pe.bytes_at_va(0x575a98, 4), struct.pack('<I', 0x68acd4))
        section = pe.section_for_rva(0x575a98 - pe.image_base)
        self.assertEqual(section.characteristics, 0xc0000040)
        target_section = pe.section_for_rva(0x68acd4 - pe.image_base)
        self.assertGreaterEqual(0x68acd4, pe.image_base + target_section.virtual_address + target_section.raw_size)
        self.assertLess(0x68acd4, pe.image_base + target_section.virtual_address + target_section.virtual_size)
        # These no-op initializer bytes do not encode a receiver or target size.
        # They remain evidence limits: the target's type stays a best guess.
        self.assertEqual(pe.bytes_at_va(0x566570, 4), struct.pack('<I', 0x52f080))
        self.assertEqual(pe.bytes_at_va(0x52f080, 5), b'\xe9\x0b\0\0\0')
        self.assertEqual(pe.bytes_at_va(0x52f090, 1), b'\xc3')
        self.assertEqual(pe.directories[5], (0, 0))
        compiler = Path(os.environ['VC6_ROOT']).resolve()
        strict = 0
        totals = dict(sections=0, relocations=0)
        with tempfile.TemporaryDirectory(prefix='mcm2-clipper-global-') as directory:
            objects = {}
            for index, source in enumerate(CLIPPER_GLOBAL_SOURCES):
                output = Path(directory)/('%d.obj' % index)
                result = subprocess.run([sys.executable, str(ROOT/'tools/compile.py'), str(ROOT/source),
                    '-o', str(output), '--vc6-root', str(compiler), '--profile', 'vc6_o2_mt',
                    '--include', str(ROOT/'src/krusty2')], cwd=ROOT, capture_output=True,
                    text=True, encoding='latin1', env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                obj = objects[source] = CoffObject(output)
                rows, filenames = view(obj, (ROOT,))
                actual = dict(sections=len(rows), relocations=sum(len(row[3]) for row in rows),
                              sha256=hashlib.sha256(json.dumps(rows).encode()).hexdigest())
                check_pin(self, 'clipper_global:' + source, actual)
                for name in totals:
                    totals[name] += actual[name]
                self.assertTrue(all(suffix in FILENAMES for _, suffix in filenames))
                self.assertFalse(set(pins['renames']) & {symbol.name for symbol in obj.symbols})
                occurrences = [symbol for symbol in obj.symbols if symbol.name == CANONICAL]
                if source == DEFINER:
                    self.assertEqual([(obj.section(symbol.section_number).name, symbol.value)
                                      for symbol in occurrences], [('.data', 0)])
                else:
                    self.assertTrue(all(symbol.section_number == 0 and symbol.value == 0 for symbol in occurrences))
                imports = [r for r in obj.relocations
                           if not obj.sections[r.section_number - 1].name.startswith('.debug')
                           and obj.symbol_by_index[r.symbol_index].name == CANONICAL]
                self.assertEqual(len(imports), pins['pointer_imports'][source])
                for relocation in imports:
                    self.assertEqual(relocation.type, 6)  # Existing absolute DWORD load.
                    sec = obj.sections[relocation.section_number - 1]
                    payload = obj.data[sec.raw_ptr:sec.raw_ptr + sec.raw_size]
                    offset = relocation.virtual_address
                    self.assertEqual(payload[offset-2:offset+4], b'\x8b\x0d\0\0\0\0')
            cases = [(c['source'], c['symbol'], int(c['target_va'], 0), c['target_size'], ROOT/c['bindings'])
                     for c in CASES if c['source'] in CLIPPER_GLOBAL_SOURCES]
            for path in (ROOT/'src/krusty2').rglob('targets.json'):
                for target in json.loads(path.read_text()):
                    if not target.get('source') or target.get('expect') != 'exact': continue
                    source = (path.parent/target['source']).resolve().relative_to(ROOT).as_posix()
                    if source in CLIPPER_GLOBAL_SOURCES:
                        cases.append((source, target['candidate_symbol_contains'], int(target['target_va'], 0),
                                      target['target_size'], path.parent/target['bindings']))
            for source, symbol, va, size, bindings in dict.fromkeys(cases):
                report = compare(pe, objects[source], symbol, va, size, bindings)
                self.assertTrue(report['strict_exact'], (source, symbol, report))
                strict += 1
            check_pin(self, 'object_totals:tests/test_collision_connections.py:clipper_global', totals)
        print('Clipper global:', strict, 'strict checks; 8 whole objects; 46 retail pointer loads; storage remains unresolved')


if __name__ == '__main__':
    unittest.main()
