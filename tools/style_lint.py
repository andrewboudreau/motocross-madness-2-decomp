#!/usr/bin/env python3
"""Count decompilation artifacts and style deviations in the source, against a ratchet baseline.

usage:
  PYTHONPATH=. python tools/style_lint.py                # check the tree against the baseline
  PYTHONPATH=. python tools/style_lint.py --summary      # totals per rule beside the baseline's
  PYTHONPATH=. python tools/style_lint.py --file PATH    # one file's findings with line numbers
  PYTHONPATH=. python tools/style_lint.py --update [--allow-increase]
  options: --json (machine-readable), --baseline FILE, --root DIR

The tracked src/**/*.cpp and src/**/*.h (git ls-files) are scanned without a
compiler. Comments and literals are split from the code first: comment rules
see only comment text, code rules only code with string and character
contents blanked. A finding is a line on which a rule fires, and a line counts
once per rule. Rules (docs/SOURCE_STYLE.md gives examples and known misses):

  addr-comment      comment naming a retail VA, 0x00401000..0x0068ffff (0x4a9d20, 0x004a9d20)
  offset-comment    comment with a member offset (+0x14, this+12, // 0x14), hex size or vtable slot
  status-comment    comment with match status (strict, exact, near miss, scores) or retail/VC6 codegen notes
  placeholder-name  code naming a placeholder: field_0x40-style, Unknown*/UNKNOWN_*, SlotN, pad/unused
  reinterpret-cast  code using reinterpret_cast
  brace-same-line   function definition with { on the signature line (one-line bodies excepted)
  pragma-once       #pragma once
  include-guard     header not wrapped in #ifndef NAME_H / #define NAME_H ... #endif
  tag-format        //! tag outside: //! nonmatching|asm|retail-quirk|codegen|order[: note] [-> DOC.md#anchor]

A //! tag is checked only by tag-format; the comment rules skip it.

config/style_baseline.json holds the allowed count per file and rule; a file
or rule it does not list allows none. Exit 0 when no count is above the
baseline; 1 when one is (each file and rule is named with its new lines, the
findings on lines `git diff` marks as added since the commit that last changed
the baseline), or when --update would raise a count without --allow-increase;
2 for bad input (a missing or malformed baseline, a --file that is not a
C/C++ source under the root). --update rewrites the baseline to the current
counts. A renamed or merged file needs --allow-increase, because its counts
move to another path.
"""
from __future__ import annotations

import argparse
import bisect
import json
import re
import subprocess
import sys
from dataclasses import asdict, dataclass
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BASELINE = ROOT / 'config/style_baseline.json'
SOURCE_DIR = 'src'
SUFFIXES = ('.cpp', '.h')


@dataclass(frozen=True)
class Rule:
    id: str
    description: str


RULES = (
    Rule('addr-comment', 'comment naming a retail VA, 0x00401000..0x0068ffff (0x4a9d20, 0x004a9d20)'),
    Rule('offset-comment', 'comment with a member offset (+0x14, this+12, // 0x14), hex size or vtable slot'),
    Rule('status-comment', 'comment with match status (strict, exact, near miss, scores) or retail/VC6 codegen notes'),
    Rule('placeholder-name', 'code naming a placeholder: field_0x40-style, Unknown*/UNKNOWN_*, SlotN, pad/unused'),
    Rule('reinterpret-cast', 'code using reinterpret_cast'),
    Rule('brace-same-line', 'function definition with { on the signature line (one-line bodies excepted)'),
    Rule('pragma-once', '#pragma once'),
    Rule('include-guard', 'header not wrapped in #ifndef NAME_H / #define NAME_H ... #endif'),
    Rule('tag-format', '//! tag outside: //! nonmatching|asm|retail-quirk|codegen|order[: note] [-> DOC.md#anchor]'),
)
RULE_IDS = tuple(rule.id for rule in RULES)
RULE_ORDER = {rule: n for n, rule in enumerate(RULE_IDS)}


@dataclass(frozen=True)
class Finding:
    rule: str
    line: int
    text: str           # what fired, for the report


# ---------------------------------------------------------------------------
# Lexing: comments and literals apart from the code, line numbers kept.

LEXEME = re.compile(r'''
    //(?:[^\\\n]|\\[\s\S])*         # line comment; a backslash-newline continues it
  | /\*[\s\S]*?(?:\*/|\Z)           # block comment
  | "(?:[^"\\\n]|\\[\s\S])*"?       # string literal; an unterminated one ends at the line end
  | '(?:[^'\\\n]|\\[\s\S])*'?       # character literal, likewise
''', re.X)
NOT_NEWLINE = re.compile(r'[^\n]')
COMMENT_MARKS = re.compile(r'^\s*(?://+|/\*+|\*+(?!/))|\*+/\s*$')


@dataclass
class Lexed:
    code: list[str]             # physical lines; comments blanked, literal contents blanked
    comments: dict[int, str]    # line -> its comment text without the markers (//! tags excluded)
    tags: dict[int, str]        # line -> a //! comment


