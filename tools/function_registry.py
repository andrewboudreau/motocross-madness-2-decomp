#!/usr/bin/env python3
"""Check, update, import and page the function registry, config/functions.json.

usage:
  PYTHONPATH=. python tools/function_registry.py --check
  PYTHONPATH=. python tools/function_registry.py --check-census REPORT
  PYTHONPATH=. python tools/function_registry.py --update REPORT [--dry-run]
  PYTHONPATH=. python tools/function_registry.py --import-legacy [--dry-run]
  PYTHONPATH=. python tools/function_registry.py --fill-r [--dry-run]
  PYTHONPATH=. python tools/function_registry.py --page

REPORT is the report.json of a strict linked census: tools/linked_accuracy.py --strict, which
writes census.json beside it (the build and source revision it scored, and its settings).

The registry has a row per retail VA (`0x%08x`) that a person decides about or the census
measures (docs/TOOLCHAIN.md, "Function registry"). A row's fields are of two kinds, kept apart so
that --update never writes a hand field, --import-legacy never a measured one, and --fill-r only
an R diagnosis and reason that are null:

  hand      unit        the source unit that links the body, a repository path (src/krusty2/X.cpp)
            diagnosis   "R" (registers, frame slots, scheduling or spills only), "S" (a named
                        structural reason) or null, not yet diagnosed (docs/ROADMAP.md, "Accepted
                        near miss")
            reason      one line saying why the row is R or S; null until it is. An R reason quotes
                        the measured shape's clause (R_CLAUSES), such as "registers only: 6 of 121
                        instructions differ, none once registers are masked"
            doc         the search record, DOC.md#anchor under docs/: the unit doc entry the
                        `//! nonmatching` tag at the definition links
            note        a line on what differs (the first notes came from the near-miss index,
                        deleted 2026-12-07); kept until a diagnosis replaces it
            extent      {"end": "0x...", "docs": ["DOC.md#anchor", ...]}: the retail range
                        [VA, end) that docs quote, the extent of the unit or function starting at VA
  measured  measured    {"symbol", "object", "score", "size", "first_divergence", "shape"}, copied
                        from the census row: the linked symbol and object, the strict score
                        (instruction similarity with registers and frame offsets kept), the retail
                        size in bytes, where the census's alignment first differs ({"offset",
                        "retail", "built"}: the retail byte offset and the two instructions,
                        normalised), and the shape of the difference ({"kind", "insns", "diffs",
                        "calls", "misreads"}, tools/rank_near_misses.py's shape: identical,
                        frame-only, reg-only, frame+reg, scheduling or spill, the R shapes, or
                        structural; the built and retail instruction counts; the differing
                        instructions as is, with frame offsets, registers or both masked; whether
                        the calls are retail's in retail's order; for a body whose blocks are
                        retail's once masked, spills aside, the operands that read other values
                        than retail's, null otherwise)

A row with "measured" is a nonexact linked body, and every hand field but extent belongs to such
a row. A row without it records a quoted extent only, and may start at a VA no binding names (a
unit's first byte, a gap). The file also holds "census" (the label and minimum body size of the
census the measured fields come from) and "lanes" (unit -> the lane, render, shell, rider or body,
that tools/rank_near_misses.py and tools/reference_diff.py group and filter rows by).

  --check          No private inputs; tools/static_check.py runs it. The file is well formed; the VA
                   of every measured row is bound in a src/ or samples/ *.bindings.json or by a
                   targets.json candidate_symbol_contains (it names those rows); every unit
                   (rows and lanes) is a .cpp or .c file that exists; every doc and extent citation
                   names a tracked Markdown file under docs/ and, after #, one of its headings
                   (tools/doc_lint.py's anchors); a diagnosis has a reason and a reason a
                   diagnosis; every R row's measured shape is an R shape and its reason quotes the
                   shape's clause, and no S row's shape is an R shape; and docs/NONEXACT.md is the
                   page --page writes. It names the undiagnosed rows --fill-r would diagnose.
  --check-census   Every nonexact row of the census (a score below 1.0, or a first divergence
                   that the score's rounding hides) has a measured row; every measured row equals
                   its census row; a row whose body the census finds exact, or does not list, is
                   named for removal; a unit whose object is not the census row's object is
                   named; and so is a changed row whose diagnosis the census's measurement
                   contradicts (as --check would). Exits 1 on any finding (tools/prepush.py runs
                   it).
  --update         Writes the census into the measured fields: refreshes changed rows, adds a row
                   (hand fields null) for each new nonexact body, and drops the rows whose body is
                   exact now, printing each; a dropped row that holds an extent keeps its extent
                   and unit. Rows the census does not list are kept and reported, and so is every
                   diagnosis the new measurement contradicts (an R row that measures structural
                   now or whose counts moved, an S row that measures an R shape).
  --fill-r         The only mode that writes a diagnosis: each measured row whose shape is an R
                   shape and whose diagnosis and reason are null (or diagnosis R, reason null)
                   becomes R with the shape's clause as its reason, printed per row. S rows and
                   set reasons are never written.
  --import-legacy  Fills hand fields that are null, never one that is set, from the legacy
                   sources: the `//! nonmatching [-> DOC.md#anchor]` tags in src/ (doc; a tag is
                   placed through the definition after it and its unit's bindings, or the census
                   symbol of a body the unit links, and must sit in the unit that links the
                   body); the census objects (unit); docs/NEAR_MISS_INDEX.md, deleted 2026-12-07,
                   where a checkout still has it (note, and doc from a link in it when no tag gave
                   one; the TU's old folder gives the unit's lane);
                   and the "Extent: `a..b`" statements of docs/*.md but REBUILD_GAPS.md (extent,
                   cited by the heading the statement sits under). Function rows come from the
                   census, so run --update first; the import adds extent rows only. It prints what
                   it filled, what it could not place and why, and every set field whose source
                   now says something else. A second run changes nothing unless a source gained
                   something.
  --page           Writes docs/NONEXACT.md from the registry alone.

--update, --import-legacy and --fill-r also rewrite docs/NONEXACT.md when they change the
registry; --dry-run prints their changes and writes nothing. Exit 0 when the mode passed, 1 when
--check or --check-census found something, 2 for unusable input or a registry the change would
leave malformed.
"""
from __future__ import annotations

import argparse
import json
import posixpath
import re
import sys
from collections import Counter, defaultdict
from dataclasses import dataclass, field
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

from tools.rank_near_misses import R_KINDS, SHAPE_KINDS  # noqa: E402

