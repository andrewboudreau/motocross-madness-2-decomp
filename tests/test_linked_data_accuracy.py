"""tools/linked_data_accuracy.py: synthetic map/COFF/retail fixtures (no exe or VC6 needed)."""
import os
import struct
import tempfile
import unittest
from pathlib import Path

from mcm2tool.coff import CoffObject
from types import SimpleNamespace

from tools.linked_data_accuracy import (
    REL_DIR32, SC_LABEL, Binding, DataSymbol, Reloc, Resolver, bind_by_code, bind_by_pointer,
    bind_col_slots, bind_symbols, classify_run, code_labels, comment_addresses, compare,
    content_copies, frame_table, guid_cluster, guid_shaped, interpret, is_text, msvc_number,
    object_data_symbols, padding_only, parse_map, rtti_symbol_names, section_bases, short_name,
    symbol_category, uncovered_runs, unique_string)

ROOT = Path(__file__).resolve().parents[1]

MAP_TEXT = """\
  Address         Publics by Value              Rva+Base     Lib:Object

 0001:00000000       ?Tick@@YAXXZ               00401000 f   Game.obj
 0003:00000000       _g_a                       00566000     Game.obj
 0003:00000008       _g_c                       00566008     Game.obj
 0003:00000010       ?g_table@@3PAHA            00566010     Other.obj

 Static symbols

 0001:00000040       _$E1                       00401040 f   Game.obj
"""


class FakeImage:
    """Bytes by VA from {va: bytes}; zero elsewhere (like RetailImage past file data)."""

    def __init__(self, blocks):
        self.blocks = blocks

    def read(self, va, size):
        out = bytearray(size)
        for base, blob in self.blocks.items():
            lo, hi = max(va, base), min(va + size, base + len(blob))
            if lo < hi:
                out[lo - va:hi - va] = blob[lo - base:hi - base]
        return bytes(out)

    def word(self, va):
        return struct.unpack('<I', self.read(va, 4))[0]


def coff_bytes():
    """An i386 object: .data {_g_a = 1, static _s_ptr = &_s_buf, _g_c = 1.0f}, .bss {static _s_buf[16]}."""
    data = struct.pack('<IIf', 1, 0, 1.0)
    relocs = struct.pack('<IIH', 4, 7, REL_DIR32)       # _s_ptr -> symbol 7 (_s_buf)
    syms = []

    def sym(name, value, sec, sc, aux=0, typ=0):
        syms.append(name.encode().ljust(8, b'\0') + struct.pack('<IhHBB', value, sec, typ, sc, aux))
        if aux:
            syms.append(bytes(18))

    sym('.data', 0, 1, 3, aux=1)        # 0, 1
    sym('.bss', 0, 2, 3, aux=1)         # 2, 3
    sym('_g_a', 0, 1, 2)                # 4
    sym('_s_ptr', 4, 1, 3)              # 5
    sym('_g_c', 8, 1, 2)                # 6
    sym('_s_buf', 0, 2, 3)              # 7
    head = 20 + 2 * 40
    data_ptr = head
    reloc_ptr = data_ptr + len(data)
    sym_ptr = reloc_ptr + len(relocs)
    out = struct.pack('<HHIIIHH', 0x14c, 2, 0, sym_ptr, len(syms), 0, 0)
    out += b'.data\0\0\0' + struct.pack('<IIIIIIHHI', 0, 0, len(data), data_ptr, reloc_ptr, 0, 1, 0,
                                        0xC0300040)
    out += b'.bss\0\0\0\0' + struct.pack('<IIIIIIHHI', 0, 0, 16, 0, 0, 0, 0, 0, 0xC0300080)
    out += data + relocs + b''.join(syms) + struct.pack('<I', 4)
    return out


