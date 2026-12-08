import json
import tempfile
import unittest
from pathlib import Path

from mcm2tool.pe import PEFormatError
from tools.frame_layout import disassemble
from tools.audit_game_vtables import load_bindings
from tools.linked_accuracy import (callee_mismatch, case_symbols, compared_body, drop_tables, first_divergence,
                                   forward_target, jump_tables, parse_functions, same_calls, similarity,
                                   target_symbols)


class FakeImage:
    """The part of PEImage that read_va uses: one mapped range."""

    def __init__(self, base, data):
        self.base, self.data = base, data

    def va_to_offset(self, va):
        if not self.base <= va < self.base + len(self.data):
            raise PEFormatError(f'{va:#x} not mapped')
        return va - self.base


MAP = """\
  Address         Publics by Value              Rva+Base     Lib:Object

 0001:00000000       ??0AgeManager@@QAE@XZ      00401000 f   AgeManager.obj
 0001:00000020       ??_EFoo@@UAEPAXI@Z         00401020 f i Foo.obj
 0002:00000000       ?g_data@@3HA               00500000     Data.obj
 0001:00000010       _memmove                   00401010 f   LIBCMT:memmove.obj
"""


class LinkedAccuracyTest(unittest.TestCase):
    def test_parse_functions_keeps_code_symbols_in_address_order(self):
        self.assertEqual(parse_functions(MAP), [
            (0x401000, '??0AgeManager@@QAE@XZ', 'AgeManager.obj'),
            (0x401010, '_memmove', 'LIBCMT:memmove.obj'),
            (0x401020, '??_EFoo@@UAEPAXI@Z', 'Foo.obj'),
        ])

    def test_target_symbols_bind_only_unique_unbound_matches(self):
        funcs = [(0x401000, '?Insert@QuadTree@@QAEXPAX@Z', 'A.obj'),
                 (0x401010, '?Draw@Foo@@QAEXXZ', 'B.obj'),
                 (0x401020, '?Draw@Bar@@QAEXXZ', 'B.obj'),
                 (0x401030, '?Bound@Baz@@QAEXXZ', 'C.obj'),
                 (0x401040, '?Pose@Bike@@UAEXM@Z', 'Bike.obj')]
        bindings = {'?Bound@Baz@@QAEXXZ': {0x460000}}
        with tempfile.TemporaryDirectory() as tmp:
            d = Path(tmp) / 'samples' / 'x'
            d.mkdir(parents=True)
            (d / 'targets.json').write_text(json.dumps([
                {'target_va': '0x4a0000', 'candidate_symbol_contains': 'Insert@QuadTree'},
                {'target_va': '0x4a0100', 'candidate_symbol_contains': '?Draw@'},
                {'target_va': '0x4a0200', 'candidate_symbol_contains': 'Bound@Baz'},
                {'target_va': '0x4a0300'},
            ]), encoding='utf-8')
            # A promoted unit's near misses keep their targets in src/.
            unit = Path(tmp) / 'src' / 'vehicle'
            unit.mkdir(parents=True)
            (unit / 'targets.json').write_text(json.dumps([
                {'target_va': '0x4a0400', 'candidate_symbol_contains': 'Pose@Bike'},
            ]), encoding='utf-8')
            got = target_symbols(funcs, bindings, Path(tmp))
        self.assertEqual(got, {'?Insert@QuadTree@@QAEXPAX@Z': 0x4a0000, '?Pose@Bike@@UAEXM@Z': 0x4a0400})

    def test_a_fragment_falls_back_to_its_own_unit(self):
        # '?Draw@' is in two linked functions; a unit's manifest and a calibration case name
        # the one in their unit, as run_calibration finds a case's symbol in its object.
        funcs = [(0x401010, '?Draw@Foo@@QAEXXZ', 'Foo.obj'),
                 (0x401020, '?Draw@Bar@@QAEXXZ', 'Bar.obj'),
                 (0x401030, '?Step@Bar@@QAEXXZ', 'Bar.obj'),
                 (0x401040, '?Full@Bar@@QAEXXZ', 'Bar.obj')]
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / 'src').mkdir()
            (root / 'tools').mkdir()
            (root / 'src' / 'Foo.targets.json').write_text(json.dumps([
                {'target_va': '0x4a0000', 'candidate_symbol_contains': '?Draw@'}]), encoding='utf-8')
            (root / 'tools' / 'run_calibration.py').write_text(
                "CASES = [{'symbol': '?Draw@', 'source': 'src/Bar.cpp', 'target_va': '0x4a0100'}]\n"
                "CASES += [{'symbol': '?Step@Bar', 'source': 'src/Bar.cpp', 'target_va': '0x4a0200'},\n"
                "          {'symbol': '?Full@Bar@@QAEXXZ', 'source': 'src/Bar.cpp', 'target_va': '0x4a0300'}]\n",
                encoding='utf-8')
            bindings = load_bindings(root)
            self.assertEqual(bindings['?Full@Bar@@QAEXXZ'], {0x4a0300})     # the second block counts too
            self.assertEqual(target_symbols(funcs, bindings, root), {'?Draw@Foo@@QAEXXZ': 0x4a0000})
            self.assertEqual(case_symbols(funcs, bindings, root),
                             {'?Draw@Bar@@QAEXXZ': 0x4a0100, '?Step@Bar@@QAEXXZ': 0x4a0200})

    def test_forwarder_is_followed_but_real_body_is_not(self):
        # mov eax,[esp+8]; push eax; mov ecx,[esp+8]; push ecx; call 0x2000; add esp,8; ret
        forwarder = disassemble(bytes.fromhex('8b44240850' '8b4c240851' 'e8f10f0000' '83c408' 'c3'), 0x1000)
        self.assertEqual(forward_target(forwarder), 0x2000)
        jmp = disassemble(bytes.fromhex('e9fb0f0000'), 0x1000)       # jmp 0x2000
        self.assertEqual(forward_target(jmp), 0x2000)
        # a compare and branch make it an implementation, not a forwarder
        real = disassemble(bytes.fromhex('85c07405' 'e8f70f0000' 'c3'), 0x1000)
        self.assertIsNone(forward_target(real))
        # a constructor: base call plus a vptr store through esi is not a forwarder
        ctor = disassemble(bytes.fromhex('56' '8bf1' 'e8f80f0000' 'c70600305000' '8bc6' '5e' 'c3'), 0x1000)
        self.assertIsNone(forward_target(ctor))
        # a by-value argument copied through `mov ecx, esp` still forwards
        byval = disassemble(bytes.fromhex('83ec0c' '8bcc' '8b442410' '8901' 'e8f00f0000' 'c3'), 0x1000)
        self.assertEqual(forward_target(byval), 0x2000)

    def test_forwarder_is_not_followed_when_retail_forwards_too(self):
        # push eax; call 0x2000; ret -- a linked forwarder at 0x1000 to a body at 0x2000
        forwarder = disassemble(bytes.fromhex('50' 'e8fa0f0000' 'c3'), 0x1000)
        callee = disassemble(bytes.fromhex('33c0' 'c3'), 0x2000)
        bodies = [forwarder, callee]
        funcs = [(0x1000, '?A@@YAXXZ', 'A.obj'), (0x2000, '?B@@YAXXZ', 'B.obj')]
        index = {0x1000: 0, 0x2000: 1}
        real = disassemble(bytes.fromhex('85c07405' 'e8f70f0000' 'c3'), 0x5000)
        b, via = compared_body(0, real, index, bodies.__getitem__, funcs)
        self.assertEqual((b, via), (callee, ['?B@@YAXXZ']))
        retail_forwarder = disassemble(bytes.fromhex('51' 'e8fa0f0000' 'c3'), 0x5000)
        b, via = compared_body(0, retail_forwarder, index, bodies.__getitem__, funcs)
        self.assertEqual((b, via), (forwarder, []))

    def test_switch_tables_after_the_code_are_not_decoded(self):
        # xor ecx,ecx; mov cl,[eax+0x1014]; jmp [ecx*4+0x1010]; ret; then the jump table at 0x1010
        # and a byte index table, whose absolute entries differ in a relinked body.
        code = bytes.fromhex('33c9' '8a8814100000' 'ff248d10100000' 'c3') + \
            bytes.fromhex('0f100000') + bytes.fromhex('00000000')
        insns = drop_tables(disassemble(code, 0x1000))
        self.assertEqual([x.mnemonic for x in insns], ['xor', 'mov', 'jmp', 'ret'])
        # a global array displacement outside the body is not a table
        load = disassemble(bytes.fromhex('8b048d00305000' 'c3'), 0x1000)
        self.assertEqual(drop_tables(load), load)

    def test_jump_tables_give_the_case_labels_in_table_order(self):
        # cmp eax,1; ja 0x1010; jmp [eax*4+0x1014]; inc ecx (case 0); dec ecx (case 1); ret; nop;
        # xor eax,eax (default); ret; nop; then the table, and a dword that is no address of the body
        code = bytes.fromhex('83f801' '770b' 'ff248514100000' '41' '49' 'c3' '90' '33c0' 'c3' '90') + \
            bytes.fromhex('0c100000' '0d100000' '00000000')
        insns = drop_tables(disassemble(code, 0x1000))
        self.assertEqual(jump_tables(FakeImage(0x1000, code), insns), {0x1005: [0x100c, 0x100d]})
        # a table that runs off the image ends there
        self.assertEqual(jump_tables(FakeImage(0x1000, code[:0x18]), insns), {0x1005: [0x100c]})
        self.assertEqual(jump_tables(FakeImage(0x1000, code), []), {})

    def test_same_calls_need_each_target_in_retail_order(self):
        bound = {0x2000: {0x500000}, 0x2010: {0x500100, 0x500200}}     # 0x2010: two folded functions

        def to_retail(target):
            return bound.get(target, set())

        self.assertTrue(same_calls([0x2000, 0x2010], [0x500000, 0x500200], to_retail))
        self.assertFalse(same_calls([0x2010, 0x2000], [0x500000, 0x500200], to_retail))     # another order
        self.assertFalse(same_calls([0x2000], [0x500000, 0x500200], to_retail))             # one call fewer
        self.assertFalse(same_calls([0x2000, 0x3000], [0x500000, 0x500200], to_retail))     # an unbound target
        # callee_mismatch sees the same calls in another order as no mismatch at all
        self.assertEqual(callee_mismatch([0x2010, 0x2000], [0x500000, 0x500200], to_retail), ([], []))

    def test_similarity_masks_frame_registers_and_ebp_frames(self):
        # push esi; mov esi,esp; mov eax,[esp+8]; pop esi; ret
        esp_frame = disassemble(bytes.fromhex('56' '8bf4' '8b442408' '5e' 'c3'), 0)
        # push ebp; mov ebp,esp; mov ecx,[ebp+8]; pop ebp; ret
        ebp_frame = disassemble(bytes.fromhex('55' '8bec' '8b4d08' '5d' 'c3'), 0)
        self.assertEqual(similarity(esp_frame, ebp_frame, strict=False), 1.0)
        self.assertLess(similarity(esp_frame, ebp_frame, strict=True), 1.0)
        # without `mov ebp, esp` ebp is one more register: [ebp + 8] is a field, as [esi + 8] is
        field = disassemble(bytes.fromhex('8b4d08' 'c3'), 0)                # mov ecx,[ebp+8]; ret
        self.assertLess(similarity(disassemble(bytes.fromhex('8b442404' 'c3'), 0), field, strict=False), 1.0)
        self.assertEqual(similarity(disassemble(bytes.fromhex('8b4608' 'c3'), 0), field, strict=False), 1.0)

    def test_first_divergence_is_the_first_unequal_run_of_the_alignment(self):
        # push esi; mov eax,[esp+8]; mov ecx,[esp+0xc]; pop esi; ret
        retail = disassemble(bytes.fromhex('56' '8b442408' '8b4c240c' '5e' 'c3'), 0x401000)
        # the same with the two loads' registers swapped: the second instruction differs
        built = disassemble(bytes.fromhex('56' '8b4c2408' '8b44240c' '5e' 'c3'), 0x402000)
        self.assertIsNone(first_divergence(retail, retail, strict=True))
        self.assertEqual(first_divergence(built, retail, strict=True),
                         {'offset': 1, 'retail': 'mov eax, dword ptr [esp + 8]', 'built': 'mov ecx, dword ptr [esp + 8]'})
        # equal once registers are masked: no divergence for the masked census
        self.assertIsNone(first_divergence(built, retail, strict=False))
        # a built body with an extra tail instruction diverges at retail's end, with no retail side
        longer = disassemble(bytes.fromhex('56' '8b442408' '8b4c240c' '5e' 'c3' '90'), 0x402000)
        self.assertEqual(first_divergence(longer, retail, strict=True), {'offset': 11, 'retail': None, 'built': 'nop'})


if __name__ == '__main__':
    unittest.main()
