#!/usr/bin/env python3
"""Lever-propagation scan: match the open S rows' first divergences against closed cases.

A closed case is a function that was a measured near miss and is now exact:
its signature is the first divergence it had before the fix, its lever what
the fix said. The table is generated, never hand-kept, into
work/lever-scan/closed_cases.json from:

- the first-parent history of config/functions.json: a measured row that
  leaves the registry while its VA is exact closes at the commit that dropped
  it, with the row's last measured first divergence, shape and reason;
- the first-parent history of the near-miss index the registry replaced
  (deleted 2026-12-07, so read from history only): a row deleted for good
  while its VA is exact closes at the commit that deleted it. Its "what
  differs" note gives the signature: windows written `ours` vs `retail`,
  "retail adds `...`", "retail lacks `...`", frame sizes ours vs retail and
  slot notes, plus the row's class;
- the lever of each case: the paragraphs that the closing commit (for a
  merge, the side commit that dropped the row) added to docs/*.md and that
  name the VA, then the paragraphs of today's docs that name it (the
  source-shape levers of docs/MATCHING.md first, then the VC6_* rule
  docs, then the unit docs), then the closing commit's message;
- the rule levers, matched by family and quoted instructions alone: each
  source-shape lever of docs/MATCHING.md with its category, and the first
  paragraph of each section of the VC6_* and INLINE_ASM* docs.

An open row's signature is its config/functions.json measured first
divergence (retail and built instruction), shape and S reason; the list of
open rows is the one docs/NONEXACT.md renders. Both sides are normalised as
the index wrote instructions (size prefixes dropped, frame displacements N,
branch targets @, addresses G) and compared at four levels: as written, with
registers abstracted, as operand kinds, as mnemonics. A level counts for
more when few closed cases share the key. Families (x87 operand order, x87
form, frame slot, frame size, register, zero register, control flow, call,
spill, scheduling, inline, constant, dead code) come from the instructions,
the reason's category, the shape's masked diff counts and the lever texts,
each weighted by how rare it is among the cases; distinctive words shared by
the reason and a case's lever add the rest. Each row gets its best closed
cases and rule levers, and the tools/mutation_search.py kinds its families
point at, in work/lever-scan/scan.json and scan.md.

  python tools/lever_scan.py                      # every S row of config/functions.json
  python tools/lever_scan.py --va 0x0047b490 --top 8
  python tools/lever_scan.py --census work/.../la/report.json   # exact VAs from a strict census
  python tools/lever_scan.py --rebuild            # ignore the cached history tables

Without --census a VA counts as exact when a bindings file binds it and
config/functions.json has no measured row for it.
"""
from __future__ import annotations

import argparse
import json
import math
import re
import subprocess
import sys
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))

REGISTRY = 'config/functions.json'
INDEX = 'docs/NEAR_MISS_INDEX.md'       # read from history only; deleted 2026-12-07
OUT = ROOT / 'work/lever-scan'
RULE_DOCS = ('MATCHING.md', 'compiler/OPERAND_ORDER.md', 'compiler/PATTERN_CORPUS.md', 'compiler/FRAME_LAYOUT.md',
             'compiler/ZERO_REGISTER.md', 'compiler/SHRINK_WRAP.md', 'compiler/INLINE_BUDGET.md', 'compiler/INLINE_ASM.md')
# MATCHING.md is read for its levers section only (doc_levers).
NOT_LEVER_DOCS = frozenset({'NONEXACT.md', 'NEAR_MISS_INDEX.md', 'HANDOFF.md', 'ROADMAP.md',
                            'STATUS.md', 'REBUILD_GAPS.md', 'UNITS.md', 'README.md', 'NAMING.md'})
CATEGORY_FAMILY = {'frame slots': 'frame-slot', 'x87 operand and term order': 'x87-order',
                   'scheduling': 'scheduling', 'register choice': 'register', 'control flow': 'control-flow'}
