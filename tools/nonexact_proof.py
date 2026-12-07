#!/usr/bin/env python3
"""Behaviour proof for every nonexact linked body: its emu case, both control words, probes, a mutation.

An accepted near miss needs a behaviour proof (docs/ROADMAP.md, "Accepted near miss", item 4):
its emu case passes at fpcw 0x27f and 0x7f with at least 800 cases, every probe address is
reached, and a planted mutation is caught. This tool checks the three for every nonexact row of
a strict linked census (tools/linked_accuracy.py: score below 1.0, retail extent of at least
--min-size bytes). docs/NONEXACT_PROOF.md describes the mapping rule and the mutation design.

Mapping: a case module in tools/emu_cases covers a row when its RETAIL_VA is the row's VA
(``entry``), when the row's linked symbol or a name the linker put at the same address is in its
PREFER_OBJECT (``callee``: the candidate run calls the object's copy, the retail run retail's), or
when config/nonexact_proof.json lists it for the row (``override``). The body under test must be
the census row's: the case's SOURCE object is the row's object and the body's symbol sits at the
row's linked address in the build's map.

Runs: each case runs as tools/emu_diff.py runs it (same seed, case list, stubs and tolerances) at
every control word it declares. A case that leaves out 0x27f or 0x7f is respected and recorded;
the gap passes only when neither the retail body nor the candidate body has an x87 instruction.
Every declared PROBES address must be reached by a retail run; a callee row also needs its retail
entry reached and every row needs the candidate's copy of the body executed. A run where both
bodies fault the same way (same calls and writes) and only ESP, EAX or EDX differ, by exactly the
difference of the entry prologues' locals, counts as agreement and is noted (``ff``); so does a run
where both bodies run past the instruction limit with the same calls up to the cut-off (``lp``).

Mutation: the candidate's copy of the body is patched in the placed image, one machine-code site
at a time (a conditional jump inverted, an x87 add/mul, sub/subr or div/divr swapped, an integer
add/sub swapped, a compare or store immediate changed, a memory operand moved to the neighbouring
dword field), chosen from the sites a traced run
executed. The mutant replays the proof's inputs until one differs from retail; up to --mutants
sites are tried. Agreement and a caught mutant are behavioural evidence for the inputs tried, not
a proof of equivalence.

    python tools/nonexact_proof.py [--report work/la/report.json] [--build DIR] [--only VA] [-j 4]

Without --report the census is computed from --build (default: the newest game build), whose
objects are the candidates either way. Writes work/nonexact-proof/report.{json,md} (ignored).
Exits 0 only when every row with a case has a proof; rows without a case fail the run unless
--allow-missing is given.
"""
from __future__ import annotations

import argparse
import copy
import hashlib
import json
import os
import random
import re
import sys
import time
import traceback
from concurrent.futures import ProcessPoolExecutor, as_completed
from dataclasses import dataclass, field
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

from tools import emu_diff  # noqa: E402

REQUIRED_FPCWS = (0x027f, 0x007f)
DEFAULT_CONFIG = ROOT / 'config' / 'nonexact_proof.json'
DEFAULT_OUT = ROOT / 'work' / 'nonexact-proof'
MIN_SIZE = 32
MIN_CASES = 800
TRACE_CASES = 32
MUTANTS = 3
DEFAULT_MAX_INSNS = 20_000_000      # emu_diff's instruction limit for a case without MAX_INSNS


def va_key(value) -> str:
    """'0x00461e60' for 0x461e60, '0x461e60' or '461e60'."""
    if isinstance(value, str):
        value = int(value, 16)
    return '0x%08x' % value


def short_name(symbol: str) -> str:
    """Class::Method for a decorated name (display only)."""
    if not symbol.startswith('?'):
        return symbol.lstrip('_')
    special = {'0': 'ctor', '1': 'dtor'}
    if symbol.startswith('??') and len(symbol) > 2 and symbol[2] in special:
        parts = symbol[3:].split('@@')[0].split('@')
        return '::'.join(reversed(parts)) + '::' + special[symbol[2]]
    parts = symbol[1:].split('@@')[0].split('@')
    return '::'.join(reversed([p for p in parts if p]))


# ---------------------------------------------------------------- census rows

def nonexact_rows(rows: list[dict], min_size: int = MIN_SIZE) -> list[dict]:
    """Census rows below a strict 1.0 whose retail extent is at least ``min_size`` bytes, by VA."""
    out = [r for r in rows if r.get('score', 1.0) < 1.0 and r.get('retail_bytes', 0) >= min_size]
    return sorted(out, key=lambda r: int(r['retail_va'], 16))


def scored_symbol(row: dict) -> str:
    """The linked symbol whose body the census compared (a forwarder's ``via`` target if any)."""
    return row['via'][-1] if row.get('via') else row['symbol']


def map_aliases(map_text: str) -> tuple[dict, dict]:
    """(symbol -> linked VA, linked VA -> [(symbol, object)]) from a VC6 map's code symbols."""
    from tools.linked_accuracy import parse_functions
    addr, at = {}, {}
    for va, symbol, obj in parse_functions(map_text):
        addr.setdefault(symbol, va)
        at.setdefault(va, []).append((symbol, obj))
    return addr, at


# ---------------------------------------------------------------- case modules

FPCWS_COMMENT = re.compile(r'^FPCWS\s*=[^#\n]*#\s*(.+?)\s*$', re.M)


@dataclass
class CaseInfo:
    name: str
    path: str
    retail_va: int
    symbol: str
    source: str
    prefer_object: tuple = ()
    fpcws: tuple | None = None      # declared FPCWS; None means emu_diff's default
    fpcw_note: str = ''             # the comment on the FPCWS line ("integer only")
    probes: dict = field(default_factory=dict)
    error: str = ''
    max_insns: int | None = None    # a case's own MAX_INSNS (it runs long)

    @property
    def object_name(self) -> str:
        return Path(self.source).with_suffix('.obj').name


def case_info(path: Path) -> CaseInfo:
    try:
        module = emu_diff.load_case(str(path))
        text = path.read_text(encoding='utf-8')
        note = FPCWS_COMMENT.search(text)
        fpcws = getattr(module, 'FPCWS', None)
        return CaseInfo(path.stem, str(path), int(module.RETAIL_VA), str(module.SYMBOL), str(module.SOURCE),
                        tuple(sorted(getattr(module, 'PREFER_OBJECT', ()))),
                        tuple(fpcws) if fpcws else None, note.group(1) if note else '',
                        dict(getattr(module, 'PROBES', {})), max_insns=getattr(module, 'MAX_INSNS', None))
    except Exception as e:  # a broken module is reported, not fatal
        return CaseInfo(path.stem, str(path), -1, '', '', error=f'{type(e).__name__}: {e}')


def case_index(cases_dir: Path = emu_diff.CASES_DIR) -> dict[str, CaseInfo]:
    return {p.stem: case_info(p) for p in sorted(Path(cases_dir).glob('*.py')) if p.stem != '__init__'}


