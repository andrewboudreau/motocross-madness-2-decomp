#!/usr/bin/env python3
"""Check functions' COMDAT selection against retail's identical-code copies.

VC6 LINK folds identical functions (/OPT:ICF) only within one COMDAT
selection type. An inline body (pick any; ``i`` in the map) never shares a
copy with an out-of-line one (pick no duplicates), so retail keeps a short
body once per type. A function whose binding or vtable slot names retail's
inline copy must then be inline in our source, and one that names the
out-of-line copy must be defined out of line. (A static function folds only
with static ones, and dynamic initializer bodies not at all; retail's vtables
and calls reach no static copy of these bodies.)

COPY_PAIRS classifies retail's pairs. A copy that retail code calls or jumps
to directly is the out-of-line one, because /Ob1 expands a direct call to an
inline body; the report counts those references. Three pairs have none and
rest on their layout (the pair's note). The report also lists the short
bodies that two or more retail vtable targets share and COPY_PAIRS lacks.

usage: python tools/comdat_selection.py [--retail EXE] [--build DIR | --retail-only]
"""
from __future__ import annotations

import argparse
import os
import re
import struct
import sys
from collections import Counter, defaultdict
from dataclasses import dataclass
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))


@dataclass(frozen=True)
class CopyPair:
    text: str        # the body's instructions
    body: bytes
    inline: int      # retail VA of the pick-any copy
    outline: int     # retail VA of the out-of-line copy
    note: str = ''   # the evidence when no direct reference decides


COPY_PAIRS = (
    CopyPair('ret', bytes.fromhex('c3'), 0x0044d710, 0x00464e90),
    CopyPair('ret 4', bytes.fromhex('c20400'), 0x004806f0, 0x00464e80),
    CopyPair('mov eax,1; ret', bytes.fromhex('b801000000c3'), 0x00468c90, 0x00467ae0),
    CopyPair('xor eax,eax; ret', bytes.fromhex('33c0c3'), 0x004aa190, 0x00478fe0),
    CopyPair('mov eax,[ecx+4]; ret', bytes.fromhex('8b4104c3'), 0x00401940, 0x004673b0),
    CopyPair('mov eax,1; ret 4', bytes.fromhex('b801000000c20400'), 0x004da540, 0x004627f0,
             "Fog::Tick, at its place in Fog.cpp after the constructor, ??_G and destructor"),
    CopyPair('xor eax,eax; ret 4', bytes.fromhex('33c0c20400'), 0x004da550, 0x00507920,
             "0x004da540..0x004da560 follow ShadowCamera's constructor in slot order"),
    CopyPair('xor eax,eax; ret 8', bytes.fromhex('33c0c20800'), 0x004da560, 0x004dc4c0,
             "the same block"),
)

IMAGE_SCN_MEM_EXECUTE = 0x20000000
MAP_FUNCTION = re.compile(r'^\s*[0-9a-fA-F]{4}:[0-9a-fA-F]{8}\s+(\S+)\s+([0-9a-fA-F]{8})\s+f\s+(i\s+)?(\S+)\s*$')


def map_functions(text: str) -> dict[str, tuple[int, bool, str]]:
    """Function symbol -> (VA, inline, object) from a VC6 ``/MAP``; library members are left out."""
    out = {}
    for line in text.splitlines():
        m = MAP_FUNCTION.match(line)
        if m and ':' not in m.group(4):
            out[m.group(1)] = (int(m.group(2), 16), bool(m.group(3)), m.group(4))
    return out


def code_ranges(image) -> list[tuple[int, bytes]]:
    """(VA, bytes) of each executable section of a ``PEImage``."""
    out = []
    for sec in image.sections:
        if sec.characteristics & IMAGE_SCN_MEM_EXECUTE:
            size = min(sec.raw_size, sec.virtual_size) if sec.virtual_size else sec.raw_size
            out.append((image.image_base + sec.virtual_address, image.data[sec.raw_offset:sec.raw_offset + size]))
    return out


def direct_references(ranges, vas=None) -> dict[int, list[tuple[int, str]]]:
    """VA -> [(site, 'call' or 'jmp')] for each rel32 E8 call or E9 jump that reaches it.

    A raw byte scan: without ``vas`` it keeps every target, and a target can then be
    the operand of another instruction."""
    wanted = None if vas is None else set(vas)
    out = defaultdict(list)
    for base, data in ranges:
        for m in re.finditer(rb'[\xe8\xe9]', data):
            i = m.start()
            if i + 5 > len(data):
                break
            target = (base + i + 5 + struct.unpack_from('<i', data, i + 1)[0]) & 0xffffffff
            if wanted is None or target in wanted:
                out[target].append((base + i, 'call' if data[i] == 0xe8 else 'jmp'))
    return out