class MapTests(unittest.TestCase):
    def test_publics_and_statics(self):
        syms = {s.name: s for s in parse_map(MAP_TEXT)}
        self.assertEqual(syms['_g_a'].va, 0x566000)
        self.assertEqual(syms['_g_a'].obj, 'Game.obj')
        self.assertFalse(syms['_g_a'].is_func)
        self.assertTrue(syms['?Tick@@YAXXZ'].is_func)
        self.assertTrue(syms['_$E1'].is_func)
        self.assertEqual(syms['_g_c'].section, 3)
        self.assertEqual(len(syms), 5)


class CoffPlacementTests(unittest.TestCase):
    def setUp(self):
        fd, name = tempfile.mkstemp(suffix='.obj')
        with os.fdopen(fd, 'wb') as f:
            f.write(coff_bytes())
        self.addCleanup(os.unlink, name)
        self.obj = CoffObject(name)

    def test_static_section_placed_through_relocation(self):
        built = FakeImage({0x566004: struct.pack('<I', 0x680010)})
        bases = section_bases(self.obj, {'_g_a': 0x566000}, built.word)
        self.assertEqual(bases, {1: 0x566000, 2: 0x680010})

    def test_data_symbols_sized_to_next_symbol(self):
        syms = {s.name: s for s in object_data_symbols(self.obj, 'Game.obj', {1: 0x566000, 2: 0x680010})}
        self.assertEqual(set(syms), {'_g_a', '_s_ptr', '_g_c', '_s_buf'})
        self.assertEqual((syms['_g_a'].va, syms['_g_a'].size, syms['_g_a'].data), (0x566000, 4, b'\1\0\0\0'))
        self.assertTrue(syms['_s_ptr'].static)
        self.assertEqual([(r.offset, r.type, r.target, r.target_static) for r in syms['_s_ptr'].relocs],
                         [(0, REL_DIR32, '_s_buf', True)])
        self.assertEqual(syms['_g_c'].data, struct.pack('<f', 1.0))
        self.assertTrue(syms['_s_buf'].bss)
        self.assertEqual((syms['_s_buf'].va, syms['_s_buf'].size), (0x680010, 16))

    def test_unplaced_section_is_skipped(self):
        names = {s.name for s in object_data_symbols(self.obj, 'Game.obj', {1: 0x566000})}
        self.assertEqual(names, {'_g_a', '_s_ptr', '_g_c'})


class CompareTests(unittest.TestCase):
    def test_plain_difference_and_interpretation(self):
        res = compare(b'\0\0\0\0\0\0\x80\x3f', [], struct.pack('<If', 1, 1.0))
        self.assertEqual((res['equal'], res['different']), (7, 1))
        self.assertEqual(res['diff_words'], [0])
        self.assertEqual(interpret(b'\1\0\0\0'), '0x00000001 (1)')
        self.assertEqual(interpret(struct.pack('<f', 0.5)), '0x3f000000 (1056964608, 0.5f)')

    def test_relocated_words(self):
        retail = struct.pack('<III', 0x68acd4, 0x12345678, 7)
        res = compare(bytes(8) + b'\7\0\0\0', [(0, 4, 0x68acd4), (4, 4, None)], retail)
        self.assertEqual((res['equal'], res['different'], res['unknown_pointer']), (8, 0, 4))
        res = compare(bytes(8), [(0, 4, 0x68a000)], retail[:8])
        self.assertEqual(res['pointer_diffs'][0]['retail'], 'd4ac6800')

    def test_padding_only(self):
        self.assertTrue(padding_only([7], b'abc\0\0\0\0\0'))
        self.assertFalse(padding_only([1], b'abc\0\0\0\0\0'))


class CommentBindingTests(unittest.TestCase):
    def test_same_line_and_block_above(self):
        text = ('int g_x = 3;   // 0x0056d060\n'
                '\n'
                '// 0x0057471c: quality flag.\n'
                '// more text\n'
                'int g_quality = 1;\n'
                '\n'
                '// 0x00566000: describes the pair, not one of them\n'
                'int g_first;\n'
                'int g_second;\n'
                'void Code()   // 0x00401000 is code\n')
        self.assertEqual(comment_addresses(text), {'g_x': 0x56d060, 'g_quality': 0x57471c})


