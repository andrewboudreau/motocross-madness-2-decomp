#!/usr/bin/env python3
"""Prove that an edit changed no C/C++ code token (comments, whitespace and line breaks only).

usage:
  PYTHONPATH=. python tools/token_equiv.py [--rev REV] [PATH ...]
  PYTHONPATH=. python tools/token_equiv.py --dirs OLD_DIR NEW_DIR [PATH ...]
  options: --values  numerically equal integer literals compare equal (0x1c9 == 457,
                     suffixes still compared)
           --json    machine-readable report

The first form compares REV (default HEAD) with the working tree; without PATHs
it takes every C/C++ file `git diff --name-only REV` lists. The second compares
two directories; without PATHs it takes every C/C++ file in either. Exit 0 when
every file is token-equivalent, 1 when any file differs (the first differing
token is reported, with line:column on both sides), 2 for a usage error.

Tokens follow the translation phases: backslash-newline is spliced first, so a
continuation may split any token or comment; comments and whitespace vanish;
string and character literals keep their exact spelling (escapes included);
punctuators use maximal munch, so `a+ ++b` and `a++ +b` differ. Preprocessor
lines are compared as tokens too, and the end of each directive is a token of
its own (joining or splitting directive lines is a change). Three whitespace
facts the token text alone would miss are compared as well: whether `(`
directly follows the name in `#define NAME(` (function-like macro), the
header name of an `#include <...>`, and the line of every `__LINE__` and of
each use of a macro that this file defines in terms of `__LINE__` (moving such
a line changes the object code). Macros defined in other files are not
followed: a header macro that stringizes its arguments (`#x`) or expands
`__LINE__` would escape both checks, and no canonical header defines one
(tools/objproof.py compiles, so it has no such blind spot).
"""
from __future__ import annotations

import argparse
import json
import re
import subprocess
import sys
from dataclasses import dataclass
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CXX_SUFFIXES = frozenset({'.c', '.cc', '.cpp', '.cxx', '.h', '.hh', '.hpp', '.hxx', '.inl'})

PUNCTUATORS = sorted((
    '>>=', '<<=', '...', '->*',
    '::', '->', '++', '--', '<<', '>>', '<=', '>=', '==', '!=', '&&', '||',
    '*=', '/=', '%=', '+=', '-=', '&=', '^=', '|=', '##', '.*',
), key=len, reverse=True)
IDENT_START = re.compile(r'[A-Za-z_$]')
IDENT = re.compile(r'[A-Za-z_$][A-Za-z0-9_$]*')
# pp-number: a digit, or '.' and a digit, then identifier characters, dots and signed exponents.
PP_NUMBER = re.compile(r'\.?[0-9](?:[eEpP][+-]|[A-Za-z0-9_.])*')
INTEGER = re.compile(r'(?:0[xX](?P<hex>[0-9a-fA-F]+)|(?P<oct>0[0-7]*)|(?P<dec>[1-9][0-9]*))'
                     r'(?P<suffix>[uUlLiI0-9]*)')
SUFFIX = re.compile(r'(?i)u?(?:l|ll|i8|i16|i32|i64)?|(?:l|ll|i8|i16|i32|i64)u')
EOL = '<end of directive>'


@dataclass(frozen=True)
class Token:
    text: str
    line: int
    column: int
    key: object = None          # what is compared; the text unless a rule refines it
    directive: int = -1         # index of the '#' that starts this token's directive

    def compare_key(self):
        return self.text if self.key is None else self.key


def splice(text: str) -> tuple[str, list[int]]:
    """Phase 2: drop backslash-newline. Returns the text and each kept character's offset."""
    out, where = [], []
    i, n = 0, len(text)
    while i < n:
        c = text[i]
        if c == '\\':
            j = i + 1
            if j < n and text[j] == '\r':
                j += 1
                if j < n and text[j] == '\n':
                    j += 1
                i = j
                continue
            if j < n and text[j] == '\n':
                i = j + 1
                continue
        out.append(c)
        where.append(i)
        i += 1
    return ''.join(out), where


def _line_starts(text: str) -> list[int]:
    starts = [0]
    for m in re.finditer(r'\r\n|\r|\n', text):
        starts.append(m.end())
    return starts


def _position(starts: list[int], offset: int) -> tuple[int, int]:
    lo, hi = 0, len(starts) - 1
    while lo < hi:
        mid = (lo + hi + 1) // 2
        if starts[mid] <= offset:
            lo = mid
        else:
            hi = mid - 1
    return lo + 1, offset - starts[lo] + 1


def _quoted(text: str, i: int, quote: str) -> int:
    """End offset of the literal whose opening quote is at i (stops before a newline if unterminated)."""
    n = len(text)
    j = i + 1
    while j < n:
        c = text[j]
        if c == '\\' and j + 1 < n and text[j + 1] not in '\r\n':
            j += 2
            continue
        if c == quote:
            return j + 1
        if c in '\r\n':
            return j
        j += 1
    return n


