#!/usr/bin/env python3
"""Predict where VC6 SP3 places an object's .bss data from the symbol names.

The rule is measured in docs/compiler/DATA_ORDER.md. In short: data without an
initialiser, and data with a dynamic initialiser (a constructor call, a call
in the initialiser), go to .bss in the order of a walk over the compiler's
global symbol table. The walk takes the 1024 buckets in ascending order, and
within one bucket the symbol declared last comes first. The bucket is the
front end's identifier hash folded to 16 bits:

    h = 0; for each byte c: h = (h << 2) + (h >> 4) + c   (32-bit, unsigned)
    bucket = ((h >> 16) ^ (h & 0xffff)) & 0x3ff

The hashed text is the identifier for a variable at file or namespace scope
(static or not, C or C++), and the decorated name for a class's static data
member and for a function's local static (its `$S` guard too). A namespace's
variables are emitted together where the namespace's own name falls in the
walk, in the order of the namespace's 256-bucket table. Data with a constant
initialiser that is all zero (`= 0`, `= NULL`, `= {0}`) comes after the walk,
in definition order; other initialised data goes to .data in definition order.

usage:
  python tools/data_order.py OBJ...
      check each .bss section of the objects against the prediction
  python tools/data_order.py --names ID...
      the bucket of each identifier, and their order if declared in that order
  python tools/data_order.py --retail REPORT.json [--object NAME.obj ...] [--rename OLD=NEW ...]
      retail's order of each object's bound .bss symbols (a linked_data_accuracy
      report) against the order the current names give; --rename tries
      another identifier for a symbol (evidence only, never a naming lever)

Exit 0 when every checked section matches (OBJ mode), 1 otherwise.
"""
from __future__ import annotations

import argparse
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))

GLOBAL_BUCKETS = 1024
NAMESPACE_BUCKETS = 256
IMAGE_SCN_LNK_COMDAT = 0x1000

# ?name@scope1@scope2@@<code>...: code 0-2 a class's static member, 3 a variable
DECORATED = re.compile(r'\?([^@?]+)@((?:[^@?]+@)*)@([0-9])')


def identifier_hash(text: str) -> int:
    """The front end's identifier hash (C1XX.DLL and C1.DLL lexers), 32 bits."""
    h = 0
    for c in text.encode('latin-1'):
        h = ((h << 2) + (h >> 4) + c) & 0xffffffff
    return h


def folded_hash(text: str) -> int:
    """The 16-bit hash the identifier record keeps: high half XOR low half."""
    h = identifier_hash(text)
    return (h >> 16) ^ (h & 0xffff)


def bucket(text: str, buckets: int = GLOBAL_BUCKETS) -> int:
    return folded_hash(text) % buckets


def walk_path(symbol: str) -> list[tuple[str, int]]:
    """The (hashed text, table size) steps that place a COFF data symbol in the walk.

    One step for a symbol of the global table; a namespace member adds its
    namespaces' steps first (outermost in the global table).
    """
    if symbol.startswith('_?'):                   # a local static or its guard (internal)
        return [(symbol[1:], GLOBAL_BUCKETS)]
    if symbol.startswith('?'):
        m = DECORATED.match(symbol)
        if m:
            ident, scope, code = m.groups()
            scopes = [s for s in scope.split('@') if s][::-1]
            if not scopes:
                return [(ident, GLOBAL_BUCKETS)]  # a global variable: its identifier
            if code in '012':
                return [(symbol, GLOBAL_BUCKETS)]  # a class's static member: decorated
            if code == '3':
                steps = [(s, GLOBAL_BUCKETS if i == 0 else NAMESPACE_BUCKETS) for i, s in enumerate(scopes)]
                return steps + [(ident, NAMESPACE_BUCKETS)]
        return [(symbol, GLOBAL_BUCKETS)]         # local statics and the rest: decorated
    if symbol.startswith('_'):
        return [(symbol[1:], GLOBAL_BUCKETS)]     # C linkage or a file static: identifier
    return [(symbol, GLOBAL_BUCKETS)]


def walk_key(symbol: str) -> tuple[int, ...]:
    return tuple(bucket(text, size) for text, size in walk_path(symbol))


def predict(symbols: list[str], zero_initialised: list[str] = ()) -> list[str]:
    """The .bss order of `symbols`, given in declaration order.

    Within one bucket the later declaration comes first. `zero_initialised`
    (in definition order) follow the walk. A namespace's block takes the
    declaration index of its first member (its first opening comes before it).
    """
    zero = list(zero_initialised)
    walked = [s for s in symbols if s not in zero]
    first = {}
    for i, s in enumerate(walked):
        path = walk_path(s)
        for depth in range(len(path)):
            first.setdefault(tuple(path[:depth + 1]), i)

    def key(item):
        i, s = item
        path = walk_path(s)
        return tuple((bucket(t, n), -first[tuple(path[:d + 1])] if d < len(path) - 1 else -i)
                     for d, (t, n) in enumerate(path))
    return [s for _, s in sorted(enumerate(walked), key=key)] + zero


