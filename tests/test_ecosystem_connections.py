"""EcoSystem, vegetation and visibility tree callers joined to their providers.

Retail facts and native checks, one section per join; a section's name is
the item suffix of its pins (tests/pins.json):
- eco_light: One existing light-lookup signature correction, complete callers and native bodies.
- eco_quadtree: Shared EcoSystem tree interfaces and finite actual Insert/allocator behavior.
- vegetation: Private retained prototype: actual vegetation getters and unchanged query consumers.
- visibility: Five visibility call joins retain full objects and execute actual helper closure.
"""
import hashlib
import json
import os
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from mcm2tool.coff import CoffObject
from mcm2tool.pe import PEImage
from mcm2tool.pin_registry import check_pin, key as pin_key
from mcm2tool.toolchain import find_child_ci, find_vc6_bin, infer_vc98_root
from tools.match import compare
from tools.run_calibration import CASES
from test_edit_box_on_char import extract as eco_light_extract
from test_edit_box_draw import signature as eco_light_signature
from object_views import whole_object
from mcm2tool.rtti import parse_rtti
from test_collision_point_consumers import definition


# --- eco_light: One existing light-lookup signature correction, complete callers and native bodies.
ROOT = Path(__file__).resolve().parents[1]
OLD = '?FindLightOfType@LightManager@@QAEPAVEcoLightEmitterView@@H@Z'
GET = '?FindLightOfType@LightManager@@QAEPAVLightEmitter@@H@Z'
ADD = '?AddLight@LightManager@@QAEXPAVLightEmitter@@@Z'


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires authentic VC6 and hash-pinned retail')
class EcoLightConnections(unittest.TestCase):
    def test_complete_objects_receivers_return_prefix_and_actual_helpers(self):
        import capstone
        image = Path(os.environ['MCM2_EXE']).resolve()
        pe = PEImage(image)
        self.assertEqual(hashlib.sha256(pe.data).hexdigest(),
                         '31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874')
        decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        def instruction(address, mnemonic, operands):
            row = next(decoder.disasm(pe.bytes_at_va(address, 16), address))
            self.assertEqual((row.mnemonic, row.op_str), (mnemonic, operands), hex(address))
        for table, col, name in ((0x555144, 0x55d6e0, b'.?AVLightManager@@\0'),
                                  (0x5550cc, 0x55d690, b'.?AVLightEmitter@@\0')):
            self.assertEqual(struct.unpack('<I', pe.bytes_at_va(table-4, 4))[0], col)
            values = struct.unpack('<5I', pe.bytes_at_va(col, 20))
            self.assertEqual(values[1], 0)
            self.assertEqual(pe.bytes_at_va(values[3]+8, len(name)), name)
        # Actual manager allocation -> primary constructor -> event field -> Create arg4.
        for args in (
            (0x4deee0, 'push', '0x11c'), (0x4deee5, 'call', '0x4a3010'),
            (0x4def03, 'mov', 'ecx, eax'), (0x4def05, 'call', '0x49e390'),
            (0x4def11, 'mov', 'dword ptr [ebp + 0x7c], eax'),
            (0x4df963, 'mov', 'ecx, dword ptr [ebp + 0x7c]'),
            (0x4df966, 'push', 'ecx'), (0x4df972, 'call', '0x4594d0'),
            (0x45952f, 'mov', 'edx, dword ptr [esp + 0x2c]'),
            (0x45953d, 'mov', 'dword ptr [esi + 0x4c], edx'),
            (0x49e395, 'mov', 'esi, ecx'),
            (0x49e39f, 'mov', 'dword ptr [esi], 0x555144'),
            (0x49e3d8, 'mov', 'eax, esi'),
            # Actual emitter allocation/creation and unchanged pointer passed to AddLight.
            (0x4efe02, 'mov', 'ecx, eax'), (0x4efe04, 'call', '0x49deb0'),
            (0x49deb9, 'mov', 'esi, ecx'),
            (0x49df1b, 'mov', 'dword ptr [esi], 0x5550cc'),
            (0x49df7e, 'mov', 'eax, esi'),
            (0x4efe49, 'mov', 'ecx, eax'), (0x4efe4b, 'call', '0x49e230'),
            (0x4efe56, 'mov', 'dword ptr [edi + edx], eax'),
            (0x4efe5f, 'mov', 'eax, dword ptr [edi + eax]'),
            (0x4efe6a, 'mov', 'ecx, dword ptr [esp + 0x134]'),
            (0x4efe71, 'push', 'eax'), (0x4efe72, 'call', '0x49e470'),
            # The actual provider stores the input pointer and returns it unchanged.
            (0x49e477, 'mov', 'dword ptr [ecx + edx*4 + 0x30], eax'),
            (0x49e47b, 'mov', 'dword ptr [eax + 0xa4], ecx'),
            (0x4a01a5, 'cmp', 'dword ptr [ebx + 0x2c], edi'),
            (0x4a01ba, 'mov', 'eax, dword ptr [ecx + eax*4 + 0x30]'),
        ):
            instruction(*args)
        pins = json.loads((ROOT/'tests/fixtures/eco_light_objects.json').read_text())
        self.assertEqual(pins['renames'], {OLD: GET})
        with tempfile.TemporaryDirectory(prefix='mcm2-eco-light-') as temporary:
            out = Path(temporary)
            compiled, paths = {}, {}
            def compile_source(key, source, extra=()):
                path = out/('unit%d.obj' % len(paths))
                command = [sys.executable, str(ROOT/'tools/compile.py'), str(source), '-o', str(path),
                    '--vc6-root', os.environ['VC6_ROOT'], '--profile', 'vc6_o2_mt',
                    '--include', str(ROOT/'src/krusty2')]
                result = subprocess.run(command+list(extra), cwd=ROOT, capture_output=True,
                    text=True, encoding='latin1', env={**os.environ, 'PYTHONPATH':str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout+result.stderr)
                paths[key] = path
                compiled[key] = CoffObject(path)
                return compiled[key]
            for source in pins['objects']:
                obj = compile_source(source, ROOT/source)
                rows = whole_object(obj, 
                                  tuple(pins['objects']) + ('src/krusty2/ContainerList.h',), (ROOT,))
                actual = dict(sections=len(rows), relocations=sum(len(x[-1]) for x in rows),
                    sha256=hashlib.sha256(json.dumps(rows,separators=(',',':')).encode()).hexdigest())
                check_pin(self, 'eco_light:' + source, actual)
            strict = 0
            for case in pins['strict_cases']:
                result = compare(pe, compiled[case['source']], case['symbol'], int(case['va'],0),
                    case['size'], (ROOT/case['source']).with_suffix('.bindings.json'))
                self.assertTrue(result['strict_exact'], result)
                strict += 1
            scene = next(c for c in CASES if c['source']=='src/krusty2/SceneManager.cpp'
                         and c['target_va']=='0x004efb20')
            self.assertTrue(compare(pe, compiled[scene['source']], scene['symbol'], 0x4efb20, 1040,
                                    ROOT/scene['bindings'])['strict_exact'])
            strict += 1
            caller = compiled['src/krusty2/EcoSystem.cpp']
            entry = caller.find_symbol('?LightingChanged@EcoSystem@@QAEXXZ')
            raw, size, relocs = caller.symbol_extent(entry)
            self.assertEqual([(r.virtual_address-entry.value, r.type) for r in relocs
                if caller.symbol_by_index[r.symbol_index].name==GET], [(12,20),(75,20),(89,20)])
            self.assertNotIn(OLD, {s.name for s in caller.symbols})
            for address in (0x45a9ab,0x45a9ea,0x45a9f8):
                instruction(address, 'call', '0x4a0190')
            # EcoSystem.h includes LightEmitter.h; LightingChanged reads the
            # emitter's ambient colour (+0x54) and direction (+0x70).
            layout = out/'eco_layout.cpp'
            layout.write_text('#include "EcoSystem.h"\n#include <stddef.h>\n'
                'typedef char E[(offsetof(EcoSystem,lightManager)==0x4c && '
                'offsetof(LightEmitter,ambientRGBA)==0x54 && '
                'offsetof(LightEmitter,lightDirection)==0x70)?1:-1];\n')
            compile_source('layout', layout)
            code = (ROOT/'src/krusty2/LightEmitter.cpp').read_text()
            helpers = out/'helpers.cpp'
            # NULL as VC98's headers define it in C++ (the unit has it from <string.h>).
            helpers.write_text('#ifndef NULL\n#define NULL 0\n#endif\n#include "LightEmitter.h"\n'+
                eco_light_extract(code,'LightEmitter* LightManager::FindLightOfType(')+'\n'+
                eco_light_extract(code,'void LightManager::AddLight(')+'\n')
            obj = compile_source('helpers', helpers)
            for symbol, va, extent in ((GET,0x4a0190,52),(ADD,0x49e470,23)):
                self.assertEqual(eco_light_signature(obj,symbol),eco_light_signature(compiled['src/krusty2/LightEmitter.cpp'],symbol))
                self.assertTrue(compare(pe,obj,symbol,va,extent,
                    ROOT/'src/krusty2/LightEmitter.bindings.json')['strict_exact'])
                self.assertFalse(obj.symbol_extent(obj.find_symbol(symbol))[2])
                strict += 1
            self.assertFalse([s for s in obj.symbols if s.storage_class==2 and s.section_number==0])
            fixture = compile_source('fixture', ROOT/'tests/fixtures/eco_light_compare.cpp')
            for symbol in (GET,ADD):
                self.assertEqual(sum(fixture.symbol_by_index[r.symbol_index].name==symbol
                                     for r in fixture.relocations if r.type==20),1)
            compiler = Path(os.environ['VC6_ROOT'])
            executable = out/'eco-light.exe'
            result = subprocess.run([str(find_child_ci(find_vc6_bin(compiler),'link.exe')),
                '/nologo','/subsystem:console','/base:0x100000','/fixed','/opt:ref',
                '/out:'+str(executable),'/libpath:'+str(find_child_ci(infer_vc98_root(compiler),'lib')),
                str(paths['helpers']),str(paths['fixture']),'kernel32.lib'],
                capture_output=True,text=True,encoding='latin1')
            self.assertEqual(result.returncode,0,result.stdout+result.stderr)
            result = subprocess.run([str(executable),str(image)],capture_output=True,text=True,timeout=30)
            self.assertEqual(result.returncode,0,result.stdout+result.stderr)
            self.assertEqual(result.stdout.strip(),'Eco light: 4480 cases, 192 independently modeled AV')
            check_pin(self,'case_count:tests/test_ecosystem_connections.py:eco_light',strict)
        print('%d strict checks; %d complete objects; three calls; ' % (strict, len(pins['objects']))+result.stdout.strip())


# --- eco_quadtree: Shared EcoSystem tree interfaces and finite actual Insert/allocator behavior.
SOURCES=('src/krusty2/EcoSystem.cpp',
         'src/krusty2/Quadtree.cpp','src/krusty2/VisibilityQuadTree.cpp')
FILENAMES=SOURCES
ALLOCATOR='src/krusty2/BlockAllocator.cpp'
INSERT='?Insert@QuadTree@@QAEXPAVQuadTreeObject@@IMM@Z'


@unittest.skipUnless(os.name=='nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires authentic VC6 and private retail')
class EcoQuadTreeConnectionsTests(unittest.TestCase):
    def test_complete_callers_primary_receivers_and_actual_insert_closure(self):
        import capstone
        exe=Path(os.environ['MCM2_EXE']);image=PEImage(exe)
        self.assertEqual(hashlib.sha256(exe.read_bytes()).hexdigest(),
                         '31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874')
        md=capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_32);md.detail=True
        def decode(va,size):
            ins=list(md.disasm(image.bytes_at_va(va,size),va))
            self.assertEqual(sum(i.size for i in ins),size)
            return {i.address:(i.mnemonic,i.op_str)for i in ins}
        classes={c.name:c for c in parse_rtti(image)}
        for name,table,col,offset in (
            ('QuadTree',0x55763c,0x55ea58,0),('QuadTreeObject',0x5511c4,0x55b038,0),
            ('Vegetation',0x5524f8,0x55bef0,0),('VisibilityQuadTree',0x558dfc,0x55fac8,0),
            ('VisibilityQuadTree',0x558d8c,0x55fa40,0x874)):
            self.assertEqual(struct.unpack('<I',image.bytes_at_va(table-4,4))[0],col)
            words=struct.unpack('<5I',image.bytes_at_va(col,20));self.assertEqual(words[1],offset)
            self.assertEqual(image.bytes_at_va(words[3]+8,80).split(b'\0')[0],('.?AV'+name+'@@').encode())
            self.assertTrue(any(r.object_offset==offset and table in r.vtables for r in classes[name].vtable_records))
        for cls,base,offset in [('VisibilityQuadTree','QuadTree',0),('VisibilityQuadTree','GameObject',0x874),('Vegetation','QuadTreeObject',0)]:
            self.assertTrue(any(b.name==base and b.mdisp==offset and b.pdisp==-1 for b in classes[cls].bases))
        instructions={}
        for va,size in [(0x52d340,138),(0x52d3f0,103),(0x456650,58),(0x4598d0,455),(0x45aad0,771)]:
            instructions.update(decode(va,size))
        expected={
            0x52d37d:('mov','dword ptr [esi], 0x558dfc'),
            0x52d369:('lea','edi, [esi + 0x874]'),
            0x52d383:('mov','dword ptr [edi], 0x558d8c'),
            0x52d389:('mov','dword ptr [0x68aba4], esi'),
            0x52d425:('mov','dword ptr [0x68aba4], ecx'),
            0x456654:('mov','word ptr [eax + 4], cx'),
            0x456658:('mov','byte ptr [eax + 8], 0xff'),
            0x45665c:('mov','dword ptr [eax], 0x5524f8'),
            0x456680:('mov','dl, byte ptr [ecx + 0x599]'),
            0x456686:('mov','byte ptr [eax + 8], dl'),
            0x45994e:('mov','edx, dword ptr [esi + 0x38]'),
            0x459954:('mov','ecx, ebp'),0x459956:('add','ecx, edx'),
            0x459958:('call','0x4567a0'),
            0x4599eb:('mov','ecx, dword ptr [0x68aba4]'),
            0x4599f8:('call','0x4dc8c0'),0x459a08:('mov','edi, eax'),
            0x459a21:('push','eax'),0x459a22:('push','edi'),
            0x459a23:('add','ecx, dword ptr [esi + 0x38]'),0x459a26:('push','ecx'),
            0x459a27:('mov','ecx, dword ptr [0x68aba4]'),0x459a2d:('call','0x4dcac0'),
            0x45aba4:('mov','ecx, dword ptr [0x68aba4]'),0x45abaa:('call','0x4dd750'),
            0x45abaf:('mov','ecx, dword ptr [0x68aba4]'),0x45abb5:('call','0x4dd600'),
            0x45abba:('mov','edi, eax'),0x45ad91:('mov','ecx, dword ptr [0x68aba4]'),
            0x45ad97:('call','0x4dd600'),
            0x45abc6:('mov','al, byte ptr [edi + 8]'),0x45abc9:('mov','cl, byte ptr [esi + 0x599]'),
            0x45abcf:('cmp','al, cl'),0x45abd1:('jne','0x45ad91'),
        }
        for va,op in expected.items():self.assertEqual(instructions[va],op,hex(va))
        insert=decode(0x4dcac0,627)
        self.assertEqual({at:op[1]for at,op in insert.items()if op[0]=='call'},
                         {0x4dcc25:'dword ptr [eax + 4]',0x4dccbb:'0x4dd130',0x4dcd05:'0x4ddce0',0x4dcd11:'0x4ddce0'})
        self.assertEqual(insert[0x4dccf7],('ret','0x10'))
        self.assertEqual(insert[0x4dcd2e],('jmp','0x4dcc21'))
        self.assertEqual(insert[0x4dcaf0],('mov','word ptr [edx + 4], si'))
        pins=json.loads((ROOT/'tests/fixtures/eco_quadtree_objects.json').read_text())
        vc=Path(os.environ['VC6_ROOT']);link=find_child_ci(find_vc6_bin(vc),'link.exe')
        with tempfile.TemporaryDirectory(prefix='mcm2-eco-tree-')as directory:
            output=Path(directory);objects={};paths={}
            def compile_source(source,name,fixture=False):
                path=output/(name+'.obj')
                args=[sys.executable,str(ROOT/'tools/compile.py'),str(source),'-o',str(path),
                      '--vc6-root',str(vc),'--profile','vc6_o2_mt','--include',str(ROOT/'src/krusty2')]
                if fixture:args+=['--extra','/Od']
                r=subprocess.run(args,cwd=ROOT,capture_output=True,text=True,encoding='latin1',env={**os.environ,'PYTHONPATH':str(ROOT)})
                self.assertEqual(r.returncode,0,r.stdout+r.stderr)
                return path,CoffObject(path)
            for index,source in enumerate((*SOURCES,ALLOCATOR)):
                paths[source],objects[source]=compile_source(ROOT/source,str(index))
                if source in SOURCES:
                    view=whole_object(objects[source],FILENAMES)
                    check_pin(self,'eco_quadtree:'+source,{'sections':len(view),'relocations':sum(len(r[-1])for r in view),
                              'sha256':hashlib.sha256(json.dumps(view,separators=(',',':')).encode()).hexdigest()})
            cases=[(c['source'],c['symbol'],int(c['target_va'],0),c['target_size'],ROOT/c['bindings'])for c in CASES if c['source']in (*SOURCES,ALLOCATOR)]
            for parent in ('src/krusty2','samples/physics'):
                for manifest in (ROOT/parent).rglob('targets.json'):
                    for target in json.loads(manifest.read_text()):
                        if 'source'not in target or target.get('expect')=='partial' or not target.get('bindings'):continue
                        source=(manifest.parent/target['source']).resolve().relative_to(ROOT).as_posix()
                        if source in SOURCES:
                            cases.append((source,target['candidate_symbol_contains'],int(target['target_va'],0),target['target_size'],manifest.parent/target['bindings']))
            cases=list(dict.fromkeys(cases))
            check_pin(self,'case_count:tests/test_ecosystem_connections.py:eco_quadtree',len(cases))
            for source,symbol,va,size,bindings in cases:
                self.assertTrue(compare(image,objects[source],symbol,va,size,bindings)['strict_exact'],(source,symbol))
            result=compare(image,objects[SOURCES[1]],INSERT,0x4dcac0,627,ROOT/'src/krusty2/Quadtree.bindings.json')
            self.assertFalse(result['strict_exact'])
            check_pin(self,pin_key('score','src/krusty2/Quadtree.cpp',0x4dcac0),
                      {'size':result['candidate_size'],'strict':result['strict_match']['matching_positions'],
                       'mismatches':[m['offset']for m in result['strict_match']['mismatches']]})
            inventory=[]
            for source in SOURCES[:1]:
                obj=objects[source]
                for r in obj.relocations:
                    if obj.section(r.section_number).name.startswith('.debug'):continue
                    name=obj.symbol_by_index[r.symbol_index].name
                    self.assertNotIn(name,pins['renames'])
                    if name in pins['renames'].values():
                        syms=[s for s in obj.symbols if s.section_number==r.section_number and s.type==32 and s.value<=r.virtual_address]
                        s=max(syms,key=lambda s:s.value)
                        inventory.append([source,s.name,name,r.virtual_address-s.value,r.type])
            check_pin(self,'inventory:src/krusty2/EcoSystem.cpp',sorted(inventory))
            layout=output/'layout.cpp'
            layout.write_text('#include "'+(ROOT/'src/krusty2/Quadtree.h').as_posix()+'"\n#include <stddef.h>\n'+''.join(
                f'typedef char A{i}[({condition})?1:-1];\n'for i,condition in enumerate([
                    'sizeof(QuadTree)==0x874','sizeof(QuadTreeNode)==20','sizeof(QuadTreeItemLink)==20','sizeof(BlockAllocator)==40',
                    'offsetof(QuadTreeObject,queryStamp)==4','offsetof(QuadTreeObject,sortKey)==6','offsetof(QuadTreeObject,objectTypeId)==8',
                    'offsetof(QuadTree,rootNode)==0x5c','offsetof(QuadTree,itemPool)==0x60',
                    'offsetof(QuadTree,liveNodeCount)==0x854','offsetof(QuadTree,objectCount)==0x85c',
                    'offsetof(QuadTreeNode,children)==4','offsetof(QuadTreeNode,itemList)==8',
                    'offsetof(QuadTreeNode,yCenter)==12','offsetof(QuadTreeNode,yHalfExtent)==16',
                    'sizeof(void(QuadTree::*)(QuadTreeObject*,unsigned int,float,float))==4'])))
            compile_source(layout,'layout')
            eco_layout=output/'eco_layout.cpp'
            eco_layout.write_text('#include "'+(ROOT/'src/krusty2/EcoSystem.h').as_posix()+'"\n#include <stddef.h>\n'+''.join(
                f'typedef char B{i}[({condition})?1:-1];\n'for i,condition in enumerate([
                    'sizeof(Vegetation)==28','sizeof(QuadTreeObject)==12',
                    'offsetof(Vegetation,queryStamp)==4','offsetof(Vegetation,sortKey)==6',
                    'offsetof(Vegetation,objectTypeId)==8','offsetof(Vegetation,geometryBlock)==24',
                    'offsetof(EcoSystem,vegetation)==0x38'])))
            compile_source(eco_layout,'eco_layout')
            fixture,_=compile_source(ROOT/'tests/fixtures/eco_quadtree_insert_compare.cpp','fixture',True)
            executable=output/'tree.exe'
            r=subprocess.run([str(link),'/nologo','/subsystem:console','/base:0x100000','/fixed','/opt:ref',
                              f'/out:{executable}',f'/libpath:{find_child_ci(infer_vc98_root(vc),"lib")}',
                              str(paths[SOURCES[1]]),str(paths[ALLOCATOR]),str(fixture),'kernel32.lib'],capture_output=True,text=True,encoding='latin1')
            self.assertEqual(r.returncode,0,r.stdout+r.stderr)
            r=subprocess.run([str(executable),str(exe)],capture_output=True,text=True,timeout=120)
            self.assertEqual(r.returncode,0,r.stdout+r.stderr)
            self.assertIn('QuadTree Insert: 13347 complete-body scenarios match',r.stdout)
            print(f'Eco QuadTree: {len(cases)} strict; four complete objects; {len(inventory)} import sites; '+r.stdout.strip())


