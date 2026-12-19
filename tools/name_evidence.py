#!/usr/bin/env python3
"""Every retail instruction that reads, writes or takes the address of a global or a member.

usage:
  PYTHONPATH=. python tools/name_evidence.py QUERY [QUERY ...] [options]
  PYTHONPATH=. python tools/name_evidence.py --batch FILE [options]

QUERY is one of
  0x0059af14[:SIZE]       a global's retail VA (SIZE bytes, default 4)
  g_UnknownGlobal59af14   a data symbol (or part of its decorated name) bound in a *.bindings.json;
                          its size comes from the linked-data report when one is given, else 4
  Class::member           a data member, by name, from the VC6 layout (tools/layout_report.py)
  Class+0x2b[:SIZE]       a member by offset (SIZE default 4, or the layout member's size)
FILE holds one QUERY per line (# comments).

options: --exe FILE (default $MCM2_EXE, else work/game/mcm2.exe)  --analysis DIR (analysis/)
         --layout FILE (work/layout/layout.json)  --linked-data FILE (work/linked-data/report.json)
         --window N (instructions either side for nearby references, default 8)
         --any-base (also list `[reg+off]` accesses through untyped registers, by offset only)
         --json OUT  --limit N (accesses printed per query, default 60)

Functions. Every retail function is visited, not only the bound ones: the .text section is swept
from its first byte, a function starting at each bound VA, vtable entry, adjustor thunk, direct
call target, and at each 16-byte boundary that nop or int3 padding leads to (retail aligns every
function to 16 with nops). Each function is decoded with tools/disasm_fn.py's extent recovery
(inline jump and index tables skipped) and continued until the next such start. A function is
named by its bindings (`*.bindings.json` under src/ and samples/), and a bound one gets the line
of its definition in the unit the binding file belongs to.

Globals. An access is a memory operand whose displacement lies in [VA, VA+SIZE) (`read`, `write`,
`readwrite` from the decoded operand; `indexed` when a register indexes it), or an immediate or
`lea` of an address in that range (`address`). Words in .rdata/.data that hold such an address are
listed as data references (a pointer table, a vtable, an initialised pointer).

Members. A member access is decoded through registers whose class is known, followed forward
through each function with the states of forward and backward branches (and jump table entries)
merged, so a register keeps a class only when every path into an instruction agrees. A register
is typed by:

  vtable      (confirmed) `this` (ecx at entry) of a function that sits in RTTI vtables: the most
              derived class whose subobject starts at the slot's object offset in every vtable
              that holds it (adjustor thunks followed with their adjustment);
  vptr        (confirmed) a store of a class's vtable address through the register
              (`mov [reg+d], ??_7X`): from that store on, reg points to X at that vtable's object
              offset minus d (a constructor, destructor or inlined construction);
  binding     (inferred) `this` of a function our bindings name as a __thiscall member of a class
              (`?M@Class@@QAE...`): the class is our claim;
  pointer     (inferred) loaded from a typed register's member whose layout type is `Class*`;
  global      (inferred) loaded from a bound global declared `Class*`, or the address of a bound
              global object of class type.

The register keeps its class through `mov`, `lea reg, [reg+c]` and `add`/`sub` by a constant,
and loses it on any other write and on calls (eax, ecx, edx). An access counts when its operand
range overlaps the member inside the register's class: the class itself, a base (VC6 layout or
RTTI displacement) or an embedded member, array elements included. `confirmed` rows are decoded
direct accesses through a vtable- or vptr-typed register; everything else says what it rests on.
A layout member that shares its offset (a union arm) is named in the query's note.

Bitfields. A bitfield member (by name) keeps only the byte accesses that touch its bits: the
immediate of a `test`/`or`/`xor` (an `and` changes the bits it clears), a load stored back within
8 instructions (the bits the `and`/`or` between change), or a load whose register a `shr` and a
`test`/`and` narrow. A row says which bits it touches; `(byte)` marks an access no mask narrows.
x87 stores (`fst`, `fstp`, `fistp`, ...) are writes, though capstone marks their operand read.

Nearby references. For each access the instructions within --window of it are searched for
string literals, `__FILE__` paths, imports (`call [IAT]`), direct calls to bound functions, RTTI
type descriptors and vtables. Each function also lists every import it calls and the first
strings it references.

The tool reads retail and the generated analysis files and changes nothing.
"""
from __future__ import annotations

import argparse
import json
import os
import re
import struct
import sys
from collections import defaultdict
from dataclasses import dataclass, field
from pathlib import Path

import capstone
from capstone import x86

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
sys.path.insert(0, str(ROOT / 'tools'))
from mcm2tool.pe import PEImage  # noqa: E402
from disasm_fn import disassemble, preview_data  # noqa: E402

FULL = {}
for _full, _parts in {'eax': 'al ah ax', 'ebx': 'bl bh bx', 'ecx': 'cl ch cx', 'edx': 'dl dh dx',
                      'esi': 'si', 'edi': 'di', 'ebp': 'bp', 'esp': 'sp'}.items():
    FULL[_full] = _full
    for _p in _parts.split():
        FULL[_p] = _full
TRACKED = ('eax', 'ebx', 'ecx', 'edx', 'esi', 'edi', 'ebp')
CLOBBERED_BY_CALL = ('eax', 'ecx', 'edx')
CONFIRMED_SOURCES = ('vtable', 'vptr')
THISCALL_RE = re.compile(r'@@[ABCDEFGHIJKMNOPQRSTUVWXYZ]AE')


def hx(v: int) -> str:
    return f'0x{v:08x}'


# --------------------------------------------------------------------------- names