# ---------------------------------------------------------------- mapping

@dataclass
class Coverage:
    case: str
    how: str        # entry, callee, override
    body: str       # object symbol (exact or unique substring) of the body under test
    note: str = ''


def load_config(path: Path | None) -> dict:
    if path is None or not Path(path).is_file():
        return {}
    return json.loads(Path(path).read_text(encoding='utf-8'))


def map_rows(rows: list[dict], cases: dict[str, CaseInfo], config: dict | None = None,
             aliases: dict[str, list[str]] | None = None) -> dict[str, list[Coverage]]:
    """Row VA key -> the cases that cover it (see the module docstring for the rule).

    ``aliases`` maps a row's scored symbol to every symbol linked at its address.
    """
    by_va: dict[int, list[CaseInfo]] = {}
    for info in cases.values():
        if not info.error:
            by_va.setdefault(info.retail_va, []).append(info)
    overrides = {va_key(k): v for k, v in (config or {}).get('rows', {}).items()}
    out: dict[str, list[Coverage]] = {}
    for row in rows:
        key = va_key(row['retail_va'])
        va = int(key, 16)
        symbol = scored_symbol(row)
        names = set((aliases or {}).get(symbol, ())) | {symbol}
        found: list[Coverage] = []
        for info in by_va.get(va, ()):
            found.append(Coverage(info.name, 'entry', info.symbol))
        for info in cases.values():
            hit = sorted(names & set(info.prefer_object))
            if hit and not info.error and info.retail_va != va:
                found.append(Coverage(info.name, 'callee', hit[0]))
        spec = overrides.get(key, {})
        for entry in spec.get('cases', ()):
            entry = {'case': entry} if isinstance(entry, str) else dict(entry)
            if entry['case'] in cases and all(c.case != entry['case'] for c in found):
                found.append(Coverage(entry['case'], 'override', entry.get('symbol') or symbol,
                                      entry.get('note', spec.get('note', ''))))
        excluded = set(spec.get('exclude', ()))
        out[key] = [c for c in found if c.case not in excluded]
    return out


# ---------------------------------------------------------------- outcomes

def digest(outcome) -> bytes:
    return hashlib.blake2b(repr(outcome).encode('utf-8', 'backslashreplace'), digest_size=16).digest()


FRAME_REGISTERS = ('eax', 'edx', 'esp')


def fault_frame_agrees(a: tuple, b: tuple, delta: int) -> bool:
    """Retail outcome ``a`` and candidate outcome ``b`` fault the same way at the same depth of
    frames that differ in size by ``delta`` (candidate locals minus retail locals, nonzero).

    The status and fault, the call log, the written memory, the saved registers and the x87 top
    are equal; ESP at the fault differs by exactly ``delta`` (the frame-size artefact), and EAX
    and EDX are equal or differ by ``delta`` too (an address in the frame). Anything else, or a
    run that returns, is not covered."""
    if not delta or a[0] != 'fault' or b[0] != 'fault' or len(a) != len(b) or a[1] != b[1]:
        return False
    esp = False
    for x, y in zip(a[2:], b[2:]):
        if x == y:
            continue
        if not (isinstance(x, tuple) and isinstance(y, tuple) and len(x) == 2 and len(y) == 2
                and x[0] == y[0] and x[0] in FRAME_REGISTERS
                and isinstance(x[1], int) and isinstance(y[1], int)):
            return False
        if (x[1] - y[1]) & 0xffffffff != delta & 0xffffffff:
            return False
        esp |= x[0] == 'esp'
    return esp


def limit_prefix_agrees(a: tuple, b: tuple) -> bool:
    """Both runs stop at the instruction limit, and the shorter call log is a nonempty prefix of
    the longer: the bodies made the same calls (targets, arguments, pointees) up to the cut-off,
    which lands at another point of the loop in each because their instruction counts differ.
    Registers and written memory at the cut-off are not compared."""
    if a[0] != 'limit' or b[0] != 'limit':
        return False
    ca, cb = _call_log(a), _call_log(b)
    if ca is None or cb is None:
        return False
    short, long_ = (ca, cb) if len(ca) <= len(cb) else (cb, ca)
    return bool(short) and tuple(long_[:len(short)]) == tuple(short)


def _call_log(outcome: tuple):
    for x in outcome[1:]:
        if isinstance(x, tuple) and len(x) == 2 and x[0] == 'calls':
            return x[1]
    return None


def classify(a: tuple, b: tuple, tol: tuple, delta: int = 0) -> tuple[str, int]:
    """'agree', 'within' (the case's FLOAT_ULPS tolerance), 'fault-frame' (both fault; registers
    differ only by the entry frame-size ``delta``, see fault_frame_agrees), 'limit-prefix' (both
    stop at the instruction limit with the same calls up to the cut-off, see limit_prefix_agrees)
    or 'mismatch'. The first two are emu_diff.run_diff's agreement; emu_diff counts the other
    two as mismatches."""
    if a == b:
        return 'agree', 0
    close = emu_diff.outcomes_within_ulps(a, b, *tol)
    if close is not None:
        return 'within', close
    if fault_frame_agrees(a, b, delta):
        return 'fault-frame', 0
    if limit_prefix_agrees(a, b):
        return 'limit-prefix', 0
    return 'mismatch', 0


# ---------------------------------------------------------------- body under test

LEGACY_PREFIXES = frozenset((0x26, 0x2e, 0x36, 0x3e, 0x64, 0x65, 0x66, 0x67, 0xf0, 0xf2, 0xf3))
PAD = ('int3', 'nop')


class BodyError(RuntimeError):
    pass


@dataclass
class Body:
    name: str
    start: int          # placed address
    size: int
    code: bytes
    insns: list         # capstone instructions (detail on), jump tables and padding dropped
    reloc: bytes        # 1 where a relocation field lies, per body byte
    frame: bool         # push ebp; mov ebp, esp

    def relocated(self, address: int, size: int) -> bool:
        lo = address - self.start
        return any(self.reloc[lo:lo + size])


def decode(code: bytes, address: int) -> list:
    import capstone
    from tools.linked_accuracy import drop_tables
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.detail = True
    insns = drop_tables(list(md.disasm(code, address)))
    while insns and insns[-1].mnemonic in PAD:
        insns.pop()
    return insns


def body_from_code(name: str, code: bytes, start: int, reloc: bytes | None = None) -> Body:
    reloc = bytes(reloc) if reloc is not None else bytes(len(code))
    return Body(name, start, len(code), code, decode(code, start), reloc, code[:3] == b'\x55\x8b\xec')