# --- vegetation: Private retained prototype: actual vegetation getters and unchanged query consumers.
sys.path.insert(0,str(ROOT))
VEGETATION_SOURCES=('src/krusty2/CollisionObject.cpp',
         'src/krusty2/EcoSystem.cpp')
RENAMES={'?GetObjectCount@CollisionVegetation@@QAEHXZ':'?GetCollisionCount@Vegetation@@QAEHXZ',
         '?GetRadius@CollisionVegetation@@QAEMXZ':'?GetRadius@Vegetation@@QAEMXZ',
         '?g_vegetationGrid@@3PAUCollisionVegetationGrid@@A':'?g_EcoSystem@@3PAVEcoSystem@@A'}
GETTERS=(('int Vegetation::GetCollisionCount(', '?GetCollisionCount@Vegetation@@QAEHXZ',0x457080,22),
         ('float Vegetation::GetRadius(', '?GetRadius@Vegetation@@QAEMXZ',0x457230,24),
         ('float VegetationDefinition::RadiusForParameter(', '?RadiusForParameter@VegetationDefinition@@QAEME@Z',0x455ff0,95))
def extract(text,prefix):
    start=text.index(prefix);pos=text.index('{',start);depth=1;end=pos+1
    while depth:
        depth+=(text[end]=='{')-(text[end]=='}');end+=1
    return text[start:end]