REGISTRY = Path('config/functions.json')
PAGE = Path('docs/NONEXACT.md')
INDEX = Path('docs/NEAR_MISS_INDEX.md')
ROW_HAND = ('unit', 'diagnosis', 'reason', 'doc', 'note')     # written on every measured row
HAND_FIELDS = ROW_HAND + ('extent',)
NONEXACT_FIELDS = ('diagnosis', 'reason', 'doc', 'note')       # only on a measured row
MEASURED_FIELDS = ('symbol', 'object', 'score', 'size', 'first_divergence', 'shape')
DIVERGENCE_FIELDS = ('offset', 'retail', 'built')
SHAPE_FIELDS = ('kind', 'insns', 'diffs', 'calls', 'misreads')
DIAGNOSES = ('R', 'S')
# The measured clause an R reason quotes, per shape kind: {n} differing instructions (as is, or with
# registers and frame offsets masked for scheduling and spills) of the {m} retail instructions.
R_CLAUSES = {
    'identical': 'alignment filler only: the {m} instructions are retail\'s once trailing filler is left out',
    'frame-only': 'frame slots only: {n} of {m} instructions differ, none once frame offsets are masked',
    'reg-only': 'registers only: {n} of {m} instructions differ, none once registers are masked',
    'frame+reg': 'registers and frame slots only: {n} of {m} instructions differ, none once both are masked',
    'scheduling': ('scheduling only: {n} of {m} instructions differ with registers and frame offsets masked, '
                   'each basic block holding the same instructions in another order'),
    'spill': ('spills only: {n} of {m} instructions differ with registers and frame offsets masked, each basic '
              'block holding retail\'s instructions, in its order or another, but for the moves, saves and '
              'reload jumps of another register allocation'),
}
MASKED_COUNT = ('scheduling', 'spill')      # kinds whose clause counts with both masks
LANES = ('render', 'shell', 'rider', 'body')
TOP_FIELDS = ('about', 'census', 'lanes', 'functions')
UNIT_SUFFIXES = ('.cpp', '.c')
VA_KEY = re.compile(r'^0x[0-9a-f]{8}$')
CITATION = re.compile(r'^(?P<path>[^#\s]+\.md)(?:#(?P<anchor>[^#\s]+))?$')
FIX = 'PYTHONPATH=. python tools/function_registry.py --update {report}'
ABOUT = ('The function registry: a row per retail VA, hand fields a person decides (unit, diagnosis, '
         'reason, doc, note, extent) and the census measures (measured). tools/function_registry.py '
         'checks, updates and imports it and writes docs/NONEXACT.md; docs/TOOLCHAIN.md, '
         '"Function registry", has the rules.')


class RegistryError(ValueError):
    """An unusable registry or census report."""


def va_key(va: int) -> str:
    return f'0x{va:08x}'


def rel(path: Path, root: Path) -> str:
    try:
        return path.resolve().relative_to(root.resolve()).as_posix()
    except ValueError:
        return path.as_posix()


def short(value) -> str:
    return json.dumps(value, ensure_ascii=False)


# ---------------------------------------------------------------- the file

def new_registry() -> dict:
    return {'about': ABOUT, 'census': None, 'lanes': {}, 'functions': {}}


def read(path: Path) -> dict:
    """The registry at `path` as JSON, without validation (RegistryError when it is not JSON)."""
    try:
        data = json.loads(path.read_text(encoding='utf-8'))
    except OSError as exc:
        raise RegistryError(f'{path}: {exc.strerror or exc}') from None
    except ValueError as exc:
        raise RegistryError(f'{path}: not JSON: {exc}') from None
    if not isinstance(data, dict):
        raise RegistryError(f'{path}: the registry is a JSON object')
    return data


def load(root: Path = ROOT, path: Path | None = None, upgrade: bool = False) -> dict:
    """The validated registry (RegistryError naming the first problems otherwise). With `upgrade`
    (--update), measured rows written before the census measured shapes, or before it counted
    misreads, get a null shape, which the update then replaces."""
    path = path or root / REGISTRY
    data = read(path)
    if upgrade:
        for row in (data.get('functions') or {}).values():
            if isinstance(row, dict) and isinstance(row.get('measured'), dict):
                shape = row['measured'].setdefault('shape', None)
                if isinstance(shape, dict) and set(shape) < set(SHAPE_FIELDS):
                    row['measured']['shape'] = None
    problems = schema_problems(data)
    if problems:
        raise RegistryError(f'{path}: ' + '; '.join(problems[:3])
                            + (f' (and {len(problems) - 3} more)' if len(problems) > 3 else ''))
    return data


def schema_problems(data: dict) -> list[str]:
    """What makes `data` not a registry, one line per problem."""
    out = []
    unknown = sorted(set(data) - set(TOP_FIELDS))
    if unknown:
        out.append(f'unknown top-level fields {unknown}')
    if not isinstance(data.get('about', ''), str):
        out.append('"about" is a text')
    census = data.get('census')
    if census is not None and not (isinstance(census, dict) and isinstance(census.get('label'), str)
                                   and isinstance(census.get('min_size'), int)
                                   and set(census) == {'label', 'min_size'}):
        out.append('"census" is null or {"label": text, "min_size": integer}')
    lanes = data.get('lanes', {})
    if not isinstance(lanes, dict):
        out.append('"lanes" is an object of unit -> lane')
    else:
        for unit, lane in lanes.items():
            if lane not in LANES:
                out.append(f'lanes: {unit}: {short(lane)} is not one of {", ".join(LANES)}')
            if not unit.endswith(UNIT_SUFFIXES):
                out.append(f'lanes: {unit} is not a .cpp or .c unit')
    functions = data.get('functions')
    if not isinstance(functions, dict):
        out.append('"functions" is an object of VA -> row')
        return out
    for key, row in functions.items():
        out += [f'{key}: {p}' for p in row_problems(key, row)]
    if census is None and any(isinstance(r, dict) and 'measured' in r for r in functions.values()):
        out.append('measured rows but no "census" naming where they come from')
    return out


def row_problems(key: str, row) -> list[str]:
    if not VA_KEY.match(key):
        return ['a key is a VA spelled 0x%08x (eight lower-case hex digits)']
    if not isinstance(row, dict):
        return ['a row is an object']
    out = []
    unknown = sorted(set(row) - set(HAND_FIELDS) - {'measured'})
    if unknown:
        out.append(f'unknown fields {unknown}')
    unit = row.get('unit')
    if unit is not None and not (isinstance(unit, str) and unit.endswith(UNIT_SUFFIXES)):
        out.append(f'unit {short(unit)} is not a .cpp or .c path')
    if row.get('diagnosis') not in (None,) + DIAGNOSES:
        out.append(f'diagnosis {short(row.get("diagnosis"))} is not "R", "S" or null')
    for name in ('reason', 'note'):
        value = row.get(name)
        if value is not None and (not isinstance(value, str) or not value.strip()):
            out.append(f'{name} is a non-empty text or null')
    reason = row.get('reason')
    if isinstance(reason, str) and '\n' in reason:
        out.append('reason is one line')
    doc = row.get('doc')
    if doc is not None and not (isinstance(doc, str) and CITATION.match(doc)):
        out.append(f'doc {short(doc)} is not DOC.md or DOC.md#anchor')
    extent = row.get('extent')
    if extent is not None:
        out += extent_problems(key, extent)
    if 'measured' in row:
        out += measured_problems(row['measured'])
    else:
        if extent is None:
            out.append('a row without measured fields records an extent')
        stray = [name for name in NONEXACT_FIELDS if row.get(name) is not None]
        if stray:
            out.append(f'{", ".join(stray)} belong to a nonexact (measured) row')
    return out


def extent_problems(key: str, extent) -> list[str]:
    if not isinstance(extent, dict) or set(extent) != {'end', 'docs'}:
        return ['extent is {"end": "0x...", "docs": ["DOC.md#anchor", ...]}']
    out = []
    end = extent['end']
    if not (isinstance(end, str) and VA_KEY.match(end)):
        out.append('extent end is a VA spelled 0x%08x')
    elif int(end, 16) <= int(key, 16):
        out.append('extent end is not above the row VA')
    docs = extent['docs']
    if not (isinstance(docs, list) and docs and all(isinstance(d, str) and CITATION.match(d) for d in docs)):
        out.append('extent docs is a non-empty list of DOC.md#anchor citations')
    return out


