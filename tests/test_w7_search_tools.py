"""tools/frame_search.py, tools/register_web.py and tools/shift_score.py: the parts with no VC6 or retail input."""
import unittest

from tools.frame_layout import FrameSymbol, Insn, flatten, predict_layout
from tools.frame_search import describe, search
from tools.register_web import classify, masked, registers, webs
from tools.shift_score import code_end, score, text


def order(symbols):
    return flatten(predict_layout([FrameSymbol(s.name, s.count, s.size, s.last_use) for s in symbols]))


class FrameSearchTests(unittest.TestCase):
    def test_already_in_order_costs_nothing(self):
        syms = [FrameSymbol('a', 3, 4, 1), FrameSymbol('b', 1, 4, 2)]
        self.assertEqual(search(syms, order(syms)), (0, [()]))

    def test_one_more_use_swaps_two_slots(self):
        syms = [FrameSymbol('a', 2, 4, 1), FrameSymbol('b', 1, 4, 2)]
        self.assertEqual(order(syms), ['a', 'b'])
        cost, sets = search(syms, ['b', 'a'], budget=3)
        self.assertEqual(cost, 2)
        trial = {s.name: s.count for s in syms}
        for kind, name, _ in sets[0]:
            trial[name] += 1 if kind == '+' else -1
        self.assertEqual(order([FrameSymbol(n, trial[n], 4, i) for i, n in enumerate('ab', 1)]), ['b', 'a'])

    def test_unreachable_target_within_budget(self):
        syms = [FrameSymbol('a', 9, 4, 1), FrameSymbol('b', 1, 4, 2)]
        self.assertIsNone(search(syms, ['b', 'a'], budget=1))

    def test_describe(self):
        self.assertEqual(describe((('+', 'x', None), ('L', 'y', 'z'))), '+1 x, y last used after z')
        self.assertEqual(describe(()), '(none)')


def insn(addr, mn, op, size=2):
    return Insn(addr, mn, op, size)


class RegisterWebTests(unittest.TestCase):
    def test_masking_folds_register_widths(self):
        self.assertEqual(masked('mov', 'al, byte ptr [esi + 0x10]'), 'mov R, byte ptr [R + N]')
        self.assertEqual(registers('mov al, byte ptr [esi + 0x10]'.split(' ', 1)[1]), ['eax', 'esi'])

    def test_point_swap_against_web_swap(self):
        cand = [insn(0, 'mov', 'eax, ecx'), insn(2, 'add', 'eax, 1'), insn(4, 'mov', 'edx, eax'),
                insn(6, 'mov', 'esi, 1'), insn(8, 'mov', 'esi, 2'), insn(10, 'mov', 'esi, 3')]
        retail = [insn(0, 'mov', 'eax, ecx'), insn(2, 'add', 'eax, 1'), insn(4, 'mov', 'ecx, eax'),
                  insn(6, 'mov', 'edi, 1'), insn(8, 'mov', 'edi, 2'), insn(10, 'mov', 'edi, 3')]
        w = webs(cand, retail, list(zip(range(6), range(6))))
        lines, kind = classify(w)
        self.assertEqual(kind, 'web')
        self.assertTrue(any(l.startswith('edx: web swap') or l.startswith('edx: point swap') for l in lines))
        self.assertTrue(any(l.startswith('esi: web swap') for l in lines))


class ShiftScoreTests(unittest.TestCase):
    def test_a_shift_keeps_the_score(self):
        cand = [insn(0, 'jne', '0x6'), insn(2, 'nop', ''), insn(4, 'nop', ''), insn(6, 'ret', '')]
        retail = [insn(0x100, 'jne', '0x104'), insn(0x102, 'nop', ''), insn(0x104, 'ret', '')]
        r = score(cand, retail)
        self.assertEqual(r['jumps'], 1)
        self.assertEqual(r['jumps_kept'], 1)      # an extra nop shifts the target; it is still retail's ret
        self.assertEqual(r['score'], 1.0)
        wrong = [insn(0, 'jne', '0x4'), insn(2, 'nop', ''), insn(4, 'nop', ''), insn(6, 'ret', '')]
        self.assertEqual(score(wrong, retail)['jumps_kept'], 0)   # lands on a nop, not on the ret
        same = [insn(0, 'jne', '0x6'), insn(2, 'nop', ''), insn(4, 'nop', ''), insn(6, 'ret', '')]
        shifted = [insn(0x100, 'jne', '0x107'), insn(0x102, 'nop', '', 3), insn(0x105, 'nop', ''), insn(0x107, 'ret', '')]
        self.assertEqual(score(same, shifted)['score'], 1.0)

    def test_relocated_fields_mask_like_addresses(self):
        self.assertEqual(text(insn(0, 'fld', 'dword ptr [0]'), True), text(insn(0, 'fld', 'dword ptr [0x56a3c0]')))
        self.assertEqual(text(insn(0, 'jmp', 'dword ptr [eax*4]'), True),
                         text(insn(0, 'jmp', 'dword ptr [eax*4 + 0x407400]')))
        self.assertEqual(text(insn(0, 'push', '0'), True), text(insn(0, 'push', '0x55f1d0')))

    def test_code_end_stops_at_the_switch_table(self):
        retail = [insn(0x1000, 'jmp', 'dword ptr [eax*4 + 0x1010]', 7), insn(0x1007, 'ret', '', 1)]
        self.assertEqual(code_end(retail, 0x20), 0x10)


if __name__ == '__main__':
    unittest.main()