def locate_body(placement, obj, query: str) -> Body:
    """The candidate's placed copy of ``query``; BodyError when the candidate never runs it."""
    from mcm2tool.coff import CoffError, relocation_mask
    try:
        sym = obj.find_symbol(query)
    except CoffError as e:
        raise BodyError(f'body symbol: {e}') from e
    bound = placement.resolved.get(sym.name)
    if bound is not None:
        raise BodyError(f'{sym.name} resolves to retail {bound[1]:#x} ({bound[0]}), so the candidate run '
                        'executes retail code there')
    if sym.section_number not in placement.section_at:
        raise BodyError(f'{sym.name} is not placed: the candidate entry never references it')
    _, size, relocs = obj.symbol_extent(sym)
    start = placement.section_at[sym.section_number] + sym.value
    at = start - placement.base
    code = bytes(placement.blob[at:at + size])
    return body_from_code(sym.name, code, start, relocation_mask(obj, sym, size, relocs))


def locals_size(insns) -> int:
    """Bytes a VC6 prologue reserves for locals: ``sub esp, N`` (after an optional ``push ebp;
    mov ebp, esp``), ``mov eax, N; call __chkstk`` for large frames, or ``push ecx`` for four
    bytes; 0 for any other start. Register saves are not counted (VC6 interleaves them with the
    body), so bodies that save different registers get no frame delta."""
    k = 2 if [(i.mnemonic, i.op_str) for i in insns[:2]] == [('push', 'ebp'), ('mov', 'ebp, esp')] else 0
    if k >= len(insns):
        return 0
    ins = insns[k]
    if (ins.mnemonic, ins.op_str) == ('push', 'ecx'):
        return 4
    size = ''
    if ins.mnemonic == 'sub' and ins.op_str.startswith('esp, '):
        size = ins.op_str[5:]
    elif ins.mnemonic == 'mov' and ins.op_str.startswith('eax, ') and k + 1 < len(insns) \
            and insns[k + 1].mnemonic == 'call':
        size = ins.op_str[5:]
    try:
        return int(size, 0)
    except ValueError:      # no size, or a register or memory operand
        return 0


def x87_count(insns) -> int:
    return sum(1 for i in insns if i.mnemonic.startswith('f'))


def retail_x87(pe, va: int, size: int) -> int:
    from tools.linked_accuracy import body
    return x87_count(body(pe, va, size))


def placed_code_x87(placement, obj) -> int:
    """x87 instructions in every code section the candidate placed (the body and the object's own
    helpers it calls; retail callees run in both runs, so they cannot tell the bodies apart)."""
    total = 0
    for number, address in placement.section_at.items():
        sec = obj.section(number)
        if not sec.characteristics & 0x20:
            continue
        at = address - placement.base
        total += x87_count(decode(bytes(placement.blob[at:at + sec.raw_size]), address))
    return total


# ---------------------------------------------------------------- mutation sites

JCC = ('jo', 'jno', 'jb', 'jae', 'je', 'jne', 'jbe', 'ja', 'js', 'jns', 'jp', 'jnp', 'jl', 'jge', 'jle', 'jg')
# Operator classes in the order mutants are planned: a branch the traced runs took both ways,
# x87 arithmetic, integer add/sub, a compare immediate, a branch taken one way, a store immediate,
# and last the field a memory operand addresses (for bodies that only move data and call).
CLASS_ORDER = ('branch2', 'x87', 'int', 'cmp', 'branch1', 'store', 'disp')


@dataclass
class Site:
    address: int                   # instruction address in the placed candidate
    op: str                        # branch, x87, int, cmp, store, disp
    patch: tuple                   # ((address, new byte), ...)
    before: str
    after: str = ''
    cc: int | None = None          # condition code of a branch

    def describe(self, body: Body) -> str:
        return f'+{self.address - body.start:#x}: {self.before} -> {self.after}'


def condition(cc: int, eflags: int) -> bool:
    """Whether a jcc with condition code ``cc`` (low nibble of its opcode) jumps under ``eflags``."""
    cf, pf, zf = eflags & 1, (eflags >> 2) & 1, (eflags >> 6) & 1
    sf, of = (eflags >> 7) & 1, (eflags >> 11) & 1
    value = (of, cf, zf, cf | zf, sf, pf, sf ^ of, zf | (sf ^ of))[cc >> 1]
    return bool(value) != bool(cc & 1)


def _frame_register(code: int, frame: bool) -> bool:
    """A ModRM register number that is esp (or ebp in an ebp-framed body)."""
    return code == 4 or (frame and code == 5)


def _displacement_site(full, raw: bytes, body: Body):
    """A memory operand ``[reg + disp8]`` moved one dword field (disp ^ 4), unless the base is esp
    (or ebp in an ebp-framed body): a read or write of the wrong field."""
    from capstone import x86
    if full.disp_size != 1:
        return None
    mem = [o for o in full.operands if o.type == x86.X86_OP_MEM]
    if len(mem) != 1 or mem[0].mem.base == x86.X86_REG_INVALID:
        return None
    base = full.reg_name(mem[0].mem.base)
    pos = full.disp_offset
    if base == 'esp' or (body.frame and base == 'ebp') or body.relocated(full.address + pos, 1):
        return None
    return 'disp', ((full.address + pos, raw[pos] ^ 4),), None


def mutation_sites(body: Body) -> list[Site]:
    """Every site in the body where one of the operators applies (see CLASS_ORDER)."""
    import capstone
    from capstone import x86
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    detail = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    detail.detail = True
    sites = []
    for ins in body.insns:
        raw = bytes(ins.bytes)
        at = ins.address
        k = 0
        while k < len(raw) - 1 and raw[k] in LEGACY_PREFIXES:
            k += 1
        op = raw[k]
        modrm = raw[k + 1] if k + 1 < len(raw) else 0
        mod, reg, rm = modrm >> 6, (modrm >> 3) & 7, modrm & 7
        text = f'{ins.mnemonic} {ins.op_str}'.strip()
        found = None
        if 0x70 <= op <= 0x7f:
            found = ('branch', ((at + k, op ^ 1),), op & 0xf)
        elif op == 0x0f and 0x80 <= modrm <= 0x8f:
            found = ('branch', ((at + k + 1, modrm ^ 1),), modrm & 0xf)
        elif (op in (0xd8, 0xdc, 0xde) or (op == 0xda and mod != 3)) and reg in (0, 1, 4, 5, 6, 7):
            found = ('x87', ((at + k + 1, modrm ^ 0x08),), None)        # add<->mul, sub<->subr, div<->divr
        elif op in (0x00, 0x01, 0x02, 0x03, 0x28, 0x29, 0x2a, 0x2b):
            wide = op & 1
            if not (wide and (_frame_register(reg, body.frame)
                              or (mod == 3 and _frame_register(rm, body.frame)))):
                found = ('int', ((at + k, op ^ 0x28),), None)
        elif op in (0x04, 0x05, 0x2c, 0x2d):
            found = ('int', ((at + k, op ^ 0x28),), None)
        elif op in (0x80, 0x81, 0x83) and reg in (0, 5):
            if not (mod == 3 and _frame_register(rm, body.frame)):
                found = ('int', ((at + k + 1, modrm ^ 0x28),), None)
        elif (op in (0x80, 0x81, 0x83) and reg == 7) or op in (0x3c, 0x3d):
            size = 1 if op in (0x80, 0x83, 0x3c) else (2 if 0x66 in raw[:k] else 4)
            pos = len(raw) - size
            if not body.relocated(at + pos, size):
                found = ('cmp', ((at + pos, raw[pos] ^ 1),), None)
        elif op in (0xc6, 0xc7) and reg == 0 and mod != 3:
            full = next(detail.disasm(raw, at, 1))
            base = full.operands[0].mem.base
            base_name = full.reg_name(base) if base != x86.X86_REG_INVALID else ''
            size = 1 if op == 0xc6 else (2 if 0x66 in raw[:k] else 4)
            pos = len(raw) - size
            if base_name != 'esp' and not (body.frame and base_name == 'ebp') \
                    and not body.relocated(at + pos, size):
                found = ('store', ((at + pos, raw[pos] ^ 1),), None)
        if found is None:
            found = _displacement_site(next(detail.disasm(raw, at, 1)), raw, body)
        if found is None:
            continue
        kind, patch, cc = found
        new = bytearray(raw)
        for address, value in patch:
            new[address - at] = value
        decoded = list(md.disasm(bytes(new), at, 1))
        if not decoded or decoded[0].size != len(raw):
            continue
        after = f'{decoded[0].mnemonic} {decoded[0].op_str}'.strip()
        sites.append(Site(at, kind, patch, text, after, cc))
    return sites


