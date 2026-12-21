#!/usr/bin/env python3
"""Summarise a runtime watchlog.txt (runtime/d3drm/watch.c) per watched name.

usage:
  python tools/watchlog_report.py WATCHLOG [--watch FILE] [--root DIR] [--json OUT] [--all]

For each name: how often and when (frames, time) it changed, the values it took (in the
order first seen) and their numeric range, the game state column at each change (menu
id, ` R` in a race), the Scroll Lock marks within MARK_WINDOW frames before a change
(the player's notes say what each mark was), a shape hint (constant, flag, small enum, counter, float, pointer,
bytes, unreadable), pokes, and for break entries every distinct writer (the EIP after
the access and the nearest return address into mcm2.exe) or execution, named by the
nearest bound function at or before it (`*.bindings.json`; `+0xNN` past its start, so
an unbound function shows as the bound one before it).

Names `Key#2`... are alternative pointer chains to the same placeholder key
(tools/runtime_watchlist.py); --watch FILE adds each name's chain and the key's group.
The text report lists names that changed or were written first, then the constant ones;
names that never read anything but `-` are counted, and listed with --all.
"""
from __future__ import annotations

import argparse
import bisect
from collections import Counter, defaultdict
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CODE_END = 0x00550000          # retail .text ends below the first vtable (0x00550414)
MAX_VALUES = 24
MARK_WINDOW = 300               # frames after a Scroll Lock mark that count as near it


def load_functions(root: Path) -> tuple[list[int], list[str]]:
    rows: dict[int, str] = {}
    for d in ('src', 'samples'):
        for f in sorted((root / d).rglob('*.bindings.json')):
            try:
                data = json.loads(f.read_text())
            except (OSError, ValueError):
                continue
            if not isinstance(data, dict):
                continue
            for sym, va in data.items():
                if not isinstance(va, str) or not va.startswith('0x') or sym.startswith('__FILE__'):
                    continue
                v = int(va, 16)
                if v >= CODE_END or re.search(r'@@[23]', sym):
                    continue
                rows.setdefault(v, sym)
    vas = sorted(rows)
    return vas, [rows[v] for v in vas]


def name_function(va: int, functions) -> str:
    vas, names = functions
    if not vas or va >= CODE_END:
        return ''
    i = bisect.bisect_right(vas, va - 1) - 1    # the EIP after a write may be the next function
    if i < 0:
        return ''
    off = va - vas[i]
    return names[i] + (f'+0x{off:x}' if off else '')


def number(value: str) -> float | None:
    try:
        return float(value)
    except ValueError:
        return None


def load_watch(path: Path | None) -> dict[str, dict]:
    out = {}
    if not path:
        return out
    group = ''
    for line in path.read_text().splitlines():
        m = re.match(r'#\s*----\s*(\S+)', line)
        if m:
            group = m.group(1)
            continue
        if not line.strip() or line.lstrip().startswith('#'):
            continue
        name = line.split()[0]
        out[name] = {'group': group, 'chain': line.split('#', 1)[1].strip() if '#' in line else ''}
    return out


def parse(path: Path) -> list[dict]:
    rows = []
    for line in path.read_text(errors='replace').splitlines():
        if not line or line.startswith('#'):
            continue
        parts = line.split('\t')
        if len(parts) < 7:
            continue
        parts += [''] * (8 - len(parts))
        frame, time, state, event, name, old, new, note = parts[:8]
        rows.append({'frame': int(frame), 'time': int(time), 'state': state, 'event': event,
                     'name': name, 'old': old, 'new': new, 'note': note})
    return rows


