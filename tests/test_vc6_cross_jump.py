"""VC6 SP3 /O2 cross-jumping: which copy of a duplicated tail survives (docs/compiler/CROSS_JUMP.md).

Compiles tests/fixtures/vc6_cross_jump.cpp with the build's profile and reads each probe's
layout: which arm keeps the duplicated call, and where a loop's failed test jumps.
"""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from mcm2tool.coff import CoffObject

ROOT = Path(__file__).resolve().parents[1]
FIXTURE = ROOT / 'tests/fixtures/vc6_cross_jump.cpp'


def disassemble(obj, name):
    """The function's instructions as (offset, mnemonic, operands, called symbol or None)."""
    import capstone
    symbol = next(s for s in obj.symbols if s.storage_class == 2 and s.section_number > 0
                  and s.name.startswith('?' + name + '@'))
    raw, _, relocs = obj.symbol_extent(symbol)
    targets = {r.virtual_address - symbol.value: obj.symbol_by_index[r.symbol_index].name for r in relocs}
    decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    out = []
    for insn in decoder.disasm(raw, 0):
        called = next((v for k, v in targets.items() if insn.address <= k < insn.address + insn.size), None)
        out.append((insn.address, insn.mnemonic, insn.op_str, called))
    return out


def owners(code, callee):
    """For each call to `callee`, the arm marker k of the h(k) call that falls into it.

    Walks back from the call through code that falls through (stopping at a jmp or ret) to the
    nearest h call, whose argument is `push k`, or `push eax` after `cmp eax, k`.
    """
    found = []
    for i, (_, mnemonic, _, called) in enumerate(code):
        if mnemonic != 'call' or not (called or '').startswith('?' + callee + '@'):
            continue
        k = None
        for j in range(i - 1, -1, -1):
            _, m, ops, c = code[j]
            if m in ('jmp', 'ret'):
                break
            if m == 'call' and (c or '').startswith('?h@'):
                push = code[j - 1]
                if push[2] == 'eax':
                    k = next(int(o.split(',')[1], 0) for _, mm, o, _ in reversed(code[:j - 1])
                             if mm == 'cmp' and o.startswith('eax,'))
                else:
                    k = int(push[2], 0)
                break
        found.append(k)
    return found


def minus_one_branches(code):
    """Conditional jumps to a straight-line block that returns -1: (jump offset, target offset)."""
    starts = {address: i for i, (address, _, _, _) in enumerate(code)}
    out = []
    for address, mnemonic, ops, _ in code:
        if not mnemonic.startswith('j') or mnemonic == 'jmp':
            continue
        target = int(ops, 0)
        block = []
        for _, m, o, _ in code[starts[target]:]:
            block.append((m, o))
            if m == 'ret' or m.startswith('j'):
                break
        if ('or', 'eax, 0xffffffff') in block:
            out.append((address, target))
    return out


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT'), 'requires native VC6')
class Vc6CrossJumpTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory(prefix='mcm2-cross-jump-')
        obj = Path(cls.tmp.name) / 'vc6_cross_jump.obj'
        result = subprocess.run([sys.executable, str(ROOT / 'tools/compile.py'), str(FIXTURE), '-o', str(obj),
                                 '--vc6-root', os.environ['VC6_ROOT'], '--profile', 'vc6_o2_mt'],
                                cwd=ROOT, capture_output=True, text=True, encoding='latin-1',
                                env={**os.environ, 'PYTHONPATH': str(ROOT)})
        if result.returncode:
            raise AssertionError(result.stdout + result.stderr)
        cls.obj = CoffObject(obj)

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def owners(self, name, callee):
        return owners(disassemble(self.obj, name), callee)

    def test_early_returns_with_the_final_value_keep_every_copy(self):
        self.assertEqual(self.owners('SameValueReturns', 'g'), [1, 2, 3])

    def test_early_returns_with_another_value_join_the_last_copy(self):
        self.assertEqual(self.owners('OtherValueReturns', 'g'), [2])

    def test_if_else_chain_joins_the_last_arm_only(self):
        self.assertEqual(self.owners('AllArmsAlike', 'g'), [3])
        self.assertEqual(self.owners('LastArmDiffers', 'g'), [1, 2])

    def test_conditional_goto_chain_keeps_the_first_copy_at_a_block_with_code(self):
        self.assertEqual(self.owners('ChainMeetsCode', 'u'), [1])
        self.assertEqual(self.owners('ChainNoJump', 'u'), [1])

    def test_conditional_goto_chain_keeps_the_last_copy_at_a_jump(self):
        self.assertEqual(self.owners('ChainMeetsJump', 'u'), [3])

    def test_conditional_return_chain_keeps_the_last_copy(self):
        self.assertEqual(self.owners('ChainReturns', 'u'), [3])

    def test_loop_exit_joins_the_return_written_last(self):
        # Same layout in both: the o == 2 block's `return -1` comes first, the loop and its
        # block's `return -1` after it. The loop's failed test goes to the copy written last.
        skip_first = disassemble(self.obj, 'LoopExitSkipFirst')
        end_first = disassemble(self.obj, 'LoopExitEndFirst')
        self.assertEqual([m for _, m, _, _ in skip_first], [m for _, m, _, _ in end_first])
        loop_skip = minus_one_branches(skip_first)
        loop_end = minus_one_branches(end_first)
        self.assertEqual(len(loop_skip), 1)
        self.assertEqual(len(loop_end), 1)
        self.assertLess(loop_skip[0][1], loop_skip[0][0])     # back to the end block's copy
        self.assertGreater(loop_end[0][1], loop_end[0][0])    # on to the skip block's copy


if __name__ == '__main__':
    unittest.main()
