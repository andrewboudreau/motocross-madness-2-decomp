#!/usr/bin/env python3
"""Write the line numbers passed beside a source file name in decimal (ROADMAP W5 S5).

usage: PYTHONPATH=. python tools/decimal_line_numbers.py [--apply] [--exclude NAME ...] [--exclude-from FILE]
                                                         [--report] [--json FILE] [PATH ...]

The debug allocators take the file and line of their call site:
`new (__FILE__, 78) FileStream(...)`, `DebugFree(p, __FILE__, 17)`. Retail's line numbers
are constants of the original source, so ours are literals, and the developers' own
`__LINE__` printed them in decimal. This tool rewrites a hex literal in that place,
`__FILE__, 0x99f` -> `__FILE__, 2463`, keeping any suffix. A literal is in that place when
it follows a file-name argument and a comma and ends the argument (`)` or `,` comes next).
A file-name argument is `__FILE__`, a string literal naming a .cpp, .c or .h file, or a
macro some tracked source `#define`s as such a string (`#define CC_FILE "D:\\...\\X.cpp"`).
Comments and string contents are not code and are left alone.

Without PATHs it takes every tracked C/C++ file under src/; a PATH may be a directory.
--exclude and --exclude-from work as in tools/brace_own_line.py. Before a file is
written the tool checks that its tokens are equal once integer literals compare by
value (tools/token_equiv.py --values) and that a second run finds nothing more; a file
that fails is not written, and the tool exits 1. Without --apply it lists the totals and
exits 0. Line numbers of the file do not move.
"""
from __future__ import annotations

import argparse
import json
import re
import sys
from dataclasses import dataclass
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))

from tools.brace_own_line import excluded, read_excludes, select_files  # noqa: E402
from tools.token_equiv import EOL, _line_starts, compare_text, integer_value, tokenize  # noqa: E402

FILE_LITERAL = re.compile(r'"[^"\n]*\.(?:cpp|c|h)"', re.I)
HEX = re.compile(r'0[xX][0-9a-fA-F]+')


@dataclass(frozen=True)
class Edit:
    line: int
    column: int
    old: str
    new: str


def file_macros(text: str) -> set[str]:
    """Names this source `#define`s as one string literal naming a source file."""
    tokens = tokenize(text)
    names = set()
    for i, t in enumerate(tokens[:-4]):
        if (t.text == '#' and tokens[i + 1].text == 'define' and tokens[i + 4].text == EOL
                and FILE_LITERAL.fullmatch(tokens[i + 3].text)):
            names.add(tokens[i + 2].text)
    return names


def is_file_argument(text: str, macros: set[str]) -> bool:
    return text == '__FILE__' or text in macros or bool(FILE_LITERAL.fullmatch(text))


def plan_text(text: str, macros: set[str]) -> list[Edit]:
    tokens = tokenize(text)
    starts = _line_starts(text)
    edits = []
    for i in range(len(tokens) - 3):
        if not (is_file_argument(tokens[i].text, macros) and tokens[i + 1].text == ','):
            continue
        literal, after = tokens[i + 2], tokens[i + 3]
        if after.text not in (')', ',') or not HEX.match(literal.text):
            continue
        value = integer_value(literal.text)
        if value is None:
            continue
        offset = starts[literal.line - 1] + literal.column - 1
        if text[offset:offset + len(literal.text)] != literal.text:
            continue                    # split by a backslash-newline: leave it
        digits = HEX.match(literal.text).group(0)
        edits.append(Edit(literal.line, literal.column, literal.text,
                          str(value[0]) + literal.text[len(digits):]))
    return edits


def apply_edits(text: str, edits: list[Edit]) -> str:
    starts = _line_starts(text)
    for edit in sorted(edits, key=lambda e: (e.line, e.column), reverse=True):
        offset = starts[edit.line - 1] + edit.column - 1
        assert text[offset:offset + len(edit.old)] == edit.old
        text = text[:offset] + edit.new + text[offset + len(edit.old):]
    return text


def check_result(path: str, old: str, new: str, macros: set[str]) -> str | None:
    """Why `new` may not replace `old`, or None: values must be equal and a second run idle."""
    result = compare_text(path, old, new, values=True)
    if result.status != 'equivalent':
        return f'{path}: tokens changed ({result.difference})'
    again = plan_text(new, macros)
    if again:
        return f'{path}: a second run would still rewrite {len(again)} literal(s) (line {again[0].line})'
    return None


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0],
                                     formatter_class=argparse.RawDescriptionHelpFormatter, epilog=__doc__)
    parser.add_argument('paths', nargs='*', help='files or directories (default: every source under src/)')
    parser.add_argument('--apply', action='store_true', help='rewrite the files')
    parser.add_argument('--exclude', action='append', default=[], metavar='NAME',
                        help='path, directory or bare file name to leave alone (repeatable)')
    parser.add_argument('--exclude-from', action='append', default=[], type=Path, metavar='FILE',
                        help='file of names to leave alone, one per line')
    parser.add_argument('--report', action='store_true', help='print every literal')
    parser.add_argument('--json', type=Path, help='write the edits and totals to this file')
    parser.add_argument('--root', type=Path, default=ROOT, help=argparse.SUPPRESS)
    args = parser.parse_args(argv)
    root = args.root.resolve()
    names = read_excludes(args.exclude, args.exclude_from)
    macros: set[str] = set()
    for rel in select_files(root, []):
        macros |= file_macros((root / rel).read_bytes().decode('latin-1'))
    failures: list[str] = []
    rows = {}
    total = touched = skipped = 0
    for rel in select_files(root, args.paths):
        if excluded(rel, names):
            skipped += 1
            continue
        path = root / rel
        text = path.read_bytes().decode('latin-1')
        edits = plan_text(text, macros)
        if not edits:
            continue
        new = apply_edits(text, edits)
        problem = check_result(rel, text, new, macros)
        if problem:
            failures.append(problem)
            continue
        touched += 1
        total += len(edits)
        rows[rel] = [{'line': e.line, 'old': e.old, 'new': e.new} for e in edits]
        if args.report:
            for e in edits:
                print(f'{rel}:{e.line}: {e.old} -> {e.new}')
        if args.apply:
            path.write_bytes(new.encode('latin-1'))
    print(f'{"rewrote" if args.apply else "would rewrite"} {total} line numbers in {touched} files'
          + (f' ({skipped} files excluded)' if skipped else ''))
    if args.json:
        args.json.write_text(json.dumps({'literals': total, 'files': touched, 'excluded': skipped,
                                         'file_macros': sorted(macros), 'failures': failures,
                                         'edits': rows}, indent=1) + '\n', encoding='utf-8')
    for failure in failures:
        print(f'not written: {failure}', file=sys.stderr)
    return 1 if failures else 0


if __name__ == '__main__':
    sys.exit(main())