FAMILY_KINDS = {
    'x87-order': ('commute', 'compound', 'fold', 'introduce'),
    'x87-form': ('fold', 'introduce', 'compound'),
    'frame-slot': ('declplace', 'swap', 'fold', 'introduce'),
    'frame-size': ('declplace', 'fold', 'introduce'),
    'register': ('swap', 'commute', 'fold', 'introduce'),
    'zero-register': ('nullcmp', 'fold', 'introduce', 'declplace'),
    'control-flow': ('invert', 'loop', 'swap', 'nullcmp'),
    'call': ('swap',),
    'spill': ('declplace', 'fold', 'introduce'),
    'scheduling': ('swap', 'commute', 'declplace'),
    'constant': ('fold', 'introduce'),
}
KEYWORDS = [   # (family, phrases) for prose: reasons, lever texts, commit messages
    ('x87-order', ('x87 operand', 'operand order', 'term order', 'leaf-age', 'leaf age', 'fxch', 'stack order',
                   'reads its factors', 'the other way round')),
    ('x87-form', ('operand form', 'fld st(0)', 'fstp st(0)', 'double-held', 'square', 'kept on the stack',
                  'fistp', 'x87 form')),
    ('frame-slot', ('slot', 'frame layout', 'stack home', 'declared in', 'declaration order', 'block-scoped',
                    'sibling block')),
    ('frame-size', ('frame 0x', 'sub esp', 'frame size', 'locals are', 'bytes larger', 'bytes smaller')),
    ('register', ('register choice', 'rotation', 'scratch register', 'register allocation')),
    ('zero-register', ('zero register', 'constant register', 'caches 0', 'immediate')),
    ('control-flow', ('block layout', 'branch', 'cross-jump', 'do-while', 'while (1)', 'if/else', 'code placement',
                      'return copy', 'tail merge', 'epilogue')),
    ('call', ('call order', 'argument order', 'by-value', 'calling convention')),
    ('inline', ('inline boundary', 'inlined', 'out of line', 'inline helper')),
    ('spill', ('spill', 'reload', 'kept in a register', 'reads again', 'read again')),
    ('scheduling', ('schedul', 'tie-break', 'declaration count', 'hoist', 'one load earlier')),
    ('constant', ('reciprocal', '__real', 'constant pool')),
    ('dead-code', ('dead store', 'dead code')),
]
MNEMONIC = re.compile(r'^(?:rep\s+)?(?:mov|movzx|movsx|lea|push|pop|add|adc|sub|sbb|imul|mul|idiv|div|xor|and|or|test|'
                      r'cmp|j[a-z]{1,3}|call|ret|f[a-z]{1,6}|inc|dec|shl|shr|sar|sal|neg|not|cdq|set[a-z]{1,3}|'
                      r'sahf|stos[bwd]?|movs[bwd]?|nop|xchg|leave)\b')
REG = re.compile(r'\b(e?[abcd]x|[abcd][lh]|e?si|e?di|e?bp|e?sp)\b')
VA = re.compile(r'\b0x(00[0-9a-fA-F]{6}|[0-9a-fA-F]{6})\b')
STOP = frozenset('''this that with from than then when where which while into onto have has had were was are
the and for not but its it's their there these those them they what each every some same other only once
also more most less least both either neither very just still even does done doing being been such like
retail ours built body source function functions instruction instructions code byte bytes form forms
exact match matches matched matching near miss row rows case cases unit units line lines first second
reads read keeps keep takes take gives give makes make uses used using against before after above below
between around about without within through same one two three four five'''.split())


# --------------------------------------------------------------------------
# Instruction signatures
# --------------------------------------------------------------------------

def canon(insn: str | None) -> str | None:
    """An instruction as the index wrote it: lower case, no size prefixes, frame N, labels @, addresses G."""
    if insn is None:
        return None
    s = insn.strip().lower().replace('~', '').strip()
    if not s:
        return None
    s = re.sub(r'\b(byte|word|dword|qword|tbyte|xmmword) ptr ', '', s)
    s = re.sub(r'\[(esp|ebp)\]', r'[\1 + N]', s)
    s = re.sub(r'\[(esp|ebp) [+-] (?:0x[0-9a-f]+|\d+|n)\]', r'[\1 + N]', s)
    m = re.match(r'^(j[a-z]+|call|loop[a-z]*)\s+(.*)$', s)
    if m:
        s = f'{m.group(1)} @'
    s = re.sub(r'\b0x[0-9a-f]{6,}\b', 'G', s)
    if 'fs:' not in s:
        s = re.sub(r'\b(x|a)\b(?=\]|$|,)', 'G', s)
    return re.sub(r'\s+', ' ', s)


LEVELS = ((4, 'exact'), (3, 'reg'), (2, 'kind'), (1, 'mnem'))


def abstract(insn: str | None, how: str) -> str | None:
    """`exact` as is; `reg`: registers named r; `kind`: operands as r, fr (frame), m, i, st, @; `mnem`."""
    if insn is None or how == 'exact':
        return insn
    if how == 'reg':
        return REG.sub('r', insn)
    m = insn.split(' ', 1)
    if how == 'mnem' or len(m) == 1:
        return m[0]
    kinds = []
    for op in (o.strip() for o in m[1].split(',')):
        if op.startswith('st'):
            kinds.append('st')
        elif op == '@':
            kinds.append('@')
        elif '[esp' in op or '[ebp' in op:
            kinds.append('fr')
        elif '[' in op:
            kinds.append('m')
        elif REG.fullmatch(op):
            kinds.append('r')
        else:
            kinds.append('i')
    return m[0] + ' ' + ','.join(kinds)


def pair_key(pair, how: str) -> tuple | None:
    if not pair or (pair[0] is None and pair[1] is None):
        return None
    return tuple(abstract(x, how) for x in pair)


def level(a, b) -> int:
    """How closely two (retail, built) pairs agree: 4 as written, 3 registers abstracted, 2 operand kinds,
    1 mnemonics, 0 not at all (a missing side only meets a missing side)."""
    for score, how in LEVELS:
        ka, kb = pair_key(a, how), pair_key(b, how)
        if ka is not None and ka == kb:
            return score
    return 0


