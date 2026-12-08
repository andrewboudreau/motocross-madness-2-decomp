#!/usr/bin/env python3
"""Compare the source-built game's initialised data with retail, symbol by symbol.

``tools/linked_accuracy.py`` scores linked code; this tool checks the data the
game links. It reads the build's objects (COFF symbols, section bytes and
relocations) and ``mcm2.map``, places every data symbol of ``.rdata``,
``.data`` and ``.bss`` at its built VA, names the retail VA it stands for and
compares the bytes with relocations resolved.

Built VAs. The map lists publics only; static data (most bring-up tables) is
placed through its section: a section's base is a public's map VA minus its
offset, or follows from a relocation in a placed section of the same object
(the built image holds the relocated value; the object holds the addend).

Retail VAs, by evidence (strongest first; one name, one VA):

* ``bindings``: ``src``/``samples`` ``*.bindings.json`` and calibration cases;
* ``alias``: the other spelling of a ``link_aliases`` pair;
* ``rtti``: the names VC6 gives retail's parsed RTTI by class: ``??_R0`` type
  descriptors, ``??_R1`` base class descriptors (displacements and attributes
  spelled in the name), ``??_R2`` base class arrays, ``??_R3`` hierarchy
  descriptors, and ``??_R4`` locators and ``??_7`` vtables (unqualified for a
  class's only vtable; qualified by a base at that non-virtual offset, or by
  the class itself at offset 0);
* ``code``: an EH table (C++ ``FuncInfo``, SEH scope table) named by the
  prologue of a function bound to retail, in both images;
* ``import``/``library``: ``__imp_`` IAT slots; LIBCMT symbols from the CRT atlas;
* ``name``: a data-range address spelled in the symbol (``DAT_0056d060``,
  ``g_x_0056d060``, ``s_y_0x0056d060``, ``s_gridCounter68a088``);
* ``comment``: the first data-range address of the comment on the defining
  line, or on the first line of the comment block just above it (provisional);
* ``pointer``: the target of a relocated word in a bound symbol takes the
  retail word as its VA (the pointer then compares equal by construction);
* ``content``: a string literal (or char array) whose bytes occur once in
  retail ``.data``, or a GUID (also one DXGUID.LIB links) whose 16 bytes occur
  once in retail game data (equal by construction; it serves pointer
  resolution and coverage).

A name bound to several VAs (header statics, one copy per unit) takes the VA
of the unit's own ``*.bindings.json``. A vtable's COL slot (the word before
``??_7``, which no symbol names) is a ``??_7... [COL]`` row bound 4 bytes
before its vtable.

Retail game data ranges that no bound symbol covers are listed too, split at
anchors, with the instructions that refer into them, and classified (vtable
COL slot, GUID, ``__FILE__`` path, reciprocal constant, data our source lacks...)
with the objects of the bound symbols around them as the likely owner.

Comparison. Plain bytes compare directly; ``.bss`` symbols compare as zeros.
A relocated word compares by target: its retail value must be the retail VA
of the symbol it points to plus the addend. Targets resolve by name, then by
address (inside another placed data symbol, or a bound function). Vtable
slots resolve through function bindings; an adjustor thunk compares equal
when retail's slot holds a thunk with the same adjustment to the bound
target. A pointer to a code label (an EH funclet or SEH filter/handler)
compares equal when the code at both targets normalises the same. An
unresolved target is an unknown pointer: counted, not compared (an unbound
virtual function leaves its slot unknown). IAT slots are skipped.

Extents. A symbol's built size runs to the next symbol of its section (so it
can include alignment padding). Retail extents are inferred: the distance to
the next retail anchor (a bound symbol, an RTTI/vtable address, an absolute
code reference into data, the end of a ``__FILE__`` path, or a retail copy of a
header static found by content). ``smaller`` means retail has nonzero bytes between
our end and that anchor (missing entries, or the target of an overread such
as the chained-trick frame table); ``overlaps`` means our object runs past the
next bound retail symbol.

    python tools/linked_data_accuracy.py [--build work/game-build/build-XXXX]

Writes ``work/linked-data/report.{json,md}`` (ignored).
"""
from __future__ import annotations

import argparse
import bisect
import json
import re
import struct
import sys
from collections import Counter, defaultdict
from dataclasses import dataclass, field
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

DATA_LO, DATA_HI = 0x00550000, 0x0068c4a0   # retail .rdata start .. .data/.bss end
SKIP_SECTIONS = ('.debug', '.drectve', '.CRT$', '.idata', '.edata')
IMAGE_SCN_CNT_CODE, IMAGE_SCN_INIT, IMAGE_SCN_UNINIT = 0x20, 0x40, 0x80
IMAGE_SCN_LNK_INFO, IMAGE_SCN_LNK_REMOVE = 0x200, 0x800
REL_DIR32, REL_DIR32NB, REL_REL32 = 0x0006, 0x0007, 0x0014
SC_STATIC, SC_LABEL = 3, 6
# Retail game data (docs/REBUILD_GAPS.md section layout): game .rdata between the
# IAT and the library .rdata, game .data between .CRT$X* and the LIBCMT .data
# (whose first object is the type_info descriptor at 0x00575b20).
GAME_RANGES = ((0x0055040c, 0x00558e90), (0x005665c0, 0x00575b20))
CODE_LO = 0x00401000
PADDING_SLACK = 7
LABEL_COMPARE_LIMIT = 256
EVIDENCE = ('bindings', 'alias', 'rtti', 'code', 'import', 'library', 'name', 'comment', 'pointer',
            'content')
COL_SUFFIX = ' [COL]'
FILE_PATH = re.compile(rb'[A-Za-z]:\\[^\0]*?([^\\\0]+\.(?:cpp|c|h))\0', re.I)

MAP_LINE = re.compile(r'^\s*([0-9a-fA-F]{4}):([0-9a-fA-F]{8})\s+(\S+)\s+([0-9a-fA-F]{8})\s+'
                      r'(f\s+)?(?:i\s+)?(\S+)\s*$')
# `g_UnknownGlobal_0056a740`, `s_gridCounter68a088`: a retail VA ending the name.
ADDR_IN_NAME = re.compile(r'(?:0x|_|^|(?<=[A-Za-z]))(?:00)?([56][0-9a-fA-F]{5})(?![0-9a-fA-F])')
ADDR_IN_TEXT = re.compile(r'0x(00[56][0-9a-fA-F]{5})(?![0-9a-fA-F])')
DEFINITION = re.compile(
    r'^\s*(?:static\s+|const\s+|volatile\s+|extern\s+"C"\s+)*'
    r'(?:unsigned\s+|signed\s+|struct\s+|class\s+)?[A-Za-z_][\w:<>,]*'
    r'(?:\s*\*+\s*|\s+)(?:const\s+)?(?:\w+::)*([A-Za-z_]\w*)\s*(?:\[[^\]]*\]\s*)*(?:=|;|\(|\{)')


def hx(v: int) -> str:
    return f'0x{v:08x}'


# --------------------------------------------------------------------------- map

@dataclass(frozen=True)
class MapSymbol:
    va: int
    name: str
    obj: str          # 'Foo.obj', 'LIBCMT:x.obj' or '<common>'
    is_func: bool
    section: int


def parse_map(text: str) -> list[MapSymbol]:
    """Every public and static symbol of a VC6 ``/MAP`` (section headers excluded)."""
    out = set()
    for line in text.splitlines():
        m = MAP_LINE.match(line)
        if m:
            out.add(MapSymbol(int(m.group(4), 16), m.group(3), m.group(6), bool(m.group(5)),
                              int(m.group(1), 16)))
    return sorted(out, key=lambda s: (s.va, s.name, s.obj))


# ------------------------------------------------------------------- built data

@dataclass
class Reloc:
    offset: int           # within the symbol
    type: int
    target: str           # COFF symbol name
    target_static: bool   # static, section or label symbol (no unique global name)
    addend: int


@dataclass
class DataSymbol:
    name: str
    obj: str
    section: str          # COFF section name (.data, .rdata, .bss)
    va: int
    size: int
    data: bytes           # object bytes (zeros for .bss)
    relocs: list[Reloc] = field(default_factory=list)
    static: bool = False
    bss: bool = False
    source: str | None = None   # repository-relative .cpp the object was compiled from


def is_data_section(sec) -> bool:
    ch = sec.characteristics
    return (bool(ch & (IMAGE_SCN_INIT | IMAGE_SCN_UNINIT)) and not ch & IMAGE_SCN_CNT_CODE
            and not ch & (IMAGE_SCN_LNK_INFO | IMAGE_SCN_LNK_REMOVE)
            and not sec.name.startswith(SKIP_SECTIONS))


def is_section_symbol(obj, s) -> bool:
    return s.storage_class == 3 and s.value == 0 and s.aux_count and s.section_number > 0 \
        and obj.section(s.section_number).name == s.name


def _u32(data: bytes, off: int) -> int:
    return struct.unpack_from('<I', data, off)[0] if 0 <= off <= len(data) - 4 else 0