class Trace:
    """Executed blocks of the candidate body and the directions its conditional jumps took."""

    def __init__(self, body: Body, sites: list[Site]):
        self.lo, self.hi = body.start, body.start + body.size
        self.cc = {s.address: s.cc for s in sites if s.op == 'branch'}
        self.branches = {a: [0, 0] for a in self.cc}          # taken, not taken
        self.blocks: set[tuple[int, int]] = set()
        self.runs = 0

    def install(self, uc):
        from unicorn import UC_HOOK_BLOCK, UC_HOOK_CODE
        uc.hook_add(UC_HOOK_BLOCK, self._block, begin=self.lo, end=self.hi - 1)
        for address in self.cc:
            uc.hook_add(UC_HOOK_CODE, self._branch, begin=address, end=address)

    def _block(self, uc, address, size, user):
        self.blocks.add((address, size))

    def _branch(self, uc, address, size, user):
        from unicorn.x86_const import UC_X86_REG_EFLAGS
        taken = condition(self.cc[address], uc.reg_read(UC_X86_REG_EFLAGS))
        self.branches[address][0 if taken else 1] += 1

    def executed(self, insns) -> set[int]:
        """Addresses of the body instructions inside an executed block."""
        merged: list[list[int]] = []
        for lo, size in sorted(self.blocks):
            if merged and lo <= merged[-1][1]:
                merged[-1][1] = max(merged[-1][1], lo + size)
            else:
                merged.append([lo, lo + size])
        out, k = set(), 0
        for ins in sorted(insns, key=lambda i: i.address):
            while k < len(merged) and merged[k][1] <= ins.address:
                k += 1
            if k < len(merged) and merged[k][0] <= ins.address:
                out.add(ins.address)
        return out


def _median_order(items: list) -> list:
    """Items ordered by distance from the middle one (the lower first on ties)."""
    mid = (len(items) - 1) // 2
    return [items[i] for i in sorted(range(len(items)), key=lambda i: (abs(i - mid), i))]


def plan_mutants(sites: list[Site], executed: set[int], branches: dict, limit: int) -> list[tuple[str, Site]]:
    """Up to ``limit`` executed sites: one per operator class in CLASS_ORDER, the class's
    middle site (by address) first, then further sites round robin."""
    groups: dict[str, list[Site]] = {c: [] for c in CLASS_ORDER}
    for site in sorted(sites, key=lambda s: s.address):
        if site.address not in executed:
            continue
        if site.op == 'branch':
            taken, fallen = branches.get(site.address, (0, 0))
            groups['branch2' if taken and fallen else 'branch1'].append(site)
        else:
            groups[site.op].append(site)
    queues = {c: _median_order(g) for c, g in groups.items()}
    plan: list[tuple[str, Site]] = []
    while len(plan) < limit and any(queues.values()):
        for c in CLASS_ORDER:
            if queues[c] and len(plan) < limit:
                plan.append((c, queues[c].pop(0)))
    return plan


# ---------------------------------------------------------------- one case module