def insn_level(a: str | None, b: str | None) -> int:
    return level((a, None), (b, None)) if a and b else 0


def is_x87(insn: str | None) -> bool:
    return bool(insn) and insn.startswith('f')


def is_jump(insn: str | None) -> bool:
    return bool(insn) and bool(re.match(r'^(j[a-z]+|loop)', insn))


def insn_families(retail: str | None, built: str | None) -> set[str]:
    """Families of a first-divergence pair of canonical instructions."""
    out: set[str] = set()
    present = [x for x in (retail, built) if x]
    if not present:
        return out
    if retail and built:
        unframed = [re.sub(r'\[(esp|ebp) \+ N\]', 'F', x) for x in (retail, built)]
        if unframed[0] == unframed[1] and '[esp + N]' in retail:
            out.add('frame-slot')
        if retail != built and abstract(retail, 'reg') == abstract(built, 'reg'):
            out.add('register')
        if is_x87(retail) and is_x87(built):
            out.add('x87-order' if retail.split()[0] == built.split()[0] else 'x87-form')
    for x in present:
        mnem = x.split()[0]
        if is_jump(x):
            out.add('control-flow')
        elif mnem in ('push', 'call'):
            out.add('call')
        elif x.startswith('sub esp'):
            out.add('frame-size')
        elif re.match(r'^xor (e[a-z]{2}), \1$', x) or re.search(r', 0$', x) or x.startswith(('test ', 'cmp ')):
            out.add('zero-register')
        elif is_x87(x) and not (retail and built):
            out.add('x87-form')
        elif mnem == 'mov' and '[esp + N]' in x and not (retail and built):
            out.add('spill')
    return out


def text_families(text: str) -> set[str]:
    low = text.lower()
    return {fam for fam, phrases in KEYWORDS if any(p in low for p in phrases)}


def reason_families(reason: str) -> set[str]:
    """Families of an S reason's category (the words before its first colon)."""
    return text_families(reason.split(':', 1)[0]) if reason else set()


def shape_families(shape: dict | None) -> set[str]:
    """Families the census shape's diff counts (raw, frame-masked, register-masked, both) point at."""
    out: set[str] = set()
    diffs = (shape or {}).get('diffs') or []
    if len(diffs) == 4 and diffs[0]:
        if diffs[1] <= 0.6 * diffs[0]:
            out.add('frame-slot')
        if diffs[2] <= 0.6 * diffs[0]:
            out.add('register')
    if (shape or {}).get('calls') is False:
        out.add('call')
    return out


def snippets(text: str) -> list[str]:
    """Canonical instructions quoted in backticks (`a ; b` windows split)."""
    out = []
    for span in re.findall(r'`([^`]+)`', text):
        for part in span.split(';'):
            part = part.strip()
            if MNEMONIC.match(part.lower()):
                c = canon(part)
                if c:
                    out.append(c)
    return out


def tokens(text: str) -> set[str]:
    """Distinctive words of a text: identifiers and words of four letters or more, stop words dropped."""
    words = set(re.findall(r'[a-z_][a-z0-9_]{3,}', text.lower()))
    return {w for w in words if w not in STOP}


# --------------------------------------------------------------------------
# Index notes
# --------------------------------------------------------------------------

ROW = re.compile(r'^\|\s*(?P<tu>[^|]*?)\s*\|\s*`(?P<va>0x[0-9a-fA-F]+)`\s*\|\s*(?P<score>[^|]*?)\s*\|'
                 r'\s*(?P<cls>[^|]*?)\s*\|\s*(?P<what>.*?)\s*\|?\s*$')


def parse_index(text: str) -> dict[int, dict]:
    rows = {}
    for line in text.splitlines():
        m = ROW.match(line)
        if m:
            rows[int(m.group('va'), 16)] = {k: m.group(k) for k in ('tu', 'score', 'cls', 'what')}
    return rows


def parse_what(what: str) -> dict:
    """The signature in a "what differs" note: windows (`ours` vs `retail`, retail adds, retail lacks), frame
    sizes (ours vs retail) and whether slots differ. `first` is (retail, ours) of the first window."""
    items = []
    frame = None
    slots = False
    for part in re.split(r';\s+(?=(?:`|retail |frame |slot|\d+ code))', what):
        part = part.strip()
        m = re.search(r'`([^`]*)`\s+vs\s+`([^`]*)`', part)
        if m:
            items.append(('pair', m.group(2), m.group(1)))       # (kind, retail window, ours window)
            continue
        m = re.search(r'retail adds\s+`([^`]*)`', part)
        if m:
            items.append(('adds', m.group(1), None))
            continue
        m = re.search(r'retail lacks\s+`([^`]*)`', part)
        if m:
            items.append(('lacks', None, m.group(1)))
            continue
        m = re.search(r'frame (0x[0-9a-f]+) vs (0x[0-9a-f]+)', part)
        if m:
            frame = (int(m.group(2), 16), int(m.group(1), 16))  # (retail, ours)
        if 'slot' in part:
            slots = True
    first = None
    if items:
        _, r, b = items[0]
        first = (canon(r.split(';')[0]) if r else None, canon(b.split(';')[0]) if b else None)
    windows = [[c for c in (canon(x) for x in w.split(';')) if c] for it in items for w in it[1:] if w]
    return {'first': first, 'windows': windows, 'frame': frame, 'slots': slots}