def tokenize(source: str) -> list[Token]:
    """C/C++ pp-tokens of `source`, with directive ends as EOL tokens."""
    text, where = splice(source)
    starts = _line_starts(source)

    def pos(offset: int) -> tuple[int, int]:
        return _position(starts, where[offset] if offset < len(where) else len(source))

    tokens: list[Token] = []
    i, n = 0, len(text)
    line_start = True          # no token yet on this logical line
    directive: list[Token] | None = None
    opened = -1                # index of the current directive's '#'
    last_end = -1              # end of the previous token (a comment in between is whitespace)
    while i < n:
        c = text[i]
        if c == '\n' or c == '\r':
            if directive is not None:
                tokens.append(Token(EOL, *pos(i), directive=opened))
                directive = None
            line_start = True
            i += 1
            continue
        if c in ' \t\v\f':
            i += 1
            continue
        if text.startswith('//', i):
            while i < n and text[i] not in '\r\n':
                i += 1
            continue
        if text.startswith('/*', i):
            end = text.find('*/', i + 2)
            i = n if end < 0 else end + 2
            continue
        start = i
        if line_start and c == '#':
            directive = []
            opened = len(tokens)
        line_start = False
        if directive is not None and c == '<' and _wants_header_name(directive):
            end = text.find('>', i)
            stop = min((p for p in (text.find('\n', i), text.find('\r', i)) if p >= 0), default=n)
            i = end + 1 if 0 <= end < stop else stop
        elif c in '"\'':
            i = _quoted(text, i, c)
        elif (c in 'LuU' and i + 1 < n and text[i + 1] in '"\'') or \
                (text.startswith('u8', i) and i + 2 < n and text[i + 2] in '"\''):
            q = i + (2 if text.startswith('u8', i) else 1)
            i = _quoted(text, q, text[q])
        elif c.isdigit() or (c == '.' and i + 1 < n and text[i + 1].isdigit()):
            i = PP_NUMBER.match(text, i).end()
        elif IDENT_START.match(c):
            i = IDENT.match(text, i).end()
        else:
            i += next((len(p) for p in PUNCTUATORS if text.startswith(p, i)), 1)
        token = Token(text[start:i], *pos(start))
        if directive is not None:
            key = None
            if (token.text == '(' and len(directive) == 3 and directive[1].text == 'define'
                    and start == last_end):
                # `#define F(x)` is function-like; `#define F (x)` is not
                key = '(function-like'
            token = Token(token.text, token.line, token.column, key=key, directive=opened)
            directive.append(token)
        tokens.append(token)
        last_end = i
    if directive is not None:
        tokens.append(Token(EOL, *pos(n), directive=opened))
    return tokens


def _wants_header_name(directive: list[Token]) -> bool:
    return len(directive) == 2 and directive[1].text in ('include', 'include_next', 'import')


def integer_value(text: str):
    """(value, unsigned, size suffix) of an integer literal, or None."""
    m = INTEGER.fullmatch(text)
    if not m or not SUFFIX.fullmatch(m.group('suffix')):
        return None
    if m.group('hex') is not None:
        value = int(m.group('hex'), 16)
    elif m.group('oct') is not None:
        value = int(m.group('oct'), 8)
    else:
        value = int(m.group('dec'))
    suffix = m.group('suffix').lower()
    return value, 'u' in suffix, suffix.replace('u', '')


def define_spans(tokens: list[Token]) -> list[tuple[int, int]]:
    """[start, end) token ranges of the #define directives ('#' through the EOL token)."""
    spans = []
    for k, t in enumerate(tokens):
        if t.directive == k and k + 1 < len(tokens) and tokens[k + 1].text == 'define':
            end = k + 1
            while end < len(tokens) and tokens[end].directive == k:
                end += 1
            spans.append((k, end))
    return spans


def line_macros(tokens: list[Token], spans: list[tuple[int, int]]) -> set[str]:
    """__LINE__ and the macros this file defines in terms of it, directly or not."""
    defs = [(tokens[a + 2].text, {t.text for t in tokens[a + 3:b]}) for a, b in spans if a + 2 < b]
    sensitive = {'__LINE__'}
    changed = True
    while changed:
        changed = False
        for name, body in defs:
            if name not in sensitive and body & sensitive:
                sensitive.add(name)
                changed = True
    return sensitive


def keys(tokens: list[Token], values: bool) -> list[object]:
    spans = define_spans(tokens)
    sensitive = line_macros(tokens, spans)
    in_define = bytearray(len(tokens))
    for a, b in spans:
        in_define[a:b] = b'\1' * (b - a)
    out = []
    for k, t in enumerate(tokens):
        key = t.compare_key()
        if values and t.key is None and t.text[:1].isdigit():
            number = integer_value(t.text)
            if number is not None:
                key = ('integer',) + number
        if t.text in sensitive and not in_define[k]:
            # expanded here, so this line number reaches the object code
            key = (key, 'line', t.line)
        out.append(key)
    return out