class CaseRunner:
    """One case module: its placed candidate, the proof runs and the retail outcomes they saw."""

    def __init__(self, module, obj_path: Path, retail: Path, seed: int, n: int):
        from mcm2tool.coff import CoffObject
        from mcm2tool.pe import PEImage
        self.module = module
        self.pe = PEImage(retail)
        self.obj = CoffObject(obj_path)
        self.placement = emu_diff.build_placement(module, Path(obj_path))
        self.emu = emu_diff.Emulator(self.pe, self.placement, getattr(module, 'MAX_INSNS', DEFAULT_MAX_INSNS))
        self.replay = emu_diff.build_replay(module, self.pe, self.placement)
        self.seed = seed
        self.fpcws = tuple(getattr(module, 'FPCWS', emu_diff.DEFAULT_FPCWS))
        self.cases = list(module.cases(random.Random(seed), n))
        self.frames = self.entry_frames()
        self.retail_digest: dict[tuple, bytes] = {}
        self.status: dict[tuple, str] = {}

    def entry_frames(self) -> tuple[int, int]:
        """Locals reserved by the retail entry's prologue and by the candidate entry's."""
        va = self.module.RETAIL_VA
        at = self.placement.entry - self.placement.base
        return (locals_size(decode(self.pe.bytes_at_va(va, 24), va)),
                locals_size(decode(bytes(self.placement.blob[at:at + 24]), self.placement.entry)))

    @property
    def frame_delta(self) -> int:
        return self.frames[1] - self.frames[0]

    def retail(self, fpcw: int, index: int, probes=()):
        return self.emu.run(self.module.RETAIL_VA, self.module.setup, self.cases[index], fpcw,
                            (self.seed, index), probes, self.replay)

    def candidate(self, fpcw: int, index: int, emu=None, setup=None):
        emu = emu or self.emu
        return emu.run(emu.placement.entry, setup or self.module.setup, self.cases[index], fpcw,
                       (self.seed, index), (), self.replay)

    def prove(self, probes, show: int = 3) -> dict:
        """Retail and candidate on every case at every declared control word (emu_diff.run_diff)."""
        hits = {va: 0 for va in probes}
        per, faults = {}, 0
        shown = {'mismatch': [], 'fault-frame': [], 'limit-prefix': []}
        counter = {'mismatch': 'mismatches', 'fault-frame': 'fault_frame', 'limit-prefix': 'limit_prefix'}
        for fpcw in self.fpcws:
            tol = emu_diff.tolerance_for(self.module, fpcw)
            row = dict(runs=0, mismatches=0, within_ulps=0, worst_ulps=0, fault_frame=0, limit_prefix=0)
            for index in range(len(self.cases)):
                r = self.retail(fpcw, index, probes)
                c = self.candidate(fpcw, index)
                row['runs'] += 1
                for va, n in r.probes.items():
                    hits[va] += bool(n)
                faults += r.faulted
                status, ulps = classify(r.outcome, c.outcome, tol, self.frame_delta)
                self.retail_digest[(fpcw, index)] = digest(r.outcome)
                self.status[(fpcw, index)] = status
                if status == 'within':
                    row['within_ulps'] += 1
                    row['worst_ulps'] = max(row['worst_ulps'], ulps)
                elif status in counter:
                    row[counter[status]] += 1
                    if len(shown[status]) < show:
                        shown[status].append({'fpcw': hex(fpcw), 'case': index,
                                              'input': repr(self.cases[index])[:200],
                                              'differences': emu_diff.describe_difference(r.outcome, c.outcome)[:4]})
            per[fpcw] = row
        return {'fpcws': per, 'hits': hits, 'retail_faults': faults, 'examples': shown['mismatch'],
                'fault_frame_examples': shown['fault-frame'], 'limit_prefix_examples': shown['limit-prefix']}

    def trace(self, body: Body, sites: list[Site], count: int) -> Trace:
        """Candidate runs on the first ``count`` cases (up to 4x more until the body runs)."""
        trace = Trace(body, sites)
        entry = self.placement.entry

        def setup(ctx, case):
            call = self.module.setup(ctx, case)
            if ctx.entry == entry:
                trace.install(ctx.uc)
            return call
        limit = min(len(self.cases), count)
        index = 0
        while index < len(self.cases) and (index < limit or (not trace.blocks and index < 4 * limit)):
            self.candidate(self.fpcws[0], index, setup=setup)
            trace.runs += 1
            index += 1
        return trace

    def mutant(self, site: Site) -> dict:
        """Replay the proof's inputs on the patched candidate until one differs from retail."""
        placement = copy.copy(self.placement)
        placement.blob = bytearray(self.placement.blob)
        for address, value in site.patch:
            placement.blob[address - placement.base] = value
        emu = emu_diff.Emulator(self.pe, placement, self.emu.max_insns)
        runs = 0
        for fpcw in self.fpcws:
            tol = emu_diff.tolerance_for(self.module, fpcw)
            for index in range(len(self.cases)):
                if self.status.get((fpcw, index)) not in ('agree', 'within'):
                    continue            # inputs where the unmutated body already differs prove nothing
                m = self.candidate(fpcw, index, emu=emu)
                runs += 1
                if digest(m.outcome) == self.retail_digest[(fpcw, index)]:
                    continue
                r = self.retail(fpcw, index)
                if classify(r.outcome, m.outcome, tol, self.frame_delta)[0] == 'mismatch':
                    return {'caught': True, 'fpcw': hex(fpcw), 'case': index, 'runs': runs,
                            'difference': emu_diff.describe_difference(r.outcome, m.outcome)[:2]}
        return {'caught': False, 'runs': runs}


def apply_attributes(module, attributes: dict):
    for key, value in (attributes or {}).items():
        setattr(module, key, tuple(value) if key == 'FPCWS' else value)


def prove_job(job: dict) -> dict:
    """Run one case module for the rows it covers (a worker entry point; plain data in and out)."""
    started = time.time()
    out = {'case': job['case'], 'rows': {}}
    try:
        module = emu_diff.load_case(job['path'])
        apply_attributes(module, job.get('attributes'))
        runner = CaseRunner(module, Path(job['object']), Path(job['retail']), job['seed'], job['n'])
        declared = {int(va): str(name) for va, name in dict(getattr(module, 'PROBES', {})).items()}
        entries = {int(r['key'], 16) for r in job['rows']}
        probes = sorted(set(declared) | entries)
        proof = runner.prove(probes)
        out['seconds_proof'] = round(time.time() - started, 1)
        shared = {
            'fpcws': {hex(k): v for k, v in proof['fpcws'].items()},
            'cases': len(runner.cases),
            'retail_faults': proof['retail_faults'],
            'probes': {'declared': len(declared),
                       'reached': sum(1 for va in declared if proof['hits'][va]),
                       'unreached': [f'{va:#x} {declared[va]}' for va in sorted(declared) if not proof['hits'][va]]},
            'examples': proof['examples'],
            'fault_frame_examples': proof['fault_frame_examples'],
            'limit_prefix_examples': proof['limit_prefix_examples'],
            'max_insns': runner.emu.max_insns,
            'frames': {'retail': runner.frames[0], 'candidate': runner.frames[1]},
            'fpcw_note': job.get('fpcw_note', ''),
            'attributes': job.get('attributes') or {},
        }
        for row in job['rows']:
            try:
                out['rows'][row['key']] = prove_row(runner, row, shared, proof['hits'], job)
            except Exception as e:
                out['rows'][row['key']] = dict(shared, case=job['case'], how=row['how'],
                                               error=f'{type(e).__name__}: {e}',
                                               traceback=traceback.format_exc(limit=6))
    except (Exception, SystemExit) as e:
        out['error'] = f'{type(e).__name__}: {e}'
        out['traceback'] = traceback.format_exc(limit=6)
    out['seconds'] = round(time.time() - started, 1)
    return out


def prove_row(runner: CaseRunner, row: dict, shared: dict, hits: dict, job: dict) -> dict:
    started = time.time()
    result = dict(shared)
    result.update(case=job['case'], how=row['how'], entry_hits=hits.get(int(row['key'], 16), 0))
    try:
        body = locate_body(runner.placement, runner.obj, row['body'])
    except BodyError as e:
        result['error'] = str(e)
        return result
    result['body'] = body.name
    if row.get('aliases') and body.name not in row['aliases']:
        result['error'] = (f'the case runs {body.name}, which is not linked at this row\'s address '
                           f'({", ".join(row["aliases"][:3])})')
        return result
    result['x87'] = {'retail': retail_x87(runner.pe, int(row['key'], 16), row['size']),
                     'candidate': x87_count(body.insns),
                     'candidate_code': placed_code_x87(runner.placement, runner.obj)}
    sites = mutation_sites(body)
    trace = runner.trace(body, sites, job['trace_cases'])
    executed = trace.executed(body.insns)
    both = sum(1 for t, f in trace.branches.values() if t and f)
    result['trace'] = {'runs': trace.runs, 'fpcw': hex(runner.fpcws[0]), 'insns': len(body.insns),
                       'executed': len(executed), 'branches': len(trace.branches), 'both_ways': both}
    plan = plan_mutants(sites, executed, trace.branches, job['mutants'])
    if not job['mutants']:
        result['mutation'] = {'sites': len(sites), 'attempts': [], 'caught': None, 'skipped': True}
        return result
    attempts = []
    for kind, site in plan:
        t0 = time.time()
        outcome = runner.mutant(site)
        outcome.update(op=kind, site=site.describe(body), seconds=round(time.time() - t0, 1))
        attempts.append(outcome)
        if outcome['caught']:
            break
    result['mutation'] = {'sites': len(sites), 'executed_sites': sum(1 for s in sites if s.address in executed),
                          'attempts': attempts,
                          'caught': any(a['caught'] for a in attempts) if attempts else None}
    result['seconds_row'] = round(time.time() - started, 1)
    return result


