#!/usr/bin/env python3
"""Check VC6 SP3's order of an object's RTTI and vtordisp-thunk COMDATs.

The rule is measured in docs/compiler/COMDAT_ORDER.md. In short: the front end
emits the vtables of a translation unit in the order of a sorted array of
class records, keyed by the low 14 bits of each record's address in its
arena (`record & 0x3fff`, ascending). The back end keeps that order for the
data it is given, visits it depth-first after each function and writes what
it reached last first. So in the group of RTTI records that follows a
function, the classes appear in descending key order; vtordisp thunks (code
the front end makes with each vtable) keep ascending key order. The key is
an address, so it depends on every allocation before the class's
declaration: identifier spellings, declarations, and the paths of the
included files. Nothing here predicts it from the source alone; the keys are
read from the compiler (mcm2tool/vc6_trace.py).

usage:
  python tools/comdat_order.py --build BUILD [UNIT ...] [--jobs N] [-v]
      recompile each unit of a tools/build_game.py build under the tracer
      (into a scratch directory) and check its RTTI groups and thunks
      against the traced keys; also confirm the traced object has the
      build object's COMDAT order
  python tools/comdat_order.py --keys BUILD UNIT
      the traced vtable emissions of one unit: key, record, class
  python tools/comdat_order.py --exe BUILD [--analysis analysis]
      how the linked exe keeps each object's RTTI order (BUILD/mcm2.map),
      and how that order compares with retail's (analysis/rtti_classes.json)

Exit 0 when every checked group matches, 1 otherwise.
"""
from __future__ import annotations

import argparse
import json
import os
import re
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))

IMAGE_SCN_LNK_COMDAT = 0x1000


def comdat_symbols(obj) -> list[tuple[str, str]]:
    """(section name, COMDAT symbol) of each non-debug COMDAT section, in section order."""
    return [(row['section'], row['symbol']) for row in comdat_rows(obj)]


def comdat_rows(obj) -> list[dict]:
    """Each non-debug COMDAT section in section order: its name, COMDAT symbol and the
    symbols its relocations name, in relocation order."""
    by_section: dict[int, list] = {}
    for r in obj.relocations:
        by_section.setdefault(r.section_number, []).append(r)
    rows = []
    for sec in obj.sections:
        if not sec.characteristics & IMAGE_SCN_LNK_COMDAT or sec.name.startswith('.debug'):
            continue
        sym = next((s for s in obj.symbols if s.section_number == sec.index and s.storage_class in (2, 3)
                    and not s.name.startswith('.')), None)
        targets = [obj.symbol_by_index[r.symbol_index].name
                   for r in sorted(by_section.get(sec.index, []), key=lambda r: r.virtual_address)
                   if r.symbol_index in obj.symbol_by_index]
        rows.append({'section': sec.name, 'symbol': sym.name if sym else '', 'targets': targets})
    return rows


def r4_class(symbol: str) -> str | None:
    """The class identifier of a complete object locator `??_R4Name@...`."""
    if not symbol.startswith('??_R4') or symbol.startswith('??_R4?$'):
        return None
    return symbol[5:].split('@', 1)[0]


def thunk_class(symbol: str) -> str | None:
    """The class of a vtordisp thunk (`?f@Class@@$4...` or `??_EClass@@$4...`)."""
    m = re.match(r'\?(?:\?_[EG]|[^@?]+@)([^@?]+)@@\$4', symbol)
    return m.group(1) if m else None


def unique(items):
    seen, out = set(), []
    for item in items:
        if item not in seen:
            seen.add(item)
            out.append(item)
    return out


def rtti_groups(rows: list[tuple[str, str]]) -> list[list[str]]:
    """The classes of each run of complete object locators between two functions, in object order."""
    groups, current = [], []
    for name, sym in rows:
        if name == '.text':
            if current:
                groups.append(unique(current))
            current = []
            continue
        cls = r4_class(sym)
        if cls:
            current.append(cls)
    if current:
        groups.append(unique(current))
    return groups


def thunk_classes(rows: list[tuple[str, str]]) -> list[str]:
    return unique(c for name, sym in rows if name == '.text' for c in [thunk_class(sym)] if c)


def emission_index(fe_rows: list[dict]) -> dict[str, int]:
    """Each class's place in the front end's vtable order (its first vtable)."""
    order: dict[str, int] = {}
    for i, row in enumerate(fe_rows):
        order.setdefault(row['cls'], i)
    return order


def predict_group(classes: list[str], index: dict[str, int]) -> list[str]:
    """The object order of one RTTI group: the last class the front end emitted comes first."""
    return sorted(classes, key=lambda c: -index[c])