def lex(text: str) -> Lexed:
    text = text.replace('\r\n', '\n').replace('\r', '\n')
    parts: list[str] = []
    comments: dict[int, str] = {}
    tags: dict[int, str] = {}
    line, pos = 1, 0
    for m in LEXEME.finditer(text):
        gap = text[pos:m.start()]
        parts.append(gap)
        line += gap.count('\n')
        token = m.group()
        newlines = token.count('\n')
        if token[0] == '/':
            if token.startswith('//!'):
                tags[line] = token.rstrip()
            else:
                for offset, piece in enumerate(token.split('\n') if newlines else (token,)):
                    piece = COMMENT_MARKS.sub('', piece).strip()
                    if piece:
                        comments[line + offset] = (comments.get(line + offset, '') + ' ' + piece).lstrip()
            parts.append(NOT_NEWLINE.sub(' ', token) if newlines else ' ' * len(token))
        else:
            quote = token[0]
            closed = len(token) > 1 and token[-1] == quote
            inner = token[1:-1] if closed else token[1:]
            parts.append(quote + (NOT_NEWLINE.sub(' ', inner) if newlines else ' ' * len(inner))
                         + (quote if closed else ''))
        line += newlines
        pos = m.end()
    parts.append(text[pos:])
    return Lexed(''.join(parts).split('\n'), comments, tags)


# ---------------------------------------------------------------------------
# Comment rules: each returns what fired in a line's comment text, or None.

VA_RANGE = (0x00401000, 0x0068ffff)
HEX_NUMBER = re.compile(r'(?<![\w$])0[xX]([0-9a-fA-F]{1,8})(?![\w$])')
# Without 0x: 00 and six hex digits, or six hex digits from 4 to 6 with a letter (4ba300).
BARE_HEX = re.compile(r'(?<![\w$.])(00[0-9a-fA-F]{6}|[4-6][0-9a-fA-F]{5})(?![\w$.])')


def find_address(text: str) -> str | None:
    for m in HEX_NUMBER.finditer(text):
        if VA_RANGE[0] <= int(m.group(1), 16) <= VA_RANGE[1]:
            return m.group(0)
    for m in BARE_HEX.finditer(text):
        digits = m.group(1)
        if len(digits) == 6 and digits.isdigit():
            continue        # a decimal number
        if VA_RANGE[0] <= int(digits, 16) <= VA_RANGE[1]:
            return digits
    return None


OFFSET = re.compile(r'''
    \+\s?0[xX][0-9a-fA-F]+\b                                       # +0x14, this+0x1c, [ecx+0x28]
  | (?:\bat\s|\bthis\s?|\b(?:e[a-d]x|e[sd]i|e[sb]p)\s?|[(\[,/])\+\d+\b   # at +4, this+12, [esp+8], (+12)
  | \b[Ss]lots?\s+(?:\d+|0[xX][0-9a-fA-F]+)\b                       # slot 23, slots 8/6/7
  | \b0[xX][0-9a-fA-F]{1,5}(?:-byte\b|\s+bytes?\b)                 # 0x1c bytes, a 0x2c-byte record
''', re.X)
# A member's comment that opens with its offset: `// 0x14`, `// 0x14, ...`, `// 0x14  ...`.
LEADING_OFFSET = re.compile(r'^0[xX][0-9a-fA-F]{1,4}(?=$|[,:;]|\s\s)')


def find_offset(text: str) -> str | None:
    m = LEADING_OFFSET.match(text)
    if not m and ('+' in text or 'lot' in text or 'byte' in text):
        m = OFFSET.search(text)
    return m.group(0) if m else None


