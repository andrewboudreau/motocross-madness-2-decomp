#!/usr/bin/env python3
"""Spell a literal 0 used as a null pointer `NULL` (ROADMAP W5 S5).

usage: PYTHONPATH=. python tools/null_pointer_constants.py [--apply] [--jobs N] [--vc6-root DIR]
                                                           [--exclude NAME ...] [--exclude-from FILE]
                                                           [--report] [--json FILE] [PATH ...]

The decompiled source writes the null pointer as `0` (`entryList = 0;`, `return 0;` in a
function returning a pointer); the developers' code used `NULL`, which VC6's headers
define as `0` in C++ (STDDEF.H, WINDEF.H), so the object code cannot change. Which zeros
are pointers is a question of types, so the tool asks a compiler: clang-tidy's
`modernize-use-nullptr` check, run on every translation unit with the game build's
include paths (config/game_build.json) and VC6's own headers, reports each null pointer
constant once with the spot it is spelled at. A spot whose token is the literal `0` becomes
`NULL`; anything else it reports (`NULL` already, `0L`, a spot inside a `#define` body,
which other uses may pass integers through) is counted and left alone. Headers are
rewritten once, whichever unit reported them. src/sdk is skipped: it stands in for the
SDK's headers and is not the developers' code.

PATHs (files or directories) narrow the files rewritten; every unit is still parsed, so a
header's spots are found through the units that include it. --exclude and --exclude-from
work as in tools/brace_own_line.py. Before a file is written the tool checks that its token
sequence differs only by `0` -> `NULL` at the reported spots. The object code is proved by
compiling: tools/objproof.py must find every affected unit IDENTICAL. A header or unit can
use the pointer before anything it includes defines NULL; objproof then reports that unit
as an ERROR (C2065, the file and line named): keep `0` in that file (restore it) and rerun. clang-tidy comes from
the `clang-tidy` Python package (or PATH); --vc6-root (default $VC6_ROOT) supplies
VC98/INCLUDE. Without --apply the tool lists the totals and exits 0.
"""
from __future__ import annotations

import argparse
import json
import os
import re
import shutil
import subprocess
import sys
from collections import Counter, defaultdict
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))

from tools import style_lint  # noqa: E402
from tools.brace_own_line import excluded, read_excludes, select_files  # noqa: E402
from tools.token_equiv import _line_starts, tokenize  # noqa: E402

DIAGNOSTIC = re.compile(r'^(?P<path>.+?):(?P<line>\d+):(?P<column>\d+): warning: use nullptr '
                        r'\[modernize-use-nullptr\]', re.M)
CLANG_FLAGS = ['--target=i386-pc-windows-msvc', '-fms-extensions', '-fms-compatibility',
               '-fms-compatibility-version=12', '-fdelayed-template-parsing', '-nostdinc',
               '-D_M_IX86=500', '-D_WIN32', '-DWIN32', '-D_MSC_VER=1200', '-D_X86_',
               '-D_MT', '-D_CPPRTTI', '-D_CPPUNWIND', '-x', 'c++',     # /MT /GR /EHsc
               '-Wno-everything']
SKIPPED_DIRS = ('src/sdk/',)


def clang_tidy() -> str:
    found = shutil.which('clang-tidy')
    if not found:
        raise SystemExit('clang-tidy not found: pip install clang-tidy, or put LLVM on PATH')
    return found


def includes(root: Path) -> list[str]:
    config = json.loads((root / 'config/game_build.json').read_text(encoding='utf-8'))
    return [str((root / p).resolve()) for p in config['includes']]


def run_unit(tidy: str, root: Path, unit: str, vc6_include: str, include_dirs: list[str]) -> str:
    cmd = [tidy, '--quiet', '--checks=-*,modernize-use-nullptr', '--header-filter=.*',
           str(root / unit), '--', *CLANG_FLAGS, '-isystem', vc6_include,
           *[f'-I{d}' for d in include_dirs]]
    result = subprocess.run(cmd, cwd=root, capture_output=True, text=True, encoding='utf-8', errors='replace')
    return result.stdout


def spots(output: str, root: Path) -> set[tuple[str, int, int]]:
    """(repository path, line, column) of each reported null pointer constant inside the repository."""
    out = set()
    base = root.resolve()
    for m in DIAGNOSTIC.finditer(output):
        path = Path(m['path'])
        try:
            rel = path.resolve().relative_to(base).as_posix()
        except ValueError:
            continue                     # a VC6 or SDK header outside the tree
        out.add((rel, int(m['line']), int(m['column'])))
    return out


def plan_text(text: str, wanted: set[tuple[int, int]]) -> tuple[list[tuple[int, int]], Counter]:
    """The (line, column) spots whose token is a plain `0` outside a directive, and why others stay."""
    tokens = {(t.line, t.column): t for t in tokenize(text)}
    edits, kept = [], Counter()
    for spot in sorted(wanted):
        token = tokens.get(spot)
        if token is None:
            kept['no token starts there'] += 1
        elif token.directive != -1:
            kept['inside a directive'] += 1
        elif token.text == 'NULL':
            kept['NULL already'] += 1
        elif token.text != '0':
            kept[f'spelled {token.text}'] += 1
        else:
            edits.append(spot)
    return edits, kept


