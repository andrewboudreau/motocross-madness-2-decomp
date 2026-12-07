#!/usr/bin/env python3
"""List the ``*.bindings.json`` keys that no built object defines, and why.

A binding is read when an object names it. The strict matcher
(``mcm2tool/resolved_match.py``), ``tools/unit_layout.py`` and the linked
audits look each relocation's target up by symbol name, so a key that no
object defines or references resolves nothing. Only the audits that walk every
key (``tools/audit_bindings.py``, ``tools/check_signatures.py``) still read it,
and they then check a declaration the build no longer has.

The keys are those of every ``src``/``samples`` ``*.bindings.json``, the
``symbol`` of each calibration case in ``tools/run_calibration.py`` and the
``candidate_symbol_contains`` of each ``targets.json`` entry
(``tools/run_physics_samples.py``); the last two are resolved like
``CoffObject.find_symbol`` (the exact name, else the one symbol that contains
it) in the object of their source. The objects are the linked build's
(``tools/build_game.py``; a source that another source includes is part of the
includer's object, ``config/game_build.json`` ``included_sources``) and, with
``--vc6-root``, the sources outside the build that carry a bindings file, a
calibration case or a target, compiled into ``work/stale-bindings/objects``.

Each key is

* ``defined``: an object defines it (external, static or common);
* ``referenced``: objects only refer to it, and the linker takes it from a
  library, an import, a weak external (VC6's ``??_E`` vector deleting
  destructor stands for ``??_G``) or a ``config/game_build.json`` link alias;
* ``pseudo``: a key the matcher derives from a relocation, and reads:
  ``<function>$ehhandler`` and ``<function>$scopetable`` (the function's /GX
  or ``__try`` prologue pushes them) and ``__FILE__:<basename>`` (an object
  matched with the file has a source-path literal of that basename, or a
  source of that name exists for a runner to compile);
* ``fallback``: a plain ``__FILE__`` key, which the matcher reads for a path
  literal without its own ``__FILE__:<basename>`` key (``read`` says whether
  an object matched with the file has such a literal);
* ``stale``: none of these.

A stale key gets a suggested class, from the evidence listed with it. The
suggestion is a lead; the reviewer decides:

* ``inline``: the sources still have an inline body with this name and
  signature, so VC6 emits no copy; ``covered_by`` lists the keys that bind
  the same VA through a symbol the build has, and an empty list is a gap;
* ``renamed``: an object of the file's unit names another key bound to the
  same VA: in this file, the current name is already bound (drop the old
  key); only in another file, rekey;
* ``declared``: the sources still name it, but no object defines or uses it
  (a declaration left without a body or a caller): drop;
* ``dead``: the identifier occurs nowhere in ``src/`` or ``samples/`` outside
  the bindings files: drop;
* ``pseudo``: a pseudo key that nothing reads, the ``??_C@`` name of a
  source-path literal (the matcher reads those as ``__FILE__:<basename>``) or
  a placeholder bound to 0: drop;
* ``unclassified``: keep, and look.

``--retail`` adds what retail has at each stale code VA: its first bytes, the
direct calls and jumps to it and the times the image stores the address (an
out-of-line copy is called or referenced).

    PYTHONPATH=. python tools/stale_bindings.py [--build work/game-build/build-X]
        [--vc6-root DIR] [--retail EXE] [--json OUT] [--fail]

Without ``--build`` the newest ``work/game-build/build-*`` is read. With
``--fail`` the exit status is 1 when a key, case or target is stale.
"""
from __future__ import annotations

import argparse
import ast
import json
import os
import re
import struct
import subprocess
import sys
from collections import defaultdict
from dataclasses import dataclass, field
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

PSEUDO_SUFFIXES = ('$ehhandler', '$scopetable')
CLASSES = ('renamed', 'inline', 'declared', 'dead', 'pseudo', 'unclassified')
# MSVC operator codes after `??` (``??H`` is operator+), as a source spells them.
OPERATOR_CODES = {'2': 'new', '3': 'delete', '4': '=', '5': '>>', '6': '<<', '7': '!', '8': '==',
                  '9': '!=', 'A': '[]', 'C': '->', 'D': '*', 'E': '++', 'F': '--', 'G': '-',
                  'H': '+', 'I': '&', 'J': '->*', 'K': '/', 'L': '%', 'M': '<', 'N': '<=',
                  'O': '>', 'P': '>=', 'Q': ',', 'R': '()', 'S': '~', 'T': '^', 'U': '|',
                  'V': '&&', 'W': '||', 'X': '*=', 'Y': '+=', 'Z': '-=', '_0': '/=',
                  '_1': '%=', '_2': '>>=', '_3': '<<=', '_4': '&=', '_5': '|=', '_6': '^='}
