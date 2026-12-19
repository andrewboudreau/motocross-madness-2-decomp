#!/usr/bin/env python3
"""List the retail virtual calls through one vtable slot, with the function each sits in.

A virtual call through slot N compiles to `call [reg + 4*N]` (or `call [reg]` for slot
0), the register holding the object's vptr. The tool sweeps retail `.text` for those
calls and names the function around each from the `*.bindings.json` files under `src/`
(the nearest bound retail VA at or below the call, marked `?` when an unbound function
may lie between). A call through the slot offset is not proof that it names this class's
slot: any class with a slot at that offset matches. Read the call sites before naming.

Usage:
  PYTHONPATH=. python tools/slot_callers.py 78 79 [--exe work/game/mcm2.exe] [--context 6]
"""
from __future__ import annotations

import argparse
import bisect
import json
import os
import sys
from pathlib import Path

import capstone
from capstone import x86

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from mcm2tool.pe import PEImage  # noqa: E402

ROOT = Path(__file__).resolve().parents[1]


def bound_functions(root: Path) -> list[tuple[int, str]]:
    """(retail VA, symbol) from every src/**/*.bindings.json, by VA; data and handlers left out."""
    out: dict[int, str] = {}
    for path in sorted((root / 'src').rglob('*.bindings.json')):
        for symbol, va in json.loads(path.read_text(encoding='utf-8')).items():
            if not isinstance(va, str) or '$' in symbol or not symbol.startswith('?'):
                continue
            out.setdefault(int(va, 16), symbol)
    return sorted(out.items())


def slot_calls(code: bytes, base: int, offsets: set[int]):
    """(VA, slot offset, instruction text) of each `call [reg + offset]` in `code`; the sweep
    restarts after any byte it cannot decode."""
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.detail = True
    at = 0
    while at < len(code):
        decoded = False
        for insn in md.disasm(code[at:], base + at):
            decoded = True
            at = insn.address - base + insn.size
            if insn.id != x86.X86_INS_CALL or len(insn.operands) != 1:
                continue
            op = insn.operands[0]
            if op.type != x86.X86_OP_MEM or op.mem.base == 0 or op.mem.index != 0:
                continue
            if op.mem.disp in offsets and op.mem.base not in (x86.X86_REG_ESP, x86.X86_REG_EBP):
                yield insn.address, op.mem.disp, f'{insn.mnemonic} {insn.op_str}'
        if not decoded:
            at += 1


def containing(functions: list[tuple[int, str]], va: int) -> str:
    vas = [f[0] for f in functions]
    i = bisect.bisect_right(vas, va) - 1
    if i < 0:
        return '?'
    start, symbol = functions[i]
    return f'{symbol} (0x{start:08x}+0x{va - start:x})'


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('slots', type=int, nargs='+', help='vtable slot indices')
    ap.add_argument('--exe', type=Path, default=Path(os.environ.get('MCM2_EXE', ROOT / 'work/game/mcm2.exe')))
    args = ap.parse_args(argv)
    pe = PEImage(args.exe)
    text = next(s for s in pe.sections if s.name.rstrip('\0') == '.text')
    base = pe.image_base + text.virtual_address
    code = pe.bytes_at_va(base, text.virtual_size)
    offsets = {4 * s for s in args.slots}
    functions = bound_functions(ROOT)
    count = 0
    for va, disp, text_ in slot_calls(code, base, offsets):
        count += 1
        print(f'slot {disp // 4:3d}  0x{va:08x}  {text_:28s}  {containing(functions, va)}')
    print(f'{count} calls', file=sys.stderr)
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