# --------------------------------------------------------------------------
# History
# --------------------------------------------------------------------------

def git(*args: str) -> str:
    r = subprocess.run(['git', *args], cwd=ROOT, capture_output=True, text=True, encoding='utf-8',
                       errors='replace')
    return r.stdout if r.returncode == 0 else ''


def versions(path: str) -> list[tuple[str, str, str]]:
    """(hash, date, subject) of each first-parent commit that touched path, oldest first."""
    out = []
    for line in git('log', '--first-parent', '--format=%H%x09%ad%x09%s', '--date=short', '--', path).splitlines():
        h, d, s = line.split('\t', 2)
        out.append((h, d, s))
    return out[::-1]


def closures(history: list, exact: set[int]) -> list[dict]:
    """Rows deleted for good while their VA is exact, each with its last version and the version that dropped it.

    history: (hash, date, subject, rows by VA, or None where the file is absent), oldest first. A row in the
    last version that has the file closes nothing."""
    last: dict[int, int] = {}
    for k, (_, _, _, rows) in enumerate(history):
        for va in rows or ():
            last[va] = k
    out = []
    for va, k in sorted(last.items()):
        if va not in exact:
            continue
        nxt = next((j for j in range(k + 1, len(history)) if history[j][3] is not None), None)
        if nxt is None:
            continue
        h, d, s, _ = history[nxt]
        out.append({'va': va, 'row': history[k][3][va], 'before': history[k][0], 'commit': h, 'date': d,
                    'subject': s})
    return out


def cached(name: str, key: str, build, rebuild: bool):
    path = OUT / name
    if not rebuild and path.is_file():
        try:
            data = json.loads(path.read_text(encoding='utf-8'))
        except ValueError:
            data = {}
        if data.get('key') == key:
            return data['value']
    value = build()
    OUT.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps({'key': key, 'value': value}) + '\n', encoding='utf-8')
    return value


def index_history(rebuild: bool) -> list:
    vs = versions(INDEX)

    def build():
        out = []
        for h, d, s in vs:
            text = git('show', f'{h}:{INDEX}')
            rows = parse_index(text) if text else None
            out.append([h, d, s, None if rows is None else {f'{va:#x}': r for va, r in rows.items()}])
        return out
    raw = cached('index_history.json', vs[-1][0] if vs else '', build, rebuild)
    return [(h, d, s, None if rows is None else {int(k, 16): r for k, r in rows.items()}) for h, d, s, rows in raw]


def registry_history(rebuild: bool) -> list:
    vs = versions(REGISTRY)

    def build():
        out = []
        for h, d, s in vs:
            text = git('show', f'{h}:{REGISTRY}')
            try:
                funcs = json.loads(text).get('functions', {}) if text else None
            except ValueError:
                funcs = None
            rows = None if funcs is None else {
                k: {'unit': r.get('unit'), 'reason': r.get('reason') or '', 'note': r.get('note') or '',
                    **(r.get('measured') or {})}
                for k, r in funcs.items() if r.get('measured')}
            out.append([h, d, s, rows])
        return out
    raw = cached('registry_history.json', vs[-1][0] if vs else '', build, rebuild)
    return [(h, d, s, None if rows is None else {int(k, 16): r for k, r in rows.items()}) for h, d, s, rows in raw]


def closing_commit(commit: str, path: str, needle: str) -> str:
    """The commit that dropped a row: the closing commit itself, or for a merge the latest side commit whose
    change to path touched the needle."""
    parents = git('rev-list', '--parents', '-n', '1', commit).split()
    if len(parents) < 3:
        return commit
    side = git('log', '--format=%H', '-S', needle, f'{commit}^1..{commit}', '--', path).split()
    return side[0] if side else commit


def commit_message(h: str) -> str:
    body = git('show', '-s', '--format=%B', h).strip()
    paras = [p.strip() for p in re.split(r'\n\s*\n', body) if p.strip()]
    keep = [p for p in paras[1:] if not p.startswith(('Co-Authored-By', 'Claude-Session'))]
    return re.sub(r'\s+', ' ', (paras[0] + ': ' + keep[0]) if keep else (paras[0] if paras else ''))