def section_bases(obj, publics: dict[str, int], read_built) -> dict[int, int]:
    """Section number -> built VA for the sections of ``obj`` that can be placed.

    ``publics`` maps this object's public names to map VAs; ``read_built(va)``
    reads a built dword. A relocation in a placed section to a static symbol
    or code label of an unplaced section places that section: DIR32 holds
    target + addend, REL32 holds target + addend - (site + 4). Labels chain a
    function's ``.text`` to its EH funclets (``.text$x``) and those to its
    ``FuncInfo`` (``.xdata$x``).
    """
    bases: dict[int, int] = {}
    for s in obj.symbols:
        # The map's static section lists static functions (`_$E2`) by object too.
        if s.section_number > 0 and (s.storage_class == 2 or s.type == 0x20) and s.name in publics:
            bases.setdefault(s.section_number, publics[s.name] - s.value)
    changed = True
    while changed:
        changed = False
        for r in obj.relocations:
            if r.section_number not in bases or r.type not in (REL_DIR32, REL_REL32):
                continue
            t = obj.symbol_by_index.get(r.symbol_index)
            if (t is None or t.section_number <= 0 or t.section_number in bases
                    or t.storage_class not in (SC_STATIC, SC_LABEL)):
                continue
            sec = obj.section(r.section_number)
            addend = _u32(obj.data, sec.raw_ptr + r.virtual_address) if sec.raw_ptr else 0
            site = bases[r.section_number] + r.virtual_address
            word = read_built(site)
            if word is None:
                continue
            target = (word - addend) if r.type == REL_DIR32 else (word - addend + site + 4)
            bases[t.section_number] = (target - t.value) & 0xffffffff
            changed = True
    return bases


def object_data_symbols(obj, obj_name: str, bases: dict[int, int]) -> list[DataSymbol]:
    """Data symbols of placed sections, sized to the next symbol of their section."""
    by_sec: dict[int, list] = defaultdict(list)
    for s in obj.symbols:
        if s.section_number <= 0 or s.storage_class not in (2, 3) or is_section_symbol(obj, s):
            continue
        if s.type == 0x20:
            continue
        sec = obj.section(s.section_number)
        if is_data_section(sec):
            by_sec[s.section_number].append(s)
    out = []
    for secnum, syms in sorted(by_sec.items()):
        if secnum not in bases:
            continue
        sec = obj.section(secnum)
        bss = bool(sec.characteristics & IMAGE_SCN_UNINIT) or not sec.raw_ptr
        raw = bytes(sec.raw_size) if bss else obj.data[sec.raw_ptr:sec.raw_ptr + sec.raw_size]
        starts = sorted({s.value for s in syms} | {sec.raw_size})
        rels = [r for r in obj.relocations if r.section_number == secnum]

        def relocs_in(lo: int, hi: int) -> list[Reloc]:
            got = []
            for r in rels:
                if lo <= r.virtual_address < hi:
                    t = obj.symbol_by_index.get(r.symbol_index)
                    got.append(Reloc(r.virtual_address - lo, r.type, t.name if t else '?',
                                     bool(t and t.storage_class != 2), _u32(raw, r.virtual_address)))
            return got
        first = min(syms, key=lambda s: (s.value, s.name))
        if first.name.startswith('??_7') and first.value == 4 and relocs_in(0, 4):
            # The vtable's complete object locator pointer: the word before ``??_7``.
            out.append(DataSymbol(first.name + COL_SUFFIX, obj_name, sec.name, bases[secnum], 4,
                                  raw[:4], relocs_in(0, 4), False, bss))
        for s in sorted(syms, key=lambda s: (s.value, s.name)):
            end = starts[bisect.bisect_right(starts, s.value)] if s.value < sec.raw_size else s.value
            out.append(DataSymbol(s.name, obj_name, sec.name, bases[secnum] + s.value, end - s.value,
                                  raw[s.value:end], relocs_in(s.value, end), s.storage_class == 3, bss))
    return out


def code_labels(obj, bases: dict[int, int]) -> dict[int, int]:
    """Built VA -> extent of each code label (``$L``) in a placed code section.

    The extent runs to the next label or the end of the section: an EH funclet
    in ``.text$x``, or an SEH filter/handler inside its function.
    """
    by_sec: dict[int, list[int]] = defaultdict(list)
    for s in obj.symbols:
        if s.storage_class == SC_LABEL and s.section_number in bases \
                and obj.section(s.section_number).characteristics & IMAGE_SCN_CNT_CODE:
            by_sec[s.section_number].append(s.value)
    out = {}
    for secnum, values in by_sec.items():
        ends = sorted(set(values)) + [obj.section(secnum).raw_size]
        for k, v in enumerate(ends[:-1]):
            out[bases[secnum] + v] = ends[k + 1] - v
    return out


def common_symbols(objects: dict[str, object], map_syms: list[MapSymbol]) -> list[DataSymbol]:
    """``<common>`` storage: size is the largest declaration among the objects."""
    sizes: dict[str, int] = {}
    for obj in objects.values():
        for s in obj.symbols:
            if s.section_number == 0 and s.storage_class == 2 and s.value > 0:
                sizes[s.name] = max(sizes.get(s.name, 0), s.value)
    return [DataSymbol(m.name, '<common>', '.bss', m.va, sizes[m.name], bytes(sizes[m.name]),
                       bss=True)
            for m in map_syms if m.obj == '<common>' and m.name in sizes]


# --------------------------------------------------------------------- names

def symbol_category(name: str) -> str:
    if name.startswith('??_C@') or re.match(r'_?\$SG\d+$', name):
        return 'string'
    if name.startswith('__real@'):
        return 'real'
    if name.startswith(('??_7', '??_8')):
        return 'vtable'
    if name.startswith('??_R'):
        return 'rtti'
    if name.startswith(('__imp_', '\x7f')):
        return 'import'
    if '$unwind' in name or name.startswith(('$T', '__ehfuncinfo', '__unwindtable', '__tryblocktable',
                                              '__catchsym', '__TI', '__CT', '__CTA')):
        return 'eh'
    if re.search(r'(?:^_|\b)(?:IID|CLSID|GUID|DPSPGUID|DPAID|DSPROPSETID|MSPID|LIBID)_', name) or 'U_GUID@@' in name:
        return 'guid'
    return 'game'


def base_name(name: str) -> str | None:
    """Source identifier of a data symbol: ``?x@Cls@@3HA`` -> ``x``, ``_x`` -> ``x``."""
    if name.startswith('?') and not name.startswith('??'):
        m = re.match(r'\?([^@?]+)@', name)
        return m.group(1) if m else None
    m = re.match(r'_([A-Za-z_]\w*)$', name)
    return m.group(1) if m else None


def mangled_scalar(name: str) -> bool:
    """A C++ global whose mangled type is a scalar (not a pointer or array)."""
    return bool(re.match(r'\?[^@?]+@(?:[^@]+@)*@[23](?:_[NJK]|[CDEFGHIJKMNO])[AB]$', name))


def address_in_name(name: str) -> int | None:
    ident = base_name(name) or name
    hits = {int(m.group(1), 16) for m in ADDR_IN_NAME.finditer(ident)}
    hits = {v for v in hits if DATA_LO <= v < DATA_HI}
    return hits.pop() if len(hits) == 1 else None


def comment_addresses(text: str) -> dict[str, int]:
    """Identifier -> retail VA from a comment on its defining line (or the block above).

    Only file-scope-looking definitions count; the address must lie in retail
    data. Provisional evidence: a comment can name a related address.
    """
    out: dict[str, int] = {}
    lines = text.splitlines()
    for i, line in enumerate(lines):
        if line.lstrip().startswith(('//', '#', '/*', '*')) or line.startswith((' ', '\t')):
            continue
        code, _, comment = line.partition('//')
        m = DEFINITION.match(code)
        if not m or m.group(1) in out:
            continue
        hit = ADDR_IN_TEXT.search(comment)
        following = lines[i + 1] if i + 1 < len(lines) else ''
        if not hit and not DEFINITION.match(following.partition('//')[0]):
            # A comment block above a single definition (not above a run of them).
            j = i - 1
            while j >= 0 and lines[j].lstrip().startswith('//'):
                j -= 1
            if j + 1 < i:
                hit = re.match(r'\s*//\s*0x(00[56][0-9a-fA-F]{5})\b', lines[j + 1])
        if hit:
            va = int(hit.group(1), 16)
            if DATA_LO <= va < DATA_HI:
                out[m.group(1)] = va
    return out


def string_content_index(pe) -> dict[bytes, list[tuple[int, bool]]]:
    """Retail ``.data`` NUL-terminated runs at 4-aligned starts -> [(VA, follows a zero byte)].

    VC6 aligns ``??_C`` COMDATs to 4, so a literal starts 4-aligned after a
    zero byte (the previous literal's NUL or padding), unless nonzero data
    precedes it. A start inside a longer string is the weaker kind.
    """
    sec = next(s for s in pe.sections if s.name == '.data')
    raw = pe.data[sec.raw_offset:sec.raw_offset + min(sec.raw_size, sec.virtual_size)]
    base = pe.image_base + sec.virtual_address
    out: dict[bytes, list[tuple[int, bool]]] = defaultdict(list)
    for off in range(0, len(raw), 4):
        end = raw.find(b'\0', off)
        if end < 0 or end - off > 4096:
            continue
        out[raw[off:end + 1]].append((base + off, off == 0 or raw[off - 1] == 0))
    return out


def unique_string(hits: list[tuple[int, bool]]) -> int | None:
    strong = [va for va, clean in hits if clean]
    if len(strong) == 1:
        return strong[0]
    if not strong and len(hits) == 1:
        return hits[0][0]
    return None


# ------------------------------------------------------------------ comparison

