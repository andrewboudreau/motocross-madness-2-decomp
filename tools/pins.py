#!/usr/bin/env python3
"""List, check and repin the object and function pins in tests/pins.json.

usage:
  PYTHONPATH=. python tools/pins.py --list   [KEY|GLOB ...] [--for PATH ...] [--test MODULE ...] [--json]
  PYTHONPATH=. python tools/pins.py --check  [KEY|GLOB ...] [--for PATH ...] [--test MODULE ...]
                                             [--second-root] [--jobs N]
  PYTHONPATH=. python tools/pins.py --update [KEY|GLOB ...] [--for PATH ...] [--test MODULE ...]
                                             [--covers PATH ...] [--one-root] [--jobs N]

Every pinned value lives in tests/pins.json under a key `group:item`, with the
compiled sources it covers and the test modules that check it
(mcm2tool/pin_registry.py describes the format). Without a selection every
key is selected. A KEY is an exact key or an fnmatch glob (`'resolved:*Bike*'`;
quote it, keys hold `?`, `@` and `$`). --for PATH selects the keys whose covered
sources are PATH or include it (through mcm2tool/include_graph.py, so a header
selects its includers' pins), which is how a unit move or a header edit finds
exactly the pins it touches. --test MODULE selects the keys a module checks.

--check and --update compute the values the way the tests do, by running the
test modules of the selected keys (at most --jobs at a time, default 3) with
MCM2_PIN_RECORD set: check_pin then records each value instead of comparing it,
so one changed pin does not hide the next. Both need VC6_ROOT; most pinning
tests also need MCM2_EXE and skip without it, which leaves their keys
unchecked. --check reports every selected key as ok, CHANGED, CONFLICT (two
tests compute different values for one key), PATH (the value differs in a
copy of the tree at another root; with --second-root) or MISSING (no test
computed it: the reason is the module's skip or failure line), and exits 1
unless all are ok.

--update writes the changed values and prints `key: old -> new`. It also runs
the modules in a copy of the tree at another root (the tracked and untracked
files plus analysis/, in a temporary directory) and refuses any value that
differs there: a pin may not depend on the checkout path, so a value
recomputed in a worktree is the value main computes. --one-root skips that
copy. A key some module computes but tests/pins.json lacks is added only when
the module is named with --test (with --covers for its covered sources); keys
its test lists miss are added to them. --update exits 1 when a selected key
could not be written or a module failed.
"""
from __future__ import annotations

import argparse
import json
import os
import shutil
import stat
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass, field
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))

from mcm2tool import pin_registry as reg  # noqa: E402

SUMMARY_PREFIXES = ('FAILED', 'ERROR', 'SKIPPED')


@dataclass
class ModuleRun:
    module: str
    root: Path
    returncode: int = 0
    summary: str = ''
    reasons: list[str] = field(default_factory=list)
    records: list[dict] = field(default_factory=list)

    def describe(self) -> str:
        if self.returncode == 0 and not self.reasons:
            return f'{self.module} passed without computing it'
        state = 'failed' if self.returncode else 'ran'
        reason = '; '.join(self.reasons[:2]) or self.summary or f'exit {self.returncode}'
        return f'{self.module} {state}: {reason}'


# ---------------------------------------------------------------- selection

def select(data: dict, patterns=(), paths=(), modules=(), root: Path = ROOT) -> tuple[list[str], list[str]]:
    """(selected keys, problems). No selector selects every key."""
    problems: list[str] = []
    if not patterns and not paths and not modules:
        return sorted(data['pins']), problems
    chosen: set[str] = set()
    if patterns:
        hits, unmatched = reg.match_keys(data, patterns)
        chosen.update(hits)
        problems.extend(f'{p}: no such pin' for p in unmatched)
    if paths:
        found = reg.keys_for_paths(data, paths, root)
        chosen.update(found)
        covered = {p for hits in found.values() for p in hits}
        problems.extend(f'{p}: no pin covers it' for p in sorted({reg.normal_path(p, root) for p in paths})
                        if p not in covered)
    if modules:
        wanted = {reg.normal_path(m, root) for m in modules}
        chosen.update(k for k, e in data['pins'].items() if wanted & set(e.get('tests', [])))
    return sorted(chosen), problems


