#!/usr/bin/env python3
"""Map the sentinels' declaration-count windows, and solve header arrangements.

VC6 SP3 breaks some scheduling ties by how many declarations come before a
function (docs/compiler/OPERAND_ORDER.md), so a header edit moves every unit that
includes the header by a fixed number of typedef-equivalents, modulo 64: a
typedef, forward declaration, parameterless prototype or included file counts
one, a one-parameter prototype or a small inline body two. The sentinels of
config/sentinels.json are the functions near an edge of their window.

  map DIR [--out JSON]       compile each sentinel's unit from DIR/src/krusty2
                             with k = 0..63 typedefs prepended and record its
                             strict score at each k (default out:
                             work/decl_windows/<DIR name>.json)
  windows BASE.json          the shifts that change each sentinel
  shift BASE.json VAR.json   how far a variant tree moved each sentinel
  solve BASE.json VAR.json.. the subsets of variants whose summed shifts keep
                             every sentinel at its score

A variant is a copy of the tree with one edit (a header merge, an inline body,
an override); its map gives the edit's shift per sentinel, and shifts add up
across edits, so `solve` predicts which edits can land together. objproof
decides: a sentinel covers one function, not every object.

Needs VC6_ROOT and MCM2_EXE for `map`; the other commands only read maps.
"""
from __future__ import annotations

import argparse
import itertools
import json
import os
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
sys.path.insert(0, str(ROOT / 'tools'))

PERIOD = 64


def prefix(k: int) -> str:
    return ''.join(f'typedef int DeclWindowProbe{i};\n' for i in range(k))


def shift(base: list[int], variant: list[int]) -> int | None:
    """Typedef-equivalents the variant added ahead of the function (mod 64), or
    None when no single shift lines the two maps up (or several do)."""
    found = [s for s in range(PERIOD)
             if all(variant[k] == base[(k + s) % PERIOD] for k in range(PERIOD))]
    return found[0] if len(found) == 1 else None


def bad_shifts(scores: list[int]) -> list[int]:
    """The shifts (-31..32) at which the function's score differs from k = 0."""
    return [s if s <= PERIOD // 2 else s - PERIOD for s in range(PERIOD) if scores[s] != scores[0]]


def holds(base: dict[str, list[int]], total: dict[str, int]) -> bool:
    return all(base[n][total.get(n, 0) % PERIOD] == base[n][0] for n in base)


def solve(base: dict[str, list[int]], edits: dict[str, dict[str, int | None]]) -> list[tuple[str, ...]]:
    """Every subset of edits (largest first) whose summed shifts keep each function
    at its k = 0 score. An edit with an unknown shift for some function only
    joins subsets when that function's map does not depend on k."""
    flat = {n for n, v in base.items() if len(set(v)) == 1}
    usable = {e: d for e, d in edits.items() if all(d.get(n) is not None or n in flat for n in base)}
    out = []
    names = sorted(usable)
    for r in range(len(names), -1, -1):
        for subset in itertools.combinations(names, r):
            total = {n: sum(usable[e].get(n) or 0 for e in subset) for n in base}
            if holds(base, total):
                out.append(subset)
    return out


def load_map(path: str) -> dict[str, list[int]]:
    return json.loads(Path(path).read_text(encoding='utf-8'))


def edit_shifts(base: dict[str, list[int]], variant: dict[str, list[int]]) -> dict[str, int | None]:
    return {n: shift(base[n], variant[n]) for n in base if n in variant}


def map_tree(tree: Path, rows: list[dict], vc6_root: str, exe: str, jobs: int) -> dict[str, list[int]]:
    from tools import match_one
    from mcm2tool.pe import PEImage
    pe = PEImage(exe)
    work = ROOT / 'work' / 'decl_windows' / 'objects'
    work.mkdir(parents=True, exist_ok=True)
    out = {}
    for row in rows:
        src = tree / row['source']
        text = src.read_bytes().decode('latin-1')
        bindings = ROOT / Path(row['source']).with_suffix('.bindings.json')

        def one(k: int, src=src, text=text, row=row, bindings=bindings) -> tuple[int, int]:
            probe = src.with_name(f'{src.stem}__dw{k}{src.suffix}')
            obj = work / f'{tree.name}_{src.stem}_{k}.obj'
            probe.write_bytes((prefix(k) + text).encode('latin-1'))
            try:
                _, score, _, _ = match_one.score(probe, int(row['va'], 16), row['size'], row['symbol'],
                                                 str(bindings), vc6_root=vc6_root, pe=pe, obj=obj)
                return k, score['matching']
            except Exception:
                return k, -1
            finally:
                probe.unlink(missing_ok=True)
                obj.unlink(missing_ok=True)

        with ThreadPoolExecutor(jobs) as ex:
            got = dict(ex.map(one, range(PERIOD)))
        out[row['name']] = [got[k] for k in range(PERIOD)]
        print(f"{row['name']:<36} k0 {got[0]}, scores {sorted(set(got.values()))}", flush=True)
    return out


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0],
                                 formatter_class=argparse.RawDescriptionHelpFormatter, epilog=__doc__)
    sub = ap.add_subparsers(dest='cmd', required=True)
    m = sub.add_parser('map')
    m.add_argument('tree', nargs='?', default=str(ROOT))
    m.add_argument('--out')
    m.add_argument('--only', action='append', default=[])
    m.add_argument('--jobs', type=int, default=8)
    w = sub.add_parser('windows')
    w.add_argument('base')
    s = sub.add_parser('shift')
    s.add_argument('base')
    s.add_argument('variants', nargs='+')
    v = sub.add_parser('solve')
    v.add_argument('base')
    v.add_argument('variants', nargs='+')
    a = ap.parse_args(argv)

    if a.cmd == 'map':
        from sentinels import load_table
        rows = [r for r in load_table() if not a.only or any(o in r['name'] for o in a.only)]
        vc6_root, exe = os.environ.get('VC6_ROOT'), os.environ.get('MCM2_EXE')
        if not vc6_root or not exe:
            print('set VC6_ROOT and MCM2_EXE (docs/BUILDING.md)', file=sys.stderr)
            return 2
        tree = Path(a.tree).resolve()
        result = map_tree(tree, rows, vc6_root, exe, a.jobs)
        out = Path(a.out) if a.out else ROOT / 'work' / 'decl_windows' / f'{tree.name}.json'
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_text(json.dumps(result) + '\n', encoding='utf-8')
        print(f'wrote {out}')
        return 0
    base = load_map(a.base)
    if a.cmd == 'windows':
        for n, scores in base.items():
            print(f'{n:<36} changes at {bad_shifts(scores) or "no shift"}')
        return 0
    edits = {Path(p).stem: edit_shifts(base, load_map(p)) for p in a.variants}
    if a.cmd == 'shift':
        for e, d in edits.items():
            cells = []
            for n, x in d.items():
                label = '?' if x is None else f'{x if x <= PERIOD // 2 else x - PERIOD:+d}'
                cells.append(f'{n.split("::")[-1]}={label}')
            print(f'{e:<20} {" ".join(cells)}')
        return 0
    for subset in solve(base, edits):
        print(' '.join(subset) or '(none)')
    return 0


if __name__ == '__main__':
    sys.exit(main())
