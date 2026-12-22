#!/usr/bin/env python3
"""Turn config/placeholders.json into a runtime watch list (runtime/d3drm/watch.c).

usage:
  PYTHONPATH=. python tools/runtime_watchlist.py [--analysis DIR] [--layout FILE] [--out DIR]
                                                 [--symbols] [--break NAME ...]

For every placeholder key the tool decides whether a running game shows it:

  global   a bound data symbol (its VA from the *.bindings.json files), or for a type
           name, every bound static whose decorated name spells that type;
  member   a member of a class reachable from a bound global of class type: through
           pointer members (`X*`, the first element of `X**`), embedded members and
           non-virtual bases, taken from the VC6 layout (tools/layout_report.py), and
           through a downcast where the declared pointee is a base of the class, or
           where the source stores `(T*)new X(...)` in that member, guarded by the
           class's vtables (`vt=`) from analysis/vtables.json;
  slot     an UnknownVirtualSlotN whose function is not shared with another slot:
           an execute breakpoint (`breakx`) on it, written to separate break files,
           since only four debug registers exist.

A member past the end of every object its chains can hold (a view pointer the source
fills with `new X` of a smaller class) is not watched, and chains do not pass through
pointers that dangle after a delete (DANGLING_GLOBALS, DANGLING_MEMBERS).

Keys are grouped by their recorded reason. `no-access` keys (retail never touches them)
are skipped. `only-written` keys go in a low-priority group: a change during play would
contradict the reason. `order-held` keys are fixed by retail's .bss or COMDAT order,
`span` keys are view pads and multi-member spans (watched as bytes, up to 64), and
everything else is `candidate`.

Outputs (in --out, default work/runtime-watch/): watch.txt (MCM2_WATCH), break-slots-N.txt
(four execute breakpoints each, with the whole watch list), summary.txt and summary.json.
--break NAME (repeatable, up to four) marks those watch entries `break` in watch-break.txt.
"""
from __future__ import annotations

import argparse
import heapq
from collections import Counter, defaultdict
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

GROUPS = ('candidate', 'span', 'order-held', 'only-written')
NO_ACCESS = re.compile(r'no (retail )?access|no code or data reference|nothing in retail sets|'
                       r'retail calls none|no retail caller|has no caller|only its empty initializer|'
                       r'no access but', re.I)
ONLY_WRITTEN = re.compile(r'only written|only a constant is stored|nothing reads it|only cleared|'
                          r'only (the \w+ )?constructor touches|only released|only freed|'
                          r'nothing reads a member|nothing uses it|nothing else', re.I)
ORDER_HELD = re.compile(r'\.bss order|comdat order|held back|kept because the rename|bss walk|'
                        r'reorders the four', re.I)
SPAN = re.compile(r'view pad|pad over|multi-member|split|union arm|alignment pad|padding', re.I)

SCALAR = {
    'int': 'i32', 'long': 'i32', 'BOOL': 'i32', 'HRESULT': 'i32', 'signed int': 'i32',
    'unsigned int': 'u32', 'unsigned long': 'u32', 'DWORD': 'u32', 'UINT': 'u32', 'ULONG': 'u32',
    'short': 'i16', 'signed short': 'i16', 'unsigned short': 'u16', 'WORD': 'u16',
    'char': 'i8', 'signed char': 'i8', 'unsigned char': 'u8', 'BYTE': 'u8', 'bool': 'u8',
    'float': 'f32',
}
DECORATED_SCALAR = {'H': 'i32', 'I': 'u32', 'J': 'i32', 'K': 'u32', 'F': 'i16', 'G': 'u16',
                    'D': 'i8', 'C': 'i8', 'E': 'u8', 'M': 'f32'}
MAX_DEREFS = 6
MAX_ALTERNATES = 5
# Pointer globals initialised to another root (MSZoneInterface.cpp: LpGame = &g_TrackGameInstance).
SAME_AS = {'LpGame'}
MAX_SAME_EDGE = 2    # alternates entering a class through the same member
# The trial runs Voodoo Basin (Nationals) and the Donner Pass Stunt Quarry only
# (runtime/README.md); the other three event owners stay null in the demo.
TRIAL_DEAD_EVENTS = {('TrackGame', 'supercrossEvent'), ('TrackGame', 'bajaEnduroEvent'),
                     ('TrackGame', 'tagEvent')}