# ---------------------------------------------------------------- verdicts

CHECKS = ('error', 'fpcw', 'runs', 'mismatch', 'probes', 'body', 'mutation')


def coverage_verdict(result: dict, min_cases: int = MIN_CASES,
                     required: tuple = REQUIRED_FPCWS) -> tuple[str, list[str], list[str], list[str]]:
    """('proof' | 'fails', reasons, failed checks (CHECKS), notes) for one case against one row."""
    reasons: list[str] = []
    failed: list[str] = []
    notes: list[str] = []

    def fail(check: str, text: str):
        reasons.append(text)
        if check not in failed:
            failed.append(check)
    if result.get('error'):
        fail('error', result['error'])
        return 'fails', reasons, failed, notes
    ran = {int(k, 16): v for k, v in result.get('fpcws', {}).items()}
    x87 = result.get('x87', {})
    candidate_x87 = max(x87.get('candidate', 0), x87.get('candidate_code', 0))
    declared = ', '.join(f'{f:#x}' for f in sorted(ran)) or 'none'
    for fpcw in required:
        if fpcw in ran:
            continue
        why = f" ({result['fpcw_note']})" if result.get('fpcw_note') else ''
        if x87.get('retail', 0) or candidate_x87:
            fail('fpcw', f'{fpcw:#x} not run: the case declares FPCWS {declared}{why}, but the retail body has '
                         f'{x87.get("retail", 0)} and the placed candidate code {candidate_x87} x87 instructions')
        else:
            notes.append(f'{fpcw:#x} not run: the case declares FPCWS {declared}{why}; neither body has an x87 '
                         'instruction')
    for fpcw, row in sorted(ran.items()):
        if fpcw in required and row['runs'] < min_cases:
            fail('runs', f'{row["runs"]} cases at {fpcw:#x} (at least {min_cases} required)')
        if row['mismatches']:
            fail('mismatch', f'{row["mismatches"]} of {row["runs"]} runs differ at {fpcw:#x}')
        if row.get('within_ulps'):
            notes.append(f'{row["within_ulps"]} runs within FLOAT_ULPS at {fpcw:#x} (worst {row["worst_ulps"]})')
        if row.get('fault_frame'):
            frames = result.get('frames', {})
            r, c = frames.get('retail', 0), frames.get('candidate', 0)
            notes.append(f'{row["fault_frame"]} runs at {fpcw:#x} agree; both fault, frame-relative registers differ '
                         f'by the frame delta {c - r:+#x} (locals: retail {r:#x}, candidate {c:#x}; same fault, '
                         'calls and writes)')
        if row.get('limit_prefix'):
            budget = f'{result["max_insns"]:,}' if result.get('max_insns') else 'the'
            notes.append(f'{row["limit_prefix"]} runs at {fpcw:#x} agree up to the cut-off; both bodies run past '
                         f'{budget} instructions, and the calls agree up to the shorter log (registers and writes '
                         'at the cut-off not compared)')
    probes = result.get('probes', {})
    if probes.get('unreached'):
        fail('probes', 'probes never reached: ' + ', '.join(probes['unreached']))
    if result.get('how') != 'entry' and not result.get('entry_hits'):
        fail('body', 'no retail run reaches the body entry')
    trace = result.get('trace', {})
    if trace and not trace.get('executed'):
        fail('body', f'the candidate body did not run in the {trace.get("runs", 0)} traced runs')
    mutation = result.get('mutation')
    if mutation is None or mutation.get('skipped'):
        fail('mutation', 'mutation not run')
    elif mutation.get('caught') is None:
        fail('mutation', f'no mutation site among the executed instructions ({mutation.get("sites", 0)} sites '
                         'in the body)')
    elif not mutation['caught']:
        tried = '; '.join(a['site'] for a in mutation['attempts'])
        fail('mutation', f'no planted mutation caught ({len(mutation["attempts"])} tried: {tried})')
    if result.get('retail_faults'):
        notes.append(f'{result["retail_faults"]} retail runs fault or hit the instruction limit')
    if result.get('attributes'):
        notes.append('case attributes set by config: ' + ', '.join(f'{k}={v!r}' for k, v in
                                                                  sorted(result['attributes'].items())))
    return ('proof' if not reasons else 'fails'), reasons, failed, notes


def row_verdict(results: list[dict]) -> tuple[str, list[str]]:
    """A row is proven when one covering case proves it and no covering case sees a difference."""
    if not results:
        return 'no case', ['no emu case covers this body']
    differing = [r['case'] for r in results if 'mismatch' in r.get('failed', ())]
    if differing:
        return 'fails', [f'{name}: runs differ from retail' for name in differing]
    if any(r['verdict'] == 'proof' for r in results):
        return 'proof', []
    return 'fails', [f"{r['case']}: {reason}" for r in results for reason in r['reasons']]


# ---------------------------------------------------------------- driver

def build_jobs(rows: list[dict], coverage: dict[str, list[Coverage]], cases: dict[str, CaseInfo],
               objects: Path, retail: Path, settings: dict, config: dict,
               row_aliases: dict[str, list[str]], row_objects: dict[str, str]) -> tuple[list[dict], dict]:
    """One job per case module; returns (jobs, row key -> {case: error}) for coverage that cannot run."""
    by_key = {va_key(r['retail_va']): r for r in rows}
    jobs: dict[str, dict] = {}
    errors: dict[str, dict[str, str]] = {}
    case_config = config.get('cases', {})
    for key, found in coverage.items():
        row = by_key[key]
        for cov in found:
            info = cases[cov.case]
            obj = (objects / info.source).with_suffix('.obj')
            linked = row_objects.get(key) or row.get('object')
            problem = ''
            if linked and info.object_name.lower() != linked.lower():
                problem = f'the case compiles {info.source}, but the census row links {linked}'
            elif not obj.is_file():
                problem = f'no candidate object {obj}'
            if problem:
                errors.setdefault(key, {})[cov.case] = problem
                continue
            job = jobs.setdefault(cov.case, {
                'case': cov.case, 'path': info.path, 'object': str(obj), 'retail': str(retail),
                'attributes': case_config.get(cov.case, {}).get('attributes', {}),
                'fpcw_note': info.fpcw_note, 'max_insns': info.max_insns, 'rows': [], **settings})
            job['rows'].append({'key': key, 'how': cov.how, 'body': cov.body, 'size': row['retail_bytes'],
                                'aliases': row_aliases.get(key, [])})
    # Cases that raise MAX_INSNS above the default run longest (overlay_draw_text*: about 3000 s at
    # -n 800), so they start first; then the largest bodies.
    ordered = sorted(jobs.values(), key=lambda j: (-max(j['max_insns'] or 0, DEFAULT_MAX_INSNS),
                                                   -max(r['size'] for r in j['rows'])))
    return ordered, errors