class StringTests(unittest.TestCase):
    def test_unique_string_prefers_clean_starts(self):
        self.assertEqual(unique_string([(0x566000, True), (0x566100, False)]), 0x566000)
        self.assertIsNone(unique_string([(0x566000, True), (0x566100, True)]))
        self.assertEqual(unique_string([(0x566104, False)]), 0x566104)

    def test_is_text(self):
        self.assertTrue(is_text(b'D:\\aardvark\\VC\\krusty2\\Lzw.cpp\0\0'))
        self.assertFalse(is_text(b'\x01\0\0\0\x03\0\0\0'))
        self.assertFalse(is_text(b'abc\0'))


def dsym(name, va, data, obj='Game.obj', relocs=(), source=None):
    return DataSymbol(name, obj, '.data', va, len(data), data, list(relocs), source=source)


class BindTests(unittest.TestCase):
    def test_binding_sources_and_order(self):
        syms = [dsym('?g_a@@3HA', 0x401000, b'\1\0\0\0'),
                dsym('_g_UnknownGlobal56a740', 0x401004, bytes(4)),
                dsym('_s_frame', 0x401008, bytes(4)),
                dsym('??_C@_02JAFN@?$CFi?$AA@', 0x40100c, b'%i\0'),
                dsym('_kVec3XAxis', 0x401010, bytes(12), source='src/Bike.cpp'),
                dsym('_kVec3YAxis', 0x40101c, bytes(12), source='src/Other.cpp')]
        names = {'?g_a@@3HA': ({0x566000}, 'bindings'),
                 '_kVec3XAxis': ({0x577ab0, 0x67c508}, 'bindings'),
                 '_kVec3YAxis': ({0x577ac0, 0x67c518}, 'bindings')}
        comments = {'Game.obj': {'s_frame': 0x56d060}}
        strings = {b'%i\0': [(0x56f834, True)]}
        units = {'src/bike': {'_kVec3XAxis': 0x67c508}}
        bound, why = bind_symbols(syms, names, comments, strings, units)
        self.assertEqual(bound[0], Binding(0x566000, 'bindings'))
        self.assertEqual(bound[1], Binding(0x56a740, 'name'))
        self.assertEqual(bound[2], Binding(0x56d060, 'comment'))
        self.assertEqual(bound[3], Binding(0x56f834, 'content'))
        self.assertEqual(bound[4], Binding(0x67c508, 'bindings'))
        self.assertNotIn(5, bound)
        self.assertEqual(why[5], 'bindings: 2 retail VAs')

    def test_pointer_binding(self):
        holder = dsym('?g_clipper@@3PAVClipper@@A', 0x401000, bytes(4),
                      relocs=[Reloc(0, REL_DIR32, '_s_object', True, 0)])
        target = DataSymbol('_s_object', 'Game.obj', '.bss', 0x402000, 64, bytes(64), bss=True)
        syms = [holder, target]
        bound = {0: Binding(0x575a98, 'bindings')}
        built = FakeImage({0x401000: struct.pack('<I', 0x402000)})
        retail = FakeImage({0x575a98: struct.pack('<I', 0x68acd4)})
        self.assertEqual(bind_by_pointer(syms, bound, built.word, retail), 1)
        self.assertEqual(bound[1], Binding(0x68acd4, 'pointer'))