def check_pairs(image, pairs=COPY_PAIRS) -> list[str]:
    """A line for each copy whose retail bytes are not its pair's body."""
    out = []
    for p in pairs:
        for va in (p.inline, p.outline):
            got = image.bytes_at_va(va, len(p.body))
            if got != p.body:
                out.append(f'{va:#010x} holds {got.hex()}, not `{p.text}` ({p.body.hex()})')
    return out


def retail_vtable_targets(image) -> dict[int, list[tuple[int, int]]]:
    """Code VA -> [(vtable VA, slot)] over every vtable that retail's RTTI names."""
    from mcm2tool.rtti import parse_rtti
    out = defaultdict(list)
    seen = set()
    for cls in parse_rtti(image):
        for vt in cls.vtables:
            if vt in seen:
                continue
            seen.add(vt)
            off = image.va_to_offset(vt)
            for slot in range(512):
                word = image.u32(off + slot * 4)
                if not image.is_code_va(word):
                    break
                out[word].append((vt, slot))
    return out


def is_initializer_body(va: int, refs) -> bool:
    """Whether only the ``_$E`` thunk right before ``va`` reaches it.

    VC6 emits a dynamic initializer as a thunk (``jmp`` to the body) and the
    body, in that order, and LINK never folds those bodies: retail keeps twenty
    identical ``ret`` ones, and two objects that each initialise a static with
    an empty constructor link to two."""
    sites = refs.get(va, ())
    return bool(sites) and all(site == va - 16 and kind == 'jmp' for site, kind in sites)


def reached_copies(image, body: bytes, targets, refs) -> list[int]:
    """The VAs holding ``body`` that a vtable slot or a direct reference reaches.

    A direct reference counts only at a 16-byte boundary, where LINK starts a
    COMDAT function; that keeps the raw scan's stray operands out. Initializer
    bodies are left out (``is_initializer_body``)."""
    out = []
    reached = {va for va in refs if va % 16 == 0 and not is_initializer_body(va, refs)}
    for va in set(targets) | reached:
        if image.is_code_va(va) and image.bytes_at_va(va, len(body)) == body:
            out.append(va)
    return sorted(out)


def check_retail(image, pairs=COPY_PAIRS):
    """Problems with ``pairs`` in retail, with the direct references and the vtable targets."""
    problems = check_pairs(image, pairs)
    refs = direct_references(code_ranges(image))
    targets = retail_vtable_targets(image)
    for p in pairs:
        copies = reached_copies(image, p.body, targets, refs)
        if copies != sorted((p.inline, p.outline)):
            problems.append(f'`{p.text}` is at {[hex(v) for v in copies]}')
        if p.note:
            if refs.get(p.inline) or refs.get(p.outline):
                problems.append(f'`{p.text}` has direct references, so its note is not the evidence')
        elif refs.get(p.inline) or not refs.get(p.outline):
            problems.append(f'`{p.text}`: only the out-of-line copy should have direct references')
    return problems, refs, targets


def short_body(image, va: int, limit: int = 12) -> bytes | None:
    """The bytes of a straight-line function at ``va`` up to its first ``ret``, if within ``limit``."""
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    size = 0
    for insn in md.disasm(image.bytes_at_va(va, limit), va):
        size += insn.size
        if insn.mnemonic == 'ret':
            return image.bytes_at_va(va, size)
        if insn.mnemonic.startswith(('j', 'call', 'loop')):
            return None
    return None


def unclassified_shared_bodies(image, targets, pairs=COPY_PAIRS) -> dict[bytes, list[int]]:
    """Short bodies at two or more vtable targets that no pair classifies."""
    known = {p.body for p in pairs}
    groups = defaultdict(list)
    for va in sorted(targets):
        body = short_body(image, va)
        if body is not None and body not in known:
            groups[body].append(va)
    return {body: vas for body, vas in groups.items() if len(vas) > 1}


@dataclass(frozen=True)
class Mismatch:
    pair: CopyPair
    retail: int
    symbol: str
    inline: bool          # our selection
    obj: str
    how: tuple[str, ...]  # 'binding', 'slot N of ??_7...'


def mismatches(functions, claims, pairs=COPY_PAIRS) -> tuple[list[Mismatch], Counter]:
    """Symbols whose selection differs from the kind of the retail copy they claim.

    ``functions``: symbol -> (VA, inline, object), from the map.
    ``claims``: symbol -> {(retail VA, how)}, from bindings and vtable slots.
    Returns the mismatches and, per classified copy, the number of symbols that agree.
    """
    kind = {}
    for p in pairs:
        kind[p.inline] = (p, True)
        kind[p.outline] = (p, False)
    out = []
    agree = Counter()
    for symbol in sorted(claims):
        if symbol not in functions:
            continue
        _va, inline, obj = functions[symbol]
        per = defaultdict(list)
        for retail, how in claims[symbol]:
            if retail in kind:
                per[retail].append(how)
        for retail, hows in sorted(per.items()):
            pair, want = kind[retail]
            if want == inline:
                agree[retail] += 1
            else:
                out.append(Mismatch(pair, retail, symbol, inline, obj, tuple(sorted(hows))))
    return out, agree