def run_jobs(jobs: list[dict], workers: int, log=print) -> list[dict]:
    results = []
    if workers <= 1:
        for k, job in enumerate(jobs, 1):
            res = prove_job(job)
            results.append(res)
            log(progress_line(k, len(jobs), res))
        return results
    with ProcessPoolExecutor(max_workers=workers) as pool:
        futures = {pool.submit(prove_job, job): job for job in jobs}
        for k, future in enumerate(as_completed(futures), 1):
            try:
                res = future.result()
            except Exception as e:     # a worker that died (out of memory, unicorn crash)
                job = futures[future]
                res = {'case': job['case'], 'rows': {}, 'error': f'worker failed: {type(e).__name__}: {e}'}
            results.append(res)
            log(progress_line(k, len(jobs), res))
    return results


def progress_line(k: int, total: int, res: dict) -> str:
    if res.get('error'):
        return f'[{k}/{total}] {res["case"]}: ERROR {res["error"]}'
    parts = []
    for key, row in sorted(res['rows'].items()):
        fp = ' '.join(f'{f}:{v["runs"]}/{v["mismatches"]}' + (f'+{v["fault_frame"]}ff' if v.get('fault_frame') else '')
                      + (f'+{v["limit_prefix"]}lp' if v.get('limit_prefix') else '')
                      for f, v in row.get('fpcws', {}).items())
        mut = row.get('mutation', {}).get('caught')
        parts.append(f'{key} {fp} mutation={mut} {row.get("error", "")}'.strip())
    return f'[{k}/{total}] {res["case"]} ({res.get("seconds", 0)} s): ' + '; '.join(parts)


def assemble(rows: list[dict], coverage: dict[str, list[Coverage]], results: list[dict],
             errors: dict[str, dict[str, str]], settings: dict) -> list[dict]:
    """Per-row records with each covering case's result and verdict, by VA."""
    by_case = {r['case']: r for r in results}
    out = []
    for row in rows:
        key = va_key(row['retail_va'])
        cases = []
        for cov in coverage.get(key, ()):
            if cov.case in errors.get(key, {}):
                result = {'case': cov.case, 'how': cov.how, 'error': errors[key][cov.case]}
            else:
                job = by_case.get(cov.case, {})
                if job.get('error'):
                    result = {'case': cov.case, 'how': cov.how, 'error': job['error'],
                              'traceback': job.get('traceback', '')}
                else:
                    result = dict(job.get('rows', {}).get(key) or {'error': 'not run'})
                    result.setdefault('case', cov.case)
                    result.setdefault('how', cov.how)
            if cov.note:
                result['override_note'] = cov.note
            verdict, reasons, failed, notes = coverage_verdict(result, settings['min_cases'])
            result.update(verdict=verdict, reasons=reasons, failed=failed, notes=notes)
            cases.append(result)
        verdict, reasons = row_verdict(cases)
        out.append({'va': key, 'symbol': row['symbol'], 'object': row.get('object', ''),
                    'size': row['retail_bytes'], 'score': row['score'], 'cases': cases,
                    'verdict': verdict, 'reasons': reasons})
    return out


def summarize(records: list[dict]) -> dict:
    counts = {'nonexact': len(records),
              'with_case': sum(1 for r in records if r['cases']),
              'no_case': sum(1 for r in records if r['verdict'] == 'no case'),
              'proof': sum(1 for r in records if r['verdict'] == 'proof'),
              'fails': sum(1 for r in records if r['verdict'] == 'fails')}
    # Failing rows by check: a row counts once per check that any of its cases failed.
    counts['failing_checks'] = {check: sum(1 for r in records if r['verdict'] == 'fails'
                                           and any(check in c.get('failed', ()) for c in r['cases']))
                                for check in CHECKS}
    counts['bytes'] = {'nonexact': sum(r['size'] for r in records),
                       'proof': sum(r['size'] for r in records if r['verdict'] == 'proof')}
    # Rows with runs that agree only under the fault-frame or the limit-prefix rule.
    for key in ('fault_frame', 'limit_prefix'):
        counts[f'{key}_rows'] = sum(1 for r in records if any(
            v.get(key) for c in r['cases'] for v in c.get('fpcws', {}).values()))
    return counts


def _fpcw_cell(case: dict, fpcw: int) -> str:
    row = case.get('fpcws', {}).get(hex(fpcw))
    if row is None:
        return '-'
    marks = [f'{row[key]} {mark}' for key, mark in (('fault_frame', 'ff'), ('limit_prefix', 'lp')) if row.get(key)]
    return f'{row["runs"]}/{row["mismatches"]}' + (f' ({", ".join(marks)})' if marks else '')


def _mutation_cell(case: dict) -> str:
    m = case.get('mutation')
    if not m:
        return '-'
    if m.get('caught') is None:
        return 'no site'
    if m['caught']:
        a = m['attempts'][-1]
        return f'yes ({a["op"]}, try {len(m["attempts"])}, {a["runs"]} runs)'
    return f'no ({len(m["attempts"])} tried)'