def measured_problems(measured) -> list[str]:
    if not isinstance(measured, dict) or set(measured) != set(MEASURED_FIELDS):
        return [f'measured holds exactly {", ".join(MEASURED_FIELDS)}']
    out = []
    for name in ('symbol', 'object'):
        if not isinstance(measured[name], str) or not measured[name]:
            out.append(f'measured {name} is a text')
    score = measured['score']
    if not isinstance(score, (int, float)) or isinstance(score, bool) or not 0 <= score <= 1:
        out.append('measured score is a number from 0 to 1')
    elif score == 1 and measured['first_divergence'] is None:
        out.append('measured score 1 without a first divergence is an exact body, not a registry row')
    if not isinstance(measured['size'], int) or isinstance(measured['size'], bool) or measured['size'] <= 0:
        out.append('measured size is a positive integer')
    first = measured['first_divergence']
    if first is not None:
        if not isinstance(first, dict) or set(first) != set(DIVERGENCE_FIELDS):
            out.append(f'measured first_divergence holds {", ".join(DIVERGENCE_FIELDS)}')
        elif not isinstance(first['offset'], int) or first['offset'] < 0 or not all(
                v is None or isinstance(v, str) for v in (first['retail'], first['built'])):
            out.append('measured first_divergence is a byte offset and two instruction texts or nulls')
    # null: not measured yet (a census before shapes); --check fails on it until --update
    return out + (shape_problems(measured['shape']) if measured['shape'] is not None else [])


def counts(value, n: int) -> bool:
    return isinstance(value, list) and len(value) == n and all(
        isinstance(v, int) and not isinstance(v, bool) and v >= 0 for v in value)


def shape_problems(shape) -> list[str]:
    if not isinstance(shape, dict) or set(shape) != set(SHAPE_FIELDS):
        return [f'measured shape holds {", ".join(SHAPE_FIELDS)}']
    out = []
    if shape['kind'] not in SHAPE_KINDS:
        out.append(f'measured shape kind {short(shape["kind"])} is not one of {", ".join(SHAPE_KINDS)}')
    if not counts(shape['insns'], 2):
        out.append('measured shape insns is [built, retail] instruction counts')
    if not counts(shape['diffs'], 4):
        out.append('measured shape diffs is four counts: as is, frame masked, registers masked, both')
    if not isinstance(shape['calls'], bool):
        out.append('measured shape calls is true or false')
    misreads = shape['misreads']
    if misreads is not None and not counts([misreads], 1):
        out.append('measured shape misreads is a count, or null where the blocks differ')
    elif shape['kind'] in R_KINDS and misreads != 0:
        out.append(f'measured shape kind {shape["kind"]} with misreads {short(misreads)}: an R shape reads the '
                   'values retail reads (misreads 0); rerun tools/linked_accuracy.py --strict and --update')
    return out


def canonical_measured(measured: dict) -> dict:
    out = {name: measured.get(name) for name in MEASURED_FIELDS}
    first = out['first_divergence']
    if isinstance(first, dict):
        out['first_divergence'] = {name: first.get(name) for name in DIVERGENCE_FIELDS}
    if isinstance(out['shape'], dict):
        out['shape'] = {name: out['shape'].get(name) for name in SHAPE_FIELDS}
    return out


def r_clause(shape: dict | None) -> str | None:
    """The measured clause an R reason quotes for `shape`; None when the shape is not R."""
    if not shape or shape.get('kind') not in R_KINDS:
        return None
    n = shape['diffs'][3] if shape['kind'] in MASKED_COUNT else shape['diffs'][0]
    return R_CLAUSES[shape['kind']].format(n=n, m=shape['insns'][1])


def row_items(row: dict) -> list[tuple[str, object]]:
    """The fields to write for a row: a measured row shows every hand field, null when unset."""
    if 'measured' in row:
        items = [(name, row.get(name)) for name in ROW_HAND]
        if row.get('extent') is not None:
            items.append(('extent', row['extent']))
        items.append(('measured', canonical_measured(row['measured'])))
        return items
    return [(name, row[name]) for name in HAND_FIELDS if row.get(name) is not None]


def dumps(data: dict) -> str:
    """Stable text: lanes and rows sorted, one line per field, values compact."""
    lines = ['{', f'  "about": {short(data.get("about", ABOUT))},', f'  "census": {short(data.get("census"))},']
    lanes = data.get('lanes') or {}
    units = sorted(lanes, key=lambda u: (u.lower(), u))
    lines.append('  "lanes": {')
    lines += [f'    {short(u)}: {short(lanes[u])}' + (',' if n < len(units) - 1 else '') for n, u in enumerate(units)]
    lines.append('  },')
    functions = data.get('functions') or {}
    keys = sorted(functions)
    lines.append('  "functions": {')
    for n, key in enumerate(keys):
        items = row_items(functions[key])
        lines.append(f'    {short(key)}: {{')
        lines += [f'      {short(name)}: {short(value)}' + (',' if k < len(items) - 1 else '')
                  for k, (name, value) in enumerate(items)]
        lines.append('    }' + (',' if n < len(keys) - 1 else ''))
    lines += ['  }', '}']
    return '\n'.join(lines) + '\n'


def write_text(path: Path, text: str) -> None:
    """Write `text`, keeping the line endings of the file it replaces (Windows checkouts are CRLF)."""
    newline = '\n'
    if path.is_file() and b'\r\n' in path.read_bytes():
        newline = '\r\n'
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(text.replace('\n', newline).encode('utf-8'))


def save(data: dict, root: Path = ROOT, path: Path | None = None) -> None:
    problems = schema_problems(data)
    if problems:
        raise RegistryError('refusing to write a malformed registry: ' + '; '.join(problems[:3]))
    write_text(path or root / REGISTRY, dumps(data))


# ---------------------------------------------------------------- rows

def measured_rows(data: dict) -> list[tuple[int, dict]]:
    """(VA, row) of every nonexact row, by VA."""
    return sorted((int(k, 16), r) for k, r in data['functions'].items() if 'measured' in r)


def quoted_extents(data: dict) -> list[dict]:
    """{'start', 'end', 'doc'} per citation of every quoted extent, by start VA then citation order."""
    out = []
    for key in sorted(data['functions']):
        extent = data['functions'][key].get('extent')
        if extent:
            for doc in extent['docs']:
                out.append({'start': int(key, 16), 'end': int(extent['end'], 16), 'doc': doc})
    return out


def lane_of(data: dict, unit: str | None) -> str | None:
    return (data.get('lanes') or {}).get(unit) if unit else None


def near_miss_rows(root: Path = ROOT, path: Path | None = None) -> list[dict]:
    """The nonexact rows as the ranking tools read them: VA, unit, lane, score, size, symbol, object
    and the census's shape."""
    data = load(root, path)
    rows = []
    for va, row in measured_rows(data):
        m = row['measured']
        rows.append({'va': va, 'unit': row.get('unit'), 'lane': lane_of(data, row.get('unit')),
                     'score': m['score'], 'size': m['size'], 'symbol': m['symbol'], 'object': m['object'],
                     'shape': m['shape']})
    return rows


