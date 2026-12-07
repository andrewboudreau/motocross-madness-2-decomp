#!/usr/bin/env python3
"""Move the `{` of each function definition onto its own line (ROADMAP W5 S4).

usage: PYTHONPATH=. python tools/brace_own_line.py [--apply] [--exclude NAME ...] [--exclude-from FILE]
                                                    [--report] [--json FILE] [PATH ...]

Without PATHs it takes every tracked C/C++ file under src/; a PATH may be a
directory. The braces are the ones the style lint's `brace-same-line` rule
counts (tools/style_lint.py signature_line_braces): a function, member function
or constructor body whose `{` follows the signature on its line while the body
goes on to later lines. The `{` goes to a line of its own, indented like the
first line of the signature; what followed it on its line (a comment) stays
after it, and the signature line loses the spaces before it:

  int Engine::Tick(float dt) {        ->  int Engine::Tick(float dt)
                                          {
  Engine::Engine(int flags)               Engine::Engine(int flags)
      : GameObject(flags) {  // root  ->      : GameObject(flags)
                                          {  // root

A one-line body (`int Get() { return a; }`) stays as it is, as do control,
class and namespace braces. An --exclude NAME is a repository path, a directory
or a bare file name (every file of that name); --exclude-from reads names from a
file, one per line (`#` starts a comment).

Before a file is written the tool checks that its tokens are unchanged
(tools/token_equiv.py compare_text) and that a second run finds nothing more to
move; a file that fails is not written, and the tool exits 1. Without --apply it
lists the totals and exits 0; with --apply it rewrites the files, each line
keeping its own ending. Every brace adds one line after the signature line:
--json records those lines per file (`inserted_after`, old numbering), so line
numbers quoted elsewhere can be mapped (old N -> N + the count of entries
below N).
"""
from __future__ import annotations

import argparse
import json
import re
import sys
from collections import Counter
from dataclasses import dataclass
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))

from tools import style_lint  # noqa: E402
from tools.token_equiv import compare_text  # noqa: E402

INDENT = re.compile(r'[ \t]*')


@dataclass(frozen=True)
class Edit:
    line: int           # the signature line holding the `{`
    column: int         # the `{`
    indent: str         # the new brace line's indentation
    shape: str


def shape_of(brace: style_lint.SignatureBrace, code_line: str, raw_line: str) -> str:
    """A label for the report: the signature's form and what follows the `{`."""
    parts = []
    signature = ' '.join(brace.signature.split())
    if brace.head_line != brace.line:
        parts.append('multi-line signature')
    if re.search(r'\)\s*:(?!:)', signature) or signature.startswith(':'):
        parts.append('initializer list')
    if re.search(r'\bconst$', signature):
        parts.append('const')
    if re.search(r'\bthrow\s*\([^()]*\)$', signature):
        parts.append('throw()')
    after_code = code_line[brace.column + 1:].strip()
    if after_code:
        parts.append('code after the brace')
    elif raw_line[brace.column + 1:].strip():
        parts.append('comment after the brace')
    return ', '.join(parts) or 'one-line signature'


def plan_text(text: str) -> list[Edit]:
    """The braces to move in `text` (decoded latin-1; LF or CRLF line endings)."""
    if '\r' in text.replace('\r\n', ''):
        raise ValueError('a carriage return outside a CRLF line ending')
    lexed = style_lint.lex(text)
    rows = text.replace('\r\n', '\n').split('\n')
    edits = []
    for brace in style_lint.signature_line_braces(lexed.code):
        raw = rows[brace.line - 1]
        if raw[brace.column:brace.column + 1] != '{':
            raise ValueError(f'line {brace.line}: no `{{` at column {brace.column + 1}')
        indent = INDENT.match(rows[brace.head_line - 1]).group()
        edits.append(Edit(brace.line, brace.column, indent,
                          shape_of(brace, lexed.code[brace.line - 1], raw)))
    return edits


def apply_edits(text: str, edits: list[Edit]) -> str:
    """`text` with each `{` on a line of its own; every line keeps its ending."""
    rows = text.split('\n')
    by_line: dict[int, list[Edit]] = {}
    for edit in edits:
        by_line.setdefault(edit.line, []).append(edit)
    out = []
    for number, row in enumerate(rows, 1):
        here = by_line.get(number)
        if not here:
            out.append(row)
            continue
        cr = '\r' if row.endswith('\r') else ''
        body = row[:-1] if cr else row
        pieces = []
        for edit in sorted(here, key=lambda e: e.column, reverse=True):
            if body[edit.column:edit.column + 1] != '{':
                raise ValueError(f'line {number}: the line changed since it was planned')
            pieces.insert(0, edit.indent + body[edit.column:])
            body = body[:edit.column].rstrip()
        out.extend(piece + cr for piece in [body] + pieces)
    return '\n'.join(out)


