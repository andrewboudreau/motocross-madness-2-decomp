#!/usr/bin/env python3
"""Census of the class model: every RTTI type descriptor, and every other type in src/.

The RTTI side counts all retail type descriptors (``analysis/rtti_type_descriptors.json``,
which also holds the descriptors that appear only as bases; ``rtti_classes.json``
has the ones with a complete object locator) and joins them with their
definitions in ``src/``: in a header, only in a .cpp, more than once, or not at all.

Every other class/struct/union defined in ``src/`` is put in one category, from
its shape and the repository's evidence rather than its name:

* ``com``: a COM or SDK interface stand-in (at least half of its virtuals are
  __stdcall, or a COM type is its base);
* ``matrix``: a 4x4 float matrix (``float[4][4]``, ``float[16]`` or 16 floats);
* ``vector``: three floats, or a type derived from a vector type that adds no data;
* ``view``: a type that re-describes an RTTI class. Evidence, per class:
  ``rtti_base`` (it derives from the class but has no descriptor of its own),
  ``slot_names`` (its virtuals have the class's slot names at the class's slot
  indices), ``slot_va`` (a binding puts one of its methods at a function the
  class's vtable introduces or overrides), ``same_code`` (two keys bound at one
  VA: one of its members and one of the class's, or a signature naming it where
  the other names the class at the same parameter or return position),
  ``link_alias`` (the same, for a pair of ``link_aliases`` in
  ``config/game_build.json``) and ``cast`` (the sources cast a pointer of the
  class, or ``this`` in one of its methods, to it). Functions of at most
  ``TINY`` bytes and functions bound for several classes give no evidence: the
  linker folds identical bodies. A polymorphic type without a descriptor is a
  view even when no class is found (/GR gives every emitted vtable a
  descriptor, so its own never existed), and so is a record whose first field
  is a vtable pointer;
* ``plain``: a record with none of the above (``named_like_view`` marks the ones
  whose name or leading comment calls them a view or stand-in; that is a hint,
  not evidence).

The scanner is lexical (comments, strings and ``#if 0`` blocks removed, braces
matched); it does not run the preprocessor. Evidence tiers: descriptors and
vtables are retail facts; bindings and link aliases are matched-build evidence;
slot names and casts are inferences from the sources.

    PYTHONPATH=. python tools/type_census.py [--json work/inventory/types.json]
"""
from __future__ import annotations

import argparse
import json
import re
from collections import Counter, defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE_SUFFIXES = ('.h', '.hpp', '.inl', '.cpp', '.c')
CATEGORIES = ('view', 'com', 'vector', 'matrix', 'plain')
# A bound function at most this long (to the next bound VA) is the kind the linker
# folds across unrelated classes (an empty constructor, `ret`): no view evidence.
TINY = 16
# A record whose first field is the vtable pointer lays itself over a polymorphic object.
VPTR_FIELD = re.compile(r'^_*(vtable|vftable|vfptr|vptr|vtbl)\w*$', re.I)
GENERIC_SLOT = re.compile(r'^(~|(Unknown)?(Virtual)?Slot\d+|UnknownVirtualSlot\d+|Unknown\w*\d+|'
                          r'(Scalar|Vector)?DeletingDestructor|Placeholder\w*|Reserved\w*|Unused\w*)$')
VIEW_WORDS = re.compile(r'\b(view|views|stand-in|stand in|seen through|provisional|placeholder)\b', re.I)
OLD_STAND_IN = re.compile(r'(View$|^Unknown|^[A-Z][a-z]\w*?A[0-9A-F]{2,4}$|Global_[0-9a-f]+$|_00[0-9a-f]{6}$|'
                          r'^[A-Z]\w*Q$|Stub$|Proxy$|Shim$)')


# ------------------------------------------------------------------ lexical scanner