def function_name(symbol: str) -> str:
    """Scope::Name of a decorated symbol, for display."""
    if not symbol.startswith('?'):
        return symbol.lstrip('_').split('@')[0]
    if symbol.startswith('??') and len(symbol) > 3:
        parts = [p for p in symbol[3:].split('@@')[0].split('@') if p]
        scope = list(reversed(parts))
        if symbol[2] == '0' and parts:
            return '::'.join(scope + [parts[0]])
        if symbol[2] == '1' and parts:
            return '::'.join(scope + ['~' + parts[0]])
        return '::'.join(scope + ['operator'])
    parts = [p for p in symbol[1:].split('@@')[0].split('@') if p]
    return '::'.join(reversed(parts))


# ---------------------------------------------------------------- census

def read_census(report: Path) -> tuple[dict[int, dict], dict]:
    """(census row by VA, census.json) of a strict linked census report."""
    try:
        rows = json.loads(report.read_text(encoding='utf-8'))
    except OSError as exc:
        raise RegistryError(f'{report}: {exc.strerror or exc}') from None
    except ValueError as exc:
        raise RegistryError(f'{report}: not JSON: {exc}') from None
    meta_path = report.with_name('census.json')
    if not meta_path.is_file():
        raise RegistryError(f'{meta_path} is missing: a census report comes from tools/linked_accuracy.py '
                            '--strict, which writes census.json beside report.json')
    try:
        meta = json.loads(meta_path.read_text(encoding='utf-8'))
    except (OSError, ValueError) as exc:
        raise RegistryError(f'{meta_path}: {exc}') from None
    if not isinstance(meta, dict) or meta.get('strict') is not True:
        raise RegistryError(f'{report} is not a strict census; the registry keeps strict scores '
                            '(rerun tools/linked_accuracy.py --strict)')
    if not isinstance(rows, list):
        raise RegistryError(f'{report}: a census report is a list of rows')
    out = {}
    for row in rows:
        if not isinstance(row, dict) or not all(k in row for k in ('retail_va', 'symbol', 'object', 'score',
                                                                    'retail_bytes')):
            raise RegistryError(f'{report}: a row is not a census row: {str(row)[:80]}')
        if 'first_divergence' not in row:
            raise RegistryError(f'{report}: rows have no first_divergence; rerun tools/linked_accuracy.py --strict')
        if 'shape' not in row:
            raise RegistryError(f'{report}: rows have no shape; rerun tools/linked_accuracy.py --strict')
        out[int(row['retail_va'], 16)] = row
    return out, meta


def census_label(meta: dict) -> str:
    build = meta.get('build') or 'an unnamed build'
    return f'{build} at {meta["source_revision"]}' if meta.get('source_revision') else build


def measured_of(row: dict) -> dict:
    return canonical_measured({'symbol': row['symbol'], 'object': row['object'], 'score': row['score'],
                               'size': row['retail_bytes'], 'first_divergence': row['first_divergence'],
                               'shape': row['shape']})


def is_nonexact(row: dict) -> bool:
    """A census row whose body differs: a score below 1.0, or a divergence that the score's
    rounding to three places hides (one instruction in a few thousand)."""
    return row['score'] < 1.0 or row.get('first_divergence') is not None


def measured_changes(old: dict, new: dict) -> list[str]:
    return [f'{name} {short(old.get(name))} -> {short(new[name])}' for name in MEASURED_FIELDS
            if old.get(name) != new[name]]


def same_unit(unit: str, obj: str) -> bool:
    return Path(unit).stem.lower() == Path(obj.split(':')[-1]).stem.lower()


def census_findings(data: dict, census: dict[int, dict]) -> list[tuple[str, int, str]]:
    """(kind, VA, text) where the registry and the census disagree: missing, changed, exact, absent, unit,
    and diagnosis (a changed row whose diagnosis the census's measurement contradicts)."""
    functions = data['functions']
    out = []
    for va, crow in sorted(census.items()):
        row = functions.get(va_key(va))
        if is_nonexact(crow) and (row is None or 'measured' not in row):
            out.append(('missing', va, f'nonexact in the census ({crow["score"]:.3f}, {crow["retail_bytes"]} '
                                       f'bytes, {crow["symbol"]}) but no measured row'))
    for va, row in measured_rows(data):
        crow = census.get(va)
        if crow is None:
            out.append(('absent', va, 'the census does not list it (no binding, under its minimum size or not '
                                      'linked): fix the binding or remove the row'))
            continue
        if not is_nonexact(crow):
            out.append(('exact', va, f'exact in the census ({crow["symbol"]}): its row goes'))
            continue
        changes = measured_changes(row['measured'], measured_of(crow))
        if changes:
            out.append(('changed', va, '; '.join(changes)))
            for problem in diagnosis_problems(va_key(va), {**row, 'measured': measured_of(crow)}):
                out.append(('diagnosis', va, problem.split(': ', 1)[1]))
        if row.get('unit') and not same_unit(row['unit'], crow['object']):
            out.append(('unit', va, f'unit {row["unit"]} but the census links the body from {crow["object"]}'))
    return sorted(out, key=lambda f: (f[1], f[0]))


def diagnosis_problems(key: str, row: dict) -> list[str]:
    """Where a measured row's diagnosis disagrees with the row: a diagnosis needs its reason and a
    reason its diagnosis; an R row needs an R shape (tools/rank_near_misses.py, shape) and a reason
    that quotes the shape's measured clause; an S row needs a structural shape. The census so holds
    every diagnosis to the body it measures."""
    if 'measured' not in row:
        return []
    diagnosis, reason, shape = row.get('diagnosis'), row.get('reason'), row['measured']['shape']
    if shape is None:
        return [f'{key}: measured shape is null; run --update with a current strict census']
    if diagnosis is None:
        return [f'{key}: a reason without a diagnosis'] if reason is not None else []
    if reason is None:
        return [f'{key}: diagnosis {diagnosis} without a reason']
    clause = r_clause(shape)
    if diagnosis == 'S':
        if clause is None:
            return []
        return [f'{key}: diagnosis S, but the census measures the body {shape["kind"]} ("{clause}"): the '
                'structural difference is gone; set diagnosis and reason null and run --fill-r']
    if clause is None:
        if not shape['calls']:
            why = 'the calls are not retail\'s in retail\'s order'
        elif shape['misreads']:
            why = (f'each block holds retail\'s instructions once masked, spills aside, but {shape["misreads"]} '
                   'operands read other values than retail\'s: registers or frame slots exchanged, not renamed')
        elif shape['diffs'][3] == 0 and shape['insns'][0] == shape['insns'][1]:
            why = 'the same instructions once masked, but jumps enter other blocks'
        else:
            why = (f'{shape["diffs"][3]} of {shape["insns"][1]} instructions differ with registers and frame '
                   f'offsets masked, {shape["insns"][0]} built, and not only in order or by spills inside each '
                   'block')
        return [f'{key}: diagnosis R, but the census measures the body {shape["kind"]} ({why}): diagnose it S '
                'or set diagnosis and reason null']
    if clause not in reason:
        return [f'{key}: the R reason does not quote the census; it should contain "{clause}" (set the reason '
                'null and run --fill-r)']
    return []


def fill_r(data: dict) -> list[str]:
    """Diagnose R each measured row that the census measures R-shaped and that has no diagnosis and
    no reason (or diagnosis R and no reason): the reason is the shape's clause. Returns a line per
    row written; S rows and set reasons are never touched."""
    out = []
    for va, row in measured_rows(data):
        clause = r_clause(row['measured']['shape'])
        if clause is None or row.get('reason') is not None or row.get('diagnosis') not in (None, 'R'):
            continue
        row['diagnosis'], row['reason'] = 'R', clause
        out.append(f'{va_key(va)}: R: {clause}')
    return out