def signature(obj,name):
    s=obj.find_symbol(name);raw,size,rels=obj.symbol_extent(s)
    return raw.hex(),size,[(r.virtual_address-s.value,r.type,obj.symbol_by_index[r.symbol_index].name)for r in rels]
@unittest.skipUnless(os.name=='nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),'authentic native VC6 and retail required')
class VegetationConnectionsTests(unittest.TestCase):
    def test_complete_objects_primary_receivers_and_actual_getters(self):
        import capstone
        exe=Path(os.environ['MCM2_EXE']);image=PEImage(exe)
        self.assertEqual(hashlib.sha256(exe.read_bytes()).hexdigest(),'31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874')
        decoder=capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_32)
        def decode(va,size):
            code=list(decoder.disasm(image.bytes_at_va(va,size),va));self.assertEqual(sum(i.size for i in code),size)
            return {i.address:(i.mnemonic,i.op_str)for i in code}
        classes={c.name:c for c in parse_rtti(image)}
        for name,table,col in [('Vegetation',0x5524f8,0x55bef0),('EcoSystem',0x552508,0x55bf60)]:
            actual_col=struct.unpack('<I',image.bytes_at_va(table-4,4))[0]
            self.assertEqual(actual_col,col)
            words=struct.unpack('<5I',image.bytes_at_va(actual_col,20));self.assertEqual(words[1],0)
            self.assertEqual(image.bytes_at_va(words[3]+8,80).split(b'\0')[0],('.?AV'+name+'@@').encode())
        self.assertTrue(any(b.name=='QuadTreeObject' and b.mdisp==0 and b.pdisp==-1 for b in classes['Vegetation'].bases))
        self.assertEqual(image.bytes_at_va(0x5678f8,11),b'Vegetation\0')
        op={}
        for va,size in ((0x438e70,1102),(0x431e70,346),(0x456650,58),(0x4567a0,53),(0x457250,180),(0x457330,335),(0x4594d0,859),(0x4598d0,455)):
            op.update(decode(va,size))
        expected={
            0x431ee6:('mov','ecx, dword ptr [0x575744]'),0x459639:('mov','ecx, dword ptr [0x575744]'),
            0x431eec:('push','0x5678f8'),0x431ef1:('call','0x521ea0'),0x431ef6:('mov','byte ptr [0x568611], al'),
            0x45963f:('push','0x5678f8'),0x459644:('call','0x521ea0'),0x45964c:('mov','byte ptr [esi + 0x599], al'),
            0x45665c:('mov','dword ptr [eax], 0x5524f8'),0x45667a:('mov','ecx, dword ptr [0x59aebc]'),
            0x456680:('mov','dl, byte ptr [ecx + 0x599]'),0x456686:('mov','byte ptr [eax + 8], dl'),
            0x4567ac:('lea','edx, [ecx + 0xc]'),0x4567b1:('mov','dword ptr [edx], esi'),0x4567b8:('mov','word ptr [edx + 4], ax'),
            0x45994e:('mov','edx, dword ptr [esi + 0x38]'),0x459954:('mov','ecx, ebp'),0x459956:('add','ecx, edx'),0x459958:('call','0x4567a0'),
            0x459a23:('add','ecx, dword ptr [esi + 0x38]'),0x459a26:('push','ecx'),0x459a2d:('call','0x4dcac0'),
            0x438f10:('call','0x4dd540'),0x438f15:('mov','edi, eax'),0x438f20:('mov','al, byte ptr [edi + 8]'),
            0x438ffa:('cmp','al, byte ptr [0x568611]'),0x439000:('jne','0x439127'),
            0x439006:('mov','eax, dword ptr [0x59aebc]'),0x43900d:('mov','dx, word ptr [edi + 0xc]'),0x439017:('mov','cx, word ptr [edi + 0x10]'),
            0x439025:('fmul','dword ptr [eax + 0x5a8]'),0x439033:('fmul','dword ptr [eax + 0x5a8]'),
            0x439023:('mov','ecx, edi'),0x43903d:('call','0x457230'),0x439042:('fstp','st(0)'),0x439044:('mov','ecx, edi'),0x439046:('call','0x457230'),
            0x439065:('mov','ecx, edi'),0x439069:('call','0x457080'),0x439117:('mov','ecx, edi'),0x43911a:('call','0x457080'),
            0x439079:('call','0x4570a0'),0x4572e0:('mov','dword ptr [0x59aebc], esi'),0x4572e6:('mov','dword ptr [esi + 0x5a8], eax'),
            0x457455:('mov','dword ptr [0x59aebc], eax')}
        for va,value in expected.items():self.assertEqual(op[va],value,hex(va))
        pins=json.loads((ROOT/'tests/fixtures/vegetation_connections_objects.json').read_text());self.assertEqual(pins['renames'],RENAMES)
        vc=Path(os.environ['VC6_ROOT'])
        with tempfile.TemporaryDirectory(prefix='mcm2-vegetation-')as directory:
            output=Path(directory);objects={}
            def compile_source(source,name):
                path=output/(name+'.obj')
                r=subprocess.run([sys.executable,str(ROOT/'tools/compile.py'),str(source),'-o',str(path),'--vc6-root',str(vc),'--profile','vc6_o2_mt',
                    '--include',str(ROOT/'src/krusty2')],cwd=ROOT,capture_output=True,text=True,encoding='latin1',env={**os.environ,'PYTHONPATH':str(ROOT)})
                self.assertEqual(r.returncode,0,r.stdout+r.stderr);return path,CoffObject(path)
            for n,source in enumerate(VEGETATION_SOURCES):
                _,obj=compile_source(ROOT/source,'whole'+str(n));objects[source]=obj
                view = whole_object(obj, VEGETATION_SOURCES, (ROOT,))
                pin={'sections':len(view),'relocations':sum(len(r[-1])for r in view),'sha256':hashlib.sha256(json.dumps(view,separators=(',',':')).encode()).hexdigest()}
                check_pin(self,'vegetation_connections:'+source,pin)
            cases=[(c['source'],c['symbol'],int(c['target_va'],0),c['target_size'],ROOT/c['bindings'])for c in CASES if c['source']in VEGETATION_SOURCES]
            for parent in ('src/krusty2','samples/physics'):
                for manifest in (ROOT/parent).rglob('targets.json'):
                    for c in json.loads(manifest.read_text()):
                        if 'source'not in c or c.get('expect')=='partial' or not c.get('bindings'):continue
                        source=(manifest.parent/c['source']).resolve().relative_to(ROOT).as_posix()
                        if source in VEGETATION_SOURCES:cases.append((source,c['candidate_symbol_contains'],int(c['target_va'],0),c['target_size'],manifest.parent/c['bindings']))
            cases=list(dict.fromkeys(cases));strict=0
            required={(0x438e70,1102),(0x431e70,346),(0x456650,58),(0x4567a0,53),(0x457080,22),(0x457230,24),(0x455ff0,95),(0x457250,180),(0x457330,335),(0x4594d0,859),(0x4598d0,455)}
            self.assertTrue(required<={(va,size)for _,_,va,size,_ in cases})
            for source,symbol,va,size,bindings in cases:
                self.assertTrue(compare(image,objects[source],symbol,va,size,bindings)['strict_exact'],(source,symbol));strict+=1
            # The later placement slice separately connects the genuine primary receiver.
            for source in VEGETATION_SOURCES[:1]:
                obj=objects[source];imports={s.name for s in obj.symbols if s.storage_class==2 and s.section_number==0}
                self.assertFalse(imports&set(RENAMES));self.assertTrue(set(RENAMES.values())<=imports)
                self.assertNotIn('?GetObject@CollisionVegetation@@QAEPAVCollisionObject@@H@Z',imports)
                self.assertIn('?GetCollisionObject@Vegetation@@QAEPAVCollisionObject@@H@Z',imports)
                symbol=obj.find_symbol('QueryCollisions@CollisionObject');_,size,rels=obj.symbol_extent(symbol);self.assertEqual(size,1102)
                calls=[(r.virtual_address-symbol.value,obj.symbol_by_index[r.symbol_index].name)for r in rels if obj.symbol_by_index[r.symbol_index].name in RENAMES.values()]
                self.assertEqual(calls,[(407,'?g_EcoSystem@@3PAVEcoSystem@@A'),(462,'?GetRadius@Vegetation@@QAEMXZ'),(471,'?GetRadius@Vegetation@@QAEMXZ'),(506,'?GetCollisionCount@Vegetation@@QAEHXZ'),(683,'?GetCollisionCount@Vegetation@@QAEHXZ')])
            text=(ROOT/VEGETATION_SOURCES[1]).read_text();extracted=output/'getters.cpp'
            self.assertIn('EcoSystem* g_EcoSystem;',text)
            extracted.write_text('#include "EcoSystem.h"\nEcoSystem* g_EcoSystem;\n'+'\n'.join(extract(text,prefix)for prefix,_,_,_ in GETTERS)+'\n')
            native_path,native=compile_source(extracted,'getters')
            for _,symbol,va,size in GETTERS:
                self.assertEqual(signature(native,symbol),signature(objects[VEGETATION_SOURCES[1]],symbol))
                self.assertTrue(compare(image,native,symbol,va,size,ROOT/'src/krusty2/EcoSystem.bindings.json')['strict_exact']);strict+=1
            self.assertEqual({s.name for s in native.symbols if s.section_number==0 and s.storage_class==2},{'__fltused'})
            glob=native.find_symbol('?g_EcoSystem@@3PAVEcoSystem@@A');self.assertEqual(glob.value,0)
            section=native.section(glob.section_number);self.assertEqual((section.name,section.raw_size),('.bss',4))
            self.assertFalse([s for s in native.sections if s.name.startswith('.CRT')])
            fixture,_=compile_source(ROOT/'tests/fixtures/vegetation_getters.cpp','fixture')
            exeout=output/'getters.exe';r=subprocess.run([str(find_child_ci(find_vc6_bin(vc),'link.exe')),'/nologo','/subsystem:console','/opt:ref','/out:'+str(exeout),
                '/libpath:'+str(find_child_ci(infer_vc98_root(vc),'lib')),str(native_path),str(fixture),'kernel32.lib'],capture_output=True,text=True,encoding='latin1')
            self.assertEqual(r.returncode,0,r.stdout+r.stderr)
            r=subprocess.run([str(exeout)],capture_output=True,text=True,timeout=45);self.assertEqual(r.returncode,0,r.stdout+r.stderr)
            self.assertEqual(r.stdout.strip(),'Vegetation getters: 65807 cases, 15 independent read AV')
        check_pin(self,'case_count:tests/test_ecosystem_connections.py:vegetation',strict)
        print('%d strict; three complete objects; ten joined loads/calls; %s'%(strict,r.stdout.strip()))