def strip(text: str) -> str:
    """Comments and literal contents blanked, preprocessor lines and `#if 0` blocks removed;
    offsets and line numbers are kept."""
    out, i, n = [], 0, len(text)
    while i < n:
        c = text[i]
        if c == '/' and text.startswith('//', i):
            j = text.find('\n', i)
            j = n if j < 0 else j
            out.append(' ' * (j - i))
            i = j
        elif c == '/' and text.startswith('/*', i):
            j = text.find('*/', i + 2)
            j = n if j < 0 else j + 2
            out.append(''.join('\n' if ch == '\n' else ' ' for ch in text[i:j]))
            i = j
        elif c in '"\'':
            j = i + 1
            while j < n and text[j] != c and text[j] != '\n':
                j += 2 if text[j] == '\\' else 1
            j = min(j, n - 1)
            out.append(c + ''.join('\n' if ch == '\n' else ' ' for ch in text[i + 1:j]) + text[j])
            i = j + 1
        else:
            out.append(c)
            i += 1
    lines, kept, skip, cont = ''.join(out).split('\n'), [], 0, False
    for line in lines:
        s = line.strip()
        if cont:
            cont = s.endswith('\\')
            kept.append('')
            continue
        if s.startswith('#'):
            m = re.match(r'#\s*(\w+)\s*(.*)', s)
            if m:
                kw, arg = m.group(1), m.group(2).strip()
                if skip:
                    if kw in ('if', 'ifdef', 'ifndef'):
                        skip += 1
                    elif kw == 'endif':
                        skip -= 1
                    elif kw in ('else', 'elif') and skip == 1:
                        skip = 0
                elif kw == 'if' and arg == '0':
                    skip = 1
            cont = s.endswith('\\')
            kept.append('')
            continue
        kept.append('' if skip else line)
    return '\n'.join(kept)


def match_brace(s: str, i: int) -> int:
    depth = 0
    for j in range(i, len(s)):
        if s[j] == '{':
            depth += 1
        elif s[j] == '}':
            depth -= 1
            if depth == 0:
                return j
    return len(s) - 1


CLASS_HEAD = re.compile(r'\b(class|struct|union)\s+((?:__declspec\s*\([^)]*\)\s*)*)(\w+)\s*(:[^{;()]*)?\{')


def split_members(body: str) -> list[tuple[str, str]]:
    """Top-level member texts of a class body: ('decl'|'func_def'|'nested'|'access', text)."""
    items, i, start, paren, n = [], 0, 0, 0, len(body)
    while i < n:
        c = body[i]
        if c == '(':
            paren += 1
        elif c == ')':
            paren -= 1
        elif c == '{' and paren == 0:
            j = match_brace(body, i)
            head = body[start:i]
            if re.search(r'\b(class|struct|union|enum)\b[^;()]*$', head) or not head.strip():
                k = body.find(';', j)
                k = n - 1 if k < 0 else k
                items.append(('nested', body[start:k + 1]))
                start = i = k + 1
                continue
            items.append(('func_def', head))
            k = j + 1
            while k < n and body[k] in ' \t\r\n':
                k += 1
            if k < n and body[k] == ';':
                k += 1
            start = i = k
            continue
        elif c == ';' and paren == 0:
            items.append(('decl', body[start:i]))
            start = i + 1
        elif c == ':' and paren == 0 and body[start:i].strip() in ('public', 'private', 'protected') \
                and not body.startswith('::', i):
            items.append(('access', body[start:i].strip()))
            start = i + 1
        i += 1
    return items