STATUS = re.compile(r'''
    \bstatus:
  | \bstrict\b
  | \bnon-?exact\b
  | \bnot\s+exact\b
  | \bnear[- ]miss(?:es)?\b
  | \b(?:masked|byte)[- ](?:exact|match\w*|identical)\b
  | \b\d+\s+masked\b | \bmasked\s+(?:\d|score\b|match)
  | (?<![-\w])aligned(?=\s+(?:\d|instructions?\b|insns?\b))
  | \b(?:\d+|instructions?|insns?)\s+aligned\b
  | \bforms?\s+tried\b
  | \bmatch(?:es|ed)?\s+retail\b
  | \b\d+\s+of\s+\d+\s+(?:\w+\s+)?(?:bytes|instructions|insns|positions|strict|aligned)\b
  | (?-i:\b(?:EXACT|PARTIAL)\b)
    # `exact` as a status, not numerics or prose: not `exact for unit vectors`,
    # `exact ties`, `an exact match`, `the exact class`, `exact-one`.
  | (?<!\bthe\ )(?<!\ban\ )\bexact\b(?!-|\s+(?:for|when|ties?|integers?|match(?:es)?)\b)
''', re.X | re.I)
FRACTION = re.compile(r'(?<![\w./\\])(\d+)/(\d+)(?![\w./])')     # a score when 2 <= n <= m, m >= 50
ARROW = re.compile(r'(?<![\w.])(\d+)\s*->\s*(\d+)(?![\w.])')       # a score change when both >= 50
SUBJECT = re.compile(r'\b(?:[Rr]etail|VC6)\b')
CODEGEN = re.compile(r'''
    \b(?:schedul\w*|reorder\w*|order(?:s|ed|ing)?|registers?|spill\w*|reload\w*|coalesc\w*|hoist\w*
       |homes?|homed|keeps?|kept|push(?:es|ed)?|pops|loads?|loaded|stores?|stored|emits?|emitted
       |inlines?|inlined|operands?|instructions?|insns?|frame|stack|temporar(?:y|ies)|immediates?
       |displacements?|branch(?:es)?|jumps?|folds?|folded|merges?|merged|cross-jump\w*|tail-merge\w*
       |materiali[sz]\w*|codegen|compiles?|compiled)\b
  | \b(?:e[a-d]x|e[sd]i|e[sb]p|st\(\d\))(?!\w)
  | \b(?:fld\w*|fstp?|fxch|fistp?|fild|fmulp?|faddp?|fsubr?p?|fdivr?p?|fcomp{0,2}|fucom\w*|fnstsw
       |fchs|fabs|fsqrt|sahf|cdq)\b
  | \b(?:mov|movsx|movzx|lea|push|pop|xor|sub|add|imul|cmp|test|and|or|shl|shr|sar|inc|dec|neg)\s+
       (?:e?[a-d]x\b|e?[sd]i\b|e?[sb]p\b|[a-d][lh]\b|dword\b|word\b|byte\b|\[|\d)
  | \b(?:jmp|je|jne|jz|jnz|jl|jle|jg|jge|ja|jae|jb|jbe|js|jns|jp|jnp|ret)\b(?=\s+\w|[;`])
''', re.X)


# Every STATUS alternative contains one of these (lower case); lines without any skip it.
STATUS_HINTS = ('status:', 'strict', 'exact', 'near', 'masked', 'byte', 'aligned', 'tried',
                'match', ' of ', 'partial')


def find_status(text: str) -> str | None:
    lower = text.lower()
    m = STATUS.search(text) if any(hint in lower for hint in STATUS_HINTS) else None
    if m:
        return m.group(0)
    if '/' in text:
        for m in FRACTION.finditer(text):
            if 2 <= int(m.group(1)) <= int(m.group(2)) and int(m.group(2)) >= 50:
                return m.group(0)
    if '->' in text:
        for m in ARROW.finditer(text):
            if int(m.group(1)) >= 50 and int(m.group(2)) >= 50:
                return m.group(0)
    subject = SUBJECT.search(text) if ('etail' in text or 'VC6' in text) else None
    if subject:
        m = CODEGEN.search(text)
        if m:
            return f'{subject.group(0)} ... {m.group(0).strip()}'
    return None


COMMENT_RULES = (('addr-comment', find_address), ('offset-comment', find_offset),
                 ('status-comment', find_status))


# ---------------------------------------------------------------------------
# Code rules.

PLACEHOLDER = re.compile(r'''
    [A-Za-z_]\w*?_0x[0-9A-Fa-f]+\w*            # field_0x40, pad_0x00, d3d_field_0x1f4
  | Unknown[A-Z0-9_]\w*                        # UnknownTimer, UnknownVirtualSlot28
  | UNKNOWN_\w+                                # UNKNOWN_GARAGE_SETTINGS
  | Slot\d+                                    # Slot0..Slot14 of a stand-in interface
  | _*(?:pad|padding|unused)(?:\d+|_[0-9A-Fa-f]+)?
''', re.X)
# Each placeholder identifier contains one of these; only identifiers around a hit are tested.
PLACEHOLDER_HINT = re.compile(r'_0x|Unknown|UNKNOWN_|Slot|pad|unused')
IDENTIFIER_CHAR = re.compile(r'\w')


def placeholder_names(code: str):
    """(offset, name) of each identifier in `code` that PLACEHOLDER matches whole."""
    seen = -1
    for hint in PLACEHOLDER_HINT.finditer(code):
        start = end = hint.start()
        if start < seen:
            continue                # inside an identifier already tested
        while start and IDENTIFIER_CHAR.match(code, start - 1):
            start -= 1
        while end < len(code) and IDENTIFIER_CHAR.match(code, end):
            end += 1
        seen = end
        if not code[start].isdigit() and PLACEHOLDER.fullmatch(code, start, end):
            yield start, code[start:end]


def word_hits(code: str, word: str):
    """Offsets of `word` standing as a whole identifier in `code`."""
    at = code.find(word)
    while at >= 0:
        after = at + len(word)
        if not (at and IDENTIFIER_CHAR.match(code, at - 1)) and not IDENTIFIER_CHAR.match(code, after):
            yield at
        at = code.find(word, after)