# Pointers that keep pointing at a deleted object (naming session 1, 2026-12-20): their
# chains read whatever reuses the memory. UIListBox::Sort sets g_SortingDialog and nothing
# clears it; D3DIMSoultreeCharacter's load deletes Character::sltFile without clearing it.
DANGLING_GLOBALS = {'g_SortingDialog'}
DANGLING_MEMBERS = {('Character', 'sltFile')}
MAX_GUARDS = 16     # watch.c's WATCH_GUARDS
MAX_DOWNCASTS = 12   # a pointee with more derived classes is too general to downcast from


def classify(reason: str) -> str:
    if NO_ACCESS.search(reason):
        return 'no-access'
    if ORDER_HELD.search(reason):
        return 'order-held'
    if ONLY_WRITTEN.search(reason):
        return 'only-written'
    if SPAN.search(reason):
        return 'span'
    return 'candidate'


def load_bindings(root: Path) -> dict[str, int]:
    out: dict[str, int] = {}
    for d in ('src', 'samples'):
        for f in sorted((root / d).rglob('*.bindings.json')):
            try:
                rows = json.loads(f.read_text())
            except (OSError, ValueError):
                continue
            if isinstance(rows, dict):
                for sym, va in rows.items():
                    if isinstance(va, str) and va.startswith('0x') and not sym.startswith('__FILE__'):
                        out.setdefault(sym, int(va, 16))
    return out


def watch_type(type_name: str, size: int) -> str:
    t = re.sub(r'\b(const|volatile|struct|class|enum)\b', '', type_name).strip()
    if t.endswith('*'):
        return 'ptr'
    if t in SCALAR and size == {'i32': 4, 'u32': 4, 'f32': 4, 'i16': 2, 'u16': 2, 'i8': 1,
                                'u8': 1}[SCALAR[t]]:
        return SCALAR[t]
    if size == 4 and not t.endswith(']'):
        return 'i32'                           # an enum or a typedef of int
    return f'bytes:{max(1, min(size, 64))}'


class Layout:
    def __init__(self, path: Path):
        data = json.loads(path.read_text())
        self.classes: dict[str, dict] = {}
        for name, variants in data['classes'].items():
            self.classes[name] = variants[0]['layout']
        self.derived: dict[str, set[str]] = defaultdict(set)   # base -> classes deriving at offset 0
        for name, c in self.classes.items():
            for b in c.get('bases', []):
                if not b.get('virtual') and b.get('offset') == 0:
                    self.derived[b['name']].add(name)

    def descendants(self, name: str) -> set[str]:
        out, todo = set(), [name]
        while todo:
            for d in self.derived.get(todo.pop(), ()):
                if d not in out:
                    out.add(d)
                    todo.append(d)
        return out


def pointee(type_name: str) -> tuple[str, int] | None:
    """('X', stars) of a pointer type `X*` or `X**`."""
    m = re.fullmatch(r'(?:const\s+)?(\w+)\s*(\*+)', type_name.strip())
    return (m.group(1), len(m.group(2))) if m else None


def source_new_targets(root: Path) -> dict[str, set[str]]:
    """member name -> classes the source stores with `member = (T*)new X(...)` or `= new X(...)`."""
    pattern = re.compile(r'(?:->|\.|\b)(\w+)\s*=\s*(?:\(\s*\w+\s*\*\s*\)\s*)?\(?\s*new\s*(?:\([^)]*\)\s*)?'
                         r'([A-Z]\w+)\s*\(')
    out: dict[str, set[str]] = defaultdict(set)
    for f in sorted((root / 'src/krusty2').glob('*.cpp')):
        for member, cls in pattern.findall(f.read_text(errors='replace')):
            out[member].add(cls)
    return out


def declared_arrays(root: Path) -> set[str]:
    names = set()
    for f in sorted((root / 'src/krusty2').glob('*.[ch]*')):
        for m in re.finditer(r'\b(g_\w+|s_\w+|Lp\w+)\s*\[', f.read_text(errors='replace')):
            names.add(m.group(1))
    return names


def class_vtables(analysis: Path, layout: Layout) -> dict[str, list[int]]:
    rows = json.loads((analysis / 'vtables.json').read_text())
    primary: dict[str, list[int]] = defaultdict(list)
    for r in rows:
        if r.get('object_offset') == 0:
            primary[r['class']].append(int(r['vtable_va'], 16))
    return primary