def parse_member(kind: str, text: str) -> dict | None:
    t = ' '.join(text.split())
    if not t:
        return None
    if kind in ('access', 'nested'):
        return {'kind': kind, 'text': t}
    if re.match(r'^(friend|typedef|using|enum|template)\b', t):
        return {'kind': 'other', 'text': t}
    virtual = bool(re.search(r'\bvirtual\b', t))
    static = bool(re.search(r'\bstatic\b', t))
    if not virtual and re.search(r'\(\s*(?:__\w+\s+)?\*\s*\w+\s*(?:\[[^\]]*\])?\s*\)\s*\(', t):
        name = re.search(r'\(\s*(?:__\w+\s+)?\*\s*(\w+)', t).group(1)
        return {'kind': 'data', 'type': 'fnptr', 'names': [(name, '*', '')], 'static': static}
    p = t.find('(')
    if p >= 0:
        m = re.search(r'(operator\s*\S+|~?\w+)\s*$', t[:p])
        return {'kind': 'method', 'name': m.group(1) if m else t[:p], 'virtual': virtual, 'static': static,
                'stdcall': bool(re.search(r'\b(__stdcall|STDMETHODCALLTYPE|WINAPI|STDMETHOD)\b', t)),
                'pure': bool(re.search(r'\)\s*(const\s*)?=\s*0\s*$', t))}
    t2 = re.sub(r'\[[^\]]*\]', lambda m: m.group(0).replace(',', ' '), t)
    parts = [x.strip() for x in re.sub(r'=\s*[^,]+', '', t2).split(',')]
    m = re.match(r'^(.*?)([\*&\s]*)(\w+)\s*((?:\[[^\]]*\])*)\s*(?::\s*\d+)?$', parts[0])
    if not m or not m.group(1).strip():
        return {'kind': 'other', 'text': t}
    names = [(m.group(3), m.group(2).replace(' ', ''), m.group(4).replace(' ', ''))]
    for part in parts[1:]:
        mm = re.match(r'^([\*&\s]*)(\w+)\s*((?:\[[^\]]*\])*)\s*(?::\s*\d+)?$', part)
        if mm:
            names.append((mm.group(2), mm.group(1).replace(' ', ''), mm.group(3).replace(' ', '')))
    base = re.sub(r'\b(const|volatile|mutable|static|unsigned|signed)\b', ' ', m.group(1)).split()
    return {'kind': 'data', 'type': base[-1] if base else m.group(1).strip(), 'names': names, 'static': static}


def leading_comment(raw_lines: list[str], line: int) -> str:
    """The comment block just above a definition line (1-based)."""
    out, i = [], line - 2
    while i >= 0 and raw_lines[i].strip().startswith(('//', '/*', '*')):
        out.append(raw_lines[i])
        i -= 1
    return '\n'.join(reversed(out)) + '\n' + (raw_lines[line - 1] if line - 1 < len(raw_lines) else '')


def scan_file(path: Path, rel: str) -> tuple[list[dict], str]:
    raw = path.read_text(encoding='latin-1')
    s = strip(raw)
    raw_lines = raw.split('\n')
    classes, spans = [], []
    for m in CLASS_HEAD.finditer(s):
        if re.search(r'\benum\s*$', s[max(0, m.start() - 20):m.start()]):
            continue
        key, name, bases = m.group(1), m.group(3), m.group(4)
        open_brace = m.end() - 1
        close = match_brace(s, open_brace)
        outer = [sp for sp in spans if sp[0] < m.start() < sp[1]]
        body = s[open_brace + 1:close]
        members, access = [], 'private' if key == 'class' else 'public'
        for kind, text in split_members(body):
            pm = parse_member(kind, text)
            if pm is None:
                continue
            if pm['kind'] == 'access':
                access = pm['text']
                continue
            pm['access'] = access
            members.append(pm)
        base_list = []
        for b in (bases or ':')[1:].split(','):
            words = b.split()
            if words:
                base_list.append({'name': words[-1].split('::')[-1], 'virtual': 'virtual' in words})
        line = s.count('\n', 0, m.start()) + 1
        spans.append((m.start(), close, name))
        classes.append({
            'name': '::'.join([sp[2] for sp in sorted(outer)] + [name]), 'simple': name, 'key': key,
            'file': rel, 'line': line, 'bases': base_list, 'members': members, 'body': body,
            'template': bool(re.search(r'template\s*<[^>]*>\s*$', s[max(0, m.start() - 120):m.start()])),
            'comment': leading_comment(raw_lines, line)})
    return classes, s


def scan_tree(root: Path, trees=('src',)) -> tuple[list[dict], dict[str, str]]:
    classes, texts = [], {}
    for tree in trees:
        base = root / tree
        if not base.is_dir():
            continue
        for p in sorted(base.rglob('*')):
            if p.is_file() and p.suffix.lower() in SOURCE_SUFFIXES:
                rel = p.relative_to(root).as_posix()
                found, texts[rel] = scan_file(p, rel)
                classes += found
    return classes, texts


# ------------------------------------------------------------------ shapes

