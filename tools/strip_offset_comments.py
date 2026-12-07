#!/usr/bin/env python3
"""Remove offset and slot annotations the compiler's layouts confirm (ROADMAP W5 S2).

usage: PYTHONPATH=. python tools/strip_offset_comments.py [--apply] [--layout FILE] [--keep-sizes]
                                                           [--exclude PATH ...] [--report] [PATH ...]

Without PATHs it takes every tracked C/C++ file under src/. The annotations are
the ones `tools/layout_report.py --check` ties to a declaration: a member's
offset (`+0x1c8`, a bare `0x1c8`, a range, element offsets, `Class+0xNN`, its
size), a virtual method's slot (with the vtable offset and any retail address a
binding holds for it), a class's size or place. A comment changes only when
every annotation in it agrees with the layout VC6 gives; the annotation goes and
the descriptive text stays:

  int paused;  // +0x1c8: set by E while paused  ->  int paused;  // set by E while paused
  int count;   // +0x1cc                         ->  int count;
  // Slot 6: identity local matrices ...         ->  // Identity local matrices ...
  // 0x3c-byte binding of a control ...          ->  // Binding of a control ...
  struct Setup  // A bike's setup (0x5c bytes): ...  ->  // A bike's setup: ...

A comment stays as written when an annotation in it disagrees (a finding: see
check.md) or cannot be verified, when the text after the annotation continues
it (`Slot 12 is the shared body`, `+0x20 and this ...`), when a whole-line
comment would open with a parenthesis, or when it holds more than one
`(0xNN bytes)`. A whole-line comment holding only annotations goes with its
line; the remaining text of a whole-line comment gets a capital
(strip_address_comments.capitalise). --keep-sizes leaves every comment with a
size annotation alone.

The kept-text check: for every edited comment the tokens of the new text are
the tokens of the old one in order, less only annotation tokens and the
separators between them (difflib alignment, case-insensitive). A change that
fails it is not written; the tool reports it and exits 1.

The layouts come from work/layout/layout.json (`tools/layout_report.py`); the
tool stops when the code under src/ changed since that file was built (the
comparison ignores comments, so this tool's own edits keep it fresh). Without
--apply it lists the totals and exits 0; with --apply it rewrites the files in
place, line endings kept. Prove the result with
`PYTHONPATH=. python tools/token_equiv.py`: comments are the only change.
"""
from __future__ import annotations

import argparse
import difflib
import json
import re
import sys
from collections import Counter
from dataclasses import dataclass
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))

from mcm2tool.cxx_decls import scan  # noqa: E402
from tools import layout_report as L  # noqa: E402
from tools.strip_address_comments import capitalise, load_bindings  # noqa: E402

LAYOUT = ROOT / 'work/layout/layout.json'
TOKEN = re.compile(r'[A-Za-z0-9_]+|[^\sA-Za-z0-9_]')
SEPARATORS = set(',;:./-()')
LEADING_SEPARATORS = re.compile(r'^\s*(?:(?:[,;:/]|\.(?=\s|$)|-(?=\s))\s*)*')
# A word after `annotation ` that makes the rest continue the annotation.
CONTINUES = {'and', 'or', 'nor', 'to', 'through', 'thru'}
CONTINUES_SENTENCE = CONTINUES | {'is', 'are', 'was', 'were', 'has', 'have', 'had', 'sits', 'lives',
                                  'holds', 'of', 'in', 'at', 'on', 'for', 'with', 'from', 'by', 'than',
                                  'as', 'but', 'which', 'that', 'also', 'then'}


@dataclass
class Change:
    file: str
    line: int
    old: str                        # the old line (no line ending)
    new: str | None                 # the new line; None drops the line
    shape: str
    old_comment: str
    new_comment: str


def tokens(text: str) -> list[str]:
    return [t.lower() for t in TOKEN.findall(text)]


def kept_text_ok(old: str, new: str, removed: list[str]) -> bool:
    """Whether `new` is `old` less annotation tokens (those of `removed`) and separators only."""
    allowed = {t for text in removed for t in tokens(text)} | SEPARATORS
    a, b = tokens(old), tokens(new)
    for op, i1, i2, _, _ in difflib.SequenceMatcher(a=a, b=b, autojunk=False).get_opcodes():
        if op == 'equal':
            continue
        if op != 'delete' or any(t not in allowed for t in a[i1:i2]):
            return False
    return True


def shape_of(check: L.CommentCheck) -> str:
    kinds = []
    for item in check.items:
        kind = 'inline size' if check.shape == 'inline-size' else item.kind
        if kind not in kinds:
            kinds.append(kind)
    return f"{check.subject.kind}: {' + '.join(kinds)}"


def new_comment(check: L.CommentCheck, keep_sizes: bool) -> tuple[str | None, str]:
    """(the comment's new text, '') or (None, why it stays). '' as text removes the comment."""
    verdicts = {item.verdict for item in check.items}
    if 'disagree' in verdicts:
        return None, 'kept: an annotation disagrees'
    if 'unverifiable' in verdicts:
        return None, 'kept: an annotation cannot be verified'
    if keep_sizes and any(item.kind == 'size' for item in check.items):
        return None, 'kept: a size (--keep-sizes)'
    text = check.text
    if check.shape == 'inline-size':
        if len(L.INLINE_SIZE.findall(text)) > 1:
            return None, 'kept: several sizes'
        item = check.items[0]
        return (text[:item.start] + text[item.end:]).rstrip(), ''
    rest = text[check.lead_end:]
    follow = re.match(r' ([A-Za-z]+)\b', rest)
    if follow:
        words = CONTINUES if check.position == 'trailing' else CONTINUES_SENTENCE
        if follow.group(1) in words:
            return None, 'kept: the text continues the annotation'
    remainder = LEADING_SEPARATORS.sub('', rest).rstrip()
    if check.position == 'block' and remainder:
        if remainder.startswith('('):
            return None, 'kept: the text would open with a parenthesis'
        remainder = capitalise(remainder)
    space = text[:len(text) - len(text.lstrip())] or ' '
    return (space + remainder if remainder else ''), ''