def demangle_scope(symbol: str) -> tuple[str | None, str | None]:
    """(qualified name, class) of a decorated C++ function name, for the common shapes:
    `?Name@Class@@...`, `??0Class@@...` (constructor), `??1Class@@...` (destructor)."""
    m = re.match(r'\?\?([01])(\w+)@@', symbol)
    if m:
        cls = m.group(2)
        return (f'{cls}::{cls}' if m.group(1) == '0' else f'{cls}::~{cls}'), cls
    m = re.match(r'\?(\w+)@((?:\w+@)*)@', symbol)
    if not m:
        return None, None
    scopes = [s for s in m.group(2).split('@') if s]
    if not scopes:
        return m.group(1), None
    return '::'.join(list(reversed(scopes)) + [m.group(1)]), scopes[0]


def data_symbol_type(symbol: str) -> tuple[str, str] | None:
    """('pointer'|'object', class) of a decorated global declared `Class*` or `Class`."""
    m = re.match(r'\?\w+@(?:\w+@)*@3(PA|PB|QA|)([UV])(\w+)@@', symbol)
    if not m:
        return None
    return ('pointer' if m.group(1) else 'object'), m.group(3)


@dataclass
class Binding:
    symbol: str
    file: Path


class Bindings:
    def __init__(self, files: list[Path]):
        self.by_va: dict[int, list[Binding]] = defaultdict(list)
        self.by_symbol: dict[str, list[int]] = defaultdict(list)
        for f in files:
            try:
                rows = json.loads(f.read_text())
            except (OSError, ValueError):
                continue
            if not isinstance(rows, dict):
                continue
            for sym, va in rows.items():
                if not isinstance(va, str) or not va.startswith('0x') or sym.startswith('__FILE__'):
                    continue
                v = int(va, 16)
                self.by_va[v].append(Binding(sym, f))
                self.by_symbol[sym].append(v)

    def name(self, va: int) -> str | None:
        rows = self.by_va.get(va)
        return rows[0].symbol if rows else None

    def find_symbols(self, text: str) -> list[tuple[str, int]]:
        exact = [(s, v) for s, vs in self.by_symbol.items() for v in vs
                 if s == text or s == '_' + text or re.match(rf'\?{re.escape(text)}@@', s)]
        if exact:
            return sorted(set(exact))
        return sorted({(s, v) for s, vs in self.by_symbol.items() for v in vs if text in s})


def binding_files(root: Path) -> list[Path]:
    out = []
    for d in ('src', 'samples'):
        out += sorted((root / d).rglob('*.bindings.json'))
    return out


_source_cache: dict[Path, list[str]] = {}


def source_line(binding: Binding, root: Path = ROOT) -> tuple[str, int] | None:
    """The unit and line that define a bound function (the binding file's own .cpp/.c)."""
    qual, _ = demangle_scope(binding.symbol)
    if not qual:
        return None
    stem = binding.file.name[:-len('.bindings.json')]
    for ext in ('.cpp', '.c'):
        unit = binding.file.with_name(stem + ext)
        if unit.is_file():
            break
    else:
        return None
    lines = _source_cache.get(unit)
    if lines is None:
        lines = unit.read_text(encoding='latin-1').splitlines()
        _source_cache[unit] = lines
    if '::' in qual:
        pat = re.compile(rf'(?<![\w:]){re.escape(qual)}\s*\(')
    else:
        pat = re.compile(rf'^[A-Za-z_].*(?<![\w:.>]){re.escape(qual)}\s*\(')
    for i, line in enumerate(lines, 1):
        s = line.strip()
        if pat.search(line) and not s.endswith(';') and not s.startswith(('//', '*', '#')):
            try:
                rel = unit.resolve().relative_to(root.resolve()).as_posix()
            except ValueError:
                rel = unit.as_posix()
            return rel, i
    return None


# --------------------------------------------------------------------------- layouts


class Layouts:
    """Class layouts: VC6's (tools/layout_report.py's layout.json) and RTTI base displacements."""

    def __init__(self, layout_path: Path | None, rtti: list[dict]):
        self.records: dict[str, dict] = {}
        if layout_path and layout_path.is_file():
            data = json.loads(layout_path.read_text())
            for name, recs in data.get('classes', {}).items():
                for rec in (recs if isinstance(recs, list) else [recs]):
                    lay = rec.get('layout') if isinstance(rec, dict) else None
                    if lay and name not in self.records:
                        self.records[name] = lay
        self.rtti_bases: dict[str, list[tuple[str, int]]] = {}
        self.rtti_depth: dict[str, int] = {}
        for c in rtti:
            bases = []
            for b in c.get('bases', [])[1:]:
                if int(b.get('pdisp', -1)) == -1:
                    bases.append((b['name'], int(b.get('mdisp', 0))))
            self.rtti_bases[c['name']] = bases
            self.rtti_depth[c['name']] = len(c.get('bases', []))
        self._contain: dict[tuple[str, str], list[int]] = {}

    def member(self, cls: str, name: str) -> tuple[int, int, int | None] | None:
        """(offset, size, bit mask or None) of a named data member of cls, searching bases too."""
        lay = self.records.get(cls)
        if not lay:
            return None
        for m in lay.get('members', []):
            if m.get('name') == name and 'offset' in m:
                bits = None
                if m.get('bit_length'):
                    bits = ((1 << int(m['bit_length'])) - 1) << int(m.get('bit_position', 0))
                return int(m['offset']), int(m.get('size') or 4), bits
        for b in lay.get('bases', []):
            got = self.member(b['name'], name)
            if got:
                return int(b.get('offset', 0)) + got[0], got[1], got[2]
        return None

    def contains(self, outer: str, inner: str, depth: int = 0) -> list[int]:
        """Every offset at which an `inner` subobject starts inside `outer`."""
        key = (outer, inner)
        if key in self._contain:
            return self._contain[key]
        self._contain[key] = []
        out: set[int] = set()
        if outer == inner:
            out.add(0)
        if depth < 8:
            lay = self.records.get(outer)
            seen_bases = set()
            if lay:
                for b in lay.get('bases', []):
                    if 'offset' not in b:
                        continue
                    seen_bases.add(b['name'])
                    for e in self.contains(b['name'], inner, depth + 1):
                        out.add(int(b['offset']) + e)
                for m in lay.get('members', []):
                    el = m.get('element')
                    if not el or 'offset' not in m:
                        continue
                    count = int(m.get('count') or 1)
                    size = int(m.get('element_size') or m.get('size') or 0)
                    inner_offs = self.contains(el, inner, depth + 1)
                    for i in range(min(count, 64)):
                        for e in inner_offs:
                            out.add(int(m['offset']) + i * size + e)
            for name, mdisp in self.rtti_bases.get(outer, []):
                if name in seen_bases:
                    continue
                if name == inner:
                    out.add(mdisp)
        self._contain[key] = sorted(out)
        return self._contain[key]

    def member_at(self, cls: str, off: int, depth: int = 0) -> dict | None:
        """The innermost data member of cls that starts at off (through bases and embedded members)."""
        lay = self.records.get(cls)
        if not lay or depth > 8:
            return None
        for b in lay.get('bases', []):
            bo = int(b.get('offset', 0))
            got = self.member_at(b['name'], off - bo, depth + 1) if off >= bo else None
            if got:
                return got
        for m in lay.get('members', []):
            mo, sz = m.get('offset'), int(m.get('size') or 0)
            if mo is None or not (mo <= off < mo + max(sz, 1)):
                continue
            el = m.get('element')
            if el:
                esz = int(m.get('element_size') or sz or 1)
                inner = self.member_at(el, (off - mo) % esz, depth + 1)
                if inner:
                    return inner
            if mo == off:
                return m
        return None

    def pointee(self, cls: str, off: int) -> str | None:
        m = self.member_at(cls, off)
        if not m:
            return None
        t = (m.get('type') or '').strip()
        mt = re.fullmatch(r'(?:const\s+)?(\w+)\s*\*', t)
        return mt.group(1) if mt else None

    def names_at(self, cls: str, lo: int, hi: int) -> list[str]:
        """Names of the members of cls that overlap [lo, hi) (for labelling)."""
        out = []
        lay = self.records.get(cls)
        if not lay:
            return out
        for m in lay.get('members', []):
            mo, sz = m.get('offset'), int(m.get('size') or 0)
            if mo is not None and mo < hi and lo < mo + max(sz, 1):
                out.append(m['name'])
        return out