PRAGMA_ONCE = re.compile(r'^\s*#\s*pragma\s+once\b')
PRAGMA_ONCE_LINE = re.compile(r'^[ \t]*#[ \t]*pragma[ \t]+once\b', re.M)
DIRECTIVE = re.compile(r'^\s*#\s*(\w*)')
SCOPE_TOKEN = re.compile(r'[{};()]')
# What ends a function signature: `)`, array bounds of a returned array pointer
# (`char (*F(int))[128]`), then `const` and an exception specification.
SIGNATURE_END = re.compile(r'\)(?:\s*\[[^\[\]]*\])*\s*(?:const\s*)?(?:throw\s*\([^()]*\)\s*)?$')
ACCESS = re.compile(r'^(?:(?:public|protected|private)\s*:\s*)+')
CLASS_KEY = re.compile(r'\b(?:class|struct|union|enum)\b')
SCOPE_KEY = re.compile(r'^(?:namespace\b|extern\s*")')


def without_directives(code: list[str]) -> str:
    """The code text with preprocessor lines (and their continuations) emptied, lines kept."""
    out, continued = [], False
    for text in code:
        if continued or text.lstrip().startswith('#'):
            continued = text.rstrip().endswith('\\')
            out.append('')
        else:
            out.append(text)
    return '\n'.join(out)


def classify_head(head: str) -> str:
    """What a `{` at namespace or class scope opens, from the text since the last `;`, `{` or `}`."""
    head = ACCESS.sub('', ' '.join(head.split()))
    if head.endswith('='):
        return 'init'
    if SIGNATURE_END.search(head):
        return 'function'
    if CLASS_KEY.search(head):
        return 'class'
    if SCOPE_KEY.match(head):
        return 'namespace'
    return 'block'


def function_bodies(text: str) -> list[tuple[int, int, int]]:
    """(start of the head, offset of `{`, offset of `}`) of every function body in comment-free,
    directive-free code; the head is the text since the last `;`, `{` or `}` before the body."""
    stack: list[tuple[str, int, int]] = []
    bodies = []
    head_start = depth = 0
    for m in SCOPE_TOKEN.finditer(text):
        token, pos = m.group(), m.start()
        if token == '(':
            depth += 1
        elif token == ')':
            depth = max(0, depth - 1)
        elif token == ';':
            if not depth:           # `for (;;)` keeps its head
                head_start = pos + 1
        elif token == '{':
            depth = 0               # no braces inside parentheses before C++11; resync
            outer = stack[-1][0] if stack else 'namespace'
            if outer in ('function', 'block'):
                kind = 'block'
            elif outer == 'init':
                kind = 'init'
            else:
                kind = classify_head(text[head_start:pos])
            stack.append((kind, head_start, pos))
            head_start = pos + 1
        else:
            depth = 0
            if stack:
                kind, head, start = stack.pop()
                if kind == 'function':
                    bodies.append((head, start, pos))
            head_start = pos + 1
    return bodies


# Leading whitespace and access specifiers before a signature (`public:` is not part of it).
HEAD_PREFIX = re.compile(r'(?:\s+|\b(?:public|protected|private)\s*:(?!:))*')


@dataclass(frozen=True)
class SignatureBrace:
    line: int           # the line of the `{`
    column: int         # its column
    head_line: int      # the line the signature starts on
    signature: str      # the code before the `{` on its line


def signature_line_braces(code: list[str]) -> list[SignatureBrace]:
    """Function bodies that open after code on their line and close on a later line.

    `code` is lex()'s code lines. Directive lines are emptied first, so columns are
    those of the source line. tools/brace_own_line.py moves exactly these braces."""
    text = without_directives(code)
    starts = [0] + [m.end() for m in re.finditer('\n', text)]
    out = []
    for head_at, open_at, close_at in function_bodies(text):
        line = bisect.bisect_right(starts, open_at)
        before = text[starts[line - 1]:open_at]
        if before.strip() and bisect.bisect_right(starts, close_at) != line:
            signature_at = HEAD_PREFIX.match(text, head_at, open_at).end()
            out.append(SignatureBrace(line, open_at - starts[line - 1],
                                      bisect.bisect_right(starts, signature_at), before.strip()))
    return out


def braces_on_signature_line(code: list[str]) -> list[tuple[int, str]]:
    """(line, signature line) of function bodies that open after code on their line and close later."""
    return [(brace.line, brace.signature) for brace in signature_line_braces(code)]


# Word breaks in a file name: fooBar, FOOBar, Vec3Ops. A stem the case cannot split
# (an acronym followed by a lower-case word) is listed in GUARD_WORDS.
WORD_BREAK = re.compile(r'(?<=[a-z])(?=[A-Z])|(?<=[A-Z0-9])(?=[A-Z][a-z])')
GUARD_WORDS = {'VCRfile': 'VCR_file'}


def guard_name(path: str) -> str:
    """The guard a header's name spells, words split: CameraState.h -> CAMERA_STATE_H."""
    stem = Path(path).stem
    stem = GUARD_WORDS.get(stem) or WORD_BREAK.sub('_', stem)
    return re.sub(r'[^A-Za-z0-9]+', '_', stem).upper() + '_H'


@dataclass(frozen=True)
class Guard:
    name: str
    ifndef_line: int
    define_line: int
    endif_line: int