def modules_of(data: dict, keys, extra=()) -> list[str]:
    out = {m for k in keys for m in data['pins'][k].get('tests', [])}
    out.update(extra)
    return sorted(out)


# ---------------------------------------------------------------- running

def run_module(module: str, root: Path, record_dir: Path, tag: str) -> ModuleRun:
    record = record_dir / f'{tag}-{Path(module).stem}.jsonl'
    record.write_text('', encoding='utf-8')
    env = dict(os.environ, PYTHONPATH=str(root))
    env[reg.RECORD_ENV] = str(record)
    env.pop(reg.REGISTRY_ENV, None)
    result = subprocess.run([sys.executable, '-m', 'pytest', '-q', '-p', 'no:cacheprovider', '-rfEs', module],
                            cwd=root, env=env, capture_output=True, text=True, encoding='utf-8', errors='replace')
    lines = [line.strip() for line in (result.stdout + result.stderr).splitlines() if line.strip()]
    run = ModuleRun(module, root, result.returncode)
    run.summary = lines[-1] if lines else ''
    run.reasons = [line for line in lines if line.startswith(SUMMARY_PREFIXES)]
    if result.returncode and not run.reasons:
        run.reasons = lines[-3:]
    run.records = reg.read_records(record)
    return run


def run_modules(jobs: list[tuple[str, Path, str]], workers: int, record_dir: Path,
                progress=None) -> list[ModuleRun]:
    """Run (module, root, tag) jobs, `workers` at a time."""
    def one(job):
        run = run_module(job[0], job[1], record_dir, job[2])
        if progress:
            progress(job, run)
        return run
    with ThreadPoolExecutor(max(1, workers)) as pool:
        return list(pool.map(one, jobs))


def tree_files(root: Path) -> list[str]:
    """The tracked and untracked (unignored) files of the checkout, plus analysis/ (generated inputs)."""
    try:
        listed = subprocess.run(['git', 'ls-files', '-z', '--cached', '--others', '--exclude-standard'],
                                cwd=root, capture_output=True, check=True).stdout.decode('utf-8')
        names = [n for n in listed.split('\0') if n]
    except (OSError, subprocess.CalledProcessError):
        names = []
        for base, dirs, files in os.walk(root):
            dirs[:] = [d for d in dirs if d not in ('.git', 'work', '__pycache__')]
            names += [Path(base, f).relative_to(root).as_posix() for f in files]
    analysis = root / 'analysis'
    if analysis.is_dir():
        names += [p.relative_to(root).as_posix() for p in analysis.rglob('*') if p.is_file()]
    return sorted({n for n in names if (root / n).is_file()})


def copy_tree(root: Path, dest: Path) -> Path:
    for name in tree_files(root):
        target = dest / name
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(root / name, target)
    return dest


def remove_tree(path: Path) -> None:
    def unlock(function, name, _):
        os.chmod(name, stat.S_IWRITE)
        function(name)
    shutil.rmtree(path, onerror=unlock)


# ---------------------------------------------------------------- verdicts

def collate(runs: list[ModuleRun]) -> dict[str, dict[str, list]]:
    """{key: {module: [values in check order]}}."""
    out: dict[str, dict[str, list]] = {}
    for run in runs:
        for line in run.records:
            out.setdefault(line['key'], {}).setdefault(line.get('module') or run.module, []).append(line['value'])
    return out


def agreed(values: dict[str, list]) -> tuple[object, bool]:
    """(the value, whether every check of every module computed it)."""
    flat = [v for vs in values.values() for v in vs]
    first = flat[0]
    return first, all(v == first for v in flat)


def short(value) -> str:
    return json.dumps(value, ensure_ascii=False)


@dataclass
class Computed:
    here: dict                     # {key: {module: [values]}} computed in the checkout
    there: dict | None             # the same in a copy of the tree at another root, if run
    runs: dict[str, ModuleRun]     # the checkout's module runs
    runs_there: dict[str, ModuleRun]


def missing_reason(data: dict, key: str, runs: dict[str, ModuleRun]) -> str:
    modules = data['pins'][key].get('tests', []) if key in data['pins'] else []
    told = [runs[m].describe() for m in modules if m in runs]
    return '; '.join(told) or 'no test module lists it'


