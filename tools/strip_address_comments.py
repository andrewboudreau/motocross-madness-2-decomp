#!/usr/bin/env python3
"""Remove retail-address comments whose address a binding already holds (ROADMAP W5 S1).

usage: PYTHONPATH=. python tools/strip_address_comments.py [--apply] [--exclude PATH ...]
                                                            [--report] [PATH ...]

Without PATHs it takes every tracked C/C++ file under src/. Three comment shapes
qualify:

  // 0x00404de0                      a whole line holding only the address
  // 0x004e9ba0: keeps the archive   a whole line opening with the address; the
                                     text stays, its first letter capitalised
  void Ack(short sequence);  // 0x004acca0
                                     a trailing comment holding only the address
  void Ack(short sequence);  // 0x004acca0: acks it
                                     a trailing comment opening with the address
                                     and `:` or `;`; the text stays as written

and only when the address is bound to what the comment is about. The subject of
a whole-line comment is the first code line after its comment block (no blank
line in between); the subject of a trailing comment is its own line. Some
`*.bindings.json` under src/ must map the address to a symbol that the subject
line names (or a calibration case in tools/run_calibration.py, which the linked
census reads the same way): `Scope::Name` (or `Name` on a line without `::`) for a member,
`Scope::Scope`/`~Scope` for constructors and destructors, the plain name for
free functions and data. Everything else stays: ranges, prose that mentions an
address, addresses of other functions, and lines whose subject is ambiguous.

Without --apply it lists what would change and exits 0. With --apply it rewrites
the files in place (line endings kept). Prove the result with
`PYTHONPATH=. python tools/token_equiv.py`; comments are the only change.
"""
from __future__ import annotations

import argparse
import ast
import json
import re
import subprocess
import sys
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

ADDR = r'0x(?:00)?[4-6][0-9a-fA-F]{5}'
ONLY = re.compile(r'^(?P<indent>\s*)//\s*(?P<va>' + ADDR + r')\s*[.:]?\s*$')
LEAD = re.compile(r'^(?P<indent>\s*)//\s*(?P<va>' + ADDR + r')\s*[:.]\s+(?P<text>\S.*)$')
TRAIL = re.compile(r'^(?P<code>.*?\S)(?P<gap>\s*)//\s*(?P<va>' + ADDR + r')\s*[.:]?\s*$')
TRAIL_LEAD = re.compile(r'^(?P<code>.*?\S)(?P<gap>\s*)//\s*(?P<va>' + ADDR + r')\s*[:;]\s+(?P<text>\S.*)$')
IDENT = r'[A-Za-z_][A-Za-z0-9_]*'


def calibration_cases(root: Path = ROOT) -> list[tuple[str, str]]:
    """(symbol, target_va) of every calibration case in tools/run_calibration.py."""
    path = root / 'tools/run_calibration.py'
    if not path.is_file():
        return []
    out = []
    for node in ast.parse(path.read_text(encoding='utf-8')).body:
        if isinstance(node, ast.Assign) and any(isinstance(t, ast.Name) and t.id == 'CASES'
                                                for t in node.targets):
            for case in ast.literal_eval(node.value):
                if case.get('symbol') and case.get('target_va'):
                    out.append((case['symbol'], case['target_va']))
    return out


def load_bindings(root: Path = ROOT) -> dict[int, set[str]]:
    """Retail VA -> the mangled symbols the src bindings and calibration cases bind to it."""
    by_va: dict[int, set[str]] = defaultdict(set)
    for symbol, value in calibration_cases(root):
        try:
            by_va[int(value, 16)].add(symbol)
        except (TypeError, ValueError):
            continue
    for path in sorted((root / 'src').rglob('*.bindings.json')):
        try:
            data = json.loads(path.read_text(encoding='utf-8'))
        except ValueError:
            continue
        for symbol, value in data.items():
            try:
                by_va[int(value, 16)].add(symbol)
            except (TypeError, ValueError):
                continue
    return by_va