def update(data: dict, census: dict[int, dict], meta: dict) -> tuple[list[str], list[str]]:
    """Write the census into the measured fields; (changes, notes). Hand fields are never written."""
    functions = data['functions']
    changes, notes = [], []
    for va, crow in sorted(census.items()):
        if not is_nonexact(crow):
            continue
        key, new = va_key(va), measured_of(crow)
        row = functions.get(key)
        if row is None:
            functions[key] = {**{name: None for name in ROW_HAND}, 'measured': new}
            changes.append(f'{key}: new row: {crow["symbol"]} {crow["score"]:.3f}, {crow["retail_bytes"]} bytes')
        elif row.get('measured') != new:
            old = row.get('measured')
            changes.append(f'{key}: ' + ('measured ' + short(new) if old is None
                                         else '; '.join(measured_changes(old, new))))
            row['measured'] = new
    for va, row in measured_rows(data):
        key, crow = va_key(va), census.get(va)
        if crow is None:
            notes.append(f'{key}: not in the census; kept (fix its binding or remove the row by hand)')
        elif not is_nonexact(crow):
            if row.get('extent') is not None:
                functions[key] = {name: row[name] for name in ('unit', 'extent') if row.get(name) is not None}
                changes.append(f'{key}: exact now ({crow["symbol"]}): measured, diagnosis, reason, doc and note '
                               'removed; its extent stays')
            else:
                del functions[key]
                changes.append(f'{key}: exact now ({crow["symbol"]}): row removed')
    for va, row in measured_rows(data):
        notes += [f'{problem} (--check fails until it is fixed)' for problem in diagnosis_problems(va_key(va), row)]
    if changes:
        data['census'] = {'label': census_label(meta), 'min_size': int(meta.get('min_size') or 0)}
    return changes, notes


# ---------------------------------------------------------------- --check

@dataclass
class CheckResult:
    errors: list[str]
    info: list[str]
    verdict: str

    @property
    def ok(self) -> bool:
        return not self.errors

    @property
    def report(self) -> str:
        return '\n'.join([f'error: {e}' for e in self.errors] + self.info)


def bound_vas(root: Path) -> tuple[set[int], set[int]]:
    """The VAs the census can bind a body to: (those a src/ or samples/ *.bindings.json binds,
    those a targets.json entry binds through candidate_symbol_contains, the linked symbol holding
    that text; tools/linked_accuracy.py's target_symbols)."""
    bindings, contains = set(), set()

    def va_of(value):
        try:
            return int(value, 16) if isinstance(value, str) and value.startswith('0x') else None
        except ValueError:
            return None

    for tree in ('src', 'samples'):
        base = root / tree
        for path in sorted(base.rglob('*.json')) if base.is_dir() else []:
            if not path.name.endswith('.bindings.json') and path.name != 'targets.json':
                continue
            try:
                data = json.loads(path.read_text(encoding='utf-8'))
            except (OSError, ValueError):
                continue
            if path.name == 'targets.json':
                for entry in data if isinstance(data, list) else []:
                    if isinstance(entry, dict) and entry.get('candidate_symbol_contains'):
                        va = va_of(entry.get('target_va'))
                        if va is not None:
                            contains.add(va)
                continue
            for value in (data.values() if isinstance(data, dict) else []):
                va = va_of(value)
                if va is not None:
                    bindings.add(va)
    return bindings, contains


def citation_problem(tree, citation: str) -> str | None:
    """Why a DOC.md#anchor citation (relative to docs/) is dead, or None."""
    m = CITATION.match(citation)
    if not m:
        return 'is not DOC.md#anchor'
    path = posixpath.normpath(posixpath.join('docs', m['path']))
    if path not in tree.files:
        return f'names {path}, which is not a tracked file'
    if m['anchor'] and m['anchor'] not in tree.anchors(path):
        return f'names #{m["anchor"]}, which is no heading of {path}'
    return None


def check(root: Path = ROOT) -> CheckResult:
    from tools import doc_lint
    path = root / REGISTRY
    try:
        data = read(path)
    except RegistryError as exc:
        return CheckResult([str(exc)], [], 'function-registry: FAIL (unreadable)')
    errors = [f'{REGISTRY.as_posix()}: {p}' for p in schema_problems(data)]
    if errors:
        return CheckResult(errors, [], f'function-registry: FAIL ({len(errors)} schema problems)')
    tree = doc_lint.Tree(root)
    bound, contains = bound_vas(root)
    unbound_extents, by_contains = [], []
    for key, row in sorted(data['functions'].items()):
        va = int(key, 16)
        if va not in bound:
            if 'measured' not in row:
                unbound_extents.append(key)
            elif va in contains:
                by_contains.append(key)
            else:
                errors.append(f'{key}: no src/ or samples/ *.bindings.json binds it, and no targets.json '
                              'entry names it by candidate_symbol_contains')
        unit = row.get('unit')
        if unit and not (root / unit).is_file():
            errors.append(f'{key}: unit {unit} does not exist')
        for name, citation in [('doc', row.get('doc'))] + [('extent', d) for d in (row.get('extent') or {}).get('docs', [])]:
            problem = citation and citation_problem(tree, citation)
            if problem:
                errors.append(f'{key}: {name} {citation} {problem}')
        errors += diagnosis_problems(key, row)
    for unit in sorted(data.get('lanes') or {}):
        if not (root / unit).is_file():
            errors.append(f'lanes: unit {unit} does not exist')
    page = root / PAGE
    expected = render_page(data)
    actual = page.read_text(encoding='utf-8') if page.is_file() else ''
    if actual != expected:
        errors.append(f'{PAGE.as_posix()} is stale; run: PYTHONPATH=. python tools/function_registry.py --page')
    measured = sum(1 for r in data['functions'].values() if 'measured' in r)
    extents = sum(1 for r in data['functions'].values() if r.get('extent'))
    info = []
    if by_contains:
        info.append(f'{len(by_contains)} nonexact rows are bound by a targets.json candidate_symbol_contains, '
                    'not a bindings file: ' + ', '.join(by_contains))
    if unbound_extents:
        info.append(f'{len(unbound_extents)} extent rows start at a VA no binding names (a unit start or a gap): '
                    + ', '.join(unbound_extents))
    shaped = [(key, row) for key, row in sorted(data['functions'].items())
              if 'measured' in row and r_clause(row['measured']['shape'])]
    fillable = [key for key, row in shaped if row.get('diagnosis') is None and row.get('reason') is None]
    if fillable:
        info.append(f'{len(fillable)} undiagnosed rows measure an R shape; --fill-r diagnoses them: '
                    + ', '.join(fillable))
    state = 'PASS' if not errors else f'FAIL ({len(errors)} problems)'
    verdict = (f'function-registry: {state}; {len(data["functions"])} rows, {measured} nonexact, '
               f'{extents} with a quoted extent')
    return CheckResult(errors, info, verdict)


# ---------------------------------------------------------------- the page

def cell(text) -> str:
    return '' if text is None else str(text).replace('|', '\\|').replace('\n', ' ')


