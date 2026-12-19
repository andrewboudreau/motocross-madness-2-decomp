#!/usr/bin/env python3
"""Search the source-level changes that give a near miss retail's frame slots (ROADMAP W7).

usage:
  PYTHONPATH=. python tools/frame_search.py [--va 0xVA ...] [--budget N] [--json] [--out DIR]

VC6 SP3 orders a function's frame symbols by use density, size and last use
(docs/compiler/FRAME_LAYOUT.md; the rule is tools/frame_layout.py's
predict_layout). frame_layout reports, for one function, the candidate's
locals with their reference counts and last uses, and the slot order retail
has for them. This tool runs the rule backwards: it searches the smallest
set of edits to the candidate's symbols that makes the rule give retail's
order, and so says what the source would have to change.

The edits, each of cost 1:
  count +1 / -1   one more or one fewer reference to a local (a reload, a
                  named temporary, a repeated expression; never below 1);
  last use        a local's last reference moved past the next local's
                  (statement order), which only matters between symbols of
                  equal density and size.
The search is breadth-first over the edit sets, smallest cost first, up to
--budget (default 4); it lists every minimal set it finds (at most 20).

Rows. Without --va the rows are the registry's (config/functions.json) whose
measured shape is frame-only or frame+reg. Each row's object is
work/layout/objects/<unit>.obj, the /Z7 compile of its canonical unit that
tools/layout_report.py keeps (run it first); the symbol and size come from the
row's measured fields.

Verdicts per row:
  model-gap   the rule does not reproduce the candidate's own slot order from
              its counts, even after a calibration of up to --budget edits, so
              no answer from it can be trusted for this row (register
              candidates, dead buffers or reused slots the model does not
              know). When a calibration does reproduce it (the disassembly's
              counts are only a proxy for VC6's use counts), the search starts
              from the calibrated counts and the report gives the calibration;
  in-order    the mapped locals already sit in retail's order: the
              difference is elsewhere (frame size, a dead buffer, an unmapped
              slot; see retail_gaps);
  found       the minimal edit sets that reproduce retail's order;
  none        no edit set within the budget.

The report goes to stdout and, with --out, to DIR/report.md and
DIR/report.json (default work/frame_search).
"""
from __future__ import annotations

import argparse
import json
import os
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
sys.path.insert(0, str(ROOT / 'tools'))

from frame_layout import (FrameSymbol, build_report, call_conventions, disassemble,  # noqa: E402
                          flatten, load_codeview, predict_layout, retail_pops)

FRAME_SHAPES = ('frame-only', 'frame+reg')
MAX_SOLUTIONS = 20


def _order(symbols: list[FrameSymbol], names: set[str]) -> list[str]:
    copies = [FrameSymbol(s.name, s.count, s.size, s.last_use, s.region) for s in symbols]
    return [n for n in flatten(predict_layout(copies)) if n in names]


def _apply(symbols: list[FrameSymbol], edits: tuple) -> list[FrameSymbol] | None:
    out = {s.name: FrameSymbol(s.name, s.count, s.size, s.last_use, s.region) for s in symbols}
    for kind, name, other in edits:
        s = out[name]
        if kind == '+':
            s.count += 1
        elif kind == '-':
            if s.count <= 1:
                return None
            s.count -= 1
        else:  # 'L': move name's last use past other's
            t = out[other]
            if s.last_use > t.last_use:
                return None
            s.last_use, t.last_use = t.last_use, s.last_use
    return list(out.values())


def _moves(symbols: list[FrameSymbol]) -> list[tuple]:
    moves = []
    for s in symbols:
        moves.append(('+', s.name, None))
        moves.append(('-', s.name, None))
    for s in symbols:
        for t in symbols:
            if s is not t and s.size == t.size and s.count * t.size == t.count * s.size and s.last_use < t.last_use:
                moves.append(('L', s.name, t.name))
    return moves


def _redundant(edits: tuple) -> bool:
    """A set that both adds and removes a use of the same local is never minimal."""
    plus = {n for k, n, _ in edits if k == '+'}
    minus = {n for k, n, _ in edits if k == '-'}
    return bool(plus & minus)