def verdict(data: dict, key: str, computed: Computed) -> tuple[str, str]:
    """(status, detail) for one selected key."""
    here, there = computed.here, computed.there
    if key not in here:
        return 'MISSING', missing_reason(data, key, computed.runs)
    value, same = agreed(here[key])
    if not same:
        parts = [f'{m} computes {", ".join(short(v) for v in vs)}' for m, vs in sorted(here[key].items())]
        return 'CONFLICT', '; '.join(parts)
    if there is not None:
        if key not in there:
            return 'PATH', ('not computed in the copy at another root ('
                            + missing_reason(data, key, computed.runs_there) + ')')
        other, same = agreed(there[key])
        if not same or other != value:
            return 'PATH', f'{short(value)} here, {short(other)} in a copy at another root'
    if key not in data['pins']:
        return 'NEW', short(value)
    if value != data['pins'][key]['value']:
        return 'CHANGED', f'{short(data["pins"][key]["value"])} -> {short(value)}'
    return 'ok', ''


# ---------------------------------------------------------------- commands

def list_pins(data: dict, keys: list[str], as_json: bool) -> None:
    if as_json:
        print(json.dumps({k: data['pins'][k] for k in keys}, indent=2))
        return
    for key in keys:
        entry = data['pins'][key]
        print(key)
        print('    covers ' + (', '.join(entry.get('covers', [])) or '-'))
        print('    tests  ' + (', '.join(entry.get('tests', [])) or '-'))


def compute(modules: list[str], root: Path, jobs: int, second: bool) -> tuple[Computed, list[ModuleRun]]:
    """Run the modules (and, with `second`, again in a copy of the tree)."""
    with tempfile.TemporaryDirectory(prefix='mcm2-pins-') as scratch:
        scratch = Path(scratch)
        work = [(m, root, 'here') for m in modules]
        alt = None
        if second:
            alt = copy_tree(root, scratch / 'tree')
            work += [(m, alt, 'there') for m in modules]
        records = scratch / 'records'
        records.mkdir()

        def progress(job, run):
            where = 'second root' if job[2] == 'there' else 'here'
            print(f'  ran {job[0]} ({where}): {run.summary}', file=sys.stderr, flush=True)
        print(f'running {len(modules)} test module(s)' + (' at two roots' if second else '')
              + f', {jobs} at a time', file=sys.stderr, flush=True)
        runs = run_modules(work, jobs, records, progress)
        if alt is not None:
            try:
                remove_tree(alt)
            except OSError:
                pass
    computed = Computed(here=collate([r for r in runs if r.root == root]),
                        there=collate([r for r in runs if r.root != root]) if second else None,
                        runs={r.module: r for r in runs if r.root == root},
                        runs_there={r.module: r for r in runs if r.root != root})
    return computed, runs


def listing_notes(data: dict, keys: list[str], computed: Computed) -> list[str]:
    """Where a key's `tests` disagree with the modules that computed it (--update fixes the first kind)."""
    notes = []
    for key in keys:
        if key not in data['pins'] or key not in computed.here:
            continue
        listed = data['pins'][key].get('tests', [])
        for module in sorted(set(computed.here[key]) - set(listed)):
            notes.append(f'{key}: {module} computes it but is not in its tests')
        for module in listed:
            run = computed.runs.get(module)
            if run is not None and run.returncode == 0 and not run.reasons and module not in computed.here[key]:
                notes.append(f'{key}: {module} is in its tests but passed without computing it')
    return notes


def require_compiler() -> str | None:
    vc6 = os.environ.get('VC6_ROOT')
    if not vc6 or not Path(vc6).is_dir():
        return 'VC6_ROOT must name the VC6 SP3 root: the pins are computed by compiling'
    return None


