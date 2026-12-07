"""Rank the nonexact functions of the function registry by how much code really differs.

usage:
  PYTHONPATH=. python tools/rank_near_misses.py --vc6-root DIR [--exe mcm2.exe]
         [--jobs 8] [--json OUT] [--md OUT] [--lane LANE] [--va 0xVA ...]
         [--registry config/functions.json]

The registry's score (the strict linked census, tools/linked_accuracy.py) is a
similarity ratio, and its first divergence names only the first difference.
This tool recompiles each row's candidate(s) with the calibrated profile
(vc6_o2_mt) and counts the differing instructions of an aligned diff instead:

- Rows are the registry's nonexact rows (config/functions.json, the rows with
  measured fields; tools/function_registry.py). A row's
  candidates are every `.cpp` whose `*.bindings.json` binds a symbol to the VA,
  plus every `targets.json` entry (under src/ and samples/) with that
  `target_va` and a `source`. A `.cpp` with only a `// 0xVA` marker line is
  compared through the object's closest function of similar size (reported
  with `by_marker`). When several candidates exist, the one with the fewest
  differing instructions is reported.
- The retail extent is the census's (the registry's measured size) and the
  retail body is the census's (tools/linked_accuracy.py's body(): cut at its
  first table, trailing padding stripped). A row without one takes the
  targets.json entry's extent, else analysis/function_manifest.json's, else
  it runs to the next known function start (any bound or targeted VA), cut at
  a jump table the function indexes and stripped of trailing nop/int3 padding.
- Relocated fields are masked on both sides (the candidate's relocation bytes
  are replaced by a sentinel address; any 6+ hex-digit value is an address),
  direct call and jump targets are masked, indirect calls keep their slot.
  A candidate's own jump table (located through the relocation inside its
  `jmp [reg*4 + table]`) is cut off before disassembly.

Per row the report gives the differing instructions and hunks of the aligned
diff (frame displacements and registers kept), the same count with frame
displacements masked, with registers masked, and with both, the mnemonic-only
count, candidate and retail sizes, instruction counts and frame sizes (compare()),
and the kind, calls and misreads of shape() below, as the strict census takes
them: the candidate's direct calls name symbols, which its bindings (or a
targets.json `candidate_symbol_contains`) map to retail VAs, and its own jump
tables give its case labels. A row's kind is so the registry's measured kind
unless the candidate's code is not what the census measured (a source changed
since, or another candidate than the build links); the Markdown then names the
census's kind beside it.

Frame displacements are those off esp, and off ebp only in a body that sets up
an ebp frame (`mov ebp, esp` in its prologue): elsewhere VC6 allocates ebp as
one more register, and `[ebp + 4]` is a field of what it points at.

`shape()` is the same comparison as the strict linked census measures it for
every nonexact body (tools/linked_accuracy.py, the registry's measured
`shape`): trailing filler left out, the call targets checked, and two further
kinds: scheduling, for a body whose basic blocks hold retail's instructions in
another order, the x87 ones in retail's order, and spill, for a body whose
blocks hold retail's instructions but for the moves, saves and reload jumps of
another register allocation. misreads() then follows the values through
registers and frame slots, so that two operands exchanged, which the masks
equate, are structural too. Its kinds but structural are the R diagnosis
(tools/function_registry.py).

A row's TU is its registry unit and its score the strict census score. Its
lane is the registry's lane of that unit (`lanes`, render, shell, rider or
body, imported from the directories the near-miss index's TUs named per the
session 14 brief, work/assignments/S14.md; `?` for a unit without one);
--lane filters on it.
"""
from __future__ import annotations

import argparse
import difflib
import functools
import json
import os
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
REGISTRY = 'config/functions.json'
REG = re.compile(r'\b(e?[abcd]x|[abcd][lh]|e?si|e?di|e?bp|sil|dil)\b')
FRAME = re.compile(r'\b(esp|ebp) ([+-]) (0x[0-9a-f]+|\d+)')
ESP_FRAME = re.compile(r'\b(esp) ([+-]) (0x[0-9a-f]+|\d+)')     # a body without an ebp frame
BARE_ESP = re.compile(r'\[esp\]')                                # the slot at displacement 0
ADDR = re.compile(r'\b0x[0-9a-f]{6,}\b')
SENTINEL = 0x00600000
ABSOLUTE_EXTERNALS = {'__except_list'}   # undefined in the object, linked as absolute 0
JUMP_TABLE = re.compile(r'\[e[a-z]{2}\*4 \+ (0x[0-9a-f]+)\]')
MARKER = re.compile(r'^// 0x([0-9a-fA-F]{8})\s*$', re.M)   # a `// 0xVA` line above a definition

RIDER_PHYSICS = {'bikeai', 'krustybike', 'tire', 'motion', 'contact', 'constraint', 'effects', 'suspension'}
RENDER = {'render', 'camera', 'ecosystem'}
SHELL = {'race', 'ui', 'track', 'game', 'net', 'io', 'inputdevice', 'audio', 'control', 'gameui'}


def add_registry_option(ap: argparse.ArgumentParser) -> None:
    ap.add_argument('--registry', default=REGISTRY,
                    help='the function registry whose nonexact rows are ranked (default %(default)s)')
    ap.add_argument('--index', dest='registry', help=argparse.SUPPRESS)    # the option's former name


def registry_rows(path: str | Path = REGISTRY, root: Path = ROOT) -> list[dict]:
    """One row per nonexact row of the function registry, by VA: tu (the unit), va, score (the
    strict census score), lane (`?` when the registry gives the unit none), size (the census's
    retail extent) and census_kind (the kind of its measured shape)."""
    from tools.function_registry import RegistryError, near_miss_rows
    path = Path(path)
    if path.suffix.lower() == '.md':
        raise SystemExit(f'{path}: rows come from the function registry ({REGISTRY}), not a Markdown table '
                         '(docs/TOOLCHAIN.md, "Function registry")')
    try:
        rows = near_miss_rows(root, path if path.is_absolute() else root / path)
    except RegistryError as exc:
        raise SystemExit(f'error: {exc}') from None
    return [dict(tu=r['unit'] or '?', va=r['va'], score='%.3f' % r['score'], lane=r['lane'] or '?', size=r['size'],
                 census_kind=(r['shape'] or {}).get('kind')) for r in rows]


def lane_for(tu: str) -> str:
    """The lane of a TU named as the near-miss index named them (a directory and a stem, such
    as render/ResourceManager); tools/function_registry.py --import-legacy records it per unit."""
    parts = tu.replace('\\', '/').split('/')
    top = parts[0]
    if top in RENDER:
        return 'render'
    if top in SHELL:
        return 'shell'
    if top == 'krusty2':
        rider = parts[-1] == 'Bike' or (len(parts) > 2 and parts[1] in ('tire', 'suspension'))
        return 'rider' if rider else 'body'
    if top == 'physics':
        return 'rider' if len(parts) > 1 and parts[1] in RIDER_PHYSICS else 'body'
    return '?'


def ebp_frame(insns) -> bool:
    """Whether a body sets up an ebp frame (`mov ebp, esp` in its prologue): only there is
    `[ebp - N]` a frame slot. Elsewhere VC6 /O2 allocates ebp as one more register, and
    `[ebp + 4]` is a field of what it points at."""
    return any(x.mnemonic == 'mov' and x.op_str == 'ebp, esp' for x in insns[:8])


def norm(insns, mask_frame: bool = False, mask_reg: bool = False, mnemonic_only: bool = False) -> list[str]:
    """Each instruction's text with direct call and jump targets and absolute addresses masked;
    `mask_frame` also masks frame displacements (esp's, and ebp's in a body with an ebp frame, as
    `S`), `mask_reg` general register names (as `R`)."""
    frame = (FRAME if ebp_frame(insns) else ESP_FRAME) if mask_frame and not mnemonic_only else None
    out = []
    for x in insns:
        if mnemonic_only:
            out.append(x.mnemonic)
            continue
        op = x.op_str
        if (x.mnemonic.startswith('j') or x.mnemonic.startswith('loop') or x.mnemonic == 'call') \
                and re.match(r'^0x[0-9a-f]+$', op):
            op = 'X'
        op = ADDR.sub('G', op)
        if frame is not None:
            op = BARE_ESP.sub('[esp + S]', frame.sub(lambda m: m.group(1) + ' + S', op))
        if mask_reg:
            op = REG.sub('R', op)
        out.append(x.mnemonic + ' ' + op)
    return out