def own_data(c: dict) -> list[tuple[str, str, str, str]]:
    """(type, pointer, array, name) of each non-static data member."""
    return [(m['type'], ptr, arr, name) for m in c['members'] if m['kind'] == 'data' and not m['static']
            for name, ptr, arr in m['names']]


def virtuals(c: dict) -> list[dict]:
    return [m for m in c['members'] if m['kind'] == 'method' and m['virtual']]


def is_matrix(c: dict) -> bool:
    data = own_data(c)
    floats = [d for d in data if d[0] == 'float' and not d[1]]
    if data and len(floats) == len(data) and (len(floats) == 16 and not any(d[2] for d in floats)
                                              or len(floats) == 1 and floats[0][2] in ('[4][4]', '[16]')):
        return True
    # D3DMATRIX shape: an anonymous union of float m[4][4] (or [16]) and 16 named floats
    if not data:
        for m in c['members']:
            if m['kind'] == 'nested' and m['text'].startswith('union') and \
                    re.search(r'\bfloat\s+\w+\s*(\[\s*4\s*\]\s*\[\s*4\s*\]|\[\s*16\s*\])', m['text']):
                return True
    return False


def is_vector(c: dict, vectors: set[str]) -> bool:
    data = own_data(c)
    if len(data) == 3 and all(d[0] == 'float' and not d[1] and not d[2] for d in data):
        return True
    if len(data) == 1 and data[0][0] == 'float' and not data[0][1] and data[0][2] == '[3]':
        return True
    return not data and len(c['bases']) == 1 and c['bases'][0]['name'] in vectors


def is_com(c: dict, com: set[str]) -> bool:
    v = virtuals(c)
    if v:
        return sum(m['stdcall'] for m in v) * 2 >= len(v) and any(m['stdcall'] for m in v)
    return any(b['name'] in com for b in c['bases'])


def slot_key(name: str) -> str:
    """Destructors share one slot whatever the class calls them."""
    if name.startswith('~') or re.match(r'^(Scalar|Vector)?DeletingDestructor$', name):
        return '~'
    return name


class SlotTable:
    """Source virtual slot names of each class: its primary base's, overridden by name, then its own."""

    def __init__(self, defs: dict[str, list[dict]]):
        self.defs = defs
        self.cache: dict[str, list[str]] = {}

    def slots(self, name: str, seen=()) -> list[str]:
        if name in self.cache:
            return self.cache[name]
        c = self.defs.get(name, [None])[0]
        if c is None or name in seen:
            return []
        out = list(self.slots(c['bases'][0]['name'], seen + (name,))) if c['bases'] else []
        for m in virtuals(c):
            key = slot_key(m['name'])
            if key not in out:
                out.append(key)
        self.cache[name] = out
        return out


def slot_match(mine: list[str], rtti_slots: dict[str, list[str]], ancestors: dict[str, set[str]]) -> list[str]:
    """RTTI classes whose source slot names agree with ``mine`` index by index.

    Generic names (destructors, UnknownVirtualSlotN) are not compared. A class
    qualifies with no disagreement, or with three agreements and more than twice
    as many agreements as disagreements; the best score wins, then classes with
    at least as many slots as ``mine``, then the most basic class (a class whose
    base also qualifies is dropped)."""
    scored = []
    for cls, theirs in rtti_slots.items():
        hit = miss = 0
        for a, b in zip(mine, theirs):
            if GENERIC_SLOT.match(a):
                continue
            if a == b:
                hit += 1
            else:
                miss += 1
        if hit and (miss == 0 or hit >= 3 and hit > 2 * miss):
            scored.append((hit - miss, len(theirs) >= len(mine), cls))
    if not scored:
        return []
    top = max(scored)[:2]
    tied = {cls for score, covers, cls in scored if (score, covers) == top}
    return sorted(cls for cls in tied if not ancestors.get(cls, set()) & tied)


def polymorphic(name: str, defs: dict, seen=()) -> bool:
    c = defs.get(name, [None])[0]
    if c is None or name in seen:
        return False
    return bool(virtuals(c)) or any(polymorphic(b['name'], defs, seen + (name,)) for b in c['bases'])


# ------------------------------------------------------------------ repository evidence