def shape(entry: dict) -> str:
    values = [v for v in entry['values'] if v != '-']
    t = entry['type'] or ''
    if not values:
        return 'unreadable'
    if entry['changes'] == 0:
        return 'constant'
    if t == 'ptr':
        return 'pointer'
    if t.startswith('bytes'):
        return 'bytes'
    nums = [number(v) for v in values]
    if t == 'f32':
        return 'float'
    if all(n is not None and n.is_integer() for n in nums):
        if set(nums) <= {0.0, 1.0}:
            return 'flag'
        if entry['changes'] >= 4 and entry['monotonic']:
            return 'counter'
        if len(set(nums)) <= 6 and not entry['busy']:
            return 'small enum'
        return 'integer'
    return 'mixed'


def report(rows: list[dict], functions, watch: dict[str, dict]) -> dict:
    names: dict[str, dict] = {}

    def entry(name):
        if name not in names:
            key = name.split('#')[0]
            names[name] = {'key': key, 'type': '', 'changes': 0, 'values': [], 'numeric': None,
                           'first_change': None, 'last_change': None, 'states': Counter(),
                           'busy': 0, 'pokes': [], 'writers': [], 'executions': [],
                           'monotonic': True, 'last_numeric': None, '_frames': [],
                           **watch.get(name, {})}
        return names[name]

    def see(e, value, frame=None):
        if value not in e['values'] and len(e['values']) < MAX_VALUES:
            e['values'].append(value)
        n = number(value) if e['type'] not in ('ptr',) and not e['type'].startswith('bytes') else None
        if n is not None:
            r = e['numeric'] or {'min': n, 'max': n}
            e['numeric'] = {'min': min(r['min'], n), 'max': max(r['max'], n)}
            if e['last_numeric'] is not None and n < e['last_numeric']:
                e['monotonic'] = False
            e['last_numeric'] = n

    marks = []
    for r in rows:
        ev = r['event']
        if ev == 'mark':
            marks.append({'mark': int(r['new']), 'frame': r['frame'], 'time': r['time'],
                          'state': r['state']})
            continue
        e = entry(r['name'])
        if ev == 'init':
            e['type'] = r['note']
            e['first_frame'] = r['frame']
            see(e, r['new'])
        elif ev in ('change', 'busy'):
            n = 1
            if ev == 'busy':
                m = re.search(r'changes=(\d+)', r['note'])
                n = int(m.group(1)) if m else 1
                e['busy'] += 1
                # the values a busy window skipped widen the range, not the value list
                for k in ('min', 'max'):
                    m = re.search(rf'{k}=(\S+)', r['note'])
                    v = number(m.group(1)) if m else None
                    if v is None:
                        continue
                    if e['numeric'] is None:
                        e['numeric'] = {'min': v, 'max': v}
                    e['numeric'] = {'min': min(e['numeric']['min'], v),
                                    'max': max(e['numeric']['max'], v)}
                    if k == 'min' and e['last_numeric'] is not None and v < e['last_numeric']:
                        e['monotonic'] = False
            e['changes'] += n
            e['_frames'].append(r['frame'])
            e['states'][r['state']] += n
            e['first_change'] = e['first_change'] or {'frame': r['frame'], 'time': r['time']}
            e['last_change'] = {'frame': r['frame'], 'time': r['time']}
            see(e, r['new'])
        elif ev == 'poke':
            e['pokes'].append({'frame': r['frame'], 'value': r['new'], 'note': r['note']})
        elif ev in ('write', 'access', 'exec'):
            hits = int(re.search(r'hits=(\d+)', r['note']).group(1)) if 'hits=' in r['note'] else 1
            eip, caller = int(r['old'], 16), int(r['new'], 16)
            target = e['executions'] if ev == 'exec' else e['writers']
            for w in target:
                if (w['eip'], w['caller']) == (f'0x{eip:08x}', f'0x{caller:08x}'):
                    w['hits'] = max(w['hits'], hits)
                    w['last_frame'] = r['frame']
                    w['states'][r['state']] += 1
                    break
            else:
                target.append({'eip': f'0x{eip:08x}', 'eip_function': name_function(eip, functions),
                               'caller': f'0x{caller:08x}',
                               'caller_function': name_function(caller, functions),
                               'hits': hits, 'first_frame': r['frame'], 'last_frame': r['frame'],
                               'states': Counter({r['state']: 1})})
    for e in names.values():
        e['shape'] = shape(e)
        e['states'] = dict(e['states'].most_common())
        for w in e['writers'] + e['executions']:
            w['states'] = dict(w['states'])
        del e['last_numeric']
    frames = [r['frame'] for r in rows]
    for e in names.values():          # the marks just before each change, to tie it to an action
        changed = e.pop('_frames')
        e['near_marks'] = sorted({m['mark'] for m in marks for c in changed
                                  if 0 <= c - m['frame'] <= MARK_WINDOW})
    return {'frames': max(frames) if frames else 0, 'marks': marks, 'names': names,
            'states': dict(Counter(r['state'] for r in rows if r['event'] == 'change').most_common())}