# --------------------------------------------------------------------------- retail context


class Retail:
    def __init__(self, exe: Path, analysis: Path, root: Path, layout: Path | None):
        self.pe = PEImage(exe)
        self.analysis = analysis
        self.text = next(s for s in self.pe.sections if s.name == '.text')
        self.text_lo = self.pe.image_base + self.text.virtual_address
        self.text_hi = self.text_lo + min(self.text.virtual_size, self.text.raw_size)
        self.root = root
        self.bindings = Bindings(binding_files(root))
        rtti = self._load('rtti_classes.json', [])
        self.layouts = Layouts(layout, rtti)
        self.vtables = self._load('vtables.json', [])
        self.vtable_at: dict[int, tuple[str, int]] = {}
        for vt in self.vtables:
            self.vtable_at[int(vt['vtable_va'], 16)] = (vt['class'], int(vt.get('object_offset', 0)))
        self.td_at = {int(r['va'], 16): r['name'] for r in self._load('rtti_type_descriptors.json', [])}
        self.file_strings = {int(r['string_va'], 16): r['path'] for r in self._load('source_xrefs.json', [])}
        self.imports = self._import_slots()
        self.placements = self._placements()
        self.this_types = {va: self._static_type(pl) for va, pl in self.placements.items()}

    def _load(self, name, default):
        try:
            return json.loads((self.analysis / name).read_text())
        except (OSError, ValueError):
            return default

    def _import_slots(self) -> dict[int, str]:
        out = {}
        pe = self.pe
        if len(pe.directories) < 2 or not pe.directories[1][0]:
            return out
        off = pe.rva_to_offset(pe.directories[1][0])
        while True:
            oft, _, _, name_rva, ft = struct.unpack_from('<5I', pe.data, off)
            if not any((oft, name_rva, ft)):
                break
            dll = pe.read_c_string_rva(name_rva)
            to = pe.rva_to_offset(oft or ft)
            for i in range(65536):
                val = pe.u32(to + 4 * i)
                if not val:
                    break
                if val & 0x80000000:
                    name = f'{dll}#{val & 0xffff}'
                else:
                    name = pe.read_c_string_at_offset(pe.rva_to_offset(val) + 2)
                out[pe.image_base + ft + 4 * i] = name
            off += 20
        return out

    def _placements(self) -> dict[int, list[tuple[str, int]]]:
        """function VA -> [(class, object offset of its `this`)] for every vtable slot holding it."""
        thunks = {}
        for t in self._load('vtable_thunks.json', []):
            adj = t.get('adjustment')
            if isinstance(adj, int) and not t.get('virtual_base_adjust'):
                thunks[int(t['thunk_va'], 16)] = (int(t['target_va'], 16), adj)
        out: dict[int, list[tuple[str, int]]] = defaultdict(list)
        for vt in self.vtables:
            k = int(vt.get('object_offset', 0))
            for e in vt.get('entries', []):
                va = int(e, 16)
                out[va].append((vt['class'], k))
                if va in thunks:
                    target, adj = thunks[va]
                    out[target].append((vt['class'], k + adj))
        return out

    def _static_type(self, placements: list[tuple[str, int]]) -> str | None:
        """The most derived class whose subobject starts at `this` in every placement."""
        common = None
        for cls, k in placements:
            here = {cls} if k == 0 else set()
            for b, mdisp in self.layouts.rtti_bases.get(cls, []):
                if mdisp == k:
                    here.add(b)
            common = here if common is None else common & here
        if not common:
            return None
        return max(sorted(common), key=lambda c: self.layouts.rtti_depth.get(c, 0))

    # -- function starts

    def function_starts(self) -> set[int]:
        starts = set()
        for va in self.bindings.by_va:
            if self.text_lo <= va < self.text_hi:
                starts.add(va)
        for va in self.placements:
            if self.text_lo <= va < self.text_hi:
                starts.add(va)
        # direct call targets: e8 rel32 anywhere in .text (a byte scan, so a target must also be
        # 16-aligned and follow padding or a ret to count)
        data = self.pe.data
        lo = self.pe.va_to_offset(self.text_lo)
        hi = lo + (self.text_hi - self.text_lo)
        i = data.find(b'\xe8', lo, hi)
        while i != -1 and i + 5 <= hi:
            tgt = self.text_lo + (i - lo) + 5 + struct.unpack_from('<i', data, i + 1)[0]
            if self.text_lo <= tgt < self.text_hi and tgt % 16 == 0 and tgt not in starts:
                # a function starts after padding or the previous function's ret
                o = self.pe.va_to_offset(tgt)
                if data[o - 1] in (0x90, 0xcc, 0xc3) or data[o - 3] == 0xc2:
                    starts.add(tgt)
            i = data.find(b'\xe8', i + 1, hi)
        return starts