def build_slot_words(build: Path, image, root: Path = ROOT) -> list[tuple[str, int, str, int]]:
    """(vtable, slot, target symbol, retail word) for each placed vtable of a build with one retail VA."""
    from mcm2tool.coff import CoffObject
    from tools.linked_data_accuracy import build_objects, load_retail_names, parse_map
    names = load_retail_names(root, image)
    placed = defaultdict(set)
    for m in parse_map((build / 'mcm2.map').read_text(encoding='latin-1')):
        placed[m.obj.lower()].add(m.name)
    rows = []
    for key, objects in sorted(build_objects(build, root).items()):
        for path, _source in objects:
            obj = CoffObject(path)
            for s in obj.symbols:
                if not s.name.startswith('??_7') or s.section_number <= 0 or s.name not in placed.get(key, ()):
                    continue
                vas = names.get(s.name, (set(), ''))[0]
                if len(vas) != 1:
                    continue
                vt = next(iter(vas))
                for r in obj.relocations:
                    if r.section_number != s.section_number or r.virtual_address < s.value:
                        continue
                    target = obj.symbol_by_index.get(r.symbol_index)
                    if target is None:
                        continue
                    off = r.virtual_address - s.value
                    word = struct.unpack('<I', image.bytes_at_va(vt + off, 4))[0]
                    rows.append((s.name, off // 4, target.name, word))
    return rows


def describe_references(refs) -> str:
    kinds = Counter(kind for _site, kind in refs)
    parts = [f"{kinds[k]} {k}{'s' if kinds[k] != 1 else ''}" for k in ('call', 'jmp') if kinds[k]]
    return ', '.join(parts) or 'none'


def main(argv=None) -> int:
    from mcm2tool.pe import PEImage
    from tools.audit_game_vtables import DEFAULT_RETAIL, latest_build, load_bindings
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--retail', type=Path, default=Path(os.environ.get('MCM2_EXE', DEFAULT_RETAIL)))
    ap.add_argument('--build', type=Path, default=None,
                    help='build directory with mcm2.map and objects (default: the newest under work/game-build)')
    ap.add_argument('--retail-only', action='store_true', help='check retail\'s copies only')
    args = ap.parse_args(argv)
    if not args.retail.is_file():
        print(f'retail image missing: {args.retail}', file=sys.stderr)
        return 2
    image = PEImage(args.retail)
    problems, refs, targets = check_retail(image)
    print('Retail copies (direct references from retail code; vtable slots):')
    for p in COPY_PAIRS:
        print(f'  {p.text:22} inline {p.inline:#010x} ({describe_references(refs.get(p.inline, ()))}; '
              f'{len(targets.get(p.inline, ()))} slots), out-of-line {p.outline:#010x} '
              f'({describe_references(refs.get(p.outline, ()))}; {len(targets.get(p.outline, ()))} slots)'
              + (f'\n      {p.note}' if p.note else ''))
    shared = unclassified_shared_bodies(image, targets)
    print(f'Short bodies that several vtable targets share and no pair classifies: {len(shared)}')
    for body, vas in sorted(shared.items()):
        print(f'  {body.hex():24} {", ".join(f"{va:#010x}" for va in vas)}')
    for line in problems:
        print('PROBLEM:', line)
    if args.retail_only:
        return 1 if problems else 0

    build = args.build or latest_build()
    if build is None or not (build / 'mcm2.map').is_file():
        print('no linked build; run tools/build_game.py first', file=sys.stderr)
        return 2
    functions = map_functions((build / 'mcm2.map').read_text(encoding='latin-1'))
    claims = defaultdict(set)
    for symbol, vas in load_bindings(ROOT).items():
        for va in vas:
            claims[symbol].add((va, 'binding'))
    for vtable, slot, symbol, word in build_slot_words(build, image):
        claims[symbol].add((word, f'slot {slot} of {vtable}'))
    found, agree = mismatches(functions, claims)
    print(f'\nBuild {build}: {sum(agree.values())} functions agree with their copy, {len(found)} differ')
    for m in found:
        want = 'inline' if m.retail == m.pair.inline else 'out-of-line'
        ours = 'inline' if m.inline else 'out of line'
        how = m.how if len(m.how) <= 3 else m.how[:3] + (f'{len(m.how) - 3} more',)
        print(f'  {m.symbol} ({m.obj}) is {ours}; {m.retail:#010x} is the {want} `{m.pair.text}` '
              f'({"; ".join(how)})')
    return 1 if problems else 0


if __name__ == '__main__':
    sys.exit(main())