def find_guard(path: str, code: list[str]) -> tuple[Guard | None, tuple[int, str] | None]:
    """A header's #ifndef guard (#pragma once lines aside) and why it fails the rule, if it does:
    (guard, None) passes, (guard, problem) has a name the rule rejects, (None, problem) has none
    that wraps the file. tools/include_guards.py writes and renames these guards."""
    expected = guard_name(path)
    lines = [(n, text.strip()) for n, text in enumerate(code, 1)
             if text.strip() and not PRAGMA_ONCE.match(text)]
    if not lines:
        return None, (1, f'no #ifndef {expected} guard')
    first_line, first = lines[0]
    m = re.fullmatch(r'#\s*ifndef\s+(\w+)', first)
    if not m:
        return None, (first_line, f'no #ifndef {expected} guard around the file')
    name = m.group(1)
    if len(lines) < 2 or not re.fullmatch(r'#\s*define\s+' + re.escape(name), lines[1][1]):
        return None, (first_line, f'#ifndef {name} is not followed by #define {name}')
    depth = 0
    for n, text in lines:
        word = DIRECTIVE.match(text).group(1) if text.startswith('#') else ''
        if word in ('if', 'ifdef', 'ifndef'):
            depth += 1
        elif word == 'endif':
            depth -= 1
            if depth == 0:
                if n != lines[-1][0]:
                    return None, (n, f'the #ifndef {name} guard closes before the end of the file')
                break
    else:
        return None, (first_line, f'the #ifndef {name} guard is not closed')
    guard = Guard(name, first_line, lines[1][0], n)
    # NAME is the file name in capitals; underscores between its words are allowed.
    if not (re.fullmatch(r'[A-Z0-9][A-Z0-9_]*_H', name)
            and name.replace('_', '') == expected.replace('_', '')):
        return guard, (first_line, f'guard {name} does not spell {Path(path).name}; expected {expected}')
    return guard, None


def guard_problem(path: str, code: list[str]) -> tuple[int, str] | None:
    """Why a header is not wrapped in an #ifndef NAME_H guard (#pragma once lines aside), or None."""
    return find_guard(path, code)[1]


TAG_KINDS = ('nonmatching', 'asm', 'retail-quirk', 'codegen', 'order')
DOC_REF = re.compile(r'[\w./-]+\.md(?:#[\w-]+)?')


def tag_problem(tag: str) -> str | None:
    """Why a //! comment is not `//! KIND[: note] [-> DOC.md#anchor]`, or None."""
    body = tag[3:]
    if not body.strip():
        return 'empty tag'
    if not body.startswith(' '):
        return 'no space after //!'
    body = body.strip()
    if '->' in body:
        body, _, ref = body.rpartition('->')
        body, ref = body.strip(), ref.strip()
        if not DOC_REF.fullmatch(ref):
            return f'reference {ref!r} is not DOC.md#anchor'
    kind, colon, note = body.partition(':')
    kind = kind.strip()
    if kind not in TAG_KINDS:
        return f'kind {kind!r} is not ' + '|'.join(TAG_KINDS)
    if colon and not note.strip():
        return 'empty note after the colon'
    return None


def _excerpt(text: str, width: int = 160) -> str:
    text = ' '.join(text.split())
    return text if len(text) <= width else text[:width - 3] + '...'


def scan_text(path: str, text: str) -> list[Finding]:
    """The findings of one source file, by line and rule."""
    lexed = lex(text)
    found: dict[tuple[str, int], str] = {}
    for line, comment in lexed.comments.items():
        for rule, finder in COMMENT_RULES:
            what = finder(comment)
            if what:
                found[rule, line] = what
    code = '\n'.join(lexed.code)
    starts = [0] + [m.end() for m in re.finditer('\n', code)]
    names: dict[int, list[str]] = {}
    for at, name in placeholder_names(code):
        names.setdefault(bisect.bisect_right(starts, at), []).append(name)
    for line, found_names in names.items():
        found['placeholder-name', line] = ', '.join(dict.fromkeys(found_names))
    for at in word_hits(code, 'reinterpret_cast'):
        line = bisect.bisect_right(starts, at)
        found['reinterpret-cast', line] = lexed.code[line - 1]
    if 'pragma' in code:
        for m in PRAGMA_ONCE_LINE.finditer(code):
            found['pragma-once', bisect.bisect_right(starts, m.start())] = '#pragma once'
    for line, signature in braces_on_signature_line(lexed.code):
        found.setdefault(('brace-same-line', line), _excerpt(signature))
    if Path(path).suffix.lower() == '.h':
        problem = guard_problem(path, lexed.code)
        if problem:
            found['include-guard', problem[0]] = problem[1]
    for line, tag in lexed.tags.items():
        problem = tag_problem(tag)
        if problem:
            found['tag-format', line] = problem
    return sorted((Finding(rule, line, _excerpt(what)) for (rule, line), what in found.items()),
                  key=lambda f: (f.line, RULE_ORDER[f.rule]))