# --------------------------------------------------------------------------- functions


@dataclass
class Function:
    va: int
    insns: list = field(default_factory=list)
    tables: list = field(default_factory=list)

    @property
    def end(self) -> int:
        return self.insns[-1].address + self.insns[-1].size if self.insns else self.va


def sweep(retail: Retail, starts: set[int]):
    """Yield every function of .text, in address order."""
    pe = retail.pe
    ordered = sorted(starts)
    import bisect
    pos = retail.text_lo
    while pos < retail.text_hi:
        b = pe.data[pe.va_to_offset(pos)]
        if b in (0x90, 0xcc) and pos not in starts:
            pos += 1
            continue
        fn = Function(pos)
        cur = pos
        while True:
            j = bisect.bisect_right(ordered, cur)
            nxt = ordered[j] if j < len(ordered) else retail.text_hi
            limit = max(1, min(nxt, retail.text_hi) - cur)
            try:
                insns, end, tables, index_tables = disassemble(pe, cur, max_size=min(limit, 0x10000))
            except Exception:
                insns, end, tables, index_tables = [], cur + 1, [], []
            if not insns:
                cur = max(cur + 1, end)
                break
            fn.insns += insns
            fn.tables += tables
            end = max([end] + [t + 4 * len(e) for t, e in tables if t >= end]
                      + [t + n for t, n in index_tables if t >= end])
            cur = end
            if cur >= nxt or cur >= retail.text_hi:
                break
            # nop/int3 padding up to a 16-byte boundary ends the function
            p = cur
            while p < nxt and pe.data[pe.va_to_offset(p)] in (0x90, 0xcc):
                p += 1
            if p > cur and (p % 16 == 0 or p >= nxt):
                break
            if p == cur and cur % 16 == 0 and cur in starts:
                break
        if fn.insns:
            yield fn
        pos = max(cur, pos + 1)


# --------------------------------------------------------------------------- typed registers


@dataclass(frozen=True)
class Typed:
    cls: str
    delta: int
    source: str      # vtable, vptr, binding, pointer, global
    origin: int      # the VA that typed it


def merge(states: list[dict]) -> dict:
    if not states:
        return {}
    out = dict(states[0])
    for s in states[1:]:
        for r in list(out):
            if s.get(r) != out[r]:
                del out[r]
    return out


def reg(ins, rid) -> str | None:
    return FULL.get(ins.reg_name(rid)) if rid else None


