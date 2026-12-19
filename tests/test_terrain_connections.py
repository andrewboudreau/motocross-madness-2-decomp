"""Terrain, texture and palette callers joined to their providers.

Retail facts and native checks, one section per join; a section's name is
the item suffix of its pins (tests/pins.json):
- terrain: Complete terrain caller/provider proofs and stream boundary preservation.
- terrain_query: Terrain query call boundaries; provider remains an explicitly partial body.
- terrain_sampling: Existing terrain/BVH sampling calls use complete supplied implementations.
- terrain_texture: Terrain texture construction uses complete existing canonical providers.
- texture_loader: Check actual texture/material provider imports and unchanged full callers.
- palette_getter: Existing primary palette objects retain their scalar lookup-table call boundaries.
"""
from __future__ import annotations
import hashlib
import json
import os
import posixpath
import struct
import subprocess
import sys
import tempfile
import unittest
from collections import Counter
from pathlib import Path
from mcm2tool.coff import CoffObject
from mcm2tool.pe import PEImage
from mcm2tool.pin_registry import check_pin, key as pin_key
from tools.match import compare
from tools.run_calibration import CASES
from mcm2tool.toolchain import find_child_ci, find_vc6_bin, infer_vc98_root, sha256_file
from test_edit_box_on_char import extract


# --- terrain: Complete terrain caller/provider proofs and stream boundary preservation.
ROOT = Path(__file__).resolve().parents[1]
SOURCES = ('src/krusty2/Grid1.cpp', 'src/krusty2/QuarryStuntEvent.cpp',
           'src/krusty2/TrackOverlay.cpp', 'src/krusty2/Terrain.cpp',
           'src/krusty2/FileStream.cpp')
CONSTRUCTION_PROVIDERS = (
    ('MatrixUtil', '?IdentityMatrix@@YA?AUMatrix4@@XZ', 0x4a1410, 71, '??0Terrain@@', 0x505830, 370, 1),
    ('Quantize', '??0ColorMapper@@QAE@PAVFileStream@@@Z', 0x4ddf40, 689, '?Load@Terrain@@', 0x5059d0, 2116, 1),
    ('Quantize', '?GetColors@ColorMapper@@QAEPAEXZ', 0x4de270, 4, '?Load@Terrain@@', 0x5059d0, 2116, 1),
    ('Gridbase', '??0GridBaseBlock@@QAE@PAVFileStream@@@Z', 0x47dc20, 382, '?Load@Terrain@@', 0x5059d0, 2116, 1),
    ('Grid1', '??0DrawableGridNodeSharedTextures@@QAE@PAVFileStream@@HPAVGridNode@@PAUGridTerrain@@HHHHHPAM3@Z',
     0x47c880, 176, '?Load@Terrain@@', 0x5059d0, 2116, 1),
    ('Griddraw', '?DrawVisible@DrawableGridNode@@QAEHPAVRenderTarget@@@Z', 0x480900, 23, '?Render3D@Terrain@@', 0x506220, 3173, 2),
    ('Griddraw', '?DrawVisibleWithDetail@DrawableGridNode@@QAEHPAVRenderTarget@@H@Z', 0x480920, 26, '?Render3D@Terrain@@', 0x506220, 3173, 2),
    ('Griddraw', '?ReleaseVertexBuffers@DrawableGridNode@@QAEXH@Z', 0x47edb0, 441, '??1Terrain@@', 0x5079f0, 441, 1),
)
PROVIDERS = (
    ('?RetireOwnedObject@Terrain@@QAEXPAVBaseObject@@@Z', 0x5057d0, 83),
    ('?SelectQuality@Terrain@@QAEXH@Z', 0x507960, 129),
    ('?CastSegment@Terrain@@QAEHPBUVec3@@0PAU2@PAPAVGridNode@@PAH3@Z', 0x506e90, 1654),
)
# Preserve the existing incomplete functions too. Their COFF bodies plus named
# relocation records are hashed because QueryGround still has unbound helpers.
# This is deliberately not a successful retail comparison of either function.
# Rows: (symbol, retail VA); each extent and hash is pinned in tests/pins.json as
# terrain_connections:src/krusty2/Terrain.cpp:0xVA.
PARTIAL = (
    # Canonical ColorMapper, GridBaseBlock and shared-texture node calls.
    # Complete section bytes and relocation destinations are preserved;
    # only the four external names in this body change.
    # The shared clipper pointer declaration renumbers its EH label from
    # $L6170 to $L6172. Both resolve to section 29 .text$x+182 with zero
    # addend; all 85 sections and 517 relocations of the old/current game
    # and fresh test objects remain identical by resolved destination.
    # Including PCVideoCard.h for the +0xc display renumbers it again
    # ($L6173 -> $L6423, still .text$x+0xb6); the body bytes are identical.
    # QueryGround's retail dead smooth-normal store renumbers it once more;
    # Load's bytes and relocation types/targets are otherwise unchanged.
    # QueryGround's named partial heights renumber it again ($L6429 -> $L6433);
    # Load's 2117 bytes and other 64 relocation records are identical.
    # Load now passes its third argument (retail 0x0050614c), not `host`, to the height field;
    # the size and relocations are unchanged, one push source differs.
    # PCVideoCard's driverColorKeyCaps member renumbers the label again
    # ($L6433 -> $L6434, still .text$x+0xb6); the body bytes and the other 64
    # relocation records are identical.
    # Naming wave 31's view-pad splits renumber it again ($L6434 -> $L6435);
    # the body bytes and the other 64 relocation records are identical.
    # Naming wave 32's view-pad splits renumber it again ($L6435 -> $L6468);
    # the body bytes and the other 64 relocation records are identical.
    # GroundFogableObject's FogVertices declaration renumbers it ($L6476 -> $L6468);
    # the body bytes and the other 64 relocation records are identical.
    # Tire.h/CollisionPoint.h's relative includes renumber it again; the body
    # bytes and the other 64 relocation records are identical.
    # Retiring the camera, visibility, keyboard and dialog views renumbers it again
    # ($L6345 -> $L6325, still .text$x+0xb6); the body bytes and the other 64
    # relocation records are identical.
    # Retiring the GridCamera, Grid1Camera and TerrainCamera views (Terrain.cpp
    # now includes Camera.h) renumbers it again ($L6325 -> $L6486); the body
    # bytes and the other 64 relocation records are identical.
    # Retiring the TerrainGameSettings view (Terrain.cpp now includes TrackGame.h)
    # renumbers it again ($L9485 -> $L9378); the body bytes and the other 64
    # relocation records are identical. The option-record and PeakHold folds
    # (TrackGame.h, TextureMapManager.h) renumber the EH label once more.
    # Including DIKeyCodes.h for the debug-key tests renumbers it again; the
    # body bytes and the other 64 relocation records are identical. Moving
    # PrepareGeometry in from its sample renumbers it again ($L9332 -> $L9386);
    # the body bytes and the other 64 relocation records are identical.
    # Splitting GridTerrain's +0x30/+0x44 pads (Griddraw.h) renumbers the EH
    # label again; the full game build's Terrain.obj is identical apart from
    # $L numbering. QueryGround's two-call corner fetch and shared face vector
    # renumber it again (two labels earlier); the body bytes and the other 64
    # relocation records are identical.
    # The TerrainVec3 -> Vec3 fold renames the operator relocations and
    # renumbers the labels again; every section's bytes are unchanged.
    # QueryGround's if/else flat branches and TerrainLengthSq renumber the EH
    # label once more ($L9373 -> $L9376); the body bytes and the other 64
    # relocation records are identical.
    # Grid1.h's ReadExtraData declaration ($L9376 -> $L9378) and Terrain.h's
    # TerrainPeakHold typedef going (W6 T2, $L9378 -> $L9377) renumber it
    # again; the body bytes and the other 64 relocation records are identical.
    # Griddraw.h's, Grid1.h's and Terrain's render target views going (W6 T4)
    # renumber it once more; the raw body pin is unchanged.
    # Merging TerrainSupport.cpp's statics and AcquireOwnedObject in before
    # Load renumbers it again (U3); the raw body pin is unchanged.
    ('?Load@Terrain@@', 0x5059d0),
    # Intentional cell-conversion repair, verified at the actual first-cell
    # boundary in test_terrain_cell_conversion; full interpolation remains partial.
    # The sampler, dot and triangle provider names are now canonical, with
    # complete bytes/relocations preserved under those explicit substitutions.
    # Re-pinned for the retail smooth-normal dead store in the even/(0,1,3)
    # flat branch (0x005082f6..0x0050843a): 3255 -> 3587 bytes.
    # Re-pinned for two behaviour repairs found by differential emulation: the
    # (0, 1, 3) smooth normal blends corners 0, 1, 2 (0x0050848c) and the height
    # keeps retail's (base + slope_x) + slope_z order: 3587 -> 3544 bytes.
    # Re-pinned for the inline-asm FloatToIntFistp helper, which replaces the
    # out-of-line FloatToInt repair with retail's two inline dword FISTPs:
    # 3544 -> 3085 bytes.
    # Re-pinned for retail's call shapes: one GetCellCorners call per arm, the
    # corner heights scaled as each vertex is built, one function-scope face
    # normal stored back when flipped, the named inverse length and the
    # grouped dot: 3085 -> 3063 bytes (strict 319 -> 1634 of 2963).
    # Re-pinned for the if/else flat branches (`if (dot < 0) face = -face;
    # *normal = face;`) and TerrainNormalize's |v|^2 through an inline
    # TerrainLengthSq with a named result, which give retail's cross-jumps,
    # copy registers and inline budget: 3063 -> 2963 bytes (strict 2934).
    ('QueryGround', 0x507c10),
)


