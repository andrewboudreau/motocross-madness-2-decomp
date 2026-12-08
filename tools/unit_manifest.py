#!/usr/bin/env python3
"""The unit manifest, config/units.json: each translation unit of the game build
and the retail unit it reconstructs.

usage:
  PYTHONPATH=. python tools/unit_manifest.py                # counts against the baselines
  PYTHONPATH=. python tools/unit_manifest.py --unit GameUi  # one entry and its line order
  PYTHONPATH=. python tools/unit_manifest.py --write        # regenerate (needs analysis/ and a game build)
  PYTHONPATH=. python tools/unit_manifest.py --ratchet      # after a move; lower the baselines

``--write`` keeps each baseline at the lower of the old and the new count and
exits 1 when a count rose; ``--write --accept-rises`` records the rise.
tools/move_unit.py rewrites a moved unit's ``path`` and nothing else:
``--ratchet`` (no analysis/ needed) then re-derives its ``plan`` and lowers
any count that fell; the check fails while a plan is out of date.

``--write`` derives every field from data, never from names: the retail
``__FILE__`` strings and their loads (analysis/source_xrefs.json), the
functions each unit registers (tools/run_calibration.py cases and
``*targets.json`` entries whose source is a unit, an included source counting
for its includer), the units' ``__FILE__:`` binding keys and the Status table
of docs/ORIGINAL_UNITS.md. Evidence tiers (AGENTS.md, ORIGINAL_UNITS.md):

  confirmed    a registered function of the unit holds a load of the retail
               unit's ``.cpp`` string
  strong       registered functions between two loads of that unit, or a
               ``__FILE__:`` binding key bound to its string
  provisional  ``class``/``run`` neighbours (tools/tu_ownership.py), or only the
               ORIGINAL_UNITS.md row

An identical-code fold is no evidence: a body analysis/vtables.json holds at more
than one slot index, or that more than one class holds as its own
(analysis/vtable_overrides.json), counts like an address several units register.
Nor is a pick-any copy: a body that the object of a unit other than the one
registering it emits in a COMDAT of selection "any" (the out-of-line copy of a
header inline, a template or a compiler-generated function). LINK keeps whichever
copy it takes first, so the address names no owner. ``--write`` reads those
COMDATs from the objects of a game build (tools/build_game.py: the newest under
work/game-build, or ``--build``) through each unit's bindings.

A unit with no evidence is listed as unnamed, with the retail span of its
registered functions. ``planned`` follows the ROADMAP decisions: one flat
``src/krusty2``, retail spelling with a ``.cpp`` suffix; unnamed units keep
their name there. ``plan``: keep, move (folder only), rename, merge (a second
unit of one retail unit), check (provisional name), unnamed.

Two orders are counted, as a ratchet (the check fails only when a count rises):

  link order   LINK lays objects out in the order build_game.py gives them,
               case-insensitive by file name, as retail did. Units whose span
               cannot sit where their name sorts: n minus the longest run that
               ascends in retail order, for today's names and the planned ones.
               Retail itself: its unit names sorted case-insensitively are in
               string (and first-load) order, 0 deviations.
  line order   per unit, its registered functions in definition order against
               ascending retail address (n minus the longest ascending run).
               Only external definitions inside the unit's span count: statics,
               inline and pick-any functions (``??_G``, ``_$E``, templates) are
               placed by the compiler, overloads cannot be told apart by name.
"""
from __future__ import annotations

import argparse
import bisect
import copy
import json
import re
import sys
from collections import Counter, defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))

from mcm2tool.coff import CoffObject  # noqa: E402
from tools.build_game import source_files  # noqa: E402
from tools.rebuild_coverage import load_calibration_cases, load_targets  # noqa: E402
from tools.tu_ownership import attribute, is_pick_any  # noqa: E402
from tools.unit_layout import COMDAT_PICK_ANY, comdat_info  # noqa: E402