class Analyzer:
    def __init__(self, retail: Retail):
        self.r = retail
        self.data_types: dict[int, tuple[str, str]] = {}
        for va, rows in retail.bindings.by_va.items():
            for b in rows:
                t = data_symbol_type(b.symbol)
                if t:
                    self.data_types[va] = t

    def entry_state(self, fn: Function) -> dict:
        cls = self.r.this_types.get(fn.va)
        if cls:
            return {'ecx': Typed(cls, 0, 'vtable', fn.va)}
        for b in self.r.bindings.by_va.get(fn.va, []):
            if THISCALL_RE.search(b.symbol):
                _, c = demangle_scope(b.symbol)
                if c:
                    return {'ecx': Typed(c, 0, 'binding', fn.va)}
        return {}

    def transfer(self, ins, state: dict) -> dict:
        s = dict(state)
        ops = ins.operands
        mn = ins.mnemonic
        try:
            _, written = ins.regs_access()
        except capstone.CsError:
            written = []
        written = {FULL.get(ins.reg_name(w)) for w in written} - {None}
        new = None
        dst = None
        if mn in ('mov', 'lea') and len(ops) == 2 and ops[0].type == x86.X86_OP_REG:
            dst = reg(ins, ops[0].reg)
            src = ops[1]
            if mn == 'mov' and src.type == x86.X86_OP_REG and ops[0].size == 4:
                new = s.get(reg(ins, src.reg))
            elif mn == 'lea' and src.type == x86.X86_OP_MEM and not src.mem.index:
                base = reg(ins, src.mem.base)
                if base and base in s:
                    t = s[base]
                    new = Typed(t.cls, t.delta + src.mem.disp, t.source, t.origin)
                elif not base:
                    new = self._global_object(src.mem.disp & 0xffffffff, ins.address)
            elif mn == 'mov' and src.type == x86.X86_OP_MEM and not src.mem.index and ops[0].size == 4:
                base = reg(ins, src.mem.base)
                if base and base in s:
                    t = s[base]
                    p = self.r.layouts.pointee(t.cls, t.delta + src.mem.disp)
                    if p:
                        new = Typed(p, 0, 'pointer', ins.address)
                elif not base:
                    g = self.data_types.get(src.mem.disp & 0xffffffff)
                    if g and g[0] == 'pointer':
                        new = Typed(g[1], 0, 'global', ins.address)
            elif mn == 'mov' and src.type == x86.X86_OP_IMM:
                new = self._global_object(src.imm & 0xffffffff, ins.address)
        elif mn in ('add', 'sub') and len(ops) == 2 and ops[0].type == x86.X86_OP_REG \
                and ops[1].type == x86.X86_OP_IMM:
            dst = reg(ins, ops[0].reg)
            t = s.get(dst)
            if t and ops[0].size == 4:
                d = ops[1].imm if mn == 'add' else -ops[1].imm
                new = Typed(t.cls, t.delta + d, t.source, t.origin)
        for w in written:
            s.pop(w, None)
        if dst and new and dst in TRACKED:
            s[dst] = new
        # a vtable stored through a register types it
        if mn == 'mov' and len(ops) == 2 and ops[0].type == x86.X86_OP_MEM and ops[1].type == x86.X86_OP_IMM \
                and not ops[0].mem.index:
            vt = self.r.vtable_at.get(ops[1].imm & 0xffffffff)
            base = reg(ins, ops[0].mem.base)
            if vt and base in TRACKED and base not in ('ebp',):
                cls, k = vt
                delta = k - ops[0].mem.disp
                old = s.get(base)
                lay = self.r.layouts
                if old and (old.cls == cls and old.delta == delta):
                    pass
                elif old and (old.delta + ops[0].mem.disp - k) in lay.contains(old.cls, cls):
                    pass         # a base or member subobject of the class it already has
                else:
                    s[base] = Typed(cls, delta, 'vptr', ins.address)
        if ins.group(capstone.CS_GRP_CALL):
            for r in CLOBBERED_BY_CALL:
                s.pop(r, None)
        return s

    def _global_object(self, va: int, at: int) -> Typed | None:
        g = self.data_types.get(va)
        if g and g[0] == 'object':
            return Typed(g[1], 0, 'global', at)
        return None

    def states(self, fn: Function) -> list[dict]:
        """The register state before each instruction of fn."""
        insns = fn.insns
        index = {ins.address: i for i, ins in enumerate(insns)}
        table_entries = {t: e for t, e in fn.tables}
        entry = self.entry_state(fn)
        back: dict[int, list[dict]] = defaultdict(list)
        result: list[dict] = []
        for _ in range(3):
            fwd: dict[int, list[dict]] = defaultdict(list)
            new_back: dict[int, list[dict]] = defaultdict(list)
            result = []
            state = entry
            reachable = True
            for i, ins in enumerate(insns):
                incoming = list(fwd.get(ins.address, [])) + list(back.get(ins.address, []))
                if reachable:
                    incoming.append(state)
                if i == 0:
                    incoming = [entry] + incoming[:-1] if reachable else [entry] + incoming
                state = merge(incoming) if incoming else state
                result.append(state)
                out = self.transfer(ins, state)
                mn = ins.mnemonic
                targets = []
                if ins.group(capstone.CS_GRP_JUMP) and ins.operands:
                    op = ins.operands[0]
                    if op.type == x86.X86_OP_IMM:
                        targets = [op.imm]
                    elif op.type == x86.X86_OP_MEM and op.mem.disp in table_entries:
                        targets = table_entries[op.mem.disp]
                for t in targets:
                    if t in index:
                        (fwd if t > ins.address else new_back)[t].append(out)
                reachable = not (mn == 'jmp' or mn in ('ret', 'retn'))
                state = out
            if {k: v for k, v in new_back.items()} == {k: v for k, v in back.items()}:
                break
            back = new_back
        return result


# --------------------------------------------------------------------------- queries


@dataclass
class Query:
    text: str
    kind: str                     # global | member
    lo: int = 0                   # global: VA range; member: offset range in cls
    hi: int = 0
    cls: str | None = None
    label: str = ''
    note: str = ''
    bits: int | None = None       # a bitfield's mask within its byte
    accesses: list = field(default_factory=list)
    data_refs: list = field(default_factory=list)


def parse_query(text: str, retail: Retail, sizes: dict[int, int]) -> Query:
    t = text.strip()
    m = re.fullmatch(r'(0x[0-9a-fA-F]+)(?::(\d+|0x[0-9a-fA-F]+))?', t)
    if m:
        va = int(m.group(1), 16)
        size = int(m.group(2), 0) if m.group(2) else sizes.get(va, 4)
        names = sorted({b.symbol for b in retail.bindings.by_va.get(va, [])})
        return Query(t, 'global', va, va + size, label=', '.join(names) or hx(va))
    m = re.fullmatch(r'(\w+)\+(0x[0-9a-fA-F]+|\d+)(?::(\d+|0x[0-9a-fA-F]+))?', t)
    if m:
        cls, off = m.group(1), int(m.group(2), 0)
        size = int(m.group(3), 0) if m.group(3) else 4
        if not m.group(3):
            mem = retail.layouts.member_at(cls, off)
            if mem and mem.get('offset') == off and mem.get('size'):
                size = int(mem['size'])
        names = retail.layouts.names_at(cls, off, off + size)
        return Query(t, 'member', off, off + size, cls, label=f'{cls}+{off:#x} ({", ".join(names) or "?"})',
                     note=', '.join(names[1:]) and f'shares storage with {", ".join(names)}')
    m = re.fullmatch(r'(\w+)::(\w+)', t)
    if m:
        cls, name = m.groups()
        got = retail.layouts.member(cls, name)
        if not got:
            mo = re.fullmatch(r'field_0x([0-9a-fA-F]+)', name)
            if not mo:
                raise SystemExit(f'{t}: no member {name} in the layout of {cls} (pass --layout, or Class+0xOFF)')
            got = (int(mo.group(1), 16), 4, None)
            note = 'offset from the name; the layout does not list it'
        else:
            others = [n for n in retail.layouts.names_at(cls, got[0], got[0] + got[1]) if n != name]
            note = f'shares storage with {", ".join(others)}' if others else ''
        bits = f', bits {got[2]:#04x}' if got[2] is not None else ''
        return Query(t, 'member', got[0], got[0] + got[1], cls,
                     label=f'{cls}::{name} (+{got[0]:#x}, {got[1]} bytes{bits})', note=note, bits=got[2])
    found = retail.bindings.find_symbols(t)
    data = [(s, v) for s, v in found if not (retail.text_lo <= v < retail.text_hi)]
    if not data:
        raise SystemExit(f'{t}: no bound data symbol')
    vas = sorted({v for _, v in data})
    if len(vas) > 1:
        raise SystemExit(f'{t}: several VAs ({", ".join(hx(v) for v in vas)}); pass one')
    va = vas[0]
    return Query(t, 'global', va, va + sizes.get(va, 4), label=', '.join(sorted({s for s, _ in data})))


