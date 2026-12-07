#!/usr/bin/env python3
"""Wrap each header in an `#ifndef NAME_H` / `#define NAME_H` ... `#endif` guard (ROADMAP W5 S4).

usage: PYTHONPATH=. python tools/include_guards.py [--apply] [--exclude NAME ...] [--exclude-from FILE]
                                                    [--report] [--json FILE] [PATH ...]

Without PATHs it takes every tracked header under src/; a PATH may be a
directory. NAME is the file name in capitals with an underscore between its
words, as tools/style_lint.py guard_name spells it (CameraState.h ->
CAMERA_STATE_H, Math3D.h -> MATH3D_H), and `#endif` carries no comment. Per
header:

  add       `#pragma once` becomes the `#ifndef`/`#define` pair, and `#endif`
            closes the file after a blank line. The pair takes the pragma's
            place, below a comment above the pragma; where the header's leading
            comment comes after the pragma, the pair goes below that comment
            instead (SOURCE_STYLE.md: the header's comment comes first).
  rename    a guard spelled otherwise (MCM2_PHYSICS_COMMON_MATH3D_H, KRUSTYBIKE_H)
            takes NAME on its `#ifndef`, `#define` and any `#endif` comment; a
            `#pragma once` beside it goes. A conditional elsewhere that tests the
            old name (`#ifdef OLD`) is rewritten with it; a use of the old name
            in code, or in a file left out of the run, refuses the rename.
  leave     a header with neither a guard nor `#pragma once` may be meant to be
            included more than once: it is reported and left alone.
  refuse    nothing is written when two headers under src/ would share a guard
            (case ignored: Math3D.h and math3d.h, or core/DebugAlloc.h and
            DebugAlloc.h, spell the same NAME, and the second one included would
            silently vanish), when NAME already means something else under src/,
            samples/ or tests/fixtures/, when a guard does not wrap its file, or
            when `#pragma once` sits inside a conditional or shares its line with
            a comment.

A header left out of the run (--exclude) still holds its guard name, or the one
its file name spells, against the others. An --exclude NAME is a repository
path, a directory or a bare file name; --exclude-from reads names from a file.

Before anything is written, each edited header is checked: the lint's
include-guard and pragma-once rules pass, its tokens less the guard and pragma
lines are unchanged (tools/token_equiv.py compare_text), and a second run plans
nothing. Without --apply it lists the plan and exits 0 (1 when a header is
refused); with --apply it writes the headers, each keeping its line endings.
--json records per file the lines inserted (`inserted_after`) and removed
(`deleted`), in old numbering, so quoted line numbers can be mapped.
"""
from __future__ import annotations

import argparse
import json
import re
import sys
from collections import Counter, defaultdict
from dataclasses import dataclass, field
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))

from tools import style_lint  # noqa: E402
from tools.brace_own_line import excluded, read_excludes, select_files  # noqa: E402
from tools.token_equiv import compare_text, tokenize  # noqa: E402

# Trees whose C/C++ files are searched for other uses of a guard name.
USE_ROOTS = ('src', 'samples', 'tests/fixtures')
CXX_SUFFIXES = ('.c', '.cpp', '.h', '.hpp', '.inl')
CONDITIONAL = re.compile(r'\s*#\s*(?:if|ifdef|ifndef|elif|undef)\b')


@dataclass
class Plan:
    file: str
    action: str                     # add, rename, ok, leave, refuse
    guard: str | None = None        # the guard after the edit
    old: str | None = None          # the guard it replaces (rename)
    reason: str = ''
    new_text: str | None = None
    inserted_after: list[int] = field(default_factory=list)
    deleted: list[int] = field(default_factory=list)


def eol_of(text: str) -> str:
    return '\r\n' if '\r\n' in text else '\n'


def rename_in_line(row: str, old: str, new: str) -> str:
    return re.sub(r'\b' + re.escape(old) + r'\b', new, row)