def render_page(data: dict) -> str:
    """docs/NONEXACT.md, from the registry alone."""
    rows = measured_rows(data)
    census = data.get('census') or {}
    by_unit: dict[str, list] = defaultdict(list)
    for va, row in rows:
        by_unit[row.get('unit') or ''].append((va, row))
    diagnosed = Counter(row.get('diagnosis') for _, row in rows)
    records = sum(1 for _, row in rows if row.get('doc'))
    size = sum(row['measured']['size'] for _, row in rows)
    lines = [
        '# Nonexact functions',
        '',
        'Generated by `tools/function_registry.py --page` from `config/functions.json`; edit the',
        'registry, not this page ([TOOLCHAIN.md](TOOLCHAIN.md#function-registry)). A body is',
        'accepted when it has a diagnosis, R (registers, frame slots, scheduling or spills only) or',
        'S (a named structural reason), a search record and a behaviour proof',
        '([ROADMAP.md](ROADMAP.md#accepted-near-miss)).',
        '',
        'Scores and sizes come from the strict linked census (`tools/linked_accuracy.py --strict`):',
        'the score is the instruction similarity with registers and frame offsets kept, the size',
        'the retail extent in bytes. An R reason quotes the census\'s masked comparison of the body,',
        'which `--check` holds it to. Until a row has a reason, the reason column gives its note,',
        'a line on what differs.',
        f'Census: {census.get("label", "none")}, bodies of {census.get("min_size", 0)} bytes or more.',
        '',
        f'{len(rows)} nonexact functions in {len(by_unit)} units, {size:,} retail bytes, {records} with a '
        'search record.',
        '',
        f'Diagnosed: R {diagnosed["R"]}, S {diagnosed["S"]}, not yet {diagnosed[None]}.',
    ]
    for unit in sorted(by_unit, key=lambda u: (not u, Path(u).name.lower(), u)):
        lines += ['', f'## {Path(unit).name if unit else "Unit not assigned"}', '',
                  '| VA | function | score | size | diagnosis | reason | search record |',
                  '|---|---|---:|---:|---|---|---|']
        for va, row in by_unit[unit]:
            m, doc = row['measured'], row.get('doc')
            link = f'[{doc}]({doc})' if doc else ''
            reason = row.get('reason')
            if reason is None and row.get('note'):
                reason = f'note: {row["note"]}'
            lines.append(f'| `{va_key(va)}` | {cell(function_name(m["symbol"]))} | {m["score"]:.3f} | '
                         f'{m["size"]} | {cell(row.get("diagnosis"))} | {cell(reason)} | {link} |')
    return '\n'.join(lines) + '\n'


def write_page(data: dict, root: Path = ROOT) -> bool:
    """Write docs/NONEXACT.md; whether it changed."""
    path = root / PAGE
    text = render_page(data)
    if path.is_file() and path.read_text(encoding='utf-8') == text:
        return False
    write_text(path, text)
    return True


# ---------------------------------------------------------------- --import-legacy: sources

INDEX_ROW = re.compile(r'^\|\s*(?P<tu>[^|]+?)\s*\|\s*`(?P<va>0x[0-9a-fA-F]+)`\s*\|\s*(?P<score>[^|]*?)\s*\|'
                       r'\s*(?P<cls>[abc])\s*\|(?P<rest>.*)$')
LINK = re.compile(r'\[(?:[^\[\]]|\[[^\[\]]*\])*\]\((?P<target>[^()\s]+)\)')
DOC_EXTENT = re.compile(r'extent[^`\n]{0,4}`(0x[0-9a-fA-F]+)\.\.(0x[0-9a-fA-F]+)`', re.I)
TAG = re.compile(r'^\s*//!\s*nonmatching\b(?P<rest>.*)$')
TAG_SUFFIXES = ('.cpp', '.c', '.h', '.hpp', '.inl')
CALL = re.compile(r'(?P<name>(?:[A-Za-z_]\w*\s*::\s*)*~?\s*[A-Za-z_]\w*)\s*\(')
OPERATOR = re.compile(r'(?:(?P<scope>[A-Za-z_]\w*)\s*::\s*)?\boperator\b')
NOT_FUNCTIONS = {'__declspec', 'sizeof', 'if', 'while', 'for', 'switch', 'return', 'defined', '__asm', 'catch'}


def parse_index(text: str) -> list[dict]:
    """The near-miss table: TU, VA and the "what differs" text (score and class are measured)."""
    rows = []
    for line in text.splitlines():
        m = INDEX_ROW.match(line)
        if m:
            note = m['rest'].strip()
            if note.endswith('|') and not note.endswith('\\|'):
                note = note[:-1].rstrip()
            rows.append({'tu': m['tu'].strip(), 'va': int(m['va'], 16), 'note': note or None})
    return rows


def note_doc(note: str | None) -> str | None:
    """The search record a note links: its first Markdown link to a doc with an anchor, else its first."""
    found = []
    for m in LINK.finditer(note or ''):
        target = m['target']
        if re.match(r'^[A-Za-z][A-Za-z0-9+.-]*:', target):
            continue
        target = target[2:] if target.startswith('./') else target
        if CITATION.match(target):
            found.append(target)
    with_anchor = [t for t in found if '#' in t]
    return (with_anchor or found or [None])[0]


def doc_extents(root: Path) -> list[dict]:
    """"Extent: `a..b`" statements in docs/*.md (not REBUILD_GAPS.md or the generated page) and in
    src READMEs: {'start', 'end', 'citation', 'where'}; an odd end is inclusive."""
    from tools import doc_lint
    files = sorted((root / 'docs').glob('*.md')) + sorted((root / 'src').rglob('README.md'))
    out = []
    for path in files:
        if path.name in ('REBUILD_GAPS.md', PAGE.name):
            continue
        lines = doc_lint.lines_of(path.read_text(encoding='utf-8'))
        heads = doc_lint.headings(lines)
        anchors = doc_lint.anchors(lines)
        doc = posixpath.relpath(rel(path, root), 'docs')
        for number, line in enumerate(lines, 1):
            for m in DOC_EXTENT.finditer(line):
                start, end = int(m[1], 16), int(m[2], 16)
                if end <= start:
                    continue
                if end & 1:            # an inclusive end such as ..0x004238bb
                    end += 1
                above = [anchor for (at, _), anchor in zip(heads, anchors) if at <= number]
                citation = f'{doc}#{above[-1]}' if above else doc
                out.append({'start': start, 'end': end, 'citation': citation,
                            'where': f'{rel(path, root)}:{number}'})
    return out


@dataclass
class Tag:
    path: str           # repository path of the file holding the tag
    line: int
    link: str | None    # DOC.md#anchor after ->
    head: str           # the definition head below the tag


def definition_head(lines: list[str], start: int) -> str:
    """The code below a tag up to the first `(`, `{` or `;`: comment lines skipped, a blank line
    ending it, at most six code lines."""
    parts = []
    for line in lines[start:start + 12]:
        if not line.strip():
            break
        code = line.split('//', 1)[0].strip()
        if not code:
            continue
        parts.append(code)
        if any(ch in code for ch in '({;') or len(parts) >= 6:
            break
    return ' '.join(parts)