def main(argv=None, root: Path = ROOT) -> int:
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0],
                                 formatter_class=argparse.RawDescriptionHelpFormatter, epilog=__doc__)
    mode = ap.add_mutually_exclusive_group(required=True)
    mode.add_argument('--list', action='store_true')
    mode.add_argument('--check', action='store_true')
    mode.add_argument('--update', action='store_true')
    ap.add_argument('keys', nargs='*', metavar='KEY', help='exact keys or fnmatch globs')
    ap.add_argument('--for', dest='paths', nargs='+', default=[], metavar='PATH',
                    help='keys covering these sources, or sources that include them')
    ap.add_argument('--test', dest='modules', nargs='+', default=[], metavar='MODULE',
                    help='keys these test modules check (and, with --update, new keys they compute)')
    ap.add_argument('--covers', nargs='+', default=[], metavar='PATH', help='covered sources of new keys')
    ap.add_argument('--jobs', type=int, default=3)
    ap.add_argument('--second-root', action='store_true', help='--check: also compute in a copy at another root')
    ap.add_argument('--one-root', action='store_true', help='--update: skip the copy at another root')
    ap.add_argument('--json', action='store_true', help='--list: print the entries as JSON')
    ap.add_argument('--registry', type=Path, help=argparse.SUPPRESS)
    args = ap.parse_args(argv)

    path = args.registry or root / 'tests' / 'pins.json'
    data = reg.load(path)
    keys, problems = select(data, args.keys, args.paths, args.modules, root)
    for problem in problems:
        print(f'warning: {problem}', file=sys.stderr)
    if args.list:
        list_pins(data, keys, args.json)
        return 0
    missing = require_compiler()
    if missing:
        print(f'error: {missing}', file=sys.stderr)
        return 2
    if not os.environ.get('MCM2_EXE'):
        print('warning: MCM2_EXE is not set; tests that need the retail image skip and leave their pins'
              ' unchecked', file=sys.stderr)
    named = [reg.normal_path(m, root) for m in args.modules]
    modules = modules_of(data, keys, named)
    if not modules:
        print('nothing to run: no test module checks the selected keys', file=sys.stderr)
        return 1 if keys else 0
    second = args.second_root if args.check else not args.one_root
    computed, all_runs = compute(modules, root, args.jobs, second)
    here = computed.here
    if args.update:
        new_keys = sorted(k for k, by in here.items() if k not in data['pins'] and set(by) & set(named))
        keys = sorted(set(keys) | set(new_keys))
    results = {key: verdict(data, key, computed) for key in keys}
    failed = [r for r in all_runs if r.returncode]

    def report_failures():
        for run in failed:
            where = '' if run.root == root else ' (second root)'
            print(f'module failed{where}: {run.describe()}')

    if args.check:
        counts: dict[str, int] = {}
        for key, (status, detail) in results.items():
            counts[status] = counts.get(status, 0) + 1
            print(f'{status:8} {key}' + (f': {detail}' if detail else ''))
        for note in listing_notes(data, keys, computed):
            print(f'note: {note}')
        print(', '.join(f'{n} {s}' for s, n in sorted(counts.items())) + f' of {len(keys)} pins')
        report_failures()
        return 0 if all(s == 'ok' for s, _ in results.values()) else 1

    changed = 0
    refused = 0
    for key, (status, detail) in results.items():
        if status in ('MISSING', 'CONFLICT', 'PATH'):
            print(f'not updated: {key}: {status}: {detail}')
            refused += 1
            continue
        value, _ = agreed(here[key])
        modules_now = sorted(here[key])
        if status == 'NEW':
            group = reg.group_of(key)
            if group not in data.get('groups', {}):
                print(f'not added: {key}: describe group {group!r} under "groups" in {path.name} first')
                refused += 1
                continue
            data['pins'][key] = {'covers': sorted(reg.normal_path(p, root) for p in args.covers),
                                 'tests': modules_now, 'value': value}
            print(f'{key}: new -> {short(value)}')
            changed += 1
            continue
        entry = data['pins'][key]
        if status == 'CHANGED':
            print(f'{key}: {short(entry["value"])} -> {short(value)}')
            entry['value'] = value
            changed += 1
        listed = entry.setdefault('tests', [])
        extra = [m for m in modules_now if m not in listed]
        if extra:
            entry['tests'] = sorted(listed + extra)
            print(f'{key}: tests += {", ".join(extra)}')
            changed += 1
    if changed:
        reg.save(data, path)
    print(f'{changed} change(s) written to {path.name}; {refused} key(s) not updated; '
          f'{len(keys) - refused} of {len(keys)} pins current')
    report_failures()
    return 1 if refused or failed else 0


if __name__ == '__main__':
    sys.exit(main())