def check_result(path: str, old: str, new: str) -> str | None:
    """Why `new` may not replace `old`, or None: tokens must be equal and a second run idle."""
    result = compare_text(path, old, new)
    if result.status != 'equivalent':
        return f'{path}: tokens changed ({result.difference})'
    again = plan_text(new)
    if again:
        return f'{path}: a second run would still move {len(again)} brace(s) (line {again[0].line})'
    return None


def excluded(rel: str, names: set[str]) -> bool:
    """Whether a repository path matches an --exclude entry (path, directory or bare file name)."""
    if rel in names or Path(rel).name in names:
        return True
    return any(rel.startswith(name.rstrip('/') + '/') for name in names)


def read_excludes(paths: list[str], files: list[Path]) -> set[str]:
    names = {Path(p).as_posix() for p in paths}
    for file in files:
        for line in file.read_text(encoding='utf-8').splitlines():
            line = line.split('#', 1)[0].strip()
            if line:
                names.add(Path(line).as_posix())
    return names


def select_files(root: Path, args: list[str], suffixes=style_lint.SUFFIXES) -> list[str]:
    """Tracked C/C++ sources under src/, narrowed to the PATH arguments (files or directories)."""
    tracked = style_lint.source_files(root)
    if not args:
        return [name for name in tracked if Path(name).suffix.lower() in suffixes]
    out = []
    for arg in args:
        path = Path(arg)
        rel = (path.resolve().relative_to(root.resolve()) if path.is_absolute() else path).as_posix()
        rel = rel.rstrip('/')
        found = [name for name in tracked if name == rel or name.startswith(rel + '/')]
        if not found:
            raise SystemExit(f'{arg}: no tracked C/C++ source under src/')
        out += [name for name in found if Path(name).suffix.lower() in suffixes]
    return list(dict.fromkeys(out))


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0],
                                     formatter_class=argparse.RawDescriptionHelpFormatter, epilog=__doc__)
    parser.add_argument('paths', nargs='*', help='files or directories (default: every source under src/)')
    parser.add_argument('--apply', action='store_true', help='rewrite the files')
    parser.add_argument('--exclude', action='append', default=[], metavar='NAME',
                        help='path, directory or bare file name to leave alone (repeatable)')
    parser.add_argument('--exclude-from', action='append', default=[], type=Path, metavar='FILE',
                        help='file of names to leave alone, one per line')
    parser.add_argument('--report', action='store_true', help='print every brace')
    parser.add_argument('--json', type=Path, help='write the edits and totals to this file')
    parser.add_argument('--root', type=Path, default=ROOT, help=argparse.SUPPRESS)
    args = parser.parse_args(argv)
    root = args.root.resolve()
    names = read_excludes(args.exclude, args.exclude_from)
    shapes: Counter = Counter()
    failures: list[str] = []
    rows = {}
    total = touched = skipped = 0
    for rel in select_files(root, args.paths):
        if excluded(rel, names):
            skipped += 1
            continue
        path = root / rel
        text = path.read_bytes().decode('latin-1')
        edits = plan_text(text)
        if not edits:
            continue
        new = apply_edits(text, edits)
        problem = check_result(rel, text, new)
        if problem:
            failures.append(problem)
            continue
        touched += 1
        total += len(edits)
        shapes.update(edit.shape for edit in edits)
        rows[rel] = {'inserted_after': [edit.line for edit in edits],
                     'shapes': [edit.shape for edit in edits]}
        if args.report:
            for edit in edits:
                print(f'{rel}:{edit.line}: {edit.shape}')
        if args.apply:
            path.write_bytes(new.encode('latin-1'))
    print(f'{"moved" if args.apply else "would move"} {total} braces in {touched} files'
          + (f' ({skipped} files excluded)' if skipped else ''))
    if shapes:
        print('  by shape: ' + ', '.join(f'{n} {shape}' for shape, n in shapes.most_common()))
    if args.json:
        args.json.write_text(json.dumps({'braces': total, 'files': touched, 'excluded': skipped,
                                         'shapes': dict(shapes), 'failures': failures, 'edits': rows},
                                        indent=1) + '\n', encoding='utf-8')
    for failure in failures:
        print(f'not written: {failure}', file=sys.stderr)
    return 1 if failures else 0


if __name__ == '__main__':
    sys.exit(main())