def guard_for(cls: str, layout: Layout, vtables: dict[str, list[int]]) -> list[int] | None:
    out = []
    for c in sorted({cls} | layout.descendants(cls)):
        out += vtables.get(c, [])
    return sorted(set(out)) if out else None


def admitted_size(cls: str, layout: Layout, vtables: dict[str, list[int]]) -> int | None:
    """The largest object a `vt=` guard for cls admits: cls and its descendants with vtables."""
    sizes = [layout.classes[c].get('size') for c in {cls} | layout.descendants(cls)
             if vtables.get(c) and c in layout.classes]
    return max(sizes) if sizes and None not in sizes else None


class Path_:
    """An address expression: base VA or symbol, then ops ('->', +n, vt=...)."""

    def __init__(self, base: str, ops: tuple = (), chain: str = '', derefs: int = 0, guards: int = 0,
                 limit: int | None = None):
        self.base, self.ops, self.chain, self.derefs, self.guards = base, ops, chain, derefs, guards
        # bytes readable from the current address: the size of the object really there,
        # when the hop says which (a `new X` in the source, or the classes a guard admits)
        self.limit = limit

    @property
    def cost(self) -> int:
        """Pointer hops, with a guarded downcast counting as three more."""
        return self.derefs + 3 * self.guards

    def add(self, offset: int, label: str) -> 'Path_':
        ops = self.ops
        if offset:
            if ops and isinstance(ops[-1], int):
                ops = ops[:-1] + (ops[-1] + offset,)
            else:
                ops = ops + (offset,)
        limit = None if self.limit is None else self.limit - offset
        return Path_(self.base, ops, self.chain + label, self.derefs, self.guards, limit)

    def deref(self, label: str = '', limit: int | None = None) -> 'Path_':
        return Path_(self.base, self.ops + ('->',), self.chain + label, self.derefs + 1, self.guards,
                     limit)

    def guard(self, guards: list[int], label: str, counted: bool = True,
              limit: int | None = None) -> 'Path_':
        text = 'vt=' + '|'.join(f'0x{g:08x}' for g in guards)
        if self.limit is not None:
            limit = self.limit if limit is None else min(limit, self.limit)
        return Path_(self.base, self.ops + (text,), self.chain + label, self.derefs,
                     self.guards + counted, limit)

    def text(self) -> str:
        parts = [self.base]
        for op in self.ops:
            if isinstance(op, int):
                parts.append(f'+0x{op:x}' if op >= 0 else f'-0x{-op:x}')
            else:
                parts.append(op)
        return ' '.join(parts)