def bss_sections(path: Path) -> list[list[tuple[int, str]]]:
    """Each non-COMDAT .bss section's (offset, symbol) pairs, by offset."""
    from mcm2tool.coff import CoffObject
    obj = CoffObject(path)
    out = []
    for sec in obj.sections:
        if sec.name != '.bss' or sec.characteristics & IMAGE_SCN_LNK_COMDAT:
            continue
        syms = sorted((s.value, s.name) for s in obj.symbols
                      if s.section_number == sec.index and s.storage_class in (2, 3)
                      and not s.name.startswith('.') and not s.name.startswith('??_C@'))
        if syms:
            out.append(syms)
    return out


def inversions(keys: list) -> list[tuple[int, int]]:
    return [(i, j) for i in range(len(keys)) for j in range(i + 1, len(keys)) if keys[i] > keys[j]]


def zero_tail(keys: list) -> int:
    """Where the walk-ordered prefix ends: the rest could be a zero-initialised tail."""
    k = 1
    while k < len(keys) and keys[k - 1] <= keys[k]:
        k += 1
    return k


def check_object(path: Path) -> list[dict]:
    rows = []
    for syms in bss_sections(path):
        names = [n for _, n in syms]
        keys = [walk_key(n) for n in names]
        ties = sum(1 for a, b in zip(sorted(keys), sorted(keys)[1:]) if a == b)
        ok = not inversions(keys)
        rows.append({'object': path.name, 'symbols': names, 'keys': keys, 'ok': ok, 'ties': ties,
                     'tail_from': None if ok else zero_tail(keys)})
    return rows


def rename_symbol(symbol: str, old: str, new: str) -> str:
    """The symbol with identifier `old` spelled `new` (file static, global or member)."""
    if symbol == '_' + old:
        return '_' + new
    if symbol.startswith('?' + old + '@'):
        return '?' + new + symbol[len(old) + 1:]
    if symbol.startswith('_?' + old + '@'):
        return '_?' + new + symbol[len(old) + 2:]
    return symbol


def retail_orders(report: Path, objects: list[str] = ()) -> dict[str, list[dict]]:
    """Per object, its bound .bss rows by retail VA (string-literal COMDATs left out)."""
    rows = json.loads(report.read_text())['rows']
    out: dict[str, list[dict]] = {}
    for row in rows:
        if row['section'] != '.bss' or not row.get('retail_va') or row['symbol'].startswith('??_C@'):
            continue
        if objects and row['object'] not in objects:
            continue
        out.setdefault(row['object'], []).append(row)
    for name in out:
        out[name].sort(key=lambda r: int(r['retail_va'], 16))
    return out


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('objects', nargs='*', type=Path)
    ap.add_argument('--names', nargs='+', help='identifiers, in declaration order')
    ap.add_argument('--retail', type=Path, help='linked_data_accuracy report.json')
    ap.add_argument('--object', action='append', default=[], help='limit --retail to this object')
    ap.add_argument('--rename', action='append', default=[], metavar='OLD=NEW')
    ap.add_argument('-v', '--verbose', action='store_true')
    args = ap.parse_args(argv)

    if args.names:
        for n in args.names:
            print('%-40s hash 0x%08x  folded 0x%04x  bucket %4d' % (n, identifier_hash(n), folded_hash(n), bucket(n)))
        print('order:', ' '.join(predict(args.names)))
        return 0

    if args.retail:
        renames = [r.split('=', 1) for r in args.rename]
        for obj, rows in retail_orders(args.retail, args.object).items():
            if len(rows) < 2:
                continue
            syms = [r['symbol'] for r in rows]
            for old, new in renames:
                syms = [rename_symbol(s, old, new) for s in syms]
            keys = [walk_key(s) for s in syms]
            inv = inversions(keys)
            print('%s: %d symbols, %d inverted pairs%s' % (obj, len(syms), len(inv), '' if inv else ' (retail order)'))
            if inv or args.verbose:
                for i, (r, s, k) in enumerate(zip(rows, syms, keys)):
                    bad = sorted({b if a == i else a for a, b in inv if i in (a, b)})
                    print('  %2d %s %-56s %-10s%s' % (i, r['retail_va'], s, k,
                                                      ' out of order with ' + ', '.join(str(b) for b in bad) if bad else ''))
        return 0

    if not args.objects:
        ap.error('give objects, --names or --retail')
    checked = matched = 0
    for path in args.objects:
        for row in check_object(path):
            if len(row['symbols']) < 2:
                continue
            checked += 1
            matched += row['ok']
            if not row['ok'] or args.verbose:
                print('%s: %s (%d symbols, %d same-bucket pairs)' % (row['object'], 'walk order' if row['ok'] else 'NOT walk order',
                                                                      len(row['symbols']), row['ties']))
                for i, (s, k) in enumerate(zip(row['symbols'], row['keys'])):
                    tail = row['tail_from'] is not None and i >= row['tail_from']
                    print('  %-60s %s%s' % (s, k, '  (zero-initialised tail?)' if tail else ''))
    print('%d of %d .bss sections with two or more symbols in walk order' % (matched, checked))
    return 0 if matched == checked else 1


if __name__ == '__main__':
    sys.exit(main())