def interpret(word: bytes) -> str:
    if len(word) < 4:
        return word.hex()
    u = struct.unpack('<I', word)[0]
    i = struct.unpack('<i', word)[0]
    f = struct.unpack('<f', word)[0]
    text = f'0x{u:08x} ({i}'
    if f == f and 1e-6 < abs(f) < 1e9:
        text += f', {f:.7g}f'
    return text + ')'


def compare(sym_bytes: bytes, relocs: list[tuple[int, int, int | None]], retail: bytes) -> dict:
    """Compare a built symbol with retail bytes.

    ``relocs``: (offset, width, expected retail word or None) for each
    relocated field; None marks an unknown target (masked). Returns byte
    counts and the differing words.
    """
    n = len(sym_bytes)
    kind = bytearray(n)              # 0 plain, 1 resolved pointer, 2 unknown pointer
    expect = {}
    for off, width, value in relocs:
        for k in range(off, min(n, off + width)):
            kind[k] = 2 if value is None else 1
        if value is not None:
            expect[off] = struct.pack('<I', value & 0xffffffff)[:width]
    diffs = []
    equal = different = unknown = 0
    pointer_diffs = []
    for off, width, value in relocs:
        if value is None:
            unknown += min(width, n - off)
            continue
        got = retail[off:off + width]
        if got == expect[off]:
            equal += len(got)
        else:
            different += width
            pointer_diffs.append({'offset': off, 'built': expect[off].hex(), 'retail': got.hex()})
    for k in range(n):
        if kind[k]:
            continue
        if sym_bytes[k] == retail[k]:
            equal += 1
        else:
            different += 1
            diffs.append(k)
    words = sorted({k & ~3 for k in diffs})
    return {'equal': equal, 'different': different, 'unknown_pointer': unknown,
            'diff_bytes': diffs, 'diff_words': words, 'pointer_diffs': pointer_diffs}


def padding_only(diffs: list[int], sym_bytes: bytes) -> bool:
    """Differences confined to the zero bytes after the last nonzero byte, within 3 bytes of the end."""
    if not diffs:
        return False
    last = len(sym_bytes.rstrip(b'\0'))
    return min(diffs) >= max(last, len(sym_bytes) - 3)


# ------------------------------------------------------------------ the image

class RetailImage:
    """Retail bytes by VA; zero past a section's file data (``.bss``)."""

    def __init__(self, pe):
        self.pe = pe
        self.base = pe.image_base

    def read(self, va: int, size: int) -> bytes:
        out = bytearray(size)
        for s in self.pe.sections:
            lo = self.base + s.virtual_address
            hi = lo + max(s.virtual_size, s.raw_size)
            a, b = max(va, lo), min(va + size, hi)
            if a >= b:
                continue
            file_hi = lo + min(s.raw_size, max(s.virtual_size, s.raw_size))
            fb = min(b, file_hi)
            if a < fb:
                off = s.raw_offset + (a - lo)
                out[a - va:fb - va] = self.pe.data[off:off + (fb - a)]
        return bytes(out)


# ------------------------------------------------------------------ resolution

def msvc_number(v: int) -> str:
    """A number as MSVC mangles it: 0 -> ``A@``, 1..10 -> ``0``..``9``, -1 -> ``?0``, 16 -> ``BA@``."""
    if v < 0:
        return '?' + msvc_number(-v)
    if 1 <= v <= 10:
        return str(v - 1)
    digits = ''
    while v:
        digits = 'ABCDEFGHIJKLMNOP'[v & 15] + digits
        v >>= 4
    return (digits or 'A') + '@'


def rtti_symbol_names(classes, word) -> dict[str, set[int]]:
    """VC6 symbol names -> retail VAs for parsed RTTI (``mcm2tool.rtti.RTTIClass`` records).

    ``word(va)`` reads a retail dword (the base class array pointer and its
    entries). A vtable (and its locator) takes the unqualified name when it is
    the class's only one, else a qualifier per base at its non-virtual offset
    (``??_7Bike@@6BGameObject@@@``) and, at offset 0, the class itself
    (``??_7Character@@6B0@@``). A name that comes out with two VAs stays
    unbound.
    """
    out: dict[str, set[int]] = defaultdict(set)
    for c in classes:
        if not c.decorated.startswith('.?A'):
            continue
        scope = c.decorated[4:]                    # `X@@`, `Inner@Outer@@`
        out['??_R0' + c.decorated[1:] + '@8'].add(c.type_descriptor_va)
        if c.class_hierarchy_va:
            out['??_R3' + scope + '8'].add(c.class_hierarchy_va)
            bca = word(c.class_hierarchy_va + 12)
            out['??_R2' + scope + '8'].add(bca)
            for k, b in enumerate(c.bases):
                spelled = ''.join(msvc_number(v) for v in (b.mdisp, b.pdisp, b.vdisp, b.attributes))
                out['??_R1' + spelled + b.decorated[4:] + '8'].add(word(bca + 4 * k))
        records = c.vtable_records
        for rec in records:
            quals = {b.decorated[4:] for b in c.bases[1:] if b.pdisp == -1 and b.mdisp == rec.object_offset}
            if len(records) == 1:
                quals.add('')
            elif rec.object_offset == 0:
                quals.add('0@')
            for q in quals:
                out['??_R4' + scope + '6B' + q + '@'].add(rec.complete_object_locator_va)
                for vt in rec.vtables:
                    out['??_7' + scope + '6B' + q + '@'].add(vt)
    return dict(out)


def rtti_names(pe) -> dict[str, set[int]]:
    from mcm2tool.rtti import parse_rtti
    img = RetailImage(pe)
    return rtti_symbol_names(parse_rtti(pe), lambda va: struct.unpack('<I', img.read(va, 4))[0])


def load_retail_names(root: Path, retail_pe=None) -> dict[str, tuple[set[int], str]]:
    """Symbol -> (retail VAs, evidence) from bindings, aliases, RTTI, imports and the CRT atlas."""
    from tools.audit_game_vtables import load_bindings
    names: dict[str, tuple[set[int], str]] = {}
    for sym, vas in load_bindings(root).items():
        names[sym] = (set(vas), 'bindings')
    spec_path = root / 'config/game_build.json'
    if spec_path.is_file():
        aliases = json.loads(spec_path.read_text()).get('link_aliases', {})
        for a, b in sorted(aliases.items()):
            for x, y in ((a, b), (b, a)):
                if x in names and y not in names:
                    names[y] = (names[x][0], 'alias')
    if retail_pe is not None:
        for sym, vas in rtti_names(retail_pe).items():
            names.setdefault(sym, (vas, 'rtti'))
    analysis = root / 'analysis'
    tds = analysis / 'rtti_type_descriptors.json'
    if tds.is_file():
        for td in json.loads(tds.read_text()):
            decorated = td.get('decorated', '')
            if decorated.startswith('.?A'):
                # `.?AVArcadeObject@@` -> `??_R0?AVArcadeObject@@@8` (the symbol drops the '.').
                names.setdefault('??_R0' + decorated[1:] + '@8', ({int(td['va'], 16)}, 'rtti'))
    vts = analysis / 'vtables.json'
    if vts.is_file():
        per_class: dict[str, set[int]] = defaultdict(set)
        for vt in json.loads(vts.read_text()):
            if vt.get('object_offset') == 0 and '<' not in vt['class']:
                per_class[vt['class']].add(int(vt['vtable_va'], 16))
        for cls, vas in per_class.items():
            scoped = '@'.join(reversed(cls.split('::')))
            names.setdefault(f'??_7{scoped}@@6B@', (vas, 'rtti'))
    atlas = root / 'work/vc6-crt-atlas/atlas.json'
    if atlas.is_file():
        per: dict[str, set[int]] = defaultdict(set)
        for m in json.loads(atlas.read_text()).get('libcmt', {}).get('matches', []):
            per[m['symbol']].add(int(m['target_va']))
        for sym, vas in per.items():
            names.setdefault(sym, (vas, 'library'))
    if retail_pe is not None:
        for name, va in iat_slots(retail_pe).items():
            names.setdefault(name, ({va}, 'import'))
    return names


def add_fragment_names(names: dict[str, tuple[set[int], str]], map_text: str,
                       root: Path = ROOT) -> int:
    """Bind the functions a manifest entry or calibration case names only by part of a
    symbol; returns the count.

    The census resolves each such text against the build's linked functions
    (``tools/linked_accuracy.py``'s ``target_symbols`` and ``case_symbols``: the one
    unbound linked symbol that contains it, over the map or in the entry's own unit)
    and scores it like a binding, so a vtable slot that names such a function
    compares like any bound slot.
    """
    from tools.linked_accuracy import case_symbols, parse_functions, target_symbols
    funcs = parse_functions(map_text)
    bound = {n for n, (_, evidence) in names.items() if evidence == 'bindings'}
    added = 0
    for resolve in (target_symbols, case_symbols):
        for sym, va in resolve(funcs, bound, root).items():
            bound.add(sym)
            if sym not in names:
                names[sym] = ({va}, 'bindings')
                added += 1
    return added


def add_purecall_name(names: dict[str, tuple[set[int], str]], funcs_by_va: dict[int, list[str]],
                      built_pe, retail_pe) -> bool:
    """Bind LIBCMT's ``__purecall``, too short for the CRT atlas, by its content.

    The vtable audit's ``find_purecall`` looks for the built body in retail's
    code with its call operand masked; a single hit binds it (evidence
    ``content``), so the slots of pure virtual functions compare like any other.
    """
    from tools.audit_game_vtables import find_purecall
    built = next((va for va, ns in funcs_by_va.items() if '__purecall' in ns), None)
    if '__purecall' in names or built is None:
        return False
    found = find_purecall(retail_pe, built_pe, built)
    if len(found) != 1:
        return False
    names['__purecall'] = (found, 'content')
    return True