def diff_counts(a: list[str], b: list[str]) -> tuple[int, int]:
    """(differing instructions, hunks) of an aligned diff; a replace of m by n counts max(m, n)."""
    if a == b:
        return 0, 0
    sm = difflib.SequenceMatcher(None, a, b, autojunk=False)
    diffs = hunks = 0
    for tag, i1, i2, j1, j2 in sm.get_opcodes():
        if tag != 'equal':
            hunks += 1
            diffs += max(i2 - i1, j2 - j1)
    return diffs, hunks


def frame_size(insns) -> int:
    """The prologue's `sub esp, N` (`push ecx` alone counts 4); 0 when there is none."""
    for k, x in enumerate(insns[:24]):
        if x.mnemonic == 'sub' and x.op_str.startswith('esp, '):
            return int(x.op_str[5:], 0)
        if x.mnemonic in ('ret', 'call') or x.mnemonic.startswith('j'):
            break
    if insns and insns[0].mnemonic == 'push' and insns[0].op_str == 'ecx':
        return 4
    return 0


def compare(cand, retail) -> dict:
    full = diff_counts(norm(cand), norm(retail))
    frame = diff_counts(norm(cand, mask_frame=True), norm(retail, mask_frame=True))
    reg = diff_counts(norm(cand, mask_reg=True), norm(retail, mask_reg=True))
    both = diff_counts(norm(cand, True, True), norm(retail, True, True))
    mnem = diff_counts(norm(cand, mnemonic_only=True), norm(retail, mnemonic_only=True))
    if full[0] == 0:
        kind = 'identical'
    elif frame[0] == 0:
        kind = 'frame-only'
    elif reg[0] == 0:
        kind = 'reg-only'
    elif both[0] == 0:
        kind = 'frame+reg'
    else:
        kind = 'structural'
    return dict(diffs=full[0], hunks=full[1], diffs_frame_masked=frame[0], diffs_reg_masked=reg[0],
                diffs_frame_reg_masked=both[0], mnemonic_diffs=mnem[0], kind=kind,
                cand_insns=len(cand), retail_insns=len(retail),
                cand_frame=frame_size(cand), retail_frame=frame_size(retail))


SHAPE_KINDS = ('identical', 'frame-only', 'reg-only', 'frame+reg', 'scheduling', 'spill', 'structural')
R_KINDS = SHAPE_KINDS[:-1]      # registers, frame slots, scheduling or spills only (docs/ROADMAP.md, "Accepted near miss")
BLOCK_END = re.compile(r'^(?:j|loop|ret|iret)')
JUMP = re.compile(r'^(?:j|loop)')
HEX = re.compile(r'^0x[0-9a-f]+$')
FILLER = re.compile(r'^(?:lea (e[a-z]{2}), \[\1\]|mov (e[a-z]{2}), \2)$')


def is_filler(x) -> bool:
    """A no-op that pads code: nop, int3, or `lea ecx, [ecx]` before a 4-byte aligned jump table."""
    return x.mnemonic in ('nop', 'int3') or bool(FILLER.match(f'{x.mnemonic} {x.op_str}'))


def trim_filler(insns) -> list:
    """`insns` without trailing filler. A body cut where its jump table starts keeps the table's
    alignment filler, which the other side's extent may leave out."""
    end = len(insns)
    while end and is_filler(insns[end - 1]):
        end -= 1
    return list(insns[:end])


def jump_target(x) -> int | None:
    """Where a direct jump goes; None for any other instruction."""
    return int(x.op_str, 16) if JUMP.match(x.mnemonic) and HEX.match(x.op_str) else None


def block_starts(insns, tables: dict[int, list[int]] | None = None) -> list[int]:
    """The indices where basic blocks start: the entry, every jump target (case labels from
    `tables` included) and every instruction after a jump or return."""
    targets = {jump_target(x) for x in insns}.union(*(tables or {}).values())
    return [k for k, x in enumerate(insns)
            if k == 0 or x.address in targets or BLOCK_END.match(insns[k - 1].mnemonic)]


def blocks(insns, tables: dict[int, list[int]] | None = None) -> list[tuple] | None:
    """The basic blocks of a body in layout order, registers and frame displacements masked: per
    block, whether a jump of the body enters it, its instructions sorted, its x87 instructions in
    order (the stack makes their order the data flow: `fld a; fld b; fsubp` is not
    `fld b; fld a; fsubp`), and the jump or return that ends it, a jump naming its targets by the
    target blocks' numbers. `tables` gives the case labels of each jump through a table, by the
    jump's address, in table order (tools/linked_accuracy.py reads them from the image). None for a
    body that jumps through a register or a table `tables` does not give: its targets are not in
    the instructions."""
    tables = tables or {}
    if any(x.mnemonic == 'jmp' and not HEX.match(x.op_str) and x.address not in tables for x in insns):
        return None
    texts = norm(insns, mask_frame=True, mask_reg=True)
    targets = {jump_target(x) for x in insns}.union(*tables.values())
    starts = block_starts(insns, tables)
    number = {insns[k].address: n for n, k in enumerate(starts)}
    out = []
    for k, end in zip(starts, starts[1:] + [len(insns)]):
        last, leave = insns[end - 1], None
        if BLOCK_END.match(last.mnemonic):
            target = jump_target(last)
            if last.address in tables:
                leave = f'jmp table {[number.get(t) for t in tables[last.address]]}'
            elif target in number:
                leave = f'{last.mnemonic} block {number[target]}'
            else:
                leave = texts[end - 1]
            end -= 1
        x87 = tuple(texts[i] for i in range(k, end) if insns[i].mnemonic.startswith('f'))
        out.append((insns[k].address in targets, tuple(sorted(texts[k:end])), x87, leave))
    return out


# What an instruction reads, for misreads(): the masks equate any two registers and any two frame
# slots, so `fld [esp + 0x20]; fmul [esp + 0x34]` and `fld [esp + 0x34]; fmul [esp + 0x20]` mask
# alike. A renaming keeps every operand reading the value its counterpart reads; an exchange does not.
REG_FAMILY = {r: r for r in ('eax', 'ecx', 'edx', 'ebx', 'esp', 'ebp', 'esi', 'edi')}
REG_FAMILY.update(al='eax', ah='eax', ax='eax', cl='ecx', ch='ecx', cx='ecx', dl='edx', dh='edx', dx='edx',
                  bl='ebx', bh='ebx', bx='ebx', sp='esp', bp='ebp', si='esi', di='edi')
SAVED = frozenset(('ebx', 'esi', 'edi', 'ebp'))        # callee-saved: their entry values are only kept
MEMORY = re.compile(r'^(?:(\w+) ptr )?(?:[a-z]s:)?\[([^\]]*)\]$')
WRITES = frozenset(('mov', 'movzx', 'movsx', 'lea', 'pop', 'fst', 'fstp', 'fist', 'fistp', 'fbstp',
                    'fnstsw', 'fstsw', 'fnstcw', 'fstcw'))            # write their first operand only
UPDATES = frozenset(('add', 'adc', 'sub', 'sbb', 'and', 'or', 'xor', 'shl', 'sal', 'shr', 'sar', 'rol',
                     'ror', 'rcl', 'rcr', 'inc', 'dec', 'neg', 'not', 'imul', 'bswap', 'shld', 'shrd'))
COMMUTATIVE = frozenset(('add', 'adc', 'and', 'or', 'xor', 'imul', 'test'))
QUIET = frozenset(('nop', 'int3', 'cld', 'std', 'wait', 'fwait', 'ret', 'iret'))
STRING = re.compile(r'(?:^|\s)(movs|stos|lods|scas|cmps)[bwd]?$')