def text(result: dict, show_all: bool) -> str:
    names = result['names']
    active = [n for n, e in names.items() if e['changes'] or e['writers'] or e['executions']]
    constant = [n for n, e in names.items() if n not in active and e['shape'] == 'constant']
    unreadable = [n for n, e in names.items() if e['shape'] == 'unreadable' and n not in active]
    out = [f'{result["frames"]} frames, {len(names)} names: {len(active)} changed or hit, '
           f'{len(constant)} constant, {len(unreadable)} never readable', '']
    active.sort(key=lambda n: (-names[n]['changes'], n))
    for n in active:
        e = names[n]
        rng = e['numeric']
        out.append(f'{n}  [{e["type"]}, {e["shape"]}]  {e["changes"]} changes'
                   + (f', frames {e["first_change"]["frame"]}-{e["last_change"]["frame"]}'
                      if e['first_change'] else '')
                   + (f', range {rng["min"]:g}..{rng["max"]:g}' if rng else ''))
        if e.get('chain'):
            out.append(f'    chain: {e["chain"]}  ({e.get("group", "")})')
        out.append('    values: ' + ' '.join(e['values']) + (' ...' if len(e['values']) >= MAX_VALUES else ''))
        if e['states']:
            out.append('    states: ' + ', '.join(f'{s} x{c}' for s, c in e['states'].items()))
        if e['near_marks']:
            out.append('    after marks: ' + ' '.join(str(m) for m in e['near_marks']))
        for p in e['pokes']:
            out.append(f'    poke frame {p["frame"]}: {p["value"]} {p["note"]}')
        for kind in ('writers', 'executions'):
            for w in e[kind]:
                out.append(f'    {kind[:-1]} {w["eip"]} {w["eip_function"]}  from {w["caller"]} '
                           f'{w["caller_function"]}  hits {w["hits"]}, frames '
                           f'{w["first_frame"]}-{w["last_frame"]}')
    if result['marks']:
        out += ['', 'marks: ' + ', '.join(f'{m["mark"]} at frame {m["frame"]} ({m["state"]})'
                                         for m in result['marks'])]
    out += ['', 'constant:']
    out += [f'  {n}  [{names[n]["type"]}] = {names[n]["values"][0]}' for n in sorted(constant)]
    if show_all:
        out += ['', 'never readable:'] + [f'  {n}' for n in sorted(unreadable)]
    return '\n'.join(out) + '\n'


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('watchlog', type=Path)
    ap.add_argument('--watch', type=Path, help='the watch list the run used (chains and groups)')
    ap.add_argument('--root', type=Path, default=ROOT, help='tree whose bindings name functions')
    ap.add_argument('--json', type=Path)
    ap.add_argument('--all', action='store_true', help='also list names that never read a value')
    args = ap.parse_args(argv)
    result = report(parse(args.watchlog), load_functions(args.root), load_watch(args.watch))
    if args.json:
        args.json.write_text(json.dumps(result, indent=1) + '\n')
    sys.stdout.write(text(result, args.all))
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