def unit_bindings(root: Path) -> dict[str, dict[str, int]]:
    """``dir/Unit`` (lower case, no suffix) -> symbol -> VA, per ``dir/Unit.bindings.json``.

    Header statics (``kVec3XAxis``, ``g_gridRow16``) have one copy per unit, so
    their name binds many VAs; the unit's own bindings file picks its copy.
    """
    out: dict[str, dict[str, int]] = {}
    for tree in ('src', 'samples'):
        for path in sorted((root / tree).rglob('*.bindings.json')):
            try:
                data = json.loads(path.read_text(encoding='utf-8'))
            except (OSError, ValueError):
                continue
            if not isinstance(data, dict):
                continue
            key = path.relative_to(root).as_posix()[:-len('.bindings.json')].lower()
            out[key] = {k: int(v, 16) for k, v in data.items()
                        if isinstance(v, str) and v.startswith('0x')}
    return out


def iat_slots(pe) -> dict[str, int]:
    """``__imp__Name@N``-style keys (``__imp__Name`` prefix match) -> retail IAT slot VA."""
    out = {}
    if len(pe.directories) < 2 or not pe.directories[1][0]:
        return out
    off = pe.rva_to_offset(pe.directories[1][0])
    while True:
        oft, _, _, name_rva, ft = struct.unpack_from('<IIIII', pe.data, off)
        if not (oft or name_rva or ft):
            break
        to = pe.rva_to_offset(oft or ft)
        slot = ft
        while True:
            val = pe.u32(to)
            if val == 0:
                break
            if not val & 0x80000000:
                fn = pe.read_c_string_at_offset(pe.rva_to_offset(val) + 2)
                out['__imp__' + fn] = pe.image_base + slot
            to += 4
            slot += 4
        off += 20
    return out


def import_key(name: str) -> str | None:
    m = re.match(r'(__imp__[A-Za-z_]\w*?)(?:@\d+)?$', name)
    return m.group(1) if m else None


@dataclass
class Binding:
    va: int
    evidence: str


def bind_symbols(syms: list[DataSymbol], names: dict, comments: dict[str, dict[str, int]],
                 strings: dict | None,
                 units: dict[str, dict[str, int]] | None = None) -> tuple[dict[int, Binding], dict[int, str]]:
    """Index of ``syms`` -> Binding; second dict notes why a symbol stayed unbound."""
    bound: dict[int, Binding] = {}
    why: dict[int, str] = {}
    for i, s in enumerate(syms):
        got = names.get(s.name)
        if got is None and s.name.startswith('__imp_'):
            got = names.get(import_key(s.name) or '')
        if got is not None:
            vas = {v for v in got[0] if DATA_LO <= v < DATA_HI}
            if len(vas) > 1 and units and s.source:
                own = units.get(s.source.rsplit('.', 1)[0].lower(), {}).get(s.name)
                if own in vas:
                    vas = {own}
            if len(vas) == 1:
                bound[i] = Binding(vas.pop(), got[1])
                continue
            if len(vas) > 1:
                why[i] = f'{got[1]}: {len(vas)} retail VAs'
                continue
        va = address_in_name(s.name)
        if va is not None:
            bound[i] = Binding(va, 'name')
            continue
        ident = base_name(s.name)
        va = comments.get(s.obj, {}).get(ident) if ident else None
        if va is not None:
            bound[i] = Binding(va, 'comment')
            continue
        cat = symbol_category(s.name)
        if strings is not None and b'\0' in s.data and (
                (cat == 'string' and s.data.endswith(b'\0'))
                or (cat == 'game' and s.data[:1] != b'\0' and is_text(s.data))):   # char arrays
            text = s.data[:s.data.index(b'\0') + 1]
            hits = strings.get(text, [])
            va = unique_string(hits)
            if va is not None:
                bound[i] = Binding(va, 'content')
                continue
            why[i] = f'string: {len(hits)} retail occurrences'
    return bound, why


def bind_by_pointer(syms: list[DataSymbol], bound: dict[int, Binding], read_built, retail) -> int:
    """Bind unbound data symbols that bound symbols point at, to retail's pointer value.

    A relocated word with addend 0 that points at the start of exactly one
    unbound symbol: retail's word at the same place is that symbol's retail VA
    (evidence ``pointer``; the pointer itself then compares equal by
    construction). Repeats until nothing new binds; returns the count.
    """
    starts: dict[int, list[int]] = defaultdict(list)
    for i, s in enumerate(syms):
        starts[s.va].append(i)
    added = 0
    changed = True
    while changed:
        changed = False
        for i, b in sorted(bound.items()):
            sym = syms[i]
            for r in sym.relocs:
                if r.type != REL_DIR32 or r.addend:
                    continue
                targets = [k for k in starts.get(read_built(sym.va + r.offset), ()) if k not in bound]
                if len(targets) != 1:
                    continue
                word = struct.unpack('<I', retail.read(b.va + r.offset, 4))[0]
                if DATA_LO <= word < DATA_HI:
                    bound[targets[0]] = Binding(word, 'pointer')
                    added += 1
                    changed = True
    return added


def bind_col_slots(syms: list[DataSymbol], bound: dict[int, Binding]) -> int:
    """Bind each ``[COL]`` row 4 bytes before its bound vtable, with the vtable's evidence."""
    vtables = {(s.obj, s.va): i for i, s in enumerate(syms) if s.name.startswith('??_7') and i in bound}
    added = 0
    for i, s in enumerate(syms):
        if s.name.endswith(COL_SUFFIX) and i not in bound:
            k = vtables.get((s.obj, s.va + 4))
            if k is not None and syms[k].name == s.name[:-len(COL_SUFFIX)]:
                bound[i] = Binding(bound[k].va - 4, bound[k].evidence)
                added += 1
    return added


def frame_table(read, va: int) -> tuple[str, int] | None:
    """('funcinfo' | 'scopetable', VA) named by a function's EH prologue, or None.

    C++ EH: ``push -1; push handler`` where the handler is ``mov eax, FuncInfo;
    jmp ___CxxFrameHandler`` (VC6 can schedule the fs:[0] load and other loads
    around the two pushes). SEH: ``push -1; push scopetable; push
    __except_handler3``. ``read(va, n)`` reads image bytes.
    """
    from tools.eh_funcinfo import PROLOGUE_BYTES, handler_operand_offset
    code = read(va, PROLOGUE_BYTES)
    off = handler_operand_offset(code)
    if off is None:
        return None
    imm = struct.unpack_from('<I', code, off)[0]
    if code[off + 4:off + 5] == b'\x68':
        return 'scopetable', imm
    return handler_table(read, imm)


def handler_table(read, stub: int) -> tuple[str, int] | None:
    """('funcinfo', VA) named by a C++ EH handler ``mov eax, FuncInfo; jmp``, or None."""
    from tools.eh_funcinfo import MAGIC
    code = read(stub, 5)
    if code[:1] != b'\xb8':
        return None
    info = struct.unpack_from('<I', code, 1)[0]
    if struct.unpack('<I', read(info, 4))[0] == MAGIC:
        return 'funcinfo', info
    return None


def retail_frame_table(name: str, source: str | None, names: dict,
                       units: dict[str, dict[str, int]], read) -> tuple[str, int] | None:
    """The retail EH table of the built function ``name`` from unit ``source``, or None.

    Through the function's binding and its retail prologue, else through the
    binding of its handler stub (``NAME$ehhandler``, the census's key). The
    unit's own bindings file comes first: a unit's ``_$E`` initializers are
    statics that other units bind under the same names.
    """
    unit = units.get(source.rsplit('.', 1)[0].lower(), {}) if source else {}

    def retail_va(key: str) -> int | None:
        if key in unit:
            return unit[key]
        got = names.get(key)
        if got and got[1] == 'bindings' and len(got[0]) == 1:
            return next(iter(got[0]))
        return None

    va = retail_va(name)
    if va is not None and CODE_LO <= va < DATA_LO:
        return frame_table(read, va)
    stub = retail_va(name + '$ehhandler')
    if stub is not None and CODE_LO <= stub < DATA_LO:
        return handler_table(read, stub)
    return None


def bind_by_code(syms: list[DataSymbol], bound: dict[int, Binding], names: dict,
                 functions, read_built, read_retail,
                 units: dict[str, dict[str, int]] | None = None) -> int:
    """Bind EH tables through the functions that own them (evidence ``code``).

    ``functions`` lists (built function name, built VA). A function whose
    prologue names a table in our image, and whose retail table
    (``retail_frame_table``, with ``units`` from ``unit_bindings``) is of the
    same kind, binds the built table symbol at its built address to retail's.
    """
    starts: dict[int, list[int]] = defaultdict(list)
    for i, s in enumerate(syms):
        starts[s.va].append(i)
    added = 0
    for name, built_va in sorted(functions):
        ours = frame_table(read_built, built_va)
        if not ours:
            continue
        free = [k for k in starts.get(ours[1], ()) if k not in bound]
        if len(free) != 1:
            continue
        theirs = retail_frame_table(name, syms[free[0]].source, names, units or {}, read_retail)
        if theirs and theirs[0] == ours[0]:
            bound[free[0]] = Binding(theirs[1], 'code')
            added += 1
    return added