def mangled_scope(key: str) -> str | None:
    """Qualified class of a mangled member name: ``?f@Inner@Outer@@...`` -> Outer::Inner."""
    m = re.match(r'^\?\?(?:_[0-9A-Z]|[0-9A-Z])((?:[A-Za-z_]\w*@)+)@', key) or \
        re.match(r'^\?[A-Za-z_]\w*@((?:[A-Za-z_]\w*@)+)@', key)
    if not m:
        return None
    return '::'.join(reversed([p for p in m.group(1).split('@') if p]))


SIMPLE_TYPES = set('CDEFGHIJKMNOX')


def signature_classes(key: str) -> list[str | None] | None:
    """Class named by the return type and by each parameter of a mangled function
    (``Outer::Inner`` for a class or a pointer/reference to one, else None); None
    when the name is not a function this decoder reads (templates, function pointers)."""
    s, i, names, args = key, 0, [], []

    def fragment():
        nonlocal i
        c = s[i]
        if c.isdigit():
            i += 1
            return names[int(c)] if int(c) < len(names) else '?'
        if c == '?':
            raise ValueError('template name')
        j = s.index('@', i)
        name, i = s[i:j], j + 1
        if len(names) < 10:
            names.append(name)
        return name

    def qualified():
        nonlocal i
        parts = []
        while s[i] != '@':
            parts.append(fragment())
        i += 1
        return '::'.join(reversed(parts))

    def type_(register=True):
        nonlocal i
        start, saved = i, len(args)
        c = s[i]
        i += 1
        if c in SIMPLE_TYPES:
            return None
        if c.isdigit():
            return args[int(c)] if int(c) < len(args) else None
        if c == '_':
            i += 1
            result = None
        elif c in 'PQAB':
            if s[i] == '6':
                raise ValueError('function pointer')
            i += 1
            result = type_(register=False)
        elif c in 'UVT':
            result = qualified()
        elif c == 'W':
            i += 1
            qualified()
            result = None
        else:
            raise ValueError(f'type code {c}')
        del args[saved:]
        if register and i - start > 1 and len(args) < 10:
            args.append(result)
        return result

    try:
        if not s.startswith('?') or s.startswith(('??_', '??$', '?$')):
            return None
        structor = s.startswith(('??0', '??1'))
        i = 3 if s.startswith('??') else 1
        qualified()
        access = s[i]
        i += 1
        if access in 'ABEFIJMNQRUV':
            i += 1                                  # this cv-qualifier
        elif access not in 'CDKLSTYZ':
            return None
        i += 1                                      # calling convention
        out = []
        if structor:
            i += 1
            out.append(None)
        else:
            if s[i] == '?':
                i += 2
            out.append(type_(register=False))
        if s[i] == 'X':
            return out
        while i < len(s) and s[i] not in '@Z':
            out.append(type_())
        return out
    except (ValueError, IndexError):
        return None


def load_json(path: Path, default):
    try:
        return json.loads(path.read_text(encoding='utf-8'))
    except (OSError, ValueError):
        return default


def binding_scopes(root: Path) -> tuple[dict[str, set[int]], dict[int, set[str]], dict[int, set[str]], list[int]]:
    """Class -> VAs of its bound members; VA -> classes with a member bound there;
    VA -> keys bound there; every bound VA, sorted."""
    by_class, by_va, keys, every = defaultdict(set), defaultdict(set), defaultdict(set), set()
    for tree in ('src', 'samples'):
        base = root / tree
        if not base.is_dir():
            continue
        for p in base.rglob('*.bindings.json'):
            data = load_json(p, {})
            for k, v in data.items() if isinstance(data, dict) else ():
                if not isinstance(v, str):
                    continue
                va = int(v, 0)
                every.add(va)
                keys[va].add(k)
                scope = mangled_scope(k) if not k.startswith(('??_7', '??_R', '??_8', '??_C')) else None
                if scope:
                    by_class[scope].add(va)
                    by_va[va].add(scope)
    return by_class, by_va, keys, sorted(every)