def added_blocks(diff: str) -> list[tuple[str, str]]:
    """(file, text) of each paragraph or bullet a unified diff adds; tables and headings are skipped."""
    out: list[tuple[str, str]] = []
    buf: list[str] = []
    file = ''

    def flush():
        if buf:
            out.append((file, ' '.join(buf)))
            buf.clear()
    for line in diff.splitlines():
        if line.startswith('+++ '):
            flush()
            file = line[6:] if line.startswith('+++ b/') else line[4:]
            continue
        if line.startswith(('--- ', 'diff --git', '@@', 'index ')):
            flush()
            continue
        if not line.startswith('+'):
            flush()
            continue
        body = line[1:].strip()
        if not body or body.startswith(('#', '|', '```')):
            flush()
            continue
        if re.match(r'^(?:[-*]|\d+\.)\s', body):
            flush()
        buf.append(body)
    flush()
    return out


def names_va(text: str, va: int) -> bool:
    return re.search(rf'\b0x0*{va:x}\b', text, re.I) is not None


def closing_levers(commits: list[str], rebuild: bool) -> dict[str, list[tuple[str, str]]]:
    """Doc paragraphs each commit added (its diff against its first parent), by commit."""
    def build():
        out = {}
        for c in commits:
            diff = git('diff', '--no-color', '-U0', f'{c}^1', c, '--', 'docs/*.md')
            out[c] = [(f, t) for f, t in added_blocks(diff) if Path(f).name not in NOT_LEVER_DOCS]
        return out
    return cached('closing_levers.json', ','.join(sorted(commits)), build, rebuild)


# --------------------------------------------------------------------------
# Docs
# --------------------------------------------------------------------------

def doc_items(text: str) -> list[dict]:
    """Bullets and paragraphs of a Markdown text with their heading and lever category (a `Name:` line);
    tables, fences and headings are skipped."""
    items, heading, category = [], '', ''
    buf: list[str] = []
    fenced = False

    def flush():
        if buf:
            body = re.sub(r'\s+', ' ', ' '.join(buf)).strip()
            if body:
                items.append({'heading': heading, 'category': category, 'text': body})
            buf.clear()
    for line in text.splitlines():
        if line.startswith('```'):
            fenced = not fenced
            flush()
            continue
        if fenced:
            continue
        if line.startswith('#'):
            flush()
            heading, category = line.lstrip('#').strip(), ''
            continue
        if not line.strip() or line.startswith('|'):
            flush()
            continue
        if re.match(r'^[A-Za-z0-9][^|`]*:$', line):
            flush()
            category = line[:-1].strip()
            continue
        if re.match(r'^(?:[-*]|\d+\.)\s', line):
            flush()
        buf.append(line.strip())
    flush()
    return items


def doc_levers(docs_dir: Path) -> tuple[dict[int, list[dict]], list[dict]]:
    """(lever texts by VA, rule levers) from today's docs."""
    by_va: dict[int, list[dict]] = {}
    rules: list[dict] = []
    for path in sorted(docs_dir.rglob('*.md')):
        name = path.relative_to(docs_dir).as_posix()      # compiler/ZERO_REGISTER.md
        if name in NOT_LEVER_DOCS or name.startswith('presentations/'):
            continue
        rule = name in RULE_DOCS
        seen_sections: set[str] = set()
        for item in doc_items(path.read_text(encoding='utf-8', errors='replace')):
            in_levers = path.name == 'MATCHING.md' and item['heading'] == 'Source-shape levers'
            if path.name == 'MATCHING.md' and not in_levers:
                continue
            category = item['category'] if in_levers else ''
            entry = {'doc': name, 'section': item['heading'], 'category': category,
                     'text': item['text'][:700], 'source': 'lever' if in_levers else ('rule' if rule else 'unit')}
            for va in {int(v, 16) for v in VA.findall(item['text'])}:
                by_va.setdefault(va, []).append(entry)
            if not rule:
                continue
            if in_levers:
                if category and category != 'Before changing the source':
                    fams = ({CATEGORY_FAMILY.get(category.lower(), '')} - {''}) | text_families(item['text'])
                    rules.append({'id': f'MATCHING.md: {category}: {item["text"][2:60]}', **entry,
                                  'families': sorted(fams), 'snippets': snippets(item['text'])})
            elif item['heading'] not in seen_sections:
                seen_sections.add(item['heading'])
                fams = text_families(item['heading'] + ' ' + item['text'])
                rules.append({'id': f'{path.name}#{item["heading"]}', **entry, 'families': sorted(fams),
                              'snippets': snippets(item['text'])})
    return by_va, rules


def lever_quality(text: str) -> tuple[bool, bool]:
    """(a list naming more than three VAs, no code but addresses quoted): summaries rank after levers."""
    vas = {v.lower().lstrip('0') for v in VA.findall(text)}
    code = [s for s in re.findall(r'`([^`]+)`', text) if not re.fullmatch(r'[\s0-9a-fA-Fx./]+', s)]
    return len(vas) > 3, not code