def linked_sizes(path: Path | None) -> dict[int, int]:
    out = {}
    if path and path.is_file():
        try:
            rows = json.loads(path.read_text()).get('rows', [])
        except ValueError:
            rows = []
        for r in rows:
            if r.get('retail_va') and r.get('size'):
                out.setdefault(int(r['retail_va'], 16), int(r['size']))
    return out


# capstone reports the memory operand of these x87 stores as read
X87_STORES = {'fst', 'fstp', 'fist', 'fistp', 'fisttp', 'fbstp', 'fnstcw', 'fstcw', 'fnstsw', 'fstsw',
              'fnsave', 'fsave', 'fnstenv', 'fstenv'}


def access_kind(op, ins=None) -> str:
    if ins is not None and ins.mnemonic in X87_STORES:
        return 'write'
    acc = getattr(op, 'access', 0)
    if acc == capstone.CS_AC_READ | capstone.CS_AC_WRITE:
        return 'readwrite'
    if acc & capstone.CS_AC_WRITE:
        return 'write'
    if acc & capstone.CS_AC_READ:
        return 'read'
    return 'access'


BIT_OPS = ('test', 'and', 'or', 'xor')


def _same_mem(a, b) -> bool:
    return (a.base, a.index, a.scale, a.disp) == (b.base, b.index, b.scale, b.disp)


def _rmw_mask(insns, load: int, store: int) -> int:
    """The bits a load of a byte, bit operations and a store back to it change: an `and` on the
    loaded register keeps the bits its immediate sets, an `or`/`xor` changes the ones it sets."""
    r = reg(insns[load], insns[load].operands[0].reg)
    mask = 0
    for y in insns[load + 1:store]:
        yo = y.operands
        if y.mnemonic in ('and', 'or', 'xor') and len(yo) == 2 and yo[0].type == x86.X86_OP_REG \
                and reg(y, yo[0].reg) == r and yo[1].type == x86.X86_OP_IMM:
            v = yo[1].imm & 0xff
            mask |= (~v & 0xff) if y.mnemonic == 'and' else v
    return mask or 0xff


def _is_byte_load(x) -> bool:
    xo = x.operands
    return x.mnemonic in ('mov', 'movzx', 'movsx') and len(xo) == 2 and xo[0].type == x86.X86_OP_REG \
        and xo[1].type == x86.X86_OP_MEM


def _is_store(x) -> bool:
    xo = x.operands
    return x.mnemonic == 'mov' and len(xo) == 2 and xo[0].type == x86.X86_OP_MEM and xo[1].type == x86.X86_OP_REG


def byte_mask(insns, i) -> int:
    """The bits of a byte operand that instruction i uses: its own immediate (`test`, `or`, `xor`;
    `and` keeps the bits its immediate sets, so it changes the others); for a load that is stored
    back within 8 instructions (a bitfield write), the bits the `and`/`or` between change; for any
    other load, the immediate of a `test`/`and` on the loaded register within 4 instructions; for a
    store, the bits of the load it writes back; 0xff when nothing narrows it."""
    ins = insns[i]
    ops = ins.operands
    mn = ins.mnemonic
    if len(ops) == 2 and ops[1].type == x86.X86_OP_IMM and mn in BIT_OPS:
        v = ops[1].imm & 0xff
        return (~v & 0xff) if mn == 'and' else v
    if _is_byte_load(ins):
        m = ops[1].mem
        for j in range(i + 1, min(len(insns), i + 9)):
            if _is_store(insns[j]) and _same_mem(insns[j].operands[0].mem, m):
                return _rmw_mask(insns, i, j)
        r = reg(ins, ops[0].reg)
        shift = 0
        for x in insns[i + 1:i + 6]:
            xo = x.operands
            mine = len(xo) == 2 and xo[0].type == x86.X86_OP_REG and reg(x, xo[0].reg) == r \
                and xo[1].type == x86.X86_OP_IMM
            if mine and x.mnemonic in ('test', 'and'):
                return (xo[1].imm << shift) & 0xff
            if mine and x.mnemonic in ('shr', 'sar'):
                shift += xo[1].imm
                continue
            if mine and x.mnemonic in ('shl', 'sal'):
                shift -= xo[1].imm
                if shift < 0:
                    return 0xff
                continue
            if any(reg(x, w) == r for w in _written(x)):
                break
        if shift:
            return (0xff << shift) & 0xff
        return 0xff
    if _is_store(ins):
        m = ops[0].mem
        for j in range(i - 1, max(-1, i - 9), -1):
            if _is_byte_load(insns[j]) and _same_mem(insns[j].operands[1].mem, m):
                return _rmw_mask(insns, j, i)
        return 0xff
    return 0xff


def _written(ins):
    try:
        return ins.regs_access()[1]
    except capstone.CsError:
        return []