def bind_by_content(syms: list[DataSymbol], bound: dict[int, Binding], retail, ranges) -> int:
    """Bind unbound GUIDs whose 16 bytes occur once, dword-aligned, in retail ``ranges``."""
    hay = [(lo, retail.read(lo, hi - lo)) for lo, hi in ranges]
    added = 0
    for i, s in enumerate(syms):
        if i in bound or symbol_category(s.name) != 'guid' or len(s.data) < 16 or not s.data[:16].strip(b'\0'):
            continue
        hits = []
        for lo, blob in hay:
            at = blob.find(s.data[:16])
            while at >= 0:
                if (lo + at) % 4 == 0:
                    hits.append(lo + at)
                at = blob.find(s.data[:16], at + 1)
        if len(hits) == 1:
            bound[i] = Binding(hits[0], 'content')
            added += 1
    return added


def library_guids(map_syms: list[MapSymbol], read_built) -> list[DataSymbol]:
    """GUIDs the build links from a library (``DXGUID:guid34.obj``), 16 bytes each from the built image."""
    return [DataSymbol(m.name, m.obj, '.rdata', m.va, 16, read_built(m.va, 16))
            for m in map_syms if not m.is_func and ':' in m.obj and symbol_category(m.name) == 'guid']


class Resolver:
    """Built pointer -> retail VA, by target name or by built address.

    With both images (``built``/``retail``: ``read(va, n)``), a slot that holds
    an adjustor thunk resolves when retail's slot holds a thunk with the same
    adjustment to the bound target, and a pointer to a code label (``labels``:
    built VA -> extent) when ``code_equal(built_va, retail_va, size)`` holds.
    """

    def __init__(self, syms, bound, names, funcs_by_va: dict[int, list[str]], built=None, retail=None,
                 labels: dict[int, int] | None = None, code_equal=None):
        self.names = names
        self.syms = syms
        self.bound = bound
        self.funcs = funcs_by_va
        self.built, self.retail = built, retail
        self.labels = labels or {}
        self.code_equal = code_equal
        self.resolved_by = Counter()
        order = sorted(range(len(syms)), key=lambda i: (syms[i].va, -syms[i].size))
        self.starts = [syms[i].va for i in order]
        self.order = order
        self.by_name = {}
        for i, s in enumerate(syms):
            if i in bound and not s.static:
                self.by_name.setdefault(s.name, bound[i].va)

    def by_symbol(self, name: str) -> int | None:
        if name in self.by_name:
            return self.by_name[name]
        got = self.names.get(name)
        if got:
            vas = set(got[0])
            if len(vas) == 1:
                return next(iter(vas))
        return None

    def by_address(self, va: int) -> int | None:
        k = bisect.bisect_right(self.starts, va) - 1
        while k >= 0 and self.starts[k] > va - 0x40000:
            i = self.order[k]
            s = self.syms[i]
            if s.va <= va < s.va + max(s.size, 1) and i in self.bound:
                return self.bound[i].va + (va - s.va)
            if s.va <= va < s.va + s.size:
                return None
            k -= 1
        for name in self.funcs.get(va, ()):
            got = self.by_symbol(name)
            if got is not None:
                return got
        return None

    def thunk_equal(self, built_va: int, retail_va: int) -> bool:
        from tools.audit_game_vtables import thunk_target
        if self.built is None or self.retail is None:
            return False
        ours = thunk_target(self.built.read(built_va, 24), built_va)
        theirs = thunk_target(self.retail.read(retail_va, 24), retail_va)
        if not ours or not theirs or ours[1] is None or ours[1] != theirs[1]:
            return False
        want = self.by_address(ours[0])
        return want is not None and want == theirs[0]

    def expected(self, r: Reloc, built_word: int | None, retail_word: int | None = None) -> int | None:
        if r.type != REL_DIR32:
            return None
        if not r.target_static:
            got = self.by_symbol(r.target)
            if got is not None:
                return got + r.addend
        got = self.by_address(built_word) if built_word is not None else None
        if got is not None or built_word is None or retail_word is None:
            return got
        size = self.labels.get(built_word)
        if size and self.code_equal and self.code_equal(built_word, retail_word,
                                                         min(size, LABEL_COMPARE_LIMIT)):
            self.resolved_by['code label'] += 1
            return retail_word
        if not size and self.thunk_equal(built_word, retail_word):
            self.resolved_by['thunk'] += 1
            return retail_word
        return None


# ------------------------------------------------------------------ extents

def retail_anchors(names, bound_vas, code_refs) -> tuple[list[int], list[int]]:
    """Sorted retail VAs where a known object starts (bound) and every anchor (bound + code refs)."""
    known = {v for vas, _ in names.values() for v in vas if DATA_LO <= v < DATA_HI} | set(bound_vas)
    every = known | {v for v in code_refs if DATA_LO <= v < DATA_HI}
    return sorted(known), sorted(every)


def next_after(pool: list[int], va: int) -> int | None:
    i = bisect.bisect_right(pool, va)
    return pool[i] if i < len(pool) else None


def is_text(blob: bytes) -> bool:
    """NUL-separated printable text (with padding), at least one 4-character run."""
    parts = [p for p in blob.split(b'\0') if p]
    return bool(parts) and any(len(p) >= 4 for p in parts) and all(
        all(32 <= c < 127 or c in (9, 10, 13) for c in p) for p in parts)


def content_copies(retail, blobs: list[bytes], ranges) -> list[tuple[int, int]]:
    """Dword-aligned retail VAs (start, end) in ``ranges`` holding one of ``blobs``.

    Unbound header statics (one copy per unit, e.g. the grid row tables) are
    located by content, so their copies neither pad a neighbour's extent nor
    show up as uncovered data.
    """
    out = set()
    for lo, hi in ranges:
        hay = retail.read(lo, hi - lo)
        for blob in blobs:
            at = hay.find(blob)
            while at >= 0:
                if (lo + at) % 4 == 0:
                    out.add((lo + at, lo + at + len(blob)))
                at = hay.find(blob, at + 1)
    return sorted(out)


def uncovered_runs(retail, covered: list[tuple[int, int]], ranges, anchors: list[int],
                   sources: dict[int, list[int]], func_of=None, game_code_hi: int | None = None) -> list[dict]:
    """Retail game data with nonzero bytes that no bound built symbol covers.

    Each uncovered stretch of ``ranges`` is split at retail anchors; pieces
    with a nonzero byte are returned with the code instructions that refer
    into them (``sources``: target VA -> instruction VAs), the addresses they
    name, with ``func_of(va)`` the functions they lie in, and with
    ``game_code_hi`` how many of them lie below it (in game code).
    """
    out = []
    iv = sorted(covered)
    for lo, hi in ranges:
        blob = retail.read(lo, hi - lo)
        mask = bytearray(hi - lo)
        for a, b in iv:
            if b <= lo or a >= hi:
                continue
            mask[max(a, lo) - lo:min(b, hi) - lo] = b'\1' * (min(b, hi) - max(a, lo))
        cuts = sorted({v - lo for v in anchors if lo <= v < hi})
        va = lo
        while va < hi:
            if mask[va - lo]:
                va += 1
                continue
            end = va + 1
            while end < hi and not mask[end - lo]:
                end += 1
            points = [va] + [lo + c for c in cuts if va < lo + c < end] + [end]
            for a, b in zip(points, points[1:]):
                piece = blob[a - lo:b - lo]
                nonzero = sum(1 for x in piece if x)
                if not nonzero:
                    continue
                refs = sorted({s for t in range(a, b) for s in sources.get(t, ())})
                targets = sorted({t for t in range(a, b) if sources.get(t)})
                funcs = sorted({f for f in map(func_of, refs) if f}) if func_of else []
                out.append({'va': hx(a), 'size': b - a, 'nonzero': nonzero, 'text': is_text(piece),
                            'code_refs': [hx(s) for s in refs[:6]], 'code_ref_count': len(refs),
                            'targets': [hx(t) for t in targets[:6]], 'functions': funcs[:4],
                            'head': piece[:32].hex()})
                if game_code_hi is not None:
                    out[-1]['game_refs'] = sum(1 for s in refs if s < game_code_hi)
            va = end
    return out


RUN_CLASSES = {
    'vtable COL slot': 'the locator pointer before a vtable no built vtable binds',
    'GUID': 'inside the DirectX GUID block bound GUIDs span; a GUID our build does not link',
    '__FILE__ path': 'retail `__FILE__` (D:\\aardvark\\VC\\krusty2\\...); our build has local paths, '
                     'pending the build-path decision',
    'text': 'text no built literal matches once',
    'string tail': 'the end of a string an anchor splits (a code reference into its middle)',
    'library or assembly data': "read only by code past the game's compiled functions (the LIBCMT "
                                'span and the x87 span loops after it)',
    'reciprocal constant': 'a `__real` our build holds under the other name: VC6 /O2 names the '
                           "constant of a division by a literal after the unrounded reciprocal, so it "
                           "never folds with the literal's copy (provisional: the value matches one of "
                           'our `__real`s)',
    'end of previous table': 'code names it only as the end of the table before it; its bytes are '
                             'data our source lacks',
    'referenced data': 'data retail code reads that our source lacks or holds unbound',
    'unreferenced data': 'data no retail code reads (VC6 keeps unreferenced initialised statics) '
                         'that our source lacks',
}


def guid_shaped(chunk: bytes) -> bool:
    """16 bytes laid out as a GUID of versions 1-5 with the RFC 4122 variant."""
    return len(chunk) == 16 and 1 <= chunk[7] >> 4 <= 5 and chunk[8] & 0xc0 == 0x80