def pick_levers(closing: list[dict], today: list[dict], limit: int = 3) -> list[dict]:
    """A closed VA's lever texts, specific paragraphs before summaries; among them what the closing commit
    added, then today's source-shape levers, rule docs and unit docs."""
    order = {'closing': 0, 'lever': 1, 'rule': 2, 'unit': 3}
    ranked = sorted(closing + today, key=lambda e: (*lever_quality(e['text']), order[e['source']],
                                                    len(e['text']) > 600))
    out, seen = [], set()
    for e in ranked:
        key = re.sub(r'\W+', '', e['text'])[:80]
        if key in seen:
            continue
        seen.add(key)
        out.append(e)
    return out[:limit]


# --------------------------------------------------------------------------
# The table
# --------------------------------------------------------------------------

def exact_vas(census: Path | None) -> set[int]:
    if census is not None:
        rows = json.loads(census.read_text(encoding='utf-8'))
        return {int(r['retail_va'], 16) for r in rows if r.get('first_divergence') is None}
    from tools.audit_game_vtables import load_bindings
    reg = json.loads((ROOT / REGISTRY).read_text(encoding='utf-8')).get('functions', {})
    nonexact = {int(k, 16) for k, r in reg.items() if r.get('measured')}
    return {va for vas in load_bindings().values() for va in vas} - nonexact


def index_case(c: dict) -> dict:
    sig = parse_what(c['row']['what'])
    fams = set(insn_families(*sig['first'])) if sig['first'] else set()
    if c['row']['cls'] == 'a' or sig['slots']:
        fams.add('frame-slot')
    if sig['frame'] and sig['frame'][0] != sig['frame'][1]:
        fams.add('frame-size')
    return {'va': f'{c["va"]:#010x}', 'source': 'index', 'tu': c['row']['tu'], 'class': c['row']['cls'],
            'note': c['row']['what'][:300], 'first': sig['first'], 'windows': sig['windows'], 'frame': sig['frame'],
            'families': fams, 'commit': c['commit'], 'date': c['date']}


def registry_case(c: dict) -> dict:
    m = c['row']
    first = m.get('first_divergence') or {}
    pair = (canon(first.get('retail')), canon(first.get('built')))
    fams = insn_families(*pair) | shape_families(m.get('shape')) | reason_families(m.get('reason', ''))
    return {'va': f'{c["va"]:#010x}', 'source': 'registry', 'tu': m.get('unit') or '',
            'class': (m.get('shape') or {}).get('kind', ''), 'note': (m.get('reason') or m.get('note') or '')[:300],
            'first': pair if any(pair) else None, 'windows': [], 'frame': None, 'families': fams,
            'commit': c['commit'], 'date': c['date']}


def build_table(census: Path | None, rebuild: bool) -> dict:
    exact = exact_vas(census)
    by_va, rules = doc_levers(ROOT / 'docs')
    cases: dict[int, dict] = {}
    for path, history, make in ((INDEX, index_history(rebuild), index_case),
                                (REGISTRY, registry_history(rebuild), registry_case)):
        for c in closures(history, exact):
            case = make(c)
            needle = f'0x{c["va"]:08x}'
            case['commit'] = closing_commit(c['commit'], path, needle)
            cases[c['va']] = case
    added = closing_levers(sorted({c['commit'] for c in cases.values()}), rebuild)
    for va, case in cases.items():
        closing = [{'doc': Path(f).name, 'section': '', 'category': '', 'text': t[:700], 'source': 'closing'}
                   for f, t in added.get(case['commit'], []) if names_va(t, va)]
        levers = pick_levers(closing, by_va.get(va, []))
        message = commit_message(case['commit'])
        case.update(commit=case['commit'][:10], subject=message.split(': ', 1)[0][:120],
                    levers=[{k: e[k] for k in ('doc', 'section', 'category', 'source', 'text')} for e in levers],
                    commit_message=message[:500])
        for e in levers:
            fam = CATEGORY_FAMILY.get(e['category'].lower())
            if fam:
                case['families'].add(fam)
        case['families'] |= text_families(' '.join(e['text'] for e in levers[:2]))
        case['families'] = sorted(case['families'])
    table = {'cases': [cases[va] for va in sorted(cases)], 'rules': rules}
    table['sources'] = {'index': sum(c['source'] == 'index' for c in table['cases']),
                        'registry': sum(c['source'] == 'registry' for c in table['cases']),
                        'with_signature': sum(bool(c['first']) for c in table['cases']),
                        'with_doc_lever': sum(bool(c['levers']) for c in table['cases']),
                        'with_closing_lever': sum(any(e['source'] == 'closing' for e in c['levers'])
                                                  for c in table['cases']),
                        'rules': len(rules)}
    return table


# --------------------------------------------------------------------------
# Matching
# --------------------------------------------------------------------------