def predict_thunks(classes: list[str], index: dict[str, int]) -> list[str]:
    return sorted(classes, key=lambda c: index[c])


def check_rows(rows: list[tuple[str, str]], fe_rows: list[dict]) -> dict:
    index = emission_index(fe_rows)
    result = {'groups': 0, 'groups_ok': 0, 'multi': 0, 'multi_ok': 0, 'unknown': 0, 'mismatches': [],
              'thunks': None}
    for group in rtti_groups(rows):
        if any(c not in index for c in group):
            result['unknown'] += 1
            continue
        ok = group == predict_group(group, index)
        result['groups'] += 1
        result['groups_ok'] += ok
        if len(group) > 1:
            result['multi'] += 1
            result['multi_ok'] += ok
        if not ok:
            result['mismatches'].append({'object': group, 'predicted': predict_group(group, index)})
    thunks = thunk_classes(rows)
    if len(thunks) > 1 and all(c in index for c in thunks):
        result['thunks'] = {'object': thunks, 'predicted': predict_thunks(thunks, index),
                            'ok': thunks == predict_thunks(thunks, index)}
    return result


def rtti_batches(rows: list[dict]) -> list[list[str]]:
    """The RTTI records (??_R0 to ??_R4) of each run between two functions, in object order."""
    batches, current = [], []
    for row in rows:
        if row['section'] == '.text':
            if current:
                batches.append(current)
            current = []
        elif row['symbol'].startswith('??_R'):
            current.append(row['symbol'])
    if current:
        batches.append(current)
    return batches


def predict_batch(classes: list[str], index: dict[str, int], rows: list[dict], done: set[str]) -> list[str]:
    """The RTTI records of one batch: the back end visits the classes' locators in the
    front end's order, schedules each unscheduled relocation target depth-first (pre-order),
    and writes the schedule last-first. `done` holds the records earlier batches wrote."""
    targets = {row['symbol']: row['targets'] for row in rows}
    defined = {row['symbol'] for row in rows if row['symbol'].startswith('??_R')}
    locators = {}
    for row in rows:
        cls = r4_class(row['symbol'])
        if cls:
            locators.setdefault(cls, []).append(row['symbol'])
    scheduled = set(done)
    schedule = []

    def visit(sym):
        for t in targets.get(sym, ()):
            if t not in scheduled:
                scheduled.add(t)
                schedule.append(t)
                visit(t)

    for cls in sorted(classes, key=lambda c: index[c]):
        for r4 in reversed(locators[cls]):      # a class's own locators keep their object order
            if r4 not in scheduled:
                scheduled.add(r4)
                schedule.append(r4)
                visit(r4)
    return [s for s in reversed(schedule) if s in defined]


def check_sequences(rows: list[dict], fe_rows: list[dict]) -> tuple[int, int, list]:
    """(batches whose every RTTI record is where the rule puts it, batches checked, mismatches)."""
    index = emission_index(fe_rows)
    done: set[str] = set()
    ok = total = 0
    bad = []
    for batch in rtti_batches(rows):
        classes = unique(c for c in map(r4_class, batch) if c)
        if classes and all(c in index for c in classes):
            predicted = predict_batch(classes, index, rows, done)
            total += 1
            ok += predicted == batch
            if predicted != batch:
                bad.append({'object': batch, 'predicted': predicted})
        done.update(batch)
    return ok, total, bad


# --- tracing a build's units ---

def unit_logs(build: Path, units: list[str]) -> list[Path]:
    logs = sorted((build / 'objects').rglob('*.log'))
    if units:
        wanted = {u.lower().removesuffix('.cpp') for u in units}
        logs = [p for p in logs if p.stem.lower() in wanted]
    return logs


def command_from_log(log: Path) -> str:
    first = log.read_text(encoding='latin-1').splitlines()[0]
    if not first.startswith('+ '):
        raise ValueError(f'{log}: no command line')
    return first[2:]


def retarget(command: str, obj: Path) -> str:
    """The command with /Fo pointing at obj (the output path does not move the keys)."""
    head, sep, _ = command.rpartition(' /Fo')
    if not sep:
        raise ValueError('no /Fo in command')
    return f'{head} /Fo{obj}'


def trace_unit(log: Path, scratch: Path) -> dict:
    from mcm2tool.coff import CoffObject
    from mcm2tool.vc6_trace import trace_vtable_keys
    obj = scratch / (log.stem + '.obj')
    fe_rows = trace_vtable_keys(retarget(command_from_log(log), obj), str(ROOT))
    rows = comdat_rows(CoffObject(obj))
    traced = [(r['section'], r['symbol']) for r in rows]
    built_path = log.with_suffix('.obj')
    built = comdat_symbols(CoffObject(built_path)) if built_path.is_file() else None
    # string-literal names spell the scratch path in __FILE__ literals; compare the rest
    strip = lambda rows: [r for r in rows if not r[1].startswith('??_C@')]
    return {'unit': log.stem, 'fe': fe_rows, 'check': check_rows(traced, fe_rows),
            'sequences': check_sequences(rows, fe_rows),
            'same_as_build': None if built is None else strip(traced) == strip(built)}


