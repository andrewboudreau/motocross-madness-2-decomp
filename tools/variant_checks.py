#!/usr/bin/env python3
"""Checks of a tools/mutation_search.py variant at retail's bytes: the order check and the loop and
branch shape check.

The census score and the masked counts align instruction shapes. They cannot see which value an x87
`st(n)` operand or a renamed register holds, nor which loop a guard belongs to, so a variant can line
up more instructions while doing its work in another order than retail. Both checks read the
operations that identify a value and find them in retail's listing:

  a memory operand's displacement off a pointer register (`mem`), a global by its address (`glob`),
  a direct call or a call through an import slot by its target (`call`), a call through a pointer's
  slot (`icall`), an immediate stored into a register or a frame slot (`imm`: `mov ebx, 1`,
  `xor eax, eax`) and a frame slot (`slot`). Frames name slots differently: the variant's slots are
  renamed to the base's through the instructions the masked alignment pairs outside the edited
  lines, and the base's to retail's through the pairs of the whole body (`lea edx, [esp + 0x28]`
  against `lea edx, [esp + 0x14]`). An x87 stack operand and a bare register move identify nothing.

Each operation of the base and the variant is given to the statement that did it (its owner): to the
statement whose source expects it (a field by its offset in the object's CodeView layouts, a call or
a global by the relocation that names it, a constant stored into a local), else through the object's
/Z7 line table. VC6 /O2 schedules across statements, so the line table alone gives `loaded = 1`'s
`mov ebx, 1` to the `if` after it; the source decides. Retail's counterpart of an operation is the
instruction the masked alignment pairs with it, else the one occurrence in each listing, else the
same occurrence in the spans of the listings the alignment pairs with the statements.

Order check (`swap`, `fold`, `introduce`, and a `declplace` that moves an initializer past other
statements): the edit moves one group of statements (or an expression) past another. For each
operation of one group and each of the other, the base, the variant and retail each run one first on
a path from the entry (the blocks' jumps without the loops' back edges, so an arm laid out at the end
of the body still runs before the code after its if). A pair the variant runs in the base's order is
inert; one retail runs in the variant's order supports the edit, one retail runs in the base's order
contradicts it. Stores and calls are one class, loads another. The verdict:

  supported     retail runs the operations in the variant's order
  contradicted  retail runs them in the base's order
  mixed         the stores and the loads disagree (LoaderThreadProc's bitfield bytes: retail loads
                byte 0x1f5 first and stores byte 0x1f4 first), or the pairs of one class do
  inert         the variant runs the anchored operations in the base's order: the edit changes other
                instructions, which this check cannot judge
  unanchored    no pair of operations is found in all three listings

Each result also gives retail's own order of the two groups whatever the variant compiled to (the
base's, the variant's, or mixed by class), with the retail offsets of the pairs shown.

Shape check (`loop`, `invert`): each loop and each if/else arm is located in the base, the variant and
retail by the operations inside it. A loop is the smallest back edge whose range holds most of its
operations (and its inner loops' ranges); a block that ends by leaving the loop (`break`, `return`,
`goto`) is laid out after it and does not count. Its features: the guard (the jump that ends the
code before the loop's preheader, when it skips the loop or enters it at its test), the back edge
(`jl back`, or `jge out; jmp back`), what follows a conditional back edge (`jmp out` or falling
out) and the counter (`dec` for `dec; jne`, `inc; cmp reg`, `float`); the constants it reads from
registers loaded before it, and the body's prologue, are reported beside them. An if/else gives
which arm is laid out after the test and whether the other follows it (`adjacent`) or comes after
the code that follows the if (`apart`). A feature the edit changes to something retail does not
have contradicts the variant; one it changes to retail's supports it. The check reports; the person
decides.

    python tools/variant_checks.py 0x004ca5a0                  # each loop and if/else of the unit's body
    python tools/variant_checks.py 0x004ca5a0 --source FILE    # of another spelling of the unit
"""
from __future__ import annotations

import argparse
import bisect
import difflib
import math
import os
import re
import struct
import sys
import threading
from dataclasses import dataclass, field
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
sys.path.insert(0, str(ROOT / 'tools'))

from tools import rank_near_misses as R  # noqa: E402

MASK = 0xffffffff
IMAGE = (0x400000, 0x800000)        # addresses of the image: globals, imports, code
ORDER_KINDS = ('swap', 'fold', 'introduce', 'declplace')
SHAPE_KINDS = ('loop', 'invert')
EFFECTS = ('store', 'call')
MARKING = ('guard', 'back_edge', 'exit', 'counter', 'first', 'placement')
PAIR_LIMIT = 80                     # occurrences per group taken into pairs


# --------------------------------------------------------------------------
# Instructions and the operations that identify a value
# --------------------------------------------------------------------------

@dataclass(eq=False)
class Insn:
    address: int
    mnemonic: str
    op_str: str
    size: int = 0
    line: int | None = None
    tokens: list = field(default_factory=list)      # (access, key); access 'load', 'store' or 'call'
    owners: list = field(default_factory=list)      # each token's owner label (None: no group)


WRITES = frozenset(('mov', 'movzx', 'movsx', 'pop', 'fst', 'fstp', 'fist', 'fistp', 'fbstp', 'fnstsw',
                    'fstsw', 'fnstcw', 'fstcw', 'fnstenv', 'fstenv', 'fnsave', 'fsave'))
UPDATES = frozenset(('add', 'adc', 'sub', 'sbb', 'and', 'or', 'xor', 'shl', 'sal', 'shr', 'sar', 'rol', 'ror',
                     'rcl', 'rcr', 'inc', 'dec', 'neg', 'not', 'xchg', 'xadd'))
CONDITIONAL = re.compile(r'^j(?!mp$)[a-z]+$')
NUMBER = re.compile(r'-?(?:0x[0-9a-f]+|\d+)')


def _signed(v: int) -> int:
    v &= MASK
    return v - (1 << 32) if v & 0x80000000 else v


def is_address(v: int) -> bool:
    return IMAGE[0] <= (v & MASK) < IMAGE[1]


def frame_name(op, frame: bool, depth: int):
    """('esp', displacement less the bytes pushed) or ('ebp', displacement) in an ebp frame, for a
    memory operand that names one frame slot; None otherwise."""
    if op is None or op[0] != 'mem':
        return None
    terms = op[2]
    if len(terms) != 1 or terms[0][1] != 1:
        return None
    if terms[0][0] == 'esp':
        return ('esp', _signed(op[3]) - depth)
    if terms[0][0] == 'ebp' and frame:
        return ('ebp', _signed(op[3]))
    return None


def is_argument(name) -> bool:
    return name is not None and ((name[0] == 'esp' and name[1] > 0) or (name[0] == 'ebp' and name[1] >= 8))


def memory_key(op, frame: bool, depth: int, slot) -> tuple | None:
    """The key of a memory operand (rank_near_misses._operand's ('mem', width, terms, disp)): ('glob',
    address), ('slot', retail's name) through `slot`, ('mem', displacement) off a pointer register, or
    None (an indexed frame array, a segment base, a slot `slot` does not rename)."""
    _, _, terms, disp = op
    if not terms:
        return ('glob', disp & MASK) if is_address(disp) else None
    if is_address(disp):
        return ('glob', disp & MASK)            # a global array indexed by a register
    regs = [r for r, _ in terms]
    if 'esp' in regs or ('ebp' in regs and frame):
        name = frame_name(op, frame, depth)
        mapped = slot(name) if name is not None else None
        return None if mapped is None else ('slot', mapped)
    return ('mem', _signed(disp))


def instruction_tokens(x, frame: bool = False, depth: int = 0, slot=lambda s: s) -> list[tuple]:
    """The operations of one instruction that identify a value, as (access, key)."""
    m = x.mnemonic
    if m.startswith('j') or m.startswith('loop') or m in ('ret', 'nop', 'int3', 'leave') or \
            m.startswith('rep') or m.startswith(('movs', 'stos', 'lods', 'scas', 'cmps')):
        return []
    texts = [t.strip() for t in x.op_str.split(',')] if x.op_str else []
    ops = [R._operand(t) for t in texts]
    out: list[tuple] = []
    if m == 'call':
        op = ops[0] if ops else None
        if op is not None and op[0] == 'imm':
            out.append(('call', ('call', op[1] & MASK)))
        elif op is not None and op[0] == 'mem':
            key = memory_key(op, frame, depth, slot)
            if key is not None and key[0] == 'glob':
                out.append(('call', ('call', key[1])))
            elif key is not None and key[0] == 'mem':
                out.append(('call', ('icall', key[1])))
        return out
    for i, op in enumerate(ops):
        if op is None or op[0] != 'mem':
            continue
        key = memory_key(op, frame, depth, slot)
        if key is None:
            continue
        if i == 0 and (m in WRITES or m.startswith('set')):
            out.append(('store', key))
        elif i == 0 and m in UPDATES:
            out += [('load', key), ('store', key)]
        else:
            out.append(('load', key))
    first = ops[0] if ops else None
    second = ops[1] if len(ops) > 1 else None
    if m == 'mov' and second is not None and second[0] == 'imm' and first is not None:
        v = second[1] & MASK
        if is_address(v):
            out.append(('load', ('glob', v)))
        elif first[0] == 'reg' or frame_name(first, frame, depth) is not None:
            out.append(('store', ('imm', v)))
    elif m in ('xor', 'sub') and len(texts) == 2 and texts[0] == texts[1] and first and first[0] == 'reg':
        out.append(('store', ('imm', 0)))
    elif m == 'or' and first and first[0] == 'reg' and second and second[0] == 'imm' and second[1] & MASK == MASK:
        out.append(('store', ('imm', MASK)))
    elif m == 'push' and first is not None and first[0] == 'imm' and is_address(first[1]):
        out.append(('load', ('glob', first[1] & MASK)))
    return out