def _operand(text: str):
    """('reg', family, name), ('mem', width, [(register family, scale)], displacement), ('imm',
    value) for an immediate or a direct target, or None for an x87 register."""
    text = text.strip()
    if text in REG_FAMILY:
        return ('reg', REG_FAMILY[text], text)
    if re.fullmatch(r'-?(?:0x[0-9a-f]+|\d+)', text):
        return ('imm', int(text, 0))
    m = MEMORY.match(text)
    if not m:
        return None
    terms, disp, sign = [], 0, 1
    for n, part in enumerate(re.split(r'\s*([+-])\s*', m.group(2).strip())):
        if n % 2:
            sign = 1 if part == '+' else -1
        elif '*' in part:
            reg, scale = part.split('*')
            terms.append((REG_FAMILY.get(reg, reg), int(scale)))
        elif part in REG_FAMILY:
            terms.append((REG_FAMILY[part], 1))
        elif part:
            disp += sign * int(part, 0)
    return ('mem', m.group(1) or 'dword', terms, disp)


def _dword(op) -> bool:
    """A whole 32-bit register or a dword in memory: what a copy moves whole."""
    return op is not None and (op[0] == 'reg' and op[1] == op[2] or op[0] == 'mem' and op[1] == 'dword')


def _stack_bytes(x) -> int:
    if x.mnemonic == 'push':
        return 4
    if x.mnemonic == 'pop':
        return -4
    if x.mnemonic in ('sub', 'add') and re.fullmatch(r'esp, (0x[0-9a-f]+|\d+)', x.op_str):
        n = int(x.op_str[5:], 0)
        return n if x.mnemonic == 'sub' else -n
    return 0


def _depths(insns, tables: dict) -> list[int]:
    """The bytes pushed since entry before each instruction, through the blocks' jumps. A call
    counts as balanced: a callee that pops its arguments leaves the count high by them, alike on
    both sides of a body that calls what retail calls."""
    starts = block_starts(insns, tables)
    spans = list(zip(starts, starts[1:] + [len(insns)]))
    number = {insns[k].address: n for n, (k, _) in enumerate(spans)}
    entry, ends = {0: 0}, {}
    out = [0] * len(insns)
    todo = [0] if insns else []
    while todo or len(entry) < len(spans):
        if not todo:        # a block no jump of the body reaches: the depth the block before it left
            n = next(n for n in range(len(spans)) if n not in entry)
            entry[n] = ends.get(n - 1, 0)
            todo.append(n)
        n = todo.pop()
        k, end = spans[n]
        d = entry[n]
        for i in range(k, end):
            out[i] = d
            d += _stack_bytes(insns[i])
        ends[n] = d
        last = insns[end - 1]
        after = [number[t] for t in [jump_target(last)] + list(tables.get(last.address, ())) if t in number]
        if last.mnemonic not in ('jmp', 'ret', 'iret') and n + 1 < len(spans):
            after.append(n + 1)
        for s in after:
            if s not in entry:
                entry[s] = d
                todo.append(s)
    return out


class _Flow:
    """What the registers and frame slots of a body hold at one point: a value set per location
    (('i', k) what instruction k computed, ('k', c) the constant c, ('e', register) a register's
    entry value, ('a', slot) an argument slot's), None where it is not known, the frame slot whose
    address a register holds, and the constant a register holds. Copies (mov, push, pop, xchg)
    move values; any other write makes one."""

    def __init__(self, regs=None, slots=None, clobbered=False, held=None, consts=None):
        self.regs = dict(regs or {})
        self.slots = dict(slots or {})
        self.clobbered = clobbered      # a call or an indexed store may have written any slot
        self.held = dict(held or {})
        self.consts = dict(consts or {})

    def copy(self) -> '_Flow':
        return _Flow(self.regs, self.slots, self.clobbered, self.held, self.consts)

    def reg(self, r):
        if r == 'esp':
            return None
        if r in self.regs:
            return self.regs[r]
        return None if r in SAVED else frozenset({('e', r)})

    def slot(self, s):
        if s in self.slots:
            return self.slots[s]
        if self.clobbered or s[1] <= 0:
            return None
        return frozenset({('a', s)})

    def join(self, other: '_Flow') -> '_Flow':
        def union(a, b):
            return None if a is None or b is None else a | b
        out = _Flow(clobbered=self.clobbered or other.clobbered)
        for r in set(self.regs) | set(other.regs):
            out.regs[r] = union(self.reg(r), other.reg(r))
        for s in set(self.slots) | set(other.slots):
            out.slots[s] = union(self.slot(s), other.slot(s))
        out.held = {r: s for r, s in self.held.items() if other.held.get(r) == s}
        out.consts = {r: c for r, c in self.consts.items() if other.consts.get(r) == c}
        return out

    def same(self, other: '_Flow') -> bool:
        return (self.regs, self.slots, self.clobbered, self.held, self.consts) == \
            (other.regs, other.slots, other.clobbered, other.held, other.consts)


NEW = 'new'     # what read() returns for an operand a copy cannot move: an immediate, outside memory


def _constant(value: int):
    """The value set of a constant: the same whichever instruction wrote it (`xor eax, eax` and
    `mov ecx, 0` both hold ('k', 0)), so two zeroing instructions in another order are no exchange.
    NEW for what norm() masks as an address (6 hex digits or more): the two images place their
    globals apart, so such a value is the instruction's, matched through its counterpart."""
    value &= 0xffffffff
    return NEW if value >= 0x100000 else frozenset({('k', value)})