def run_build(build: Path, units: list[str], jobs: int, verbose: bool) -> int:
    from mcm2tool.vc6_trace import check_c1xx
    vc6 = os.environ.get('VC6_ROOT')
    if vc6:
        check_c1xx(Path(vc6) / 'VC98' / 'BIN' / 'C1XX.DLL')
    logs = unit_logs(build, units)
    with tempfile.TemporaryDirectory(prefix='mcm2-comdat-') as tmp:
        with ThreadPoolExecutor(max(1, jobs)) as pool:
            results = list(pool.map(lambda log: trace_unit(log, Path(tmp)), logs))
    totals = dict.fromkeys(('groups', 'groups_ok', 'multi', 'multi_ok', 'unknown'), 0)
    thunk_objects = thunk_ok = same = differ = seq_ok = seq_total = 0
    for r in results:
        seq_ok += r['sequences'][0]
        seq_total += r['sequences'][1]
        if verbose:
            for m in r['sequences'][2]:
                print(f"{r['unit']}: RTTI records\n  object    " + ' '.join(m['object'])
                      + '\n  predicted ' + ' '.join(m['predicted']))
        c = r['check']
        for k in totals:
            totals[k] += c[k]
        if c['thunks']:
            thunk_objects += 1
            thunk_ok += c['thunks']['ok']
        same += r['same_as_build'] is True
        differ += r['same_as_build'] is False
        bad = c['mismatches'] or (c['thunks'] and not c['thunks']['ok'])
        if bad or verbose:
            print(f"{r['unit']}: {c['groups_ok']}/{c['groups']} RTTI groups in rule order"
                  + (f", thunks {'ok' if c['thunks']['ok'] else 'NOT in rule order'}" if c['thunks'] else ''))
            for m in c['mismatches']:
                print('  object   ', ' '.join(m['object']))
                print('  predicted', ' '.join(m['predicted']))
    print(f"{len(results)} units; {totals['groups_ok']} of {totals['groups']} RTTI groups in rule order "
          f"({totals['multi_ok']} of {totals['multi']} with two or more classes); "
          f"{thunk_ok} of {thunk_objects} objects' thunk orders; {totals['unknown']} groups not traced")
    print(f'{seq_ok} of {seq_total} RTTI batches with every ??_R0..??_R4 record where the rule puts it')
    print(f'traced objects with the build objects\' COMDAT order: {same} of {same + differ}')
    ok = (totals['groups_ok'] == totals['groups'] and thunk_ok == thunk_objects and not differ
          and seq_ok == seq_total)
    return 0 if ok else 1


# --- the linked exe ---

MAP_LINE = re.compile(r'^\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})\s+(?:f\s+)?(?:i\s+)?(\S+)\s*$')


def map_symbols(path: Path) -> list[tuple[str, int, str]]:
    """(symbol, VA, object) of each public in a LINK map."""
    out = []
    for line in path.read_text(encoding='latin-1').splitlines():
        m = MAP_LINE.match(line)
        if m:
            out.append((m.group(1), int(m.group(2), 16), m.group(3)))
    return out


def retail_rtti(analysis: Path) -> dict[str, int]:
    """Retail VAs of each class's type descriptor (??_R0), hierarchy (??_R3) and single locator (??_R4)."""
    out = {}
    for c in json.loads((analysis / 'rtti_classes.json').read_text()):
        name = c['name']
        if c.get('type_descriptor_va'):
            out[f'??_R0{c["decorated"][1:]}@8'] = int(c['type_descriptor_va'], 16)
        if c.get('class_hierarchy_va'):
            out[f'??_R3{name}@@8'] = int(c['class_hierarchy_va'], 16)
        cols = c.get('complete_object_locator_vas') or []
        if len(cols) == 1:
            out[f'??_R4{name}@@6B@'] = int(cols[0], 16)
    return out