def search(symbols: list[FrameSymbol], target: list[str], budget: int = 4) -> tuple[int, list[tuple]] | None:
    """The minimal edit sets that make predict_layout give ``target``.

    Returns (cost, [edit sets]) or None when none is found within ``budget``.
    An edit is (kind, local, other): kind '+'/'-' changes local's count by
    one, 'L' swaps local's last use with other's (local's moves later). Edit
    sets are multisets: the same edit may repeat.
    """
    names = set(target)
    syms = [s for s in symbols if s.name in names]
    current = _order(syms, names)
    if current == target:
        return 0, [()]
    # Only the locals out of place (and their neighbours in either order) can take part:
    # an edit to a local whose rank is already retail's only moves it away.
    pos_c = {n: i for i, n in enumerate(current)}
    pos_t = {n: i for i, n in enumerate(target)}
    lo = min(i for i, (a, b) in enumerate(zip(current, target)) if a != b)
    hi = max(i for i, (a, b) in enumerate(zip(current, target)) if a != b)
    involved = {n for n in names if lo - 1 <= pos_c[n] <= hi + 1 or lo - 1 <= pos_t[n] <= hi + 1}
    moves = [m for m in _moves(syms) if m[1] in involved and (m[2] is None or m[2] in involved)]
    frontier: list[tuple] = [()]
    for cost in range(1, budget + 1):
        found: list[tuple] = []
        nxt: list[tuple] = []
        seen: set[tuple] = set()
        for base in frontier:
            start = moves.index(base[-1]) if base else 0
            for m in moves[start:]:   # non-decreasing move index: each multiset once
                edits = base + (m,)
                if _redundant(edits) or edits in seen:
                    continue
                seen.add(edits)
                trial = _apply(syms, edits)
                if trial is None:
                    continue
                if _order(trial, names) == target:
                    found.append(edits)
                    if len(found) >= MAX_SOLUTIONS:
                        return cost, found
                else:
                    nxt.append(edits)
        if found:
            return cost, found
        frontier = nxt
        if len(frontier) > 50000:
            return None
    return None


def describe(edits: tuple) -> str:
    if not edits:
        return '(none)'
    parts = []
    for kind, name, other in edits:
        if kind == '+':
            parts.append(f'+1 {name}')
        elif kind == '-':
            parts.append(f'-1 {name}')
        else:
            parts.append(f'{name} last used after {other}')
    return ', '.join(parts)


def symbols_from_report(rep: dict) -> list[FrameSymbol]:
    """frame_layout's own prediction input: counts from the disassembly, regions by shared offset."""
    rows = rep['locals']
    syms = [FrameSymbol(r['name'], max(r['refs'], 1), r['size'], r['last_use'], 0) for r in rows]
    by_off: dict[int, list[str]] = {}
    for r in rows:
        by_off.setdefault(r['offset'], []).append(r['name'])
    for off, grp in by_off.items():
        if len(grp) > 1:
            for s in syms:
                if s.name in grp:
                    s.region = off + 1
    return syms


def analyse(rep: dict, budget: int) -> dict:
    syms = symbols_from_report(rep)
    out = {
        'retail_order': rep['retail_order'],
        'candidate_order': rep['candidate_order'],
        'predicted_order': rep['predicted_order'],
        'retail_gaps': rep['retail_gaps'],
        'frame_size': {'candidate': rep['candidate']['frame_size'], 'retail': rep['retail']['frame_size']},
        'unmapped': [r['name'] for r in rep['locals'] if r.get('retail_offset') is None],
    }
    mapped = [n for n in rep['candidate_order'] if n in set(rep['retail_order'])]
    if mapped == rep['retail_order']:
        out['verdict'] = 'in-order'
        return out
    if rep['predicted_order'] != rep['candidate_order']:
        # Calibrate: the disassembly's reference counts are a proxy for VC6's own use
        # counts. The smallest correction that makes the rule give the candidate's
        # actual order stands in for the counts VC6 used; the search starts there.
        cal = search(syms, rep['candidate_order'], budget)
        if cal is None or not cal[1]:
            out['verdict'] = 'model-gap'
            return out
        out['calibration'] = {'cost': cal[0], 'edits': describe(cal[1][0])}
        syms = _apply([s for s in syms if s.name in set(rep['candidate_order'])], cal[1][0])
    res = search(syms, rep['retail_order'], budget)
    if res is None:
        out['verdict'] = 'none'
        out['budget'] = budget
        return out
    cost, sets = res
    out['verdict'] = 'found'
    out['cost'] = cost
    out['solutions'] = [describe(e) for e in sets]
    return out


def cv_name_for(symbol: str) -> str:
    m = re.match(r'\?(\w+)@(\w+)@', symbol)
    if m and not symbol.startswith('?' + m.group(1) + '@@'):
        return f'{m.group(2)}::{m.group(1)}'
    return re.sub(r'^\?|@@.*$', '', symbol)