def open_rows(diagnosis: str | None = 'S') -> list[dict]:
    reg = json.loads((ROOT / REGISTRY).read_text(encoding='utf-8')).get('functions', {})
    out = []
    for key, r in reg.items():
        m = r.get('measured')
        if not m or (diagnosis and r.get('diagnosis') != diagnosis):
            continue
        first = m.get('first_divergence') or {}
        out.append(make_row(key, r.get('unit', ''), m.get('symbol', ''), m.get('size'), m.get('score'),
                            r.get('reason') or r.get('note') or '', first.get('retail'), first.get('built'),
                            m.get('shape')))
    return out


def make_row(va: str, unit: str, symbol: str, size, score, reason: str, retail: str | None, built: str | None,
             shape: dict | None) -> dict:
    pair = (canon(retail), canon(built))
    return {'va': va, 'unit': unit, 'symbol': symbol, 'size': size, 'score': score, 'reason': reason,
            'first': pair if any(pair) else None, 'shape': (shape or {}).get('kind'),
            'reason_families': reason_families(reason),
            'families': insn_families(*pair) | reason_families(reason) | shape_families(shape),
            'tokens': tokens(reason)}


class Matcher:
    """Scores open rows against the table, weighting each signature level and family by its rarity."""

    def __init__(self, table: dict):
        self.cases = table['cases']
        self.rules = table['rules']
        n = max(1, len(self.cases))
        self.n = n
        self.key_count = {how: Counter(pair_key(c['first'], how) for c in self.cases if c['first'])
                          for _, how in LEVELS}
        fam = Counter(f for c in self.cases for f in c['families'])
        self.fam_idf = {f: math.log((n + 1) / (fam[f] + 1)) / math.log(n + 1) for f in FAMILY_KINDS.keys()
                        | set(fam) | {'inline', 'dead-code'}}
        self.case_tokens = [tokens(' '.join([c.get('note', '')] + [e['text'] for e in c['levers']]
                                            + [c.get('commit_message', '')])) for c in self.cases]
        self.rule_tokens = [tokens(r['section'] + ' ' + r['text']) for r in self.rules]
        docs = self.case_tokens + self.rule_tokens
        df = Counter(t for d in docs for t in d)
        total = max(1, len(docs))
        self.idf = {t: math.log((total + 1) / (k + 1)) for t, k in df.items()}
        self.idf_max = math.log(total + 1)

    def spec(self, first, how: str) -> float:
        """1 for a key no other case shares, toward 0 for one every case shares."""
        k = self.key_count[how].get(pair_key(first, how), 0) or 1
        return math.log(1 + self.n / k) / math.log(1 + self.n)

    def families(self, row: dict, fams) -> tuple[float, list[str]]:
        shared = sorted(row['families'] & set(fams))
        return sum(self.fam_idf.get(f, 1.0) * (1.5 if f in row['reason_families'] else 1.0)
                   for f in shared), shared

    def text(self, row: dict, toks: set[str]) -> tuple[float, list[str]]:
        rare = {t for t in row['tokens'] if self.idf.get(t, self.idf_max) > 1.2}
        if not rare:
            return 0.0, []
        shared = sorted(rare & toks, key=lambda t: -self.idf.get(t, 0))
        whole = sum(self.idf.get(t, self.idf_max) for t in rare)
        return 3 * sum(self.idf[t] for t in shared) / whole, shared[:6]

    def case(self, row: dict, k: int) -> tuple[float, dict]:
        c = self.cases[k]
        lv = level(row['first'], c['first']) if row['first'] and c['first'] else 0
        how = dict(LEVELS).get(lv)
        pair = lv * (0.5 + 0.5 * self.spec(c['first'], how)) if lv else 0.0
        if not lv and row['first'] and c['windows']:
            flat = [x for w in c['windows'] for x in w]
            pair = 0.25 * max((insn_level(x, y) for x in row['first'] if x for y in flat), default=0)
        fam, shared = self.families(row, c['families'])
        txt, words = self.text(row, self.case_tokens[k])
        return pair + 1.5 * fam + txt, {'level': lv, 'pair': round(pair, 2), 'shared': shared,
                                        'words': words}

    def rule(self, row: dict, k: int) -> tuple[float, dict]:
        r = self.rules[k]
        fam, shared = self.families(row, r['families'])
        lv = max((insn_level(x, y) for x in (row['first'] or ()) if x for y in r['snippets']), default=0)
        txt, words = self.text(row, self.rule_tokens[k])
        return 1.5 * fam + 0.5 * lv + txt, {'level': lv, 'shared': shared, 'words': words}


def mutation_kinds(row: dict, best: list[dict]) -> list[str]:
    """tools/mutation_search.py kinds for a row: its reason's families first, then the families its best cases
    share."""
    order = sorted(row['families'], key=lambda f: (f not in row['reason_families'],
                                                   -sum(f in c['families'] for c in best), f))
    kinds: list[str] = []
    for fam in order:
        for k in FAMILY_KINDS.get(fam, ()):
            if k not in kinds:
                kinds.append(k)
    return kinds