def same_function_views(pairs, rtti: set[str], types: set[str]) -> dict[str, set[str]]:
    """Type -> RTTI classes it stands for in two names of one function: the class scope
    of one name and of the other, or the classes at one parameter (or return) position."""
    out: dict[str, set[str]] = defaultdict(set)

    def note(a, b):
        if a in types and b in rtti:
            out[a].add(b)
        elif b in types and a in rtti:
            out[b].add(a)

    for x, y in pairs:
        note(mangled_scope(x), mangled_scope(y))
        sx, sy = signature_classes(x), signature_classes(y)
        if sx and sy and len(sx) == len(sy):
            for a, b in zip(sx, sy):
                note(a, b)
    return out


def slot_owners(overrides: list[dict]) -> dict[int, set[str]]:
    """Function VA -> classes whose primary vtable introduces or overrides a slot with it."""
    out = defaultdict(set)
    for row in overrides:
        for slot in row.get('slots', ()):
            if slot.get('relation') in ('root', 'introduced', 'override'):
                out[int(slot['function_va'], 16)].add(row['class'])
    return out


def cast_evidence(texts: dict[str, str], targets: set[str], sources: set[str]) -> dict[str, Counter]:
    """target type -> Counter of RTTI classes whose pointers the sources cast to it."""
    out: dict[str, Counter] = defaultdict(Counter)
    decl = re.compile(r'\b([A-Za-z_]\w*)\s*\*+\s*(?:const\s+)?([A-Za-z_]\w*)\s*(?=[,;=)\[])')
    method = re.compile(r'\b([A-Za-z_]\w*)::~?[A-Za-z_]\w*\s*\([^;{}]*\)\s*(?:const\s*)?(?::[^;{}]*)?\{')
    casts = (re.compile(r'\b(?:reinterpret|static)_cast\s*<\s*(?:const\s+)?([A-Za-z_]\w*)\s*\*\s*>\s*\(\s*'
                        r'([A-Za-z_]\w*)\s*\)'),
             re.compile(r'\(\s*(?:const\s+)?([A-Za-z_]\w*)\s*\*\s*\)\s*\(?\s*([A-Za-z_]\w*)\b(?!\s*(?:\(|::|\.|->|\[))'))
    for text in texts.values():
        types: dict[str, set[str]] = defaultdict(set)
        for m in decl.finditer(text):
            types[m.group(2)].add(m.group(1))
        bodies = []
        for m in method.finditer(text):
            if m.group(1) in sources:
                bodies.append((m.end() - 1, match_brace(text, m.end() - 1), m.group(1)))
        for pattern in casts:
            for m in pattern.finditer(text):
                target, operand = m.group(1), m.group(2)
                if target not in targets:
                    continue
                if operand == 'this':
                    owner = [cls for a, b, cls in bodies if a < m.start() < b]
                    found = {owner[-1]} if owner else set()
                else:
                    found = types.get(operand, set())
                    found = found if len(found) == 1 else set()
                for cls in found & sources:
                    out[target][cls] += 1
    return out


# ------------------------------------------------------------------ census