class RetailGapTests(unittest.TestCase):
    def test_uncovered_runs_split_at_anchors(self):
        retail = FakeImage({0x566000: struct.pack('<IIII', 1, 0, 2, 3) + b'abcd\0\0\0\0'})
        gaps = uncovered_runs(retail, [(0x566000, 0x566004)], [(0x566000, 0x566018)],
                              [0x566008, 0x566010], {0x56600c: [0x401234]})
        self.assertEqual([(g['va'], g['size'], g['nonzero'], g['text'], g['code_refs']) for g in gaps],
                         [('0x00566008', 8, 2, False, ['0x00401234']),
                          ('0x00566010', 8, 4, True, [])])

    def test_content_copies_are_aligned(self):
        table = struct.pack('<4I', 0, 0x10, 0x20, 0x30)
        retail = FakeImage({0x566000: b'\0\0' + table + b'\0\0' + table})
        self.assertEqual(content_copies(retail, [table], [(0x566000, 0x566030)]),
                         [(0x566014, 0x566024)])


class RetailNameTests(unittest.TestCase):
    def test_type_descriptor_symbol_drops_the_dot(self):
        import json
        from tools.linked_data_accuracy import load_retail_names
        with tempfile.TemporaryDirectory() as d:
            (Path(d) / 'analysis').mkdir()
            (Path(d) / 'analysis' / 'rtti_type_descriptors.json').write_text(json.dumps(
                [{'decorated': '.?AVArcadeObject@@', 'va': '0x00570abc'}]))
            names = load_retail_names(Path(d))
        self.assertEqual(names.get('??_R0?AVArcadeObject@@@8'), ({0x570abc}, 'rtti'))
        self.assertNotIn('??_R0.?AVArcadeObject@@@8', names)

    def test_msvc_numbers(self):
        self.assertEqual([msvc_number(v) for v in (0, 1, 4, 10, 11, 16, 0x40, -1)],
                         ['A@', '0', '3', '9', 'L@', 'BA@', 'EA@', '?0'])

    def test_rtti_symbol_names(self):
        def base(decorated, mdisp, attr=0):
            return SimpleNamespace(decorated=decorated, mdisp=mdisp, pdisp=-1, vdisp=0, attributes=attr)

        def rec(col, offset, vtable):
            return SimpleNamespace(complete_object_locator_va=col, object_offset=offset, vtables=[vtable])
        x = SimpleNamespace(decorated='.?AVX@@', type_descriptor_va=0x100, class_hierarchy_va=0x200,
                            bases=[base('.?AVX@@', 0, 0x40), base('.?AVA@@', 0), base('.?AVB@@', 8)],
                            vtable_records=[rec(0x500, 0, 0x600), rec(0x510, 8, 0x700)])
        y = SimpleNamespace(decorated='.?AUY@@', type_descriptor_va=0x110, class_hierarchy_va=0,
                            bases=[], vtable_records=[rec(0x520, 0, 0x800)])
        words = {0x20c: 0x300, 0x300: 0x400, 0x304: 0x410, 0x308: 0x420}
        names = rtti_symbol_names([x, y], lambda va: words[va])
        self.assertEqual(names['??_R0?AVX@@@8'], {0x100})
        self.assertEqual(names['??_R3X@@8'], {0x200})
        self.assertEqual(names['??_R2X@@8'], {0x300})
        self.assertEqual(names['??_R1A@?0A@EA@X@@8'], {0x400})
        self.assertEqual(names['??_R1A@?0A@A@A@@8'], {0x410})
        self.assertEqual(names['??_R17?0A@A@B@@8'], {0x420})
        # Two vtables: each qualified by a base at its offset; offset 0 also by the class.
        self.assertEqual(names['??_7X@@6BA@@@'], {0x600})
        self.assertEqual(names['??_7X@@6B0@@'], {0x600})
        self.assertEqual(names['??_7X@@6BB@@@'], {0x700})
        self.assertEqual(names['??_R4X@@6BB@@@'], {0x510})
        self.assertNotIn('??_7X@@6B@', names)
        self.assertEqual(names['??_7Y@@6B@'], {0x800})
        self.assertEqual(names['??_R4Y@@6B@'], {0x520})
        self.assertNotIn('??_R3Y@@8', names)