def scan(table: dict, rows: list[dict], top: int) -> list[dict]:
    m = Matcher(table)
    out = []
    for row in rows:
        me = f'{int(row["va"], 16):#010x}'
        cands = sorted(((*m.case(row, k), c) for k, c in enumerate(table['cases']) if c['va'] != me),
                       key=lambda x: (-x[0], x[2]['va']))
        cands = [x for x in cands if x[0] > 0][:top]
        rules = sorted(((*m.rule(row, k), r) for k, r in enumerate(table['rules'])), key=lambda x: -x[0])
        out.append({
            'va': row['va'], 'unit': row['unit'], 'symbol': row['symbol'], 'size': row['size'],
            'score': row['score'], 'reason': row['reason'][:200], 'first': row['first'],
            'families': sorted(row['families']),
            'kinds': mutation_kinds(row, [c for _, _, c in cands]),
            'candidates': [{'va': c['va'], 'match': round(s, 2), **why, 'tu': c['tu'], 'first': c['first'],
                            'commit': c['commit'], 'subject': c['subject'][:90],
                            'lever': (c['levers'][0]['text'] if c['levers'] else c['commit_message'])[:400],
                            'lever_source': (f'{c["levers"][0]["source"]} {c["levers"][0]["doc"]}'
                                             if c['levers'] else 'commit')}
                           for s, why, c in cands],
            'rules': [{'id': r['id'], 'match': round(s, 2), **why, 'text': r['text'][:300]}
                      for s, why, r in rules[:3] if s > 0],
        })
    return out


def render_md(results: list[dict], table: dict) -> str:
    src = table['sources']
    lines = ['# Lever scan', '',
             f'Closed cases: {len(table["cases"])} ({src["index"]} from the near-miss index history, '
             f'{src["registry"]} from the registry history; {src["with_signature"]} with an instruction '
             f'signature, {src["with_closing_lever"]} with a lever their closing commit wrote, '
             f'{src["with_doc_lever"]} with any doc lever). Rule levers: {src["rules"]}.', '']
    for r in results:
        first = r['first'] or (None, None)
        lines.append(f'## {r["va"]} {Path(r["unit"]).name} ({r["size"]} bytes, {r["score"]})')
        lines.append(f'first divergence retail `{first[0]}` built `{first[1]}`; families '
                     f'{", ".join(r["families"]) or "-"}; mutation_search kinds {",".join(r["kinds"]) or "-"}')
        lines.append(f'reason: {r["reason"]}')
        lines.append('')
        for c in r['candidates']:
            why = ', '.join(c['shared']) or 'no family'
            words = f'; words {", ".join(c["words"])}' if c['words'] else ''
            lines.append(f'- {c["va"]} {c["tu"]} match {c["match"]} (level {c["level"]}, {why}{words}; '
                         f'{c["commit"]} {c["lever_source"]}): {c["lever"][:260]}')
        for rule in r['rules']:
            lines.append(f'- rule {rule["id"]} match {rule["match"]}: {rule["text"][:200]}')
        lines.append('')
    return '\n'.join(lines)


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0],
                                 formatter_class=argparse.RawDescriptionHelpFormatter, epilog=__doc__)
    ap.add_argument('--va', action='append', default=[], help='scan only these rows (repeatable)')
    ap.add_argument('--diagnosis', default='S', help="registry diagnosis to scan (S, R, or '' for all)")
    ap.add_argument('--top', type=int, default=5)
    ap.add_argument('--census', type=Path, help='a strict census report.json: its exact VAs close cases')
    ap.add_argument('--rebuild', action='store_true', help='rebuild the cached history tables')
    ap.add_argument('--out', type=Path, default=OUT)
    a = ap.parse_args(argv)
    table = build_table(a.census, a.rebuild)
    a.out.mkdir(parents=True, exist_ok=True)
    (a.out / 'closed_cases.json').write_text(json.dumps(table, indent=1) + '\n', encoding='utf-8')
    rows = open_rows(a.diagnosis or None)
    if a.va:
        want = {int(v, 16) for v in a.va}
        rows = [r for r in rows if int(r['va'], 16) in want]
    results = scan(table, rows, a.top)
    (a.out / 'scan.json').write_text(json.dumps(results, indent=1) + '\n', encoding='utf-8')
    (a.out / 'scan.md').write_text(render_md(results, table) + '\n', encoding='utf-8')
    src = table['sources']
    print(f'closed cases: {len(table["cases"])} (index {src["index"]}, registry {src["registry"]}; '
          f'{src["with_signature"]} with a signature, {src["with_closing_lever"]} with a closing-commit lever, '
          f'{src["with_doc_lever"]} with a doc lever); rule levers {src["rules"]}')
    for r in results:
        best = r['candidates'][0] if r['candidates'] else None
        print(f'{r["va"]} {Path(r["unit"]).stem:20} {r["score"]!s:6} [{",".join(r["kinds"][:4])}] '
              + (f'{best["va"]} m{best["match"]} L{best["level"]} {best["lever"][:70]}' if best else '-'))
    print(f'tables: {a.out / "closed_cases.json"}, {a.out / "scan.md"}')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