def counts(findings: list[Finding]) -> dict[str, int]:
    out: dict[str, int] = {}
    for f in findings:
        out[f.rule] = out.get(f.rule, 0) + 1
    return {rule: out[rule] for rule in RULE_IDS if rule in out}


# ---------------------------------------------------------------------------
# The tree, git and the baseline.

def git(root: Path, *args: str) -> str | None:
    """stdout of a git command in `root`, or None when git fails or is missing."""
    try:
        result = subprocess.run(['git', '-C', str(root), *args], capture_output=True,
                                text=True, encoding='utf-8', errors='replace')
    except OSError:
        return None
    return result.stdout if result.returncode == 0 else None


def source_files(root: Path) -> list[str]:
    """Tracked C/C++ sources under src/ (every one on disk when `root` is not a git checkout)."""
    listed = git(root, 'ls-files', '-z', '--', SOURCE_DIR)
    if listed is None:
        names = [p.relative_to(root).as_posix() for p in (root / SOURCE_DIR).rglob('*') if p.is_file()]
    else:
        names = [name for name in listed.split('\0') if name]
    return sorted(name for name in names
                  if Path(name).suffix.lower() in SUFFIXES and (root / name).is_file())


def scan_file(root: Path, name: str) -> list[Finding]:
    return scan_text(name, (root / name).read_bytes().decode('utf-8', 'replace'))


def scan_tree(root: Path) -> dict[str, list[Finding]]:
    return {name: scan_file(root, name) for name in source_files(root)}


class InputError(ValueError):
    """Bad input (exit 2): a missing or malformed baseline, an unusable --file."""


def load_baseline(path: Path) -> dict[str, dict[str, int]]:
    """{file: {rule: allowed count}}, validated; zero counts dropped."""
    try:
        data = json.loads(path.read_text(encoding='utf-8'))
    except FileNotFoundError:
        raise InputError(f'{path}: missing; create it with --update --allow-increase') from None
    except (OSError, ValueError) as exc:
        raise InputError(f'{path}: {exc}') from None
    files = data.get('files') if isinstance(data, dict) else None
    if not isinstance(files, dict):
        raise InputError(f'{path}: "files" must map each file to its rule counts')
    out = {}
    for name, rules in files.items():
        if not isinstance(rules, dict):
            raise InputError(f'{path}: {name}: the counts must be an object')
        if '\\' in name or name.startswith('/') or ':' in name:
            raise InputError(f'{path}: {name}: use a repository-relative path with /')
        for rule, count in rules.items():
            if rule not in RULE_IDS:
                raise InputError(f'{path}: {name}: unknown rule {rule!r}')
            if not isinstance(count, int) or isinstance(count, bool) or count < 0:
                raise InputError(f'{path}: {name}: {rule} must be a count, not {count!r}')
        out[name] = {rule: rules[rule] for rule in RULE_IDS if rules.get(rule)}
    return out


NOTES = ('Ratchet baseline for tools/style_lint.py: per file, the number of lines each rule flags '
         'in the tracked src/**/*.cpp and src/**/*.h. static_check fails when a count rises above '
         'its entry; a file or rule not listed allows none. Lower the counts with '
         '`python tools/style_lint.py --update`; raising one needs --allow-increase '
         '(docs/SOURCE_STYLE.md).')


def render_baseline(current: dict[str, dict[str, int]]) -> str:
    rows = [f'    {json.dumps(name)}: {json.dumps(rules)}'
            for name, rules in sorted(current.items()) if rules]
    return ('{\n  "notes": ' + json.dumps(NOTES) + ',\n  "files": {\n' + ',\n'.join(rows)
            + ('\n' if rows else '') + '  }\n}\n')


@dataclass(frozen=True)
class Change:
    file: str
    rule: str
    count: int
    allowed: int


def compare(current: dict[str, dict[str, int]], baseline: dict[str, dict[str, int]],
            files: list[str] | None = None) -> tuple[list[Change], list[Change]]:
    """(increases, decreases) of the current counts against the baseline, for `files` or all."""
    names = sorted(set(current) | set(baseline)) if files is None else files
    up, down = [], []
    for name in names:
        for rule in RULE_IDS:
            count = current.get(name, {}).get(rule, 0)
            allowed = baseline.get(name, {}).get(rule, 0)
            if count != allowed:
                (up if count > allowed else down).append(Change(name, rule, count, allowed))
    return up, down


HUNK = re.compile(r'^@@ -\d+(?:,\d+)? \+(\d+)(?:,(\d+))? @@', re.M)


def added_lines(root: Path, name: str, baseline: Path) -> set[int] | None:
    """Lines of `name` added since the commit that last changed the baseline (HEAD without
    one); None when the file is new since then or git cannot tell."""
    try:
        recorded = baseline.resolve().relative_to(root.resolve()).as_posix()
    except ValueError:
        recorded = None
    base = (git(root, 'log', '-1', '--format=%H', '--', recorded) or '').strip() if recorded else ''
    base = base or 'HEAD'
    if git(root, 'cat-file', '-e', f'{base}:{name}') is None:
        return None
    diff = git(root, 'diff', '-U0', '--no-color', '--no-ext-diff', base, '--', name)
    if diff is None:
        return None
    lines: set[int] = set()
    for m in HUNK.finditer(diff):
        start = int(m.group(1))
        lines.update(range(start, start + int(m.group(2) if m.group(2) is not None else 1)))
    return lines