def fake_obj(sections, symbols, relocs, size=64):
    """A CoffObject stand-in: sections {n: (name, characteristics, raw_size)}, symbols
    [(name, value, section, storage class)], relocs [(section, offset, symbol index)]."""
    secs = {n: SimpleNamespace(index=n, name=name, characteristics=ch, raw_ptr=0, raw_size=sz)
            for n, (name, ch, sz) in sections.items()}
    syms = [SimpleNamespace(name=name, value=value, section_number=sec, storage_class=sc, type=0,
                            aux_count=0) for name, value, sec, sc in symbols]
    rels = [SimpleNamespace(section_number=sec, virtual_address=off, symbol_index=k, type=REL_DIR32)
            for sec, off, k in relocs]
    return SimpleNamespace(sections=list(secs.values()), section=secs.__getitem__, symbols=syms,
                           relocations=rels, symbol_by_index=dict(enumerate(syms)), data=bytes(size))


class TableTests(unittest.TestCase):
    """Vtable COL slots, EH tables reached through labels, and their binding."""

    def test_vtable_gets_a_col_row_bound_before_it(self):
        obj = fake_obj({1: ('.rdata', 0x40301040, 12)},
                       [('??_7X@@6B@', 4, 1, 2), ('??_R4X@@6B@', 0, 0, 2), ('?F@X@@UAEXXZ', 0, 0, 2)],
                       [(1, 0, 1), (1, 4, 2)])
        syms = object_data_symbols(obj, 'X.obj', {1: 0x5a0000})
        self.assertEqual([(s.name, s.va, s.size, [r.target for r in s.relocs]) for s in syms],
                         [('??_7X@@6B@ [COL]', 0x5a0000, 4, ['??_R4X@@6B@']),
                          ('??_7X@@6B@', 0x5a0004, 8, ['?F@X@@UAEXXZ'])])
        bound = {1: Binding(0x550414, 'rtti')}
        self.assertEqual(bind_col_slots(syms, bound), 1)
        self.assertEqual(bound[0], Binding(0x550410, 'rtti'))

    def test_labels_place_funclets_and_funcinfo(self):
        obj = fake_obj({1: ('.text', 0x60501020, 32), 2: ('.text$x', 0x60501020, 24),
                        3: ('.xdata$x', 0x40401040, 32)},
                       [('?F@@YAXXZ', 0, 1, 2), ('$L1', 0, 2, SC_LABEL), ('$L2', 8, 2, SC_LABEL),
                        ('$T1', 0, 3, 3)],
                       [(1, 3, 2), (2, 9, 3)])
        built = FakeImage({0x401003: struct.pack('<I', 0x402008), 0x402009: struct.pack('<I', 0x560000)})
        bases = section_bases(obj, {'?F@@YAXXZ': 0x401000}, built.word)
        self.assertEqual(bases, {1: 0x401000, 2: 0x402000, 3: 0x560000})
        self.assertEqual(code_labels(obj, bases), {0x402000: 8, 0x402008: 16})

    def prologues(self):
        built = FakeImage({0x401000: b'\x6a\xff\x68' + struct.pack('<I', 0x402000),
                           0x402000: b'\xb8' + struct.pack('<I', 0x560000) + b'\xe9',
                           0x560000: struct.pack('<I', 0x19930520),
                           0x401100: b'\x55\x8b\xec\x6a\xff\x68' + struct.pack('<I', 0x561000) + b'\x68',
                           0x401200: b'\x55\x8b\xec\x83\xec\x08'})
        retail = FakeImage({0x4a0000: b'\x6a\xff\x68' + struct.pack('<I', 0x54b000),
                            0x54b000: b'\xb8' + struct.pack('<I', 0x55fd08) + b'\xe9',
                            0x55fd08: struct.pack('<I', 0x19930520)})
        return built, retail

    def test_frame_table(self):
        built, _ = self.prologues()
        self.assertEqual(frame_table(built.read, 0x401000), ('funcinfo', 0x560000))
        self.assertEqual(frame_table(built.read, 0x401100), ('scopetable', 0x561000))
        self.assertIsNone(frame_table(built.read, 0x401200))

    def test_funcinfo_binds_through_its_function(self):
        built, retail = self.prologues()
        syms = [dsym('$T1', 0x560000, struct.pack('<I', 0x19930520))]
        names = {'?F@@YAXXZ': ({0x4a0000}, 'bindings')}
        bound = {}
        self.assertEqual(bind_by_code(syms, bound, names, [('?F@@YAXXZ', 0x401000)], built.read, retail.read), 1)
        self.assertEqual(bound[0], Binding(0x55fd08, 'code'))

    def test_fragments_bind_like_the_census(self):
        import json
        from tools.linked_data_accuracy import add_fragment_names
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / 'src').mkdir()
            (root / 'tools').mkdir()
            (root / 'src/targets.json').write_text(json.dumps([
                {'candidate_symbol_contains': 'Build@Model', 'target_va': '0x00445a70'},
                {'candidate_symbol_contains': 'Tick@', 'target_va': '0x00446000'},
                {'candidate_symbol_contains': 'Bound@Model', 'target_va': '0x00447000'}]))
            # A unit's own manifest falls back to that unit's functions.
            (root / 'src/Model.targets.json').write_text(json.dumps([
                {'candidate_symbol_contains': 'Tick@', 'target_va': '0x00446100'}]))
            (root / 'config').mkdir(exist_ok=True)
            (root / 'config/calibration_cases.json').write_text(json.dumps(
                [{'symbol': '?Step@Model', 'source': 'src/Model.cpp', 'target_va': '0x00448000'}]))
            map_text = '\n'.join(
                f' 0001:{va - 0x401000:08x}       {sym:26} {va:08x} f   {obj}'
                for va, sym, obj in ((0x401000, '?Build@Model@@UAEXXZ', 'Model.obj'),
                                     (0x401010, '?Tick@A@@UAEXXZ', 'Model.obj'),
                                     (0x401020, '?Tick@B@@UAEXXZ', 'Other.obj'),
                                     (0x401030, '?Bound@Model@@UAEXXZ', 'Model.obj'),
                                     (0x401040, '?Step@Model@@UAEXXZ', 'Model.obj')))
            names = {'?Bound@Model@@UAEXXZ': ({0x401200}, 'bindings')}
            self.assertEqual(add_fragment_names(names, map_text, root), 3)
        self.assertEqual(names['?Build@Model@@UAEXXZ'], ({0x445a70}, 'bindings'))
        self.assertEqual(names['?Tick@A@@UAEXXZ'], ({0x446100}, 'bindings'))
        self.assertNotIn('?Tick@B@@UAEXXZ', names)          # two linked symbols contain 'Tick@'
        self.assertEqual(names['?Step@Model@@UAEXXZ'], ({0x448000}, 'bindings'))
        self.assertEqual(names['?Bound@Model@@UAEXXZ'], ({0x401200}, 'bindings'))

    def test_funcinfo_binds_through_a_handler_stub_or_the_units_initializer(self):
        built, retail = self.prologues()
        retail.blocks[0x54b100] = b'\xb8' + struct.pack('<I', 0x55fe00) + b'\xe9'
        retail.blocks[0x55fe00] = struct.pack('<I', 0x19930520)
        info = struct.pack('<I', 0x19930520)
        # Bound only through its handler stub, as the census keys it.
        bound = {}
        names = {'?F@@YAXXZ$ehhandler': ({0x54b100}, 'bindings')}
        self.assertEqual(bind_by_code([dsym('$T1', 0x560000, info)], bound, names,
                                      [('?F@@YAXXZ', 0x401000)], built.read, retail.read), 1)
        self.assertEqual(bound[0], Binding(0x55fe00, 'code'))
        # A unit's _$E initializer: its own bindings file, not another unit's.
        names = {'_$E1': ({0x4a0000, 0x4a0100}, 'bindings')}
        units = {'src/a': {'_$E1': 0x4a0000}, 'src/b': {'_$E1': 0x4a0100}}
        for source, expected in (('src/A.cpp', {0: Binding(0x55fd08, 'code')}), ('src/C.cpp', {})):
            bound = {}
            bind_by_code([dsym('$T1', 0x560000, info, source=source)], bound, names,
                         [('_$E1', 0x401000)], built.read, retail.read, units)
            self.assertEqual(bound, expected)

    def test_thunk_and_label_slots(self):
        def thunk(va, adjust, target):
            return {va: b'\x83\xe9' + bytes([adjust]) + b'\xe9' + struct.pack('<i', target - (va + 8))}
        built = FakeImage(thunk(0x403000, 4, 0x401000))
        retail = FakeImage({**thunk(0x4b0000, 4, 0x4a0000), **thunk(0x4b0010, 8, 0x4a0000)})
        names = {'?F@X@@UAEXXZ': ({0x4a0000}, 'bindings')}
        funcs = {0x401000: ['?F@X@@UAEXXZ'], 0x403000: ['?F@X@@W3AEXXZ']}
        seen = []
        resolver = Resolver([], {}, names, funcs, built, retail, {0x405000: 16},
                            lambda b, r, n: seen.append((b, r, n)) or r == 0x4c0000)
        slot = Reloc(0, REL_DIR32, '?F@X@@W3AEXXZ', False, 0)
        self.assertEqual(resolver.expected(slot, 0x403000, 0x4b0000), 0x4b0000)
        self.assertIsNone(resolver.expected(slot, 0x403000, 0x4b0010))     # another adjustment
        label = Reloc(0, REL_DIR32, '$L5', True, 0)
        self.assertEqual(resolver.expected(label, 0x405000, 0x4c0000), 0x4c0000)
        self.assertIsNone(resolver.expected(label, 0x405000, 0x4c0040))
        self.assertEqual(seen[0], (0x405000, 0x4c0000, 16))
        self.assertEqual(resolver.resolved_by, {'thunk': 1, 'code label': 1})