MANIFEST = Path('config/units.json')
XREFS = Path('analysis/source_xrefs.json')
VTABLES = Path('analysis/vtables.json')
OVERRIDES = Path('analysis/vtable_overrides.json')
BUILDS = Path('work/game-build')
DOC = Path('docs/ORIGINAL_UNITS.md')
FLAT = 'src/krusty2'
BS = chr(92)
TIERS = ('confirmed', 'strong', 'provisional')
DOC_ROW = re.compile(r'^\| `([^`]+)` \| `([^`]+)` \|', re.M)
DOC_STRING = re.compile(r'`D:' + re.escape(BS) * 2 + r'aardvark' + re.escape(BS) * 2 + r'VC'
                        + re.escape(BS) * 2 + r'krusty2' + re.escape(BS) * 2 + r'([^`]+)` \(`(0x[0-9a-fA-F]+)`\)')


# ---------------------------------------------------------------- inputs

def build_units(root: Path = ROOT) -> tuple[list[str], dict[str, str]]:
    """The game build's units in link order, and {included source: includer}."""
    spec = json.loads((root / 'config/game_build.json').read_text(encoding='utf-8'))
    units = [p.resolve().relative_to(root.resolve()).as_posix() for p in source_files(root, spec)]
    included = {e['path']: e['included_by'] for e in spec.get('included_sources', [])}
    return units, included


def retail_units(xrefs: list[dict]) -> list[dict]:
    """The retail ``.cpp`` strings in string order, which is link order."""
    out = []
    for e in xrefs:
        name = e['path'].split(BS)[-1]
        if not name.lower().endswith(('.cpp', '.c')):
            continue
        loads = sorted(int(x, 16) for x in e.get('text_xrefs', []))
        out.append({'name': name, 'string_va': f"0x{int(e['string_va'], 16):08x}",
                    'first_load': f'0x{loads[0]:08x}' if loads else None, 'loads': len(loads)})
    out.sort(key=lambda u: int(u['string_va'], 16))
    for i, u in enumerate(out):
        u['link'] = i
    return out


def registered_functions(root: Path, units: list[str], included: dict[str, str]):
    """Registered functions defined by exactly one unit: [{va, end, symbol, object}],
    sorted by address, and the addresses that several units register."""
    unit_set = set(units)
    rows = [(int(c['target_va'], 16), int(c['target_size']), c['source'], c['symbol'])
            for c in load_calibration_cases(root)]
    rows += [(t['va'], t['size'], t['source'], t['symbol']) for t in load_targets(root)]
    owners: dict[int, dict[str, tuple[int, str]]] = defaultdict(dict)
    for va, size, source, symbol in rows:
        source = included.get(source, source)
        if source not in unit_set:
            continue
        prev = owners[va].get(source)
        if prev is None or symbol_rank(symbol) > symbol_rank(prev[1]):
            owners[va][source] = (max(size, 1), symbol)
    functions, shared = [], []
    for va in sorted(owners):
        if len(owners[va]) > 1:
            shared.append(va)
            continue
        (source, (size, symbol)), = owners[va].items()
        functions.append({'va': va, 'end': va + size, 'symbol': symbol, 'object': source})
    return functions, shared


def symbol_rank(symbol: str) -> tuple[int, int]:
    return (symbol.startswith('?') and symbol.endswith('Z'), len(symbol))


