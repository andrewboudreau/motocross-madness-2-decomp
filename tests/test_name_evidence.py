"""tools/name_evidence.py on a synthetic PE, analysis set, layout and source tree: no game bytes."""
import contextlib
import io
import json
import struct
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))

import name_evidence as ne  # noqa: E402

BASE = 0x400000
VTABLE = 0x402000
STRING = 0x402100
IAT = 0x402200
GLOBAL = 0x403000

TICK = 0x401000      # Foo's slot 0: reads volume, stores the global, queries the registry
INIT = 0x401020      # a free function that constructs a Foo in place (vptr store)
GET = 0x401040       # bound as Foo's __thiscall member, in no vtable
MERGED = 0x401050    # Foo's slot 1: one path clobbers ecx before the read
PARAM = 0x401060     # a cdecl function taking Foo* and Foo**: typed by its decorated parameters


def code() -> dict[int, bytes]:
    return {
        TICK: (b'\x8b\x41\x10'                                   # mov eax, [ecx+0x10]
               + b'\xa3' + struct.pack('<I', GLOBAL)              # mov [GLOBAL], eax
               + b'\x68' + struct.pack('<I', STRING)              # push "Volume"
               + b'\xff\x15' + struct.pack('<I', IAT)             # call [RegQueryValueExA]
               + b'\xc3'),
        INIT: (b'\x8b\x44\x24\x04'                               # mov eax, [esp+4]
               + b'\xc7\x00' + struct.pack('<I', VTABLE)          # mov [eax], ??_7Foo
               + b'\xc7\x40\x10\x05\x00\x00\x00'                  # mov [eax+0x10], 5
               + b'\x8d\x48\x10'                                  # lea ecx, [eax+0x10]
               + b'\xba' + struct.pack('<I', GLOBAL)              # mov edx, offset GLOBAL
               + b'\xc3'),
        GET: b'\x8b\x41\x10\xc3',                                 # mov eax, [ecx+0x10]; ret
        MERGED: (b'\x85\xd2'                                      # test edx, edx
                 + b'\x74\x05'                                    # je L
                 + b'\xb9\x00\x00\x00\x00'                        # mov ecx, 0
                 + b'\x8b\x41\x10'                                # L: mov eax, [ecx+0x10]
                 + b'\xc3'),
        PARAM: (b'\x8b\x44\x24\x04'                              # mov eax, [esp+4]      (arg 0, Foo*)
                + b'\x56'                                         # push esi
                + b'\x8b\x74\x24\x0c'                             # mov esi, [esp+0xc]    (arg 1, Foo**)
                + b'\x8b\x4e\x04'                                 # mov ecx, [esi+4]      (element 1)
                + b'\x8b\x51\x10'                                 # mov edx, [ecx+0x10]
                + b'\xc7\x40\x10\x07\x00\x00\x00'                 # mov [eax+0x10], 7
                + b'\x8b\x50\x10'                                 # mov edx, [eax+0x10]
                + b'\x52'                                         # push edx
                + b'\xff\x15' + struct.pack('<I', IAT)            # call [RegQueryValueExA]
                + b'\x5e\xc3'),                                   # pop esi; ret
    }