def _step(flow: _Flow, m: str, ops: list, k: int, depth: int, frame: bool) -> list:
    """Apply instruction k (mnemonic `m`, operands `ops`, `depth` bytes pushed before it) to
    `flow`; return what its operands read, as groups (tag, values): R a register, A the unscaled
    address registers of a memory operand (in any order), X its scaled index registers, M the
    frame slots it reads, C the two registers of a commutative operation (in any order)."""
    groups: list = []
    made = frozenset({('i', k)})

    def cells(op):
        """The frame slots a memory operand covers; None outside the known frame."""
        _, width, terms, disp = op
        if len(terms) != 1 or terms[0][1] != 1:
            return None
        r = terms[0][0]
        if r == 'esp':
            base, start = 's', disp - depth
        elif r == 'ebp' and frame:
            base, start = 'b', disp
        elif r in flow.held:
            base, start = flow.held[r][0], flow.held[r][1] + disp
        else:
            return None
        start -= start % 4
        return [(base, start + 4 * n) for n in range({'qword': 2, 'tbyte': 3}.get(width, 1))]

    def address(op):
        terms = op[2]
        groups.append(('A', [flow.reg(r) for r, s in terms
                             if s == 1 and r != 'esp' and not (r == 'ebp' and frame)]))
        if any(s != 1 for _, s in terms):
            groups.append(('X', [(s, flow.reg(r)) for r, s in terms if s != 1]))

    def read(op):
        """Record what an operand reads; return its value, or NEW for an immediate or memory
        outside the frame."""
        if op is None or op[0] == 'imm':
            return NEW
        if op[0] == 'reg':
            groups.append(('R', [flow.reg(op[1])]))
            return flow.reg(op[1])
        address(op)
        c = cells(op)
        if c is None:
            return NEW
        values = [flow.slot(s) for s in c]
        groups.append(('M', values))
        return values[0] if len(values) == 1 else NEW

    def put(op, value):
        """Write a value set (None: unknown; NEW: what this instruction makes) to an operand."""
        value = made if value is NEW else value
        if op is None:
            return
        if op[0] == 'reg':
            flow.regs[op[1]] = value
            flow.held.pop(op[1], None)
            flow.consts.pop(op[1], None)
            return
        c = cells(op)
        if c is not None:
            for s in c:
                flow.slots[s] = value if len(c) == 1 else made
        elif any(r == 'esp' or (r == 'ebp' and frame) or r in flow.held for r, _ in op[2]):
            flow.slots.clear()              # an indexed store into the frame: any slot
            flow.clobbered = True

    def clobber():
        flow.slots.clear()
        flow.clobbered = True

    first = ops[0] if ops else None
    two_regs = len(ops) == 2 and all(o is not None and o[0] == 'reg' for o in ops)
    string = STRING.search(m)
    if m == 'imul' and len(ops) == 1 or m in ('mul', 'div', 'idiv'):
        read(first)
        groups.append(('R', [flow.reg('eax')]))
        if m in ('div', 'idiv'):
            groups.append(('R', [flow.reg('edx')]))
        put(('reg', 'eax', 'eax'), NEW)
        put(('reg', 'edx', 'edx'), NEW)
    elif m == 'imul' and len(ops) == 3:
        read(ops[1])
        put(first, NEW)
    elif m == 'lea':
        address(ops[1])
        terms, disp = ops[1][2], ops[1][3]
        held = None
        if len(terms) == 1 and terms[0][1] == 1:
            r = terms[0][0]
            if r == 'esp':
                held = ('s', disp - depth)
            elif r == 'ebp' and frame:
                held = ('b', disp)
            elif r in flow.held:
                held = (flow.held[r][0], flow.held[r][1] + disp)
        put(first, NEW)
        if held is not None:
            flow.held[first[1]] = held
    elif m == 'mov' and len(ops) == 2 and first is not None and first[0] == 'reg' and ops[1] is not None \
            and ops[1][0] == 'imm':
        put(first, _constant(ops[1][1]) if _dword(first) else NEW)
        if _dword(first):
            flow.consts[first[1]] = ops[1][1]
    elif m == 'mov' and len(ops) == 2 and _dword(first) and first[0] == 'mem' and ops[1] is not None \
            and ops[1][0] == 'imm':
        address(first)
        put(first, _constant(ops[1][1]))
    elif m == 'mov' and len(ops) == 2 and _dword(first) and _dword(ops[1]):
        held = flow.held.get(ops[1][1]) if ops[1][0] == 'reg' else None
        const = flow.consts.get(ops[1][1]) if ops[1][0] == 'reg' else None
        local = all(op[0] == 'reg' or cells(op) is not None for op in ops)
        value = read(ops[1])                # a copy: the value moves
        if first[0] == 'mem':
            address(first)
        if local:                           # between registers and frame slots: compared where it is used
            groups[:] = [g for g in groups if g[0] not in ('R', 'M')]
        put(first, value)
        if held is not None and first[0] == 'reg':
            flow.held[first[1]] = held
        if const is not None and first[0] == 'reg':
            flow.consts[first[1]] = const
    elif m == 'push':
        value = read(first) if _dword(first) else NEW
        if first is not None and not _dword(first):
            read(first)
        if first is not None and first[0] == 'imm':
            value = _constant(first[1])
        flow.slots[('s', -depth - 4)] = made if value is NEW else value
    elif m == 'pop':
        value = flow.slot(('s', -depth))    # a copy, as a register-to-register mov
        if first is not None and first[0] == 'mem':
            address(first)
        put(first, value)
    elif m in WRITES or m.startswith('set'):
        for op in ops[1:]:
            read(op)
        if first is not None and first[0] == 'mem':
            address(first)
        put(first, NEW)
    elif m in UPDATES:
        if two_regs and first == ops[1] and m in ('xor', 'sub', 'sbb'):
            # a zero (sbb: a flag) whatever it held
            put(first, _constant(0) if m != 'sbb' and _dword(first) else NEW)
            if m != 'sbb':
                flow.consts[first[1]] = 0
        else:
            if m in COMMUTATIVE and two_regs:
                groups.append(('C', [flow.reg(first[1]), flow.reg(ops[1][1])]))
            else:
                for op in ops:
                    read(op)
            put(first, NEW)
    elif m in ('cmp', 'test', 'bt'):
        if m == 'test' and two_regs:
            groups.append(('C', [flow.reg(first[1]), flow.reg(ops[1][1])]))
        else:
            for op in ops:
                read(op)
    elif m == 'call':
        for op in ops:
            read(op)
        for r in ('eax', 'ecx', 'edx'):
            put(('reg', r, r), NEW)
        clobber()
    elif m == 'xchg' and two_regs:
        a, b = first[1], ops[1][1]
        va, vb, ha, hb = flow.reg(a), flow.reg(b), flow.held.pop(a, None), flow.held.pop(b, None)
        flow.regs[a], flow.regs[b] = vb, va
        if hb is not None:
            flow.held[a] = hb
        if ha is not None:
            flow.held[b] = ha
    elif m.startswith('j') or m.startswith('loop'):
        for op in ops:
            read(op)
        if m.startswith('loop'):
            groups.append(('R', [flow.reg('ecx')]))
            put(('reg', 'ecx', 'ecx'), NEW)
    elif m == 'leave':
        put(('reg', 'ebp', 'ebp'), None)
    elif m == 'cdq':
        groups.append(('R', [flow.reg('eax')]))
        put(('reg', 'edx', 'edx'), NEW)
    elif m in ('cwde', 'cbw'):
        groups.append(('R', [flow.reg('eax')]))
        put(('reg', 'eax', 'eax'), NEW)
    elif m == 'sahf':
        groups.append(('R', [flow.reg('eax')]))
    elif m == 'lahf':
        put(('reg', 'eax', 'eax'), NEW)
    elif string:
        name = string.group(1)
        rep = m.startswith('rep')
        used = {'movs': ('esi', 'edi'), 'stos': ('eax', 'edi'), 'lods': ('esi',), 'scas': ('eax', 'edi'),
                'cmps': ('esi', 'edi')}[name] + (('ecx',) if rep else ())
        for r in used:
            groups.append(('R', [flow.reg(r)]))
        moved = {}
        if name in ('movs', 'stos'):
            # a dword copy or fill of a known count into the frame: the slots it writes, by element
            dst, src = flow.held.get('edi'), flow.held.get('esi') if name == 'movs' else None
            count = flow.consts.get('ecx') if rep else 1
            if dst is not None and count is not None and m.endswith('d') and 0 <= count <= 1024:
                start = dst[1] - dst[1] % 4
                for t in range(count):
                    cell = (dst[0], start + 4 * t)
                    if name == 'stos':
                        flow.slots[cell] = flow.reg('eax')
                    elif src is not None:
                        flow.slots[cell] = flow.slot((src[0], src[1] - src[1] % 4 + 4 * t))
                    else:
                        flow.slots[cell] = frozenset({('i', k, t)})
                moved['edi'] = (dst[0], dst[1] + 4 * count)
                if src is not None:
                    moved['esi'] = (src[0], src[1] + 4 * count)
            else:
                clobber()
        for r in [r for r in used if r != 'eax'] + (['eax'] if name == 'lods' else []):
            put(('reg', r, r), NEW)
        flow.held.update(moved)
        if rep:
            flow.consts['ecx'] = 0
    elif m.startswith('f') or m in QUIET or m.startswith('ret'):
        for op in ops:                      # x87 loads and arithmetic read their memory operand
            if op is not None and op[0] == 'mem':
                read(op)
    else:                                   # not modelled: what it names is written, nothing compared
        for op in ops:
            if op is not None and op[0] == 'reg':
                put(op, NEW)
            elif op is not None and op[0] == 'mem':
                clobber()
    return groups


FLAGLESS = frozenset(('mov', 'movzx', 'movsx', 'lea', 'push', 'pop', 'nop'))


def _equal_edge(insns, parsed, k: int, end: int, number: dict):
    """(the block taken when equal, (a, b)) for a block that ends in je or jne after `cmp a, b` of
    two registers neither instruction between writes; None otherwise."""
    last = insns[end - 1]
    if last.mnemonic not in ('je', 'jne'):
        return None
    for i in range(end - 2, k - 1, -1):
        m, ops = parsed[i]
        if m == 'cmp' and len(ops) == 2 and all(o is not None and o[0] == 'reg' for o in ops):
            a, b = ops[0][1], ops[1][1]
            if any(parsed[j][1] and parsed[j][1][0] is not None and parsed[j][1][0][0] == 'reg'
                   and parsed[j][1][0][1] in (a, b) and parsed[j][0] != 'push' for j in range(i + 1, end - 1)):
                return None
            target = number.get(jump_target(last)) if last.mnemonic == 'je' else number.get(insns[end].address) \
                if end < len(insns) else None
            return None if target is None else (target, (a, b))
        if m not in FLAGLESS and not m.startswith('f'):
            return None
    return None


