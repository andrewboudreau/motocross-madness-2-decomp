"""rank_near_misses classifies aligned instruction diffs; synthetic inputs only, no VC6."""
import argparse
import json
import tempfile
import unittest
from pathlib import Path

from tools.frame_layout import Insn
from mcm2tool.coff import CoffRelocation, CoffSymbol
from tools.frame_layout import disassemble
from tools.rank_near_misses import (add_registry_option, blocks, compare, diff_counts, frame_size, is_spill, kind_cell,
                                    lane_for, measure, norm, registry_rows, reload_skips, retail_extent, shape,
                                    symbol_body, symbol_insns)


def insns(*lines):
    out = []
    for k, line in enumerate(lines):
        prefix = 'rep ' if line.startswith('rep ') else ''      # capstone's mnemonic keeps the prefix
        mnemonic, _, op = line[len(prefix):].partition(' ')
        out.append(Insn(0x401000 + 4 * k, prefix + mnemonic, op, 4))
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
                    'shape': {'kind': 'structural', 'insns': [190, 193], 'diffs': [60, 50, 40, 30], 'calls': True,
                              'misreads': None}}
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
                dict(tu='src/krusty2/Other.cpp', va=0x401000, score='0.761', lane='?', size=802,
                     census_kind='structural'),
                dict(tu='src/krusty2/ResourceManager.cpp', va=0x4e9030, score='0.761', lane='render', size=802,
                     census_kind='structural')])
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

    def test_ebp_is_a_frame_pointer_only_in_an_ebp_frame(self):
        framed = insns('push ebp', 'mov ebp, esp', 'mov eax, dword ptr [ebp - 8]', 'mov ecx, dword ptr [esp]')
        self.assertEqual(norm(framed, mask_frame=True)[2:],
                         ['mov eax, dword ptr [ebp + S]', 'mov ecx, dword ptr [esp + S]'])
        # VC6 /O2 allocates ebp as a register: [ebp + 4] is a field, not a frame slot
        plain = insns('mov eax, dword ptr [ebp + 4]', 'mov ecx, dword ptr [esp + 8]')
        self.assertEqual(norm(plain, mask_frame=True), ['mov eax, dword ptr [ebp + 4]', 'mov ecx, dword ptr [esp + S]'])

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

    # cmp eax, 1; ja default; jmp [eax*4 + table]; call ?g@@YAXXZ; ret; default: xor eax, eax; ret; padding;
    # the table (cases at 0xc and 0x12)
    SWITCH = bytes.fromhex('83f801' '770d' 'ff248518000000' 'e800000000' 'c3' '33c0' 'c3' '909090' '0c000000' '12000000')

    def test_symbol_body_names_calls_and_reads_its_tables(self):
        func, callee = symbol(0, '?f@@YAHH@Z', 1), symbol(1, '?g@@YAXXZ', 0)
        relocs = [CoffRelocation(1, 8, 0, 6), CoffRelocation(1, 13, 1, 0x14),
                  CoffRelocation(1, 24, 0, 6), CoffRelocation(1, 28, 0, 6)]
        body = symbol_body(FakeObject(self.SWITCH, relocs, [func, callee]), func)
        self.assertEqual((body['size'], body['calls'], body['tables']), (24, ['?g@@YAXXZ'], {5: [0xc, 0x12]}))
        # retail's copy at 0x401000, its table at 0x401018 and its callee at 0x402000
        retail = disassemble(self.SWITCH[:5] + bytes.fromhex('ff248518104000' 'e8ef0f0000') + self.SWITCH[17:24],
                             0x401000)
        tables = {0x401005: [0x40100c, 0x401012]}
        self.assertEqual(measure(body, retail, tables, True)['kind'], 'identical')
        # the census's kinds: no R shape calls other functions
        got = measure(body, retail, tables, False)
        self.assertEqual((got['kind'], got['calls'], got['diffs']), ('structural', False, 0))

    def test_a_kind_the_census_did_not_measure_names_the_census(self):
        self.assertEqual(kind_cell({'kind': 'spill', 'census_kind': 'spill'}), 'spill')
        self.assertEqual(kind_cell({'kind': 'spill', 'census_kind': 'structural'}), 'spill (census: structural)')
        self.assertEqual(kind_cell({'kind': 'reg-only'}), 'reg-only')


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
                         {'kind': 'reg-only', 'insns': [5, 5], 'diffs': [4, 4, 0, 0], 'calls': True, 'misreads': 0})
        self.assertEqual(shape(retail, retail)['kind'], 'identical')
        # an argument's slot is the caller's: reading another argument is not a frame slot renamed
        other = insns('push esi', 'mov esi, dword ptr [esp + 0xc]', 'mov eax, dword ptr [esi + 4]', 'pop esi', 'ret')
        self.assertEqual(shape(other, retail),
                         {'kind': 'structural', 'insns': [5, 5], 'diffs': [1, 0, 1, 0], 'calls': True, 'misreads': 1})
        # `this` in ebp: its fields are not frame slots, so another register holding it is a renaming
        held = insns('push ebp', 'mov ebp, dword ptr [esp + 8]', 'mov eax, dword ptr [ebp + 4]', 'pop ebp', 'ret')
        self.assertEqual(shape(held, renamed)['kind'], 'reg-only')

    def test_trailing_filler_is_left_out(self):
        retail = insns('mov eax, ecx', 'ret')
        padded = insns('mov eax, ecx', 'ret', 'lea ecx, [ecx]', 'nop')
        self.assertEqual(shape(padded, retail), {'kind': 'identical', 'insns': [2, 2], 'diffs': [0, 0, 0, 0],
                                                 'calls': True, 'misreads': 0})

    def test_scheduling_is_another_order_inside_each_block(self):
        retail = insns('mov eax, dword ptr [esp + 4]', 'xor ecx, ecx', 'add eax, ecx', 'ret')
        swapped = insns('xor ecx, ecx', 'mov eax, dword ptr [esp + 4]', 'add eax, ecx', 'ret')
        self.assertEqual(shape(swapped, retail),
                         {'kind': 'scheduling', 'insns': [4, 4], 'diffs': [2, 2, 2, 2], 'calls': True, 'misreads': 0})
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
                         {'kind': 'structural', 'insns': [6, 6], 'diffs': [0, 0, 0, 0], 'calls': True,
                          'misreads': None})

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