def fold_addresses(root: Path) -> set[int]:
    """Bodies that several virtual functions share: identical-code folds. LINK keeps one
    copy of identical code wherever one of its objects put it, so the address places no
    owner. A body is one when analysis/vtables.json holds it at more than one slot index,
    or when more than one class holds it as its own (analysis/vtable_overrides.json: an
    override, an introduced or a root slot); a derived class's table that inherits the
    body from its base does not count."""
    slots: dict[int, set[int]] = defaultdict(set)
    for table in json.loads((root / VTABLES).read_text(encoding='utf-8')):
        for i, va in enumerate(table.get('entries') or []):
            if isinstance(va, str):
                slots[int(va, 16)].add(i)
    classes: dict[int, set[str]] = defaultdict(set)
    for table in json.loads((root / OVERRIDES).read_text(encoding='utf-8')):
        for slot in table.get('slots') or []:
            if slot.get('relation') != 'inherited' and isinstance(slot.get('function_va'), str):
                classes[int(slot['function_va'], 16)].add(table['class'])
    return ({va for va, s in slots.items() if len(s) > 1}
            | {va for va, c in classes.items() if len(c) > 1})


def latest_build(root: Path) -> Path | None:
    """The newest game build (tools/build_game.py) that holds a report."""
    builds = sorted((root / BUILDS).glob('build-*/report.json'), key=lambda p: p.stat().st_mtime)
    return builds[-1].parent if builds else None


def pick_any_functions(path: Path) -> set[str]:
    """The external functions a COFF object defines in COMDAT sections of selection "any"
    (header inlines, templates, compiler-generated functions: any object that uses one
    may emit it)."""
    obj = CoffObject(path)
    selection = comdat_info(obj)
    return {s.name for s in obj.symbols
            if s.storage_class == 2 and s.type == 0x20 and s.section_number > 0
            and selection.get(s.section_number, (None, None))[0] == COMDAT_PICK_ANY}


def pick_any_copies(root: Path, build: Path, units: list[str]) -> dict[int, set[str]]:
    """{retail VA: units whose objects emit the body there as a pick-any COMDAT}, through
    each unit's bindings of the functions its object defines that way."""
    copies: dict[int, set[str]] = defaultdict(set)
    for unit in units:
        obj = (build / 'objects' / unit).with_suffix('.obj')
        bindings = root / (unit[:-len('.cpp')] + '.bindings.json')
        if not obj.is_file() or not bindings.is_file():
            continue
        bound = json.loads(bindings.read_text(encoding='utf-8'))
        for name in pick_any_functions(obj):
            if isinstance(bound.get(name), str):
                copies[int(bound[name], 16)].add(unit)
    return copies


def owned(functions: list[dict], folds: set[int], copies: dict[int, set[str]]) -> list[dict]:
    """The registered functions whose address can name an owner: no identical-code fold, and
    no body that the object of another unit than the registering one emits as a pick-any copy."""
    return [f for f in functions if f['va'] not in folds and not copies.get(f['va'], set()) - {f['object']}]


def file_keys(root: Path, unit: str, strings: dict[int, str]) -> set[str]:
    """Retail units whose string a ``__FILE__:<name>.cpp`` key of the unit's bindings binds."""
    path = root / (unit[:-len('.cpp')] + '.bindings.json')
    if not path.is_file():
        return set()
    out = set()
    for key, value in json.loads(path.read_text(encoding='utf-8')).items():
        if key.lower().startswith('__file__:') and key.lower().endswith(('.cpp', '.c')) and isinstance(value, str):
            name = strings.get(int(value, 16))
            if name:
                out.add(name)
    return out


def doc_rows(root: Path) -> dict[str, dict]:
    """ORIGINAL_UNITS.md Status rows: {file: {'unit': name, 'string': (name, va) or None}}."""
    path = root / DOC
    if not path.is_file():
        return {}
    out = {}
    for line in path.read_text(encoding='utf-8').splitlines():
        m = DOC_ROW.match(line)
        if not m:
            continue
        s = DOC_STRING.search(line)
        out[m.group(2)] = {'unit': m.group(1), 'string': (s.group(1), s.group(2).lower()) if s else None}
    return out


# ---------------------------------------------------------------- evidence