def _reads(insns, tables: dict) -> list[list[tuple]]:
    """Per instruction, what its operands read (_step()'s groups), the values flowing to it along
    the body's jumps from every instruction that may reach it."""
    depth = _depths(insns, tables)
    frame = ebp_frame(insns)
    parsed = [(x.mnemonic, [_operand(t) for t in x.op_str.split(', ')] if x.op_str else []) for x in insns]
    starts = block_starts(insns, tables)
    spans = list(zip(starts, starts[1:] + [len(insns)]))
    number = {insns[k].address: n for n, (k, _) in enumerate(spans)}
    after, equal = [], []
    for n, (k, end) in enumerate(spans):
        last = insns[end - 1]
        nxt = [number[t] for t in [jump_target(last)] + list(tables.get(last.address, ())) if t in number]
        if last.mnemonic not in ('jmp', 'ret', 'iret') and n + 1 < len(spans):
            nxt.append(n + 1)
        after.append(nxt)
        equal.append(_equal_edge(insns, parsed, k, end, number))
    entry = {0: _Flow()} if spans else {}
    changed = True
    while changed:
        changed = False
        for n, (k, end) in enumerate(spans):
            if n not in entry:
                continue
            flow = entry[n].copy()
            for i in range(k, end):
                _step(flow, *parsed[i], i, depth[i], frame)
            for s in after[n]:
                out = flow
                if equal[n] is not None and equal[n][0] == s:
                    out = flow.copy()           # `cmp a, b` then the jump taken when equal: a is b
                    a, b = equal[n][1]
                    va, vb = flow.reg(a), flow.reg(b)
                    # equal to a constant, both are the constant; else either value
                    known = [v for v in (va, vb) if v is not None and len(v) == 1 and next(iter(v))[0] == 'k']
                    out.regs[a] = out.regs[b] = known[0] if known else \
                        None if va is None or vb is None else va | vb
                joined = out if s not in entry else entry[s].join(out)
                if s not in entry or not joined.same(entry[s]):
                    entry[s] = joined.copy()
                    changed = True
    unknown = {r: None for r in ('eax', 'ecx', 'edx', 'ebx', 'esi', 'edi', 'ebp')}
    out: list = [[] for _ in insns]
    for n, (k, end) in enumerate(spans):
        flow = entry[n].copy() if n in entry else _Flow(unknown, clobbered=True)   # no jump reaches it
        for i in range(k, end):
            out[i] = _step(flow, *parsed[i], i, depth[i], frame)
    return out


def _canon(value):
    return None if value is None else tuple(sorted(value))


def _mapped(value, pair):
    """A built value set in retail's instructions; None when one of them has no counterpart."""
    if value is None:
        return None
    out = set()
    for v in value:
        if v[0] == 'i':
            if pair[v[1]] is None:
                return None
            v = ('i', pair[v[1]]) + tuple(v[2:])
        out.add(v)
    return frozenset(out)


def _differing(ours: list, theirs: list, pair: list) -> int:
    """The operand groups of a built instruction that read other values than its retail
    counterpart's, the built values taken to retail's through `pair`. The frame slots of a memory
    operand count only where both sides know them; an unknown value matches any."""
    if sum(t == 'M' for t, _ in ours) != sum(t == 'M' for t, _ in theirs):
        ours, theirs = [g for g in ours if g[0] != 'M'], [g for g in theirs if g[0] != 'M']
    if [t for t, _ in ours] != [t for t, _ in theirs]:
        return 1
    n = 0
    for (tag, a), (_, b) in zip(ours, theirs):
        if tag == 'X':
            a = [(s, _canon(_mapped(v, pair))) for s, v in a]
            b = [(s, _canon(v)) for s, v in b]
            if any(v is None for _, v in a + b):
                continue
        else:
            a = [_canon(_mapped(v, pair)) for v in a]
            b = [_canon(v) for v in b]
            if None in a or None in b:
                continue
            if tag in ('A', 'C'):
                a, b = sorted(a), sorted(b)
        n += a != b
    return n


ESP_OPERAND = re.compile(r'\besp(?: ([+-]) (0x[0-9a-f]+|\d+))?(?=\])')


def _located(insns, tables: dict) -> list[str]:
    """Each instruction with its registers masked and its esp operands as frame slots: the
    displacement less the bytes pushed before it."""
    depth = _depths(insns, tables)
    out = []
    for text, d in zip(norm(insns, mask_reg=True), depth):
        def slot(m):
            disp = 0 if m.group(1) is None else int(m.group(2), 0) * (1 if m.group(1) == '+' else -1)
            return f'esp@{disp - d}'
        out.append(ESP_OPERAND.sub(slot, text))
    return out


def _pairing(built, retail, tables: tuple[dict, dict], reads: tuple[list, list],
             spills: tuple[list, list] | None = None) -> list:
    """Built instruction -> its retail counterpart, block by block: the x87 instructions in order,
    any other one of retail's same masked instructions in the block, the first whose operands read
    the values the built one reads, among those the first with its frame slots too, else
    the first of them. With `spills` (per instruction, whether is_spill() takes it) the other
    instructions are paired first, each with another if one is left, so that what stays unpaired
    is a spill where it can be."""
    btext, rtext = norm(built, mask_frame=True, mask_reg=True), norm(retail, mask_frame=True, mask_reg=True)
    bslot, rslot = _located(built, tables[0]), _located(retail, tables[1])
    bstarts, rstarts = block_starts(built, tables[0]), block_starts(retail, tables[1])
    pair: list = [None] * len(built)
    for (bk, bend), (rk, rend) in zip(zip(bstarts, bstarts[1:] + [len(built)]),
                                      zip(rstarts, rstarts[1:] + [len(retail)])):
        x87 = [i for i in range(bk, bend) if built[i].mnemonic.startswith('f')]
        for i, j in zip(x87, [j for j in range(rk, rend) if retail[j].mnemonic.startswith('f')]):
            pair[i] = j
        free = [j for j in range(rk, rend) if not retail[j].mnemonic.startswith('f')]
        order = range(bk, bend) if spills is None else sorted(range(bk, bend), key=lambda i: spills[0][i])
        for i in order:
            if built[i].mnemonic.startswith('f'):
                continue
            same = [j for j in free if rtext[j] == btext[i]]
            if spills is not None:
                same.sort(key=lambda j: spills[1][j] != spills[0][i])
            if same:
                agree = [j for j in same if not _differing(reads[0][i], reads[1][j], pair)] or same
                j = next((j for j in agree if rslot[j] == bslot[i]), agree[0])
                pair[i] = j
                free.remove(j)
    return pair


def misreads(built, retail, tables: tuple[dict, dict] | None = None) -> int:
    """The operands of a body that read another value than retail's counterparts read, for a body
    whose blocks hold retail's instructions once registers and frame displacements are masked (in
    retail's order or another): 0 when its registers and frame slots are retail's renamed, more
    when two of them are exchanged. Values are followed through registers and frame slots from the
    instruction that wrote them; a call ends what is known of the frame, as any store may write a
    slot whose address escaped."""
    tables = tables or ({}, {})
    reads = (_reads(built, tables[0]), _reads(retail, tables[1]))
    pair = _pairing(built, retail, tables, reads)
    return sum(_differing(reads[0][i], reads[1][j], pair) for i, j in enumerate(pair) if j is not None)


# What another register allocation adds or leaves out (the spill kind): a move of a dword between a
# register and a frame slot or between two registers, a push or pop of a callee-saved register, and
# a jump whose only effect is to skip a reload.
MOVED = frozenset(('eax', 'ecx', 'edx', 'ebx', 'esi', 'edi', 'ebp'))
SLOT = re.compile(r'^dword ptr \[(esp|ebp)(?: [+-] (?:0x[0-9a-f]+|\d+))?\]$')


def is_spill(x, frame: bool) -> bool:
    """A save, restore, spill, reload or register copy: `mov` of a dword between a register and a
    frame slot (ebp's only in a body with an ebp frame, where ebp itself is no register to move)
    or between two registers, or `push`/`pop` of a callee-saved register."""
    def reg(o):
        return o in MOVED and not (frame and o == 'ebp')

    def slot(o):
        m = SLOT.match(o)
        return m is not None and (m.group(1) == 'esp' or frame)
    if x.mnemonic in ('push', 'pop'):
        return x.op_str in SAVED and reg(x.op_str)
    ops = x.op_str.split(', ')
    if x.mnemonic != 'mov' or len(ops) != 2:
        return False
    return reg(ops[0]) and (reg(ops[1]) or slot(ops[1])) or slot(ops[0]) and reg(ops[1])