class MisreadsTests(unittest.TestCase):
    """The masks equate any two registers and any two frame slots; misreads() follows each value
    from the instruction that wrote it to the operands that read it, so that a renaming stays R
    and an exchange does not."""

    def test_registers_exchanged(self):
        retail = insns('mov eax, dword ptr [esp + 4]', 'mov ecx, dword ptr [esp + 8]', 'sub eax, ecx', 'ret')
        exchanged = insns('mov ecx, dword ptr [esp + 4]', 'mov eax, dword ptr [esp + 8]', 'sub eax, ecx', 'ret')
        self.assertEqual(shape(exchanged, retail),
                         {'kind': 'structural', 'insns': [4, 4], 'diffs': [2, 2, 0, 0], 'calls': True, 'misreads': 2})
        # the same loads in another order compute the same a - b
        reordered = insns('mov ecx, dword ptr [esp + 8]', 'mov eax, dword ptr [esp + 4]', 'sub eax, ecx', 'ret')
        self.assertEqual(shape(reordered, retail),
                         {'kind': 'frame+reg', 'insns': [4, 4], 'diffs': [2, 2, 2, 0], 'calls': True, 'misreads': 0})

    def test_renamings(self):
        # an add reads its two registers in either order
        retail = insns('mov eax, dword ptr [esp + 4]', 'mov ecx, dword ptr [esp + 8]', 'add eax, ecx', 'ret')
        added = insns('mov ecx, dword ptr [esp + 4]', 'mov eax, dword ptr [esp + 8]', 'add eax, ecx', 'ret')
        self.assertEqual(shape(added, retail)['kind'], 'reg-only')
        # a value pushed and popped moves, as a register copy does
        retail = insns('mov eax, dword ptr [esp + 4]', 'push eax', 'pop ecx', 'mov edx, dword ptr [ecx]', 'ret')
        popped = insns('mov eax, dword ptr [esp + 4]', 'push eax', 'pop edx', 'mov ecx, dword ptr [edx]', 'ret')
        self.assertEqual(shape(popped, retail)['kind'], 'reg-only')

    def test_frame_slots_renamed_or_exchanged(self):
        head = ('sub esp, 0xc', 'mov eax, dword ptr [esp + 0x10]', 'mov ecx, dword ptr [esp + 0x14]')
        tail = ('add esp, 0xc', 'ret')
        retail = insns(*head, 'mov dword ptr [esp + 4], eax', 'mov dword ptr [esp + 8], ecx',
                       'fld dword ptr [esp + 4]', 'fsub dword ptr [esp + 8]', *tail)
        renamed = insns(*head, 'mov dword ptr [esp + 8], eax', 'mov dword ptr [esp + 4], ecx',
                        'fld dword ptr [esp + 8]', 'fsub dword ptr [esp + 4]', *tail)
        self.assertEqual(shape(renamed, retail),
                         {'kind': 'frame-only', 'insns': [9, 9], 'diffs': [4, 0, 4, 0], 'calls': True, 'misreads': 0})
        exchanged = insns(*head, 'mov dword ptr [esp + 4], eax', 'mov dword ptr [esp + 8], ecx',
                          'fld dword ptr [esp + 8]', 'fsub dword ptr [esp + 4]', *tail)
        self.assertEqual(shape(exchanged, retail)['kind'], 'structural')
        # two arguments: a * b where retail computes b * a
        retail = insns('fld dword ptr [esp + 4]', 'fmul dword ptr [esp + 8]', 'ret')
        swapped = insns('fld dword ptr [esp + 8]', 'fmul dword ptr [esp + 4]', 'ret')
        self.assertEqual(shape(swapped, retail),
                         {'kind': 'structural', 'insns': [3, 3], 'diffs': [2, 0, 2, 0], 'calls': True, 'misreads': 2})

    def test_string_stores_write_the_slots_they_cover(self):
        # rep stosd zeroes two slots and rep movsd copies two more; the products read them crosswise
        fill = ('sub esp, 0x14', 'xor eax, eax', 'mov ecx, 2', 'lea edi, [esp + 0xc]',
                'rep stosd dword ptr es:[edi], eax', 'mov esi, dword ptr [esp + 0x18]', 'mov ecx, 2',
                'lea edi, [esp + 4]', 'rep movsd dword ptr es:[edi], dword ptr [esi]')
        tail = ('add esp, 0x14', 'ret')
        retail = insns(*fill, 'fld dword ptr [esp + 4]', 'fmul dword ptr [esp + 0xc]', *tail)
        crossed = insns(*fill, 'fld dword ptr [esp + 0xc]', 'fmul dword ptr [esp + 4]', *tail)
        self.assertEqual(shape(crossed, retail)['misreads'], 2)

    def test_constants_are_values(self):
        # two zeros made in another order are no exchange: either register holds 0
        retail = insns('xor eax, eax', 'xor ecx, ecx', 'inc eax', 'push eax', 'push ecx', 'call 0x402000', 'ret')
        built = insns('xor ecx, ecx', 'xor eax, eax', 'inc eax', 'push eax', 'push ecx', 'call 0x402000', 'ret')
        self.assertEqual(shape(built, retail),
                         {'kind': 'reg-only', 'insns': [7, 7], 'diffs': [2, 2, 0, 0], 'calls': True, 'misreads': 0})
        # but another constant is another value
        other = insns('xor ecx, ecx', 'mov eax, 1', 'inc eax', 'push eax', 'push ecx', 'call 0x402000', 'ret')
        self.assertEqual(shape(other, insns('xor ecx, ecx', 'mov eax, 2', 'inc eax', 'push eax', 'push ecx',
                                            'call 0x402000', 'ret'))['kind'], 'structural')
        # a register compared equal to a constant holds the constant: past `cmp eax, esi; je` with
        # esi 0 both are 0, whichever of the two zero registers retail compares with
        tail = ('inc eax', 'push esi', 'push edi', 'call 0x402010', 'ret')
        built = insns('call 0x402000', 'xor esi, esi', 'xor edi, edi', 'cmp eax, esi', 'je 0x401018', *tail)
        retail = insns('call 0x402000', 'xor esi, esi', 'xor edi, edi', 'cmp eax, edi', 'je 0x401018', *tail)
        self.assertEqual(shape(built, retail),
                         {'kind': 'reg-only', 'insns': [10, 10], 'diffs': [1, 1, 0, 0], 'calls': True, 'misreads': 0})

    def test_registers_compared_equal_hold_one_value(self):
        # past `cmp eax, ecx; jne`, pushing ecx is pushing eax; past `je` it is not
        for jump, kind in (('jne', 'reg-only'), ('je', 'structural')):
            retail = insns('mov eax, dword ptr [esp + 4]', 'mov ecx, dword ptr [esp + 8]', 'cmp eax, ecx',
                           f'{jump} 0x401018', 'push ecx', 'pop edx', 'ret')
            built = insns('mov eax, dword ptr [esp + 4]', 'mov ecx, dword ptr [esp + 8]', 'cmp eax, ecx',
                          f'{jump} 0x401018', 'push eax', 'pop edx', 'ret')
            self.assertEqual(shape(built, retail)['kind'], kind, jump)