def jump_target(x) -> int | None:
    if (x.mnemonic.startswith('j') or x.mnemonic.startswith('loop')) and re.fullmatch(r'0x[0-9a-f]+', x.op_str):
        return int(x.op_str, 16)
    return None


def describe_key(key: tuple) -> str:
    kind, v = key
    if kind == 'slot':
        return f'slot {" ".join(v[:-1])}{v[-1]:+#x}'
    if kind in ('mem', 'icall'):
        return f'{kind} {v:+#x}'
    return f'{kind} {v:#x}'


def describe(token: tuple) -> str:
    return describe_key(token[1]) if token[0] == 'call' else f'{token[0]} {describe_key(token[1])}'


# --------------------------------------------------------------------------
# Listings
# --------------------------------------------------------------------------

def retail_listing(pe, va: int, size: int) -> list[Insn]:
    from tools import linked_accuracy as la
    return [Insn(x.address, x.mnemonic, x.op_str, x.size) for x in la.body(pe, va, size)]


def resolved_code(o, sym, va: int, bindings: dict) -> tuple[bytes, set[int]]:
    """The symbol's code with its relocations applied at `va` (mcm2tool.resolved_match), and the
    offsets of the relocations it could not resolve (left as zero)."""
    from mcm2tool.resolved_match import RelocationError, _internal_bound_va, match_object
    raw, _, rels = o.symbol_extent(sym)
    patched = bytearray(raw)
    try:
        st = match_object(o, sym.name, va, b'', bindings or {})
        for r in st['relocations_applied']:
            patched[r['offset']:r['offset'] + 4] = r['written_u32'].to_bytes(4, 'little')
        return bytes(patched), set()
    except RelocationError:
        pass
    bad = set()
    for rel in rels:
        off = rel.virtual_address - sym.value
        rec = o.symbol_by_index.get(rel.symbol_index)
        addr = None if rec is None else _internal_bound_va(sym, rec, raw, rel, va)
        if addr is None and rec is not None:
            addr = (bindings or {}).get(rec.name)
        if addr is None or rel.type not in (0x0006, 0x0014) or off < 0 or off + 4 > len(raw):
            bad.add(off)
            if 0 <= off and off + 4 <= len(raw):
                patched[off:off + 4] = b'\0\0\0\0'
            continue
        value = addr + struct.unpack_from('<I', raw, off)[0]
        if rel.type == 0x0014:
            value -= va + off + 4
        patched[off:off + 4] = (value & MASK).to_bytes(4, 'little')
    return bytes(patched), bad


def object_listing(obj_path: Path, symbol: str, va: int, bindings: dict) -> tuple[list[Insn], dict]:
    """A compiled function at retail's address: its instructions with relocations resolved, each with
    its /Z7 source line, and the case labels of its jump tables by the jump's address."""
    from mcm2tool.coff import CoffObject
    from tools.frame_layout import disassemble
    from tools.x87_slips import line_table
    o = CoffObject(obj_path)
    sym = o.find_symbol(symbol)
    raw, _, rels = o.symbol_extent(sym)
    code, bad = resolved_code(o, sym, va, bindings)
    cut = len(code)
    for off in R._own_tables(o, sym, raw, rels).values():
        if sym.value < off < sym.value + cut:
            cut = off - sym.value
    entries = sorted((a - sym.value, ln) for a, ln in line_table(obj_path).get(sym.section_number, [])
                     if sym.value <= a < sym.value + len(raw))
    starts = [a for a, _ in entries]
    out = []
    for x in R.trim_filler(disassemble(code[:cut], va)):
        off = x.address - va
        k = bisect.bisect_right(starts, off)
        insn = Insn(x.address, x.mnemonic, x.op_str, x.size, entries[k - 1][1] if k else None)
        if any(off <= b < off + x.size for b in bad):
            insn.op_str = re.sub(r'0x[0-9a-f]{6,}', '0x0', insn.op_str)     # an unresolved operand names nothing
        out.append(insn)
    tables = {}
    try:
        body = R.symbol_body(o, sym)
        tables = {va + (j - sym.value): [va + (t - sym.value) for t in labels] for j, labels in body['tables'].items()}
    except Exception:       # noqa: BLE001 - without tables the depths of switch cases are guessed
        pass
    return out, tables


def depths(insns: list, tables: dict) -> list[int]:
    try:
        return R._depths(insns, tables)
    except Exception:       # noqa: BLE001 - a body R cannot walk keeps its esp displacements as they are
        return [0] * len(insns)


def frame_slots(insns, frame: bool, dep: list[int]) -> list[list[tuple]]:
    """The frame slots each instruction names, in operand order."""
    out = []
    for x, d in zip(insns, dep):
        names = [frame_name(R._operand(t), frame, d) for t in (x.op_str.split(',') if x.op_str else [])]
        out.append([n for n in names if n is not None])
    return out


def aligned_pairs(a: list, b: list) -> list[tuple[int, int]]:
    """Index pairs of the instructions the census's masked alignment (frame slots and registers
    masked) pairs, in order."""
    sm = difflib.SequenceMatcher(None, R.norm(a, True, True), R.norm(b, True, True), autojunk=False)
    return [(i + k, j + k) for i, j, n in sm.get_matching_blocks() for k in range(n)]


def slot_map(a: list, b: list, pairs: list[tuple[int, int]], tables=({}, {})) -> dict:
    """Each frame slot of `a` -> the slot of `b` that the instructions the masked alignment pairs
    name in its place, by majority (ties decide nothing); an argument slot keeps its offset.

    Slots are named by their offset from the entry esp as rank_near_misses._depths() counts the
    pushes (it counts a callee's popped arguments as still pushed, alike in both listings when
    their calls are alike). The variant's slots are renamed to the base's through the pairs
    outside the edited lines only: inside them an alignment pairs a swapped pair of slot loads
    crosswise, and the swap would look like no change."""
    sa = frame_slots(a, R.ebp_frame(a), depths(a, tables[0]))
    sb = frame_slots(b, R.ebp_frame(b), depths(b, tables[1]))
    votes: dict = {}
    for i, j in pairs:
        if len(sa[i]) == len(sb[j]):
            for x, y in zip(sa[i], sb[j]):
                votes.setdefault(x, {}).setdefault(y, 0)
                votes[x][y] += 1
    out = {}
    for x, got in votes.items():
        ranked = sorted(got.items(), key=lambda kv: -kv[1])
        if len(ranked) == 1 or ranked[0][1] > ranked[1][1]:
            out[x] = ranked[0][0]
    for names in sa:
        for x in names:
            if x not in out and is_argument(x):
                out[x] = x
    return out


def tokenize(insns: list[Insn], tables: dict, rename=None) -> None:
    """Fill each instruction's tokens; `rename` names a frame slot (by default its offset)."""
    frame = R.ebp_frame(insns)
    for x, d in zip(insns, depths(insns, tables)):
        x.tokens = instruction_tokens(x, frame, d, rename or (lambda s: s))
        x.owners = [None] * len(x.tokens)