# --- visibility: Five visibility call joins retain full objects and execute actual helper closure.
VISIBILITY_SOURCES = (
    'src/krusty2/cubedraw.cpp',
    'src/krusty2/FollowCam.cpp',
    'src/krusty2/TrackOverlay.cpp',
    'src/krusty2/VisibilityQuadTree.cpp',
)
PROVIDER = VISIBILITY_SOURCES[-1]
VISIBILITY_FILENAMES = VISIBILITY_SOURCES
METHODS = [('TransformVectors', 0x52f0a0, 156), ('TestDot', 0x52f140, 72),
           ('ProjectPoint', 0x52f340, 389), ('CullQuad', 0x52f4d0, 155),
           ('CullPolygon', 0x52fac0, 234)]

def view(obj, normalize_paths=()):
    """Complete sections and destinations, with known source paths made portable."""
    sections = [section for section in obj.sections if not section.name.startswith('.debug')]
    prefixes = [str(path).replace('\\', '/') + '/' for path in normalize_paths]

    def filename(data):
        value, separator, tail = data.partition(b'\0')
        text = value.decode('latin1').replace('\\', '/')
        for prefix in prefixes:
            if separator and text.lower().startswith(prefix.lower()) and text[len(prefix):] in VISIBILITY_FILENAMES:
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