# `??_C@` name of an absolute path literal: "Z:\..." spelt Z?3?2.
PATH_LITERAL = re.compile(r'^\?\?_C@_[0-9A-Z]\w*@\w+@[A-Za-z]\?3\?2')


def hx(v: int) -> str:
    return f'0x{v:08x}'


# ------------------------------------------------------------------ inputs

def rel(path: Path, root: Path) -> str:
    try:
        return path.resolve().relative_to(root.resolve()).as_posix()
    except ValueError:
        return path.as_posix()


def binding_files(root: Path = ROOT) -> dict[str, dict[str, int]]:
    """Repository-relative bindings path -> {key: VA}."""
    out = {}
    for tree in ('src', 'samples'):
        base = root / tree
        if not base.is_dir():
            continue
        for path in sorted(base.rglob('*.bindings.json')):
            try:
                data = json.loads(path.read_text(encoding='utf-8'))
            except ValueError:
                continue
            if isinstance(data, dict):
                out[path.relative_to(root).as_posix()] = {
                    k: int(v, 0) if isinstance(v, str) else int(v) for k, v in data.items()
                    if isinstance(v, (str, int))}
    return out


def calibration_cases(root: Path = ROOT) -> list[dict]:
    """``CASES`` of ``tools/run_calibration.py``, read without importing it."""
    path = root / 'tools/run_calibration.py'
    if not path.is_file():
        return []
    for node in ast.parse(path.read_text(encoding='utf-8')).body:
        if isinstance(node, ast.Assign) and any(isinstance(t, ast.Name) and t.id == 'CASES'
                                                for t in node.targets):
            return list(ast.literal_eval(node.value))
    return []


def physics_targets(root: Path = ROOT) -> list[dict]:
    """``targets.json`` entries, their source and bindings made repository-relative."""
    out = []
    for path in sorted(p for tree in ('src', 'samples') if (root / tree).is_dir()
                       for p in (root / tree).rglob('targets.json')):
        try:
            data = json.loads(path.read_text(encoding='utf-8'))
        except ValueError:
            continue
        for t in data if isinstance(data, list) else []:
            if not isinstance(t, dict) or not t.get('source'):
                continue
            row = {'source': rel(path.parent / t['source'], root),
                   'symbol': t.get('candidate_symbol_contains'), 'va': t.get('target_va'),
                   'targets': rel(path, root)}
            if t.get('bindings'):
                row['bindings'] = rel(path.parent / t['bindings'], root)
            out.append(row)
    return out


def included_sources(root: Path = ROOT) -> dict[str, str]:
    """Source -> the source that includes it (``config/game_build.json`` ``included_sources``)."""
    spec = root / 'config/game_build.json'
    if not spec.is_file():
        return {}
    data = json.loads(spec.read_text(encoding='latin-1'))
    return {x['path']: x['included_by'] for x in data.get('included_sources', [])
            if x.get('path') and x.get('included_by')}


def latest_build(root: Path = ROOT) -> Path | None:
    builds = sorted((root / 'work/game-build').glob('build-*/report.json'),
                    key=lambda p: p.stat().st_mtime)
    return builds[-1].parent if builds else None


def build_objects(build: Path) -> dict[str, Path]:
    """Source -> object of a linked build; ``<link-aliases>`` for the alias object."""
    out = {}
    report = build / 'report.json'
    rows = json.loads(report.read_text()).get('sources', []) if report.is_file() else []
    for row in rows:
        path = Path(row.get('object', ''))
        if not path.is_file():
            path = (build / 'objects' / row['source']).with_suffix('.obj')
        if path.is_file():
            out[row['source']] = path
    alias = build / 'link-aliases.obj'
    if alias.is_file():
        out['<link-aliases>'] = alias
    return out