def reload_skips(insns, frame: bool) -> set[int]:
    """The indices of the unconditional jumps whose only effect is to skip a reload: `jmp L` over
    moves into registers (is_spill()) up to L, as VC6 enters a loop past the reload at its top."""
    at = {x.address: k for k, x in enumerate(insns)}
    out = set()
    for k, x in enumerate(insns):
        j = at.get(jump_target(x)) if x.mnemonic == 'jmp' else None
        if j is not None and j > k + 1 and all(
                is_spill(y, frame) and y.mnemonic == 'mov' and y.op_str.split(', ')[0] in MOVED
                for y in insns[k + 1:j]):
            out.add(k)
    return out


def spill_misreads(built, retail, tables: tuple[dict, dict] | None = None) -> int | None:
    """misreads() of a body whose blocks are retail's but for another register allocation's
    spills: with the jumps that skip a reload left out of both (reload_skips()), the same blocks,
    entered alike and ending in the same jumps, the same x87 instructions in order, and in each
    block retail's other instructions once masked, in retail's order or another, but for moves,
    saves and restores (is_spill()) on either side. None for any other body. The values are
    followed through the spills as through any copy, so an operand that reads another value than
    retail's counterpart still counts."""
    tables = tables or ({}, {})
    frames = ebp_frame(built), ebp_frame(retail)
    skips = reload_skips(built, frames[0]), reload_skips(retail, frames[1])
    built = [x for k, x in enumerate(built) if k not in skips[0]]
    retail = [x for k, x in enumerate(retail) if k not in skips[1]]
    layout = blocks(built, tables[0]), blocks(retail, tables[1])
    if None in layout or len(layout[0]) != len(layout[1]) or any(
            (b[0], b[2], b[3]) != (r[0], r[2], r[3]) for b, r in zip(*layout)):
        return None
    reads = (_reads(built, tables[0]), _reads(retail, tables[1]))
    spills = [is_spill(x, frames[0]) for x in built], [is_spill(x, frames[1]) for x in retail]
    pair = _pairing(built, retail, tables, reads, spills)
    paired = set(pair) - {None}
    if not all(spills[0][i] for i, j in enumerate(pair) if j is None) or \
            not all(spills[1][j] for j in range(len(retail)) if j not in paired):
        return None
    return sum(_differing(reads[0][i], reads[1][j], pair) for i, j in enumerate(pair) if j is not None)


def shape(built, retail, same_calls: bool = True, tables: tuple[dict, dict] | None = None) -> dict:
    """The measurement behind an R diagnosis: compare()'s kind of a body against retail's, with
    trailing filler left out of both, `scheduling` for a body whose basic blocks (blocks(), with
    `tables`, the built and the retail case labels) hold the same instructions as retail's in
    another order, the x87 ones in retail's order, and end in the same jumps to the same blocks,
    `spill` for a body whose blocks are retail's but for the moves, saves and reload jumps of
    another register allocation (spill_misreads()), and `structural` for every other difference. A
    body whose blocks are retail's, spills aside, is still structural when misreads() finds
    operands reading other values than retail's: the masks equate any two registers and any two
    frame slots, so they do not tell a renaming from an exchange. `same_calls` says whether the
    body calls the same functions in the same order (tools/linked_accuracy.py maps the targets);
    without it no body is R-shaped.

    {'kind', 'insns': [built, retail], 'diffs': [as is, frame masked, registers masked, both],
     'calls': same_calls, 'misreads': misreads() for a body whose blocks are retail's, spills
     aside, else None}"""
    built_tables, retail_tables = tables or ({}, {})
    b, r = trim_filler(built), trim_filler(retail)
    diffs = [diff_counts(norm(b, frame, reg), norm(r, frame, reg))[0]
             for frame, reg in ((False, False), (True, False), (False, True), (True, True))]
    kind, misread = 'structural', None
    # norm() masks jump targets, so even a body equal under every mask needs its blocks compared
    layout = blocks(b, built_tables) if same_calls and len(b) == len(r) else None
    if layout is not None and layout == blocks(r, retail_tables):
        misread = 0 if diffs[0] == 0 else misreads(b, r, (built_tables, retail_tables))
        if not misread:
            # compare()'s order, identical first; unequal under every mask: the same blocks reordered
            kind = next((name for name, count in zip(R_KINDS, diffs) if count == 0), 'scheduling')
    elif same_calls:
        misread = spill_misreads(b, r, (built_tables, retail_tables))
        if misread == 0:
            kind = 'spill'
    return {'kind': kind, 'insns': [len(b), len(r)], 'diffs': diffs, 'calls': bool(same_calls),
            'misreads': misread}


def candidates(root: Path) -> tuple[dict, dict]:
    """VA -> [(cpp, symbol, exact_name)] and VA -> retail size from targets.json."""
    by_va: dict[int, list] = {}
    sizes: dict[int, int] = {}
    for b in sorted(list((root / 'src').rglob('*.bindings.json')) + list((root / 'samples').rglob('*.bindings.json'))):
        cpp = b.with_name(b.name[:-len('.bindings.json')] + '.cpp')
        if not cpp.exists():
            continue
        try:
            d = json.loads(b.read_text(encoding='utf-8'))
        except ValueError:
            continue
        if not isinstance(d, dict):
            continue
        for sym, va in d.items():
            if isinstance(va, str) and sym.startswith('?') and '$' not in sym:
                by_va.setdefault(int(va, 16), []).append((cpp, sym, True))
    for t in sorted(list((root / 'src').rglob('targets.json')) + list((root / 'samples').rglob('targets.json'))):
        try:
            d = json.loads(t.read_text(encoding='utf-8'))
        except ValueError:
            continue
        for e in d if isinstance(d, list) else []:
            if not isinstance(e, dict) or 'target_va' not in e:
                continue
            va = int(e['target_va'], 16)
            if e.get('target_size'):
                sizes.setdefault(va, int(e['target_size']))
            if e.get('source') and e.get('candidate_symbol_contains'):
                cpp = t.parent / e['source']
                if cpp.exists():
                    by_va.setdefault(va, []).append((cpp, e['candidate_symbol_contains'], False))
    for cpp in sorted(list((root / 'src').rglob('*.cpp')) + list((root / 'samples').rglob('*.cpp'))):
        try:
            text = cpp.read_text(encoding='latin-1')
        except OSError:
            continue
        for m in MARKER.finditer(text):
            va = int(m.group(1), 16)
            if not any(c[0].resolve() == cpp.resolve() and c[1] for c in by_va.get(va, [])):
                by_va.setdefault(va, []).append((cpp, None, False))
    for va, lst in by_va.items():
        seen, uniq = set(), []
        for c in lst:
            key = (c[0].resolve(), c[1])
            if key not in seen:
                seen.add(key)
                uniq.append(c)
        by_va[va] = uniq
    return by_va, sizes


def retail_extent(pe, va: int, starts: list[int], limit: int = 0x4000) -> int:
    """Bytes from va to the next known start, less jump tables and nop/int3 padding."""
    import bisect
    from tools.frame_layout import disassemble
    k = bisect.bisect_right(starts, va)
    end = starts[k] if k < len(starts) else va + limit
    end = min(end, va + limit)
    insns = disassemble(pe.bytes_at_va(va, end - va), va)
    for x in insns:
        m = JUMP_TABLE.search(x.op_str)
        if x.mnemonic == 'jmp' and m:
            t = int(m.group(1), 16)
            if va < t < end:
                end = t
    insns = [x for x in insns if x.address + x.size <= end]
    data = pe.bytes_at_va(va, end - va)
    for x in insns:                     # a ret padded with nop/int3 to the next 16-byte boundary
        if x.mnemonic not in ('ret', 'jmp'):
            continue
        after = x.address + x.size
        pad = (-after) % 16
        if pad and after + pad <= end and all(b in (0x90, 0xcc) for b in data[after - va:after - va + pad]):
            end = after
            break
    insns = [x for x in insns if x.address + x.size <= end]
    while insns and (insns[-1].mnemonic in ('nop', 'int3') or insns[-1].op_str == 'esi, [esi]' and insns[-1].mnemonic == 'lea'):
        insns.pop()
    return (insns[-1].address + insns[-1].size - va) if insns else end - va


