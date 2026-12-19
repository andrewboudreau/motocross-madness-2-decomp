"""Vehicle gearbox, model and particle callers joined to their providers.

Retail facts and native checks, one section per join; a section's name is
the item suffix of its pins (tests/pins.json):
- vehicle_gearbox: Vehicle gearbox providers, complete caller emissions and scalar boundaries.
- vehicle_model: Check complete vehicle-camera/audio callers against actual scene providers.
- particle_emitter: Genuine particle-emitter construction and primary Spark setter connections.
"""
from __future__ import annotations
import hashlib
import json
import os
import subprocess
import sys
import tempfile
import unittest
import struct
from collections import Counter
from pathlib import Path
from types import SimpleNamespace
from mcm2tool.coff import CoffObject
from mcm2tool.pe import PEImage
from mcm2tool.pin_registry import check_pin, key as pin_key, near_miss
from mcm2tool.toolchain import find_child_ci, find_vc6_bin, infer_vc98_root, sha256_file
from tools.match import compare
from tools.run_calibration import CASES
from mcm2tool.rtti import parse_rtti
from test_edit_box_on_char import extract
from object_views import whole_object


# --- vehicle_gearbox: Vehicle gearbox providers, complete caller emissions and scalar boundaries.
ROOT = Path(__file__).resolve().parents[1]
SOURCES = ('src/krusty2/Vehicle.cpp', 'src/krusty2/KrustyBike.cpp',
           'src/krusty2/Bike.cpp',
           'src/krusty2/BikeAI.cpp', 'src/krusty2/Powertrain.cpp')
PROVIDERS = (('??0EngineGearbox@@', 0x4d2940, 1542, 36),
             ('?UpdateThrottle@EngineGearbox@@', 0x4d2f50, 215, 12),
             ('?AutoShift@EngineGearbox@@', 0x4d3030, 373, 8),
             ('?DriveForce@EngineGearbox@@', 0x4d31b0, 388, 28))


def cases():
    rows = [(c['source'], c['symbol'], int(c['target_va'], 0), c['target_size'], c['bindings'])
            for c in CASES if c['source'] in SOURCES]
    for base in ('src/krusty2', 'samples/physics'):
        for manifest in (ROOT / base).rglob('targets.json'):
            for target in json.loads(manifest.read_text()):
                if not target.get('source') or not target.get('bindings'):
                    continue
                source = (manifest.parent / target['source']).resolve().relative_to(ROOT).as_posix()
                if source in SOURCES:
                    rows.append((source, target['candidate_symbol_contains'], int(target['target_va'], 0),
                                 target['target_size'], (manifest.parent / target['bindings']).relative_to(ROOT).as_posix()))
    return list(dict.fromkeys(rows))