def reach(layout: Layout, roots: list[tuple[str, Path_]], vtables, new_targets,
          skip: set[tuple[str, str]] = frozenset()) -> dict[str, list[Path_]]:
    """Up to MAX_ALTERNATES cheapest paths to each class (pointer hops, downcasts counting
    three more), the first being the cheapest. Alternates within one hop of it are kept,
    because only one of several owners (TrackGame's five event pointers, say) is live in a
    given race. A hop to a class with vtables checks them (`vt=`) at no cost, so a pointer
    member holding another class reads `-` instead of misreading it."""
    best: dict[str, list[Path_]] = defaultdict(list)
    queue: list = []
    order = 0
    for cls, path in roots:
        heapq.heappush(queue, (path.cost, order, cls, path))
        order += 1
    while queue:
        _, _, cls, path = heapq.heappop(queue)
        kept = best[cls]
        if cls not in layout.classes or path.derefs > MAX_DEREFS or len(kept) >= MAX_ALTERNATES:
            continue
        if kept and (path.cost > kept[0].cost + 1 or any(k.text() == path.text() for k in kept)):
            continue
        edge = path.chain.rsplit('.', 1)[-1]
        if sum(1 for k in kept if k.chain.rsplit('.', 1)[-1] == edge) >= MAX_SAME_EDGE:
            continue                       # keep routes through other members too
        kept.append(path)
        c = layout.classes[cls]

        def push(target, hop):
            nonlocal order
            order += 1
            heapq.heappush(queue, (hop.cost, order, target, hop))

        def typed(target, hop):
            g = guard_for(target, layout, vtables)
            if g and len(g) <= MAX_GUARDS:
                return hop.guard(g, '', counted=False, limit=admitted_size(target, layout, vtables))
            return hop

        for b in c.get('bases', []):
            if not b.get('virtual') and 'offset' in b:
                push(b['name'], path.add(b['offset'], f' [{b["name"]}]'))
        for m in c.get('members', []):
            if (cls, m['name']) in skip or (cls, m['name']) in DANGLING_MEMBERS:
                continue
            here = path.add(m['offset'], f'.{m["name"]}')
            if m.get('element') in layout.classes:
                push(m['element'], here)
            p = pointee(m.get('type', ''))
            if not p or p[1] > 2:
                continue
            # the source allocates only other classes here (`(T*)new X`, a view type T):
            # the object is one of those, so nothing past the largest of them is read
            made = [d for d in new_targets.get(m['name'], ()) if d in layout.classes]
            limit = None
            if made and p[0] not in made:
                sizes = [layout.classes[d].get('size') for d in made]
                limit = max(sizes) if None not in sizes else None
            hop = here.deref(' ->', limit if p[1] == 1 else None)
            if p[1] == 2:
                hop = hop.deref('[0] ->', limit)
            if p[0] in layout.classes:
                push(p[0], typed(p[0], hop))
            # a class the source stores in this member through a cast (`(T*)new X`)
            for d in sorted(new_targets.get(m['name'], ())):
                g = guard_for(d, layout, vtables)
                if d in layout.classes and d != p[0] and g and len(g) <= MAX_GUARDS:
                    push(d, hop.guard(g, f' ({d})', limit=admitted_size(d, layout, vtables)))
            # downcasts to classes deriving from the pointee, guarded by their vtables; not
            # from a pointee as general as GameObject, whose pointers (sibling lists, owners)
            # hold whatever object happens to be next
            descendants = layout.descendants(p[0]) if p[0] in layout.classes else ()
            if len(descendants) <= MAX_DOWNCASTS:
                for d in sorted(descendants):
                    g = guard_for(d, layout, vtables)
                    if g and len(g) <= MAX_GUARDS:
                        push(d, hop.guard(g, f' ({d})', limit=admitted_size(d, layout, vtables)))
    return {cls: paths for cls, paths in best.items() if paths}


def roots_from(bindings: dict[str, int], layout: Layout, arrays: set[str], symbols: bool):
    out = []
    for sym, va in bindings.items():
        m = re.match(r'\?(\w+)@(?:\w+@)*@([23])(PA|PB|QA|)([UV])(\w+)@@', sym)
        if not m or m.group(5) not in layout.classes:
            continue
        name, ptr, cls = m.group(1), bool(m.group(3)), m.group(5)
        if name in SAME_AS or name in DANGLING_GLOBALS:
            continue
        base = Path_(sym if symbols else f'0x{va:08x}', chain=name)
        if ptr and name not in arrays:
            path = base.deref(' ->')
        else:
            path = base                     # an object, or the first element of an array
        out.append((0 if name == 'LpGame' else 1 if ptr else 2, name, cls, path))
    out.sort(key=lambda r: (r[0], r[1]))
    return [(cls, path) for _, _, cls, path in out]


def member_index(layout: Layout) -> dict[str, dict]:
    out = {}
    for cls, c in layout.classes.items():
        for m in c.get('members', []):
            out[f'{cls}::{m["name"]}'] = m
    return out


def slot_function(analysis: Path, cls: str, slot: int) -> tuple[int | None, int]:
    """The function in `cls`'s primary vtable at `slot`, and how many vtable entries share it."""
    rows = json.loads((analysis / 'vtables.json').read_text())
    va = None
    for r in rows:
        if r['class'] == cls and r.get('object_offset') == 0 and slot < len(r['entries']):
            va = int(r['entries'][slot], 16)
            break
    if va is None:
        return None, 0
    shared = sum(1 for r in rows for e in r['entries'] if int(e, 16) == va)
    return va, shared