def conditional_depths(code: list[str]) -> dict[int, int]:
    """Line -> how many #if/#ifdef/#ifndef blocks are open on it."""
    depth, out, continued = 0, {}, False
    for n, text in enumerate(code, 1):
        out[n] = depth
        stripped = text.strip()
        if continued:
            continued = stripped.endswith('\\')
            continue
        if stripped.startswith('#'):
            continued = stripped.endswith('\\')
            word = style_lint.DIRECTIVE.match(stripped).group(1)
            if word in ('if', 'ifdef', 'ifndef'):
                depth += 1
            elif word == 'endif':
                depth -= 1
    return out


def leading_comment_after(raw: list[str], code: list[str], pragma: int) -> tuple[int, int] | None:
    """The first and last line of the comment that leads a header from below its opening pragma.

    None when a comment sits above the pragma (it leads the file already), when,
    past blank lines, code rather than a comment follows the pragma, or when the
    comment holds a `//!` tag, which belongs on the line before its definition.
    """
    if any(row.strip() for row in raw[:pragma - 1]):
        return None
    n = pragma + 1
    while n <= len(raw) and not raw[n - 1].strip():
        n += 1
    start = n
    while n <= len(raw) and raw[n - 1].strip() and not code[n - 1].strip():
        n += 1
    if n == start or any(row.lstrip().startswith('//!') for row in raw[start - 1:n - 1]):
        return None
    return start, n - 1


def plan_header(path: str, text: str) -> Plan:
    """What the header at repository path `path` needs, with its new text (collisions aside)."""
    if '\r' in text.replace('\r\n', ''):
        return Plan(path, 'refuse', reason='a carriage return outside a CRLF line ending')
    name = style_lint.guard_name(path)
    lexed = style_lint.lex(text)
    code = lexed.code
    rows = text.split('\n')                 # each row keeps its '\r'
    raw = [row[:-1] if row.endswith('\r') else row for row in rows]
    pragmas = [n for n, line in enumerate(code, 1) if style_lint.PRAGMA_ONCE.match(line)]
    guard, problem = style_lint.find_guard(path, code)
    depths = conditional_depths(code)
    for n in pragmas:
        inside_guard = guard is not None and guard.ifndef_line < n < guard.endif_line
        if depths[n] != (1 if inside_guard else 0):
            return Plan(path, 'refuse', reason=f'line {n}: #pragma once inside a conditional')
        if raw[n - 1].strip() != code[n - 1].strip():
            return Plan(path, 'refuse', reason=f'line {n}: a comment shares the #pragma once line')
    if guard is None and not pragmas:
        if problem[1].startswith('no #ifndef'):
            return Plan(path, 'leave', reason='neither a guard nor #pragma once: it may be meant to be '
                                              'included more than once')
        return Plan(path, 'refuse', reason=f'line {problem[0]}: {problem[1]}')
    if guard is not None and guard.name == name and not pragmas:
        return Plan(path, 'ok', guard=name)

    replace: dict[int, list[str]] = {}      # old line -> its new rows (empty: deleted)
    inserted_after: list[int] = []
    deleted: list[int] = []
    tail = ''
    if guard is None:
        # A #pragma once header: the guard opens before the first code line, and
        # below the header's leading comment where that comment followed the pragma.
        first = next(n for n, line in enumerate(code, 1) if line.strip())
        cr = '\r' if rows[first - 1].endswith('\r') else ''
        opening = [f'#ifndef {name}{cr}', f'#define {name}{cr}']
        comment = leading_comment_after(raw, code, first) if first in pragmas else None
        if comment is not None:
            start, end = comment
            for n in range(first, start):           # the pragma and the blank lines after it
                replace[n] = []
                deleted.append(n)
            gap = [cr] if end < len(raw) and raw[end].strip() else []   # a blank line before code
            replace[end] = [rows[end - 1]] + opening + gap
            inserted_after += [end] * (len(opening) + len(gap))
        elif first in pragmas:
            replace[first] = opening
            inserted_after.append(first)
        else:
            replace[first] = opening + [rows[first - 1]]
            inserted_after += [first - 1, first - 1]
        for n in pragmas:
            if n != first:
                replace[n] = []
                deleted.append(n)
        eol = eol_of(text)
        if not text.endswith('\n'):
            tail = eol + eol + '#endif' + eol
        elif text.endswith('\n\n') or text.endswith('\n\r\n'):
            tail = '#endif' + eol
        else:
            tail = eol + '#endif' + eol
        plan = Plan(path, 'add', guard=name)
    else:
        for n in (guard.ifndef_line, guard.define_line, guard.endif_line):
            replace[n] = [rename_in_line(rows[n - 1], guard.name, name)]
        for n in pragmas:
            replace[n] = []
            deleted.append(n)
        plan = Plan(path, 'rename' if guard.name != name else 'drop-pragma', guard=name,
                    old=guard.name if guard.name != name else None)
        if guard.name != name:
            uses = [n for n, line in enumerate(code, 1)
                    if n not in (guard.ifndef_line, guard.define_line, guard.endif_line)
                    and re.search(r'\b' + re.escape(guard.name) + r'\b', line)]
            if uses:
                return Plan(path, 'refuse', guard=name, old=guard.name,
                            reason=f'line {uses[0]}: the header uses its guard {guard.name} itself')
    out = []
    for n, row in enumerate(rows, 1):
        out.extend(replace.get(n, [row]))
    plan.new_text = '\n'.join(out) + tail
    if tail:
        last = len(rows) - (1 if text.endswith('\n') else 0)
        inserted_after += [last] * (tail.count('\n') - (0 if text.endswith('\n') else 1))
    plan.inserted_after = sorted(inserted_after)
    plan.deleted = sorted(deleted)
    return plan