def census(root: Path = ROOT) -> dict:
    analysis = root / 'analysis'
    descriptors = load_json(analysis / 'rtti_type_descriptors.json', None)
    if descriptors is None:
        raise SystemExit('analysis/rtti_type_descriptors.json missing: run tools/analyze.py first')
    hierarchies = load_json(analysis / 'rtti_classes.json', [])
    with_locator = {c['name'] for c in hierarchies}
    ancestors = {c['name']: {b['name'] for b in c.get('bases', ())} - {c['name']} for c in hierarchies}
    rtti = {d['name'] for d in descriptors}
    classes, texts = scan_tree(root)
    defs: dict[str, list[dict]] = defaultdict(list)
    for c in classes:
        defs[c['name']].append(c)

    def where(c):
        return f"{c['file']}:{c['line']}"

    # ---- RTTI side
    rtti_rows = []
    for d in sorted(descriptors, key=lambda d: d['name']):
        found = defs.get(d['name'], [])
        files = sorted({c['file'] for c in found})
        rtti_rows.append({'name': d['name'], 'type_descriptor_va': d.get('va'),
                          'locator': d['name'] in with_locator,
                          'definitions': [where(c) for c in found],
                          'in_header': any(f.endswith(('.h', '.hpp', '.inl')) for f in files)})

    # ---- non-RTTI side
    slots = SlotTable(defs)
    rtti_defined = sorted(n for n in rtti if n in defs)
    rtti_slots = {n: slots.slots(n) for n in rtti_defined}
    by_class, by_va, keys_at, bound = binding_scopes(root)
    tiny = {va for va, after in zip(bound, bound[1:]) if after - va <= TINY}
    owners = slot_owners(load_json(analysis / 'vtable_overrides.json', []))
    spec = load_json(root / 'config/game_build.json', {})
    aliases = spec.get('link_aliases', {}) if isinstance(spec, dict) else {}
    names = sorted(n for n in defs if n not in rtti and not n.startswith('::'))
    casts = cast_evidence(texts, set(names), rtti)
    alias_views = same_function_views(aliases.items(), rtti, set(names))
    # Two names bound to one function: unless the function is tiny or shared by several
    # classes (folded), the classes at matching positions of the two names are one class.
    bound_pairs = [(a, b) for va, ks in keys_at.items() if va not in tiny and len(ks) > 1
                   and len({x for x in by_va.get(va, ()) if x in rtti} | owners.get(va, set())) <= 1
                   for a in sorted(ks) for b in sorted(ks) if a < b]
    bound_views = same_function_views(bound_pairs, rtti, set(names))

    com: set[str] = set()
    vectors: set[str] = set()
    changed = True
    while changed:                       # vector and COM shapes propagate to empty derived types
        changed = False
        for n in names:
            if n in com or n in vectors:
                continue
            c = defs[n][0]
            if is_com(c, com):
                com.add(n)
                changed = True
            elif is_vector(c, vectors):
                vectors.add(n)
                changed = True
    rows = []
    for n in names:
        c = defs[n][0]
        evidence: dict[str, set[str]] = defaultdict(set)
        for b in c['bases']:
            chain, seen = [b['name']], set()
            while chain:
                base = chain.pop()
                if base in rtti:
                    evidence[base].add('rtti_base')
                elif base in defs and base not in seen:
                    seen.add(base)
                    chain += [x['name'] for x in defs[base][0]['bases']]
        poly = polymorphic(n, defs)
        if poly and n not in com:
            for cls in slot_match(slots.slots(n), rtti_slots, ancestors):
                evidence[cls].add('slot_names')
        for va in by_class.get(n, set()) - tiny:
            # A function bound for several classes, or the slot function of several
            # vtables, is shared code (identical bodies folded by the linker): no evidence.
            mine = owners.get(va, set())
            shared = {cls for cls in by_va.get(va, ()) if cls in rtti and cls != n}
            if len(mine) == 1 and len(shared | mine) == 1:
                evidence[next(iter(mine))].add('slot_va')
            if len(shared) == 1 and len(shared | mine) == 1:
                evidence[next(iter(shared))].add('same_code')
        for cls in bound_views.get(n, ()):
            evidence[cls].add('same_code')
        for cls in alias_views.get(n, ()):
            evidence[cls].add('link_alias')
        for cls in casts.get(n, ()):
            evidence[cls].add('cast')
        data = own_data(c)
        vptr_field = bool(data) and bool(VPTR_FIELD.match(data[0][3]))
        if n in com:
            cat = 'com'
        elif is_matrix(c):
            cat = 'matrix'
        elif n in vectors:
            cat = 'vector'
        elif evidence or poly or vptr_field:
            cat = 'view'
        else:
            cat = 'plain'
        row = {'name': n, 'category': cat, 'definitions': [where(x) for x in defs[n]],
               'polymorphic': poly}
        if vptr_field and not poly:
            row['vptr_field'] = data[0][3]
        if cat == 'view':
            row['views'] = {cls: sorted(kinds) for cls, kinds in sorted(evidence.items())}
        if cat == 'plain' and (OLD_STAND_IN.search(n.split('::')[-1]) or VIEW_WORDS.search(c['comment'])):
            row['named_like_view'] = True
        rows.append(row)

    viewed: dict[str, list[str]] = defaultdict(list)
    for r in rows:
        for cls in r.get('views', {}):
            viewed[cls].append(r['name'])
    return {
        'rtti': {
            'descriptors': len(descriptors), 'with_locator': len(rtti & with_locator),
            'base_only': sorted(rtti - with_locator),
            'defined': sum(1 for r in rtti_rows if r['definitions']),
            'only_in_cpp': [r['name'] for r in rtti_rows if r['definitions'] and not r['in_header']],
            'defined_more_than_once': {r['name']: r['definitions'] for r in rtti_rows if len(r['definitions']) > 1},
            'not_defined': [r['name'] for r in rtti_rows if not r['definitions']],
            'classes': rtti_rows},
        'types': {
            'names': len(rows), 'definitions': sum(len(defs[r['name']]) for r in rows),
            'categories': {cat: sum(1 for r in rows if r['category'] == cat) for cat in CATEGORIES},
            'views_with_class': sum(1 for r in rows if r.get('views')),
            'views_without_class': sum(1 for r in rows if r['category'] == 'view' and not r.get('views')),
            'viewed_classes': {cls: sorted(v) for cls, v in sorted(viewed.items())},
            'evidence': dict(Counter(k for r in rows for kinds in r.get('views', {}).values() for k in kinds)),
            'named_like_view': sum(1 for r in rows if r.get('named_like_view')),
            'defined_more_than_once': {r['name']: r['definitions'] for r in rows if len(r['definitions']) > 1},
            'rows': rows}}