def new_findings(findings: list[Finding], rule: str, added: set[int] | None) -> tuple[list[Finding], bool]:
    """The rule's findings on added lines, and whether that set was found (else all of them)."""
    mine = [f for f in findings if f.rule == rule]
    if added is None:
        return mine, True
    fresh = [f for f in mine if f.line in added]
    return (fresh, True) if fresh else (mine, False)


# ---------------------------------------------------------------------------
# Reports.

def render_increases(root: Path, baseline_path: Path, increases: list[Change],
                     findings: dict[str, list[Finding]], limit: int = 20) -> tuple[str, dict]:
    """The failure report, and its new lines per (file, rule) for --json."""
    lines, new = [], {}
    added_cache: dict[str, set[int] | None] = {}
    for change in increases:
        if change.file not in added_cache:
            added_cache[change.file] = added_lines(root, change.file, baseline_path)
        fresh, located = new_findings(findings.get(change.file, []), change.rule,
                                      added_cache[change.file])
        new[change.file, change.rule] = fresh
        lines.append(f'{change.file}: {change.rule} {change.count} > {change.allowed} allowed')
        if not located:
            lines.append('  (no flagged line is new since the baseline commit; all are listed)')
        for f in fresh[:limit]:
            lines.append(f'  {change.file}:{f.line}: {f.text}')
        if len(fresh) > limit:
            lines.append(f'  ... and {len(fresh) - limit} more (--file {change.file})')
    return '\n'.join(lines), new


def totals(current: dict[str, dict[str, int]]) -> dict[str, int]:
    return {rule: sum(rules.get(rule, 0) for rules in current.values()) for rule in RULE_IDS}


def render_summary(current: dict[str, dict[str, int]], baseline: dict[str, dict[str, int]],
                   scanned: int) -> str:
    now, then = totals(current), totals(baseline)
    out = [f'{"rule":<17} {"lines":>7} {"baseline":>8} {"change":>7}  description']
    for rule in RULES:
        out.append(f'{rule.id:<17} {now[rule.id]:>7} {then[rule.id]:>8} '
                   f'{now[rule.id] - then[rule.id]:>+7}  {rule.description}')
    out.append(f'{"total":<17} {sum(now.values()):>7} {sum(then.values()):>8} '
               f'{sum(now.values()) - sum(then.values()):>+7}')
    flagged = sum(1 for rules in current.values() if rules)
    out.append(f'{flagged} of {scanned} files have findings')
    return '\n'.join(out)


@dataclass
class CheckResult:
    ok: bool
    report: str                 # the failure report ('' when ok)
    verdict: str                # one line
    increases: list[Change]
    decreases: list[Change]
    new: dict                   # (file, rule) -> new findings


def check(root: Path = ROOT, baseline_path: Path = BASELINE,
          findings: dict[str, list[Finding]] | None = None,
          baseline: dict[str, dict[str, int]] | None = None,
          files: list[str] | None = None) -> CheckResult:
    """The tree (or `files`) against the baseline. Raises InputError for a bad baseline."""
    if baseline is None:
        baseline = load_baseline(baseline_path)
    if findings is None:
        findings = scan_tree(root)
    current = {name: counts(found) for name, found in findings.items()}
    up, down = compare(current, baseline, files)
    try:
        shown = baseline_path.resolve().relative_to(root.resolve()).as_posix()
    except ValueError:
        shown = str(baseline_path)
    flagged = sum(sum(rules.values()) for name, rules in current.items() if files is None or name in files)
    scope = f'{len(files)} file(s)' if files is not None else f'{len(findings)} files'
    if up:
        report, new = render_increases(root, baseline_path, up, findings)
        changed_files = len({c.file for c in up})
        verdict = (f'style-lint: FAIL ({len(up)} count(s) above {shown} in {changed_files} file(s); '
                   'remove the new lines, or justify the rise and run --update --allow-increase)')
        return CheckResult(False, report, verdict, up, down, new)
    note = f'; {len(down)} count(s) below the baseline, --update locks them in' if down else ''
    verdict = f'style-lint: PASS ({flagged} flagged lines in {scope}, none above {shown}{note})'
    return CheckResult(True, '', verdict, up, down, {})