class RunClassTests(unittest.TestCase):
    CTX = {'vtables': {0x550414}, 'guid_span': None, 'reals': {struct.pack('<f', 0.2)},
           'bound_ends': {0x56cb80}}

    def cls(self, va, piece, refs=0, game_refs=None, targets=(), text=False, before=0, path=False):
        g = {'va': f'0x{va:08x}', 'size': len(piece), 'text': text, 'code_ref_count': refs,
             'targets': [f'0x{t:08x}' for t in targets]}
        if game_refs is not None:
            g['game_refs'] = game_refs
        return classify_run(g, piece, before, self.CTX, path)

    def test_classes(self):
        guid = bytes.fromhex('e00eb7d74043cf11b0630020af0b1e00')
        self.assertEqual(self.cls(0x550410, b'\x10\xa7\x55\x00'), 'vtable COL slot')
        self.assertEqual(self.cls(0x556050, guid + bytes(16)), 'GUID')
        self.assertEqual(self.cls(0x568994, b'D:\\aardvark\\VC\\krusty2\\Arrow.cpp\0', text=True, path=True),
                         '__FILE__ path')
        self.assertEqual(self.cls(0x56c170, b'cpp\0', refs=3, game_refs=3, before=ord('.')), 'string tail')
        self.assertEqual(self.cls(0x575adc, struct.pack('<f', 0.2), refs=1, game_refs=0),
                         'library or assembly data')
        self.assertEqual(self.cls(0x55258c, struct.pack('<f', 0.2), refs=1, game_refs=1), 'reciprocal constant')
        self.assertEqual(self.cls(0x56cb80, struct.pack('<II', 0x67c374, 0), refs=4, game_refs=4,
                                  targets=[0x56cb80]), 'end of previous table')
        self.assertEqual(self.cls(0x56db20, struct.pack('<I', 7), refs=1, game_refs=1), 'referenced data')
        self.assertEqual(self.cls(0x56b130, struct.pack('<I', 1)), 'unreferenced data')

    def test_guid_cluster_and_names(self):
        self.assertEqual(guid_cluster([0x556080, 0x556090, 0x5560f0, 0x5583a0]), (0x556080, 0x556100))
        self.assertIsNone(guid_cluster([]))
        self.assertTrue(guid_shaped(bytes.fromhex('e00eb7d74043cf11b0630020af0b1e00')))
        self.assertFalse(guid_shaped(struct.pack('<4I', 0, 1, 2, 3)))
        self.assertEqual(short_name('?Tick@ArcadeObject@@UAEHM@Z'), 'ArcadeObject::Tick')
        self.assertEqual(short_name('?Convert24To555@@YAXPAEPAGH@Z'), 'Convert24To555')
        self.assertEqual(short_name('_strnicmp'), 'strnicmp')
        # AMSTRMID's uuids.obj also defines stream purpose IDs and a type library ID.
        for name in ('_IID_IAMMultiMediaStream', '_MSPID_PrimaryVideo', '_LIBID_DirectShowStreamLib'):
            self.assertEqual(symbol_category(name), 'guid', name)
        self.assertEqual(symbol_category('?g_validMSPIDCount@@3HA'), 'game')

    def test_runs_count_game_references(self):
        retail = FakeImage({0x566000: struct.pack('<II', 5, 6)})
        gaps = uncovered_runs(retail, [], [(0x566000, 0x566008)], [], {0x566000: [0x401000, 0x540000]},
                              lambda va: 'Game::F' if va < 0x534426 else None, 0x534426)
        self.assertEqual((gaps[0]['game_refs'], gaps[0]['functions'], gaps[0]['targets']),
                         (1, ['Game::F'], ['0x00566000']))


