#!/usr/bin/env python3
"""Write hand-expanded minimum and maximum ternaries as `min(a, b)` and `max(a, b)` (ROADMAP W5 S5).

usage: PYTHONPATH=. python tools/min_max_macros.py [--apply] [--swapped] [--exclude NAME ...]
                                                   [--exclude-from FILE] [--report] [--json FILE] [PATH ...]

The decompiled source spells WINDEF.H's macros out: `a < b ? a : b` is `min(a, b)`, which
VC6's WINDEF.H defines as `(((a) < (b)) ? (a) : (b))`, and `a > b ? a : b` is `max(a, b)`.
Those two forms ("macro order") expand to the same expression the source holds, so the
object code cannot change. The other two, `a > b ? b : a` (`min(b, a)`) and
`a < b ? b : a` (`max(b, a)`), compare the operands the other way round once expanded;
VC6 may emit the compare in the other order, so they are rewritten only with --swapped,
and tools/objproof.py decides per unit whether they stay. `<=` and `>=` forms are not
the macros (they differ at equality, for signed zeros) and are left alone.

A ternary qualifies when its condition is exactly `A op B`, one relational operator at
the top level (no `&&`, `||`, `==`, `!=`, `&`, `^` or `|` there, which bind more loosely and
would make the condition larger than the comparison), and its two results are A and B
token for token. The condition may be parenthesised. Casts and template arguments in the
condition (`static_cast<...>`, a second `<` or `>`) are skipped. The operands keep their
text. A ternary already inside a grouping parenthesis (`x = (a < b ? a : b);`) loses
that parenthesis; a call's or a cast's stays. Units that use the macros must see
WINDEF.H's definitions: a unit that does not include windows.h fails to compile, and
objproof reports it.

Without PATHs it takes every tracked C/C++ file under src/ except src/sdk; a PATH may be
a directory. --exclude and --exclude-from work as in tools/brace_own_line.py. Before a
file is written the tool checks that a second run finds nothing more of the kinds it
rewrote. Without --apply it lists the totals and exits 0.
"""
from __future__ import annotations

import argparse
import json
import sys
from collections import Counter
from dataclasses import dataclass
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))

from tools import style_lint  # noqa: E402
from tools.brace_own_line import excluded, read_excludes, select_files  # noqa: E402
from tools.token_equiv import EOL, Token, _line_starts, tokenize  # noqa: E402

RELATIONAL = {'<', '>', '<=', '>='}
LOOSER = {'&&', '||', '==', '!=', '&', '^', '|'}          # bind more loosely than a relation
ASSIGN = {'=', '+=', '-=', '*=', '/=', '%=', '&=', '|=', '^=', '<<=', '>>='}
STOP_BEFORE = ASSIGN | {',', ';', '{', '}', '?', ':', 'return', 'case', 'throw', EOL}
OPEN, CLOSE = {'(': ')', '[': ']', '{': '}'}, {')': '(', ']': '[', '}': '{'}
CASTS = {'static_cast', 'reinterpret_cast', 'const_cast', 'dynamic_cast', 'template'}
GROUPING_BEFORE = ASSIGN | {'return', 'case', 'throw', ',', '(', '[', '?', ':', ';', '{', '}', '+', '-', '*',
                            '/', '%', '!', '~', '&', '&&', '||', '==', '!=', '|', '^', EOL}
SKIPPED_DIRS = ('src/sdk/',)


@dataclass(frozen=True)
class Edit:
    start: int          # index of the first replaced token
    end: int            # index past the last replaced token
    kind: str           # 'min' or 'max'
    order: str          # 'macro' or 'swapped'
    first: tuple[int, int]      # token span of the macro's first argument
    second: tuple[int, int]
    line: int


def matching_close(texts: list[str], i: int) -> int | None:
    """Index of the bracket closing texts[i], or None."""
    depth = 0
    for j in range(i, len(texts)):
        if texts[j] in OPEN:
            depth += 1
        elif texts[j] in CLOSE:
            depth -= 1
            if depth == 0:
                return j
    return None


def top_level(texts: list[str], lo: int, hi: int):
    """Indices in [lo, hi) at bracket depth 0 relative to lo."""
    depth = 0
    for j in range(lo, hi):
        t = texts[j]
        if t in CLOSE:
            depth -= 1
        if depth == 0 and t not in CLOSE:
            yield j
        if t in OPEN:
            depth += 1