def attribute_units(units: list[str], functions: list[dict], anchors, keys: dict[str, set[str]],
                    docs: dict[str, dict], retail: set[str]):
    """{unit: {retail name: Counter(anchor, between, class, run, file_key, doc)}} and the
    per-function evidence."""
    evidence = attribute(functions, anchors)
    tally: dict[str, dict[str, Counter]] = {u: defaultdict(Counter) for u in units}
    for f, e in zip(functions, evidence):
        if e is None or ',' in e[1] or is_pick_any(f['symbol']):
            continue
        tally[f['object']][e[1]][e[0]] += 1
    for unit, names in keys.items():
        for name in names:
            tally[unit][name]['file_key'] += 1
    for path, row in docs.items():
        if path in tally and row['unit'] in retail:
            tally[path][row['unit']]['doc'] += 1
    return tally, evidence


def tier(counts: Counter) -> str | None:
    if counts['anchor']:
        return 'confirmed'
    if counts['between'] or counts['file_key']:
        return 'strong'
    if counts['class'] or counts['run'] or counts['doc']:
        return 'provisional'
    return None


def best_name(names: dict[str, Counter]) -> str | None:
    """The retail unit most of a unit's code belongs to: anchored and in-between
    functions first, then provisional neighbours, then binding keys and the doc."""
    ranked = sorted(((c['anchor'] + c['between'], c['anchor'], c['file_key'], c['class'] + c['run'], c['doc'], n)
                     for n, c in names.items() if tier(c)), reverse=True)
    return ranked[0][-1] if ranked else None


def main_run(functions: list[dict], unit: str) -> list[dict]:
    """The unit's longest stretch of consecutive registered functions in address order."""
    best, run = [], []
    for f in functions:
        if f['object'] == unit and not is_pick_any(f['symbol']):
            run.append(f)
            if len(run) > len(best):
                best = list(run)
        elif not is_pick_any(f['symbol']):
            run = []
    return best


def lis(values: list[int]) -> int:
    tails: list[int] = []
    for v in values:
        i = bisect.bisect_left(tails, v)
        tails[i:i + 1] = [v]
    return len(tails)


# ---------------------------------------------------------------- line order

def qualified_name(symbol: str) -> str | None:
    """``Class::Name`` (or ``Name``) of a registered symbol, full or partial; None for
    operators, special and compiler-generated names."""
    s = symbol
    if not s or '$' in s.split('@')[0] or s.startswith('??_'):
        return None
    if s.startswith('??0') or s.startswith('??1'):
        parts = s[3:].split('@@')[0].split('@')
        if not parts[0] or any(not p or p[0].isdigit() or p[0] == '?' for p in parts):
            return None
        cls = '::'.join(reversed(parts))
        return f'{cls}::{parts[0]}' if s[2] == '0' else f'{cls}::~{parts[0]}'
    if s.startswith('??'):
        return None
    if s.startswith('?'):
        s = s[1:]
    elif s.startswith('_') and '@@' not in s:
        return s[1:].split('@')[0] or None
    parts = s.split('@@')[0].split('@')
    if any(not p or p[0].isdigit() or p[0] == '?' for p in parts):
        return None
    return '::'.join(reversed(parts))


def unit_text(root: Path, unit: str, included: dict[str, str]) -> str:
    """The unit's source with its included ``.cpp`` sources spliced in where included."""
    text = (root / unit).read_bytes().decode('latin-1')
    for fragment, owner in included.items():
        if owner != unit:
            continue
        name = re.escape(Path(fragment).name)
        body = (root / fragment).read_bytes().decode('latin-1')
        text = re.sub(r'^[ \t]*#[ \t]*include[ \t]*"[^"]*' + name + r'"[^\n]*$', lambda m: body, text,
                      count=1, flags=re.M)
    return text


def definitions(text: str, name: str) -> list[re.Match]:
    """Definitions of ``Class::Name``/``Name`` whose declarator starts a line
    (tools/unit_source.py's rule); a bare name must not be a member's tail."""
    pattern = re.compile(r'^(?=[^\s#/])([^;{}()\n]*?)(?<![\w:~])' + re.escape(name)
                         + r'\s*\([^;{}]*\)[^;{}]*\{', re.M)
    return list(pattern.finditer(text))