def build(args) -> dict:
    root = Path(args.root)
    analysis = Path(args.analysis)
    placeholders = json.loads((root / 'config/placeholders.json').read_text())
    layout = Layout(Path(args.layout))
    bindings = load_bindings(root)
    vtables = class_vtables(analysis, layout)
    best = reach(layout, roots_from(bindings, layout, declared_arrays(root), args.symbols), vtables,
                 source_new_targets(root), frozenset() if args.all_events else TRIAL_DEAD_EVENTS)
    members = member_index(layout)

    entries, slots, unobservable = [], [], []
    for key, info in placeholders.items():
        reason = info.get('reason', '')
        group = classify(reason)
        row = {'key': key, 'group': group, 'reason': reason}
        if group == 'no-access':
            unobservable.append({**row, 'why': 'no retail access recorded: nothing will change'})
            continue
        if '::' in key and re.search(r'::UnknownVirtualSlot\d+$', key):
            cls, slot = key.split('::')[0], int(key.rsplit('Slot', 1)[1])
            va, shared = slot_function(analysis, cls, slot)
            if va is None:
                unobservable.append({**row, 'why': 'no primary vtable for the class'})
            elif shared > 1:
                unobservable.append({**row, 'why': f'slot function 0x{va:08x} is shared by {shared} '
                                                   'vtable entries: an execute break names no slot'})
            else:
                slots.append({**row, 'name': key, 'expr': f'0x{va:08x}', 'type': 'u8',
                              'chain': f'{cls} slot {slot} = 0x{va:08x}'})
            continue
        if '::' in key:
            cls, member = key.split('::', 1)
            m = members.get(key)
            if m is None:
                why = ('a method or type name, not a data member' if cls in layout.classes
                       else 'owner class not in the layout')
                unobservable.append({**row, 'why': why})
                continue
            paths = best.get(cls)
            if not paths:
                unobservable.append({**row, 'why': f'no pointer chain from a bound global reaches {cls}'})
                continue
            size = m.get('size', 4)
            fits = [p for p in paths if p.limit is None or m['offset'] + size <= p.limit]
            if not fits:
                unobservable.append({**row, 'why': f'past the end of every object the chains to {cls} '
                                                   'reach (the source allocates smaller classes there)'})
                continue
            for n, path in enumerate(fits):
                here = path.add(m['offset'], f'.{member}')
                entries.append({**row, 'name': key if n == 0 else f'{key}#{n + 1}', 'expr': here.text(),
                                'type': watch_type(m.get('type', ''), m.get('size', 4)),
                                'chain': here.chain, 'derefs': here.derefs})
            continue
        # a global, a static's type name, or an enumerator
        hits = sorted((s, v) for s, v in bindings.items()
                      if re.match(rf'[?_]{re.escape(key)}(@|$)', s))
        typed = sorted((s, v) for s, v in bindings.items() if re.search(rf'@\d[UV]{re.escape(key)}@@', s))
        if hits:
            for n, (sym, va) in enumerate(hits):
                m = re.match(r'\?\w+@@3(.)A', sym)
                kind = DECORATED_SCALAR.get(m.group(1)) if m else None
                if kind is None and re.match(r'\?\w+@@3P', sym):
                    kind = 'ptr'
                entries.append({**row, 'name': key if n == 0 else f'{key}#{n + 1}',
                                'expr': sym if args.symbols else f'0x{va:08x}',
                                'type': kind or 'u32', 'chain': sym, 'derefs': 0})
        elif typed:
            size = layout.classes.get(key, {}).get('size', 16)
            for sym, va in typed:
                local = re.match(r'_?\?(\w+)@', sym).group(1)
                entries.append({**row, 'name': f'{key}@{local}'[:63],
                                'expr': sym if args.symbols else f'0x{va:08x}',
                                'type': f'bytes:{max(1, min(size, 64))}', 'chain': sym, 'derefs': 0})
        else:
            unobservable.append({**row, 'why': 'not bound to an address (an enumerator, a parameter '
                                               'or an unbound static)'})

    names = Counter()
    for e in entries + slots:
        names[e['name']] += 1
    for e in entries:
        if names[e['name']] > 1:
            raise SystemExit(f'duplicate watch name {e["name"]}')
    return {'entries': entries, 'slots': slots, 'unobservable': unobservable,
            'placeholders': len(placeholders)}


def line(e: dict, extra: str = '') -> str:
    return f'{e["name"]}  {e["expr"]} : {e["type"]}{extra}  # {e["chain"]}'