def strip_guard(path: str, text: str) -> str:
    """`text` with its guard and #pragma once lines blanked, for comparing the rest."""
    code = style_lint.lex(text).code
    guard, _ = style_lint.find_guard(path, code)
    drop = {n for n, line in enumerate(code, 1) if style_lint.PRAGMA_ONCE.match(line)}
    if guard is not None:
        drop |= {guard.ifndef_line, guard.define_line, guard.endif_line}
    rows = text.split('\n')
    return '\n'.join('' if n in drop else row for n, row in enumerate(rows, 1))


def check_header(plan: Plan, old_text: str) -> str | None:
    """Why the planned text may not be written, or None."""
    new = plan.new_text
    code = style_lint.lex(new).code
    guard, problem = style_lint.find_guard(plan.file, code)
    if problem or guard is None or guard.name != plan.guard:
        return f'the result fails the include-guard rule ({problem})'
    if any(style_lint.PRAGMA_ONCE.match(line) for line in code):
        return 'the result still has #pragma once'
    result = compare_text(plan.file, strip_guard(plan.file, old_text), strip_guard(plan.file, new))
    if result.status != 'equivalent':
        return f'more than the guard changed ({result.difference})'
    again = plan_header(plan.file, new)
    if again.action != 'ok':
        return f'a second run would still {again.action} it'
    return None


def tracked_cxx(root: Path) -> list[str]:
    listed = style_lint.git(root, 'ls-files', '-z', '--', *USE_ROOTS)
    if listed is None:
        names = [p.relative_to(root).as_posix() for top in USE_ROOTS
                 for p in (root / top).rglob('*') if p.is_file()]
    else:
        names = [name for name in listed.split('\0') if name]
    return sorted(name for name in names
                  if Path(name).suffix.lower() in CXX_SUFFIXES and (root / name).is_file())


@dataclass
class Use:
    file: str
    line: int
    kind: str           # conditional, code, comment