def guid_cluster(vas: list[int]) -> tuple[int, int] | None:
    """The span of the largest cluster of GUID VAs (neighbours at most 0x100 apart)."""
    spans: list[list[int]] = []
    for v in sorted(vas):
        if spans and v - spans[-1][1] <= 0x100:
            spans[-1][1] = v + 16
        else:
            spans.append([v, v + 16])
    return tuple(max(spans, key=lambda c: c[1] - c[0])) if spans else None


def classify_run(g: dict, piece: bytes, before: int, ctx: dict, path: bool = False) -> str:
    """The class (a ``RUN_CLASSES`` key) of an uncovered retail run.

    ``piece``: its bytes; ``before``: the retail byte before it; ``path``: a
    ``__FILE__`` path starts the run (it may run past it); ``ctx``:
    ``vtables`` (retail vtable VAs), ``guid_span`` ((lo, hi) or None),
    ``reals`` (byte strings of the build's ``__real`` constants) and
    ``bound_ends`` (retail VAs where a bound symbol ends).
    """
    va = int(g['va'], 16)
    targets = {int(t, 16) for t in g.get('targets', [])}
    if g['size'] == 4 and va + 4 in ctx['vtables']:
        return 'vtable COL slot'
    span = ctx.get('guid_span')
    chunks = [piece[k:k + 16] for k in range(0, len(piece) - 15, 16)] if va % 4 == 0 else []
    if (span and span[0] <= va < span[1]) or (
            any(map(guid_shaped, chunks)) and all(guid_shaped(c) or not c.strip(b'\0') for c in chunks)):
        return 'GUID'
    if path:
        return '__FILE__ path'
    if g['text']:
        return 'text'
    head = piece.rstrip(b'\0')
    if head and 32 <= before < 127 and all(32 <= c < 127 for c in head) and b'\0' not in head:
        return 'string tail'
    if g['code_ref_count'] and g.get('game_refs') == 0:
        return 'library or assembly data'
    if g['code_ref_count']:
        value = piece.rstrip(b'\0')
        if len(value) <= 8 and any(piece[:n] in ctx['reals'] for n in (4, 8)):
            return 'reciprocal constant'
        if targets == {va} and va in ctx['bound_ends']:
            return 'end of previous table'
        return 'referenced data'
    return 'unreferenced data'


# ------------------------------------------------------------------ driver

def build_objects(build: Path, root: Path) -> dict[str, Path]:
    """Map object basename -> object path, from the build's report (or its objects tree)."""
    out: dict[str, list[Path]] = defaultdict(list)
    report = build / 'report.json'
    paths = []
    if report.is_file():
        for row in json.loads(report.read_text()).get('sources', []):
            p = Path(row.get('object', ''))
            if not p.is_file():
                p = (build / 'objects' / row['source']).with_suffix('.obj')
            paths.append((p, row.get('source')))
    else:
        paths = [(p, None) for p in sorted((build / 'objects').rglob('*.obj'))]
    for p, src in paths:
        if p.is_file():
            out[p.name.lower()].append((p, src))
    return out


@dataclass
class PlacedBuild:
    """Every data symbol of a linked build's objects, placed at its built VA."""
    syms: list[DataSymbol]
    image: RetailImage
    map_syms: list[MapSymbol]
    funcs_by_va: dict[int, list[str]]
    comments: dict[str, dict[str, int]]
    unplaced: Counter
    labels: dict[int, int] = field(default_factory=dict)   # built code label VA -> extent

    def word(self, va: int) -> int:
        return struct.unpack('<I', self.image.read(va, 4))[0]


def place_build(build: Path, root: Path = ROOT) -> PlacedBuild:
    """Place each object's data symbols: map publics fix sections, relocations the static ones."""
    from mcm2tool.coff import CoffObject
    from mcm2tool.pe import PEImage
    built_img = RetailImage(PEImage(build / 'mcm2.exe'))
    map_syms = parse_map((build / 'mcm2.map').read_text(encoding='latin-1'))
    publics_by_obj: dict[str, dict[str, int]] = defaultdict(dict)
    funcs_by_va: dict[int, list[str]] = defaultdict(list)
    for m in map_syms:
        publics_by_obj[m.obj.lower()][m.name] = m.va
        if m.is_func:
            funcs_by_va[m.va].append(m.name)

    def read_built(va: int) -> int | None:
        word = built_img.read(va, 4)
        return struct.unpack('<I', word)[0]

    spec = json.loads((root / 'config/game_build.json').read_text())
    fragments = defaultdict(list)
    for frag in spec.get('included_sources', []):
        fragments[frag['included_by']].append(frag['path'])
    objects = {}
    comments: dict[str, dict[str, int]] = {}
    syms: list[DataSymbol] = []
    labels: dict[int, int] = {}
    unplaced = Counter()
    for key, rows in sorted(build_objects(build, root).items()):
        publics = publics_by_obj.get(key, {})
        for path, source in rows:
            obj = CoffObject(path)
            names_here = {s.name for s in obj.symbols if s.section_number > 0
                          and (s.storage_class == 2 or s.type == 0x20)}
            mine = {n: v for n, v in publics.items() if n in names_here}
            objects[path.as_posix()] = obj
            bases = section_bases(obj, mine, read_built)
            labels.update(code_labels(obj, bases))
            label = path.name if len(rows) == 1 else (source or path.as_posix())
            got = object_data_symbols(obj, label, bases)
            # COMDAT copies the linker did not choose have no public with this object.
            got = [s for s in got if s.static or s.name in mine or s.name.removesuffix(COL_SUFFIX) in mine]
            for s in got:
                s.source = source
            syms.extend(got)
            for s in obj.symbols:   # externals left unplaced are COMDAT copies the linker folded
                if (s.section_number > 0 and s.storage_class == 3 and s.type != 0x20
                        and not is_section_symbol(obj, s) and s.section_number not in bases
                        and is_data_section(obj.section(s.section_number))):
                    unplaced[label] += 1
            if source:
                text = ''
                for rel in [source] + fragments.get(source, []):
                    p = root / rel
                    if p.is_file():
                        text += p.read_text(encoding='latin-1') + '\n'
                comments[label] = comment_addresses(text)
    syms.extend(common_symbols(objects, map_syms))
    # One entry per (name, VA): a public symbol defined once is listed once.
    seen = set()
    uniq = []
    for s in sorted(syms, key=lambda s: (s.va, s.name, s.obj)):
        if (s.name, s.va) in seen:
            continue
        seen.add((s.name, s.va))
        uniq.append(s)
    return PlacedBuild(uniq, built_img, map_syms, funcs_by_va, comments, unplaced, labels)