def symbol_names(symbol: str) -> list[tuple[str | None, str]]:
    """(scope, name) pairs a source line may use for a mangled symbol."""
    if symbol.startswith('??_') or symbol.startswith('_$') or symbol.startswith('__'):
        return []
    if re.match(r'^\?\?[0-9A-Z]@', symbol):
        return [(None, 'operator')]
    match = re.match(r'^\?\?([0-9A-Z])(' + IDENT + r')@', symbol)
    if match:
        code, scope = match.groups()
        if code == '0':
            return [(scope, scope)]
        if code == '1':
            return [(scope, '~' + scope)]
        return [(scope, 'operator')]
    match = re.match(r'^\?(' + IDENT + r')@(?:(' + IDENT + r')@)?', symbol)
    if match:
        name, scope = match.groups()
        return [(scope, name)]
    match = re.match(r'^_(' + IDENT + r')(?:@\d+)?$', symbol)
    if match:
        return [(None, match.group(1))]
    return []


def names_subject(line: str, scope: str | None, name: str) -> bool:
    """Whether a code line declares or defines `name` (of `scope`)."""
    code = line.split('//', 1)[0]
    if name == 'operator':
        return bool(re.search(r'\boperator\b', code)) and (
            scope is None or f'{scope}::operator' in code or '::' not in code)
    escaped = re.escape(name)
    if name.startswith('~'):
        pattern = r'(?<![A-Za-z0-9_])' + escaped + r'\s*\('
    else:
        pattern = r'\b' + escaped + r'\b'
    if scope and re.search(r'\b' + re.escape(scope) + r'\s*::\s*' + pattern, code):
        return True
    if not re.search(pattern, code):
        return False
    before = re.split(pattern, code, maxsplit=1)[0]
    return '::' not in before


def bound_to(va: int, line: str, by_va: dict[int, set[str]]) -> bool:
    return any(names_subject(line, scope, name)
               for symbol in by_va.get(va, ())
               for scope, name in symbol_names(symbol))


def is_comment_line(line: str) -> bool:
    return line.lstrip().startswith('//')


