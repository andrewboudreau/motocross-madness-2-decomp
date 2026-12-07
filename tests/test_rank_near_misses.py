"""rank_near_misses classifies aligned instruction diffs; synthetic inputs only, no VC6."""
import argparse
import json
import tempfile
import unittest
from pathlib import Path

from tools.frame_layout import Insn
from mcm2tool.coff import CoffRelocation, CoffSymbol
from tools.rank_near_misses import (add_registry_option, blocks, compare, diff_counts, frame_size, lane_for, norm,
                                    registry_rows, retail_extent, shape, symbol_insns)


def insns(*lines):
    out = []
    for k, line in enumerate(lines):
        mnemonic, _, op = line.partition(' ')
        out.append(Insn(0x401000 + 4 * k, mnemonic, op, 4))
    return out


class FakePE:
    def __init__(self, base, data):
        self.base, self.data = base, data

    def bytes_at_va(self, va, size):
        return self.data[va - self.base:va - self.base + size]


class FakeObject:
    def __init__(self, code, relocs, symbols):
        self.code, self.relocs = code, relocs
        self.symbol_by_index = {s.index: s for s in symbols}

    def symbol_extent(self, sym):
        return self.code, len(self.code), self.relocs


def symbol(index, name, section):
    return CoffSymbol(index, name, 0, section, 0x20, 2, 0)