def render(report: dict) -> str:
    r, t = report['rtti'], report['types']
    lines = [f"RTTI type descriptors: {r['descriptors']} ({r['with_locator']} with a complete object locator; "
             f"{len(r['base_only'])} only as bases: {', '.join(r['base_only'])})",
             f"  defined in src/: {r['defined']}; only in a .cpp: {len(r['only_in_cpp'])}"
             + (f" ({', '.join(r['only_in_cpp'])})" if r['only_in_cpp'] else ''),
             f"  defined more than once: {len(r['defined_more_than_once'])}"]
    for name, where in r['defined_more_than_once'].items():
        lines.append(f"    {name}: {', '.join(where)}")
    lines.append(f"  not defined: {len(r['not_defined'])} ({', '.join(r['not_defined'])})")
    cats = t['categories']
    lines.append(f"other types: {t['names']} names, {t['definitions']} definitions: "
                 + ', '.join(f'{cats[c]} {c}' for c in CATEGORIES))
    lines.append(f"  views: {t['views_with_class']} of {len(t['viewed_classes'])} RTTI classes, "
                 f"{t['views_without_class']} with no class found; evidence "
                 + ', '.join(f'{k} {v}' for k, v in sorted(t['evidence'].items())))
    lines.append(f"  plain records named or commented like a view (hint only): {t['named_like_view']}")
    lines.append(f"  defined more than once: {len(t['defined_more_than_once'])}")
    for name, where in t['defined_more_than_once'].items():
        lines.append(f"    {name}: {', '.join(where)}")
    lines.append('views by RTTI class:')
    rows = {x['name']: x for x in t['rows']}
    for cls, views in t['viewed_classes'].items():
        lines.append(f'  {cls}: ' + '; '.join(
            f"{v} ({', '.join(rows[v]['views'][cls])}; {rows[v]['definitions'][0]})" for v in views))
    for cat in CATEGORIES:
        by_file = defaultdict(list)
        for x in t['rows']:
            if x['category'] == cat:
                for d in x['definitions']:
                    by_file[d.rsplit(':', 1)[0]].append(x['name'] + ('' if cat == 'view' and x.get('views') or
                                                                    cat != 'view' else '?'))
        lines.append(f'{cat} ({cats[cat]}):' + (" ('?': no class found)" if cat == 'view' else ''))
        for f in sorted(by_file):
            lines.append(f"  {f}: {', '.join(sorted(set(by_file[f])))}")
    return '\n'.join(lines) + '\n'


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--json', type=Path, default=None, help='write the full census here')
    ap.add_argument('--root', type=Path, default=ROOT, help=argparse.SUPPRESS)
    a = ap.parse_args(argv)
    report = census(a.root)
    if a.json:
        a.json.parent.mkdir(parents=True, exist_ok=True)
        a.json.write_text(json.dumps(report, indent=1))
    print(render(report), end='')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