class Scanner:
    def __init__(self, retail: Retail, queries: list[Query], window: int = 8, any_base: bool = False):
        self.r = retail
        self.an = Analyzer(retail)
        self.queries = queries
        self.globals = [q for q in queries if q.kind == 'global']
        self.members = [q for q in queries if q.kind == 'member']
        self.window = window
        self.any_base = any_base
        self.functions: dict[int, dict] = {}
        self._member_ranges: dict[str, list[tuple[Query, int, int]]] = {}

    def ranges_in(self, cls: str) -> list[tuple[Query, int, int]]:
        got = self._member_ranges.get(cls)
        if got is None:
            got = []
            for q in self.members:
                for e in self.r.layouts.contains(cls, q.cls):
                    got.append((q, e + q.lo, e + q.hi))
            self._member_ranges[cls] = got
        return got

    def run(self):
        starts = self.r.function_starts()
        count = 0
        for fn in sweep(self.r, starts):
            count += 1
            self.scan_function(fn)
        self.scan_data()
        return count

    def scan_data(self):
        if not self.globals:
            return
        pe = self.r.pe
        for sec in pe.sections:
            if sec.name not in ('.rdata', '.data'):
                continue
            base = pe.image_base + sec.virtual_address
            raw = pe.data[sec.raw_offset:sec.raw_offset + min(sec.raw_size, sec.virtual_size)]
            for i in range(0, len(raw) - 3, 4):
                v = struct.unpack_from('<I', raw, i)[0]
                for q in self.globals:
                    if q.lo <= v < q.hi:
                        q.data_refs.append({'va': hx(base + i), 'value': hx(v),
                                            'note': self._data_note(base + i)})

    def _data_note(self, va: int) -> str:
        for vt_va, (cls, k) in self.r.vtable_at.items():
            if vt_va <= va < vt_va + 4 * 256:
                return ''
        names = [b.symbol for b in self.r.bindings.by_va.get(va, [])]
        return ', '.join(names)

    def scan_function(self, fn: Function):
        insns = fn.insns
        hits = []
        need_states = bool(self.members)
        if self.globals:
            for i, ins in enumerate(insns):
                for op in ins.operands:
                    if op.type == x86.X86_OP_MEM and not op.mem.segment:
                        v = op.mem.disp & 0xffffffff
                        for q in self.globals:
                            if q.lo <= v < q.hi:
                                kind = 'address' if ins.mnemonic == 'lea' else access_kind(op, ins)
                                if op.mem.index or op.mem.base:
                                    kind += ' indexed'
                                hits.append((i, q, kind, v - q.lo, 'direct', None))
                    elif op.type == x86.X86_OP_IMM:
                        v = op.imm & 0xffffffff
                        for q in self.globals:
                            if q.lo <= v < q.hi:
                                hits.append((i, q, 'address', v - q.lo, 'direct', None))
        if need_states:
            states = self.an.states(fn)
            for i, ins in enumerate(insns):
                st = states[i]
                for op in ins.operands:
                    if op.type != x86.X86_OP_MEM or op.mem.segment:
                        continue
                    base = reg(ins, op.mem.base)
                    t = st.get(base) if base else None
                    if t is None:
                        if self.any_base and base and base not in ('esp', 'ebp'):
                            for q in self.members:
                                if q.lo <= op.mem.disp < q.hi:
                                    kind = 'address' if ins.mnemonic == 'lea' else access_kind(op, ins)
                                    hits.append((i, q, kind, op.mem.disp - q.lo, 'unknown-base', None))
                        continue
                    off = t.delta + op.mem.disp
                    size = max(op.size, 1) if ins.mnemonic != 'lea' else 1
                    for q, lo, hi in self.ranges_in(t.cls):
                        if off < hi and lo < off + size:
                            kind = 'address' if ins.mnemonic == 'lea' else access_kind(op, ins)
                            if op.mem.index:
                                kind += ' indexed'
                            tier = 'confirmed' if t.source in CONFIRMED_SOURCES else f'inferred ({t.source})'
                            hits.append((i, q, kind, off - lo, tier, t))
        if not hits:
            return
        info = self.function_info(fn)
        for i, q, kind, rel, tier, t in hits:
            ins = insns[i]
            bits = None
            if q.bits is not None:
                bits = byte_mask(insns, i)
                if not bits & q.bits:
                    continue
            row = {
                'function': info['va'], 'name': info['name'], 'source': info['source'],
                'va': hx(ins.address), 'insn': f'{ins.mnemonic} {ins.op_str}', 'kind': kind,
                'offset_in_target': rel, 'tier': tier,
                'nearby': self.nearby(insns, i),
            }
            if bits is not None:
                row['bits'] = f'{bits:#04x}'
                if bits & ~q.bits & 0xff:
                    row['kind'] += ' (byte)'
            if t is not None:
                row['typed_as'] = {'class': t.cls, 'delta': t.delta, 'by': t.source, 'at': hx(t.origin)}
            q.accesses.append(row)

    def function_info(self, fn: Function) -> dict:
        got = self.functions.get(fn.va)
        if got:
            return got
        rows = self.r.bindings.by_va.get(fn.va, [])
        src = None
        for b in rows:
            src = source_line(b, self.r.root)
            if src:
                break
        imports, strings = [], []
        for ins in fn.insns:
            for ref in self.refs(ins):
                if ref[0] == 'import' and ref[1] not in imports:
                    imports.append(ref[1])
                elif ref[0] in ('string', '__FILE__') and ref[1] not in strings and len(strings) < 8:
                    strings.append(ref[1])
        placements = sorted({f'{c}+{k:#x}' for c, k in self.r.placements.get(fn.va, [])})
        got = {'va': hx(fn.va), 'end': hx(fn.end), 'name': rows[0].symbol if rows else None,
               'source': f'{src[0]}:{src[1]}' if src else None,
               'this_type': self.r.this_types.get(fn.va), 'vtable_placements': placements[:6],
               'imports': imports, 'strings': strings}
        self.functions[fn.va] = got
        return got

    def refs(self, ins) -> list[tuple[str, str]]:
        out = []
        r = self.r
        for op in ins.operands:
            v = None
            if op.type == x86.X86_OP_IMM:
                v = op.imm & 0xffffffff
                if ins.group(capstone.CS_GRP_CALL) or ins.group(capstone.CS_GRP_JUMP):
                    if ins.group(capstone.CS_GRP_CALL):
                        name = r.bindings.name(v)
                        out.append(('call', name or hx(v)))
                    continue
            elif op.type == x86.X86_OP_MEM and not op.mem.base and not op.mem.index:
                v = op.mem.disp & 0xffffffff
                if v in r.imports and (ins.group(capstone.CS_GRP_CALL) or ins.mnemonic in ('mov', 'jmp')):
                    out.append(('import', r.imports[v]))
                    continue
            if v is None or not r.pe.is_va_mapped(v):
                continue
            if v in r.file_strings:
                out.append(('__FILE__', r.file_strings[v]))
            elif v in r.td_at:
                out.append(('rtti', r.td_at[v]))
            elif v in r.vtable_at:
                c, k = r.vtable_at[v]
                out.append(('vtable', f'{c}+{k:#x}'))
            elif not r.pe.is_code_va(v):
                s = string_at(r.pe, v)
                if s is not None:
                    out.append(('string', s))
        return out

    def nearby(self, insns, i) -> list[str]:
        out = []
        for j in range(max(0, i - self.window), min(len(insns), i + self.window + 1)):
            for kind, val in self.refs(insns[j]):
                item = f'{kind} {val}'
                if item not in out:
                    out.append(item)
        return out