def analyse(build: Path, retail_path: Path, root: Path = ROOT, code_refs: bool = True) -> dict:
    from mcm2tool.pe import PEImage
    retail_pe = PEImage(retail_path)
    retail = RetailImage(retail_pe)
    placed = place_build(build, root)
    funcs_by_va, comments, unplaced = placed.funcs_by_va, placed.comments, placed.unplaced
    syms = placed.syms + library_guids(placed.map_syms, placed.image.read)
    read_built = placed.word

    names = load_retail_names(root, retail_pe)
    add_fragment_names(names, (build / 'mcm2.map').read_text(encoding='latin-1'), root)
    add_purecall_name(names, funcs_by_va, placed.image.pe, retail_pe)
    strings = string_content_index(retail_pe)
    bound, why = bind_symbols(syms, names, comments, strings, unit_bindings(root))
    bind_col_slots(syms, bound)
    functions = [(n, va) for va, ns in funcs_by_va.items() for n in ns]
    bind_by_code(syms, bound, names, functions, placed.image.read, retail.read, unit_bindings(root))
    bind_by_content(syms, bound, retail, GAME_RANGES)
    bind_by_pointer(syms, bound, read_built, retail)
    for i in bound:
        why.pop(i, None)
    resolver = Resolver(syms, bound, names, funcs_by_va, placed.image, retail, placed.labels,
                        code_comparer(placed.image.pe, retail_pe))
    refs: list[int] = []
    ref_pairs: list[tuple[int, int]] = []
    if code_refs:
        from tools.rebuild_data_coverage import code_references
        ref_pairs = code_references(retail_pe, DATA_LO, DATA_HI) or []
        refs = sorted({t for _, t in ref_pairs})
    known, every = retail_anchors(names, [b.va for b in bound.values()], refs)
    # A vtable's object starts at its COL slot, 4 bytes before the first entry.
    vtables = {v for name, (vas, _) in names.items() if name.startswith('??_7') for v in vas
               if DATA_LO <= v < DATA_HI}
    col_starts = {v - 4 for v in vtables}
    # Header statics: unbound tables, and statics several units define under one
    # name (each unit has a copy, bound or not).
    units_per_static = Counter(s.name for s in syms if s.static)
    static_blobs: dict[bytes, set[str]] = defaultdict(set)
    for i, s in enumerate(syms):
        if ((i not in bound or units_per_static[s.name] > 1) and not s.bss
                and symbol_category(s.name) == 'game' and len(s.data) >= 16 and len(s.data.strip(b'\0')) >= 8):
            static_blobs[bytes(s.data)].add(s.name)
    copies = content_copies(retail, sorted(static_blobs), GAME_RANGES)
    # A `__FILE__` path ends a run: the unit's data after it is a separate object.
    path_ends = {lo + ((m.end() + 3) & ~3) for lo, hi in GAME_RANGES
                 for m in FILE_PATH.finditer(retail.read(lo, hi - lo))}
    known = sorted(set(known) | col_starts | {a for a, _ in copies})
    every = sorted(set(every) | col_starts | {a for a, _ in copies} | path_ends)

    rows = []
    for i, s in enumerate(syms):
        cat = symbol_category(s.name)
        row = {'symbol': s.name, 'object': s.obj, 'section': s.section, 'built_va': hx(s.va),
               'size': s.size, 'category': cat, 'static': s.static, 'bss': s.bss}
        b = bound.get(i)
        if cat == 'import':
            row['status'] = 'skipped'
            rows.append(row)
            continue
        if b is None:
            row['status'] = 'unbound'
            row['why'] = why.get(i, '')
            row['nonzero'] = any(s.data)
            row['head'] = s.data[:16].hex()
            rows.append(row)
            continue
        row['retail_va'] = hx(b.va)
        row['evidence'] = b.evidence
        rbytes = retail.read(b.va, s.size)
        built_words = {r.offset: read_built(s.va + r.offset) for r in s.relocs}
        rel = []
        for r in s.relocs:
            width = 4 if r.type in (REL_DIR32, REL_DIR32NB, REL_REL32) else 2
            theirs = struct.unpack_from('<I', rbytes, r.offset)[0] if r.offset + 4 <= len(rbytes) else None
            rel.append((r.offset, width, resolver.expected(r, built_words[r.offset], theirs)))
        res = compare(s.data, rel, rbytes)
        row.update(equal=res['equal'], different=res['different'], unknown_pointer=res['unknown_pointer'])
        if res['different']:
            row['status'] = 'different'
            row['padding_only'] = padding_only(res['diff_bytes'], s.data) and not res['pointer_diffs']
            words = []
            for w in res['diff_words'][:8]:
                words.append({'offset': w, 'built': interpret(s.data[w:w + 4]),
                              'retail': interpret(rbytes[w:w + 4])})
            row['diff_words'] = words
            row['diff_word_count'] = len(res['diff_words'])
            row['pointer_diffs'] = res['pointer_diffs'][:8]
            row['first_diff'] = min(res['diff_bytes'] + [p['offset'] for p in res['pointer_diffs']])
        else:
            row['status'] = 'equal'
        # Extent against retail anchors.
        nxt_known = next_after(known, b.va)
        nxt_any = next_after(every, b.va)
        row['retail_gap_known'] = (nxt_known - b.va) if nxt_known else None
        row['retail_gap_any'] = (nxt_any - b.va) if nxt_any else None
        # The built extent runs to the next symbol, so it can include up to 7
        # bytes of alignment padding; only a longer overrun is reported.
        if nxt_known is not None and s.size - (nxt_known - b.va) > PADDING_SLACK:
            row['overlaps'] = hx(nxt_known)
        if nxt_any is not None and s.size < nxt_any - b.va:
            tail = retail.read(b.va + s.size, nxt_any - b.va - s.size)
            if tail.strip(b'\0') and len(tail) >= 4 and cat == 'game' and not mangled_scalar(s.name):
                row['smaller'] = {'retail_extent': nxt_any - b.va, 'tail_nonzero': sum(1 for x in tail if x),
                                  'tail_head': tail[:32].hex()}
        rows.append(row)
    summary = summarise(rows)
    summary['unplaced_symbols'] = sum(unplaced.values())
    summary['code_reference_anchors'] = len(refs)
    summary['pointers_resolved_by'] = dict(sorted(resolver.resolved_by.items()))
    bound_iv = [(b.va, b.va + max(syms[i].size, 1)) for i, b in bound.items()]
    order = sorted((b.va, syms[i].obj) for i, b in bound.items())
    starts = [v for v, _ in order]

    def owner(lo: int, hi: int) -> str:
        k, j = bisect.bisect_left(starts, lo), bisect.bisect_left(starts, hi)
        before = order[k - 1][1] if k else '?'
        after = order[j][1] if j < len(order) else '?'
        return before if before == after else f'{before} .. {after}'

    # Retail copies of unbound header statics: each is a unit's copy our source
    # lacks unless a bound symbol (that unit's own copy) covers it.
    loose = [(a, z) for a, z in copies if not any(x < z and a < y for x, y in bound_iv)]
    summary['unbound_content_copies'] = len(copies)
    copy_rows = [{'va': hx(a), 'size': z - a, 'owner': owner(a, z),
                  'symbols': sorted(static_blobs.get(retail.read(a, z - a), ()))} for a, z in loose]
    sources: dict[int, list[int]] = defaultdict(list)
    for src_va, target in ref_pairs:
        sources[target].append(src_va)
    code_names = sorted((next(iter(vas)), n) for n, (vas, ev) in names.items()
                        if ev == 'bindings' and len(vas) == 1 and CODE_LO <= next(iter(vas)) < DATA_LO)
    code_starts = [v for v, _ in code_names]

    def func_of(va: int) -> str | None:
        k = bisect.bisect_right(code_starts, va) - 1
        return short_name(code_names[k][1]) if k >= 0 else None

    gaps = uncovered_runs(retail, bound_iv + copies, GAME_RANGES, every, sources, func_of,
                          library_code_start(root))
    ctx = {'vtables': vtables,
           'guid_span': guid_cluster([bound[i].va for i in bound if symbol_category(syms[i].name) == 'guid']),
           'reals': {s.data[:4] if s.name.startswith('__real@4') else s.data[:8]
                     for s in syms if s.name.startswith('__real@')},
           'bound_ends': {z for _, z in bound_iv}}
    for g in gaps:
        va = int(g['va'], 16)
        piece = retail.read(va, g['size'])
        path = FILE_PATH.match(retail.read(va, 300))
        g['class'] = classify_run(g, piece, retail.read(va - 1, 1)[0], ctx, bool(path))
        g['owner'] = path.group(1).decode('latin-1') if path else owner(va, va + g['size'])
    summary['retail_uncovered'] = {
        'runs': len(gaps), 'nonzero_bytes': sum(g['nonzero'] for g in gaps),
        'referenced_runs': sum(1 for g in gaps if g['code_refs']),
        'referenced_nonzero_bytes': sum(g['nonzero'] for g in gaps if g['code_refs']),
        'text_runs': sum(1 for g in gaps if g['text']),
        'by_class': dict(Counter(g['class'] for g in gaps).most_common()),
        'header_static_copies_without_symbol': len(copy_rows)}
    return {'build': str(build), 'summary': summary, 'rows': rows, 'retail_uncovered': gaps,
            'header_static_copies': copy_rows}


def library_code_start(root: Path) -> int | None:
    """Start of retail's LIBCMT code span (the CRT atlas's span attribution), or None."""
    atlas = root / 'work/vc6-crt-atlas/atlas.json'
    if not atlas.is_file():
        return None
    span = json.loads(atlas.read_text()).get('span_attribution', {}).get('span')
    if not span:
        return None
    return int(span[0], 0) if isinstance(span[0], str) else int(span[0])


def short_name(symbol: str) -> str:
    """``?F@Cls@@QAEXXZ`` -> ``Cls::F``, ``?F@@YAXXZ`` -> ``F``, ``_F`` -> ``F``."""
    m = re.match(r'\?([^@?]+)@([^@?]+)@@', symbol)
    if m:
        return f'{m.group(2)}::{m.group(1)}'
    m = re.match(r'\?([^@?]+)@@', symbol) or re.match(r'_([A-Za-z_]\w*?)(?:@\d+)?$', symbol)
    return m.group(1) if m else symbol


def code_comparer(built_pe, retail_pe):
    """``equal(built_va, retail_va, size)``: the census's strict normalised instructions agree."""
    from tools.linked_accuracy import body, normalised

    def equal(ours: int, theirs: int, size: int) -> bool:
        try:
            a = normalised(body(built_pe, ours, size), True)
            b = normalised(body(retail_pe, theirs, size), True)
        except Exception:
            return False
        return bool(a) and a == b
    return equal


def summarise(rows: list[dict]) -> dict:
    out = {'symbols': len(rows), 'by_status': dict(sorted(Counter(r['status'] for r in rows).items()))}
    cats = defaultdict(Counter)
    for r in rows:
        c = cats[r['category']]
        c['symbols'] += 1
        c[r['status']] += 1
        c['bytes'] += r['size']
        for k in ('equal', 'different', 'unknown_pointer'):
            c[k + '_bytes'] += r.get(k, 0)
        if not r['bss']:
            c['initialised_equal_bytes'] += r.get('equal', 0)
        if r['status'] == 'unbound':
            c['unbound_bytes'] += r['size']
    out['by_category'] = {k: dict(sorted(v.items())) for k, v in sorted(cats.items())}
    out['by_evidence'] = dict(sorted(Counter(r['evidence'] for r in rows if 'evidence' in r).items()))
    out['smaller'] = sum(1 for r in rows if 'smaller' in r)
    out['overlaps'] = sum(1 for r in rows if 'overlaps' in r)
    return out