def apply_edits(text: str, edits: list[tuple[int, int]]) -> str:
    starts = _line_starts(text)
    for line, column in sorted(edits, reverse=True):
        offset = starts[line - 1] + column - 1
        assert text[offset] == '0'
        text = text[:offset] + 'NULL' + text[offset + 1:]
    return text


def check_result(path: str, old: str, new: str, edits: list[tuple[int, int]]) -> str | None:
    """Why `new` may not replace `old`, or None: only the planned zeros may become NULL."""
    old_tokens, new_tokens = tokenize(old), tokenize(new)
    if len(old_tokens) != len(new_tokens):
        return f'{path}: token count changed'
    planned = set(edits)
    for a, b in zip(old_tokens, new_tokens):
        if a.text == b.text:
            continue
        if not (a.text == '0' and b.text == 'NULL' and (a.line, a.column) in planned):
            return f'{path}:{a.line}:{a.column}: {a.text!r} became {b.text!r}'
    return None


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0],
                                     formatter_class=argparse.RawDescriptionHelpFormatter, epilog=__doc__)
    parser.add_argument('paths', nargs='*', help='files or directories to rewrite (default: every source under src/)')
    parser.add_argument('--apply', action='store_true', help='rewrite the files')
    parser.add_argument('--jobs', type=int, default=4, help='clang-tidy processes at once (default 4)')
    parser.add_argument('--vc6-root', default=os.environ.get('VC6_ROOT'), help='VC6 install (default $VC6_ROOT)')
    parser.add_argument('--exclude', action='append', default=[], metavar='NAME',
                        help='path, directory or bare file name to leave alone (repeatable)')
    parser.add_argument('--exclude-from', action='append', default=[], type=Path, metavar='FILE',
                        help='file of names to leave alone, one per line')
    parser.add_argument('--report', action='store_true', help='print every spot')
    parser.add_argument('--json', type=Path, help='write the edits and totals to this file')
    parser.add_argument('--root', type=Path, default=ROOT, help=argparse.SUPPRESS)
    args = parser.parse_args(argv)
    if not args.vc6_root:
        raise SystemExit('VC6_ROOT is not set (VC98/INCLUDE supplies the headers)')
    vc6_include = str(Path(args.vc6_root) / 'VC98' / 'INCLUDE')
    root = args.root.resolve()
    tidy = clang_tidy()
    include_dirs = includes(root)
    units = [rel for rel in select_files(root, []) if rel.endswith('.cpp')]
    found: dict[str, set[tuple[int, int]]] = defaultdict(set)
    with ThreadPoolExecutor(max_workers=max(1, args.jobs)) as pool:
        for output in pool.map(lambda u: run_unit(tidy, root, u, vc6_include, include_dirs), units):
            for rel, line, column in spots(output, root):
                found[rel].add((line, column))
    names = read_excludes(args.exclude, args.exclude_from)
    wanted = set(select_files(root, args.paths, suffixes=style_lint.SUFFIXES))
    kept_total: Counter = Counter()
    failures: list[str] = []
    rows = {}
    total = touched = skipped = 0
    for rel in sorted(found):
        if rel not in wanted:
            continue
        if rel.startswith(SKIPPED_DIRS) or excluded(rel, names):
            skipped += 1
            continue
        path = root / rel
        text = path.read_bytes().decode('latin-1')
        edits, kept = plan_text(text, found[rel])
        kept_total.update(kept)
        if not edits:
            continue
        new = apply_edits(text, edits)
        problem = check_result(rel, text, new, edits)
        if problem:
            failures.append(problem)
            continue
        touched += 1
        total += len(edits)
        rows[rel] = [list(spot) for spot in edits]
        if args.report:
            for line, column in edits:
                print(f'{rel}:{line}:{column}: 0 -> NULL')
        if args.apply:
            path.write_bytes(new.encode('latin-1'))
    print(f'{len(units)} units parsed; {"rewrote" if args.apply else "would rewrite"} {total} null pointer '
          f'constants in {touched} files' + (f' ({skipped} files skipped)' if skipped else ''))
    if kept_total:
        print('  left alone: ' + ', '.join(f'{n} {why}' for why, n in kept_total.most_common()))
    if args.json:
        args.json.write_text(json.dumps({'units': len(units), 'constants': total, 'files': touched,
                                         'skipped': skipped, 'left_alone': dict(kept_total),
                                         'failures': failures, 'edits': rows}, indent=1) + '\n',
                             encoding='utf-8')
    for failure in failures:
        print(f'not written: {failure}', file=sys.stderr)
    return 1 if failures else 0


if __name__ == '__main__':
    sys.exit(main())