def write_outputs(result: dict, out: Path, marked: list[str]) -> None:
    out.mkdir(parents=True, exist_ok=True)
    head = ['# MCM2 runtime watch list (tools/runtime_watchlist.py); MCM2_WATCH=<this file>',
            '# name  base [-> | +off | vt=...]  : type  # chain from the global']
    body = []
    for group in GROUPS:
        rows = [e for e in result['entries'] if e['group'] == group]
        if rows:
            body.append(f'\n# ---- {group} ({len(rows)}) ----')
            body += [line(e) for e in rows]
    (out / 'watch.txt').write_text('\n'.join(head + body) + '\n')
    for old in out.glob('break-slots-*.txt'):
        old.unlink()
    for i in range(0, len(result['slots']), 4):
        group = result['slots'][i:i + 4]
        text = head + [f'\n# ---- execute breakpoints {i // 4 + 1} ----'] + \
            [line(e, ' breakx') for e in group] + body
        (out / f'break-slots-{i // 4 + 1}.txt').write_text('\n'.join(text) + '\n')
    if marked:
        known = {e['name'] for e in result['entries']}
        missing = [m for m in marked if m not in known]
        if missing or len(marked) > 4:
            raise SystemExit(f'--break: at most four watch names; not found: {missing}')
        text = head + [line(e, ' break' if e['name'] in marked else '') for e in result['entries']]
        (out / 'watch-break.txt').write_text('\n'.join(text) + '\n')


def summary(result: dict) -> dict:
    entries = result['entries']
    by_root = Counter('(the global itself)' if not e['derefs'] and e['chain'].startswith(('?', '_'))
                      else e['chain'].split(' ')[0].split('.')[0] for e in entries)
    observable_keys = {e['key'] for e in entries} | {e['key'] for e in result['slots']}
    return {
        'placeholders': result['placeholders'],
        'observable_keys': len(observable_keys),
        'watch_entries': len(entries),
        'by_group': dict(Counter(e['group'] for e in entries)),
        'by_root': dict(by_root.most_common()),
        'pointer_hops': dict(sorted(Counter(e['derefs'] for e in entries).items())),
        'execute_break_slots': len(result['slots']),
        'unobservable': len(result['unobservable']),
        'unobservable_by_why': dict(Counter(re.sub(r'0x[0-9a-f]+|\d+ vtable|reaches \w+', '…', u['why'])
                                            for u in result['unobservable']).most_common()),
    }


def summary_text(result: dict, s: dict) -> str:
    out = [f'{s["placeholders"]} placeholders: {s["observable_keys"]} observable '
           f'({s["watch_entries"]} watch entries, {s["execute_break_slots"]} slots by execute '
           f'breakpoint), {s["unobservable"]} not.', '', 'watch entries by group:']
    out += [f'  {g:13} {s["by_group"].get(g, 0)}' for g in GROUPS]
    out += ['', 'watch entries by root global:']
    out += [f'  {k:34} {v}' for k, v in s['by_root'].items()]
    out += ['', 'pointer hops from the root: ' +
            ', '.join(f'{k}: {v}' for k, v in s['pointer_hops'].items())]
    out += ['', 'unobservable, by why:']
    out += [f'  {v:4}  {k}' for k, v in s['unobservable_by_why'].items()]
    out += ['', 'unobservable keys:']
    out += [f'  {u["key"]:48} {u["group"]:12} {u["why"]}' for u in result['unobservable']]
    return '\n'.join(out) + '\n'


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--root', default=str(ROOT))
    ap.add_argument('--analysis', default=str(ROOT / 'analysis'))
    ap.add_argument('--layout', default=str(ROOT / 'work/layout/layout.json'))
    ap.add_argument('--out', default=str(ROOT / 'work/runtime-watch'))
    ap.add_argument('--symbols', action='store_true',
                    help='bases as decorated symbols (a source build) instead of retail VAs')
    ap.add_argument('--all-events', action='store_true',
                    help='also follow the three event owners the trial never creates')
    ap.add_argument('--break', dest='marked', action='append', default=[],
                    help='mark this watch entry `break` in watch-break.txt (up to four)')
    args = ap.parse_args(argv)
    result = build(args)
    out = Path(args.out)
    write_outputs(result, out, args.marked)
    s = summary(result)
    (out / 'summary.json').write_text(json.dumps({'summary': s, **result}, indent=1) + '\n')
    text = summary_text(result, s)
    (out / 'summary.txt').write_text(text)
    sys.stdout.write(text.split('\nunobservable keys:')[0] + f'\nwrote {out / "watch.txt"}\n')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