@functools.lru_cache(maxsize=None)
def physics_sources(root: Path) -> frozenset:
    """Sources named by samples/physics targets; run_physics_samples compiles them with src/krusty2."""
    out = set()
    for t in sorted((root / 'samples/physics').rglob('targets.json')):
        try:
            d = json.loads(t.read_text(encoding='utf-8'))
        except ValueError:
            continue
        for e in d if isinstance(d, list) else []:
            if isinstance(e, dict) and e.get('source'):
                out.add((t.parent / e['source']).resolve())
    return frozenset(out)


@functools.lru_cache(maxsize=None)
def game_build_candidates(root: Path) -> frozenset:
    """Sample paths config/game_build.json links into the game (candidate_sources)."""
    try:
        spec = json.loads((root / 'config/game_build.json').read_text(encoding='utf-8'))
    except (OSError, ValueError):
        return frozenset()
    return frozenset(c['path'] for c in spec.get('candidate_sources', []) if c.get('path'))


def compile_one(root: Path, vc6_root: str, cpp: Path, obj: Path) -> str | None:
    cmd = [sys.executable, str(root / 'tools/compile.py'), '--compiler', 'vc6', '--vc6-root', vc6_root,
           '--profile', 'vc6_o2_mt', str(cpp), '-o', str(obj)]
    for f in os.environ.get('MCM2_EXTRA_FLAGS', '').split():
        cmd += ['--extra', f]
    rel = cpp.resolve().relative_to(root).as_posix()
    if 'krusty2' in rel or rel.startswith('samples/physics/') or cpp.resolve() in physics_sources(root):
        cmd += ['--include', str(root / 'src/krusty2')]
    elif rel.startswith(('src/bringup/', 'src/krusty2/')) or rel in game_build_candidates(root):
        # the game build's include path (config/game_build.json)
        cmd += ['--include', str(root / 'src/krusty2')]
    env = dict(os.environ, PYTHONPATH=str(root))
    p = subprocess.run(cmd, capture_output=True, text=True, encoding='latin-1', env=env, cwd=root)
    if p.returncode or not obj.exists():
        lines = [l for l in (p.stdout + p.stderr).splitlines() if 'error' in l.lower()]
        return (lines[0] if lines else 'compile failed')[:200]
    return None


def candidate_insns(obj_path: Path, symbol: str, exact: bool):
    from mcm2tool.coff import CoffObject
    from tools.frame_layout import disassemble
    o = CoffObject(obj_path)
    syms = [s for s in o.symbols if s.section_number > 0 and s.name == symbol]
    if not syms and not exact and symbol:
        syms = [s for s in o.symbols if s.section_number > 0 and symbol in s.name and not s.name.startswith('$')]
    if not syms:
        return None
    return symbol_insns(o, syms[0])


def function_symbols(obj_path: Path) -> list:
    from mcm2tool.coff import CoffObject
    o = CoffObject(obj_path)
    out = []
    for s in o.symbols:
        if s.section_number <= 0 or s.storage_class not in (2, 3) or s.name.startswith('$') or '$' in s.name:
            continue
        if not o.section(s.section_number).characteristics & 0x20:    # code
            continue
        out.append((o, s))
    return out


def _own_tables(o, sym, raw: bytes, rel: list) -> dict[int, int]:
    """The section offsets of a function's own jump tables, by the address of the jump through
    each: where the relocation inside its `jmp [reg*4 + table]` points in the function's section."""
    from tools.frame_layout import disassemble
    base = sym.value
    out = {}
    for x in disassemble(raw, base):
        if x.mnemonic != 'jmp' or '*4' not in x.op_str:
            continue
        for r in rel:
            target = o.symbol_by_index.get(r.symbol_index)
            if target is not None and target.section_number == sym.section_number and \
                    x.address <= r.virtual_address < x.address + x.size:
                at = r.virtual_address - base
                out[x.address] = target.value + int.from_bytes(raw[at:at + 4], 'little')
    return out


def symbol_insns(o, sym):
    from tools.frame_layout import disassemble
    raw, _, rel = o.symbol_extent(sym)
    base = sym.value
    cut = len(raw)
    for off in _own_tables(o, sym, raw, rel).values():     # cut the candidate's own jump tables, as for retail
        if base < off < base + cut:
            cut = off - base
    raw = raw[:cut]
    rel = [r for r in rel if r.virtual_address - base < cut]
    code = bytearray(raw)
    for r in rel:
        off = r.virtual_address - base
        target = o.symbol_by_index.get(r.symbol_index)
        if target is not None and (target.section_number == -1 or target.name in ABSOLUTE_EXTERNALS):
            continue                    # absolute symbols, e.g. fs:[0] through __except_list
        if r.type in (0x0006, 0x0007) and 0 <= off <= len(code) - 4:      # DIR32 / DIR32NB
            code[off:off + 4] = SENTINEL.to_bytes(4, 'little')
    return disassemble(bytes(code), base), len(raw)


def symbol_body(o, sym) -> dict:
    """A function of an object as shape() compares it with retail's: `insns` and `size` as
    symbol_insns() gives them, `calls` the symbols its direct calls name, in order (a call no
    relocation names keeps its target), and `tables` the case labels of each jump through a table,
    by the jump's address, as tools/linked_accuracy.py's jump_tables() reads retail's: the table's
    entries while they are relocated addresses of the function's code, up to the next table."""
    insns, size = symbol_insns(o, sym)
    raw, _, rel = o.symbol_extent(sym)
    base = sym.value
    try:                                # a table can lie past the extent the symbol declares
        sec = o.section(sym.section_number)
        data, start = o.data[sec.raw_ptr:sec.raw_ptr + sec.raw_size], 0
        relocs = [r for r in o.relocations if r.section_number == sec.index]
    except AttributeError:              # an object that gives the symbol's extent only
        data, start, relocs = raw, base, rel
    at = {r.virtual_address: r for r in relocs}

    def named(x, types):
        r = at.get(x)
        return o.symbol_by_index.get(r.symbol_index) if r is not None and r.type in types else None

    calls = []
    for x in insns:
        if x.mnemonic == 'call' and x.op_str.startswith('0x'):
            target = named(x.address + 1, (0x0014,))                       # REL32
            calls.append(target.name if target is not None else x.op_str)
    own = _own_tables(o, sym, raw, rel)
    tables = {}
    for jump, table in own.items():
        stop = min([t for t in own.values() if t > table] + [table + 4 * 1024])
        labels = []
        for entry in range(table, stop, 4):
            target = named(entry, (0x0006, 0x0007))                         # DIR32 / DIR32NB
            if target is None or target.section_number != sym.section_number or entry - start + 4 > len(data):
                break
            label = target.value + int.from_bytes(data[entry - start:entry - start + 4], 'little')
            if not base <= label < base + size:
                break
            labels.append(label)
        tables[jump] = labels
    return {'insns': insns, 'size': size, 'calls': calls, 'tables': tables}


def candidate_body(obj_path: Path, symbol: str, exact: bool) -> dict | None:
    """symbol_body() of the symbol candidate_insns() picks."""
    from mcm2tool.coff import CoffObject
    o = CoffObject(obj_path)
    syms = [s for s in o.symbols if s.section_number > 0 and s.name == symbol]
    if not syms and not exact and symbol:
        syms = [s for s in o.symbols if s.section_number > 0 and symbol in s.name and not s.name.startswith('$')]
    return symbol_body(o, syms[0]) if syms else None


def measure(body: dict, retail, retail_tables: dict, same_calls: bool) -> dict:
    """compare()'s counts of a candidate body (symbol_body()) against retail's, with the kind, calls
    and misreads of shape() as the strict census takes them, so that this ranking and the registry's
    measured shape name one kind; `same_calls` says whether the body calls retail's functions in
    retail's order (tools/linked_accuracy.py's same_calls())."""
    got = shape(body['insns'], retail, same_calls, (body['tables'], retail_tables))
    return dict(compare(body['insns'], retail), kind=got['kind'], calls=got['calls'], misreads=got['misreads'])