def balanced(texts: list[str], lo: int, hi: int) -> bool:
    depth = 0
    for j in range(lo, hi):
        if texts[j] in OPEN:
            depth += 1
        elif texts[j] in CLOSE:
            depth -= 1
            if depth < 0:
                return False
    return depth == 0


def inner(texts: list[str], span: tuple[int, int]) -> tuple[int, int]:
    """`span` without enclosing parentheses that hold no top-level comma (the macro adds its own)."""
    lo, hi = span
    while (hi - lo >= 2 and texts[lo] == '(' and matching_close(texts, lo) == hi - 1
           and not any(texts[j] == ',' for j in top_level(texts, lo + 1, hi - 1))):
        lo, hi = lo + 1, hi - 1
    return lo, hi


def condition_start(texts: list[str], q: int) -> int | None:
    """First token of the logical-or-expression ending just before the `?` at q."""
    depth = 0
    j = q - 1
    while j >= 0:
        t = texts[j]
        if t in CLOSE:
            depth += 1
        elif t in OPEN:
            if depth == 0:
                return j + 1
            depth -= 1
        elif depth == 0 and t in STOP_BEFORE:
            return j + 1
        j -= 1
    return 0


def else_end(texts: list[str], colon: int) -> int:
    """Index past the conditional-expression that follows the `:` at colon."""
    depth = 0
    j = colon + 1
    while j < len(texts):
        t = texts[j]
        if t in OPEN:
            depth += 1
        elif t in CLOSE:
            if depth == 0:
                return j
            depth -= 1
        elif depth == 0 and t in (STOP_BEFORE - {'return', 'case', 'throw'}):
            return j
        j += 1
    return j


def plan_tokens(tokens: list[Token], swapped: bool) -> list[Edit]:
    texts = [t.text for t in tokens]
    edits: list[Edit] = []
    taken_until = -1
    for q, t in enumerate(texts):
        if t != '?' or q < taken_until or tokens[q].directive != -1:
            continue
        lo = condition_start(texts, q)
        if lo is None or lo >= q:
            continue
        clo, chi = lo, q
        if texts[clo] == '(' and matching_close(texts, clo) == chi - 1:
            clo, chi = clo + 1, chi - 1                  # a parenthesised condition
        if any(texts[j] in CASTS for j in range(clo, chi)):
            continue
        tops = list(top_level(texts, clo, chi))
        rel = [j for j in tops if texts[j] in RELATIONAL]
        if len(rel) != 1 or any(texts[j] in LOOSER | {'?', ':'} for j in tops):
            continue
        if sum(texts[j] in ('<', '>') for j in range(clo, chi)) != 1 and texts[rel[0]] in ('<', '>'):
            continue                                     # a template argument or a second comparison
        op = rel[0]
        a, b = (clo, op), (op + 1, chi)
        colon = next((j for j in top_level(texts, q + 1, len(texts)) if texts[j] in (':', ';', '?')), None)
        if colon is None or texts[colon] != ':':
            continue
        then = (q + 1, colon)
        end = else_end(texts, colon)
        if end < len(texts) and (texts[end] == '?' or texts[end] in ASSIGN):
            continue                                     # the else part is a larger expression
        other = (colon + 1, end)
        spans = [a, b, then, other]
        if any(s[0] >= s[1] or not balanced(texts, *s) for s in spans):
            continue
        a, b, then, other = (inner(texts, s) for s in spans)
        if any(s[0] >= s[1] for s in (a, b, then, other)):
            continue
        seq = lambda s: texts[s[0]:s[1]]
        if seq(a) == seq(b) or {tuple(seq(then)), tuple(seq(other))} != {tuple(seq(a)), tuple(seq(b))}:
            continue
        relation = texts[op]
        if relation not in ('<', '>'):
            continue
        picks_left = seq(then) == seq(a)
        kind = 'min' if (relation == '<') == picks_left else 'max'
        if picks_left:
            order, first, second = 'macro', a, b
        else:
            order, first, second = 'swapped', b, a
            if not swapped:
                continue
        start, stop = lo, end
        if (start > 0 and texts[start - 1] == '(' and stop < len(texts) and texts[stop] == ')'
                and matching_close(texts, start - 1) == stop):
            before = texts[start - 2] if start >= 2 else EOL
            if before in GROUPING_BEFORE:
                start, stop = start - 1, stop + 1        # drop a grouping parenthesis
        edits.append(Edit(start, stop, kind, order, first, second, tokens[q].line))
        taken_until = stop
    return edits