class Flow:
    """The basic blocks of a listing and which instruction runs before which on a path from the entry:
    the blocks' jumps and fall-throughs without the back edges a depth-first walk from the entry
    finds. An arm laid out at the end of the body still runs before the code after its if."""

    def __init__(self, insns: list, tables: dict | None = None):
        tables = tables or {}
        starts = R.block_starts(insns, tables) if insns else []
        spans = list(zip(starts, starts[1:] + [len(insns)]))
        self.block = [0] * len(insns)
        for n, (a, b) in enumerate(spans):
            for i in range(a, b):
                self.block[i] = n
        number = {insns[a].address: n for n, (a, _) in enumerate(spans)}
        succ = []
        for n, (a, b) in enumerate(spans):
            last = insns[b - 1]
            out = []
            t = jump_target(last)
            if t is not None and t in number:
                out.append(number[t])
            out += [number[x] for x in tables.get(last.address, ()) if x in number]
            if last.mnemonic not in ('jmp', 'ret', 'iret') and n + 1 < len(spans):
                out.append(n + 1)
            succ.append(out)
        count = len(spans)
        state = [0] * count             # 0 unseen, 1 on the walk's stack, 2 finished
        forward: list[list[int]] = [[] for _ in range(count)]
        finished: list[int] = []
        for root in range(count):
            if state[root]:
                continue
            state[root] = 1
            stack = [(root, iter(succ[root]))]
            while stack:
                v, it = stack[-1]
                s = next(it, None)
                if s is None:
                    state[v] = 2
                    finished.append(v)
                    stack.pop()
                    continue
                if state[s] == 1:
                    continue            # a back edge
                forward[v].append(s)
                if state[s] == 0:
                    state[s] = 1
                    stack.append((s, iter(succ[s])))
        reach = [0] * count
        for v in finished:              # a block finishes after every block its forward edges reach
            bits = 0
            for s in forward[v]:
                bits |= (1 << s) | reach[s]
            reach[v] = bits
        self.reach = reach

    def before(self, i: int, j: int) -> bool | None:
        """True when instruction i runs before j, False when j runs before i, None when neither."""
        bi, bj = self.block[i], self.block[j]
        if bi == bj:
            return None if i == j else i < j
        if self.reach[bi] >> bj & 1:
            return True
        if self.reach[bj] >> bi & 1:
            return False
        return None


class Counterparts:
    """Retail's instruction for an operation of the base: the one the masked alignment pairs with it
    when it does the operation too (a frame slot: any slot, with the same access), else the one
    occurrence in each listing, else the same occurrence in the spans of the listings that `windows`
    gives. A base slot is retail's slot through `slots` (slot_map())."""

    def __init__(self, base: list[Insn], retail: list[Insn], pairs: list[tuple[int, int]], windows: tuple,
                 slots: dict | None = None):
        self.retail = retail
        self.direct = dict(pairs)
        self.windows = windows
        self.slots = slots or {}
        self.base_all = self._index(base)
        self.retail_all = self._index(retail)

    @staticmethod
    def _index(insns) -> dict:
        out: dict = {}
        for i, x in enumerate(insns):
            for tok in x.tokens:
                out.setdefault(tok, []).append(i)
        return out

    def retail_token(self, token: tuple) -> tuple | None:
        access, key = token
        if key[0] != 'slot':
            return token
        got = self.slots.get(key[1])
        return None if got is None else (access, ('slot', got))

    def of(self, i: int, token: tuple) -> int | None:
        j = self.direct.get(i)
        theirs_token = self.retail_token(token)
        if j is not None:
            if theirs_token is not None and theirs_token in self.retail[j].tokens:
                return j
            if token[1][0] == 'slot' and any(a == token[0] and k[0] == 'slot' for a, k in self.retail[j].tokens):
                return j
        if theirs_token is None:
            return None
        mine, theirs = self.base_all.get(token, []), self.retail_all.get(theirs_token, [])
        if len(mine) == 1 and len(theirs) == 1:
            return theirs[0]
        (a0, a1), (b0, b1) = self.windows
        mine = [k for k in mine if a0 <= k < a1]
        theirs = [k for k in theirs if b0 <= k < b1]
        if i in mine and len(mine) == len(theirs):
            return theirs[mine.index(i)]
        return None


def window(pairs: list[tuple[int, int]], lo: int, hi: int, n_a: int, n_b: int, margin: int = 3) -> tuple:
    """The spans of both listings between the last aligned pair before a[lo - margin] and the first
    after a[hi + margin]: ((a0, a1), (b0, b1)), ends exclusive."""
    before = [(i, j) for i, j in pairs if i < lo - margin]
    after = [(i, j) for i, j in pairs if i > hi + margin]
    a0, b0 = (before[-1][0] + 1, before[-1][1] + 1) if before else (0, 0)
    a1, b1 = (after[0][0], after[0][1]) if after else (n_a, n_b)
    return (a0, a1), (b0, max(b0, b1))


# --------------------------------------------------------------------------
# The source: statements, their lines and the operations they expect
# --------------------------------------------------------------------------

@dataclass(eq=False)
class Leaf:
    """A statement's own evaluation: an expression, declaration or return, or the head of an if,
    loop or switch (a do's `while (...)` tail)."""
    stmt: object
    lines: frozenset
    exprs: list
    decls: list = field(default_factory=list)
    keys: set = field(default_factory=set)
    label: str | None = None


def statement_leaves(fn, src) -> list[Leaf]:
    out: list[Leaf] = []

    def span(a: int, b: int) -> frozenset:
        return frozenset(range(src.line(a), src.line(max(a, b - 1)) + 1))

    def visit(s):
        k = s.kind
        if k == 'block':
            for c in s.kids:
                visit(c)
            return
        decls = list(s.decls)
        if k in ('if', 'while', 'switch'):
            leaf = Leaf(s, span(s.start, s.head_end), [s.cond])
        elif k == 'for':
            exprs = [s.cond, s.step]
            if s.init is not None:
                exprs += list(s.init.expressions())
                decls += list(s.init.decls)
            leaf = Leaf(s, span(s.start, s.head_end), exprs, decls)
        elif k == 'do':
            leaf = Leaf(s, span(s.kids[0].end, s.end), [s.cond])
        else:
            leaf = Leaf(s, span(s.start, s.end), list(s.expressions()), decls)
        leaf.exprs = [e for e in leaf.exprs if e is not None]
        out.append(leaf)
        for c in s.kids:
            visit(c)
    visit(fn.body)
    return out


def leaves_within(leaves: list[Leaf], stmt) -> list[Leaf]:
    """The leaves of `stmt` and of every statement inside it."""
    def inside(s):
        while s is not None:
            if s is stmt:
                return True
            s = s.parent
        return False
    return [lf for lf in leaves if inside(lf.stmt)]


def constant(n) -> int | None:
    """The value of an integer constant expression node (NULL, true and false included)."""
    if n is None:
        return None
    if n.kind in ('paren', 'cast') and n.kids:
        return constant(n.kids[0])
    if n.kind == 'unary' and n.op in ('-', '~') and n.kids:
        v = constant(n.kids[0])
        return None if v is None else ((-v if n.op == '-' else ~v) & MASK)
    if n.kind == 'id' and n.op in ('NULL', 'false', 'true', 'FALSE', 'TRUE'):
        return 1 if n.op in ('true', 'TRUE') else 0
    if n.kind == 'chr' and len(n.op) == 3:
        return ord(n.op[1])
    if n.kind == 'num':
        text = n.op.lower().rstrip('ul')
        if not re.fullmatch(r'0x[0-9a-f]+|\d+', text):
            return None
        return int(text, 0) & MASK
    return None


def base_name(symbol: str) -> str | None:
    """The plain name a decorated symbol defines: `?Play@Sound@@QAEHXZ` Play, `__imp__Sleep@4` Sleep,
    `_memset` memset; None for constructors, operators and compiler names."""
    if symbol.startswith('__imp__'):
        return symbol[7:].split('@')[0] or None
    if symbol.startswith(('??', '$', '__real@', '__FILE__')):
        return None
    if symbol.startswith('?'):
        return symbol[1:].split('@')[0] or None
    if symbol.startswith('_'):
        return symbol[1:].split('@')[0] or None
    return None


def relocation_names(obj_path: Path, symbol: str, va: int, bindings: dict) -> dict[str, set[int]]:
    """Plain name -> the addresses the function's relocations reach through that name."""
    from mcm2tool.coff import CoffObject
    from mcm2tool.resolved_match import RelocationError, match_object
    o = CoffObject(obj_path)
    try:
        applied = match_object(o, symbol, va, b'', bindings or {})['relocations_applied']
    except RelocationError:
        applied = []
    out: dict[str, set[int]] = {}
    for r in applied:
        name = base_name(r['symbol'])
        if name:
            out.setdefault(name, set()).add((int(r['bound_va'], 16) + r['addend_u32']) & MASK)
    return out