@unittest.skipUnless(os.environ.get('MCM2_EXE') and Path(os.environ['MCM2_EXE']).is_file(),
                     'MCM2_EXE (retail image) not set')
class IntegrationTests(unittest.TestCase):
    def test_latest_build_binds_and_matches(self):
        builds = sorted((p for p in (ROOT / 'work' / 'game-build').glob('build-*')
                         if (p / 'mcm2.exe').is_file() and (p / 'mcm2.map').is_file()),
                        key=lambda p: p.stat().st_mtime)
        if not builds:
            self.skipTest('no linked build under work/game-build (tools/build_game.py)')
        from tools.linked_data_accuracy import analyse
        report = analyse(builds[-1], Path(os.environ['MCM2_EXE']), ROOT, code_refs=False)
        s = report['summary']
        game = s['by_category']['game']
        self.assertEqual(s['unplaced_symbols'], 0)
        self.assertGreater(game['equal_bytes'], 1_000_000)
        self.assertGreater(s['by_category']['string']['equal_bytes'], 30_000)
        # Every remaining difference is small: gameplay tables compare equal.
        self.assertLess(game.get('different_bytes', 0), 64)
        # RTTI records and EH tables compare; vtables slot by slot.
        self.assertEqual(s['by_category']['rtti'].get('different_bytes', 0), 0)
        self.assertGreater(s['by_category']['rtti']['equal_bytes'], 20_000)
        self.assertGreater(s['by_category']['eh']['equal_bytes'], 10_000)
        # Every EH table binds through the function that owns it, and none differs.
        self.assertEqual(s['by_category']['eh'].get('unbound', 0), 0)
        self.assertEqual(s['by_category']['eh'].get('different_bytes', 0), 0)
        self.assertGreater(s['by_category']['vtable']['equal_bytes'], 20_000)
        # Every slot names a function the census binds, or __purecall.
        self.assertEqual(s['by_category']['vtable'].get('unknown_pointer_bytes', 0), 0)


if __name__ == '__main__':
    unittest.main()