def find_uses(texts: dict[str, str], names: set[str]) -> dict[str, list[Use]]:
    """Every whole-word use of each name in `texts`: in a conditional directive, other code or a comment."""
    out: dict[str, list[Use]] = defaultdict(list)
    if not names:
        return out
    pattern = re.compile(r'\b(' + '|'.join(sorted(map(re.escape, names))) + r')\b')
    for rel, text in texts.items():
        if not pattern.search(text):
            continue
        code = style_lint.lex(text).code
        rows = text.replace('\r\n', '\n').split('\n')
        for n, row in enumerate(rows, 1):
            in_code = {m.group(1) for m in pattern.finditer(code[n - 1])}
            for m in pattern.finditer(row):
                word = m.group(1)
                kind = ('comment' if word not in in_code
                        else 'conditional' if CONDITIONAL.match(code[n - 1]) else 'code')
                out[word].append(Use(rel, n, kind))
    return out


def plan_tree(root: Path, selected: list[str], names: set[str]) -> tuple[list[Plan], dict[str, str]]:
    """Plans for the selected headers, collisions and uses settled, and the rewritten other files."""
    headers = [rel for rel in style_lint.source_files(root) if rel.endswith('.h')]
    texts = {rel: (root / rel).read_bytes().decode('latin-1') for rel in tracked_cxx(root)}
    for rel in headers:
        texts.setdefault(rel, (root / rel).read_bytes().decode('latin-1'))
    plans = {}
    for rel in selected:
        if rel.endswith('.h') and not excluded(rel, names):
            plans[rel] = plan_header(rel, texts[rel])
    writing = {rel: plan for rel, plan in plans.items() if plan.new_text is not None}

    # Each header's guard once the run is done: planned, present, or the one its name spells.
    final: dict[str, str] = {}
    for rel in headers:
        plan = writing.get(rel)
        if plan is not None:
            final[rel] = plan.guard
            continue
        code = style_lint.lex(texts[rel]).code
        guard, _ = style_lint.find_guard(rel, code)
        if guard is not None:
            final[rel] = guard.name
        elif any(style_lint.PRAGMA_ONCE.match(line) for line in code):
            final[rel] = style_lint.guard_name(rel)
    by_name: dict[str, list[str]] = defaultdict(list)
    for rel, guard in final.items():
        by_name[guard.upper()].append(rel)
    for rel, plan in list(writing.items()):
        others = [other for other in by_name[plan.guard.upper()] if other != rel]
        if others:
            plans[rel] = Plan(rel, 'refuse', guard=plan.guard, old=plan.old,
                              reason=f'{plan.guard} is also the guard of {", ".join(others)}')
            del writing[rel]

    # A new name must mean nothing else; an old name's other uses move with it.
    new_names = {plan.guard for plan in writing.values()}
    old_names = {plan.old for plan in writing.values() if plan.old}
    uses = find_uses(texts, new_names | old_names)
    rewrites: dict[str, dict[int, list[tuple[str, str]]]] = defaultdict(lambda: defaultdict(list))
    for rel, plan in list(writing.items()):
        clash = [u for u in uses.get(plan.guard, []) if u.file != rel and u.kind != 'comment']
        if clash:
            u = clash[0]
            plans[rel] = Plan(rel, 'refuse', guard=plan.guard, old=plan.old,
                              reason=f'{plan.guard} is already used in {u.file}:{u.line}')
            del writing[rel]
            continue
        if not plan.old:
            continue
        others = [u for u in uses.get(plan.old, []) if u.file != rel and u.kind != 'comment']
        blocked = [u for u in others if u.kind == 'code' or excluded(u.file, names)
                   or not u.file.startswith('src/')]
        if blocked:
            u = blocked[0]
            plans[rel] = Plan(rel, 'refuse', guard=plan.guard, old=plan.old,
                              reason=f'{plan.old} is used in {u.file}:{u.line} ({u.kind}), '
                                     'which this run may not rewrite')
            del writing[rel]
            continue
        for u in others:
            rewrites[u.file][u.line].append((plan.old, plan.guard))
    edited: dict[str, tuple[str, set[tuple[str, str]]]] = {}
    for rel, lines in rewrites.items():
        rows = texts[rel].split('\n')
        renamed = set()
        for n, pairs in lines.items():
            for old, new in pairs:
                rows[n - 1] = rename_in_line(rows[n - 1], old, new)
                renamed.add((old, new))
        edited[rel] = ('\n'.join(rows), renamed)
    return [plans[rel] for rel in sorted(plans)], edited