def plan_text(rel: str, text: str, model: L.LayoutModel, by_va, keep_sizes: bool = False
              ) -> tuple[list[Change], Counter, list[str]]:
    """The changes for one file, the count of comments kept by reason, and kept-text failures."""
    sd = scan(text)
    lines = text.replace('\r\n', '\n').split('\n')
    changes: list[Change] = []
    kept: Counter = Counter()
    failures: list[str] = []
    for check in L.check_source(rel, text, model, by_va, sd):
        comment = sd.comments[check.line]
        line = lines[check.line - 1]
        if line.rstrip().endswith('\\'):
            kept['kept: a continued line'] += 1
            continue
        replacement, why = new_comment(check, keep_sizes)
        if replacement is None:
            kept[why] += 1
            continue
        if not kept_text_ok(check.text, replacement, [item.text for item in check.items]):
            failures.append(f'{rel}:{check.line}: {check.text.strip()!r} -> {replacement.strip()!r}')
            continue
        code = line[:comment.column]
        if replacement:
            new_line = code + '//' + replacement
        elif comment.trailing:
            new_line = code.rstrip()
        else:
            new_line = None
        changes.append(Change(rel, check.line, line, new_line, shape_of(check), check.text.strip(),
                              replacement.strip()))
    return changes, kept, failures


def apply_changes(text: str, changes: list[Change]) -> str:
    """`text` with the changes made; each line keeps its own ending."""
    rows = text.split('\n')
    by_line = {c.line: c for c in changes}
    out = []
    for number, row in enumerate(rows, 1):
        change = by_line.get(number)
        if change is None:
            out.append(row)
            continue
        cr = '\r' if row.endswith('\r') else ''
        if (row[:-1] if cr else row) != change.old:
            raise ValueError(f'{change.file}:{number}: the line changed since it was planned')
        if change.new is not None:
            out.append(change.new + cr)
    return '\n'.join(out)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('paths', nargs='*')
    parser.add_argument('--apply', action='store_true', help='rewrite the files')
    parser.add_argument('--layout', type=Path, default=LAYOUT, help='layout.json from tools/layout_report.py')
    parser.add_argument('--keep-sizes', action='store_true', help='leave comments with a size annotation alone')
    parser.add_argument('--exclude', action='append', default=[], help='path to leave alone (repeatable)')
    parser.add_argument('--report', action='store_true', help='print every change')
    parser.add_argument('--json', type=Path, help='write every change and the totals to this file')
    args = parser.parse_args(argv)
    if not args.layout.is_file():
        print(f'{args.layout} is missing: run tools/layout_report.py first', file=sys.stderr)
        return 2
    model = L.load_model(args.layout)
    files = L.tracked_sources(ROOT)
    if model.data.get('code_sha256') != L.code_digest(ROOT, files):
        print('the code under src/ changed since the layouts were built: rerun tools/layout_report.py',
              file=sys.stderr)
        return 2
    by_va = load_bindings(ROOT)
    excluded = {Path(p).as_posix() for p in args.exclude}
    paths = [Path(p).as_posix() for p in args.paths] or files
    shapes: Counter = Counter()
    outcomes: Counter = Counter()
    kept: Counter = Counter()
    failures: list[str] = []
    rows = []
    total = touched = 0
    for rel in paths:
        if rel in excluded:
            continue
        path = ROOT / rel
        text = path.read_bytes().decode('latin-1')
        changes, file_kept, file_failures = plan_text(rel, text, model, by_va, args.keep_sizes)
        kept.update(file_kept)
        failures += file_failures
        if not changes:
            continue
        touched += 1
        total += len(changes)
        for change in changes:
            shapes[change.shape] += 1
            outcomes['line removed' if change.new is None else 'comment removed' if not change.new_comment
                     else 'annotation removed, text kept'] += 1
            rows.append({'file': change.file, 'line': change.line, 'shape': change.shape,
                         'old': change.old_comment, 'new': change.new_comment, 'line_removed': change.new is None})
            if args.report:
                print(f'{rel}:{change.line}: {change.old_comment!r} -> {change.new_comment!r}')
        if args.apply and not file_failures:
            path.write_bytes(apply_changes(text, changes).encode('latin-1'))
    print(f'{"changed" if args.apply else "would change"} {total} comments in {touched} files')
    for name, counter in (('by shape', shapes), ('by outcome', outcomes), ('left as written', kept)):
        print(f'  {name}: ' + ', '.join(f'{v} {k}' for k, v in counter.most_common()))
    if args.json:
        args.json.write_text(json.dumps({'changes': total, 'files': touched, 'shapes': dict(shapes),
                                         'outcomes': dict(outcomes), 'kept': dict(kept),
                                         'failures': failures, 'edits': rows}, indent=1) + '\n',
                             encoding='utf-8')
    for failure in failures:
        print(f'kept-text check failed (not written): {failure}', file=sys.stderr)
    return 1 if failures else 0


if __name__ == '__main__':
    sys.exit(main())