def run_row(va: str, row: dict, exe: str, budget: int) -> dict:
    from mcm2tool.coff import CoffObject
    from mcm2tool.pe import PEImage
    m = row.get('measured') or {}
    unit = row.get('unit') or ''
    obj_path = ROOT / 'work' / 'layout' / 'objects' / (unit[:-4] + '.obj' if unit.endswith('.cpp') else unit)
    base = {'va': va, 'unit': unit, 'symbol': m.get('symbol'), 'score': m.get('score'),
            'shape': (m.get('shape') or {}).get('kind')}
    if not obj_path.exists():
        base['verdict'] = 'no-object'
        base['error'] = f'{obj_path.relative_to(ROOT)} missing: run tools/layout_report.py'
        return base
    obj = CoffObject(str(obj_path))
    sym = next((s for s in obj.symbols if s.name == m.get('symbol') and s.section_number > 0), None)
    if sym is None:
        base['verdict'] = 'no-object'
        base['error'] = 'symbol not in the /Z7 object'
        return base
    raw, _, _ = obj.symbol_extent(sym)
    try:
        proc, _types = load_codeview(obj, cv_name_for(sym.name))
    except SystemExit as e:
        base['verdict'] = 'no-object'
        base['error'] = str(e)
        return base
    pe = PEImage(exe)
    size = m.get('size') or len(raw)
    retail = disassemble(pe.bytes_at_va(int(va, 16), size), int(va, 16))
    cand = disassemble(raw)
    rep = build_report(cand, retail, proc, call_conventions(obj, sym, cand), retail_pops(pe, retail))
    base.update(analyse(rep, budget))
    return base


def load_rows(vas: list[str] | None) -> list[tuple[str, dict]]:
    data = json.loads((ROOT / 'config' / 'functions.json').read_text(encoding='utf-8'))
    rows = data.get('functions', data) if isinstance(data, dict) else data
    items = list(rows.items()) if isinstance(rows, dict) else [(r['va'], r) for r in rows]
    if vas:
        want = {'0x%08x' % int(v, 16) for v in vas}
        return [(va, r) for va, r in items if va in want]
    return [(va, r) for va, r in items
            if ((r.get('measured') or {}).get('shape') or {}).get('kind') in FRAME_SHAPES]


def markdown(results: list[dict]) -> str:
    lines = ['# Frame-slot inverse search', '',
             'tools/frame_search.py: the smallest edits to the candidate\'s frame symbols that make',
             'VC6\'s slot rule give retail\'s order (docs/compiler/FRAME_LAYOUT.md).', '',
             '| VA | Function | Shape | Verdict | Edits |', '|---|---|---|---|---|']
    for r in results:
        if r['verdict'] == 'found':
            edits = f"cost {r['cost']}: " + '; '.join(r['solutions'][:3])
            if r.get('calibration'):
                edits += f" (after calibration {r['calibration']['cost']}: {r['calibration']['edits']})"
        elif r['verdict'] == 'none':
            edits = f"none within {r.get('budget')}"
        elif r['verdict'] == 'in-order':
            edits = 'gaps ' + ', '.join(f'{o:#x}+{n}' for o, n in r['retail_gaps']) if r['retail_gaps'] else 'frame size ' + str(r['frame_size'])
        else:
            edits = r.get('error', '')
        sym = (r.get('symbol') or '').split('@@')[0].lstrip('?')
        lines.append(f"| {r['va']} | `{sym}` | {r.get('shape')} | {r['verdict']} | {edits} |")
    return '\n'.join(lines) + '\n'


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--va', action='append', help='a registry VA (repeatable); default: every frame-shaped row')
    ap.add_argument('--budget', type=int, default=4)
    ap.add_argument('--exe', default=os.environ.get('MCM2_EXE'))
    ap.add_argument('--json', action='store_true')
    ap.add_argument('--out', default=str(ROOT / 'work' / 'frame_search'))
    a = ap.parse_args()
    if not a.exe:
        raise SystemExit('set MCM2_EXE or pass --exe')
    results = [run_row(va, row, a.exe, a.budget) for va, row in load_rows(a.va)]
    md = markdown(results)
    out = Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    (out / 'report.md').write_text(md, encoding='utf-8')
    (out / 'report.json').write_text(json.dumps(results, indent=1, default=str), encoding='utf-8')
    print(json.dumps(results, indent=1, default=str) if a.json else md, end='')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