def line_order(root: Path, unit: str, members: list[dict], included: dict[str, str]):
    """(placed functions in definition order as (position, va, name), unplaced count)."""
    text = unit_text(root, unit, included)
    by_name: dict[str, list[dict]] = defaultdict(list)
    unplaced = 0
    for f in members:
        name = qualified_name(f['symbol'])
        if name is None:
            unplaced += 1
        else:
            by_name[name].append(f)
    placed = []
    for name, fs in by_name.items():
        found = definitions(text, name)
        if len(fs) != 1 or len(found) != 1:
            unplaced += len(fs)
            continue
        declarator = found[0].group(1)
        if re.search(r'\b(static|inline|__inline|__forceinline)\b', declarator):
            unplaced += 1
            continue
        placed.append((found[0].start(), fs[0]['va'], name))
    placed.sort()
    return placed, unplaced


# ---------------------------------------------------------------- the manifest

def generate(root: Path, build: Path) -> dict:
    xrefs = json.loads((root / XREFS).read_text(encoding='utf-8'))
    retail = retail_units(xrefs)
    strings = {int(u['string_va'], 16): u['name'] for u in retail}
    names = {u['name'] for u in retail}
    anchors = sorted((int(x, 16), e['path'].split(BS)[-1]) for e in xrefs
                     if e['path'].split(BS)[-1] in names for x in e.get('text_xrefs', []))
    units, included = build_units(root)
    functions, _ = registered_functions(root, units, included)
    # A fold or another unit's pick-any copy places no owner: like an address several units
    # register, it is no evidence.
    functions = owned(functions, fold_addresses(root), pick_any_copies(root, build, units))
    keys = {u: file_keys(root, u, strings) for u in units}
    docs = doc_rows(root)
    tally, evidence = attribute_units(units, functions, anchors, keys, docs, names)
    by_unit = defaultdict(list)
    for f, e in zip(functions, evidence):
        by_unit[f['object']].append((f, e))

    entries = []
    for path in units:
        name = best_name(tally[path])
        own = [(f, e) for f, e in by_unit[path] if not is_pick_any(f['symbol'])]
        members = [f for f, e in own if name and e and e[1] == name] or main_run(functions, path)
        entry = {'path': path, 'retail_name': name,
                 'evidence': tier(tally[path][name]) if name else None,
                 'counts': {k: v for k, v in sorted(tally[path][name].items()) if v} if name else {}}
        others = {n: dict(sorted((k, v) for k, v in c.items() if v)) for n, c in sorted(tally[path].items())
                  if n != name and tier(c)}
        if others:
            entry['also'] = others
        entry.update({
            'span': [f"0x{min(f['va'] for f in members):08x}", f"0x{max(f['end'] for f in members):08x}"]
            if members else None,
            'functions': len(own), 'in_span': len(members)})
        entries.append(entry)
    starts = sorted(int(e['span'][0], 16) for e in entries if e['span'])
    for e in entries:
        e['retail_order'] = starts.index(int(e['span'][0], 16)) if e['span'] else None
    plan_entries(entries)
    manifest = {
        '_about': ('Generated by tools/unit_manifest.py --write; see docs/MOVING_UNITS.md. '
                   'Baselines only fall: --ratchet lowers them, a rise fails tests/test_unit_manifest.py.'),
        'retail_units': retail,
        'units': entries,
    }
    manifest['baseline'] = measure(root, manifest)
    return manifest