def string_at(pe: PEImage, va: int) -> str | None:
    try:
        off = pe.va_to_offset(va)
    except Exception:
        return None
    raw = pe.data[off:off + 160]
    txt = raw.split(b'\0', 1)[0]
    if len(txt) < 3 or not all(32 <= c < 127 or c in (9, 10, 13) for c in txt):
        return None
    return repr(txt.decode('latin-1'))


# --------------------------------------------------------------------------- report


def summarise(q: Query) -> dict:
    kinds = defaultdict(int)
    tiers = defaultdict(int)
    funcs = set()
    for a in q.accesses:
        kinds[a['kind'].split()[0]] += 1
        tiers[a['tier']] += 1
        funcs.add(a['function'])
    return {'accesses': len(q.accesses), 'functions': len(funcs), 'kinds': dict(kinds),
            'tiers': dict(tiers), 'data_refs': len(q.data_refs)}


def report_text(queries: list[Query], limit: int) -> str:
    lines = []
    for q in queries:
        s = summarise(q)
        lines.append(f'== {q.text}: {q.label}')
        if q.note:
            lines.append(f'   note: {q.note}')
        lines.append(f'   {s["accesses"]} accesses in {s["functions"]} functions; kinds {s["kinds"]}; '
                     f'tiers {s["tiers"]}; {s["data_refs"]} data references')
        for a in q.accesses[:limit]:
            where = a['name'] or '(unbound)'
            if a['source']:
                where += f' [{a["source"]}]'
            typed = ''
            if 'typed_as' in a:
                t = a['typed_as']
                typed = f' via {t["class"]}{t["delta"]:+#x} by {t["by"]}@{t["at"]}'
            lines.append(f'   {a["va"]} in {a["function"]} {where}')
            bits = f' bits {a["bits"]}' if 'bits' in a else ''
            lines.append(f'      {a["kind"]:<17} +{a["offset_in_target"]:#x}{bits} {a["insn"]}  [{a["tier"]}{typed}]')
            if a['nearby']:
                lines.append('      near: ' + ' | '.join(a['nearby'][:10]))
        if len(q.accesses) > limit:
            lines.append(f'   ... {len(q.accesses) - limit} more')
        for d in q.data_refs[:20]:
            lines.append(f'   data {d["va"]} holds {d["value"]} {d["note"]}'.rstrip())
    return '\n'.join(lines) + '\n'


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('queries', nargs='*')
    ap.add_argument('--batch')
    ap.add_argument('--exe', default=os.environ.get('MCM2_EXE') or str(ROOT / 'work/game/mcm2.exe'))
    ap.add_argument('--analysis', default=str(ROOT / 'analysis'))
    ap.add_argument('--root', default=str(ROOT), help='tree whose src/ and samples/ bindings name functions')
    ap.add_argument('--layout', default=str(ROOT / 'work/layout/layout.json'))
    ap.add_argument('--linked-data', default=str(ROOT / 'work/linked-data/report.json'))
    ap.add_argument('--window', type=int, default=8)
    ap.add_argument('--any-base', action='store_true')
    ap.add_argument('--limit', type=int, default=60)
    ap.add_argument('--json')
    a = ap.parse_args(argv)
    texts = list(a.queries)
    if a.batch:
        for line in Path(a.batch).read_text().splitlines():
            line = line.split('#', 1)[0].strip()
            if line:
                texts.append(line)
    if not texts:
        ap.error('no query')
    retail = Retail(Path(a.exe), Path(a.analysis), Path(a.root), Path(a.layout) if a.layout else None)
    sizes = linked_sizes(Path(a.linked_data) if a.linked_data else None)
    queries = [parse_query(t, retail, sizes) for t in texts]
    scanner = Scanner(retail, queries, a.window, a.any_base)
    n = scanner.run()
    sys.stdout.write(f'; {n} retail functions scanned\n')
    sys.stdout.write(report_text(queries, a.limit))
    if a.json:
        out = {'functions_scanned': n, 'queries': [
            {'query': q.text, 'kind': q.kind, 'label': q.label, 'class': q.cls,
             'range': [q.lo, q.hi], 'note': q.note, 'summary': summarise(q),
             'accesses': q.accesses, 'data_refs': q.data_refs} for q in queries],
            'functions': scanner.functions}
        Path(a.json).parent.mkdir(parents=True, exist_ok=True)
        Path(a.json).write_text(json.dumps(out, indent=1) + '\n')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