def outside_sources(root: Path, files: dict, cases: list[dict], targets: list[dict],
                    built: set[str], included: dict[str, str]) -> dict[str, dict]:
    """Sources outside the build that carry bindings, cases or targets -> compile options."""
    out: dict[str, dict] = {}

    def want(src, includes=(), physics=False):
        if not src or src in built or src in included or not (root / src).is_file():
            return
        row = out.setdefault(src, {'includes': [], 'physics': False})
        row['physics'] |= physics
        for inc in includes:
            if inc not in row['includes']:
                row['includes'].append(inc)

    for c in cases:
        want(c.get('source'), c.get('includes', []))
    for t in targets:
        want(t['source'], ['src/krusty2'], physics=True)
    for path in files:
        src = path[:-len('.bindings.json')] + '.cpp'
        physics = src.startswith('samples/physics/')
        want(src, ['src/krusty2'] if physics else [], physics)
    return out


def compile_outside(root: Path, sources: dict[str, dict], vc6_root: str, out: Path) -> dict[str, Path]:
    """Compile each source with authentic VC6 (``tools/compile.py``); source -> object.

    Physics sources take ``tools/run_physics_samples.py``'s profile (vc6_o2_ml),
    the rest ``tools/compile.py``'s default."""
    done = {}
    for src, opts in sorted(sources.items()):
        obj = out / (src.replace('/', '_').rsplit('.', 1)[0] + '.obj')
        cmd = [sys.executable, str(root / 'tools/compile.py'), str(root / src), '-o', str(obj),
               '--compiler', 'vc6', '--vc6-root', vc6_root]
        if opts['physics']:
            cmd += ['--profile', 'vc6_o2_ml']
        for inc in opts['includes']:
            cmd += ['--include', str(root / inc)]
        r = subprocess.run(cmd, cwd=root, text=True, encoding='latin-1',
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        if r.returncode == 0 and obj.is_file():
            done[src] = obj
        else:
            print(f'note: {src} did not compile; what only it names stays unchecked', file=sys.stderr)
    return done


# ------------------------------------------------------------------ symbol tables

@dataclass
class Tables:
    defined: dict[str, set[str]] = field(default_factory=lambda: defaultdict(set))
    referenced: dict[str, set[str]] = field(default_factory=lambda: defaultdict(set))
    functions: dict[str, list] = field(default_factory=lambda: defaultdict(list))  # name -> [(source, obj, sym)]
    file_literals: dict[str, set[str]] = field(default_factory=lambda: defaultdict(set))  # source -> basenames
    objects: dict[str, object] = field(default_factory=dict)

    def add(self, source: str, obj) -> None:
        from mcm2tool.resolved_match import _source_path_literal
        self.objects[source] = obj
        for s in obj.symbols:
            if s.storage_class == 2:
                if s.section_number > 0 or (s.section_number == 0 and s.value > 0):
                    self.defined[s.name].add(source)
                elif s.section_number == 0:
                    self.referenced[s.name].add(source)
            elif s.storage_class == 3 and s.section_number > 0:
                self.defined[s.name].add(source)
            elif s.storage_class == 105:        # weak external
                self.referenced[s.name].add(source)
            if s.type == 0x20 and s.section_number > 0 and s.storage_class in (2, 3):
                self.functions[s.name].append((source, obj, s))
        for r in obj.relocations:
            record = obj.symbol_by_index.get(r.symbol_index)
            if record is not None and record.name.startswith('??_C@'):
                base = _source_path_literal(obj, record)
                if base:
                    self.file_literals[source].add(base)

    def used(self, name: str) -> bool:
        return name in self.defined or name in self.referenced


def needed_keys(obj, sym) -> set[str]:
    """The binding names the strict matcher asks for when it places ``sym``."""
    from mcm2tool.resolved_match import RelocationError, match_object
    raw, _, _ = obj.symbol_extent(sym)
    names: dict[str, int] = {}
    for _ in range(4096):
        try:
            match_object(obj, sym.name, 0x401000, raw, names)
            break
        except RelocationError as e:
            msg = str(e)
            if not msg.startswith('unresolved symbol: '):
                break
            names[msg[len('unresolved symbol: '):]] = 0
    return set(names)


def find_symbol(obj, query: str) -> str | None:
    """``CoffObject.find_symbol``'s answer, or None when it raises."""
    try:
        return obj.find_symbol(query).name
    except Exception:  # noqa: BLE001 - CoffError: missing or ambiguous
        return None


# ------------------------------------------------------------------ names in the sources

def key_identity(key: str) -> tuple[str | None, str | None]:
    """(class scope, identifier): ``?Place@Vegetation@@..`` -> (Vegetation, Place)."""
    if key.startswith(('??_C@', '??_7', '??_8', '??_R', '__FILE__')):
        return None, None
    m = re.match(r'^\?\?([0-9A-Z]|_[0-9A-Z])((?:[A-Za-z_]\w*@)*)@', key)
    if m:
        code, scope = m.group(1), [s for s in m.group(2).split('@') if s]
        cls = scope[0] if scope else None
        if code == '0':
            return cls, cls
        if code in ('1', '_E', '_G'):
            return cls, '~' + cls if cls else None
        op = OPERATOR_CODES.get(code)
        return cls, 'operator' + op if op else None
    m = re.match(r'^\?([A-Za-z_]\w*)@((?:[A-Za-z_]\w*@)*)@', key)
    if m:
        scope = [s for s in m.group(2).split('@') if s]
        return (scope[0] if scope else None), m.group(1)
    m = re.match(r'^_([A-Za-z_]\w*?)(?:@\d+)?$', key)
    if m:
        return None, m.group(1)
    return None, None


def udt_names(key: str) -> set[str]:
    """Class names in a mangled key's return and parameter types; empty if undecoded."""
    if not key.startswith('?'):
        return set()
    try:
        from tools.check_signatures import Demangler
        d = Demangler(key)
        d.parse()
    except Exception:  # noqa: BLE001 - Unsupported, or the decoder is unavailable
        return set()
    return set(d.names) - set(d.qname.split('::'))


def strip_comments(text: str) -> str:
    text = re.sub(r'/\*.*?\*/', lambda m: '\n' * m.group(0).count('\n'), text, flags=re.S)
    return re.sub(r'//[^\n]*', '', text)


def class_body(text: str, brace: int) -> str:
    depth = 0
    for i in range(brace, len(text)):
        if text[i] == '{':
            depth += 1
        elif text[i] == '}':
            depth -= 1
            if depth == 0:
                return text[brace + 1:i]
    return text[brace + 1:]


def top_level(body: str) -> str:
    """A class body without the bodies of the classes nested in it."""
    out, i = [], 0
    for m in re.finditer(r'\b(?:struct|class|union)\s+\w*\s*(?::[^;{]*)?\{', body):
        if m.start() < i:
            continue
        out.append(body[i:m.start()])
        i = m.end() + len(class_body(body, m.end() - 1)) + 1
    out.append(body[i:])
    return ''.join(out)


class SourceIndex:
    """Comment-free C/C++ sources of src/ and samples/ (the bindings files are JSON)."""

    def __init__(self, root: Path = ROOT):
        self.texts: dict[str, str] = {}
        for tree in ('src', 'samples'):
            base = root / tree
            if not base.is_dir():
                continue
            for p in sorted(base.rglob('*')):
                if p.is_file() and p.suffix.lower() in ('.cpp', '.h', '.hpp', '.inl', '.c'):
                    self.texts[p.relative_to(root).as_posix()] = strip_comments(
                        p.read_text(encoding='latin-1'))
        self.basenames = {Path(p).name.lower() for p in self.texts}

    def mentions(self, ident: str) -> list[str]:
        if ident.startswith('operator'):
            pat = re.compile(r'\boperator\s*' + re.escape(ident[len('operator'):]) + r'\s*\(')
        else:
            pat = re.compile(r'(?<![\w~])' + re.escape(ident.lstrip('~')) + r'\b')
        return [p for p, t in self.texts.items() if pat.search(t)]

    def inline_body(self, cls: str | None, ident: str, udts=()) -> list[str]:
        """Files with an inline definition of ``cls::ident`` whose signature names ``udts``.

        Inline means declared ``inline`` (or ``__forceinline``) or defined in its
        class body."""
        if ident.startswith('operator'):
            name = r'operator\s*' + re.escape(ident[len('operator'):])
        elif ident.startswith('~'):
            name = '~' + re.escape(ident[1:])
        else:
            name = re.escape(ident)
        call = r'\s*\([^;{}()]*\)\s*(?:const\s*)?(?::[^;{}]*)?\{'
        free = re.compile(r'\b(?:inline|__inline|__forceinline)\b[^;{}]*?(?<![\w:~])'
                          + (re.escape(cls) + r'\s*::\s*' if cls else '') + name + call)
        member = re.compile(r'(?<![\w:~])' + name + call)

        def names_all(signature: str) -> bool:
            return all(re.search(r'\b' + re.escape(u) + r'\b', signature) for u in udts)

        out = []
        for p, t in self.texts.items():
            hit = any(names_all(m.group(0)) for m in free.finditer(t))
            if not hit and cls:
                for m in re.finditer(r'\b(?:struct|class)\s+' + re.escape(cls) + r'\b[^;{]*\{', t):
                    body = top_level(class_body(t, m.end() - 1))
                    if any(names_all(x.group(0)) for x in member.finditer(body)):
                        hit = True
                        break
            if hit:
                out.append(p)
        return out


# ------------------------------------------------------------------ the scan

def users_of(files: dict, cases: list[dict], targets: list[dict],
             included: dict[str, str]) -> dict[str, set[str]]:
    """Bindings file -> sources whose objects are matched with it."""
    out: dict[str, set[str]] = defaultdict(set)
    for path in files:
        src = path[:-len('.bindings.json')] + '.cpp'
        out[path].add(included.get(src, src))
    for row in list(cases) + list(targets):
        b, src = row.get('bindings'), row.get('source')
        if b and src:
            out[b].add(included.get(src, src))
    return out


def scan(files: dict[str, dict[str, int]], cases: list[dict], targets: list[dict], tables: Tables,
         included: dict[str, str], sources: SourceIndex | None = None) -> dict:
    """Every key's status, and the stale keys' evidence and suggested class."""
    users = users_of(files, cases, targets, included)
    by_va: dict[int, set[tuple[str, str]]] = defaultdict(set)
    for path, d in files.items():
        for k, v in d.items():
            by_va[v].add((path, k))
    fn_cache: dict[tuple[int, int], set[str]] = {}

    def reads_pseudo(key: str) -> bool:
        suffix = next(s for s in PSEUDO_SUFFIXES if key.endswith(s))
        for _, obj, sym in tables.functions.get(key[:-len(suffix)], ()):
            k = (id(obj), sym.index)
            if k not in fn_cache:
                try:
                    fn_cache[k] = needed_keys(obj, sym)
                except Exception:  # noqa: BLE001 - no measurable extent: not read here
                    fn_cache[k] = set()
            if key in fn_cache[k]:
                return True
        return False

    rows = []
    for path, d in sorted(files.items()):
        literals = set().union(*(tables.file_literals.get(s, set()) for s in users.get(path, ())))
        for key, va in d.items():
            row = {'file': path, 'key': key, 'va': hx(va)}
            if tables.used(key):
                row['status'] = 'defined' if key in tables.defined else 'referenced'
            elif key.endswith(PSEUDO_SUFFIXES):
                row['status'] = 'pseudo' if reads_pseudo(key) else 'stale'
            elif key.startswith('__FILE__:'):
                base = key.split(':', 1)[1].lower()
                if base in literals:
                    row['status'] = 'pseudo'
                elif sources is not None and base in sources.basenames:
                    row['status'], row['read'] = 'pseudo', 'a source of that name'
                else:
                    row['status'] = 'stale'
            elif key == '__FILE__':
                row['status'] = 'fallback'
                row['read'] = any(f'__FILE__:{b}' not in d for b in literals)
            else:
                row['status'] = 'stale'
            if row['status'] == 'stale':
                classify(row, key, va, path, d, by_va, tables, users, sources)
            rows.append(row)

    def lookups(entries, kind):
        out = []
        for c in entries:
            src = included.get(c.get('source') or '', c.get('source'))
            obj = tables.objects.get(src)
            row = {kind: c.get('name') or c.get('targets'), 'source': c.get('source'),
                   'symbol': c.get('symbol'), 'va': c.get('target_va') or c.get('va')}
            if not c.get('symbol') or obj is None:
                row['status'] = 'unchecked'
            else:
                name = find_symbol(obj, c['symbol'])
                row['status'] = 'resolved' if name else 'stale'
                if name and name != c['symbol']:
                    row['resolves_to'] = name
            out.append(row)
        return out

    return {'keys': rows, 'cases': lookups(cases, 'case'), 'targets': lookups(targets, 'targets')}


def classify(row: dict, key: str, va: int, path: str, d: dict, by_va, tables: Tables,
             users: dict, sources: SourceIndex | None) -> None:
    """Suggested class of a stale key (see the module docstring), with its evidence."""
    unit_names = set()
    for src in users.get(path, ()):
        obj = tables.objects.get(src)
        if obj is not None:
            unit_names |= {s.name for s in obj.symbols}
    others = [(p, k) for p, k in by_va.get(va, ()) if k != key]
    row['covered_by'] = sorted({k for _, k in others if tables.used(k)})
    here = sorted(k for p, k in others if p == path and k in unit_names)
    elsewhere = sorted({k for p, k in others if p != path and k in unit_names and k not in d})
    if here:
        row['unit_binds'] = here
    if elsewhere:
        row['unit_names'] = elsewhere
    cls, ident = key_identity(key)
    row['identity'] = '::'.join(x for x in (cls, ident) if x) if ident else None
    if key.endswith(PSEUDO_SUFFIXES) or key.startswith('__FILE__') or va == 0 or PATH_LITERAL.match(key):
        row['class'] = 'pseudo'
        row['why'] = ('placeholder bound to 0' if va == 0 else
                      'source-path literal: the matcher reads it as __FILE__:<basename>'
                      if PATH_LITERAL.match(key) else 'no object reads it')
        return
    if sources is not None and ident:
        row['mentions'] = sources.mentions(ident)[:8]
        inline = sources.inline_body(cls, ident, udt_names(key))
        if inline:
            row['inline_in'] = inline[:4]

    def same_name(k):
        return key_identity(k)[1] == ident

    if row.get('inline_in'):
        row['class'] = 'inline'
        row['why'] = ('inline body, so no out-of-line copy'
                      + ('' if row['covered_by'] else '; gap: no key with a built symbol binds the VA'))
    elif here:
        new = next((k for k in here if same_name(k)), here[0])
        row['class'] = 'renamed'
        row['why'] = ('re-signatured' if same_name(new) else 'renamed') + f': the unit binds {new} here'
    elif elsewhere:
        row['class'] = 'renamed'
        row['why'] = f'the unit names {elsewhere[0]}, bound to the same VA in another file: rekey'
    elif sources is not None and ident and not row.get('mentions'):
        row['class'] = 'dead'
        row['why'] = f'{ident} occurs nowhere in src/ or samples/'
    elif row.get('mentions'):
        row['class'] = 'declared'
        row['why'] = 'the sources name it, but no object defines or uses it'
    else:
        row['class'] = 'unclassified'
        row['why'] = ''


# ------------------------------------------------------------------ retail evidence

def retail_evidence(retail_path: Path, rows: list[dict]) -> None:
    """First bytes, direct calls/jumps and stored copies of each stale code VA."""
    from mcm2tool.pe import PEImage
    pe = PEImage(retail_path)
    text = next(s for s in pe.sections if s.characteristics & 0x20)
    lo = pe.image_base + text.virtual_address
    size = min(text.raw_size, text.virtual_size)
    blob = pe.data[text.raw_offset:text.raw_offset + size]
    calls: dict[int, int] = defaultdict(int)
    for op in (0xe8, 0xe9):
        i = blob.find(bytes([op]))
        while 0 <= i <= len(blob) - 5:
            calls[(lo + i + 5 + struct.unpack_from('<i', blob, i + 1)[0]) & 0xffffffff] += 1
            i = blob.find(bytes([op]), i + 1)
    for row in rows:
        if row.get('status') != 'stale':
            continue
        va = int(row['va'], 16)
        if not lo <= va < lo + size:
            continue
        pattern, stored, i = struct.pack('<I', va), 0, pe.data.find(struct.pack('<I', va))
        while i >= 0:
            stored += 1
            i = pe.data.find(pattern, i + 1)
        row['retail'] = {'first_bytes': pe.bytes_at_va(va, 12).hex(' '),
                         'direct_calls': calls.get(va, 0), 'stored_addresses': stored}


# ------------------------------------------------------------------ main

def render(report: dict) -> str:
    keys = report['keys']
    counts = defaultdict(int)
    for r in keys:
        counts[r['status']] += 1
    lines = [f"{len(keys)} keys in {len({r['file'] for r in keys})} files: "
             + ', '.join(f'{n} {s}' for s, n in sorted(counts.items()))]
    unread = [r['file'] for r in keys if r['status'] == 'fallback' and not r.get('read')]
    if unread:
        lines.append(f'{len(unread)} plain __FILE__ fallbacks have no literal to serve now: '
                     + ', '.join(Path(f).name for f in unread))
    for label in ('cases', 'targets'):
        entries = report.get(label, [])
        cs = defaultdict(int)
        for c in entries:
            cs[c['status']] += 1
        lines.append(f"{len(entries)} {'calibration cases' if label == 'cases' else 'physics targets'}: "
                     + ', '.join(f'{n} {s}' for s, n in sorted(cs.items())))
        for c in entries:
            if c['status'] == 'stale':
                lines.append(f"  stale {c['symbol']} ({c['source']})")
    stale = [r for r in keys if r['status'] == 'stale']
    lines.append(f"{len(stale)} stale bindings ({len({r['key'] for r in stale})} distinct keys):")
    for klass in CLASSES:
        for r in (r for r in stale if r.get('class', 'unclassified') == klass):
            extra = []
            if r.get('covered_by') and klass in ('inline', 'dead'):
                extra.append('covered by ' + ', '.join(r['covered_by'][:2])
                             + (f" +{len(r['covered_by']) - 2}" if len(r['covered_by']) > 2 else ''))
            if r.get('retail'):
                extra.append('retail calls %d, stored %d' % (r['retail']['direct_calls'],
                                                            r['retail']['stored_addresses']))
            lines.append(f"  {klass:9} {r['va']} {r['key']}  ({r['file']}) {r.get('why', '')}"
                         + (f" [{'; '.join(extra)}]" if extra else ''))
    return '\n'.join(lines) + '\n'


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--build', type=Path, default=None, help='linked build directory (default: newest)')
    ap.add_argument('--vc6-root', default=os.environ.get('VC6_ROOT'),
                    help='compile the sources outside the build that carry bindings, cases or targets')
    ap.add_argument('--retail', type=Path, default=None, help='retail exe: bytes, calls and stored addresses')
    ap.add_argument('--json', type=Path, default=None)
    ap.add_argument('--fail', action='store_true', help='exit 1 when a key, case or target is stale')
    ap.add_argument('--root', type=Path, default=ROOT, help=argparse.SUPPRESS)
    a = ap.parse_args(argv)
    from mcm2tool.coff import CoffObject
    root = a.root
    build = a.build or latest_build(root)
    if build is None:
        print('no linked build: run tools/build_game.py first', file=sys.stderr)
        return 2
    files = binding_files(root)
    cases = calibration_cases(root)
    targets = physics_targets(root)
    included = included_sources(root)
    tables = Tables()
    objects = build_objects(build)
    for src, path in objects.items():
        tables.add(src, CoffObject(path))
    outside = outside_sources(root, files, cases, targets, set(objects), included)
    if a.vc6_root and outside:
        for src, path in compile_outside(root, outside, a.vc6_root,
                                         root / 'work/stale-bindings/objects').items():
            tables.add(src, CoffObject(path))
    elif outside:
        print(f'note: {len(outside)} sources outside the build are not compiled (no --vc6-root); '
              'keys only they name show as stale', file=sys.stderr)
    report = scan(files, cases, targets, tables, included, SourceIndex(root))
    if a.retail:
        retail_evidence(a.retail, report['keys'])
    report['build'] = str(build)
    report['objects'] = len(tables.objects)
    if a.json:
        a.json.parent.mkdir(parents=True, exist_ok=True)
        a.json.write_text(json.dumps(report, indent=1))
    print(f"{report['objects']} objects ({build})")
    print(render(report), end='')
    stale = any(r['status'] == 'stale' for part in ('keys', 'cases', 'targets') for r in report[part])
    return 1 if a.fail and stale else 0


if __name__ == '__main__':
    raise SystemExit(main())