def update(root: Path, baseline_path: Path, findings: dict[str, list[Finding]],
           allow_increase: bool) -> tuple[int, str]:
    """Rewrite the baseline to the current counts: (exit status, message)."""
    try:
        baseline = load_baseline(baseline_path) if baseline_path.exists() else {}
    except InputError as exc:
        return 2, str(exc)
    current = {name: counts(found) for name, found in findings.items()}
    up, down = compare(current, baseline)
    if up and not allow_increase:
        lines = [f'{c.file}: {c.rule} {c.allowed} -> {c.count}' for c in up[:40]]
        if len(up) > 40:
            lines.append(f'... and {len(up) - 40} more')
        return 1, (f'refusing to raise {len(up)} count(s) without --allow-increase (a renamed or '
                   'merged file moves its counts; check that the rule totals did not rise):\n  '
                   + '\n  '.join(lines))
    text = render_baseline(current)
    try:
        old = baseline_path.read_bytes().decode('utf-8').replace('\r\n', '\n')
    except OSError:
        old = None
    if old == text:
        return 0, f'{baseline_path.name} unchanged'
    baseline_path.parent.mkdir(parents=True, exist_ok=True)
    baseline_path.write_text(text, encoding='utf-8')     # platform line endings, as git checks out
    gone = sorted(set(baseline) - {name for name, rules in current.items() if rules})
    return 0, (f'{baseline_path.name}: {len(down)} count(s) lowered, {len(up)} raised'
               + (f', {len(gone)} file(s) dropped' if gone else ''))


def resolve_file(root: Path, arg: str) -> str:
    """Repository-relative name of a --file argument (absolute, cwd- or root-relative)."""
    candidates = [Path(arg)] if Path(arg).is_absolute() else [Path.cwd() / arg, root / arg]
    for path in candidates:
        if path.is_file():
            try:
                name = path.resolve().relative_to(root.resolve()).as_posix()
            except ValueError:
                raise InputError(f'{arg}: not under {root}') from None
            if Path(name).suffix.lower() not in SUFFIXES:
                raise InputError(f'{arg}: not a {"/".join(SUFFIXES)} source')
            return name
    raise InputError(f'{arg}: no such file')


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0],
                                 formatter_class=argparse.RawDescriptionHelpFormatter, epilog=__doc__)
    ap.add_argument('--summary', action='store_true', help='totals per rule beside the baseline')
    ap.add_argument('--file', action='append', default=[], metavar='PATH',
                    help='list one file\'s findings with line numbers (repeatable)')
    ap.add_argument('--json', action='store_true', help='machine-readable report')
    ap.add_argument('--update', action='store_true', help='rewrite the baseline to the current counts')
    ap.add_argument('--allow-increase', action='store_true', help='let --update raise counts')
    ap.add_argument('--baseline', type=Path, default=None, help='default: config/style_baseline.json')
    ap.add_argument('--root', type=Path, default=ROOT, help='repository root (default: this checkout)')
    args = ap.parse_args(argv)
    if hasattr(sys.stdout, 'reconfigure'):
        sys.stdout.reconfigure(errors='replace')
    root = args.root.resolve()
    baseline_path = args.baseline or root / 'config/style_baseline.json'
    if args.allow_increase and not args.update:
        print('--allow-increase only applies to --update', file=sys.stderr)
        return 2
    if args.update and args.file:
        print('--update rewrites the whole baseline; it takes no --file', file=sys.stderr)
        return 2
    if args.update:
        status, message = update(root, baseline_path, scan_tree(root), args.allow_increase)
        print(message, file=sys.stderr if status else sys.stdout)
        return status
    try:
        names = list(dict.fromkeys(resolve_file(root, arg) for arg in args.file)) or None
        baseline = load_baseline(baseline_path)
    except InputError as exc:
        print(exc, file=sys.stderr)
        return 2
    findings = ({name: scan_file(root, name) for name in names} if names else scan_tree(root))
    result = check(root, baseline_path, findings, baseline, names)
    current = {name: counts(found) for name, found in findings.items()}
    if args.json:
        increases = [dict(asdict(c), new_lines=[{'line': f.line, 'text': f.text}
                                                for f in result.new.get((c.file, c.rule), [])])
                     for c in result.increases]
        scope = baseline if names is None else {name: baseline.get(name, {}) for name in names}
        report = {'ok': result.ok, 'rules': {rule.id: rule.description for rule in RULES},
                  'files_scanned': len(findings), 'totals': totals(current),
                  'baseline_totals': totals(scope), 'increases': increases,
                  'decreases': [asdict(c) for c in result.decreases],
                  'files': {name: rules for name, rules in current.items() if rules}}
        if names:
            report['findings'] = {name: [asdict(f) for f in findings[name]] for name in names}
        print(json.dumps(report, indent=2))
        return 0 if result.ok else 1
    if names:
        for name in names:
            for f in findings[name]:
                print(f'{name}:{f.line}: {f.rule}: {f.text}')
            allowed = baseline.get(name, {})
            shown = ', '.join(f'{rule} {current[name].get(rule, 0)}/{allowed.get(rule, 0)}'
                              for rule in RULE_IDS if rule in current[name] or rule in allowed)
            print(f'{name}: {shown or "no findings"} (count/allowed)')
    elif args.summary:
        print(render_summary(current, baseline, len(findings)))
    if result.report:
        print(result.report)
    print(result.verdict)
    return 0 if result.ok else 1


if __name__ == '__main__':
    sys.exit(main())