def render_markdown(report: dict) -> str:
    s = report['summary']
    meta = report['meta']
    lines = ['# Nonexact behaviour proofs (generated, ignored)', '',
             f"Census {meta.get('census', '')}; candidates from {meta.get('build', '')}; "
             f"seed {meta['settings']['seed']}, -n {meta['settings']['n']}, at least "
             f"{meta['settings']['min_cases']} cases per control word, up to {meta['settings']['mutants']} mutants. "
             'See docs/NONEXACT_PROOF.md.', '',
             f"{s['nonexact']} nonexact bodies of {meta['settings']['min_size']} bytes or more: "
             f"{s['with_case']} with a case, {s['proof']} proven, {s['fails']} failing, {s['no_case']} without a case. "
             f"Proven bytes {s['bytes']['proof']} of {s['bytes']['nonexact']}.", '',
             'Failing checks (rows): ' + ', '.join(f'{k} {v}' for k, v in s['failing_checks'].items()) + '.', '',
             f"`ff`: runs where both bodies fault the same way and only ESP (EAX, EDX) differ, by the entry "
             f"frame-size delta ({s.get('fault_frame_rows', 0)} rows). `lp`: runs where both bodies run past the "
             f"instruction limit with the same calls up to the cut-off ({s.get('limit_prefix_rows', 0)} rows). "
             'Both count as agreement and are listed in the notes.', '',
             '| VA | function | bytes | strict | case | 0x27f runs/diff | 0x7f runs/diff | retail faults | probes | '
             'mutation | verdict |',
             '|---|---|---:|---:|---|---|---|---:|---|---|---|']
    for r in report['rows']:
        cases = r['cases'] or [{}]
        for k, c in enumerate(cases):
            head = (f"| {r['va']} | `{short_name(r['symbol'])}` | {r['size']} | {r['score']:.3f} | "
                    if k == 0 else '| | | | | ')
            probes = c.get('probes', {})
            probe_cell = f"{probes.get('reached', 0)}/{probes.get('declared', 0)}" if probes else '-'
            name = c.get('case', 'no case') + (f" ({c['how']})" if c.get('how') and c['how'] != 'entry' else '')
            verdict = r['verdict'] if k == 0 else c.get('verdict', '')
            lines.append(head + f"{name} | {_fpcw_cell(c, 0x027f)} | {_fpcw_cell(c, 0x007f)} | "
                         f"{c.get('retail_faults', '-')} | {probe_cell} | {_mutation_cell(c)} | {verdict} |")
    failing = [r for r in report['rows'] if r['verdict'] == 'fails']
    if failing:
        lines += ['', '## Failures', '']
        for r in failing:
            lines.append(f"- {r['va']} `{short_name(r['symbol'])}`: " + '; '.join(
                reason for c in r['cases'] for reason in ([f"{c['case']}: {x}" for x in c.get('reasons', ())])))
    noted = [(r, c) for r in report['rows'] for c in r['cases'] if c.get('notes')]
    if noted:
        lines += ['', '## Notes', '']
        for r, c in noted:
            lines.append(f"- {r['va']} {c['case']}: " + '; '.join(c['notes']))
    missing = [r for r in report['rows'] if r['verdict'] == 'no case']
    if missing:
        lines += ['', '## Without a case', '']
        for r in missing:
            lines.append(f"- {r['va']} `{short_name(r['symbol'])}` ({r['size']} bytes, {r['object']})")
    return '\n'.join(lines) + '\n'


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--report', type=Path, help='linked census report.json (tools/linked_accuracy.py --strict)')
    ap.add_argument('--build', type=Path, help='game build directory (objects/, mcm2.map; default: newest)')
    ap.add_argument('--retail', type=Path, default=None, help='retail mcm2.exe (default $MCM2_EXE)')
    ap.add_argument('--min-size', type=int, default=MIN_SIZE)
    ap.add_argument('--only', action='append', default=[], help='prove only this retail VA (repeatable)')
    ap.add_argument('-n', type=int, default=MIN_CASES, help='random cases per run (modules may add fixed ones)')
    ap.add_argument('--min-cases', type=int, default=MIN_CASES, help='cases required per control word')
    ap.add_argument('--seed', type=int, default=1)
    ap.add_argument('--mutants', type=int, default=MUTANTS, help='mutation sites tried per row (0: skip)')
    ap.add_argument('--trace-cases', type=int, default=TRACE_CASES, help='candidate runs traced to pick sites')
    ap.add_argument('--config', type=Path, default=DEFAULT_CONFIG)
    ap.add_argument('--cases-dir', type=Path, default=emu_diff.CASES_DIR)
    ap.add_argument('-j', '--jobs', type=int, default=1, help='case modules run in parallel processes')
    ap.add_argument('--out', type=Path, default=DEFAULT_OUT)
    ap.add_argument('--allow-missing', action='store_true', help='rows without a case do not fail the run')
    args = ap.parse_args(argv)

    from tools.audit_game_vtables import latest_build
    retail = args.retail or Path(os.environ.get('MCM2_EXE') or emu_diff.DEFAULT_RETAIL)
    build = args.build or latest_build()
    if build is None or not (build / 'objects').is_dir():
        print('no game build with objects/; run tools/build_game.py or pass --build', file=sys.stderr)
        return 2
    if args.report:
        census = json.loads(args.report.read_text(encoding='utf-8'))
        census_name = str(args.report)
    else:
        from tools.linked_accuracy import score_build
        census = score_build(build, retail, args.min_size, True)
        census_name = f'linked_accuracy --strict of {build}'
    rows = nonexact_rows(census, args.min_size)
    if args.only:
        wanted = {va_key(v) for v in args.only}
        rows = [r for r in rows if va_key(r['retail_va']) in wanted]
        if not rows:
            print('no nonexact row at ' + ', '.join(sorted(wanted)), file=sys.stderr)
            return 2

    row_aliases: dict[str, list[str]] = {}
    row_objects: dict[str, str] = {}
    alias_names: dict[str, list[str]] = {}
    if (build / 'mcm2.map').is_file():
        addr, at = map_aliases((build / 'mcm2.map').read_text(encoding='latin-1'))
        for r in rows:
            symbol = scored_symbol(r)
            linked = addr.get(symbol)
            if linked is None:
                continue
            names = [name for name, _ in at[linked]]
            row_aliases[va_key(r['retail_va'])] = names
            alias_names[symbol] = names
            row_objects[va_key(r['retail_va'])] = dict(at[linked]).get(symbol, '')

    config = load_config(args.config)
    cases = case_index(args.cases_dir)
    coverage = map_rows(rows, cases, config, alias_names)
    settings = {'seed': args.seed, 'n': args.n, 'min_cases': args.min_cases, 'mutants': args.mutants,
                'trace_cases': args.trace_cases}
    jobs, errors = build_jobs(rows, coverage, cases, build / 'objects', retail, settings, config,
                              row_aliases, row_objects)
    print(f'{len(rows)} nonexact rows, {sum(1 for v in coverage.values() if v)} with a case; '
          f'{len(jobs)} case modules to run', flush=True)
    started = time.time()
    results = run_jobs(jobs, args.jobs, log=lambda line: print(line, flush=True))
    records = assemble(rows, coverage, results, errors, {**settings, 'min_size': args.min_size})
    report = {'meta': {'census': census_name, 'build': str(build), 'retail': str(retail),
                       'settings': {**settings, 'min_size': args.min_size,
                                    'required_fpcws': [hex(f) for f in REQUIRED_FPCWS], 'jobs': args.jobs},
                       'seconds': round(time.time() - started, 1),
                       'broken_case_modules': {n: i.error for n, i in cases.items() if i.error}},
              'summary': summarize(records), 'rows': records}
    args.out.mkdir(parents=True, exist_ok=True)
    (args.out / 'report.json').write_text(json.dumps(report, indent=1) + '\n', encoding='utf-8')
    (args.out / 'report.md').write_text(render_markdown(report), encoding='utf-8')
    s = report['summary']
    print(f"{s['nonexact']} nonexact rows: {s['with_case']} with a case, {s['proof']} proven, {s['fails']} failing, "
          f"{s['no_case']} without a case ({report['meta']['seconds']} s)")
    print(f"Report: {args.out / 'report.md'}")
    failed = s['fails'] or (s['no_case'] and not args.allow_missing)
    return 1 if failed else 0


if __name__ == '__main__':
    raise SystemExit(main())