class RankNearMissesTests(unittest.TestCase):
    def test_rows_come_from_the_registry(self):
        measured = {'symbol': '?AddArchive@ResourceManager@@QAEPAVFileStream@@PBDH@Z', 'object': 'ResourceManager.obj',
                    'score': 0.761, 'size': 802, 'first_divergence': None,
                    'shape': {'kind': 'structural', 'insns': [190, 193], 'diffs': [60, 50, 40, 30], 'calls': True}}
        functions = {
            '0x004e9030': {'unit': 'src/krusty2/ResourceManager.cpp', 'measured': measured},
            '0x00401000': {'unit': 'src/krusty2/Other.cpp', 'measured': dict(measured, symbol='?F@@YAXXZ')},
            '0x00402000': {'extent': {'end': '0x00403000', 'docs': ['X.md#x']}},     # no measured fields: not a row
        }
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / 'functions.json'
            path.write_text(json.dumps({'census': {'label': 'b', 'min_size': 32},
                                        'lanes': {'src/krusty2/ResourceManager.cpp': 'render'},
                                        'functions': functions}), encoding='utf-8')
            self.assertEqual(registry_rows(path), [
                dict(tu='src/krusty2/Other.cpp', va=0x401000, score='0.761', lane='?'),
                dict(tu='src/krusty2/ResourceManager.cpp', va=0x4e9030, score='0.761', lane='render')])
            with self.assertRaises(SystemExit):     # the near-miss index is no longer read
                registry_rows(Path(tmp) / 'NEAR_MISS_INDEX.md')

    def test_registry_option_keeps_the_index_spelling(self):
        ap = argparse.ArgumentParser()
        add_registry_option(ap)
        self.assertEqual(ap.parse_args([]).registry, 'config/functions.json')
        self.assertEqual(ap.parse_args(['--index', 'x.json']).registry, 'x.json')

    def test_lane_for(self):
        self.assertEqual(lane_for('render/Griddraw'), 'render')
        self.assertEqual(lane_for('camera/FollowCamera'), 'render')
        self.assertEqual(lane_for('ecosystem/EcoSystem'), 'render')
        self.assertEqual(lane_for('ui/GUIManager'), 'shell')
        self.assertEqual(lane_for('krusty2/vehicle/Bike'), 'rider')
        self.assertEqual(lane_for('krusty2/collision/CollisionObject'), 'body')
        self.assertEqual(lane_for('physics/tire/Tire'), 'rider')
        self.assertEqual(lane_for('krusty2/tire/Tire'), 'rider')
        self.assertEqual(lane_for('physics/bvh/Quadtree'), 'body')

    def test_diff_counts(self):
        self.assertEqual(diff_counts(['a', 'b'], ['a', 'b']), (0, 0))
        self.assertEqual(diff_counts(['a', 'b', 'c'], ['a', 'x', 'c']), (1, 1))
        # one inserted instruction costs one, not every later position
        self.assertEqual(diff_counts(['a', 'b', 'c', 'd'], ['a', 'n', 'b', 'c', 'd']), (1, 1))

    def test_norm_masks(self):
        code = insns('call 0x401234', 'mov eax, dword ptr [0x5a1234]', 'mov dword ptr [esp + 0x10], ecx',
                     'call dword ptr [edx + 8]')
        self.assertEqual(norm(code), ['call X', 'mov eax, dword ptr [G]', 'mov dword ptr [esp + 0x10], ecx',
                                      'call dword ptr [edx + 8]'])
        self.assertEqual(norm(code, mask_frame=True)[2], 'mov dword ptr [esp + S], ecx')
        self.assertEqual(norm(code, mask_reg=True)[2], 'mov dword ptr [esp + 0x10], R')
        self.assertEqual(norm(code, mnemonic_only=True), ['call', 'mov', 'mov', 'call'])

    def test_compare_kinds(self):
        retail = insns('push esi', 'mov esi, ecx', 'mov eax, dword ptr [esp + 8]', 'ret 4')
        self.assertEqual(compare(retail, retail)['kind'], 'identical')
        frame = insns('push esi', 'mov esi, ecx', 'mov eax, dword ptr [esp + 0xc]', 'ret 4')
        self.assertEqual(compare(frame, retail)['kind'], 'frame-only')
        reg = insns('push edi', 'mov edi, ecx', 'mov eax, dword ptr [esp + 8]', 'ret 4')
        result = compare(reg, retail)
        self.assertEqual((result['kind'], result['diffs'], result['hunks']), ('reg-only', 2, 1))
        both = insns('push edi', 'mov edi, ecx', 'mov eax, dword ptr [esp + 0xc]', 'ret 4')
        self.assertEqual(compare(both, retail)['kind'], 'frame+reg')
        extra = insns('push esi', 'xor eax, eax', 'mov esi, ecx', 'mov eax, dword ptr [esp + 8]', 'ret 4')
        result = compare(extra, retail)
        self.assertEqual((result['kind'], result['diffs'], result['hunks']), ('structural', 1, 1))

    def test_frame_size(self):
        self.assertEqual(frame_size(insns('sub esp, 0x5c', 'push ebx')), 0x5c)
        self.assertEqual(frame_size(insns('push ecx', 'push esi')), 4)
        self.assertEqual(frame_size(insns('push esi', 'ret')), 0)

    def test_retail_extent_stops_at_padded_ret(self):
        base = 0x401000
        body = bytes([0x8b, 0xc1, 0xc3])            # mov eax, ecx; ret
        data = body + bytes([0xcc] * 13) + bytes([0x33, 0xc0, 0xc3])
        self.assertEqual(retail_extent(FakePE(base, data), base, [base, base + len(data)]), 3)

    def test_symbol_insns_masks_relocations_but_not_except_list(self):
        # mov eax, fs:[0] (via __except_list); mov eax, [g_value]; ret
        code = bytes([0x64, 0xa1, 0, 0, 0, 0, 0xa1, 0, 0, 0, 0, 0xc3])
        func, seh, glob = symbol(0, '?f@@YAHXZ', 1), symbol(1, '__except_list', 0), symbol(2, '?g_value@@3HA', 0)
        relocs = [CoffRelocation(1, 2, 1, 6), CoffRelocation(1, 7, 2, 6)]
        got, size = symbol_insns(FakeObject(code, relocs, [func, seh, glob]), func)
        self.assertEqual(size, len(code))
        self.assertEqual(norm(got), ['mov eax, dword ptr fs:[0]', 'mov eax, dword ptr [G]', 'ret '])