def source_span(text: str, starts: list[int], tokens: list[Token], lo: int, hi: int) -> tuple[int, int]:
    first, last = tokens[lo], tokens[hi - 1]
    begin = starts[first.line - 1] + first.column - 1
    end = starts[last.line - 1] + last.column - 1 + len(last.text)
    return begin, end


def plan_text(text: str, swapped: bool = False) -> list[Edit]:
    return plan_tokens(tokenize(text), swapped)


def apply_edits(text: str, edits: list[Edit]) -> str:
    tokens = tokenize(text)
    starts = _line_starts(text)
    for e in sorted(edits, key=lambda e: e.start, reverse=True):
        begin, end = source_span(text, starts, tokens, e.start, e.end)
        x = text[slice(*source_span(text, starts, tokens, *e.first))]
        y = text[slice(*source_span(text, starts, tokens, *e.second))]
        text = text[:begin] + f'{e.kind}({x}, {y})' + text[end:]
    return text


def rewrite(text: str, swapped: bool, rounds: int = 4) -> tuple[str, list[Edit]]:
    """`text` with every qualifying ternary rewritten; a rewrite can expose an enclosing one."""
    done: list[Edit] = []
    for _ in range(rounds):
        edits = plan_text(text, swapped)
        if not edits:
            break
        text = apply_edits(text, edits)
        done += edits
    return text, done


def check_result(path: str, new: str, swapped: bool) -> str | None:
    again = plan_text(new, swapped)
    if again:
        return f'{path}: a further run would still rewrite {len(again)} ternary(ies) (line {again[0].line})'
    return None


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0],
                                     formatter_class=argparse.RawDescriptionHelpFormatter, epilog=__doc__)
    parser.add_argument('paths', nargs='*', help='files or directories (default: every source under src/)')
    parser.add_argument('--apply', action='store_true', help='rewrite the files')
    parser.add_argument('--swapped', action='store_true', help='also rewrite the forms that compare the other way')
    parser.add_argument('--exclude', action='append', default=[], metavar='NAME',
                        help='path, directory or bare file name to leave alone (repeatable)')
    parser.add_argument('--exclude-from', action='append', default=[], type=Path, metavar='FILE',
                        help='file of names to leave alone, one per line')
    parser.add_argument('--report', action='store_true', help='print every ternary')
    parser.add_argument('--json', type=Path, help='write the edits and totals to this file')
    parser.add_argument('--root', type=Path, default=ROOT, help=argparse.SUPPRESS)
    args = parser.parse_args(argv)
    root = args.root.resolve()
    names = read_excludes(args.exclude, args.exclude_from)
    kinds: Counter = Counter()
    failures: list[str] = []
    rows = {}
    total = touched = skipped = 0
    for rel in select_files(root, args.paths, suffixes=style_lint.SUFFIXES):
        if rel.startswith(SKIPPED_DIRS) or excluded(rel, names):
            skipped += 1
            continue
        path = root / rel
        text = path.read_bytes().decode('latin-1')
        new, edits = rewrite(text, args.swapped)
        if not edits:
            continue
        problem = check_result(rel, new, args.swapped)
        if problem:
            failures.append(problem)
            continue
        touched += 1
        total += len(edits)
        kinds.update(f'{e.kind} {e.order}' for e in edits)
        rows[rel] = [{'line': e.line, 'kind': e.kind, 'order': e.order} for e in edits]
        if args.report:
            for e in edits:
                print(f'{rel}:{e.line}: {e.kind} ({e.order})')
        if args.apply:
            path.write_bytes(new.encode('latin-1'))
    print(f'{"rewrote" if args.apply else "would rewrite"} {total} ternaries in {touched} files'
          + (f' ({skipped} files skipped)' if skipped else ''))
    if kinds:
        print('  ' + ', '.join(f'{n} {k}' for k, n in sorted(kinds.items())))
    if args.json:
        args.json.write_text(json.dumps({'ternaries': total, 'files': touched, 'skipped': skipped,
                                         'kinds': dict(kinds), 'failures': failures, 'edits': rows},
                                        indent=1) + '\n', encoding='utf-8')
    for failure in failures:
        print(f'not written: {failure}', file=sys.stderr)
    return 1 if failures else 0


if __name__ == '__main__':
    sys.exit(main())