class SpillTests(unittest.TestCase):
    """The spill kind: retail's blocks but for the moves, saves and reload jumps another register
    allocation adds or leaves out, the values read as retail reads them."""

    def test_a_value_kept_in_a_register_or_spilled_around_a_call(self):
        kept = insns('push esi', 'mov esi, dword ptr [esp + 8]', 'call 0x402000', 'mov eax, dword ptr [esi + 4]',
                     'pop esi', 'ret')
        spilled = insns('push ecx', 'mov eax, dword ptr [esp + 8]', 'mov dword ptr [esp], eax', 'call 0x402000',
                        'mov ecx, dword ptr [esp]', 'mov eax, dword ptr [ecx + 4]', 'pop ecx', 'ret')
        got = shape(kept, spilled)
        self.assertEqual((got['kind'], got['insns'], got['misreads']), ('spill', [6, 8], 0))
        self.assertEqual(shape(kept, spilled, same_calls=False)['kind'], 'structural')

    def test_a_loop_entered_past_the_reload_at_its_top(self):
        kept = insns('mov eax, dword ptr [esp + 4]', 'dec eax', 'jne 0x401004', 'ret')
        # 1 jmp past the reload at 2, the loop's top; 4 spills what 2 reloads
        reloaded = insns('mov eax, dword ptr [esp + 4]', 'jmp 0x40100c', 'mov eax, dword ptr [esp + 4]', 'dec eax',
                         'mov dword ptr [esp + 4], eax', 'jne 0x401008', 'ret')
        self.assertEqual(reload_skips(reloaded, False), {1})
        got = shape(kept, reloaded)
        self.assertEqual((got['kind'], got['insns'], got['misreads']), ('spill', [4, 7], 0))
        # a jump over anything but reloads is a block of its own
        skipped = insns('mov eax, dword ptr [esp + 4]', 'jmp 0x40100c', 'inc eax', 'dec eax',
                        'mov dword ptr [esp + 4], eax', 'jne 0x401008', 'ret')
        self.assertEqual(reload_skips(skipped, False), set())
        self.assertEqual(shape(kept, skipped)['kind'], 'structural')

    def test_what_is_not_a_spill(self):
        compared = insns('mov eax, dword ptr [esp + 4]', 'cmp eax, 0x1e0', 'ret')
        # a constant held in a register: `mov ebp, 0x1e0` and `cmp eax, ebp` are no moves of values
        held = insns('push ebp', 'mov ebp, 0x1e0', 'mov eax, dword ptr [esp + 8]', 'cmp eax, ebp', 'pop ebp', 'ret')
        self.assertEqual(shape(compared, held), {'kind': 'structural', 'insns': [3, 6], 'diffs': [5, 4, 5, 4],
                                                 'calls': True, 'misreads': None})
        # another frame size
        small = insns('sub esp, 4', 'mov eax, dword ptr [esp + 8]', 'add esp, 4', 'ret')
        large = insns('sub esp, 8', 'mov eax, dword ptr [esp + 0xc]', 'mov dword ptr [esp], eax', 'add esp, 8', 'ret')
        self.assertEqual(shape(small, large)['kind'], 'structural')
        self.assertFalse(is_spill(insns('mov eax, dword ptr [ebp - 8]')[0], False))
        self.assertTrue(is_spill(insns('mov eax, dword ptr [ebp - 8]')[0], True))
        self.assertFalse(is_spill(insns('push eax')[0], False))
        self.assertTrue(is_spill(insns('pop edi')[0], False))

    def test_an_exchange_through_a_spill_is_still_an_exchange(self):
        subtracted = insns('mov eax, dword ptr [esp + 4]', 'mov ecx, dword ptr [esp + 8]', 'sub eax, ecx', 'ret')
        # b - a through a copy: the subtraction reads its operands the other way round
        reversed_ = insns('mov eax, dword ptr [esp + 4]', 'mov ecx, dword ptr [esp + 8]', 'mov edx, ecx',
                          'sub edx, eax', 'mov eax, edx', 'ret')
        got = shape(subtracted, reversed_)
        self.assertEqual((got['kind'], got['misreads']), ('structural', 2))


if __name__ == '__main__':
    unittest.main()