class ShapeTests(unittest.TestCase):
    """shape(), the measurement behind an R diagnosis (tools/function_registry.py)."""
    # 0 cmp; 1 ja default; 2 jmp through the table; 3 case 0; 5 cases 1 and 2 (after case 0 falls
    # through); 8 default
    SWITCH = ('cmp eax, 2', 'ja 0x401020', 'jmp dword ptr [eax*4 + 0x401100]', 'mov ecx, 1', 'mov edx, 2',
              'inc ecx', 'xor edx, edx', 'ret', 'xor eax, eax', 'ret')
    TABLE = {0x401008: [0x40100c, 0x401014, 0x401014]}

    def test_masks_name_the_kind(self):
        retail = insns('push esi', 'mov esi, dword ptr [esp + 8]', 'mov eax, dword ptr [esi + 4]', 'pop esi', 'ret')
        renamed = insns('push edi', 'mov edi, dword ptr [esp + 8]', 'mov eax, dword ptr [edi + 4]', 'pop edi', 'ret')
        self.assertEqual(shape(renamed, retail),
                         {'kind': 'reg-only', 'insns': [5, 5], 'diffs': [4, 4, 0, 0], 'calls': True})
        moved = insns('push esi', 'mov esi, dword ptr [esp + 0xc]', 'mov eax, dword ptr [esi + 4]', 'pop esi', 'ret')
        self.assertEqual(shape(moved, retail)['kind'], 'frame-only')
        self.assertEqual(shape(retail, retail)['kind'], 'identical')

    def test_trailing_filler_is_left_out(self):
        retail = insns('mov eax, ecx', 'ret')
        padded = insns('mov eax, ecx', 'ret', 'lea ecx, [ecx]', 'nop')
        self.assertEqual(shape(padded, retail), {'kind': 'identical', 'insns': [2, 2], 'diffs': [0, 0, 0, 0],
                                                 'calls': True})

    def test_scheduling_is_another_order_inside_each_block(self):
        retail = insns('mov eax, dword ptr [esp + 4]', 'xor ecx, ecx', 'add eax, ecx', 'ret')
        swapped = insns('xor ecx, ecx', 'mov eax, dword ptr [esp + 4]', 'add eax, ecx', 'ret')
        self.assertEqual(shape(swapped, retail),
                         {'kind': 'scheduling', 'insns': [4, 4], 'diffs': [2, 2, 2, 2], 'calls': True})
        # the same instructions, one moved below the branch into the next block: not scheduling
        retail = insns('mov edx, 1', 'test eax, eax', 'je 0x401010', 'inc ecx', 'mov eax, ecx', 'ret')
        sunk = insns('test eax, eax', 'je 0x401010', 'mov edx, 1', 'inc ecx', 'mov eax, ecx', 'ret')
        self.assertEqual(shape(sunk, retail)['kind'], 'structural')

    def test_x87_instructions_keep_their_order(self):
        # the stack makes their order the data flow: this computes b - a where retail computes a - b
        retail = insns('fld dword ptr [ecx]', 'fld dword ptr [ecx + 4]', 'fsubp st(1)', 'fstp dword ptr [eax]', 'ret')
        swapped = insns('fld dword ptr [ecx + 4]', 'fld dword ptr [ecx]', 'fsubp st(1)', 'fstp dword ptr [eax]', 'ret')
        self.assertEqual(shape(swapped, retail)['kind'], 'structural')
        # an integer instruction may still move among them
        retail = insns('fld dword ptr [ecx]', 'mov eax, dword ptr [esp + 4]', 'fstp dword ptr [eax]', 'ret')
        hoisted = insns('mov eax, dword ptr [esp + 4]', 'fld dword ptr [ecx]', 'fstp dword ptr [eax]', 'ret')
        self.assertEqual(shape(hoisted, retail)['kind'], 'scheduling')

    def test_jumps_must_enter_the_same_blocks(self):
        # equal under every mask (norm() masks jump targets), but the two jumps trade targets
        retail = insns('test eax, eax', 'je 0x40100c', 'jmp 0x401010', 'inc ecx', 'dec ecx', 'ret')
        traded = insns('test eax, eax', 'je 0x401010', 'jmp 0x40100c', 'inc ecx', 'dec ecx', 'ret')
        self.assertEqual(shape(traded, retail),
                         {'kind': 'structural', 'insns': [6, 6], 'diffs': [0, 0, 0, 0], 'calls': True})

    def test_other_calls_are_never_r(self):
        retail = insns('push ecx', 'call 0x401234', 'ret')
        self.assertEqual(shape(retail, retail, same_calls=False)['kind'], 'structural')

    def test_switch_case_labels_come_from_the_tables(self):
        retail = insns(*self.SWITCH)
        within = list(self.SWITCH)
        within[5:7] = within[6], within[5]            # inside case 1's block
        across = list(self.SWITCH)
        across[4:6] = across[5], across[4]            # case 0's store sunk past case 1's label
        tables = (self.TABLE, self.TABLE)
        self.assertEqual(shape(insns(*within), retail, tables=tables)['kind'], 'scheduling')
        self.assertEqual(shape(insns(*across), retail, tables=tables)['kind'], 'structural')
        # without the case labels a body jumping through a table is never scheduling
        self.assertIsNone(blocks(retail))
        self.assertEqual(shape(insns(*within), retail)['kind'], 'structural')
        # a table that sends a case elsewhere is a difference even when every instruction is equal
        other = {0x401008: [0x40100c, 0x40100c, 0x401014]}
        self.assertEqual(shape(retail, retail, tables=(other, self.TABLE))['kind'], 'structural')


if __name__ == '__main__':
    unittest.main()