class Expectations:
    """The operations a statement's source expects, as tokens: fields by their CodeView offsets,
    calls and globals by the relocations of the compiled body that name them, constants stored into
    locals. A field or global an assignment writes is a store (a bit-field's also a load: VC6 writes
    it as `and`/`or` on its byte), one `+=` or `++` updates is both, any other is a load."""

    def __init__(self, env, names: dict[str, set[int]], locals_: set[str]):
        self.env, self.names, self.locals = env, names, locals_
        self.bit_offsets: set[int] = set()

    def _layout(self, cls):
        return self.env.layouts.get(cls) if cls else None

    def field(self, cls: str | None, name: str, depth: int = 0) -> list[int]:
        """Displacements of member `name` of class `cls` (its bases' members included); a bit-field
        gives its storage unit and the byte that holds it."""
        lay = self._layout(cls)
        if lay is None or depth > 6:
            return []
        for m in lay.members:
            if m.name == name:
                if m.bit_position is not None:
                    got = sorted({m.offset, m.offset + m.bit_position // 8})
                    self.bit_offsets.update(got)
                    return got
                return [m.offset]
        for b in lay.bases:
            if b.offset is not None:
                got = self.field(b.name, name, depth + 1)
                if got:
                    if any(g in self.bit_offsets for g in got):
                        self.bit_offsets.update(b.offset + g for g in got)
                    return [b.offset + g for g in got]
        return []

    def vtable_slot(self, cls: str | None, name: str, depth: int = 0) -> int | None:
        lay = self._layout(cls)
        if lay is None or depth > 6:
            return None
        for m in lay.methods:
            if m.name == name and m.vtable_offset is not None:
                return m.vtable_offset
        for b in lay.bases:
            got = self.vtable_slot(b.name, name, depth + 1)
            if got is not None:
                return got
        return None

    def displacements(self, n) -> list[int]:
        """Displacements a member access reads at, off the pointer it goes through."""
        from tools.mutation_search import _deref, normalise_type
        base = n.kids[0]
        if n.op == '->':
            return self.field(_deref(self.env.of(base)), n.name)
        own = self.field(normalise_type(self.env.of(base)), n.name)
        if base.kind == 'member':
            return [a + b for a in self.displacements(base) for b in own]
        if base.kind == 'id' and base.op not in self.locals and self.env.this_class:
            return [a + b for a in self.field(self.env.this_class, base.op) for b in own]
        if base.kind == 'index' or (base.kind == 'unary' and base.op == '*'):
            return own
        return []

    def callee_class(self, callee) -> str | None:
        from tools.mutation_search import _deref, normalise_type
        if callee.kind == 'member':
            t = self.env.of(callee.kids[0])
            return _deref(t) if callee.op == '->' else normalise_type(t)
        return self.env.this_class or None

    @staticmethod
    def writes(exprs) -> dict[int, str]:
        """id(node) -> 'store' (`=`) or 'update' (`+=`, `++`) for the nodes `exprs` assign."""
        out: dict[int, str] = {}
        for e in exprs:
            for n in e.walk():
                if n.kind == 'assign' or (n.kind in ('unary', 'postfix') and n.op in ('++', '--')):
                    target = n.kids[0]
                    while target.kind == 'paren' and target.kids:
                        target = target.kids[0]
                    out[id(target)] = 'store' if n.kind == 'assign' and n.op == '=' else 'update'
        return out

    def _access(self, how: str | None, kind: str, places) -> set:
        out = set()
        for v in places:
            if how == 'update' or (how == 'store' and kind == 'mem' and v in self.bit_offsets):
                out |= {('load', (kind, v)), ('store', (kind, v))}
            else:
                out.add(('store' if how == 'store' else 'load', (kind, v)))
        return out

    def keys(self, exprs, decls=(), skip=None) -> set:
        """The tokens `exprs` and `decls` expect; `skip`, a node, leaves its subtree out."""
        out: set = set()
        writes = self.writes(exprs)
        for e in exprs:
            for n in e.walk():
                if skip is not None and skip.start <= n.start and n.end <= skip.end:
                    continue
                how = writes.get(id(n))
                if n.kind == 'member':
                    out |= self._access(how, 'mem', self.displacements(n))
                elif n.kind == 'id' and n.op not in self.locals:
                    if n.op in self.names:
                        out |= self._access(how, 'glob', self.names[n.op])
                        out |= {('call', ('call', a)) for a in self.names[n.op]}
                    elif self.env.this_class:
                        out |= self._access(how, 'mem', self.field(self.env.this_class, n.op))
                elif n.kind == 'call':
                    callee = n.kids[0]
                    name = callee.name if callee.kind == 'member' else \
                        callee.op.split('::')[-1] if callee.kind == 'id' else None
                    if name:
                        out |= {('call', ('call', a)) for a in self.names.get(name, ())}
                        slot = self.vtable_slot(self.callee_class(callee), name)
                        if slot is not None:
                            out.add(('call', ('icall', slot)))
                elif n.kind == 'assign' and n.op == '=' and n.kids[0].kind == 'id' and n.kids[0].op in self.locals:
                    v = constant(n.kids[1])
                    if v is not None:
                        out.add(('store', ('imm', v)))
        for d in decls:
            v = constant(d.init) if d.init is not None else None
            if v is not None:
                out.add(('store', ('imm', v)))
        return out


# --------------------------------------------------------------------------
# Owners: which statement did each operation
# --------------------------------------------------------------------------

SUNK_LINES = 4          # how far past its statements VC6's line table can put an operation it sinks


def attribute(insns: list[Insn], leaves: list[Leaf], lines_of, blocks: list[int] | None = None) -> list[int]:
    """Give each token of an instruction on the leaves' lines an owner: the leaf whose source expects
    the token (the one on the instruction's line, else the nearest by line), else the one leaf on the
    instruction's line. `lines_of(line)` gives the base lines of an instruction's line. An instruction
    of one of their basic blocks (`blocks`: each instruction's block) on a line at most SUNK_LINES
    past the leaves' (VC6 gives a store it sinks past later statements their line) is owned only by a
    leaf that expects its token. The owner is that leaf's label (None outside the groups). Returns
    the indices of the instructions on the leaves' lines and of the sunk ones a leaf owns."""
    claims: dict = {}
    for lf in leaves:
        for k in lf.keys:
            claims.setdefault(k, []).append(lf)
    lines = frozenset().union(*(lf.lines for lf in leaves)) if leaves else frozenset()
    where = [lines_of(x.line) if x.line is not None else None for x in insns]
    region = [i for i, got in enumerate(where) if got and got & lines]
    inside, near = set(region), set()
    if blocks is not None and lines:
        held, top = {blocks[i] for i in region}, max(lines)
        near = {i for i, got in enumerate(where) if got and not got & lines and blocks[i] in held
                and all(top < b <= top + SUNK_LINES for b in got)}
    for i, x in enumerate(insns):
        x.owners = [None] * len(x.tokens)
        if i not in inside and i not in near:
            continue
        here = where[i]
        on_line = [lf for lf in leaves if lf.lines & here] if i in inside else []
        for t, tok in enumerate(x.tokens):
            owner = None
            claimants = claims.get(tok, [])
            if claimants:
                local = [lf for lf in claimants if lf.lines & here]
                if len(local) == 1:
                    owner = local[0]
                elif not local:
                    dist = sorted((min(abs(a - b) for a in lf.lines for b in here), n)
                                  for n, lf in enumerate(claimants))
                    if len(dist) == 1 or dist[0][0] < dist[1][0]:
                        owner = claimants[dist[0][1]]
            elif len(on_line) == 1:
                owner = on_line[0]
            x.owners[t] = None if owner is None else owner.label
    return sorted(inside | {i for i in near if any(o is not None for o in insns[i].owners)})


def occurrences(insns: list[Insn], label: str) -> dict[tuple, list[int]]:
    """Token -> the instructions that do it for `label`, in address order."""
    out: dict[tuple, list[int]] = {}
    for i, x in enumerate(insns):
        for tok, owner in zip(x.tokens, x.owners):
            if owner == label:
                out.setdefault(tok, []).append(i)
    return out


# --------------------------------------------------------------------------
# The order check
# --------------------------------------------------------------------------

def classify_order(base: list[Insn], variant: list[Insn], retail: list[Insn], counterparts: Counterparts,
                   flows: tuple[Flow, Flow, Flow], first: str = 'A', second: str = 'B') -> dict:
    """The order verdict of an edit that moves group `second` past group `first`. `base` and `variant`
    carry tokens and owners; `counterparts` finds retail's instruction for a base operation; `flows`
    are the three listings' Flows (base, variant, retail)."""
    fb, fv, fr = flows
    occ_b = {g: occurrences(base, g) for g in (first, second)}
    occ_v = {g: occurrences(variant, g) for g in (first, second)}
    # an operation both groups do (the same access of the same key) cannot tell them apart
    done = {g: set(occ_b[g]) | set(occ_v[g]) for g in (first, second)}
    shared = done[first] & done[second]

    def anchored(g):
        """(token, base index, variant index or None, retail index) of the group's operations retail
        does too; the variant's n-th occurrence of a token is the base's n-th when both do it as often."""
        out = []
        for tok, at in occ_b[g].items():
            if tok in shared:
                continue
            ours = occ_v[g].get(tok, [])
            for n, i in enumerate(at):
                r = counterparts.of(i, tok)
                if r is not None:
                    out.append((tok, i, ours[n] if len(ours) == len(at) else None, r))
        return out[:PAIR_LIMIT]
    pairs, source = [], []
    for t1, i1, v1, r1 in anchored(first):
        for t2, i2, v2, r2 in anchored(second):
            sr = fr.before(r1, r2)
            if sr is None:
                continue
            cls = 'effect' if t1[0] in EFFECTS and t2[0] in EFFECTS else 'load' if \
                t1[0] == 'load' and t2[0] == 'load' else 'cross'
            source.append((cls, 'base' if sr else 'variant'))
            sb = fb.before(i1, i2)
            sv = fv.before(v1, v2) if v1 is not None and v2 is not None else None
            if sb is None or sv is None:
                continue
            verdict = 'inert' if sb == sv else 'supports' if sr == sv else 'contradicts'
            pairs.append({'class': cls, 'verdict': verdict, 'first': t1, 'second': t2, 'retail': (r1, r2),
                          'retail_first': sr})
    return verdict_of(pairs, retail, source)


def _class_verdicts(items: dict) -> tuple[str | None, dict]:
    """The verdict over the classes' verdicts: stores and calls against loads, cross pairs when
    neither decides."""
    same = [items[c] for c in ('effect', 'load') if items.get(c)]
    if 'mixed' in same or len(set(same)) > 1:
        return 'mixed', items
    if same:
        return same[0], items
    return items.get('cross'), items


def _rank(p: dict) -> tuple:
    """Evidence order: stores and calls first, then fields and calls over globals, slots and constants."""
    weight = {'mem': 0, 'call': 0, 'icall': 0, 'glob': 1, 'slot': 2, 'imm': 2}
    return (p['class'] != 'effect', p['class'] != 'load', weight.get(p['first'][1][0], 3) + weight.get(
        p['second'][1][0], 3), min(p['retail']))


def verdict_of(pairs: list[dict], retail: list[Insn], source: list[tuple[str, str]] = ()) -> dict:
    start = retail[0].address if retail else 0
    by_class, counts = {}, {}
    for cls in ('effect', 'load', 'cross'):
        got = [p for p in pairs if p['class'] == cls and p['verdict'] != 'inert']
        s = sum(1 for p in got if p['verdict'] == 'supports')
        c = len(got) - s
        counts[cls] = (s, c)
        by_class[cls] = 'supported' if s and not c else 'contradicted' if c and not s else 'mixed' if s else None
    verdict, _ = _class_verdicts(by_class)
    if verdict is None:
        verdict = 'inert' if pairs else 'unanchored'
    orders = {}
    for cls in ('effect', 'load', 'cross'):
        got = {o for c, o in source if c == cls}
        orders[cls] = None if not got else got.pop() if len(got) == 1 else 'mixed'
    retail_order, _ = _class_verdicts(orders)
    shown = sorted([p for p in pairs if p['verdict'] != 'inert'] or pairs, key=_rank)
    evidence = []
    for p in shown[:6]:
        a, b = (retail[k].address - start for k in p['retail'])
        order = 'the variant\'s' if p['verdict'] == 'supports' else 'the base\'s' if \
            p['verdict'] == 'contradicts' else 'both'
        lead, trail = (p['first'], a), (p['second'], b)
        if not p['retail_first']:
            lead, trail = trail, lead
        evidence.append(f"{p['class']}: retail runs {describe(lead[0])} +{lead[1]:#x} before {describe(trail[0])} "
                        f"+{trail[1]:#x} ({order} order)")
    offsets = sorted({retail[k].address - start for p in shown for k in p['retail']})
    return {'verdict': verdict, 'classes': {k: v for k, v in by_class.items() if v},
            'counts': {k: {'supports': s, 'contradicts': c} for k, (s, c) in counts.items() if s or c},
            'retail_order': retail_order, 'retail_orders': {k: v for k, v in orders.items() if v},
            'pairs': len(pairs), 'offsets': [f'+{o:#x}' for o in offsets[:16]], 'evidence': evidence}


# --------------------------------------------------------------------------
# The loop and branch shape check
# --------------------------------------------------------------------------

def loops_of(insns: list[Insn]) -> list[tuple[int, int]]:
    """(top, latch) index pairs: per back-edge target, the last jump back to it."""
    index = {x.address: i for i, x in enumerate(insns)}
    out: dict[int, int] = {}
    for k, x in enumerate(insns):
        t = jump_target(x)
        if t is not None and t <= x.address and t in index:
            out[index[t]] = max(out.get(index[t], -1), k)
    return sorted(out.items())


def locate_loop(insns: list[Insn], anchors: list[int], inner: list[tuple[int, int]]) -> tuple[int, int] | None:
    """The smallest loop whose range holds most anchors and strictly holds every located inner loop."""
    need = sorted(set(anchors))
    if not need:
        return None
    best = None
    for t, k in loops_of(insns):
        held = sum(1 for p in need if t <= p <= k)
        if held < max(1, math.ceil(0.6 * len(need))):
            continue
        if any(not (t <= a and b <= k) or (t, k) == (a, b) for a, b in inner):
            continue
        if best is None or k - t < best[1] - best[0]:
            best = (t, k)
    return best


def _operand_kind(text: str) -> str:
    op = R._operand(text)
    return 'reg' if op is not None and op[0] == 'reg' else 'imm' if op is not None and op[0] == 'imm' else 'mem'


FLAGLESS = frozenset(('mov', 'movzx', 'movsx', 'lea', 'push', 'pop', 'nop', 'fld', 'fst', 'fstp', 'fxch'))


def counter_of(insns: list[Insn], test: int | None) -> str:
    """How the loop's deciding jump is computed: `dec` (a down-counted `dec; jne`), `inc; cmp reg`
    (an up-counted compare), `cmp mem`, `float` (`fnstsw ax; test ah`); the instructions between
    the flags and the jump that leave the flags alone (a spill of the counter) are passed over."""
    if test is None or test == 0:
        return 'none'
    k = test - 1
    while k > 0 and insns[k].mnemonic in FLAGLESS:
        k -= 1
    before = insns[k]
    m = before.mnemonic
    ops = [o.strip() for o in before.op_str.split(',')] if before.op_str else []
    if m in ('dec', 'inc', 'sub', 'add') and ops and ops[0] in R.REG_FAMILY:
        return m
    if m in ('dec', 'inc', 'sub', 'add'):
        return f'{m} mem'
    if m in ('cmp', 'test'):
        if ops and ops[0] == 'ah':
            return 'float'
        text = f'{m} {_operand_kind(ops[1])}' if len(ops) > 1 else m
        # the step: the nearest earlier instruction in the block that writes the compared register
        family = R.REG_FAMILY.get(ops[0]) if ops else None
        lead = ''
        for j in range(k - 1, max(-1, k - 8), -1):
            y = insns[j]
            if y.mnemonic.startswith('j') or y.mnemonic in ('call', 'ret'):
                break
            dest = y.op_str.split(',')[0].strip() if y.op_str else ''
            if family is not None and R.REG_FAMILY.get(dest) == family:
                lead = y.mnemonic
                break
        return f'{lead}; {text}' if lead in ('inc', 'dec', 'add', 'sub') else text
    return m


def cached_constants(insns: list[Insn], t: int, k: int) -> str:
    """The nonzero constants loaded into registers before the loop (`mov ebp, 0x1e0`) that the loop
    reads."""
    regs: dict[str, int] = {}
    for x in insns[:t]:
        ops = [o.strip() for o in x.op_str.split(',')] if x.op_str else []
        if x.mnemonic == 'call':
            for r in ('eax', 'ecx', 'edx'):
                regs.pop(r, None)
            continue
        if not ops or ops[0] not in R.REG_FAMILY or x.mnemonic in ('cmp', 'test', 'push'):
            continue
        fam = R.REG_FAMILY[ops[0]]
        if x.mnemonic == 'mov' and len(ops) == 2 and ops[0] == fam and NUMBER.fullmatch(ops[1]):
            v = int(ops[1], 0) & MASK
            if v and not is_address(v):
                regs[fam] = v
                continue
        regs.pop(fam, None)
    used = set()
    for x in insns[t:k + 1]:
        for r in re.findall(r'\be[a-z]{2}\b', x.op_str):
            if r in regs:
                used.add(regs[r])
    return ' '.join(f'{v:#x}' for v in sorted(used)) or 'none'


def loop_features(insns: list[Insn], t: int, k: int, outer: tuple[int, int] | None = None) -> dict:
    """The features of the loop from insns[t] (its top) to insns[k] (its back edge); `outer`, the
    enclosing loop's (top, back edge), bounds the search for the guard."""
    latch = insns[k]
    feats: dict = {}
    test = None
    if latch.mnemonic == 'jmp':
        prev = insns[k - 1] if k - 1 > t else None
        out = jump_target(prev) if prev is not None and CONDITIONAL.match(prev.mnemonic) else None
        if out is not None and out > latch.address:
            feats['back_edge'] = f'{prev.mnemonic} out; jmp back'
            test = k - 1
        else:
            top = next((i for i in range(t, min(k, t + 8)) if CONDITIONAL.match(insns[i].mnemonic)
                        and (jump_target(insns[i]) or 0) > latch.address), None)
            feats['back_edge'] = 'test at the top; jmp back' if top is not None else 'jmp back'
            test = top
    else:
        feats['back_edge'] = f'{latch.mnemonic} back'
        test = k
        nxt = insns[k + 1] if k + 1 < len(insns) else None
        feats['exit'] = 'jmp out' if nxt is not None and nxt.mnemonic == 'jmp' and \
            (jump_target(nxt) or 0) > nxt.address else 'falls out'
    feats['counter'] = counter_of(insns, test)
    # the guard: the jump that ends the code before the loop's preheader (the straight run that falls
    # into the top), when it skips the loop or enters it at its test
    guard = 'none'
    if feats['back_edge'].startswith('test at the top'):
        guard = 'the top test'
    else:
        lo = outer[0] + 1 if outer else 0
        i = t - 1
        while i >= lo and not (insns[i].mnemonic.startswith('j') or insns[i].mnemonic in ('ret', 'iret')):
            i -= 1
        if i >= lo:
            x = insns[i]
            target = jump_target(x)
            if x.mnemonic == 'jmp':
                if target is not None and insns[t].address < target <= latch.address:
                    guard = 'jmp to the test'
            elif CONDITIONAL.match(x.mnemonic) and target is not None and target > latch.address:
                guard = x.mnemonic
    feats['guard'] = guard
    feats['cached'] = cached_constants(insns, t, k)
    return feats


def prologue(insns: list) -> str:
    """The registers a body saves and the frame it allocates, in order, before its first call or jump."""
    out = []
    for x in insns[:24]:
        if x.mnemonic == 'push' and x.op_str in ('ebx', 'esi', 'edi', 'ebp'):
            out.append(x.op_str)
        elif x.mnemonic == 'sub' and x.op_str.startswith('esp, '):
            out.append(f'frame {int(x.op_str[5:], 0):#x}')
        elif x.mnemonic == 'call' or x.mnemonic.startswith('j'):
            break
    return ' '.join(out)


def loop_shapes(positions: dict[str, list[int]], insns: list[Insn], tree: list[tuple[str, str | None]]) -> dict:
    """Each loop label's features in one listing; `tree` lists (label, parent label) innermost first,
    `positions` gives each label's anchors (its inner loops' included)."""
    where: dict[str, tuple[int, int] | None] = {}
    for label, _ in tree:
        inner = [where[c] for c, p in tree if p == label and where.get(c)]
        where[label] = locate_loop(insns, positions.get(label, []), inner)
    out = {}
    start = insns[0].address if insns else 0
    for label, parent in tree:
        got = where[label]
        if got is None:
            out[label] = None
            continue
        feats = loop_features(insns, *got, where.get(parent) if parent else None)
        feats['at'] = f'+{insns[got[0]].address - start:#x}..+{insns[got[1]].address - start:#x}'
        out[label] = feats
    return out


def branch_shape(positions: dict[str, list[int]], insns: list[Insn]) -> dict | None:
    then, other, after = positions.get('then') or [], positions.get('else') or [], positions.get('after') or []
    if not then or not other:
        return None
    first = 'then' if min(then) < min(other) else 'else'
    lead, second = (then, other) if first == 'then' else (other, then)
    between = [p for p in after if max(lead) < p < min(second)]
    start = insns[0].address
    return {'first': first, 'placement': 'apart' if between else 'adjacent',
            'at': f'then +{insns[min(then)].address - start:#x}, else +{insns[min(other)].address - start:#x}'}


def compare_features(base: dict | None, variant: dict | None, retail: dict | None) -> dict:
    """Per feature the three values and a verdict: `agrees` (the variant has retail's), `supports`
    (the edit gave it retail's), `contradicted` (the edit changed it to something retail does not
    have), `unchanged` (the variant keeps the base's difference) or `differs` (a reported feature
    that does not mark). `base` None compares the variant with retail alone."""
    if retail is None or variant is None:
        return {'verdict': 'unanchored', 'base': base, 'variant': variant, 'retail': retail}
    feats = {}
    for k in sorted((set(variant) & set(retail)) - {'at'}):
        b, v, r = (base or {}).get(k), variant[k], retail[k]
        if v == r:
            verdict = 'supports' if base is not None and b != r and k in MARKING else 'agrees'
        elif k not in MARKING:
            verdict = 'differs'
        elif base is not None and b == v:
            verdict = 'unchanged'
        else:
            verdict = 'contradicted'
        feats[k] = {'base': b, 'variant': v, 'retail': r, 'verdict': verdict}
    bad = [k for k, f in feats.items() if f['verdict'] == 'contradicted']
    good = [k for k, f in feats.items() if f['verdict'] == 'supports']
    verdict = 'contradicted' if bad else 'supported' if good else 'inert' if base is not None else 'agrees'
    if base is None and not bad and any(f['verdict'] != 'agrees' for f in feats.values()):
        verdict = 'differs'
    return {'verdict': verdict, 'contradicted': bad, 'supported': good, 'features': feats,
            'at': {'base': (base or {}).get('at'), 'variant': variant.get('at'), 'retail': retail.get('at')}}


# --------------------------------------------------------------------------
# Variants: which base line each line of a variant comes from
# --------------------------------------------------------------------------

ORIGIN = 0x10000


def encoded_template(base_text: str, sites: list):
    """The template of `sites` rendered over the base text with every character but the newlines
    replaced by a code point that encodes its offset, parsed: rendering an assignment over it records
    where each character of the variant comes from."""
    import tools.sweep_variants as S
    from tools.mutation_search import Template
    encoded = ''.join(c if c == '\n' else chr(ORIGIN + i) for i, c in enumerate(base_text))
    return S.parse_template(Template(encoded, sites).render())


def variant_lines(base_text: str, nodes, assignment: dict) -> tuple[str, list[set[int]]]:
    """The variant text of `assignment` and, per variant line (index 0 is line 1), the base offsets
    of its characters other than white space; `nodes` is encoded_template()'s."""
    import tools.sweep_variants as S
    out = S.render(nodes, assignment)
    text = ''.join(base_text[ord(c) - ORIGIN] if ord(c) >= ORIGIN else c for c in out)
    origins = [{ord(c) - ORIGIN for c in line if ord(c) >= ORIGIN and not base_text[ord(c) - ORIGIN].isspace()}
               for line in out.split('\n')]
    return text, origins


# --------------------------------------------------------------------------
# The checker mutation_search runs on each variant
# --------------------------------------------------------------------------

class Checker:
    """Both checks for the variants of one mutation_search template, built once from the base object;
    check(obj, assignment) gives a compiled variant's verdicts."""

    def __init__(self, scorer, fn, env, text: str, sites: list, base_obj: Path):
        from tools.mutation_search import Analysis, Source
        self.scorer, self.fn, self.env, self.text = scorer, fn, env, text
        self.src = Source(text)
        self.sites = {s.name: s for s in sites}
        self.nodes = encoded_template(text, sites) if sites else None
        self.lock = threading.Lock()
        t = scorer.target
        self.bindings = scorer.bindings or {}
        self.retail = retail_listing(scorer.pe, t.va, t.size)
        self.retail_tables = dict(scorer.retail_tables)
        tokenize(self.retail, self.retail_tables)
        self.retail_flow = Flow(self.retail, self.retail_tables)
        self.base, self.base_tables = object_listing(base_obj, t.symbol, t.va, self.bindings)
        self.base_pairs = aligned_pairs(self.base, self.retail)
        tokenize(self.base, self.base_tables)
        self.slots = slot_map(self.base, self.retail, self.base_pairs, (self.base_tables, self.retail_tables))
        self.base_flow = Flow(self.base, self.base_tables)
        names = relocation_names(base_obj, t.symbol, t.va, self.bindings)
        self.expect = Expectations(env, names, set(Analysis(fn).locals) | set(env.locals))
        self.leaves = statement_leaves(fn, self.src)
        for lf in self.leaves:
            lf.keys = self.expect.keys(lf.exprs, lf.decls)

    # -- groups -------------------------------------------------------------
    def _neighbours(self, stmt, n: int = 2) -> list:
        parent = stmt.parent
        if parent is None or parent.kind != 'block' or stmt not in parent.kids:
            return []
        kids = parent.kids
        i = kids.index(stmt)
        return kids[max(0, i - n):i] + kids[i + 1:i + 1 + n]

    def order_groups(self, site):
        """(first group, second group, context) leaves of an order edit: the edit runs the second
        group before the first (or the first after the second); the context's leaves claim their
        own operations."""
        refs = site.refs or {}
        within = lambda s: leaves_within(self.leaves, s)        # noqa: E731
        if site.kind == 'swap':
            a, b = refs.get('a'), refs.get('b')
            if a is None or b is None:
                return None
            context = [lf for s in self._neighbours(a) + self._neighbours(b) if s is not a and s is not b
                       for lf in within(s)]
            return within(a), within(b), context
        if site.kind == 'fold':
            decl, mid, use = refs.get('decl'), refs.get('mid') or [], refs.get('use')
            if decl is None or use is None:
                return None
            g1 = [lf for lf in self.leaves if lf.stmt is decl]
            g2 = [lf for s in mid for lf in within(s)] or within(use)
            context = [lf for s in self._neighbours(decl) for lf in within(s)] + within(use)
            return g1, g2, [lf for lf in context if lf not in g1 and lf not in g2]
        if site.kind == 'introduce':
            stmt, expr = refs.get('stmt'), refs.get('expr')
            own = [lf for lf in self.leaves if lf.stmt is stmt]
            if not own or expr is None:
                return None
            lf = own[0]
            moved = Leaf(stmt, lf.lines, [expr])
            moved.keys = self.expect.keys([expr])
            rest = Leaf(stmt, lf.lines, lf.exprs, lf.decls)
            rest.keys = self.expect.keys(lf.exprs, lf.decls, skip=expr)
            context = [x for s in self._neighbours(stmt) for x in within(s)]
            return [moved], [rest], context
        if site.kind == 'declplace':
            decl, holder = refs.get('decl'), refs.get('holder')
            if decl is None or holder is None:
                return None
            g1 = [lf for lf in self.leaves if lf.stmt is decl]
            lo, hi = self.src.line(decl.end - 1), self.src.line(holder.start)
            g2 = [lf for lf in self.leaves if lf not in g1 and min(lf.lines) > lo and max(lf.lines) < hi]
            return g1, g2, []
        return None

    def shape_groups(self, site):
        """('loop', tree, {leaf: label}) or ('branch', None, {leaf: label})."""
        refs = site.refs or {}
        if site.kind == 'loop':
            loop = refs.get('loop')
            if loop is None:
                return None
            tree, labels = [], {}

            def nearest(s, kinds=('for', 'while', 'do')):
                p = s.parent
                while p is not None and p.kind not in kinds:
                    p = p.parent
                return p

            def leaves_loop(stmt, s) -> bool:
                """Whether `stmt` lies in a block that leaves loop `s` at its end (a `break` of `s`, a
                `return` or a `goto`): VC6 lays such a block out after the loop, off its back edge."""
                p = stmt
                while p is not None and p is not s:
                    block = p.parent
                    if block is not None and block.kind == 'block' and block.kids:
                        last = block.kids[-1]
                        if last.kind in ('return', 'goto') or \
                                (last.kind == 'break' and nearest(last, ('for', 'while', 'do', 'switch')) is s):
                            return True
                    p = block
                return False

            def visit(s, label, parent):
                tree.append((label, parent))
                for lf in leaves_within(self.leaves, s):
                    if lf.stmt is not s and nearest(lf.stmt) is s:
                        labels[lf] = label + ('~' if leaves_loop(lf.stmt, s) else '')
                n = 0
                for c in s.walk():
                    if c is not s and c.kind in ('for', 'while', 'do') and nearest(c) is s:
                        n += 1
                        visit(c, f'{label}.{n}', label)
            visit(loop, 'L', None)
            return 'loop', list(reversed(tree)), labels
        if site.kind == 'invert':
            s = refs.get('if')
            if s is None or len(s.kids) != 2:
                return None
            labels = {lf: 'then' for lf in leaves_within(self.leaves, s.kids[0])}
            labels.update({lf: 'else' for lf in leaves_within(self.leaves, s.kids[1])})
            last = self.src.line(s.end - 1)
            labels.update({lf: 'after' for lf in [lf for lf in self.leaves if min(lf.lines) > last][:6]})
            return 'branch', None, labels
        return None

    # -- listings -------------------------------------------------------------
    def variant_listing(self, obj: Path, assignment: dict):
        """The variant's instructions with tokens (its frame slots renamed to the base's through the
        instructions outside the edited lines), its Flow, and the base lines of each variant line."""
        t = self.scorer.target
        insns, tables = object_listing(obj, t.symbol, t.va, self.bindings)
        base_lines = None
        if self.nodes is not None:
            _, origins = variant_lines(self.text, self.nodes, assignment)
            base_lines = [frozenset(self.src.line(o) for o in got) for got in origins]
        edited = set()
        for name, k in assignment.items():
            site = self.sites.get(name)
            if k and site is not None:
                edited |= set(range(site.first_line, site.last_line + 1))

        def outside(x, lines):
            if x.line is None:
                return True
            got = frozenset([x.line]) if lines is None else \
                (lines[x.line - 1] if 0 < x.line <= len(lines) else frozenset())
            return not (got & edited)
        pairs = [(i, j) for i, j in aligned_pairs(insns, self.base)
                 if outside(insns[i], base_lines) and outside(self.base[j], None)]
        renamed = slot_map(insns, self.base, pairs, (tables, self.base_tables))
        tokenize(insns, tables, lambda s: renamed.get(s, ('variant',) + s))
        return insns, Flow(insns, tables), base_lines

    def _attribute(self, insns, leaves: list[Leaf], base_lines=None, flow: Flow | None = None) -> list[int]:
        """Owners over the leaves' lines; base_lines maps a variant line to the base lines it comes
        from (None: `insns` are the base's); `flow` gives the blocks (the base's by default)."""
        def lines_of(line):
            if base_lines is None:
                return frozenset([line])
            return base_lines[line - 1] if 0 < line <= len(base_lines) else frozenset()
        flow = flow or (self.base_flow if insns is self.base else None)
        return attribute(insns, leaves, lines_of, flow.block if flow is not None else None)

    # -- the checks -----------------------------------------------------------
    def order(self, site, variant, flow, base_lines) -> dict:
        groups = self.order_groups(site)
        if groups is None:
            return {'verdict': 'unanchored', 'note': 'no statements to compare'}
        g1, g2, context = groups
        if not g1 or not g2:
            return {'verdict': 'unanchored', 'note': 'a group without statements'}
        labelled = [(lf, None) for lf in context] + [(lf, 'B') for lf in g2] + [(lf, 'A') for lf in g1]
        for lf, label in labelled:
            lf.label = label
        group = list(dict.fromkeys(lf for lf, _ in labelled))
        try:
            region = self._attribute(self.base, group)
            if not region:
                return {'verdict': 'unanchored', 'note': 'no instructions on the statements\' lines'}
            windows = window(self.base_pairs, min(region), max(region), len(self.base), len(self.retail))
            self._attribute(variant, group, base_lines, flow)
            return classify_order(self.base, variant, self.retail,
                                  Counterparts(self.base, self.retail, self.base_pairs, windows, self.slots),
                                  (self.base_flow, flow, self.retail_flow))
        finally:
            for lf in group:
                lf.label = None

    def shape(self, site, variant, base_lines, compare_base: bool = True, flow: Flow | None = None) -> dict:
        got = self.shape_groups(site)
        if got is None:
            return {'verdict': 'unanchored', 'note': 'no statement'}
        kind, tree, labels = got
        group = list(labels)
        for lf, label in labels.items():
            lf.label = label
        try:
            region = self._attribute(self.base, group)
            if not region:
                return {'verdict': 'unanchored', 'note': 'no instructions on the statements\' lines'}
            windows = window(self.base_pairs, min(region), max(region), len(self.base), len(self.retail))
            cp = Counterparts(self.base, self.retail, self.base_pairs, windows, self.slots)
            names = sorted(set(labels.values()))

            def inside(label):
                return [x for x in names if x == label or x.startswith(label + '.')] if kind == 'loop' else [label]

            base_pos, retail_pos = {}, {}
            for label in names:
                ours = inside(label)
                base_pos[label] = sorted({i for i, x in enumerate(self.base) for o in x.owners if o in ours})
                retail_pos[label] = sorted({j for i, x in enumerate(self.base) for tok, o in zip(x.tokens, x.owners)
                                            if o in ours for j in [cp.of(i, tok)] if j is not None})
            self._attribute(variant, group, base_lines, flow)
            var_pos = {label: sorted({i for i, x in enumerate(variant) for o in x.owners if o in inside(label)})
                       for label in names}
        finally:
            for lf in group:
                lf.label = None
        pro = {'base': prologue(self.base), 'variant': prologue(variant), 'retail': prologue(self.retail)}
        if kind == 'loop':
            b = loop_shapes(base_pos, self.base, tree)
            v = loop_shapes(var_pos, variant, tree)
            r = loop_shapes(retail_pos, self.retail, tree)
            loops = {label: compare_features(b.get(label) if compare_base else None, v.get(label), r.get(label))
                     for label, _ in reversed(tree)}
            bad = [f'{label} {k}' for label, c in loops.items() for k in c.get('contradicted', [])]
            good = [f'{label} {k}' for label, c in loops.items() for k in c.get('supported', [])]
            verdicts = {c['verdict'] for c in loops.values()}
            verdict = 'contradicted' if bad else 'unanchored' if verdicts == {'unanchored'} else \
                'supported' if good else 'differs' if 'differs' in verdicts else \
                'inert' if compare_base else 'agrees'
            return {'verdict': verdict, 'contradicted': bad, 'supported': good, 'loops': loops, 'prologue': pro}
        c = compare_features(branch_shape(base_pos, self.base) if compare_base else None,
                             branch_shape(var_pos, variant), branch_shape(retail_pos, self.retail))
        c['prologue'] = pro
        return c

    @staticmethod
    def applies(site, choice: int) -> bool:
        if site.kind in SHAPE_KINDS:
            return True
        if site.kind == 'declplace':
            return bool((site.refs or {}).get('holder')) and choice == 1
        return site.kind in ORDER_KINDS

    def check(self, obj: Path, assignment: dict) -> dict:
        """{'order': {site: verdict}, 'shape': {site: verdict}, 'contradicted': [sites]}."""
        edits = [(self.sites[n], k) for n, k in sorted(assignment.items()) if k and n in self.sites]
        edits = [(s, k) for s, k in edits if self.applies(s, k)]
        out: dict = {'order': {}, 'shape': {}, 'contradicted': []}
        if not edits:
            return out
        variant, flow, base_lines = self.variant_listing(obj, assignment)
        with self.lock:
            for site, _ in edits:
                if site.kind in SHAPE_KINDS:
                    got = out['shape'][site.name] = self.shape(site, variant, base_lines, flow=flow)
                else:
                    got = out['order'][site.name] = self.order(site, variant, flow, base_lines)
                if got['verdict'] == 'contradicted':
                    out['contradicted'].append(site.name)
        return out


def summary(check: dict | None) -> str:
    """One line for a variant's checks: each checked edit's verdict and retail offsets or features."""
    if not check:
        return ''
    out = []
    for name, got in (check.get('order') or {}).items():
        out.append(f'{name} order {got["verdict"]}' + (f' {" ".join(got.get("offsets", [])[:4])}'
                                                        if got.get('offsets') else ''))
    for name, got in (check.get('shape') or {}).items():
        feats = got.get('contradicted') or got.get('supported') or []
        out.append(f'{name} shape {got["verdict"]}' + (f' ({", ".join(feats)})' if feats else ''))
    return '; '.join(out)


def _reading(got: dict) -> str:
    """Retail's order of the two groups' operations whatever the variant compiled to: `the base's`
    (the first group's first), `the variant's`, or mixed by class."""
    order = got.get('retail_order')
    if not order:
        return ''
    if order == 'mixed':
        classes = ', '.join(f'{k} the {v}\'s' if v in ('base', 'variant') else f'{k} {v}'
                            for k, v in (got.get('retail_orders') or {}).items())
        return f'; retail\'s order of the statements: mixed ({classes})'
    return f'; retail\'s order of the statements: the {order}\'s'


def details(check: dict | None) -> list[str]:
    """The evidence lines of a variant's checks."""
    out = []
    for name, got in ((check or {}).get('order') or {}).items():
        counts = ', '.join(f'{k} {v["supports"]}+/{v["contradicts"]}-' for k, v in (got.get('counts') or {}).items())
        out.append(f'{name}: order {got["verdict"]}' + (f' ({counts})' if counts else '') + _reading(got)
                   + (f' - {got["note"]}' if got.get('note') else ''))
        out += [f'    {e}' for e in got.get('evidence', [])]
    for name, got in ((check or {}).get('shape') or {}).items():
        out.append(f'{name}: shape {got["verdict"]}' + (f' - {got["note"]}' if got.get('note') else ''))
        sections = list((got.get('loops') or {}).items()) if 'loops' in got else [('if/else', got)]
        for label, c in sections:
            if c.get('verdict') == 'unanchored' or 'features' not in c:
                out.append(f'    {label}: unanchored')
                continue
            feats = '; '.join(f'{k} {f["variant"]}' + ('' if f['verdict'] in ('agrees', 'supports') else
                                                         f' (retail {f["retail"]}, {f["verdict"]})')
                              for k, f in c['features'].items())
            out.append(f'    {label} {c["at"]["variant"]} (retail {c["at"]["retail"]}): {feats}')
        pro = got.get('prologue') or {}
        if pro and pro.get('variant') != pro.get('retail'):
            out.append(f'    prologue {pro.get("variant")!r} (retail {pro.get("retail")!r})')
    return out


# --------------------------------------------------------------------------
# Command line: the loops and branches of one spelling of a unit against retail
# --------------------------------------------------------------------------

def _parents(s):
    p = s.parent
    while p is not None:
        yield p
        p = p.parent


def unit_shapes(spec: str, source: Path | None, vc6_root: str, exe: str, jobs: int = 1,
                out_dir: Path | None = None) -> dict:
    """Every outermost loop's and every if/else's features in a compile of the unit (or of `source`
    in its place, into `out_dir`) against retail's."""
    import tools.mutation_search as M
    from tools.function_registry import function_name
    target = M.resolve_target(spec)
    scorer = M.Scorer(target, vc6_root, exe, jobs)
    text, newline = M.read_unit(source or target.unit)
    qualified = function_name(target.symbol)
    out_dir = out_dir or ROOT / 'work/variant-checks' / f'{target.va:08x}'
    obj, err = scorer.compile(text, out_dir, newline)
    if obj is None:
        raise SystemExit(f'does not compile: {err}')
    scored = scorer.score(obj, base=True)
    _, lo, _ = M.divergence_lines(scorer, obj)
    local_types, layouts, returns = M.load_types(obj, qualified)
    fn = M.parse_function(text, qualified, M.known_types(text, layouts), line=lo or None)
    env = M.TypeEnv(fn, local_types, layouts, returns)
    checker = Checker(scorer, fn, env, text, [], obj)
    report = {'function': qualified, 'va': f'0x{target.va:08x}', 'strict': [scored['matching'], scored['compared']],
              'census': scored['census'], 'loops': [], 'branches': [],
              'prologue': {'built': prologue(checker.base), 'retail': prologue(checker.retail)}}
    for s in fn.body.walk():
        if s.kind in ('for', 'while', 'do') and not any(p.kind in ('for', 'while', 'do') for p in _parents(s)):
            got = checker.shape(M.Site('loop', [], '', refs={'loop': s}), checker.base, None, compare_base=False)
            report['loops'].append({'line': checker.src.line(s.start), 'kind': s.kind, **got})
        elif s.kind == 'if' and len(s.kids) == 2 and s.kids[1].kind != 'if':
            got = checker.shape(M.Site('invert', [], '', refs={'if': s}), checker.base, None, compare_base=False)
            report['branches'].append({'line': checker.src.line(s.start), **got})
    return report


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0],
                                 formatter_class=argparse.RawDescriptionHelpFormatter, epilog=__doc__)
    ap.add_argument('function', help='retail VA (0x...) or decorated symbol')
    ap.add_argument('--source', type=Path, help='another spelling of the unit to compile in its place')
    ap.add_argument('--exe', default=os.environ.get('MCM2_EXE', str(ROOT / 'work/game/mcm2.exe')))
    ap.add_argument('--vc6-root', default=os.environ.get('VC6_ROOT'))
    a = ap.parse_args(argv)
    if not a.vc6_root:
        raise SystemExit('set VC6_ROOT or pass --vc6-root')
    rep = unit_shapes(a.function, a.source, a.vc6_root, a.exe)
    print(f'{rep["function"]} {rep["va"]}: strict {rep["strict"][0]}/{rep["strict"][1]}, census {rep["census"]:.4f}; '
          f'prologue {rep["prologue"]["built"]!r} (retail {rep["prologue"]["retail"]!r})')
    for lp in rep['loops']:
        print(f'  {lp["kind"]} loop at line {lp["line"]}: {lp["verdict"]}')
        for line in details({'shape': {'': lp}})[1:]:
            if not line.lstrip().startswith('prologue'):
                print(f'  {line}')
    for br in rep['branches']:
        if br['verdict'] == 'unanchored':
            continue
        print(f'  if/else at line {br["line"]}: {br["verdict"]}')
        for line in details({'shape': {'': br}})[1:]:
            if not line.lstrip().startswith('prologue'):
                print(f'  {line}')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