def fingerprint(obj, symbol):
    entry = obj.find_symbol(symbol)
    body, size, relocs = obj.symbol_extent(entry)
    def source_filename(symbol):
        if not symbol.name.startswith('??_C@') or symbol.section_number <= 0:
            return None
        section = obj.sections[symbol.section_number - 1]
        value = obj.data[section.raw_ptr + symbol.value:section.raw_ptr + section.raw_size].split(b'\0')[0]
        filename = value.decode('latin1').replace('\\', '/')
        for source in SOURCES:
            if filename.endswith('/' + source):
                return 'source-filename:' + source
        return None

    def section_identity(number, visiting=()):
        section = obj.sections[number - 1]
        public = tuple(sorted((source_filename(s) or s.name, s.value) for s in obj.symbols
                              if s.section_number == number and s.storage_class == 2))
        if public:
            return ('public-section', public)
        # New public COMDATs can renumber later local targets. Anonymous sections
        # retain their ordinal among anonymous sections, flags, complete payload
        # and relocation destinations; distinct storage is not collapsed.
        anonymous = [sec.index for sec in obj.sections if not sec.name.startswith('.debug') and
                     not any(s.section_number == sec.index and s.storage_class == 2 for s in obj.symbols)]
        ordinal = anonymous.index(number)
        data = (obj.data[section.raw_ptr:section.raw_ptr + section.raw_size]
                if section.raw_ptr else bytes(section.raw_size))
        base = ('anonymous-section', ordinal, section.name, section.characteristics, data.hex())
        if number in visiting:
            return base + (('cycle', visiting.index(number)),)
        destinations = []
        for relocation in obj.relocations:
            if relocation.section_number != number:
                continue
            symbol = obj.symbol_by_index[relocation.symbol_index]
            if symbol.section_number > 0:
                destination = (section_identity(symbol.section_number, visiting + (number,)), symbol.value)
            else:
                destination = ('external', symbol.name, symbol.value, symbol.section_number)
            destinations.append((relocation.virtual_address, relocation.type, destination))
        return base + (tuple(destinations),)

    def identity(target):
        # Local label spelling and COFF section numbering are disposable. Their
        # stable public/anonymous section identity and exact offset are retained.
        if target.section_number > 0 and target.storage_class in (3, 6) and target.name.startswith(('$L', '$T')):
            return section_identity(target.section_number)
        if target.name.startswith('??_C@') and target.section_number > 0:
            section = obj.sections[target.section_number - 1]
            value = obj.data[section.raw_ptr + target.value:section.raw_ptr + section.raw_size].split(b'\0')[0]
            filename = value.decode('latin1').replace('\\', '/')
            # Physical __FILE__ spelling depends on the checkout location.
            # Normalize only a complete recognized source-path suffix.
            for source in SOURCES:
                if filename.endswith('/' + source):
                    return 'source-filename:' + source
        return target.name
    targets = [(r.virtual_address - entry.value, r.type,
                identity(obj.symbol_by_index[r.symbol_index]),
                obj.symbol_by_index[r.symbol_index].value) for r in relocs]
    return hashlib.sha256(body + json.dumps(targets).encode()).hexdigest()