def visibility_signature(obj, query):
    entry = obj.find_symbol(query)
    body, size, relocations = obj.symbol_extent(entry)
    return body, size, [(r.virtual_address - entry.value, r.type,
                         obj.symbol_by_index[r.symbol_index].name) for r in relocations]


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires authentic native VC6 and private retail')
class VisibilityConnectionsTests(unittest.TestCase):
    def test_complete_objects_camera_boundary_and_native_helpers(self):
        import capstone
        image = Path(os.environ['MCM2_EXE']).resolve()
        self.assertEqual(hashlib.sha256(image.read_bytes()).hexdigest(),
                         '31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874')
        pe = PEImage(image)
        word = lambda va: struct.unpack('<I', pe.bytes_at_va(va, 4))[0]
        classes = {c.name: c for c in parse_rtti(pe)}
        for owner in ('Camera', 'PCCamera', 'FollowCamera'):
            cls = classes[owner]
            col = cls.complete_object_locator_va
            self.assertEqual(word(col + 4), 0)
            self.assertEqual(pe.bytes_at_va(word(col + 12) + 8, 40).split(b'\0')[0],
                             ('.?AV' + owner + '@@').encode())
            for table in cls.vtables:
                self.assertEqual(word(table - 4), col)
            if owner != 'Camera':
                relation = next(b for b in cls.bases if b.name == 'Camera')
                self.assertEqual((relation.mdisp, relation.pdisp), (0, -1))
        decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        ranges = [(0x43e330, 398), (0x4636e0, 780), (0x5190e0, 654),
                  (0x42e340, 402), (0x4bed80, 25), (0x4e8cf0, 49), (0x42f190, 114)]
        decoded = {i.address: (i.mnemonic, i.op_str) for va, size in ranges
                   for i in decoder.disasm(pe.bytes_at_va(va, size), va)}
        for va, expected in {
            0x4bed88: ('call', '0x42e340'),
            0x4bed8d: ('mov', 'dword ptr [esi], 0x555da4'),
            0x4e8cf0: ('mov', 'eax, dword ptr [esp + 4]'),
            0x4e8cf6: ('mov', 'dword ptr [ecx + 8], eax'),
            0x42e388: ('mov', 'dword ptr [ebx + 0x16c], 0x429a0000'),
            0x42e3ac: ('mov', 'dword ptr [ebx + 0x1bc], ecx'),
            0x42f1a6: ('mov', 'dword ptr [eax + 0x1a8], edx'),
            0x42f1c0: ('mov', 'dword ptr [eax + 0x1ac], edi'),
            0x43e3bd: ('mov', 'eax, dword ptr [edx + 8]'),
            0x43e3b7: ('mov', 'ecx, dword ptr [0x575a98]'),
            0x43e42b: ('mov', 'ecx, dword ptr [0x575a98]'),
            0x43e468: ('mov', 'ecx, dword ptr [0x575a98]'),
            0x463731: ('lea', 'ebp, [esi + 0xec]'),
            0x463744: ('mov', 'ecx, dword ptr [0x575a98]'),
            0x5192e9: ('mov', 'eax, dword ptr [edx + 8]'),
            0x5192f2: ('mov', 'ecx, dword ptr [0x575a98]'),
            0x5192f8: ('lea', 'edx, [eax + 0xec]'),
        }.items():
            self.assertEqual(decoded[va], expected)
        sites = {0x43e3c1: 0x52f140, 0x43e43b: 0x52f0a0, 0x43e46e: 0x52f4d0,
                 0x463754: 0x52f340, 0x519300: 0x52f340}
        for va, target in sites.items():
            self.assertEqual(decoded[va], ('call', hex(target)))
        pins = json.loads((ROOT/'tests/fixtures/visibility_connections_objects.json').read_text())
        compiler = Path(os.environ['VC6_ROOT']).resolve()
        linker = find_child_ci(find_vc6_bin(compiler), 'link.exe')
        libraries = find_child_ci(infer_vc98_root(compiler), 'lib')
        strict = 0
        with tempfile.TemporaryDirectory(prefix='mcm2-visibility-') as directory:
            out = Path(directory)
            def compile_source(source, name):
                path = out/(name + '.obj')
                result = subprocess.run([sys.executable, str(ROOT/'tools/compile.py'), str(source),
                    '-o', str(path), '--vc6-root', str(compiler), '--profile', 'vc6_o2_mt',
                    '--include', str(ROOT/'src/krusty2')],
                    cwd=ROOT, capture_output=True, text=True, encoding='latin1',
                    env={**os.environ, 'PYTHONPATH': str(ROOT)})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                return path, CoffObject(path)
            objects = {}
            for index, source in enumerate(VISIBILITY_SOURCES + ('src/krusty2/Camera.cpp',
                    'src/krusty2/PCCamera.cpp', 'src/krusty2/RenderTarget.cpp')):
                _, obj = compile_source(ROOT/source, 'full%d' % index)
                objects[source] = obj
                if source in pins['objects']:
                    rows, filenames = view(obj, (ROOT,))
                    actual = dict(sections=len(rows), relocations=sum(len(r[3]) for r in rows),
                                  sha256=hashlib.sha256(json.dumps(rows).encode()).hexdigest())
                    check_pin(self, 'visibility:' + source, actual)
                    self.assertTrue(all(suffix in VISIBILITY_FILENAMES for _, suffix in filenames))
            for case in CASES:
                if case['source'] not in objects or case['source'] not in VISIBILITY_SOURCES[:3]:
                    continue
                report = compare(pe, objects[case['source']], case['symbol'],
                                 int(case['target_va'], 0), case['target_size'], ROOT/case['bindings'])
                self.assertTrue(report['strict_exact'], report)
                strict += 1
            manifest = ROOT/'src/krusty2/targets.json'
            for target in json.loads(manifest.read_text()):
                if (manifest.parent/target['source']).resolve() != ROOT/PROVIDER or target['expect'] != 'exact': continue
                report = compare(pe, objects[PROVIDER], target['candidate_symbol_contains'],
                                 int(target['target_va'], 0), target['target_size'],
                                 manifest.parent/target['bindings'])
                self.assertTrue(report['strict_exact'], report)
                strict += 1
            for source, symbol, va, size in [
                ('src/krusty2/Camera.cpp', '??0Camera@@', 0x42e340, 402),
                ('src/krusty2/Camera.cpp', '?SetViewport@Camera', 0x42f190, 114),
                ('src/krusty2/PCCamera.cpp', '??0PCCamera', 0x4bed80, 25),
                ('src/krusty2/RenderTarget.cpp', '?SetCamera@RenderTarget', 0x4e8cf0, 49),
            ]:
                bindings = 'src/krusty2/Camera.bindings.json' if 'PCCamera' in source else str(Path(source).with_suffix('.bindings.json'))
                report = compare(pe, objects[source], symbol, va, size, ROOT/bindings)
                self.assertTrue(report['strict_exact'], report)
                strict += 1
            joined = set(pins['renames'].values())
            observed_sites = {}
            for source, symbol, va in [(VISIBILITY_SOURCES[0], '?MarkVisibleCells@DrawableCube', 0x43e330),
                    (VISIBILITY_SOURCES[1], '?SteerToKeepPointsOnScreen@FollowCamera', 0x4636e0),
                    (VISIBILITY_SOURCES[2], '?Render3D@NameOverlay', 0x5190e0)]:
                bindings = json.loads((ROOT/source).with_suffix('.bindings.json').read_text())
                for offset, kind, name in visibility_signature(objects[source], symbol)[2]:
                    if name in joined:
                        self.assertEqual(kind, 0x14)
                        observed_sites[va + offset - 1] = int(bindings[name], 0)
            self.assertEqual(observed_sites, sites)
            extracted = out/'visibility.cpp'
            source = (ROOT/PROVIDER).read_text()
            extracted.write_text('#include "VisibilityQuadTree.h"\n#include "Camera.h"\n' +
                '\n'.join(definition(source, 'VisibilityClipper::' + name) for name, _, _ in METHODS))
            provider_path, provider = compile_source(extracted, 'provider')
            for name, va, size in METHODS:
                symbol = '?' + name + '@VisibilityClipper'
                for obj in (provider, objects[PROVIDER]):
                    report = compare(pe, obj, symbol, va, size, (ROOT/PROVIDER).with_suffix('.bindings.json'))
                    self.assertTrue(report['strict_exact'], report)
                    strict += 1
                self.assertEqual(visibility_signature(provider, symbol), visibility_signature(objects[PROVIDER], symbol))
            self.assertEqual({s.name for s in provider.symbols if s.storage_class == 2 and s.section_number == 0},
                             {'__fltused'})
            self.assertFalse(any(s.name in ('.data', '.bss', '.CRT$XCU') and s.raw_size for s in provider.sections))
            # Verify the Camera declaration the clipper reads, including the real
            # protected-field offsets.
            layout = out/'layout.cpp'
            layout.write_text('#include "Camera.h"\n#include <stddef.h>\n'
                'class CameraLayout : public Camera { public: static int Check(){return '
                'sizeof(Camera)==0x220 && sizeof(Vector3)==12 && sizeof(Matrix4)==64 && '
                'offsetof(CameraLayout,screenMatrix)==0xec && offsetof(CameraLayout,fieldOfView)==0x16c && '
                'offsetof(CameraLayout,viewport)==0x1a0 && offsetof(CameraLayout,heightWidthRatio)==0x1b8 && '
                'offsetof(CameraLayout,nearPlane)==0x1bc;} };\n'
                'extern "C" int VisibilityCameraLayout(){return CameraLayout::Check();}\n')
            layout_path, _ = compile_source(layout, 'layout')
            fixture, _ = compile_source(ROOT/'tests/fixtures/visibility_connections_compare.cpp', 'fixture')
            executable = out/'visibility.exe'
            result = subprocess.run([str(linker), '/nologo', '/subsystem:console', '/base:0x100000',
                '/fixed', '/opt:ref', '/out:' + str(executable), '/libpath:' + str(libraries),
                str(provider_path), str(layout_path), str(fixture), 'kernel32.lib'],
                capture_output=True, text=True, encoding='latin1')
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            result = subprocess.run([str(executable), str(image)], capture_output=True, text=True, timeout=120)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertIn('66845 visibility scenarios match', result.stdout)
            print('Visibility connections:', strict, 'strict checks; four whole objects;', result.stdout.strip())


if __name__ == '__main__':
    unittest.main()