def code_lines(lines: list[str]) -> list[bool]:
    """Whether each line is outside /* */ comments (a line inside one is never edited)."""
    outside = []
    inside = False
    for line in lines:
        outside.append(not inside)
        text = re.sub(r'"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'', '""', line)
        text = text.split('//', 1)[0] if not inside else text
        pos = 0
        while True:
            if inside:
                end = text.find('*/', pos)
                if end < 0:
                    break
                inside, pos = False, end + 2
            else:
                start = text.find('/*', pos)
                if start < 0:
                    break
                inside, pos = True, start + 2
    return outside


def subject_after(lines: list[str], index: int) -> str | None:
    """The first code line after the comment block holding line `index`."""
    j = index + 1
    while j < len(lines) and is_comment_line(lines[j]):
        j += 1
    if j >= len(lines) or not lines[j].strip():
        return None
    return lines[j]


def declaration(lines: list[str], index: int, code: str) -> str:
    """The declaration ending on line `index`: earlier lines join while they continue it."""
    parts = [code]
    j = index - 1
    while j >= 0 and len(parts) < 8:
        prev = lines[j].split('//', 1)[0].rstrip()
        if not prev or prev.endswith((';', '{', '}', ':')) or prev.lstrip().startswith('#'):
            break
        parts.insert(0, prev)
        j -= 1
    return ' '.join(parts)


# First words that are code, not English: C runtime calls, calling conventions,
# `operator`, the vtable pointer and the type keywords that do not double as
# English words. A comment that opens with one keeps it lowercase.
CODE_WORDS = frozenset("""
    qsort printf sprintf wvsprintf vsprintf fprintf memcpy memset memmove memcmp strcpy strncpy
    strcat strcmp stricmp strncmp strlen malloc calloc realloc fopen fclose fread fwrite
    fseek ftell atexit sqrt fabs atan2 rand srand operator thiscall cdecl stdcall
    fastcall vptr vfptr void int char unsigned bool
""".split())
# Single letters and short names the comments use as variables (`out = v * m`).
VARIABLE_WORDS = frozenset('x y z b i j n out v p q m'.split())


def capitalise(text: str) -> str:
    """Capitalise a sentence's first word unless it reads as code (`out = ...`, `x->y`, `qsort`)."""
    match = re.match(r'([a-z][a-z0-9]*)(.?)', text)
    if not match:
        return text
    word, follow = match.groups()
    rest = text[len(word):].lstrip()
    hyphenated = follow == '-' and re.match(r'-[a-z]', text[len(word):])
    if follow in ('_', '(', '[', '.', '-', '>') and not hyphenated:
        return text                                   # foo(, foo_bar, a->b, x.y, v[0]
    if re.match(r'[A-Za-z0-9_]', follow or ' '):
        return text                                   # camelCase or a longer identifier
    if rest[:1] in ('=', '[') or word in CODE_WORDS or (word in VARIABLE_WORDS and not hyphenated):
        return text
    if word == 'a' and re.match(r'(and\b|or\b|[,*/+=-])', rest):
        return text                                   # `a and b`, `a * b`
    return text[0].upper() + text[1:]


def strip_text(text: str, by_va: dict[int, set[str]]) -> tuple[str, list[tuple[int, str, str]]]:
    """The edited text and (line number, old, new) per change."""
    newline = '\r\n' if '\r\n' in text else '\n'
    lines = text.split(newline)
    outside = code_lines(lines)
    out: list[str | None] = list(lines)
    changes = []
    for i, line in enumerate(lines):
        if not outside[i] or '//' not in line:
            continue
        match = ONLY.match(line)
        if match:
            subject = subject_after(lines, i)
            if subject and bound_to(int(match['va'], 16), subject, by_va):
                out[i] = None
                changes.append((i + 1, line.strip(), ''))
            continue
        match = LEAD.match(line)
        if match:
            subject = subject_after(lines, i)
            if subject and bound_to(int(match['va'], 16), subject, by_va):
                new = f"{match['indent']}// {capitalise(match['text'])}"
                out[i] = new
                changes.append((i + 1, line.strip(), new.strip()))
            continue
        if is_comment_line(line):
            continue
        match = TRAIL.match(line)
        if match and '"' not in match['code'][-1:] and bound_to(int(match['va'], 16), declaration(lines, i, match['code']), by_va):
            out[i] = match['code']
            changes.append((i + 1, line.strip(), match['code'].strip()))
            continue
        match = TRAIL_LEAD.match(line)
        if match and bound_to(int(match['va'], 16), declaration(lines, i, match['code']), by_va):
            new = f"{match['code']}{match['gap']}// {match['text']}"
            out[i] = new
            changes.append((i + 1, line.strip(), new.strip()))
    return newline.join(l for l in out if l is not None), changes


def tracked_sources() -> list[str]:
    listed = subprocess.run(['git', 'ls-files', 'src'], cwd=ROOT, capture_output=True, text=True,
                            check=True).stdout.split()
    return sorted(p for p in listed if p.endswith(('.cpp', '.h', '.c', '.inl')))


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('paths', nargs='*')
    parser.add_argument('--apply', action='store_true', help='rewrite the files')
    parser.add_argument('--exclude', action='append', default=[], help='path to leave alone (repeatable)')
    parser.add_argument('--report', action='store_true', help='print every change')
    args = parser.parse_args(argv)
    by_va = load_bindings()
    paths = args.paths or tracked_sources()
    excluded = {Path(p).as_posix() for p in args.exclude}
    total = files = 0
    kinds = defaultdict(int)
    for rel in paths:
        if Path(rel).as_posix() in excluded:
            continue
        path = ROOT / rel
        raw = path.read_bytes()
        text = raw.decode('latin-1')
        new, changes = strip_text(text, by_va)
        if not changes:
            continue
        files += 1
        total += len(changes)
        for _, old, repl in changes:
            kinds['removed line' if not repl else 'kept text' if repl.startswith('//')
                  else 'trailing text kept' if '//' in repl else 'trailing'] += 1
        if args.report:
            for number, old, repl in changes:
                print(f'{rel}:{number}: {old!r} -> {repl!r}')
        if args.apply:
            path.write_bytes(new.encode('latin-1'))
    summary = ', '.join(f'{v} {k}' for k, v in sorted(kinds.items()))
    print(f'{"changed" if args.apply else "would change"} {total} comments in {files} files ({summary})')
    return 0


if __name__ == '__main__':
    sys.exit(main())