def retail_of(bindings: dict[str, set[int]], root: Path = ROOT):
    """A candidate's call target, a symbol, -> the retail VAs it stands for: its bindings, else the
    VA of the one targets.json entry whose `candidate_symbol_contains` it contains (as
    tools/linked_accuracy.py's target_symbols() binds such entries in a linked build)."""
    contains = []
    for path in sorted(p for base in ('samples', 'src') for p in (root / base).rglob('targets.json')):
        try:
            data = json.loads(path.read_text(encoding='utf-8'))
        except ValueError:
            continue
        for t in data if isinstance(data, list) else []:
            if isinstance(t, dict) and t.get('candidate_symbol_contains') and t.get('target_va'):
                contains.append((t['candidate_symbol_contains'], int(t['target_va'], 16)))

    def to_retail(name: str) -> set[int]:
        if bindings.get(name):
            return bindings[name]
        hits = {va for sub, va in contains if sub in name}
        return hits if len(hits) == 1 else set()
    return to_retail


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--vc6-root', default=os.environ.get('VC6_ROOT'))
    ap.add_argument('--exe', default=os.environ.get('MCM2_EXE', 'work/game/mcm2.exe'))
    add_registry_option(ap)
    ap.add_argument('--manifest', default='analysis/function_manifest.json')
    ap.add_argument('--work', default='work/rank_near_misses')
    ap.add_argument('--jobs', type=int, default=8)
    ap.add_argument('--lane')
    ap.add_argument('--va', action='append', default=[])
    ap.add_argument('--json')
    ap.add_argument('--md')
    ap.add_argument('--top', type=int, default=15, help='rows per lane in the summary')
    a = ap.parse_args(argv)
    if not a.vc6_root:
        ap.error('--vc6-root (or VC6_ROOT) is required')
    sys.path.insert(0, str(ROOT))
    from mcm2tool.pe import PEImage
    from tools import linked_accuracy as la        # it imports this module, so not at the top
    from tools.audit_game_vtables import load_bindings

    rows = registry_rows(a.registry)
    if a.lane:
        rows = [r for r in rows if r['lane'] == a.lane]
    if a.va:
        want = {int(v, 16) for v in a.va}
        rows = [r for r in rows if r['va'] in want]
    by_va, sizes = candidates(ROOT)
    manifest = {}
    mpath = ROOT / a.manifest
    if mpath.exists():
        for f in json.loads(mpath.read_text(encoding='utf-8')):
            manifest[int(f['target_va'], 16)] = f['target_size']
    work = ROOT / a.work
    work.mkdir(parents=True, exist_ok=True)
    cpps = sorted({c[0].resolve() for r in rows for c in by_va.get(r['va'], [])})
    objs = {cpp: work / (cpp.relative_to(ROOT).with_suffix('').as_posix().replace('/', '__') + '.obj') for cpp in cpps}
    with ThreadPoolExecutor(max_workers=a.jobs) as pool:
        errors = dict(zip(cpps, pool.map(lambda c: compile_one(ROOT, a.vc6_root, c, objs[c]), cpps)))
    pe = PEImage(str(ROOT / a.exe) if not os.path.isabs(a.exe) else a.exe)
    starts = sorted(set(by_va) | set(sizes) | set(manifest) | {r['va'] for r in rows})
    to_retail = retail_of(load_bindings(ROOT))
    out = []
    for r in rows:
        # the census's extent and body, so that shape() measures what the registry's shape measured
        size = r.get('size') or sizes.get(r['va']) or manifest.get(r['va']) or retail_extent(pe, r['va'], starts)
        r['retail_size'] = size
        retail = la.body(pe, r['va'], size)
        retail_tables, retail_calls = la.jump_tables(pe, retail), la.call_targets(retail)
        best, tried = None, []
        for cpp, sym, exact in by_va.get(r['va'], []):
            cpp = cpp.resolve()
            src = cpp.relative_to(ROOT).as_posix()
            if errors.get(cpp):
                tried.append(dict(source=src, symbol=sym, error=errors[cpp]))
                continue
            if sym is None:
                # `// 0xVA` marker without a binding: the object's closest function
                if best is not None:
                    continue
                pool = []
                for o, s in function_symbols(objs[cpp]):
                    try:
                        pool.append((s.name, symbol_body(o, s)))
                    except Exception:
                        continue
                pool = [p for p in pool if abs(p[1]['size'] - size) <= max(16, size // 4)]
                if not pool:
                    tried.append(dict(source=src, symbol=None, error='no marker candidate'))
                    continue
                scored = [(measure(body, retail, retail_tables, la.same_calls(body['calls'], retail_calls, to_retail)),
                           name, body['size']) for name, body in pool]
                cm, name, cand_size = min(scored, key=lambda t: t[0]['diffs'])
                m = dict(source=src, symbol=name, cand_size=cand_size, by_marker=True, **cm)
            else:
                got = candidate_body(objs[cpp], sym, exact)
                if got is None:
                    tried.append(dict(source=src, symbol=sym, error='symbol not in object'))
                    continue
                m = dict(source=src, symbol=sym, cand_size=got['size'],
                         **measure(got, retail, retail_tables, la.same_calls(got['calls'], retail_calls, to_retail)))
            tried.append(dict(source=src, symbol=m['symbol'], diffs=m['diffs']))
            if best is None or m['diffs'] < best['diffs']:
                best = m
        if best:
            r.update(best)
        else:
            r['kind'] = 'unmeasured'
        r['candidates'] = tried
        out.append(r)
    if a.json:
        Path(a.json).write_text(json.dumps(out, indent=1), encoding='utf-8')
    md = render_md(out, a.top)
    if a.md:
        Path(a.md).write_text(md, encoding='utf-8')
    else:
        print(md)
    return 0


def sort_key(r: dict):
    return (r.get('diffs') is None, r.get('diffs') or 0, r.get('hunks') or 0, r['va'])


def kind_cell(r: dict) -> str:
    """A row's kind, with the census's where the registry measured another (a source changed since
    the census, or a candidate that is not what the build links)."""
    census = r.get('census_kind')
    return r['kind'] if census in (None, r['kind']) else '%s (census: %s)' % (r['kind'], census)


def render_md(rows: list[dict], top: int) -> str:
    lines = ['# Near misses ranked by differing instructions', '',
             'Aligned instruction diff against retail, relocations masked (tools/rank_near_misses.py).',
             'diffs/hunks keep frame displacements and registers; F, R and FR mask frame, registers, both;',
             'M compares mnemonics only. Frames are the prologue `sub esp`. The kind is shape() as the strict',
             'census measures it (R-shaped: identical, frame-only, reg-only, frame+reg, scheduling, spill;',
             'ranked `(R)`), with the registry\'s measured kind where it differs.', '']
    lanes = sorted({r['lane'] for r in rows})
    lines += ['| lane | rows | R-shaped | identical | unmeasured |', '|---|---|---|---|---|']
    for ln in lanes:
        lr = [r for r in rows if r['lane'] == ln]
        lines.append('| %s | %d | %d | %d | %d |' % (ln, len(lr), sum(r['kind'] in R_KINDS for r in lr),
                                                    sum(r['kind'] == 'identical' for r in lr),
                                                    sum(r['kind'] == 'unmeasured' for r in lr)))
    for ln in lanes:
        lr = sorted((r for r in rows if r['lane'] == ln), key=sort_key)
        lines += ['', '## %s' % ln, '',
                  '| rank | TU | VA | kind | diffs | hunks | F | R | FR | M | size c/r | insns c/r | frame c/r | census score |',
                  '|---|---|---|---|---|---|---|---|---|---|---|---|---|---|']
        k = 0
        for r in lr:
            if r['kind'] == 'unmeasured':
                lines.append('| - | %s | `0x%08x` | unmeasured | | | | | | | | | | %s |' % (r['tu'], r['va'], r['score']))
                continue
            k += 1
            rank = str(k) if r['kind'] not in R_KINDS else '(R)'
            lines.append('| %s | %s | `0x%08x` | %s | %d | %d | %d | %d | %d | %d | %d/%d | %d/%d | 0x%x/0x%x | %s |' % (
                rank, r['tu'], r['va'], kind_cell(r), r['diffs'], r['hunks'], r['diffs_frame_masked'],
                r['diffs_reg_masked'], r['diffs_frame_reg_masked'], r['mnemonic_diffs'], r['cand_size'],
                r['retail_size'] or 0, r['cand_insns'], r['retail_insns'], r['cand_frame'], r['retail_frame'], r['score']))
    return '\n'.join(lines) + '\n'


if __name__ == '__main__':
    sys.exit(main())
