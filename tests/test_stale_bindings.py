"""tools/stale_bindings.py on a synthetic tree: no game, compiler or SDK bytes are needed."""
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

import stale_bindings as sb  # noqa: E402

LITERAL_A = b'D:\\aardvark\\VC\\krusty2\\a.cpp\0'
LITERAL_C = b'D:\\aardvark\\VC\\krusty2\\c.cpp\0'
CODE = 0x60500020
CODE_COMDAT = 0x60501020
DATA = 0xc0300040


def coff(sections, symbols, relocs=()):
    """An i386 object: sections [(name, data, flags)], symbols [(name, value, section,
    type, storage class, aux bytes)], relocations [(section, offset, symbol index, type)]."""
    table, strings, index = bytearray(), bytearray(4), []
    for name, value, section, kind, storage, aux in symbols:
        raw = name.encode('latin-1')
        if len(raw) <= 8:
            field = raw.ljust(8, b'\0')
        else:
            field = struct.pack('<II', 0, len(strings))
            strings += raw + b'\0'
        index.append(len(table) // 18)
        table += struct.pack('<8sIhHBB', field, value, section, kind, storage, len(aux) // 18) + aux
    header_size = 20 + 40 * len(sections)
    ptr, headers, blobs = header_size, bytearray(), bytearray()
    for number, (name, data, flags) in enumerate(sections, 1):
        mine = [r for r in relocs if r[0] == number]
        blob = bytes(data) + b''.join(struct.pack('<IIH', off, index[sym], kind) for _, off, sym, kind in mine)
        headers += struct.pack('<8sIIIIIIHHI', name.encode(), 0, 0, len(data), ptr,
                               ptr + len(data) if mine else 0, 0, len(mine), 0, flags)
        blobs += blob
        ptr += len(blob)
    struct.pack_into('<I', strings, 0, len(strings))
    return (struct.pack('<HHIIIHH', 0x14c, len(sections), 0, ptr, len(table) // 18, 0, 0)
            + headers + blobs + table + strings)


def function_aux(size):
    return struct.pack('<IIIIH', 0, size, 0, 0, 0)


def object_a():
    """?Framed@@YAXXZ: push -1; push $L1 (the /GX handler); mov eax, fs:[__except_list];
    push the a.cpp path literal; ret. Then ?Defined@@YAXXZ, references and a weak external."""
    framed = b'\x6a\xff\x68' + bytes(4) + b'\x64\xa1' + bytes(4) + b'\x68' + bytes(4) + b'\xc3'
    sections = [('.text', framed, CODE), ('.text$x', b'\xb8\0\0\0\0\xc3', CODE_COMDAT),
                ('.data', LITERAL_A, DATA), ('.text', b'\xc3', CODE_COMDAT), ('.bss', bytes(4), DATA)]
    symbols = [('?Framed@@YAXXZ', 0, 1, 0x20, 2, function_aux(len(framed))),   # 0
               ('$L1', 0, 2, 0, 6, b''),                                       # 1
               ('__except_list', 0, 0, 0, 2, b''),                             # 2
               ('??_C@_0BL@ABC@D?3?2aardvark?2VC?2krusty2?2a?4cpp?$AA@', 0, 3, 0, 2, b''),  # 3
               ('?Defined@@YAXXZ', 0, 4, 0x20, 2, function_aux(1)),            # 4
               ('?Imported@@YAXXZ', 0, 0, 0x20, 2, b''),                       # 5
               ('??_GFoo@@UAEPAXI@Z', 0, 0, 0x20, 2, b''),                     # 6
               ('??_EFoo@@UAEPAXI@Z', 0, 0, 0x20, 105, struct.pack('<II10x', 8, 3)),  # 7: weak, tag ??_G
               ('??0VecCall@@QAE@MMM@Z', 0, 0, 0x20, 2, b''),                  # 8
               ('_s_static', 0, 5, 0, 3, b'')]                                 # 9
    relocs = [(1, 3, 1, 6), (1, 9, 2, 6), (1, 14, 3, 6)]
    return coff(sections, symbols, relocs)


def object_b():
    return coff([('.text', b'\xc3', CODE)],
                [('?BFunc@@YAXXZ', 0, 1, 0x20, 2, function_aux(1)),
                 ('?NewName@@YAXH@Z', 0, 0, 0x20, 2, b'')])


def object_c():
    return coff([('.text', b'\x68\0\0\0\0\xc3', CODE), ('.data', LITERAL_C, DATA)],
                [('?CFunc@@YAXXZ', 0, 1, 0x20, 2, function_aux(6)),
                 ('??_C@_0BL@DEF@D?3?2aardvark?2VC?2krusty2?2c?4cpp?$AA@', 0, 2, 0, 2, b'')],
                [(1, 1, 1, 6)])


BINDINGS_A = {
    '?Defined@@YAXXZ': '0x00401000',
    '?Imported@@YAXXZ': '0x00402000',
    '??_EFoo@@UAEPAXI@Z': '0x00403000',
    '?Framed@@YAXXZ': '0x00404000',
    '?Framed@@YAXXZ$ehhandler': '0x00405000',
    '?Gone@@YAXXZ$ehhandler': '0x00405100',
    '__FILE__:a.cpp': '0x00406000',
    '__FILE__:anearmisses.cpp': '0x00406000',
    '__FILE__': '0x00406000',
    '??_C@_0FC@DCJC@Z?3?2home?2user?2old?4cpp@': '0x00406000',
    '?Defined@@YAXH@Z': '0x00401000',
    '_s_static': '0x00407100',
    '_s_gone': '0x00407000',
    '__CIcos': '0x00000000',
    '??0Vec@@QAE@MMM@Z': '0x00408000',
    '??0VecCall@@QAE@MMM@Z': '0x00408000',
    '?Declared@@YAXXZ': '0x00409000',
    '?NewName@@YAXH@Z': '0x0040a000',
}
CASES = [
    {'name': 'partial', 'source': 'src/x/A.cpp', 'symbol': 'Defined@@', 'target_va': '0x00401000'},
    {'name': 'missing', 'source': 'src/x/A.cpp', 'symbol': '?Missing@@YAXXZ', 'target_va': '0x00401100'},
    {'name': 'included', 'source': 'src/x/Inc.cpp', 'symbol': '?Framed@@YAXXZ', 'target_va': '0x00404000'},
]
TARGETS = [
    {'source': 'A.cpp', 'candidate_symbol_contains': '?Framed@@YAXXZ', 'target_va': '0x00404000',
     'bindings': 'A.bindings.json'},
    {'source': 'B.cpp', 'candidate_symbol_contains': 'Nope', 'target_va': '0x0040b000'},
]


def synthetic_tree(root: Path) -> Path:
    """A repository with three units and their linked build; returns the build directory."""
    x = root / 'src/x'
    x.mkdir(parents=True)
    (x / 'A.bindings.json').write_text(json.dumps(BINDINGS_A, indent=2))
    (x / 'B.bindings.json').write_text(json.dumps({'?OldName@@YAXH@Z': '0x0040a000'}))
    (x / 'C.bindings.json').write_text(json.dumps({'__FILE__': '0x00406100'}))
    (x / 'targets.json').write_text(json.dumps(TARGETS))
    (x / 'A.h').write_text('void Declared(); // 0x00409000\n')
    (x / 'Vec.h').write_text('struct Vec {\n    Vec(float x_, float y_, float z_) { x = x_; y = y_; z = z_; }\n'
                             '    float x, y, z;\n};\n')
    for name in ('A.cpp', 'B.cpp', 'C.cpp', 'Inc.cpp'):
        (x / name).write_text('#include "A.h"\n')
    (root / 'tools').mkdir()
    (root / 'tools/run_calibration.py').write_text(f'CASES = {CASES!r}\n')
    (root / 'config').mkdir()
    (root / 'config/game_build.json').write_text(json.dumps(
        {'included_sources': [{'path': 'src/x/Inc.cpp', 'included_by': 'src/x/A.cpp'}]}))
    build = root / 'work/game-build/build-test'
    rows = []
    for name, data in (('A', object_a()), ('B', object_b()), ('C', object_c())):
        path = build / 'objects/src/x' / f'{name}.obj'
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
        rows.append({'source': f'src/x/{name}.cpp', 'object': str(path)})
    (build / 'report.json').write_text(json.dumps({'sources': rows}))
    return build


def synthetic_pe() -> bytes:
    """.text at 0x401000: `call 0x401010` at 0x401000, a function at 0x401010 and
    a stored copy of its address at 0x401100."""
    data = bytearray(0x400)
    data[:2] = b'MZ'
    struct.pack_into('<I', data, 0x3c, 0x80)
    data[0x80:0x84] = b'PE\0\0'
    struct.pack_into('<HHIIIHH', data, 0x84, 0x14c, 1, 0, 0, 0, 0xe0, 0x102)
    oh = 0x98
    struct.pack_into('<H', data, oh, 0x10b)
    for offset, value in [(16, 0x1000), (28, 0x400000), (32, 0x1000), (36, 0x200),
                          (56, 0x2000), (60, 0x200), (92, 16)]:
        struct.pack_into('<I', data, oh + offset, value)
    at = oh + 0xe0
    data[at:at + 5] = b'.text'
    struct.pack_into('<IIIIIIHHI', data, at + 8, 0x200, 0x1000, 0x200, 0x200, 0, 0, 0, 0, 0x60000020)
    data[0x200:0x205] = b'\xe8' + struct.pack('<i', 0x401010 - 0x401005)
    data[0x210:0x213] = b'\x8b\xc1\xc3'
    struct.pack_into('<I', data, 0x300, 0x401010)
    return bytes(data)


class StaleBindingsTests(unittest.TestCase):
    def setUp(self):
        td = tempfile.TemporaryDirectory()
        self.addCleanup(td.cleanup)
        self.root = Path(td.name)
        self.build = synthetic_tree(self.root)

    def run_tool(self, *extra):
        out = self.root / 'work/stale.json'
        with contextlib.redirect_stdout(io.StringIO()):
            code = sb.main(['--root', str(self.root), '--build', str(self.build), '--vc6-root', '',
                            '--json', str(out), *extra])
        report = json.loads(out.read_text())
        rows = {(Path(r['file']).name, r['key']): r for r in report['keys']}
        return code, report, rows

    def test_statuses(self):
        _, report, rows = self.run_tool()
        status = {k: r['status'] for k, r in rows.items()}
        a = 'A.bindings.json'
        self.assertEqual(status[(a, '?Defined@@YAXXZ')], 'defined')
        self.assertEqual(status[(a, '_s_static')], 'defined')                # static data
        self.assertEqual(status[(a, '?Imported@@YAXXZ')], 'referenced')
        self.assertEqual(status[(a, '??_EFoo@@UAEPAXI@Z')], 'referenced')    # weak external
        self.assertEqual(status[(a, '?NewName@@YAXH@Z')], 'referenced')      # by B's object
        self.assertEqual(status[(a, '?Framed@@YAXXZ$ehhandler')], 'pseudo')  # the prologue pushes it
        self.assertEqual(status[(a, '__FILE__:a.cpp')], 'pseudo')
        self.assertEqual(status[(a, '__FILE__')], 'fallback')
        self.assertFalse(rows[(a, '__FILE__')]['read'])                      # a.cpp has its own key
        self.assertTrue(rows[('C.bindings.json', '__FILE__')]['read'])        # c.cpp has none
        stale = sorted(k for k, s in status.items() if s == 'stale')
        self.assertEqual(stale, sorted([
            (a, '?Gone@@YAXXZ$ehhandler'), (a, '__FILE__:anearmisses.cpp'),
            (a, '??_C@_0FC@DCJC@Z?3?2home?2user?2old?4cpp@'), (a, '?Defined@@YAXH@Z'),
            (a, '_s_gone'), (a, '__CIcos'), (a, '??0Vec@@QAE@MMM@Z'), (a, '?Declared@@YAXXZ'),
            ('B.bindings.json', '?OldName@@YAXH@Z')]))
        self.assertEqual(report['objects'], 3)

    def test_classes(self):
        _, _, rows = self.run_tool()
        a = 'A.bindings.json'

        def row(key, file=a):
            return rows[(file, key)]

        self.assertEqual(row('?Defined@@YAXH@Z')['class'], 'renamed')
        self.assertIn('re-signatured', row('?Defined@@YAXH@Z')['why'])
        self.assertEqual(row('?Defined@@YAXH@Z')['unit_binds'], ['?Defined@@YAXXZ'])
        old = row('?OldName@@YAXH@Z', 'B.bindings.json')
        self.assertEqual((old['class'], old['unit_names']), ('renamed', ['?NewName@@YAXH@Z']))
        self.assertIn('rekey', old['why'])
        vec = row('??0Vec@@QAE@MMM@Z')
        self.assertEqual((vec['class'], vec['inline_in'], vec['covered_by']),
                         ('inline', ['src/x/Vec.h'], ['??0VecCall@@QAE@MMM@Z']))
        self.assertEqual(row('?Declared@@YAXXZ')['class'], 'declared')
        self.assertEqual(row('?Declared@@YAXXZ')['mentions'], ['src/x/A.h'])
        self.assertEqual(row('_s_gone')['class'], 'dead')
        for key, why in (('__CIcos', 'placeholder'), ('?Gone@@YAXXZ$ehhandler', 'no object reads it'),
                         ('__FILE__:anearmisses.cpp', 'no object reads it'),
                         ('??_C@_0FC@DCJC@Z?3?2home?2user?2old?4cpp@', 'source-path literal')):
            self.assertEqual(row(key)['class'], 'pseudo', key)
            self.assertIn(why, row(key)['why'])

    def test_cases_and_targets_resolve_like_find_symbol(self):
        _, report, _ = self.run_tool()
        cases = {c['case']: c for c in report['cases']}
        self.assertEqual(cases['partial']['status'], 'resolved')
        self.assertEqual(cases['partial']['resolves_to'], '?Defined@@YAXXZ')
        self.assertEqual(cases['missing']['status'], 'stale')
        self.assertEqual(cases['included']['status'], 'resolved')   # Inc.cpp is compiled inside A.cpp
        self.assertEqual(sorted(t['status'] for t in report['targets']), ['resolved', 'stale'])

    def test_fail_exit_status(self):
        self.assertEqual(self.run_tool()[0], 0)
        self.assertEqual(self.run_tool('--fail')[0], 1)
        for name in ('A', 'B'):
            path = self.root / f'src/x/{name}.bindings.json'
            data = json.loads(path.read_text())
            keep = {k: v for k, v in data.items()
                    if k in ('?Defined@@YAXXZ', '?Framed@@YAXXZ$ehhandler', '__FILE__:a.cpp')}
            path.write_text(json.dumps(keep))
        calibration = self.root / 'tools/run_calibration.py'
        calibration.write_text(f'CASES = {CASES[:1]!r}\n')
        (self.root / 'src/x/targets.json').write_text(json.dumps(TARGETS[:1]))
        code, report, _ = self.run_tool('--fail')
        self.assertEqual(code, 0, [r for r in report['keys'] if r['status'] == 'stale'])

    def test_retail_evidence(self):
        exe = self.root / 'retail.exe'
        exe.write_bytes(synthetic_pe())
        rows = [{'status': 'stale', 'va': '0x00401010'}, {'status': 'stale', 'va': '0x00500000'},
                {'status': 'defined', 'va': '0x00401010'}]
        sb.retail_evidence(exe, rows)
        self.assertEqual(rows[0]['retail'], {'first_bytes': '8b c1 c3 00 00 00 00 00 00 00 00 00',
                                             'direct_calls': 1, 'stored_addresses': 1})
        self.assertNotIn('retail', rows[1])     # outside .text
        self.assertNotIn('retail', rows[2])     # not stale

    def test_key_identity(self):
        self.assertEqual(sb.key_identity('?Place@Vegetation@@QAEXPAVTextureMapManager@@EPBUVector3@@EE@Z'),
                         ('Vegetation', 'Place'))
        self.assertEqual(sb.key_identity('??0Vector3@@QAE@MMM@Z'), ('Vector3', 'Vector3'))
        self.assertEqual(sb.key_identity('??_GFoo@@UAEPAXI@Z'), ('Foo', '~Foo'))
        self.assertEqual(sb.key_identity('??H@YA?AUVec3@@ABU0@0@Z'), (None, 'operator+'))
        self.assertEqual(sb.key_identity('_s_cellMappings'), (None, 's_cellMappings'))
        self.assertEqual(sb.key_identity('?s_cellMappings@@3PAY0BA@UCubeCellMapping@@A'),
                         (None, 's_cellMappings'))
        self.assertEqual(sb.key_identity('_WinMain@16'), (None, 'WinMain'))
        self.assertEqual(sb.key_identity('__FILE__:a.cpp'), (None, None))

    def test_inline_body_needs_the_signature_types(self):
        (self.root / 'src/x/Math.h').write_text(
            'struct Vec3 { float x, y, z; };\n'
            'inline Vec3 CrossProduct(const Vec3& a, const Vec3& b) { return a; }\n')
        index = sb.SourceIndex(self.root)
        self.assertEqual(index.inline_body(None, 'CrossProduct', {'Vec3'}), ['src/x/Math.h'])
        self.assertEqual(index.inline_body(None, 'CrossProduct', {'Vector3'}), [])
        self.assertEqual(index.inline_body('Vec', 'Vec', set()), ['src/x/Vec.h'])
        self.assertEqual(index.inline_body(None, 'Declared', set()), [])


if __name__ == '__main__':
    unittest.main()
