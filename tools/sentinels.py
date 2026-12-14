#!/usr/bin/env python3
"""Compile and strictly compare the declaration-window sentinel functions.

Each sentinel's strict score moves when a header edit shifts one of VC6's
declaration-count or layout tie-breaks (docs/HANDOFF.md, Hazards), so a moved
score flags an edit that is not codegen-neutral somewhere it was not looked at.
The table (source, VA, retail size, symbol, expected strict score and the
window it guards) is config/sentinels.json. Each source is compiled and scored
exactly as tools/match_one.py does.

usage: PYTHONPATH=. python tools/sentinels.py [--json] [--only NAME]

Needs VC6_ROOT and MCM2_EXE. Exit 0 when every sentinel reports its expected
strict score; 1 when any moved (better or worse) or failed to compile or bind;
2 when the private inputs or the table are missing or malformed.
"""
from __future__ import annotations

import argparse
import json
import os
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
sys.path.insert(0, str(ROOT / 'tools'))

CONFIG = ROOT / 'config/sentinels.json'
FIELDS = {'name': str, 'source': str, 'va': str, 'size': int, 'symbol': str, 'expected': list}


class TableError(ValueError):
    pass


def load_table(path: Path = CONFIG) -> list[dict]:
    """The sentinel rows, validated."""
    try:
        rows = json.loads(path.read_text(encoding='utf-8'))['sentinels']
    except (OSError, ValueError, KeyError) as exc:
        raise TableError(f'{path}: {exc}') from None
    names = set()
    for row in rows:
        for field, kind in FIELDS.items():
            if not isinstance(row.get(field), kind):
                raise TableError(f'{row.get("name", row)}: {field} must be a {kind.__name__}')
        try:
            int(row['va'], 16)
        except ValueError:
            raise TableError(f'{row["name"]}: va {row["va"]!r} is not hex') from None
        expected = row['expected']
        if (len(expected) != 2 or not all(isinstance(v, int) for v in expected)
                or not 0 <= expected[0] <= expected[1]):
            raise TableError(f'{row["name"]}: expected must be [matching, compared]')
        if row['name'] in names:
            raise TableError(f'{row["name"]}: listed twice')
        names.add(row['name'])
    return rows


def measure(row: dict, *, vc6_root: str, pe, workdir: Path) -> dict:
    """Compile the row's source and score its function; the result row for the report."""
    from tools import match_one
    out = {key: row[key] for key in ('name', 'source', 'va', 'size', 'symbol', 'expected')}
    obj = workdir / (row['name'].replace(':', '_') + '.obj')
    try:
        _, score, _, _ = match_one.score(ROOT / row['source'], int(row['va'], 16), row['size'],
                                         row['symbol'], vc6_root=vc6_root, pe=pe, obj=obj)
    except match_one.CompileError as exc:
        return dict(out, status='error', error=f'compile: {exc}')
    except Exception as exc:   # symbol missing, unreadable bindings, ...
        return dict(out, status='error', error=f'{type(exc).__name__}: {exc}')
    out.update(mode=score.get('mode'), actual=[score['matching'], score['compared']],
               exact=bool(score.get('exact')))
    if score.get('strict_error'):
        out.update(status='error', error='strict: ' + score['strict_error'])
    elif out['actual'] == row['expected'] and out['mode'] == 'strict':
        out['status'] = 'unchanged'
    else:
        out['status'] = 'changed'
    return out


def run(rows: list[dict], measure_row) -> list[dict]:
    """measure_row(row) for every row, in table order (all seven take a few seconds)."""
    return [measure_row(row) for row in rows]


def render(results: list[dict]) -> str:
    lines = []
    for r in results:
        expected = '%d/%d' % tuple(r['expected'])
        if r['status'] == 'error':
            lines.append(f"ERROR      {r['name']:<36} {r['va']}  {r['error']}")
            continue
        actual = '%d/%d' % tuple(r['actual'])
        if r['status'] == 'unchanged':
            lines.append(f"unchanged  {r['name']:<36} {r['va']}  {actual}")
        else:
            lines.append(f"CHANGED    {r['name']:<36} {r['va']}  {actual} {r.get('mode')}"
                         f" (expected {expected})")
    moved = sum(r['status'] != 'unchanged' for r in results)
    lines.append(f'{len(results)} sentinels, {moved} changed or failed')
    return '\n'.join(lines)


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0],
                                 formatter_class=argparse.RawDescriptionHelpFormatter, epilog=__doc__)
    ap.add_argument('--json', action='store_true', help='machine-readable report')
    ap.add_argument('--only', action='append', default=[], metavar='NAME',
                    help='only the sentinels whose name contains NAME (repeatable)')
    ap.add_argument('--table', type=Path, default=CONFIG)
    args = ap.parse_args(argv)
    try:
        rows = load_table(args.table)
    except TableError as exc:
        print(exc, file=sys.stderr)
        return 2
    if args.only:
        rows = [r for r in rows if any(o in r['name'] for o in args.only)]
        if not rows:
            print('no sentinel matches ' + ', '.join(args.only), file=sys.stderr)
            return 2
    vc6_root, exe = os.environ.get('VC6_ROOT'), os.environ.get('MCM2_EXE')
    if not vc6_root or not exe:
        print('set VC6_ROOT and MCM2_EXE (docs/TOOLCHAIN.md)', file=sys.stderr)
        return 2
    from mcm2tool.pe import PEImage
    pe = PEImage(exe)
    with tempfile.TemporaryDirectory(prefix='mcm2-sentinels-') as tmp:
        results = run(rows, lambda row: measure(row, vc6_root=vc6_root, pe=pe, workdir=Path(tmp)))
    if args.json:
        print(json.dumps({'sentinels': results,
                          'changed': sum(r['status'] != 'unchanged' for r in results)}, indent=2))
    else:
        print(render(results))
    return 0 if all(r['status'] == 'unchanged' for r in results) else 1


if __name__ == '__main__':
    sys.exit(main())