class VehicleGearboxFingerprintTests(unittest.TestCase):
    def test_local_labels_preserve_destination_and_byte_identity(self):
        entry = SimpleNamespace(value=0)
        target = SimpleNamespace(name='$L100', section_number=3, storage_class=6, value=16)
        first = SimpleNamespace(name='?First', section_number=3, storage_class=2, value=0)
        second = SimpleNamespace(name='?Second', section_number=4, storage_class=2, value=0)
        sections = [SimpleNamespace(index=i, name='.text', characteristics=0x20,
                                    raw_ptr=0, raw_size=0) for i in range(1, 5)]
        reloc = SimpleNamespace(virtual_address=1, type=6, symbol_index=1, section_number=1)
        obj = SimpleNamespace(find_symbol=lambda symbol: entry, symbol_by_index={1: target},
                              symbol_extent=lambda symbol: (b'\xa1\x00\x00\x00\x00', 5, [reloc]),
                              symbols=[target, first, second], sections=sections, data=b'', relocations=[])
        original = fingerprint(obj, 'method')
        target.name = '$L109'
        self.assertEqual(fingerprint(obj, 'method'), original)
        target.value = 20
        self.assertNotEqual(fingerprint(obj, 'method'), original)
        target.value = 16
        # Inserting a new earlier section shifts all existing numbers, while
        # the local destination remains exactly ?First+16.
        obj.sections.insert(0, SimpleNamespace(index=1, name='.text', characteristics=0x20,
                                              raw_ptr=0, raw_size=0))
        for i, section in enumerate(obj.sections, 1):
            section.index = i
        target.section_number += 1
        first.section_number += 1
        second.section_number += 1
        self.assertEqual(fingerprint(obj, 'method'), original)
        target.section_number = second.section_number
        self.assertNotEqual(fingerprint(obj, 'method'), original)
        target.section_number = first.section_number
        obj.symbol_extent = lambda symbol: (b'\xa3\x00\x00\x00\x00', 5, [reloc])
        self.assertNotEqual(fingerprint(obj, 'method'), original)
        obj.symbol_extent = lambda symbol: (b'\xa1\x00\x00\x00\x00', 5, [reloc])
        target.section_number, target.storage_class, target.name = 0, 2, '?ExternalOne'
        external = fingerprint(obj, 'method')
        target.name = '?ExternalTwo'
        self.assertNotEqual(fingerprint(obj, 'method'), external)

        # Anonymous local destinations retain payload and relocation identity;
        # inserting an unrelated public COMDAT does not change that identity.
        target.name, target.storage_class, target.section_number, target.value = '$L2', 6, 1, 0
        dependency = SimpleNamespace(name='?Dependency', section_number=0, storage_class=2, value=0)
        anonymous = SimpleNamespace(index=1, name='.rdata', characteristics=0x40, raw_ptr=1, raw_size=4)
        anonymous_reloc = SimpleNamespace(virtual_address=0, type=6, symbol_index=2, section_number=1)
        obj.symbols = [target, dependency]
        obj.symbol_by_index = {1: target, 2: dependency}
        obj.sections = [anonymous]
        obj.data = b'\0\x11\x22\x33\x44'
        obj.relocations = [anonymous_reloc]
        anonymous_original = fingerprint(obj, 'method')
        obj.data = b'\0\x12\x22\x33\x44'
        self.assertNotEqual(fingerprint(obj, 'method'), anonymous_original)
        obj.data = b'\0\x11\x22\x33\x44'
        dependency.name = '?DifferentDependency'
        self.assertNotEqual(fingerprint(obj, 'method'), anonymous_original)
        dependency.name = '?Dependency'
        public = SimpleNamespace(name='?NewComdat', section_number=1, storage_class=2, value=0)
        obj.symbols.append(public)
        obj.sections.insert(0, SimpleNamespace(index=1, name='.text', characteristics=0x20, raw_ptr=0, raw_size=0))
        anonymous.index = target.section_number = anonymous_reloc.section_number = 2
        self.assertEqual(fingerprint(obj, 'method'), anonymous_original)


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires authentic native VC6 and the private retail image')
class VehicleGearboxConnectionsTests(unittest.TestCase):
    def test_complete_providers_callers_layout_and_scalar_boundaries(self):
        import capstone
        image = Path(os.environ['MCM2_EXE']).resolve()
        self.assertEqual(hashlib.sha256(image.read_bytes()).hexdigest(),
                         '31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874')
        retail = PEImage(image)
        decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        decoder.detail = True
        partials = {tuple(row) for row in json.loads(
            (ROOT / 'tests/fixtures/vehicle_gearbox_partials.json').read_text())['partials']}
        with tempfile.TemporaryDirectory(prefix='mcm2-gearbox-') as directory:
            output = Path(directory)
            fixture = 'tests/fixtures/vehicle_gearbox_boundaries.cpp'
            objects, paths = {}, {}
            for index, source in enumerate((*SOURCES, fixture)):
                obj = output / ('unit%d.obj' % index)
                result = subprocess.run([sys.executable, str(ROOT / 'tools/compile.py'), str(ROOT / source),
                    '-o', str(obj), '--vc6-root', os.environ['VC6_ROOT'], '--profile', 'vc6_o2_mt',
                    '--include', str(ROOT / 'src/krusty2')], cwd=ROOT, capture_output=True,
                    text=True, encoding='latin1', env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                objects[source], paths[source] = CoffObject(obj), obj
            addresses = {}
            for symbol, va, size, popped in PROVIDERS:
                entry = objects[SOURCES[4]].find_symbol(symbol)
                self.assertEqual((entry.function_size, entry.extent_source), (size, 'coff_function_aux'))
                self.assertTrue(compare(retail, objects[SOURCES[4]], symbol, va, size,
                    ROOT / 'src/krusty2/Powertrain.bindings.json')['strict_exact'])
                instructions = list(decoder.disasm(retail.bytes_at_va(va, size), va))
                self.assertEqual(sum(i.size for i in instructions), size)
                returns = [i for i in instructions if i.mnemonic == 'ret']
                self.assertTrue(returns)
                self.assertTrue(all(i.operands[0].imm == popped for i in returns))
                addresses[entry.name] = va
            strict = preserved = 0
            connected_callers = {}
            for source, symbol, va, size, binding in cases():
                obj = objects[source]
                result = compare(retail, obj, symbol, va, size, ROOT / binding)
                key = (source, symbol, va, size)
                if key not in partials:
                    self.assertTrue(result['strict_exact'], key)
                    strict += 1
                else:
                    check_pin(self, pin_key('gearbox', source, va), near_miss(result, fingerprint(obj, symbol)))
                    preserved += 1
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
                    connected_callers[(source, entry.name)] = connected
            self.assertEqual(preserved, len(partials))
            production_calls = sum(sum(c.values()) for (s, _), c in connected_callers.items() if s in SOURCES[:3])
            self.assertEqual(production_calls, 5)
            for source in SOURCES:
                self.assertFalse(any(('UpdateThrottle@VehicleSpeedState' in s.name or
                                     'AutoShift@VehicleSpeedState' in s.name or
                                     'DriveForce@VehicleWheelAux' in s.name or
                                     'DriveForce@BikeWheelQ' in s.name or
                                     '??0VehicleSpeedState' in s.name) for s in objects[source].symbols))
            compiler = Path(os.environ['VC6_ROOT'])
            executable = output / 'boundaries.exe'
            result = subprocess.run([str(find_child_ci(find_vc6_bin(compiler), 'link.exe')), '/nologo',
                '/subsystem:console', f'/out:{executable}', f'/libpath:{find_child_ci(infer_vc98_root(compiler), "lib")}',
                str(paths[SOURCES[4]]), str(paths[fixture]), 'kernel32.lib'], cwd=ROOT,
                capture_output=True, text=True, encoding='latin1')
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            result = subprocess.run([str(executable)], capture_output=True, text=True, timeout=30)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertEqual(result.stdout.strip(), 'Gearbox boundaries: 48 native cases passed')
            print('%d strict bodies, %d full partial fingerprints, five production calls; %s' %
                  (strict, preserved, result.stdout.strip()))


# --- vehicle_model: Check complete vehicle-camera/audio callers against actual scene providers.
EXE = Path(os.environ.get('MCM2_EXE', ROOT / 'work/game/mcm2.exe'))
VEHICLE_MODEL_PROVIDERS = {
    '?GetAxes@SoultreeObject@@QAEXPAUVec3@@0@Z': (0x4fc4f0, 71),
    '?GetPosition@SoultreeObject@@QAEPAUVec3@@PAU2@@Z': (0x4fc970, 33),
    '?GetPositionIn@SoultreeObject@@QAEXPAV1@PAUVec3@@@Z': (0x4fc9a0, 134),
    '?FindByName@SoultreeObject@@QAEPAV1@PBD@Z': (0x4fdae0, 84),
    '?ClearFlag14c@SoultreeObject@@QAEXXZ': (0x4fdb50, 11),
    '?ClearScreenRects@D3DIMSoultreeObject@@QAEXXZ': (0x4444e0, 55),
}
FOLLOWING = ('?CreateFollowing@SoultreeSoundEmitter@@QAEPAV1@PAVRenderTarget@@PBD1'
             'PAVSoultreeObject@@UDS3DBuffer@@KMMHH@Z')
CALLERS = ('VehicleCamera', 'BikeCamera', 'KrustyBikeCamera', 'AuralScape',
           'racesnd', 'TrackOverlay')


@unittest.skipUnless(os.environ.get('VC6_ROOT') and EXE.is_file(),
                     'requires VC6_ROOT and private retail image')
class VehicleModelConnections(unittest.TestCase):
    def test_full_callers_layout_and_existing_provider_closure(self):
        expected = json.loads((ROOT / 'config/private_bundle_expected.json').read_text())
        self.assertEqual(sha256_file(EXE), expected['mcm2_sha256'])
        retail = PEImage(EXE)
        classes = {c.name: c for c in parse_rtti(retail)}
        for name in ('SoultreeObject', 'D3DIMSoultreeObject'):
            cls = classes[name]
            self.assertEqual({r.object_offset for r in cls.vtable_records}, {0, 12})
            for base, offset in (('SoultreeObject', 0), ('QuadTreeObject', 0),
                                 ('GameObject', 12)):
                relation = next(b for b in cls.bases if b.name == base)
                self.assertEqual((relation.mdisp, relation.pdisp), (offset, -1))
        self.assertEqual(classes['D3DIMSoultreeObject'].direct_bases, ['SoultreeObject'])

        sources = {name: 'src/krusty2/' + name + '.cpp'
                   for name in CALLERS + ('D3DIMSoulTree', 'SceneManager', 'ProCircuitProcs')}
        sources.update({'soultree': 'src/krusty2/soultree.cpp',
                        'layout': 'tests/fixtures/vehicle_model_layout.cpp'})
        with tempfile.TemporaryDirectory(prefix='mcm2-vehicle-models-') as temp:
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

            def definitions(obj):
                return {s.name for s in obj.symbols
                        if s.section_number > 0 and s.storage_class == 2}

            all_imports = set()
            for name in CALLERS:
                names = imports(objects[name])
                self.assertFalse(any('UnknownVehiclePart' in symbol for symbol in names))
                self.assertTrue(set(VEHICLE_MODEL_PROVIDERS) & names, name)
                all_imports.update(names)
            self.assertTrue(set(VEHICLE_MODEL_PROVIDERS) <= all_imports)
            self.assertIn(FOLLOWING, definitions(objects['AuralScape']))
            # Scene::ReadStaticModels and ReadAnimations (a near miss) call it.
            self.assertIn(FOLLOWING, imports(objects['SceneManager']))

            for symbol, (va, size) in VEHICLE_MODEL_PROVIDERS.items():
                name = 'D3DIMSoulTree' if va == 0x4444e0 else 'soultree'
                bindings = (ROOT / 'src/krusty2/D3DIMSoulTree.bindings.json'
                            if name == 'D3DIMSoulTree' else
                            ROOT / 'src/krusty2/soultree.bindings.json')
                self.assertIn(symbol, definitions(objects[name]))
                result = compare(retail, objects[name], symbol, va, size, bindings)
                self.assertTrue(result['strict_exact'], result)

            by_source = {source: name for name, source in sources.items()}
            matched = []
            for case in CASES:
                if case['source'] not in by_source:
                    continue
                result = compare(retail, objects[by_source[case['source']]], case['symbol'],
                                 int(case['target_va'], 0), case['target_size'],
                                 ROOT / case['bindings'])
                self.assertTrue(result['strict_exact'], result)
                matched.append(case)
            self.assertGreaterEqual(len(matched), 405)
            self.assertTrue(any(case['symbol'] == FOLLOWING for case in matched))
            self.assertTrue(any(int(case['target_va'], 0) == 0x4d59a0 for case in matched))


# --- particle_emitter: Genuine particle-emitter construction and primary Spark setter connections.
def unit(name):
 """The source file of an emitter class: Steam keeps its own, ParticleEmitterSteam.cpp; the other four share ParticleEmitter.cpp."""
 return 'src/krusty2/'+('ParticleEmitterSteam' if name=='SteamParticleEmitter' else 'ParticleEmitter')+'.cpp'
@unittest.skipUnless(os.name=='nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),'authentic VC6/private retail required')
class ParticleEmitterConnections(unittest.TestCase):
 def test_complete_classes_callers_and_actual_setter(self):
  pe=PEImage(os.environ['MCM2_EXE'])
  self.assertEqual(hashlib.sha256(Path(os.environ['MCM2_EXE']).read_bytes()).hexdigest(),'31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874')
  pins=json.loads((ROOT/'tests/fixtures/particle_emitter_objects.json').read_text())
  targets=json.loads((ROOT/'samples/physics/effects/targets.json').read_text())
  with tempfile.TemporaryDirectory(prefix='mcm2-emitters-')as tmp:
   out=Path(tmp);compiled={};paths={};vc=Path(os.environ['VC6_ROOT'])
   def compile_source(source,name=None):
    if source in compiled:return compiled[source]
    path=Path(source);path=path if path.is_absolute() else ROOT/source
    obj=out/((name or str(len(compiled)))+'.obj')
    result=subprocess.run([sys.executable,str(ROOT/'tools/compile.py'),str(path),'-o',str(obj),'--vc6-root',str(vc),'--profile','vc6_o2_mt','--include',str(ROOT/'src/krusty2')],capture_output=True,text=True,encoding='latin1',env={**os.environ,'PYTHONPATH':str(ROOT)})
    self.assertEqual(result.returncode,0,result.stdout+result.stderr)
    compiled[source]=CoffObject(obj);paths[source]=obj;return compiled[source]
   for source in pins['objects']:
    o=compile_source(source)
    rows = whole_object(o, tuple(pins['objects']), (ROOT,))
    check_pin(self,'particle_emitter:'+source,dict(sections=len(rows),relocations=sum(len(x[-1])for x in rows),sha256=hashlib.sha256(json.dumps(rows,separators=(',',':')).encode()).hexdigest()))
   strict=0
   for row in targets:
    source=str((ROOT/'samples/physics/effects'/row['source']).resolve().relative_to(ROOT)).replace('\\','/')
    if source not in pins['objects']:continue
    self.assertTrue(compare(pe,compiled[source],row['candidate_symbol_contains'],int(row['target_va'],16),row['target_size'],ROOT/'samples/physics/effects'/row['bindings'])['strict_exact'],row)
    strict+=1
   # Four admitted classes plus the unchanged DirtSpray header consumer, and the eight vector
   # constants that moved in with EmitterVec3Constants.cpp.
   check_pin(self,'case_count:tests/test_vehicle_connections.py:particle_emitter#targets',strict)
   for row in pins['caller_strict']:
    self.assertTrue(compare(pe,compiled[row['source']],row['symbol'],int(row['target_va'],16),row['target_size'],ROOT/row['bindings'])['strict_exact'],row)
    strict+=1
   check_pin(self,'case_count:tests/test_vehicle_connections.py:particle_emitter#caller_strict',len(pins['caller_strict']))
   classes={c.name:c for c in parse_rtti(pe)}
   for row in pins['rtti']:
    table=int(row['vtable'],16);col=int(row['col'],16)
    self.assertEqual(struct.unpack('<I',pe.bytes_at_va(table-4,4))[0],col)
    words=struct.unpack('<5I',pe.bytes_at_va(col,20));self.assertEqual(words[1],0)
    self.assertEqual(pe.bytes_at_va(words[3]+8,80).split(b'\0')[0],('.?AV'+row['class']+'@@').encode())
    self.assertTrue(any(b.name=='GameObject' and b.mdisp==0 and b.pdisp==-1 for b in classes[row['class']].bases))
   # The existing inherited methods retain their complete independently registered extents.
   for table in pins['inherited_vtables']:
    rtti=next(x for x in pins['rtti']if x['class']==table['class']);va=int(rtti['vtable'],16)
    obj=compiled[unit(table['class'])];vptr=obj.find_symbol('??_7'+table['class']+'@@6B@')
    rels={r.virtual_address-vptr.value:obj.symbol_by_index[r.symbol_index].name for r in obj.relocations if r.section_number==vptr.section_number and r.virtual_address>=vptr.value}
    self.assertEqual(len(rels),28)
    # VC6 emits a weak vector-deleting spelling referring to its scalar body.
    self.assertEqual(rels[0],'??_E'+table['class']+'@@UAEPAXI@Z')
    weak=next(x for x in obj.symbols if x.name==rels[0])
    self.assertEqual((weak.storage_class,weak.aux_count),(105,1))
    fallback,search=struct.unpack_from('<II',obj.data,obj.sym_ptr+(weak.index+1)*18)
    self.assertEqual(search,2)
    self.assertEqual(obj.symbol_by_index[fallback].name,'??_G'+table['class']+'@@UAEPAXI@Z')
    for slot,prefix in ((0,'??_G'),(10,'?Tick@'),(27,'?Create@')):
     name=prefix+table['class']
     target=next(x for x in targets if Path(x['source']).name==Path(unit(table['class'])).name and x['candidate_symbol_contains']==name)
     self.assertEqual(struct.unpack('<I',pe.bytes_at_va(va+slot*4,4))[0],int(target['target_va'],16))
     if slot:self.assertTrue(rels[slot*4].startswith(name+'@@'))
    for row in table['slots']:
     self.assertEqual(rels[row['slot']*4],row['symbol'])
     self.assertEqual(struct.unpack('<I',pe.bytes_at_va(va+row['slot']*4,4))[0],int(row['va'],16))
     provider=compile_source(row['source']);binding=ROOT/row['source'].replace('.cpp','.bindings.json')
     self.assertTrue(compare(pe,provider,row['symbol'],int(row['va'],16),row['extent'],binding)['strict_exact'],row)
     strict+=1
   for source,symbol,va,size in (
    ('src/krusty2/gameobj.cpp','??0GameObject@@QAE@H@Z',0x468ca0,149),
    ('src/krusty2/gameobj.cpp','??1GameObject@@UAE@XZ',0x468d60,97),
    ('src/krusty2/FastMath.cpp','?FastSqrt@@YAMM@Z',0x460b50,85),
    ('src/krusty2/Particles.cpp','?AddParticle@ParticleManager',0x4baa50,158)):
    provider=compile_source(source)
    self.assertTrue(compare(pe,provider,symbol,va,size,ROOT/source.replace('.cpp','.bindings.json'))['strict_exact'],symbol)
    strict+=1
   # Exact producer instructions include allocator sizes, ctor ECX, returned-field stores,
   # and primary slot27 dispatch. No whole LoadBike strict claim is made.
   import capstone
   md=capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_32)
   for window in pins['producer_windows']+pins['setter_windows']+pins['constructor_evidence']:
    for address,mnemonic,operands in window['instructions']:
     instruction=next(md.disasm(pe.bytes_at_va(int(address,16),16),int(address,16)))
     self.assertEqual((instruction.mnemonic,instruction.op_str),(mnemonic,operands))
   calls={}
   for source in ('src/krusty2/Bike.cpp','src/krusty2/Vehicle.cpp'):
    obj=compiled[source]
    for old,new in pins['renames'].items():
     self.assertFalse(any(s.name==old for s in obj.symbols))
     calls[new]=calls.get(new,0)+sum(r.type==20 and obj.symbol_by_index[r.symbol_index].name==new for r in obj.relocations)
   self.assertEqual(sorted(calls.values()),[1,1,1,1,3])
   layout=out/'layout.cpp'
   layout.write_text('#include "Bike.h"\n#include "ParticleEmitters.h"\n#include <stddef.h>\n'
    'typedef char L[(sizeof(DustParticleEmitter)==0x80 && sizeof(DirtChunkParticleEmitter)==0x608 && '
    'sizeof(SteamParticleEmitter)==0x47c && offsetof(SteamParticleEmitter,emitting)==0x60 && '
    'sizeof(SparkParticleEmitter)==0x60c && offsetof(SparkParticleEmitter,burstPending)==0x60 && '
    'offsetof(SparkParticleEmitter,launchVelocity)==0x78 && sizeof(Vec3)==sizeof(ParticleVec3))?1:-1];\n')
   compile_source(str(layout),'layout')
   helper=out/'helper.cpp';helper.write_text('#include "ParticleEmitters.h"\n'+extract((ROOT/'src/krusty2/ParticleEmitter.cpp').read_text(),'void SparkParticleEmitter::SetPosition(')+'\n')
   obj=compile_source(str(helper),'helper');symbol='?SetPosition@SparkParticleEmitter@@QAEXUParticleVec3@@@Z'
   def body(o):
    s=o.find_symbol(symbol);raw,size,rels=o.symbol_extent(s);return raw,[(r.virtual_address-s.value,r.type,o.symbol_by_index[r.symbol_index].name)for r in rels]
   self.assertEqual(body(obj),body(compiled['src/krusty2/ParticleEmitter.cpp']))
   self.assertTrue(compare(pe,obj,symbol,0x4b9dc0,49,ROOT/'src/krusty2/ParticleEmitter.bindings.json')['strict_exact']);strict+=1
   self.assertFalse(body(obj)[1]);self.assertFalse([s for s in obj.symbols if s.storage_class==2 and s.section_number==0])
   fixture='tests/fixtures/particle_emitter_position_compare.cpp';compile_source(fixture,'fixture')
   exe=out/'emitter.exe';link=find_child_ci(find_vc6_bin(vc),'link.exe');lib=find_child_ci(infer_vc98_root(vc),'lib')
   result=subprocess.run([str(link),'/nologo','/subsystem:console','/base:0x100000','/fixed','/opt:ref','/out:'+str(exe),'/libpath:'+str(lib),str(paths[str(helper)]),str(paths[fixture]),'kernel32.lib'],capture_output=True,text=True,encoding='latin1')
   self.assertEqual(result.returncode,0,result.stdout+result.stderr)
   result=subprocess.run([str(exe),os.environ['MCM2_EXE']],capture_output=True,text=True,timeout=30)
   self.assertEqual(result.returncode,0,result.stdout+result.stderr)
   self.assertEqual(result.stdout.strip(),'Emitter position: 3200 cases, 1024 modeled access faults')
   check_pin(self,'case_count:tests/test_vehicle_connections.py:particle_emitter',strict)
  print(f'{strict} strict comparisons; four whole objects; seven joined calls; '+result.stdout.strip())


if __name__ == '__main__':
    unittest.main()