def plan_entries(entries: list[dict]) -> None:
    """planned path and plan for every entry (in place)."""
    groups = defaultdict(list)
    for e in entries:
        if e['retail_name'] and e['evidence'] in ('confirmed', 'strong'):
            groups[e['retail_name']].append(e)
    primary = {}
    for name, members in groups.items():
        members.sort(key=lambda e: (-(e['counts'].get('anchor', 0) + e['counts'].get('between', 0)),
                                    -e['counts'].get('anchor', 0), e['path']))
        primary[name] = members[0]['path']
    for e in entries:
        e.pop('merge_into', None)
        name = e['retail_name']
        if name:
            stem = name.rsplit('.', 1)[0]
            e['planned'] = f'{FLAT}/{stem}.cpp'
        else:
            e['planned'] = f"{FLAT}/{e['path'].rsplit('/', 1)[-1]}"
        if not name:
            e['plan'] = 'unnamed'
        elif e['evidence'] == 'provisional':
            e['plan'] = 'check'
        elif primary[name] != e['path']:
            e['plan'] = 'merge'
            e['merge_into'] = primary[name]
        elif e['path'] == e['planned']:
            e['plan'] = 'keep'
        elif e['path'].rsplit('/', 1)[-1] == e['planned'].rsplit('/', 1)[-1]:
            e['plan'] = 'move'
        else:
            e['plan'] = 'rename'


def stale_plans(entries: list[dict]) -> list[str]:
    """Entries whose planned path or plan no longer follows from their path: a move or
    a rename since the last --write or --ratchet."""
    fresh = copy.deepcopy(entries)
    plan_entries(fresh)
    return [f"{e['path']}: {e['plan']} -> {f['plan']}" for e, f in zip(entries, fresh)
            if any(e.get(k) != f.get(k) for k in ('planned', 'plan', 'merge_into'))]


# ---------------------------------------------------------------- measures

def link_deviations(entries: list[dict], key) -> tuple[int, list[str]]:
    """n minus the longest ascending run of span starts, in the order `key` gives."""
    placed = [e for e in entries if e['span']]
    placed.sort(key=key)
    starts = [int(e['span'][0], 16) for e in placed]
    # which ones are off: those not in one longest ascending run
    keep = longest_ascending(starts)
    return len(placed) - len(keep), [placed[i]['path'] for i in range(len(placed)) if i not in keep]


def longest_ascending(values: list[int]) -> set[int]:
    tails, tails_at, parent = [], [], [-1] * len(values)
    for i, v in enumerate(values):
        j = bisect.bisect_left(tails, v)
        if j:
            parent[i] = tails_at[j - 1]
        tails[j:j + 1] = [v]
        tails_at[j:j + 1] = [i]
    out, i = set(), tails_at[-1] if tails_at else -1
    while i >= 0:
        out.add(i)
        i = parent[i]
    return out


def planned_key(e: dict):
    return (e['planned'].rsplit('/', 1)[-1].casefold(), int(e['span'][0], 16))


def current_key(e: dict):
    name = e['path'].rsplit('/', 1)[-1]
    return (name.casefold(), e['path'].casefold())


def unit_members(root: Path, manifest: dict):
    """{unit: functions inside its span} from today's registrations."""
    units, included = build_units(root)
    functions, _ = registered_functions(root, units, included)
    out = defaultdict(list)
    spans = {e['path']: e['span'] for e in manifest['units'] if e['span']}
    for f in functions:
        span = spans.get(f['object'])
        if span and int(span[0], 16) <= f['va'] < int(span[1], 16) and not is_pick_any(f['symbol']):
            out[f['object']].append(f)
    return out, included


def measure(root: Path, manifest: dict) -> dict:
    retail = manifest['retail_units']
    alphabetical = [u['name'].casefold() for u in sorted(retail, key=lambda u: int(u['string_va'], 16))]
    current, _ = link_deviations(manifest['units'], current_key)
    planned, _ = link_deviations(manifest['units'], planned_key)
    members, included = unit_members(root, manifest)
    lines = {}
    for e in manifest['units']:
        placed, _ = line_order(root, e['path'], members.get(e['path'], []), included)
        off = len(placed) - lis([va for _, va, _ in placed])
        if off:
            lines[e['path']] = off
    return {
        'retail_alphabetical': len(alphabetical) - lis_order(alphabetical),
        'link_order': {'current': current, 'planned': planned},
        'line_order_total': sum(lines.values()),
        'line_order': dict(sorted(lines.items())),
    }