def synthetic_pe() -> bytes:
    data = bytearray(0x4000)
    data[:2] = b'MZ'
    struct.pack_into('<I', data, 0x3c, 0x80)
    data[0x80:0x84] = b'PE\0\0'
    struct.pack_into('<HHIIIHH', data, 0x84, 0x14c, 3, 0, 0, 0, 0xe0, 0x102)
    oh = 0x98
    struct.pack_into('<H', data, oh, 0x10b)
    for offset, value in [(16, 0x1000), (28, BASE), (32, 0x1000), (36, 0x200),
                          (56, 0x4000), (60, 0x200), (92, 16)]:
        struct.pack_into('<I', data, oh + offset, value)
    struct.pack_into('<II', data, oh + 104, 0x2300, 40)          # the import directory
    for i, (name, rva, flags) in enumerate([(b'.text', 0x1000, 0x60000020),
                                            (b'.rdata', 0x2000, 0x40000040),
                                            (b'.data', 0x3000, 0xc0000040)]):
        at = oh + 0xe0 + i * 40
        data[at:at + len(name)] = name
        struct.pack_into('<IIIIIIHHI', data, at + 8, 0x1000, rva, 0x1000, rva, 0, 0, 0, 0, flags)
    data[0x1000:0x2000] = b'\x90' * 0x1000
    for va, body in code().items():
        data[va - BASE:va - BASE + len(body)] = body
    struct.pack_into('<II', data, VTABLE - BASE, TICK, MERGED)
    data[STRING - BASE:STRING - BASE + 7] = b'Volume\0'
    struct.pack_into('<II', data, 0x2200, 0x2280, 0)               # IAT
    struct.pack_into('<II', data, 0x2240, 0x2280, 0)               # lookup table
    data[0x2260:0x226d] = b'ADVAPI32.dll\0'
    data[0x2282:0x2293] = b'RegQueryValueExA\0'
    struct.pack_into('<5I', data, 0x2300, 0x2240, 0, 0, 0x2260, 0x2200)
    struct.pack_into('<I', data, 0x2400, GLOBAL)                   # a pointer to the global
    return bytes(data)


def write_tree(root: Path) -> dict:
    exe = root / 'game.exe'
    exe.write_bytes(synthetic_pe())
    analysis = root / 'analysis'
    analysis.mkdir()
    files = {
        'vtables.json': [{'class': 'Foo', 'vtable_va': f'0x{VTABLE:08x}', 'object_offset': 0,
                          'entries': [f'0x{TICK:08x}', f'0x{MERGED:08x}']}],
        'rtti_classes.json': [{'name': 'Foo', 'bases': [{'name': 'Foo', 'mdisp': 0, 'pdisp': -1}]}],
        'rtti_type_descriptors.json': [],
        'source_xrefs.json': [],
        'vtable_thunks.json': [],
    }
    for name, rows in files.items():
        (analysis / name).write_text(json.dumps(rows))
    src = root / 'src/krusty2'
    src.mkdir(parents=True)
    (src / 'Foo.bindings.json').write_text(json.dumps({
        '?Tick@Foo@@UAEXXZ': f'0x{TICK:08x}', '?Init@@YAXPAX@Z': f'0x{INIT:08x}',
        '?Get@Foo@@QAEHXZ': f'0x{GET:08x}', '?Pick@Foo@@UAEXH@Z': f'0x{MERGED:08x}',
        '?Use@@YAXPAUFoo@@PAPAU1@@Z': f'0x{PARAM:08x}',
        '?g_volume@@3HA': f'0x{GLOBAL:08x}', '__FILE__:foo.cpp': '0x00402180'}))
    (src / 'Foo.cpp').write_text('#include "Foo.h"\n\nint g_volume;\n\nvoid Foo::Tick()\n{\n}\n\n'
                                 'void Init(void* p)\n{\n}\n\nint Foo::Get()\n{\n    return volume;\n}\n')
    layout = root / 'layout.json'
    layout.write_text(json.dumps({'classes': {'Foo': [{'layout': {
        'bases': [], 'members': [{'name': 'vfptr', 'offset': 0, 'size': 4, 'type': 'void*'},
                                 {'name': 'volume', 'offset': 0x10, 'size': 4, 'type': 'int'}]}}]}}))
    return {'exe': exe, 'analysis': analysis, 'layout': layout}