def scan_tags(root: Path) -> list[Tag]:
    tags = []
    base = root / 'src'
    for path in sorted(p for p in base.rglob('*') if p.suffix.lower() in TAG_SUFFIXES) if base.is_dir() else []:
        lines = path.read_text(encoding='utf-8', errors='replace').splitlines()
        for number, line in enumerate(lines, 1):
            m = TAG.match(line)
            if not m:
                continue
            rest, link = m['rest'], None
            if '->' in rest:
                rest, link = rest.rsplit('->', 1)
                link = link.strip() or None
                if link and link.startswith('docs/'):
                    link = link[len('docs/'):]
            tags.append(Tag(rel(path, root), number, link, definition_head(lines, number)))
    return tags


def declared_name(head: str) -> tuple[str | None, str] | None:
    """(innermost scope or None, name) of the function a definition head declares; operators are
    named 'operator'. None when the head declares no function."""
    if not head or head.lstrip().startswith('#'):
        return None
    paren = head.find('(')
    m = OPERATOR.search(head)
    if m and (paren < 0 or m.start() < paren):
        return m['scope'], 'operator'
    for m in CALL.finditer(head):
        parts = [p.strip().replace(' ', '') for p in m['name'].split('::')]
        if parts[-1] in NOT_FUNCTIONS:
            continue
        return (parts[-2] if len(parts) > 1 else None), parts[-1]
    return None


def bindings_by_file(root: Path) -> dict[str, dict[str, set[int]]]:
    """{bindings path: {symbol: VAs}} of every src/ *.bindings.json, symbols with `$` left out."""
    out = {}
    for path in sorted((root / 'src').rglob('*.bindings.json')) if (root / 'src').is_dir() else []:
        try:
            data = json.loads(path.read_text(encoding='utf-8'))
        except (OSError, ValueError):
            continue
        table: dict[str, set[int]] = defaultdict(set)
        for symbol, value in (data.items() if isinstance(data, dict) else []):
            if '$' in symbol or not isinstance(value, str):
                continue
            try:
                table[symbol].add(int(value, 16))
            except ValueError:
                continue
        out[rel(path, root)] = dict(table)
    return out


def symbol_matches(symbol: str, scope: str | None, name: str) -> bool:
    from tools.strip_address_comments import symbol_names
    return any(n == name and (scope is None or s == scope) for s, n in symbol_names(symbol))


def place_tag(tag: Tag, bindings: dict[str, dict[str, set[int]]], data: dict) -> tuple[int | None, str]:
    """(VA, '') of the body a tag marks, or (None, why not).

    The definition below the tag names the function; its symbol is looked up in the unit's own
    bindings, then among the census symbols of the nonexact bodies the unit links (the census
    binds some bodies through a targets.json candidate_symbol_contains, which no bindings file
    holds), then in every bindings file. Overloads are told apart by which of them is nonexact."""
    named = declared_name(tag.head)
    if named is None:
        return None, 'no function definition follows it'
    scope, name = named
    qualified = f'{scope}::{name}' if scope else name
    own = Path(tag.path).with_suffix('.bindings.json').as_posix()
    linked: dict[str, set[int]] = defaultdict(set)
    for va, row in measured_rows(data):
        if not tag.path.endswith(UNIT_SUFFIXES) or same_unit(tag.path, row['measured']['object']):
            linked[row['measured']['symbol']].add(va)
    every: dict[str, set[int]] = defaultdict(set)
    for table in bindings.values():
        for symbol, vas in table.items():
            every[symbol] |= vas
    candidates: dict[str, set[int]] = {}
    for pool in (bindings.get(own, {}), linked, every):
        candidates = {s: vas for s, vas in pool.items() if symbol_matches(s, scope, name)}
        if candidates:
            break
    if not candidates:
        return None, f'neither a binding nor a nonexact census symbol names {qualified}'
    vas = set().union(*candidates.values())
    if len(vas) == 1:
        return next(iter(vas)), ''
    measured = {r['measured']['symbol']: va for va, r in measured_rows(data)}
    hits = {measured[s] for s in candidates if s in measured}
    if len(hits) == 1:
        return hits.pop(), ''
    rows = {va for va in vas if 'measured' in data['functions'].get(va_key(va), {})}
    if len(rows) == 1:
        return rows.pop(), ''
    return None, (f'{qualified} names {len(vas)} bound functions ({", ".join(va_key(v) for v in sorted(vas))}) '
                  f'and {len(rows)} of them are nonexact rows')


def unit_paths(root: Path) -> dict[str, list[str]]:
    """lower-case stem -> unit paths: config/units.json's units, else every src .cpp and .c file."""
    paths = []
    try:
        manifest = json.loads((root / 'config/units.json').read_text(encoding='utf-8'))
        paths = [u['path'] for u in manifest.get('units', []) if isinstance(u, dict) and u.get('path')]
    except (OSError, ValueError, AttributeError):
        paths = []
    if not paths and (root / 'src').is_dir():
        paths = [rel(p, root) for p in sorted((root / 'src').rglob('*')) if p.suffix.lower() in UNIT_SUFFIXES]
    out: dict[str, list[str]] = defaultdict(list)
    for p in paths:
        out[Path(p).stem.lower()].append(p)
    return out


# ---------------------------------------------------------------- --import-legacy

@dataclass
class ImportReport:
    filled: Counter = field(default_factory=Counter)        # (source, field) -> rows filled
    unplaced: list[str] = field(default_factory=list)       # what could not be placed, and why
    kept: list[str] = field(default_factory=list)           # set fields whose source says otherwise
    new_extent_rows: int = 0
    seen: Counter = field(default_factory=Counter)          # source -> items read

    @property
    def changed(self) -> bool:
        return bool(self.filled) or bool(self.new_extent_rows)

    def lines(self) -> list[str]:
        filled = ', '.join(f'{source} -> {name} {n}' for (source, name), n in sorted(self.filled.items())) or 'nothing'
        out = ['read: ' + ', '.join(f'{n} {source}' for source, n in sorted(self.seen.items())),
               f'filled: {filled}; new extent rows {self.new_extent_rows}']
        out += [f'not placed: {line}' for line in self.unplaced]
        out += [f'kept: {line}' for line in self.kept]
        return out


def fill(row: dict, name: str, value, report: ImportReport, source: str, key: str, fallback: bool = False) -> None:
    """Set a hand field that is null. A set field is never written; when the source says something
    else it is reported, unless the source is only a `fallback` (the index's links stand behind
    the tags for doc)."""
    if value is None:
        return
    if row.get(name) is None:
        row[name] = value
        report.filled[(source, name)] += 1
    elif row[name] != value and not fallback:
        report.kept.append(f'{key} {name}: the registry has {short(row[name])}; {source} says {short(value)}')