def lis_order(names: list[str]) -> int:
    rank = {n: i for i, n in enumerate(sorted(names))}
    return lis([rank[n] for n in names])


# ---------------------------------------------------------------- files

def load(root: Path = ROOT) -> dict:
    return json.loads((root / MANIFEST).read_text(encoding='utf-8'))


def dump(manifest: dict) -> str:
    """One retail unit or unit per line, so a move or a rename is a one-line diff."""
    lines = ['{', f'  "_about": {json.dumps(manifest["_about"])},', '  "retail_units": [']
    lines += [f'    {json.dumps(u)},' for u in manifest['retail_units']]
    lines[-1] = lines[-1].rstrip(',')
    lines += ['  ],', '  "units": [']
    lines += [f'    {json.dumps(e)},' for e in manifest['units']]
    lines[-1] = lines[-1].rstrip(',')
    lines += ['  ],', '  "baseline": ' + json.dumps(manifest['baseline'], indent=2).replace('\n', '\n  '), '}']
    return '\n'.join(lines) + '\n'


def write(root: Path, manifest: dict) -> None:
    path = root / MANIFEST
    text = dump(manifest)
    if path.is_file() and b'\r\n' in path.read_bytes():
        text = text.replace('\n', '\r\n')
    path.write_bytes(text.encode('utf-8'))


def ratchet(old: dict, new: dict) -> dict:
    """The lower of each baseline count: a unit no longer listed drops out, and a unit
    the old baseline does not list stays at 0 (only --write --accept-rises takes a rise)."""
    out = dict(old)
    out['retail_alphabetical'] = min(old['retail_alphabetical'], new['retail_alphabetical'])
    out['link_order'] = {k: min(old['link_order'][k], new['link_order'][k]) for k in old['link_order']}
    lower = {p: min(n, old['line_order'].get(p, 0)) for p, n in new['line_order'].items()}
    out['line_order'] = {p: n for p, n in lower.items() if n}
    out['line_order_total'] = min(old['line_order_total'], new['line_order_total'])
    return out


def regressions(baseline: dict, now: dict) -> list[str]:
    out = []
    if now['retail_alphabetical'] > baseline['retail_alphabetical']:
        out.append(f"retail names out of alphabetical order: {now['retail_alphabetical']}")
    for k, v in now['link_order'].items():
        if v > baseline['link_order'][k]:
            out.append(f"link order ({k}): {v} > {baseline['link_order'][k]}")
    for path, v in now['line_order'].items():
        if v > baseline['line_order'].get(path, 0):
            out.append(f"line order of {path}: {v} > {baseline['line_order'].get(path, 0)}")
    if now['line_order_total'] > baseline['line_order_total']:
        out.append(f"line order total: {now['line_order_total']} > {baseline['line_order_total']}")
    return out