@dataclass
class FileResult:
    path: str
    status: str                 # equivalent, different, only-old, only-new
    tokens: int = 0
    difference: dict | None = None

    def as_dict(self):
        d = {'path': self.path, 'status': self.status, 'tokens': self.tokens}
        if self.difference:
            d['first_difference'] = self.difference
        return d


def compare_text(path: str, old: str | None, new: str | None, values: bool = False) -> FileResult:
    if old is None and new is None:
        raise ValueError(f'{path}: absent on both sides')
    if old is None:
        return FileResult(path, 'only-new', len(tokenize(new)))
    if new is None:
        return FileResult(path, 'only-old', len(tokenize(old)))
    a, b = tokenize(old), tokenize(new)
    ka, kb = keys(a, values), keys(b, values)
    if ka == kb:
        return FileResult(path, 'equivalent', len(a))
    k = next((k for k, (x, y) in enumerate(zip(ka, kb)) if x != y), min(len(ka), len(kb)))

    def side(tokens, keyed):
        if k >= len(tokens):
            return {'token': None, 'line': None, 'column': None}
        t = tokens[k]
        d = {'token': t.text, 'line': t.line, 'column': t.column}
        if isinstance(keyed[k], tuple) and 'line' in keyed[k]:
            d['note'] = '__LINE__-sensitive'
        return d
    return FileResult(path, 'different', len(a), {'index': k, 'old': side(a, ka), 'new': side(b, kb)})


def read(path: Path) -> str | None:
    try:
        return path.read_bytes().decode('latin-1')
    except FileNotFoundError:
        return None


def git(*args: str, root: Path = ROOT) -> str:
    return subprocess.run(['git', *args], cwd=root, check=True, capture_output=True,
                          text=True, encoding='utf-8').stdout


def git_text(rev: str, path: str, root: Path = ROOT) -> str | None:
    r = subprocess.run(['git', 'show', f'{rev}:{path}'], cwd=root, capture_output=True)
    if r.returncode:
        return None
    return r.stdout.decode('latin-1')


def is_cxx(path: str) -> bool:
    return Path(path).suffix.lower() in CXX_SUFFIXES


def changed_files(rev: str, root: Path = ROOT) -> list[str]:
    names = git('diff', '--name-only', '--no-renames', rev, root=root).split('\n')
    return sorted(n for n in names if n and is_cxx(n))


def directory_files(*dirs: Path) -> list[str]:
    out = set()
    for d in dirs:
        out.update(p.relative_to(d).as_posix() for p in d.rglob('*') if p.is_file() and is_cxx(p.name))
    return sorted(out)


def render(results: list[FileResult]) -> str:
    lines = []
    for r in results:
        if r.status == 'equivalent':
            lines.append(f'equivalent  {r.path} ({r.tokens} tokens)')
        elif r.status == 'different':
            o, n = r.difference['old'], r.difference['new']
            where = lambda s: f"{s['line']}:{s['column']}" if s['line'] else 'end'
            note = ' (__LINE__-sensitive)' if 'note' in o or 'note' in n else ''
            lines.append(f"DIFFERENT   {r.path}: token {r.difference['index']}{note}: "
                         f"old {o['token']!r} at {where(o)}, new {n['token']!r} at {where(n)}")
        else:
            lines.append(f'{r.status.upper():<11} {r.path}')
    bad = sum(r.status != 'equivalent' for r in results)
    lines.append(f'{len(results)} files, {bad} not token-equivalent')
    return '\n'.join(lines)


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0],
                                 formatter_class=argparse.RawDescriptionHelpFormatter, epilog=__doc__)
    ap.add_argument('paths', nargs='*', help='repository- or directory-relative C/C++ paths')
    source = ap.add_mutually_exclusive_group()
    source.add_argument('--rev', default='HEAD', help='git revision to compare the working tree with')
    source.add_argument('--dirs', nargs=2, type=Path, metavar=('OLD', 'NEW'))
    ap.add_argument('--values', action='store_true', help='equal-valued integer literals compare equal')
    ap.add_argument('--json', action='store_true')
    args = ap.parse_args(argv)
    if args.dirs:
        old_dir, new_dir = args.dirs
        if not old_dir.is_dir() or not new_dir.is_dir():
            ap.error('--dirs takes two existing directories')
        paths = args.paths or directory_files(old_dir, new_dir)
        pairs = [(p, read(old_dir / p), read(new_dir / p)) for p in paths]
    else:
        try:
            paths = args.paths or changed_files(args.rev)
        except subprocess.CalledProcessError as exc:
            ap.error(exc.stderr.strip() or str(exc))
        pairs = [(p, git_text(args.rev, Path(p).as_posix()), read(ROOT / p)) for p in paths]
    results = []
    for path, old, new in pairs:
        if old is None and new is None:
            ap.error(f'{path} exists on neither side')
        results.append(compare_text(Path(path).as_posix(), old, new, args.values))
    if args.json:
        print(json.dumps({'values': args.values, 'files': [r.as_dict() for r in results]}, indent=2))
    else:
        print(render(results))
    return 1 if any(r.status != 'equivalent' for r in results) else 0


if __name__ == '__main__':
    sys.exit(main())