def literal_name(obj, symbol):
    """Spell a __FILE__ literal by its checkout-relative path; the mangled name embeds the checkout."""
    if symbol.name.startswith('??_C@') and symbol.section_number > 0:
        section = obj.section(symbol.section_number)
        value = obj.data[section.raw_ptr + symbol.value:section.raw_ptr + section.raw_size].partition(b'\0')[0]
        path = posixpath.normpath(value.decode('latin1').replace('\\', '/'))
        prefix = str(ROOT).replace('\\', '/') + '/'
        if path.lower().startswith(prefix.lower()):
            return 'source:' + path[len(prefix):]
    return symbol.name


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires native VC6 and the private retail image')
class TerrainConnectionsTests(unittest.TestCase):
    def test_existing_complete_providers_and_unchanged_callers(self):
        image_path = Path(os.environ['MCM2_EXE'])
        expected = json.loads((ROOT / 'config/private_bundle_expected.json').read_text())
        self.assertEqual(hashlib.sha256(image_path.read_bytes()).hexdigest(), expected['mcm2_sha256'])
        retail = PEImage(image_path)
        col = struct.unpack('<5I', retail.bytes_at_va(0x55f338, 20))
        self.assertEqual(col[1], 0)
        _, _, count, array = struct.unpack('<4I', retail.bytes_at_va(col[4], 16))
        bases = {}
        for pointer in struct.unpack('<' + 'I' * count, retail.bytes_at_va(array, 4 * count)):
            descriptor, _, mdisp, pdisp, vdisp, _ = struct.unpack('<2I3iI', retail.bytes_at_va(pointer, 24))
            name = retail.bytes_at_va(descriptor + 8, 48).split(b'\0')[0]
            bases[name] = (mdisp, pdisp, vdisp)
        self.assertEqual(bases[b'.?AVTerrain@@'], (0, -1, 0))
        self.assertEqual(bases[b'.?AVGameObject@@'], (0, -1, 0))
        self.assertEqual(bases[b'.?AVGroundFogableObject@@'], (0x2c, -1, 0))
        for table, name, expected_bases in (
            (0x557658, b'.?AVColorMapper@@', (b'.?AVBaseObject@@',)),
            (0x553e54, b'.?AVDrawableGridNodeSharedTextures@@',
             (b'.?AVDrawableGridNode@@', b'.?AVGridNode@@')),
        ):
            locator, = struct.unpack('<I', retail.bytes_at_va(table - 4, 4))
            _, offset, _, descriptor, hierarchy = struct.unpack('<5I', retail.bytes_at_va(locator, 20))
            self.assertEqual(offset, 0)
            self.assertEqual(retail.bytes_at_va(descriptor + 8, 64).split(b'\0')[0], name)
            _, _, count, array = struct.unpack('<4I', retail.bytes_at_va(hierarchy, 16))
            bases = {}
            for pointer in struct.unpack('<' + 'I' * count, retail.bytes_at_va(array, count * 4)):
                descriptor, _, mdisp, pdisp, vdisp, _ = struct.unpack('<2I3iI', retail.bytes_at_va(pointer, 24))
                bases[retail.bytes_at_va(descriptor + 8, 64).split(b'\0')[0]] = (mdisp, pdisp, vdisp)
            for base in (name, *expected_bases):
                self.assertEqual(bases[base], (0, -1, 0))

        with tempfile.TemporaryDirectory(prefix='mcm2-terrain-connections-') as directory:
            objects = {}
            additional = tuple('src/krusty2/' + name + '.cpp'
                               for name in ('MatrixUtil', 'Quantize', 'Gridbase', 'Griddraw'))
            for source in (*SOURCES, *additional, 'tests/fixtures/terrain_connection_layout.cpp'):
                path = Path(directory) / (Path(source).stem + '.obj')
                command = [
                    sys.executable, str(ROOT / 'tools/compile.py'), str(ROOT / source),
                    '-o', str(path), '--vc6-root', os.environ['VC6_ROOT'],
                    '--profile', 'vc6_o2_mt',
                ]
                # Reconstruction calibration supplies no physics search path.
                # Require its callers and the layout fixture to work that way.
                if source.startswith('src/krusty2/'):
                    command += ['--include', str(ROOT / 'src/krusty2')]
                elif source == 'src/krusty2/QuarryStuntEvent.cpp':
                    # The quarry loader includes krusty2 headers, as in the game build.
                    command += ['--include', str(ROOT / 'src/krusty2')]
                result = subprocess.run(command, cwd=ROOT, capture_output=True, text=True, encoding='latin-1',
                    env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                objects[source] = CoffObject(path)
            provider = objects[SOURCES[3]]
            bindings = ROOT / 'src/krusty2/Terrain.bindings.json'
            for caller, (symbol, va, size) in zip(SOURCES[:3], PROVIDERS):
                entry = provider.find_symbol(symbol)
                self.assertEqual((entry.function_size, entry.extent_source), (size, 'coff_function_aux'))
                self.assertEqual(provider.symbol_extent(entry)[1], size)
                self.assertTrue(compare(retail, provider, symbol, va, size, bindings)['strict_exact'])
                obj = objects[caller]
                self.assertIn(symbol, {obj.symbol_by_index[r.symbol_index].name
                                       for r in obj.relocations if r.type == 0x14})
                retired = ('?RetireOwnedObject@Grid1Terrain@@QAEXPAVBaseObject@@@Z',
                           '?SelectQuality@OverlayTerrainView@@QAEXH@Z',
                           '?CastSegment@OverlayTerrainView@@QAEHPBUVector3@@0PAU2@HHH@Z')
                self.assertFalse(set(retired) & {s.name for s in obj.symbols})
            cases = [(c['source'], c['symbol'], int(c['target_va'], 0), c['target_size'], ROOT / c['bindings'])
                     for c in CASES if c['source'] in SOURCES]
            manifest = ROOT / 'src/krusty2/targets.json'
            for target in json.loads(manifest.read_text()):
                if 'source' not in target:
                    continue
                source = (manifest.parent / target['source']).resolve().relative_to(ROOT).as_posix()
                if source in SOURCES and target.get('expect') != 'partial':
                    cases.append((source, target['candidate_symbol_contains'], int(target['target_va'], 0),
                                  target['target_size'], manifest.parent / target['bindings']))
            for source, symbol, va, size, bindings in dict.fromkeys(cases):
                self.assertTrue(compare(retail, objects[source], symbol, va, size, bindings)['strict_exact'],
                                (source, symbol))
            check_pin(self, 'case_count:tests/test_terrain_connections.py:terrain', len(dict.fromkeys(cases)))
            # Load remains nonexact; keep its complete candidate instruction
            # bytes, while joining only the three evidenced stream calls.
            entry = provider.find_symbol('?Load@Terrain@@')
            body, size, relocations = provider.symbol_extent(entry)
            check_pin(self, pin_key('terrain_connections', SOURCES[3], 0x5059d0) + '#raw',
                      {'size': size, 'sha256': hashlib.sha256(body).hexdigest()})
            stream_calls = {'?Read@FileStream@@QAEHPAXHH@Z': (0x461640, 14),
                            '?Seek@FileStream@@QAEHHHH@Z': (0x461340, 3),
                            '?Tell@FileStream@@QAEHXZ': (0x461600, 1)}
            calls = Counter(provider.symbol_by_index[r.symbol_index].name
                            for r in relocations if r.type == 0x14)
            for symbol, (va, count) in stream_calls.items():
                self.assertEqual(calls[symbol], count)
                self.assertNotIn(symbol.replace('@FileStream@@', '@TerrainStream@@'), calls)
            import capstone
            decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
            decoder.detail = True
            for unit, symbol, va, extent, caller, caller_va, caller_extent, count in CONSTRUCTION_PROVIDERS:
                source = 'src/krusty2/' + unit + '.cpp'
                obj = objects[source]
                entry = obj.find_symbol(symbol)
                self.assertEqual((entry.function_size, entry.extent_source), (extent, 'coff_function_aux'))
                self.assertTrue(compare(retail, obj, symbol, va, extent,
                                        (ROOT / source).with_suffix('.bindings.json'))['strict_exact'], symbol)
                entry = provider.find_symbol(caller)
                _, _, relocations = provider.symbol_extent(entry)
                self.assertEqual(sum(r.type == 0x14 and provider.symbol_by_index[r.symbol_index].name == symbol
                                     for r in relocations), count)
                code = list(decoder.disasm(retail.bytes_at_va(caller_va, caller_extent), caller_va))
                self.assertEqual(sum(i.size for i in code), caller_extent)
                self.assertEqual(sum(i.mnemonic == 'call' and i.operands[0].type == capstone.x86.X86_OP_IMM
                                     and i.operands[0].imm == va for i in code), count)
            imports = {s.name for s in provider.symbols if s.section_number == 0}
            self.assertFalse(any('TerrainColorMapper' in s or 'TerrainGridBlock' in s or 'GetIdentityMatrix@@' in s
                                 or s.startswith(('??0TerrainShutdownObject', '?Shutdown@TerrainShutdownObject',
                                                  '?DrawVisible@TerrainShutdownObject', '?DrawVisibleWithDetail@TerrainShutdownObject'))
                                 for s in imports))
            decoded = list(decoder.disasm(retail.bytes_at_va(0x5059d0, 2116), 0x5059d0))
            self.assertEqual(sum(i.size for i in decoded), 2116)
            retail_calls = Counter(i.operands[0].imm for i in decoded if i.mnemonic == 'call'
                                   and i.operands[0].type == capstone.x86.X86_OP_IMM)
            for va, count in stream_calls.values():
                self.assertEqual(retail_calls[va], count)
            for symbol, va in PARTIAL:
                entry = provider.find_symbol(symbol)
                body, size, relocations = provider.symbol_extent(entry)
                records = [(r.virtual_address - entry.value, r.type,
                            literal_name(provider, provider.symbol_by_index[r.symbol_index]))
                           for r in relocations]
                check_pin(self, pin_key('terrain_connections', SOURCES[3], va),
                          {'size': size, 'sha256': hashlib.sha256(body + json.dumps(records).encode()).hexdigest()})


# --- terrain_query: Terrain query call boundaries; provider remains an explicitly partial body.
PROVIDER = '?QueryGround@Terrain@@QAEXPAUVec3@@0HPAE@Z'
CALLERS = (
    ('FollowCam', '?PlayRecordedFrame@FollowCamera@@', 0x465720, 1267, 1),
    ('VehicleCamera', '?LookAtTargetPoint@VehicleCamera@@', 0x52bcf0, 684, 1),
    ('VehicleCamera', '?ComputeLookAheadPoint@VehicleCamera@@', 0x52c510, 1267, 1),
    ('KrustyBikeCamera', '?ClampPositionAboveGround@KrustyBikeCamera@@', 0x497fa0, 217, 1),
    ('AuralScape', '?Tick@AuralScape@@', 0x403710, 1025, 1),
    ('EcoSystem', '?PlaceAuthoredObjects@EcoSystem@@', 0x459b40, 412, 1),
    ('Krusty3DObjects', '?Tick@RunwayLights@@', 0x48a760, 1509, 5),
    ('PlacementQueries', '?ClampToPlacementSquare@@', 0x4b0b80, 619, 4),
    ('bikerace', '?DrawTrack@BikeRace@@', 0x423140, 715, 6),
    ('FollowCam', '?Tick@FollowCamera@@', 0x465c20, 3672, 2),
)
TERRAIN_QUERY_SOURCES = {stem: 'src/krusty2/' + stem + '.cpp' for stem, *_ in CALLERS}


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires native VC6 and the private retail image')
class TerrainQueryConnectionsTests(unittest.TestCase):
    def test_query_receivers_arguments_and_complete_caller_preservation(self):
        import capstone
        image_path = Path(os.environ['MCM2_EXE'])
        self.assertEqual(hashlib.sha256(image_path.read_bytes()).hexdigest(),
                         '31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874')
        retail = PEImage(image_path)
        # Both primary RTTI hierarchies independently identify the shared
        # nonpolymorphic four-byte base, at the same secondary offset.
        for vtable, name in ((0x55825c, b'.?AVTerrain@@'), (0x552508, b'.?AVEcoSystem@@')):
            col = struct.unpack('<I', retail.bytes_at_va(vtable - 4, 4))[0]
            _, offset, _, descriptor, hierarchy = struct.unpack('<5I', retail.bytes_at_va(col, 20))
            self.assertEqual(offset, 0)
            self.assertEqual(retail.bytes_at_va(descriptor + 8, len(name) + 1), name + b'\0')
            _, _, count, array = struct.unpack('<4I', retail.bytes_at_va(hierarchy, 16))
            bases = {}
            for address in struct.unpack('<' + 'I' * count, retail.bytes_at_va(array, count * 4)):
                type_, _, mdisp, pdisp, vdisp, _ = struct.unpack('<2I3iI', retail.bytes_at_va(address, 24))
                bases[retail.bytes_at_va(type_ + 8, 40).split(b'\0')[0]] = (mdisp, pdisp, vdisp)
            self.assertEqual(bases[b'.?AVGroundFogableObject@@'], (0x2c, -1, 0))
        self.assertEqual(retail.bytes_at_va(0x4aae20, 9), bytes.fromhex('8bc1c70000000000c3'))
        decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        decoder.detail = True
        with tempfile.TemporaryDirectory(prefix='mcm2-terrain-query-') as directory:
            sources = dict(TERRAIN_QUERY_SOURCES)
            sources['Terrain'] = 'src/krusty2/Terrain.cpp'
            sources['layout'] = 'tests/fixtures/terrain_query_layout.cpp'
            sources['eco_layout'] = 'tests/fixtures/terrain_query_layout.cpp'
            objects = {}
            for stem, source in sources.items():
                path = Path(directory) / (stem + '.obj')
                result = subprocess.run([sys.executable, str(ROOT / 'tools/compile.py'), str(ROOT / source),
                    '-o', str(path), '--vc6-root', os.environ['VC6_ROOT'], '--profile', 'vc6_o2_mt',
                    '--include', str(ROOT / 'src/krusty2'),
                    *(['--extra', '/DCHECK_ECO'] if stem == 'eco_layout' else [])], cwd=ROOT, capture_output=True,
                    text=True, encoding='latin-1', env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                objects[stem] = CoffObject(path)
            for stem, symbol, va, size, count in CALLERS:
                obj = objects[stem]
                entry = obj.find_symbol(symbol)
                self.assertEqual(entry.function_size, size)
                _, extent, relocations = obj.symbol_extent(entry)
                self.assertEqual(extent, size)
                self.assertEqual(sum(obj.symbol_by_index[r.symbol_index].name == PROVIDER
                                     and r.type == 0x14 for r in relocations), count)
                instructions = list(decoder.disasm(retail.bytes_at_va(va, size), va))
                self.assertEqual(sum(i.size for i in instructions), size)
                self.assertEqual(sum(i.mnemonic == 'call' and i.operands[0].type == capstone.x86.X86_OP_IMM
                                     and i.operands[0].imm == 0x507c10 for i in instructions), count)
                self.assertFalse(any(s.section_number == 0 and 'QueryGround@' in s.name
                                     and s.name != PROVIDER for s in obj.symbols))
            cases = [c for c in CASES if c['source'] in TERRAIN_QUERY_SOURCES.values()]
            for case in cases:
                obj = objects[Path(case['source']).stem]
                self.assertTrue(compare(retail, obj, case['symbol'], int(case['target_va'], 0),
                                        case['target_size'], ROOT / case['bindings'])['strict_exact'],
                                (case['source'], case['symbol']))
            provider = objects['Terrain']
            entry = provider.find_symbol(PROVIDER)
            body, size, relocations = provider.symbol_extent(entry)
            self.assertEqual(entry.function_size, size)
            records = [(r.virtual_address - entry.value, r.type,
                        provider.symbol_by_index[r.symbol_index].name) for r in relocations]
            check_pin(self, pin_key('terrain_query', 'src/krusty2/Terrain.cpp', 0x507c10),
                      {'size': size, 'sha256': hashlib.sha256(body + json.dumps(records).encode()).hexdigest()})
            print(f'{len(cases)} strict caller comparisons; 23 query call boundaries and complete partial provider preserved')


# --- terrain_sampling: Existing terrain/BVH sampling calls use complete supplied implementations.
TERRAIN = 'src/krusty2/Terrain.cpp'
TREE = 'src/krusty2/BoundingBoxTreeBuild.cpp'
GRID = 'src/krusty2/GridNode.cpp'
MATRIX = 'src/krusty2/MatrixUtil.cpp'
VECTOR = 'src/krusty2/VectorCalls.cpp'
SCALE = 'src/krusty2/VectorScaleAssign.cpp'
BIKE = 'src/krusty2/Bike.cpp'
SAMPLER = '?GetCellCorners@GridNode@@QAEHHHPAMPAUVec3@@PAE@Z'
TRIANGLE = '?TriangleNormal@@YAXPBUVector3@@00PAU1@PAM@Z'
DOT = '?Vec3DotCall@@YAMPBUVec3@@0@Z'
# QueryGround reaches 0x40ae30 through TerrainNormalize's inline |v|^2 (Terrain.cpp's
# TerrainDotInline, bound to that address); the face-normal y test stays expanded.
TERRAIN_DOT = '?TerrainDotInline@@YAMABUVec3@@0@Z'


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires native VC6 and the private retail image')
class TerrainSamplingConnectionsTests(unittest.TestCase):
    def test_full_providers_callers_and_actual_grid_sampling(self):
        import capstone
        reference = Path(os.environ['MCM2_EXE']).resolve()
        self.assertEqual(hashlib.sha256(reference.read_bytes()).hexdigest(),
                         '31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874')
        retail = PEImage(reference)
        decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        decoder.detail = True
        # The constructed 0x5c-byte field object retains GridNode at offset zero.
        col, = struct.unpack('<I', retail.bytes_at_va(0x553e54 - 4, 4))
        _, offset, _, descriptor, hierarchy = struct.unpack('<5I', retail.bytes_at_va(col, 20))
        self.assertEqual(offset, 0)
        self.assertEqual(retail.bytes_at_va(descriptor + 8, 64).split(b'\0')[0],
                         b'.?AVDrawableGridNodeSharedTextures@@')
        _, _, count, array = struct.unpack('<4I', retail.bytes_at_va(hierarchy, 16))
        bases = {}
        for pointer in struct.unpack('<' + 'I' * count, retail.bytes_at_va(array, 4 * count)):
            td, _, mdisp, pdisp, vdisp, _ = struct.unpack('<2I3iI', retail.bytes_at_va(pointer, 24))
            bases[retail.bytes_at_va(td + 8, 64).split(b'\0')[0]] = (mdisp, pdisp, vdisp)
        self.assertEqual(bases[b'.?AVGridNode@@'], (0, -1, 0))
        compiler = Path(os.environ['VC6_ROOT']).resolve()
        with tempfile.TemporaryDirectory(prefix='mcm2-terrain-sampling-') as directory:
            output = Path(directory)
            fixture = 'tests/fixtures/grid_corner_compare.cpp'
            objects, paths = {}, {}
            for source in (TERRAIN, TREE, GRID, MATRIX, VECTOR, SCALE, BIKE, fixture):
                obj = output / (Path(source).stem + '.obj')
                result = subprocess.run([sys.executable, str(ROOT / 'tools/compile.py'), str(ROOT / source),
                    '-o', str(obj), '--vc6-root', str(compiler), '--profile', 'vc6_o2_mt',
                    '--include', str(ROOT / 'src/krusty2'), *(['--extra', '/Od'] if source == fixture else [])],
                    cwd=ROOT, capture_output=True, text=True, encoding='latin-1',
                    env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                objects[source], paths[source] = CoffObject(obj), obj
            for source, symbol, address, size in ((GRID, SAMPLER, 0x483910, 1067),
                                                (MATRIX, TRIANGLE, 0x4a11e0, 281),
                                                (VECTOR, DOT, 0x40ae30, 29),
                                                (SCALE, '??XBikeVec3ScaleAssign@@', 0x40ae00, 33),
                                                (TERRAIN, '??XVec3@@', 0x40ae00, 33)):
                entry = objects[source].find_symbol(symbol)
                self.assertEqual((entry.function_size, entry.extent_source), (size, 'coff_function_aux'))
                self.assertTrue(compare(retail, objects[source], symbol, address, size,
                                        (ROOT / source).with_suffix('.bindings.json'))['strict_exact'])
            self.assertFalse(any(section.name.startswith('.CRT') for section in objects[SCALE].sections))
            for source, symbol, address, size, targets in (
                (TERRAIN, '?QueryGround@Terrain@@', 0x507c10, 2963, {SAMPLER: (0x483910, 1), TRIANGLE: (0x4a11e0, 4),
                  TERRAIN_DOT: (0x40ae30, 4)}),
                (TREE, '?BuildModelTriangleTree@@', 0x42c8c0, 928, {TRIANGLE: (0x4a11e0, 1)}),
                (TREE, '?BuildTriangleMeshTree@@', 0x42cc60, 831, {TRIANGLE: (0x4a11e0, 1)}),
                (TERRAIN, '?CastSegment@Terrain@@', 0x506e90, 1654,
                 {'??XVec3@@QAEAAU0@M@Z': (0x40ae00, 1)}),
                (BIKE, '?IntegrateSteerTorque@Bike@@', 0x40a520, 2272,
                 {'??XBikeVec3ScaleAssign@@QAEAAU0@M@Z': (0x40ae00, 3)}),
            ):
                obj = objects[source]
                entry = obj.find_symbol(symbol)
                _, _, relocations = obj.symbol_extent(entry)
                instructions = list(decoder.disasm(retail.bytes_at_va(address, size), address))
                self.assertEqual(sum(i.size for i in instructions), size)
                for target, (destination, count) in targets.items():
                    self.assertEqual(sum(r.type == 0x14 and obj.symbol_by_index[r.symbol_index].name == target
                                         for r in relocations), count)
                    self.assertEqual(sum(i.mnemonic == 'call' and i.operands[0].type == capstone.x86.X86_OP_IMM
                                         and i.operands[0].imm == destination for i in instructions), count)
            imports = {s.name for s in objects[TERRAIN].symbols if s.section_number == 0}
            self.assertTrue({TRIANGLE, SAMPLER} <= imports)
            self.assertNotIn(DOT, imports)
            self.assertFalse(any('TerrainDot@@' in s or 'TerrainTriangleNormal@@' in s or 'GetCellCorners@TerrainShutdownObject' in s for s in imports))
            self.assertNotIn('?TriangleNormal@@YAXPBUTreeVec3@@00PAU1@PAM@Z',
                             {s.name for s in objects[TREE].symbols if s.section_number == 0})
            cases = [c for c in CASES if c['source'] in (TREE, GRID, MATRIX, VECTOR, SCALE)]
            for case in cases:
                self.assertTrue(compare(retail, objects[case['source']], case['symbol'], int(case['target_va'], 0),
                                        case['target_size'], ROOT / case['bindings'])['strict_exact'], case['name'])
            linker = find_child_ci(find_vc6_bin(compiler), 'link.exe')
            libraries = find_child_ci(infer_vc98_root(compiler), 'lib')
            executable = output / 'grid.exe'
            result = subprocess.run([str(linker), '/nologo', '/subsystem:console', '/base:0x100000', '/fixed',
                '/opt:ref', f'/out:{executable}', f'/libpath:{libraries}', str(paths[GRID]), str(paths[SCALE]), str(paths[fixture]),
                'kernel32.lib'], cwd=ROOT, capture_output=True, text=True, encoding='latin-1')
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            result = subprocess.run([str(executable), str(reference)], capture_output=True, text=True, timeout=60)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertIn('native leaf, descent, clamp, output and fault cases match', result.stdout)
            print(f'{len(cases)} strict provider/BVH cases; {result.stdout.strip()}')


# --- terrain_texture: Terrain texture construction uses complete existing canonical providers.
TERRAIN_TEXTURE_SOURCES = ('src/krusty2/Terrain.cpp',
           'src/krusty2/PCTexMap.cpp', 'src/krusty2/TextureManaged.cpp',
           'src/krusty2/TextureCache.cpp')
TERRAIN_TEXTURE_PROVIDERS = (
    ('??0PCTextureMap@@QAE@PAVTextureMapManager@@H@Z', 0x4c5f00, 46, TERRAIN_TEXTURE_SOURCES[1]),
    ('??0ManagedTexture@@QAE@PAVTextureMapManager@@@Z', 0x510500, 123, TERRAIN_TEXTURE_SOURCES[2]),
    ('?AddTexture@ManagedTextureGroup@@QAEXPAVManagedTexture@@@Z', 0x50c6c0, 145, TERRAIN_TEXTURE_SOURCES[3]),
)


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires native VC6 and the private retail image')
class TerrainTextureConnectionsTests(unittest.TestCase):
    def test_constructor_identity_layout_and_complete_callers(self):
        import capstone
        reference = Path(os.environ['MCM2_EXE'])
        expected = json.loads((ROOT / 'config/private_bundle_expected.json').read_text())
        self.assertEqual(hashlib.sha256(reference.read_bytes()).hexdigest(), expected['mcm2_sha256'])
        retail = PEImage(reference)
        decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        decoder.detail = True
        # Decode each actual COL and base descriptor, rather than accepting
        # an address shared with a short constructor as class identity.
        for vtable, col, names in (
            (0x555fec, 0x55e440, ('PCTextureMap', 'TextureMap', 'BaseObject')),
            (0x558430, 0x55f4c8, ('ManagedTexture', 'PCTextureMap', 'TextureMap', 'BaseObject')),
            (0x5583c0, 0x55f418, ('ManagedTextureGroup', 'BaseObject')),
        ):
            self.assertEqual(struct.unpack('<I', retail.bytes_at_va(vtable - 4, 4))[0], col)
            _, offset, cd_offset, _, hierarchy = struct.unpack('<5I', retail.bytes_at_va(col, 20))
            self.assertEqual((offset, cd_offset), (0, 0))
            _, _, count, array = struct.unpack('<4I', retail.bytes_at_va(hierarchy, 16))
            self.assertEqual(count, len(names))
            for pointer, name in zip(struct.unpack('<' + 'I' * count, retail.bytes_at_va(array, 4 * count)), names):
                descriptor, _, mdisp, pdisp, vdisp, _ = struct.unpack('<2I3iI', retail.bytes_at_va(pointer, 24))
                self.assertEqual((mdisp, pdisp, vdisp), (0, -1, 0))
                self.assertEqual(retail.bytes_at_va(descriptor + 8, len(name) + 7),
                                 ('.?AV' + name + '@@\0').encode())
        for address, size, vtable in ((0x4c5f00, 46, 0x555fec), (0x510500, 123, 0x558430)):
            code = list(decoder.disasm(retail.bytes_at_va(address, size), address))
            self.assertEqual(sum(i.size for i in code), size)
            self.assertTrue(any(i.mnemonic == 'mov' and len(i.operands) == 2
                and i.operands[0].type == capstone.x86.X86_OP_MEM and i.operands[0].mem.disp == 0
                and i.operands[1].type == capstone.x86.X86_OP_IMM and i.operands[1].imm == vtable
                for i in code))
        for address, size in ((0x505600, 455), (0x5059d0, 2116)):
            code = list(decoder.disasm(retail.bytes_at_va(address, size), address))
            self.assertEqual(sum(i.size for i in code), size)
            calls = [i.operands[0].imm for i in code if i.mnemonic == 'call'
                     and i.operands[0].type == capstone.x86.X86_OP_IMM]
            for _, provider, _, _ in TERRAIN_TEXTURE_PROVIDERS:
                self.assertEqual(calls.count(provider), 1)
            for allocation in (0x80, 0xbc):
                self.assertTrue(any(i.mnemonic == 'push' and i.operands[0].type == capstone.x86.X86_OP_IMM
                                    and i.operands[0].imm == allocation for i in code))
        with tempfile.TemporaryDirectory(prefix='mcm2-terrain-textures-') as directory:
            output = Path(directory)
            layout = output / 'layout.cpp'
            layout.write_text('\n'.join('#include "' + (ROOT / path).as_posix() + '"' for path in (
                'src/krusty2/Terrain.h', 'src/krusty2/ManagedTexture.h'))
                + '\n#include <stddef.h>\n' + '\n'.join('typedef char Check%d[(%s) ? 1 : -1];' % (n, condition)
                for n, condition in enumerate((
                    'sizeof(PCTextureMap) == 0x80 && sizeof(TerrainSurfaceBase) == 0x80',
                    'sizeof(ManagedTexture) == 0xbc && sizeof(TerrainSurface) == 0xbc',
                    'offsetof(PCTextureMap, averageColor) == offsetof(TerrainSurfaceBase, averageColor)',
                    'offsetof(PCTextureMap, textureSurface) == offsetof(TerrainSurfaceBase, textureSurface)',
                    'sizeof(TextureContext) == sizeof(TerrainSurfaceDesc)',
                    'offsetof(TextureContext, manager) == offsetof(TerrainSurfaceDesc, manager)',
                    'offsetof(TextureContext, opaqueGroup) == offsetof(TerrainSurfaceDesc, registry)',
                    'offsetof(ManagedTexture, group) == 0x90',
                    'offsetof(ManagedTextureGroup, managedTextures) == 0x44',
                ))))
            objects = {}
            for source in (*TERRAIN_TEXTURE_SOURCES, str(layout)):
                path = output / (Path(source).stem + '.obj')
                command = [sys.executable, str(ROOT / 'tools/compile.py'), str(ROOT / source), '-o', str(path),
                           '--vc6-root', os.environ['VC6_ROOT'], '--profile', 'vc6_o2_mt']
                if source == TERRAIN_TEXTURE_SOURCES[0]:
                    command += ['--include', str(ROOT / 'src/krusty2')]
                result = subprocess.run(command, cwd=ROOT, capture_output=True, text=True, encoding='latin-1',
                                        env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                objects[source] = CoffObject(path)
            for symbol, va, size, source in TERRAIN_TEXTURE_PROVIDERS:
                obj = objects[source]
                self.assertEqual(obj.find_symbol(symbol).function_size, size)
                self.assertTrue(compare(retail, obj, symbol, va, size,
                                       ROOT / Path(source).with_suffix('.bindings.json'))['strict_exact'])
            # AcquireOwnedObject and Load, the two callers, are both Terrain.cpp's.
            obj = objects[TERRAIN_TEXTURE_SOURCES[0]]
            imports = {s.name for s in obj.symbols if s.section_number == 0 and s.storage_class == 2}
            for symbol, _, _, _ in TERRAIN_TEXTURE_PROVIDERS:
                self.assertIn(symbol, imports)
            self.assertFalse(any('@TerrainSurface' in name for name in imports))
            cases = [(c['source'], c['symbol'], int(c['target_va'], 0), c['target_size'], ROOT / c['bindings'])
                     for c in CASES if c['source'] in TERRAIN_TEXTURE_SOURCES]
            manifest = ROOT / 'src/krusty2/targets.json'
            for target in json.loads(manifest.read_text()):
                if 'source' not in target or target.get('expect') == 'partial':
                    continue
                source = (manifest.parent / target['source']).resolve().relative_to(ROOT).as_posix()
                if source in TERRAIN_TEXTURE_SOURCES:
                    cases.append((source, target['candidate_symbol_contains'], int(target['target_va'], 0),
                                  target['target_size'], manifest.parent / target['bindings']))
            for source, symbol, va, size, bindings in dict.fromkeys(cases):
                self.assertTrue(compare(retail, objects[source], symbol, va, size, bindings)['strict_exact'],
                                (source, symbol))
            check_pin(self, 'case_count:tests/test_terrain_connections.py:terrain_texture', len(dict.fromkeys(cases)))
            print('%d strict terrain texture caller/provider comparisons preserved' % len(dict.fromkeys(cases)))


# --- texture_loader: Check actual texture/material provider imports and unchanged full callers.
EXE=Path(os.environ.get('MCM2_EXE',ROOT/'work/game/mcm2.exe'))
LOADER='?TerrainLoadTexture@@YAPAVTextureMap@@PAVTextureMapManager@@PBDHPAVPalette8@@HHHPAUTextureContext@@HIHH@Z'
MATERIAL={'??0SoultreeMaterial@@QAE@H@Z',
 '?Attach@SoultreeMaterial@@QAEPAV1@PAVRenderTarget@@PBUTextureContext@@PAVTextureMapManager@@H@Z',
 '?CopyFrom@SoultreeMaterial@@QAEXPBV1@@Z'}
@unittest.skipUnless(os.environ.get('VC6_ROOT') and EXE.is_file(),'requires VC6_ROOT and private retail image')
class TextureLoaderConnections(unittest.TestCase):
    def test_shared_signatures_and_complete_caller_proof(self):
        self.assertEqual(sha256_file(EXE),'31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874')
        retail=PEImage(EXE)
        self.assertEqual(retail.bytes_at_va(0x445cd0,5),bytes.fromhex('68d0000000'))
        for site,target in ((0x445cf4,0x4fefe0),(0x445d46,0x4ff0b0),(0x445d85,0x5000f0)):
            call=retail.bytes_at_va(site,5)
            self.assertEqual(call[0],0xe8)
            self.assertEqual(site+5+struct.unpack('<i',call[1:])[0],target)
        sources={name:'src/krusty2/'+name+'.cpp' for name in
          ('Texmap','SoultreeMaterial','BikeNumberPainter','FontTexture','TrackOverlay','EcoSystem','SceneManager')}
        sources.update({'Particles':'src/krusty2/Particles.cpp',
            'Terrain':'src/krusty2/Terrain.cpp',
            'motion':'src/krusty2/D3DIMSoultreeMotnctrl.cpp',
            'layout':'tests/fixtures/texture_loader_layout.cpp'})
        with tempfile.TemporaryDirectory(prefix='mcm2-texture-connections-') as temp:
            objects={}
            for name,source in sources.items():
                obj=Path(temp)/(name+'.obj')
                result=subprocess.run([sys.executable,str(ROOT/'tools/compile.py'),str(ROOT/source),
                    '-o',str(obj),'--vc6-root',os.environ['VC6_ROOT'],'--profile','vc6_o2_mt',
                    '--include',str(ROOT/'src/krusty2')],
                    cwd=ROOT,capture_output=True,text=True,encoding='latin-1',
                    env={**os.environ,'PYTHONPATH':str(ROOT)})
                self.assertEqual(result.returncode,0,result.stdout+result.stderr)
                objects[name]=CoffObject(obj)
            def imports(obj):
                return {obj.symbol_by_index[r.symbol_index].name for r in obj.relocations
                    if obj.symbol_by_index[r.symbol_index].section_number==0}
            def definitions(obj):
                return {s.name for s in obj.symbols if s.section_number>0 and s.storage_class==2}
            self.assertIn(LOADER,definitions(objects['Texmap']))
            for name in ('SoultreeMaterial','BikeNumberPainter','FontTexture','TrackOverlay','EcoSystem','Particles','Terrain'):
                calls=imports(objects[name])
                self.assertIn(LOADER,calls,name)
                self.assertEqual({s for s in calls if s.startswith('?TerrainLoadTexture@@')},{LOADER})
            self.assertTrue(MATERIAL<=definitions(objects['SoultreeMaterial']) & imports(objects['motion']))
            self.assertFalse(any('SceneItem@@' in s for s in imports(objects['motion'])))
            source_names={source:name for name,source in sources.items()}
            matched=set()
            for case in CASES:
                if case['source'] not in source_names:continue
                name=source_names[case['source']]
                result=compare(retail,objects[name],case['symbol'],int(case['target_va'],0),
                    case['target_size'],ROOT/case['bindings'])
                self.assertTrue(result['strict_exact'],result)
                matched.add((name,int(case['target_va'],0)))
            self.assertTrue({('Texmap',0x50a590),('SoultreeMaterial',0x4fefe0),
                ('SoultreeMaterial',0x4ff0b0),('SoultreeMaterial',0x5000f0),
                ('SceneManager',0x4eb570)}<=matched)
            self.assertGreaterEqual(len(matched),236)
            physics_matches=set()
            for target_file in ('src/krusty2/targets.json',):
                path=ROOT/target_file
                for case in json.loads(path.read_text()):
                    source=(path.parent/case['source']).resolve().relative_to(ROOT).as_posix()
                    if source not in source_names or case.get('expect','exact')!='exact':continue
                    result=compare(retail,objects[source_names[source]],case['candidate_symbol_contains'],
                        int(case['target_va'],0),case['target_size'],path.parent/case['bindings'])
                    self.assertTrue(result['strict_exact'],result)
                    physics_matches.add((source,int(case['target_va'],0)))
            self.assertGreaterEqual(len(physics_matches),54)


# --- palette_getter: Existing primary palette objects retain their scalar lookup-table call boundaries.
PALETTE_GETTER_SOURCES = ('src/krusty2/Pixtrans.cpp',)
FILENAMES = PALETTE_GETTER_SOURCES
PROOFS = ('src/krusty2/Quantize.cpp', 'src/krusty2/Palette8.cpp',
          'src/krusty2/Texmap.cpp', 'src/krusty2/PCTexMap.cpp')
RENAMES = {'?GetIndexFrom%s@TextureColorMapperView@@QAEPAEXZ' % n:
           '?GetIndexFrom%s@ColorMapper@@QAEPAEXZ' % n for n in ('555', '565')}
NATIVE = ((PALETTE_GETTER_SOURCES[0], 'int Convert24To8(', '?Convert24To8@@', 0x4d0aa0, 232),
          (PALETTE_GETTER_SOURCES[0], 'int Convert565To8(', '?Convert565To8@@', 0x4d0b90, 171),
          (PROOFS[0], 'unsigned char* ColorMapper::GetIndexFrom555(', '?GetIndexFrom555@ColorMapper@@', 0x4de280, 7),
          (PROOFS[0], 'unsigned char* ColorMapper::GetIndexFrom565(', '?GetIndexFrom565@ColorMapper@@', 0x4de290, 7))


def whole_object(obj, roots=(ROOT,)):
    """Keep all nondebug contents; normalize only the enumerated source paths."""
    sections = [s for s in obj.sections if not s.name.startswith('.debug')]
    prefixes = [str(root).replace('\\', '/') + '/' for root in roots]

    def filename(data):
        value, nul, tail = data.partition(b'\0')
        path = value.decode('latin1').replace('\\', '/')
        for prefix in prefixes:
            if nul and path.lower().startswith(prefix.lower()) and path[len(prefix):] in FILENAMES:
                return ('source:' + path[len(prefix):]).encode() + nul + tail
        return data

    def name(symbol):
        if symbol.name.startswith('??_C@') and symbol.section_number > 0:
            section = obj.section(symbol.section_number)
            data = obj.data[section.raw_ptr + symbol.value:section.raw_ptr + section.raw_size]
            normalized = filename(data)
            if normalized != data:
                return normalized.split(b'\0')[0].decode()
        return symbol.name

    keys, anonymous = {}, {}
    for section in sections:
        labels = tuple(sorted((name(s), s.value) for s in obj.symbols
                       if s.section_number == section.index and (s.storage_class == 2 or s.type == 32)))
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

    rows = []
    for section in sections:
        data = obj.data[section.raw_ptr:section.raw_ptr + section.raw_size] if section.raw_ptr else bytes(section.raw_size)
        relocations = [(r.virtual_address, r.type, target(obj.symbol_by_index[r.symbol_index]))
                       for r in obj.relocations if r.section_number == section.index]
        rows.append((keys[section.index], section.characteristics, filename(data).hex(), relocations))
    return sorted(rows, key=lambda row: repr(row[0]))


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires authentic native VC6 and hash-pinned private retail')
class PaletteGetterConnections(unittest.TestCase):
    def test_complete_objects_primary_producers_and_scalar_converters(self):
        import capstone
        image_path = Path(os.environ['MCM2_EXE']).resolve()
        self.assertEqual(hashlib.sha256(image_path.read_bytes()).hexdigest(),
                         '31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874')
        image = PEImage(image_path)
        decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        def decode(va, size):
            code = list(decoder.disasm(image.bytes_at_va(va, size), va))
            self.assertEqual(sum(i.size for i in code), size)
            return {i.address:(i.mnemonic, i.op_str) for i in code}
        for vt, col, td, name in ((0x557658,0x55eaf0,0x5720a8,b'.?AVColorMapper@@'),
                                  (0x555aa4,0x55ded0,0x56f7f0,b'.?AVPalette8@@')):
            self.assertEqual(struct.unpack('<I',image.bytes_at_va(vt-4,4))[0],col)
            self.assertEqual(struct.unpack('<5I',image.bytes_at_va(col,20))[1:4],(0,0,td))
            self.assertEqual(image.bytes_at_va(td+8,len(name)+1),name+b'\0')
        # Allocation -> complete primary ColorMapper -> Palette8's mapper field.
        expected = {
            0x4dde4b:('push','0x18b10'), 0x4dde6a:('call','0x4ddf40'),
            0x4ddf7d:('mov','dword ptr [esi], 0x557658'),
            0x4b6e30:('call','0x4dddd0'), 0x4b6e38:('mov','dword ptr [esi + 0x708], eax'),
            0x50a758:('mov','ecx, dword ptr [ebp + 0x708]'),
            0x50a90f:('mov','edx, dword ptr [ebp + 0x708]'),
            0x50aa68:('mov','ecx, dword ptr [esp + 0x3c]'), 0x50aa6c:('push','ecx'),
            0x50aa85:('call','dword ptr [edx + 0x10]'),
            0x50aaca:('mov','edx, dword ptr [esp + 0x30]'), 0x50aad3:('push','edx'),
            0x50aaee:('call','dword ptr [eax + 0x14]'),
            0x4c64f3:('mov','edx, dword ptr [esp + 0x114]'), 0x4c64ff:('push','edx'),
            0x4c651c:('call','0x4d1d20'), 0x4c6523:('add','esp, 0x34'),
            0x4d1dce:('mov','eax, dword ptr [esp + 0x28]'), 0x4d1dda:('push','eax'),
            0x4d1df6:('call','0x4d0b90'),
            0x4d1f0c:('mov','ecx, dword ptr [esp + 0x28]'), 0x4d1f18:('push','ecx'),
            0x4d1f34:('call','0x4d0c40'),
            0x4d212e:('mov','edx, dword ptr [esp + 0x28]'), 0x4d213a:('push','edx'),
            0x4d2156:('call','0x4d0aa0'),
        }
        instructions = {}
        for va,size in ((0x4dddd0,201),(0x4ddf40,689),(0x4b6c00,630),
                        (0x50a590,1442),(0x4c6080,2129),(0x4d1d20,1964)):
            instructions.update(decode(va,size))
        for at,instruction in expected.items():
            self.assertEqual(instructions[at],instruction,(hex(at),instructions[at]))
        self.assertEqual(struct.unpack('<2I',image.bytes_at_va(0x555fec+4*4,8)),(0x4c69c0,0x4c6080))
        # The reviewed-nonexact CreateSurface is only decoded here, not counted strict.
        self.assertEqual(decode(0x4c69ca,7)[0x4c69ca],('mov','edx, dword ptr [esp + 0xe4]'))
        self.assertEqual(decode(0x4c69fe,3)[0x4c69fe],('mov','dword ptr [ebp + 0x2c], edx'))
        callers = (('?Convert24To8@@',0x4d0aa0,232,0x4de280,[0x4d0afa]),
                   ('?Convert565To8@@',0x4d0b90,171,0x4de290,[0x4d0be4]),
                   ('?Convert555To8@@',0x4d0c40,242,0x4de280,[0x4d0cac,0x4d0ce1]))
        for symbol,va,size,target,sites in callers:
            code=decode(va,size)
            self.assertEqual([at for at,op in code.items() if op==('call',hex(target))],sites)
            self.assertEqual(code[va+4],('mov','ecx, dword ptr [esp + 0x20]'))
        # The halver's and ditherer's receivers are the unchanged seventh/eleventh caller arguments.
        for va,size,expected_ops in (
            (0x4cee30,41,{0x4cee34:('mov','ebx, dword ptr [esp + 0x68]'),
                           0x4cee52:('mov','ecx, ebx'),0x4cee54:('call','0x4de280')}),
            (0x4cf2a0,39,{0x4cf2b0:('mov','esi, dword ptr [esp + 0x90]'),
                           0x4cf2c0:('mov','ecx, esi'),0x4cf2c2:('call','0x4de280')})):
            code=decode(va,size)
            for at,op in expected_ops.items():self.assertEqual(code[at],op)
        for va,offset in ((0x4de280,0x710),(0x4de290,0x8710)):
            self.assertEqual(list(decode(va,7).values()),[('lea','eax, [ecx + %s]'%hex(offset)),('ret','')])

        compiler=Path(os.environ['VC6_ROOT'])
        pins=json.loads((ROOT/'tests/fixtures/palette_getter_objects.json').read_text())
        strict=0
        with tempfile.TemporaryDirectory(prefix='mcm2-palette-') as directory:
            output=Path(directory)
            def compile_source(source,stem,fixture=False):
                path=output/(stem+'.obj')
                command=[sys.executable,str(ROOT/'tools/compile.py'),str(source),'-o',str(path),
                         '--vc6-root',str(compiler),'--profile','vc6_o2_mt']
                if fixture:command+=['--include',str(ROOT/'src/krusty2')]
                result=subprocess.run(command,cwd=ROOT,capture_output=True,text=True,encoding='latin1',
                                      env={**os.environ,'PYTHONPATH':str(ROOT)})
                self.assertEqual(result.returncode,0,result.stdout+result.stderr)
                return path,CoffObject(path)
            objects={}
            for i,source in enumerate(PALETTE_GETTER_SOURCES+PROOFS):
                _,obj=compile_source(ROOT/source,'unit%d'%i);objects[source]=obj
                if source in PALETTE_GETTER_SOURCES:
                    rows=whole_object(obj)
                    check_pin(self,'palette_getter:'+source,{'sections':len(rows),'relocations':sum(len(r[3])for r in rows),
                              'sha256':hashlib.sha256(json.dumps(rows).encode()).hexdigest()})
                    self.assertFalse(any(s.name in RENAMES for s in obj.symbols))
                for case in CASES:
                    if case['source']!=source:continue
                    proof=compare(image,obj,case['symbol'],int(case['target_va'],0),case['target_size'],ROOT/case['bindings'])
                    self.assertTrue(proof['strict_exact'],proof);strict+=1
            for source,rows in pins['getter_calls'].items():
                obj=objects[source]
                found=[]
                for row in rows:
                    entry=obj.find_symbol(row['caller']);body,size,relocs=obj.symbol_extent(entry)
                    found.extend((entry.name,r.virtual_address-entry.value,obj.symbol_by_index[r.symbol_index].name)
                                 for r in relocs if obj.symbol_by_index[r.symbol_index].name in RENAMES.values())
                self.assertEqual(sorted(set(found)),sorted((r['caller'],r['offset'],r['callee'])for r in rows))
            # The whole-object pin above includes every complete nonexact body, not selected windows.
            native=output/'providers.cpp'
            native.write_text('#include "Pixtrans.h"\n#include "TextureMap.h"\n#include "Quantize.h"\n'+
                              '\n'.join(extract((ROOT/src).read_text(),sig)for src,sig,_,_,_ in NATIVE)+'\n')
            native_path,obj=compile_source(native,'providers',True)
            def function(obj,query):
                entry=obj.find_symbol(query);body,size,rels=obj.symbol_extent(entry)
                return body,size,[(r.virtual_address-entry.value,r.type,obj.symbol_by_index[r.symbol_index].name)for r in rels]
            for source,_,query,va,size in NATIVE:
                self.assertEqual(function(obj,query),function(objects[source],query))
                self.assertTrue(compare(image,obj,query,va,size,ROOT/Path(source).with_suffix('.bindings.json'))['strict_exact'])
                strict+=1
            self.assertEqual({s.name for s in obj.symbols if s.section_number==0 and s.storage_class==2},
                             {'?DitherConvert@@YAHPAXHHHHH0000PAVColorMapper@@@Z'})
            self.assertFalse(any(s.raw_size and (s.name.startswith('.CRT')or s.characteristics&0xc0)
                                 for s in obj.sections if not s.name.startswith('.debug')))
            fixture_path,_=compile_source(ROOT/'tests/fixtures/palette_getter_compare.cpp','fixture',True)
            executable=output/'palette.exe'
            result=subprocess.run([str(find_child_ci(find_vc6_bin(compiler),'link.exe')),
                '/nologo','/subsystem:console','/base:0x100000','/fixed','/opt:ref','/out:'+str(executable),
                '/libpath:'+str(find_child_ci(infer_vc98_root(compiler),'lib')),
                str(native_path),str(fixture_path),'kernel32.lib'],cwd=ROOT,capture_output=True,text=True,encoding='latin1')
            self.assertEqual(result.returncode,0,result.stdout+result.stderr)
            result=subprocess.run([str(executable),str(image_path)],capture_output=True,text=True,timeout=90)
            self.assertEqual(result.returncode,0,result.stdout+result.stderr)
            self.assertEqual(result.stdout.strip(),'Palette getters: 8139 cases, 22 access faults, scalar buffers and aliases match')
            check_pin(self, 'case_count:tests/test_terrain_connections.py:palette_getter', strict)
            print('%d strict checks; one complete object; six calls; '%strict+result.stdout.strip())


if __name__ == '__main__':
    unittest.main()