def summary(manifest: dict) -> str:
    entries = manifest['units']
    named = Counter(e['evidence'] for e in entries if e['retail_name'])
    plans = Counter(e['plan'] for e in entries)
    covered = {e['retail_name'] for e in entries if e['retail_name']}
    lines = [f"{len(entries)} units: {sum(named.values())} named ({', '.join(f'{named[t]} {t}' for t in TIERS)}), "
             f"{sum(1 for e in entries if not e['retail_name'])} unnamed, "
             f"{sum(1 for e in entries if not e['span'])} without registered code of their own",
             f"retail: {len(manifest['retail_units'])} named units, {len(covered)} with a repo unit",
             'plans: ' + ', '.join(f'{n} {p}' for p, n in sorted(plans.items()))]
    return '\n'.join(lines)


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0],
                                 formatter_class=argparse.RawDescriptionHelpFormatter, epilog=__doc__)
    ap.add_argument('--write', action='store_true',
                    help='regenerate config/units.json (needs analysis/ and a game build)')
    ap.add_argument('--build', type=Path,
                    help='with --write: the game build whose objects show the pick-any copies '
                         '(default: the newest under work/game-build)')
    ap.add_argument('--ratchet', action='store_true',
                    help='after a move: refresh the plans from the paths, and lower the baselines '
                         'to the counts of today')
    ap.add_argument('--accept-rises', action='store_true',
                    help="with --write: take today's counts as the baselines even where they rose")
    ap.add_argument('--unit', help='show the entries whose path contains this text, with line order')
    ap.add_argument('--root', type=Path, default=ROOT, help=argparse.SUPPRESS)
    args = ap.parse_args(argv)
    root = args.root
    if args.write:
        missing = [p for p in (XREFS, VTABLES, OVERRIDES) if not (root / p).is_file()]
        if missing:
            print(f'unit_manifest: {", ".join(p.as_posix() for p in missing)} missing; run make analyze first',
                  file=sys.stderr)
            return 2
        build = args.build or latest_build(root)
        if build is None or not (build / 'objects').is_dir():
            print('unit_manifest: no game build with objects; run tools/build_game.py first (or --build)',
                  file=sys.stderr)
            return 2
        manifest = generate(root, build)
        now = manifest['baseline']
        if (root / MANIFEST).is_file() and not args.accept_rises:
            old = load(root)['baseline']
            for p in old['line_order']:
                if p not in {e['path'] for e in manifest['units']}:
                    print(f'unit_manifest: {p} left the build; its baseline is dropped')
            manifest['baseline'] = ratchet(old, now)
        write(root, manifest)
        print(f'pick-any copies from the objects of {build.as_posix()}')
        print(summary(manifest))
        print('baseline:', json.dumps({k: v for k, v in manifest['baseline'].items() if k != 'line_order'}))
        bad = regressions(manifest['baseline'], now)
        for line in bad:
            print('regression (the baseline keeps the old count; --accept-rises takes it):', line)
        return 1 if bad else 0
    manifest = load(root)
    if args.unit:
        members, included = unit_members(root, manifest)
        for e in manifest['units']:
            if args.unit.lower() in e['path'].lower():
                print(json.dumps(e, indent=2))
                placed, unplaced = line_order(root, e['path'], members.get(e['path'], []), included)
                keep = longest_ascending([va for _, va, _ in placed])
                for i, (_, va, name) in enumerate(placed):
                    print(f"  0x{va:08x} {name}{'' if i in keep else '   <- out of retail order'}")
                print(f'  ({unplaced} in span but not placed: static, inline, overloaded or unnamed)')
        return 0
    now = measure(root, manifest)
    if args.ratchet:
        for line in stale_plans(manifest['units']):
            print('plan refreshed:', line)
        plan_entries(manifest['units'])
        manifest['baseline'] = ratchet(manifest['baseline'], now)
        write(root, manifest)
        print('baseline:', json.dumps(manifest['baseline']))
        return 0
    print(summary(manifest))
    print('now:     ', json.dumps({k: v for k, v in now.items() if k != 'line_order'}))
    print('baseline:', json.dumps({k: v for k, v in manifest['baseline'].items() if k != 'line_order'}))
    _, off = link_deviations(manifest['units'], current_key)
    print('link order today, units not where their name sorts:', ', '.join(p.rsplit('/', 1)[-1] for p in off))
    bad = regressions(manifest['baseline'], now)
    for line in bad:
        print('regression:', line)
    stale = stale_plans(manifest['units'])
    for line in stale:
        print('plan out of date (--ratchet refreshes it):', line)
    return 1 if bad or stale else 0


if __name__ == '__main__':
    raise SystemExit(main())