def render(report: dict, top: int = 200) -> str:
    s = report['summary']
    rows = report['rows']
    lines = ['# Linked data accuracy (generated, ignored)', '', f"Build: `{report['build']}`", '',
             '| category | symbols | bound bytes equal (of them initialised) | different | unknown pointer | unbound symbols (bytes) | skipped |',
             '|---|---:|---:|---:|---:|---:|---:|']
    for cat, c in s['by_category'].items():
        lines.append(f"| {cat} | {c['symbols']} | {c.get('equal_bytes', 0)} ({c.get('initialised_equal_bytes', 0)}) | {c.get('different_bytes', 0)} | "
                     f"{c.get('unknown_pointer_bytes', 0)} | {c.get('unbound', 0)} ({c.get('unbound_bytes', 0)}) | "
                     f"{c.get('skipped', 0)} |")
    lines += ['', f"Status: {s['by_status']}; binding evidence: {s['by_evidence']}; "
              f"{s['unplaced_symbols']} object data symbols could not be placed; "
              f"{s['code_reference_anchors']} retail code-reference anchors; "
              f"{s.get('unbound_content_copies', 0)} retail copies of unbound header statics found by content; "
              f"pointers resolved by code: {s.get('pointers_resolved_by', {})}.", '',
              'Vtables compare slot by slot (an unbound virtual function is an unknown pointer), RTTI '
              'records field by field, EH tables (FuncInfo, unwind and try maps, handler arrays, SEH '
              'scope tables) with their funclet and handler pointers checked by code.', '']
    diff = [r for r in rows if r['status'] == 'different']
    diff.sort(key=lambda r: (r.get('padding_only', False), r['category'] != 'game', -r['different'], r['retail_va']))
    lines += ['## Different', '', f'{len(diff)} bound symbols differ (padding-only last).', '',
              '| retail VA | evidence | symbol | object | size | diff bytes | first diff | built | retail |',
              '|---|---|---|---|---:|---:|---:|---|---|']
    for r in diff[:top]:
        w = (r.get('diff_words') or [{}])[0]
        p = (r.get('pointer_diffs') or [{}])[0]
        built = w.get('built') or ('ptr ' + p.get('built', ''))
        ret = w.get('retail') or ('ptr ' + p.get('retail', ''))
        pad = ' (padding)' if r.get('padding_only') else ''
        lines.append(f"| {r['retail_va']} | {r['evidence']} | `{r['symbol']}` | {r['object']} | {r['size']} | "
                     f"{r['different']}{pad} | {r['first_diff']} | {built} | {ret} |")
    small = sorted((r for r in rows if 'smaller' in r), key=lambda r: r['retail_va'])
    lines += ['', '## Smaller than retail extent', '',
              'Retail has nonzero bytes between our end and the next retail anchor: missing entries, '
              'or bytes an unbounded index reads.', '',
              '| retail VA | evidence | symbol | object | our size | retail extent | nonzero tail bytes | tail |',
              '|---|---|---|---|---:|---:|---:|---|']
    for r in small:
        sm = r['smaller']
        lines.append(f"| {r['retail_va']} | {r['evidence']} | `{r['symbol']}` | {r['object']} | {r['size']} | "
                     f"{sm['retail_extent']} | {sm['tail_nonzero']} | {sm['tail_head']} |")
    over = sorted((r for r in rows if 'overlaps' in r), key=lambda r: r['retail_va'])
    lines += ['', '## Larger than retail extent', '',
              'Our object runs past the next bound retail symbol.', '',
              '| retail VA | evidence | symbol | object | our size | next bound retail symbol |',
              '|---|---|---|---|---:|---|']
    for r in over:
        lines.append(f"| {r['retail_va']} | {r['evidence']} | `{r['symbol']}` | {r['object']} | {r['size']} | {r['overlaps']} |")
    unb = [r for r in rows if r['status'] == 'unbound' and r['category'] == 'game']
    groups: dict[str, list[dict]] = defaultdict(list)
    for r in unb:
        groups[r['symbol']].append(r)
    order = sorted(groups.values(), key=lambda g: (not any(r['nonzero'] for r in g), -g[0]['size'], g[0]['symbol']))
    lines += ['', '## Unbound game data', '',
              f"{len(unb)} game data symbols ({len(groups)} names) have no retail VA "
              f"({sum(1 for r in unb if r['nonzero'])} with nonzero initial bytes). Header statics "
              'repeat once per unit.', '',
              '| symbol | objects | section | size | first bytes | note |', '|---|---|---|---:|---|---|']
    for g in order[:top]:
        r = g[0]
        objs = r['object'] if len(g) == 1 else f"{len(g)} units"
        lines.append(f"| `{r['symbol']}` | {objs} | {r['section']} | {r['size']} | {r['head']} | {r['why']} |")
    strs = [r for r in rows if r['status'] == 'unbound' and r['category'] == 'string']
    local = [r for r in strs if 'C?3?2Users' in r['symbol']]
    lines += ['', '## String literals not found once in retail', '',
              f'{len(strs)} literals; {len(local)} are local `__FILE__` paths (retail has `D:\\aardvark\\...`).', '']
    for r in sorted((r for r in strs if r not in local), key=lambda r: r['symbol'])[:top]:
        lines.append(f"- `{r['symbol']}` ({r['object']}): {r['why']}")
    gaps = report.get('retail_uncovered', [])
    by_class = Counter(g.get('class', '?') for g in gaps)
    lines += ['', '## Retail game data no bound symbol covers', '',
              f"{len(gaps)} runs with nonzero bytes in the retail game data ranges are covered by no bound "
              'built symbol. Each has a class; the owner is the object of the bound symbols around it '
              '(`A .. B` when they differ; a `__FILE__` path names its unit), and a function is the '
              'nearest bound function at or before the reference (provisional).', '',
              '| class | runs | nonzero bytes | meaning |', '|---|---:|---:|---|']
    for cls, n in by_class.most_common():
        nz = sum(g['nonzero'] for g in gaps if g.get('class', '?') == cls)
        lines.append(f"| {cls} | {n} | {nz} | {RUN_CLASSES.get(cls, '')} |")
    lines += ['', '| retail VA | size | nonzero | class | owner | referenced by | first bytes |',
              '|---|---:|---:|---|---|---|---|']
    ranked = sorted(gaps, key=lambda g: (list(RUN_CLASSES).index(g['class']) if g.get('class') in RUN_CLASSES
                                         else len(RUN_CLASSES), g['va']))
    for g in ranked:
        refs = ', '.join(g.get('functions') or g['code_refs'])
        if g['code_ref_count']:
            refs += f" ({g['code_ref_count']} refs)"
        lines.append(f"| {g['va']} | {g['size']} | {g['nonzero']} | {g.get('class', '?')} | "
                     f"{g.get('owner', '')} | {refs} | {g['head'][:24]} |")
    copies = report.get('header_static_copies', [])
    lines += ['', '## Header-static copies no symbol covers', '',
              f'{len(copies)} retail copies of header statics (tables several units define, or unbound '
              'ones; found by content) lie where no bound symbol does: the copy of a unit whose '
              "source lacks the header's statics.", '',
              '| retail VA | size | symbols | owner |', '|---|---:|---|---|']
    for c in copies:
        lines.append(f"| {c['va']} | {c['size']} | {', '.join(f'`{n}`' for n in c['symbols'])} | {c['owner']} |")
    return '\n'.join(lines) + '\n'


def main(argv=None) -> int:
    from tools.audit_game_vtables import DEFAULT_RETAIL, latest_build
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--build', type=Path, default=None, help='build directory with mcm2.exe, mcm2.map and objects')
    ap.add_argument('--retail', type=Path, default=DEFAULT_RETAIL)
    ap.add_argument('--out', type=Path, default=ROOT / 'work/linked-data')
    ap.add_argument('--no-code-refs', action='store_true', help='skip the retail code-reference sweep (extents)')
    ap.add_argument('--top', type=int, default=400)
    args = ap.parse_args(argv)
    build = args.build or latest_build()
    if build is None or not (build / 'mcm2.map').is_file():
        print('no linked build; run tools/build_game.py first', file=sys.stderr)
        return 2
    if not args.retail.is_file():
        print(f'retail image missing: {args.retail}', file=sys.stderr)
        return 2
    report = analyse(build, args.retail, ROOT, not args.no_code_refs)
    args.out.mkdir(parents=True, exist_ok=True)
    (args.out / 'report.json').write_text(json.dumps(report, indent=1) + '\n', encoding='utf-8')
    (args.out / 'report.md').write_text(render(report, args.top), encoding='utf-8')
    s = report['summary']
    for cat, c in s['by_category'].items():
        print(f"{cat:8} {c['symbols']:5} symbols: {c.get('equal_bytes', 0)} B equal "
              f"({c.get('initialised_equal_bytes', 0)} initialised), {c.get('different_bytes', 0)} B "
              f"different ({c.get('different', 0)} symbols), {c.get('unknown_pointer_bytes', 0)} B unknown pointer, "
              f"{c.get('unbound', 0)} unbound ({c.get('unbound_bytes', 0)} B), {c.get('skipped', 0)} skipped")
    print(f"evidence {s['by_evidence']}; smaller {s['smaller']}, overlaps {s['overlaps']}; "
          f"{s['unplaced_symbols']} unplaced object data symbols")
    u = s['retail_uncovered']
    print(f"retail game data covered by no bound symbol: {u['runs']} nonzero runs ({u['nonzero_bytes']} nonzero B), "
          f"{u['referenced_runs']} referenced by code ({u['referenced_nonzero_bytes']} B), {u['text_runs']} text")
    print(f"  by class {u['by_class']}; {u['header_static_copies_without_symbol']} header-static copies "
          f"without a symbol; pointers resolved by code {s['pointers_resolved_by']}")
    print(f"Report: {args.out / 'report.md'}")
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