def check_rewrite(old: str, new: str, renamed: set[tuple[str, str]]) -> str | None:
    """Why a rewritten conditional changed more than the renamed guard names, or None."""
    a, b = tokenize(old), tokenize(new)
    if len(a) != len(b):
        return 'the token count changed'
    changed = [(x.text, y.text) for x, y in zip(a, b) if x.text != y.text]
    if not changed:
        return 'nothing changed'
    stray = [pair for pair in changed if pair not in renamed]
    return f'{stray[0][0]} became {stray[0][1]}' if stray else None


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0],
                                     formatter_class=argparse.RawDescriptionHelpFormatter, epilog=__doc__)
    parser.add_argument('paths', nargs='*', help='headers or directories (default: every header under src/)')
    parser.add_argument('--apply', action='store_true', help='rewrite the headers')
    parser.add_argument('--exclude', action='append', default=[], metavar='NAME',
                        help='path, directory or bare file name to leave alone (repeatable)')
    parser.add_argument('--exclude-from', action='append', default=[], type=Path, metavar='FILE',
                        help='file of names to leave alone, one per line')
    parser.add_argument('--report', action='store_true', help='print every header that changes')
    parser.add_argument('--json', type=Path, help='write the plan to this file')
    parser.add_argument('--root', type=Path, default=ROOT, help=argparse.SUPPRESS)
    args = parser.parse_args(argv)
    root = args.root.resolve()
    names = read_excludes(args.exclude, args.exclude_from)
    selected = select_files(root, args.paths, suffixes=('.h',))
    plans, edited = plan_tree(root, selected, names)
    failures = []
    for plan in plans:
        if plan.new_text is None:
            continue
        old = (root / plan.file).read_bytes().decode('latin-1')
        problem = check_header(plan, old)
        if problem:
            failures.append(f'{plan.file}: {problem}')
    for rel, (text, renamed) in edited.items():
        problem = check_rewrite((root / rel).read_bytes().decode('latin-1'), text, renamed)
        if problem:
            failures.append(f'{rel}: {problem}')
    actions = Counter(plan.action for plan in plans)
    for plan in plans:
        if plan.action in ('leave', 'refuse'):
            print(f'{plan.action}: {plan.file}: {plan.reason}')
        elif args.report and plan.action != 'ok':
            print(f'{plan.action}: {plan.file}: {plan.old + " -> " if plan.old else ""}{plan.guard}')
    for rel in sorted(edited):
        print(f'rewrite: {rel}: a conditional on a renamed guard')
    print(f'{"wrote" if args.apply and not failures else "would write"} '
          + ', '.join(f'{actions[a]} {a}' for a in ('add', 'rename', 'drop-pragma', 'ok', 'leave', 'refuse')
                      if actions[a])
          + f' ({len(plans)} headers)')
    if args.json:
        args.json.write_text(json.dumps({
            'actions': dict(actions), 'failures': failures, 'rewrites': sorted(edited),
            'headers': {plan.file: {'action': plan.action, 'guard': plan.guard, 'old': plan.old,
                                    'reason': plan.reason, 'inserted_after': plan.inserted_after,
                                    'deleted': plan.deleted} for plan in plans}}, indent=1) + '\n',
            encoding='utf-8')
    for failure in failures:
        print(f'not written: {failure}', file=sys.stderr)
    if failures:
        return 1
    if args.apply:
        for plan in plans:
            if plan.new_text is not None:
                (root / plan.file).write_bytes(plan.new_text.encode('latin-1'))
        for rel, (text, _) in edited.items():
            (root / rel).write_bytes(text.encode('latin-1'))
    return 1 if actions['refuse'] else 0


if __name__ == '__main__':
    sys.exit(main())