def import_legacy(data: dict, root: Path = ROOT) -> ImportReport:
    """Fill null hand fields from tags, census objects, the near-miss index and doc extents."""
    from tools.rank_near_misses import lane_for
    report = ImportReport()
    functions = data['functions']

    # Tags: the doc of the body each one marks.
    bindings = bindings_by_file(root)
    claimed: dict[int, Tag] = {}
    for tag in scan_tags(root):
        report.seen['nonmatching tags'] += 1
        where = f'tag {tag.path}:{tag.line}'
        va, why = place_tag(tag, bindings, data)
        if va is None:
            report.unplaced.append(f'{where}: {why}')
            continue
        row = functions.get(va_key(va))
        if row is None or 'measured' not in row:
            report.unplaced.append(f'{where}: {va_key(va)} has no nonexact row (exact in the census, or no '
                                   '--update yet)')
            continue
        if tag.path.endswith(UNIT_SUFFIXES) and not same_unit(tag.path, row['measured']['object']):
            report.unplaced.append(f'{where}: maps to {va_key(va)}, which the census links from '
                                   f'{row["measured"]["object"]}, not from this file')
            continue
        if va in claimed:
            other = claimed[va]
            report.unplaced.append(f'{where}: {va_key(va)} already has the tag at {other.path}:{other.line}')
            continue
        claimed[va] = tag
        if tag.link is None:
            report.unplaced.append(f'{where}: no -> DOC.md#anchor link to import ({va_key(va)})')
        fill(row, 'doc', tag.link, report, 'tags', va_key(va))

    # Units: the unit whose object the census links.
    units = unit_paths(root)
    for va, row in measured_rows(data):
        stem = Path(row['measured']['object'].split(':')[-1]).stem.lower()
        paths = units.get(stem, [])
        if len(paths) != 1:
            report.unplaced.append(f'census object {row["measured"]["object"]} of {va_key(va)}: '
                                   + ('no unit has its name' if not paths else f'units {", ".join(paths)} share its name'))
            continue
        fill(row, 'unit', paths[0], report, 'census objects', va_key(va))

    # The near-miss index: notes, links to the search record, and lanes.
    index = root / INDEX
    rows = parse_index(index.read_text(encoding='utf-8')) if index.is_file() else []
    lanes = data.setdefault('lanes', {})
    for item in rows:
        report.seen['index rows'] += 1
        key = va_key(item['va'])
        row = functions.get(key)
        if row is None or 'measured' not in row:
            report.unplaced.append(f'index row {key} ({item["tu"]}): no nonexact row (exact in the census, or no '
                                   '--update yet)')
            continue
        fill(row, 'note', item['note'], report, 'the index', key)
        fill(row, 'doc', note_doc(item['note']), report, 'index links', key, fallback=True)
        lane, unit = lane_for(item['tu']), row.get('unit')
        if lane in LANES and unit:
            if unit not in lanes:
                lanes[unit] = lane
                report.filled[('the index', 'lane')] += 1
            elif lanes[unit] != lane:
                report.kept.append(f'lanes {unit}: the registry has {lanes[unit]}; index row {key} ({item["tu"]}) '
                                   f'says {lane}')

    # Extents quoted by docs, by start VA.
    quoted: dict[int, dict[int, list[dict]]] = defaultdict(lambda: defaultdict(list))
    for item in doc_extents(root):
        report.seen['quoted extents'] += 1
        quoted[item['start']][item['end']].append(item)
    for start, ends in sorted(quoted.items()):
        key = va_key(start)
        if len(ends) > 1:
            report.unplaced.append(f'extent at {key}: the docs quote {len(ends)} ends ('
                                   + '; '.join(f'{va_key(e)} in {", ".join(i["where"] for i in items)}'
                                               for e, items in sorted(ends.items())) + ')')
            continue
        end, items = next(iter(ends.items()))
        citations = list(dict.fromkeys(i['citation'] for i in items))
        value = {'end': va_key(end), 'docs': citations}
        row = functions.get(key)
        if row is None:
            functions[key] = {'extent': value}
            report.new_extent_rows += 1
            report.filled[('doc extents', 'extent')] += 1
            continue
        fill(row, 'extent', value, report, 'doc extents', key)
    return report


# ---------------------------------------------------------------- main

def write(data: dict, root: Path, registry: bool, dry_run: bool) -> int:
    """Save the registry when `registry`, then bring the page up to date unless `dry_run`."""
    try:
        if registry:
            save(data, root)
            print(f'wrote {REGISTRY.as_posix()}')
    except RegistryError as exc:
        print(f'error: {exc}', file=sys.stderr)
        return 2
    if not dry_run and write_page(data, root):
        print(f'wrote {PAGE.as_posix()}')
    return 0


def main(argv=None, root: Path = ROOT) -> int:
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0],
                                 formatter_class=argparse.RawDescriptionHelpFormatter, epilog=__doc__)
    mode = ap.add_mutually_exclusive_group(required=True)
    mode.add_argument('--check', action='store_true', help='check the registry and the page (no private inputs)')
    mode.add_argument('--check-census', type=Path, metavar='REPORT', help='compare with a strict census')
    mode.add_argument('--update', type=Path, metavar='REPORT', help='write a strict census into the measured fields')
    mode.add_argument('--import-legacy', action='store_true', help='fill null hand fields from the legacy sources')
    mode.add_argument('--fill-r', action='store_true',
                      help='diagnose R the undiagnosed rows whose measured shape is R, printing each')
    mode.add_argument('--page', action='store_true', help='write docs/NONEXACT.md')
    ap.add_argument('--dry-run', action='store_true', help='--update, --import-legacy, --fill-r: print, write nothing')
    args = ap.parse_args(argv)

    if args.check:
        result = check(root)
        for line in result.report.splitlines():
            print(line)
        print(result.verdict)
        return 0 if result.ok else 1

    path = root / REGISTRY
    try:
        if args.update and not path.exists():
            data = new_registry()
        else:
            data = load(root, upgrade=bool(args.update))
        census, meta = (read_census(args.check_census or args.update)
                        if (args.check_census or args.update) else (None, None))
    except RegistryError as exc:
        print(f'error: {exc}', file=sys.stderr)
        return 2

    if args.check_census:
        report = args.check_census
        findings = census_findings(data, census)
        for kind, va, text in findings:
            print(f'{kind:8} {va_key(va)}: {text}')
        kinds = Counter(kind for kind, _, _ in findings)
        rows = len(measured_rows(data))
        nonexact = sum(1 for r in census.values() if is_nonexact(r))
        summary = ', '.join(f'{n} {k}' for k, n in sorted(kinds.items())) or 'all equal'
        print(f'function-registry: {rows} nonexact rows against the census of {census_label(meta)} '
              f'({nonexact} nonexact of {len(census)}): {summary}')
        if findings:
            fixed = {'missing', 'changed', 'exact'} & set(kinds)
            if fixed:
                print(f'fix {", ".join(sorted(fixed))}: ' + FIX.format(report=report.as_posix()))
            if {'absent', 'unit'} & set(kinds):
                print('fix absent and unit findings by hand: the binding, or the row\'s unit')
            if 'diagnosis' in kinds:
                print('fix diagnosis findings after the update: diagnose the row again (an R shape: set '
                      'diagnosis and reason null and run --fill-r)')
            return 1
        return 0

    if args.update:
        changes, notes = update(data, census, meta)
        for line in changes + notes:
            print(line)
        print(f'{len(changes)} change(s) from the census of {census_label(meta)}'
              + ('' if changes else '; the registry is current'))
        return write(data, root, bool(changes) and not args.dry_run, args.dry_run)

    if args.import_legacy:
        report = import_legacy(data, root)
        for line in report.lines():
            print(line)
        return write(data, root, report.changed and not args.dry_run, args.dry_run)

    if args.fill_r:
        written = fill_r(data)
        for line in written:
            print(line)
        print(f'{len(written)} row(s) diagnosed R from their measured shape'
              + (' (dry run: nothing written)' if args.dry_run and written else ''))
        return write(data, root, bool(written) and not args.dry_run, args.dry_run)

    if write_page(data, root):
        print(f'wrote {PAGE.as_posix()}')
    else:
        print(f'{PAGE.as_posix()} is up to date')
    return 0


if __name__ == '__main__':
    sys.exit(main())