class NameEvidenceTests(unittest.TestCase):
    def setUp(self):
        td = tempfile.TemporaryDirectory()
        self.addCleanup(td.cleanup)
        self.root = Path(td.name)
        self.paths = write_tree(self.root)

    def run_tool(self, *queries):
        out = self.root / 'out.json'
        with contextlib.redirect_stdout(io.StringIO()) as text:
            code = ne.main([*queries, '--exe', str(self.paths['exe']), '--analysis', str(self.paths['analysis']),
                            '--root', str(self.root), '--layout', str(self.paths['layout']),
                            '--linked-data', '', '--json', str(out)])
        self.assertEqual(code, 0)
        return json.loads(out.read_text()), text.getvalue()

    def test_functions_swept(self):
        report, _ = self.run_tool('0x00403000')
        self.assertEqual(report['functions_scanned'], 5)

    def test_global_accesses(self):
        report, text = self.run_tool('0x00403000')
        q = report['queries'][0]
        rows = {(a['function'], a['kind']) for a in q['accesses']}
        self.assertEqual(rows, {(f'0x{TICK:08x}', 'write'), (f'0x{INIT:08x}', 'address')})
        tick = next(a for a in q['accesses'] if a['function'] == f'0x{TICK:08x}')
        self.assertEqual(tick['name'], '?Tick@Foo@@UAEXXZ')
        self.assertEqual(tick['source'], 'src/krusty2/Foo.cpp:5')
        self.assertIn("string 'Volume'", tick['nearby'])
        self.assertIn('import RegQueryValueExA', tick['nearby'])
        self.assertEqual(q['data_refs'], [{'va': '0x00402400', 'value': '0x00403000', 'note': ''}])
        self.assertIn('?g_volume@@3HA', text)

    def test_symbol_query(self):
        report, _ = self.run_tool('g_volume')
        self.assertEqual(report['queries'][0]['range'], [GLOBAL, GLOBAL + 4])

    def test_member_tiers(self):
        report, _ = self.run_tool('Foo::volume')
        q = report['queries'][0]
        self.assertEqual(q['range'], [0x10, 0x14])
        got = sorted((a['function'], a['kind'], a['tier']) for a in q['accesses'])
        self.assertEqual(got, sorted([
            (f'0x{TICK:08x}', 'read', 'confirmed'),               # this of a vtable slot
            (f'0x{INIT:08x}', 'write', 'confirmed'),              # after the vptr store
            (f'0x{INIT:08x}', 'address', 'confirmed'),
            (f'0x{GET:08x}', 'read', 'inferred (binding)'),       # our binding's class only
            (f'0x{PARAM:08x}', 'read', 'inferred (pointer)'),     # an element of the Foo** argument
            (f'0x{PARAM:08x}', 'write', 'inferred (param)'),      # the Foo* argument
            (f'0x{PARAM:08x}', 'read', 'inferred (param)'),
        ]))
        # MERGED's read follows a branch on which ecx is no longer `this`: not counted
        self.assertNotIn(f'0x{MERGED:08x}', {a['function'] for a in q['accesses']})

    def test_member_by_offset(self):
        report, _ = self.run_tool('Foo+0x10')
        self.assertEqual(report['queries'][0]['summary']['accesses'], 7)

    def test_passed_and_stored_values(self):
        report, text = self.run_tool('Foo::volume', '--within', f'0x{PARAM:08x}')
        rows = report['queries'][0]['accesses']
        self.assertEqual({a['function'] for a in rows}, {f'0x{PARAM:08x}'})
        write = next(a for a in rows if a['kind'] == 'write')
        self.assertEqual(write['value'], '0x7')
        read = next(a for a in rows if a['tier'] == 'inferred (param)' and a['kind'] == 'read')
        self.assertEqual(read['passed'], 'arg 0 of import RegQueryValueExA')
        self.assertIn('passed as arg 0 of import RegQueryValueExA', text)

    def test_within(self):
        report, _ = self.run_tool('Foo::volume', '--within', 'Foo')       # the unit's bindings
        self.assertEqual(report['queries'][0]['summary']['accesses'], 7)
        report, _ = self.run_tool('Foo::volume', '--within', '0x00401000-0x00401040')
        self.assertEqual({a['function'] for a in report['queries'][0]['accesses']},
                         {f'0x{TICK:08x}', f'0x{INIT:08x}'})

    def test_signatures(self):
        self.assertEqual(ne.parse_signature('?Use@@YAXPAUFoo@@PAPAU1@@Z'),
                         ('A', [(4, ('Foo', 0)), (8, ('Foo', 1))], 8))
        # a function pointer's argument types are numbered before the pointer itself
        self.assertEqual(ne.parse_signature('?Register@AgeManager@@QAEXPAUAgeEntry@@P6AHPAXH@Z1HH@Z'),
                         ('E', [(4, ('AgeEntry', 0)), (8, None), (12, None), (16, None), (20, None)], 20))
        self.assertEqual(ne.parse_signature('?F@@YGXNAAUBar@@@Z'), ('G', [(4, None), (12, ('Bar', 0))], 12))
        self.assertEqual(ne.parse_signature('?CopyFrom@Mat@@QAEXPBV1@@Z'), ('E', [(4, ('Mat', 0))], 4))
        # an argument by value ends the list; the earlier offsets stand
        self.assertEqual(ne.parse_signature('?A@M@@QAEXPAUC@@UMatrix4@@@Z'), ('E', [(4, ('C', 0))], None))
        self.assertIsNone(ne.parse_signature('?Get@V@@QAE?AUVec3@@XZ'))      # a struct returned by value

    def test_x87_store_and_bit_masks(self):
        import capstone
        md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        md.detail = True

        def insns(code):
            return list(md.disasm(code, 0x1000))

        fstp = insns(b'\xd9\x59\x10')[0]                                # fstp [ecx+0x10]
        self.assertEqual(ne.access_kind(fstp.operands[0], fstp), 'write')
        # a bitfield write: load the byte, clear bit 3, or in the new bit, store it back
        rmw = insns(b'\x8a\x86\xf4\x01\x00\x00'                     # mov al, [esi+0x1f4]
                    b'\x80\xe2\x01'                                    # and dl, 1
                    b'\x24\xf7'                                         # and al, 0xf7
                    b'\xc0\xe2\x03'                                    # shl dl, 3
                    b'\x0a\xd0'                                         # or dl, al
                    b'\x88\x96\xf4\x01\x00\x00')                    # mov [esi+0x1f4], dl
        self.assertEqual(ne.byte_mask(rmw, 0), 0x08)
        self.assertEqual(ne.byte_mask(rmw, 5), 0x08)
        test = insns(b'\xf6\x81\xd5\x02\x00\x00\x04')[0:1]          # test byte [ecx+0x2d5], 4
        self.assertEqual(ne.byte_mask(test, 0), 0x04)
        shifted = insns(b'\x8a\x91\xd5\x02\x00\x00'                 # mov dl, [ecx+0x2d5]
                        b'\xc0\xea\x02'                                # shr dl, 2
                        b'\x80\xe2\x01')                               # and dl, 1
        self.assertEqual(ne.byte_mask(shifted, 0), 0x04)
        # VC6's merge of a one-bit value: dl = ((al ^ cl) & 1) ^ cl
        merge = insns(b'\x8a\x4f\x70'                               # mov cl, [edi+0x70]
                      b'\x8a\xd1'                                     # mov dl, cl
                      b'\x32\xd0'                                     # xor dl, al
                      b'\x80\xe2\x01'                                 # and dl, 1
                      b'\x32\xd1'                                     # xor dl, cl
                      b'\x88\x57\x70')                               # mov [edi+0x70], dl
        self.assertEqual(ne.byte_mask(merge, 0), 0x01)
        self.assertEqual(ne.byte_mask(merge, 5), 0x01)

    def test_demangle(self):
        self.assertEqual(ne.demangle_scope('?Tick@Foo@@UAEXXZ'), ('Foo::Tick', 'Foo'))
        self.assertEqual(ne.demangle_scope('??0Foo@@QAE@XZ'), ('Foo::Foo', 'Foo'))
        self.assertEqual(ne.demangle_scope('?Init@@YAXPAX@Z'), ('Init', None))
        self.assertEqual(ne.data_symbol_type('?LpGame@@3PAVTrackGame@@A'), ('pointer', 'TrackGame'))
        self.assertEqual(ne.data_symbol_type('?g_x@@3UVec3@@A'), ('object', 'Vec3'))
        self.assertIsNone(ne.data_symbol_type('?g_volume@@3HA'))


if __name__ == '__main__':
    unittest.main()