def exe_report(build: Path, analysis: Path, verbose: bool) -> int:
    from mcm2tool.coff import CoffObject
    symbols = map_symbols(build / 'mcm2.map')
    retail = retail_rtti(analysis)
    by_object: dict[str, list[tuple[int, str]]] = {}
    for sym, va, obj in symbols:
        if sym.startswith(('??_R0', '??_R3', '??_R4')):
            by_object.setdefault(obj, []).append((va, sym))
    objects = {p.name.lower(): p for p in (build / 'objects').rglob('*.obj')}
    kept = kept_total = 0
    pairs = pairs_agree = objects_compared = objects_agree = 0
    for obj, rows in sorted(by_object.items()):
        path = objects.get(obj.lower())
        if path:
            section_order = [s for _, s in comdat_symbols(CoffObject(path))]
            for kind in ('??_R0', '??_R3', '??_R4'):
                linked = [s for _, s in sorted(rows) if s.startswith(kind)]
                in_obj = [s for s in section_order if s in set(linked)]
                kept_total += 1
                kept += linked == in_obj
        for kind in ('??_R0', '??_R3', '??_R4'):
            seq = [(va, retail[s], s) for va, s in sorted(rows) if s.startswith(kind) and s in retail]
            if len(seq) < 2:
                continue
            objects_compared += 1
            agree = [a[1] < b[1] for a, b in zip(seq, seq[1:])]
            pairs += len(agree)
            pairs_agree += sum(agree)
            objects_agree += all(agree)
            if verbose and not all(agree):
                print(f'{obj} {kind}: built order ' + ' '.join(s for *_, s in seq))
                print(f'{" " * len(obj)} {" " * len(kind)}  retail order ' +
                      ' '.join(s for *_, s in sorted(seq, key=lambda t: t[1])))
    consistent, checked = retail_consistency(objects, by_object, retail, verbose)
    print(f'linked exe keeps the object order: {kept} of {kept_total} (object, record kind) runs')
    print(f'retail agrees with the built order: {objects_agree} of {objects_compared} (object, record kind) runs; '
          f'{pairs_agree} of {pairs} adjacent pairs')
    print(f'retail is consistent with the rule given its own class order: {consistent} of {checked} '
          'RTTI batches with two or more classes')
    return 0


def retail_consistency(objects: dict, by_object: dict, retail: dict[str, int], verbose: bool) -> tuple[int, int]:
    """Check retail's base-record placement against the rule, taking retail's own class order.

    For each batch of the built object with two or more classes whose locators retail
    binds, the front end's order is read back from retail (the last class in retail
    comes first in the front end) and the batch is predicted from the built object's
    relocations. The prediction's ??_R0 records, and its ??_R3/??_R4 records, must then
    rise in retail's addresses. Only records this object contributes to the link are used.
    """
    from mcm2tool.coff import CoffObject
    ok = total = 0
    for name, path in sorted(objects.items()):
        mine = {s for _, s in by_object.get(name, [])}
        if not mine:
            continue
        rows = comdat_rows(CoffObject(path))
        done: set[str] = set()
        for batch in rtti_batches(rows):
            classes = unique(c for c in map(r4_class, batch) if c)
            col = {c: f'??_R4{c}@@6B@' for c in classes}
            if len(classes) > 1 and all(col[c] in retail and col[c] in mine for c in classes):
                index = {c: -retail[col[c]] for c in classes}
                predicted = [x for x in predict_batch(classes, index, rows, done) if x in retail and x in mine]
                runs = [[retail[x] for x in predicted if x.startswith('??_R0')],
                        [retail[x] for x in predicted if x.startswith(('??_R3', '??_R4'))]]
                good = all(a < b for run in runs for a, b in zip(run, run[1:]))
                total += 1
                ok += good
                if verbose and not good:
                    print(f'{name}: retail places a base record where the rule does not: ' + ' '.join(predicted))
            done.update(batch)
    return ok, total


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('units', nargs='*')
    ap.add_argument('--build', type=Path)
    ap.add_argument('--keys', nargs=2, metavar=('BUILD', 'UNIT'))
    ap.add_argument('--exe', type=Path, metavar='BUILD')
    ap.add_argument('--analysis', type=Path, default=ROOT / 'analysis')
    ap.add_argument('--jobs', type=int, default=4)
    ap.add_argument('-v', '--verbose', action='store_true')
    args = ap.parse_args(argv)
    if args.keys:
        logs = unit_logs(Path(args.keys[0]), [args.keys[1]])
        if not logs:
            ap.error('no such unit in the build')
        with tempfile.TemporaryDirectory(prefix='mcm2-comdat-') as tmp:
            r = trace_unit(logs[0], Path(tmp))
        for row in r['fe']:
            print('walk %d  key 0x%04x  record 0x%08x  %s' % (row['walk'], row['key'], row['record'], row['cls']))
        return 0
    if args.exe:
        return exe_report(args.exe, args.analysis, args.verbose)
    if args.build:
        return run_build(args.build, args.units, args.jobs, args.verbose)
    ap.error('give --build, --keys or --exe')


if __name__ == '__main__':
    sys.exit(main())
