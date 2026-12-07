#!/usr/bin/env python3
"""Prove an edit codegen-neutral: compile the affected units at two trees and classify each object.

usage:
  PYTHONPATH=. python tools/objproof.py [UNIT ...] [--base REV] [--new-rev REV]
      [--map MAP.json] [--infer-map] [--write-map OUT.json] [--roots src,samples,tests/fixtures]
      [--accept VERDICT,...] [--extra FLAG] [--jobs N] [--tag TAG] [--keep] [--json] [-v]
  PYTHONPATH=. python tools/objproof.py --old-dir DIR --new-dir DIR [UNIT ...] [options]
  PYTHONPATH=. python tools/objproof.py --compare OLD.obj NEW.obj [--old-root DIR] [--new-root DIR] [--map MAP.json]

Trees. The baseline is REV (default HEAD), exported with `git archive` into
work/objproof/TAG/old (never a git worktree). The new side is the working tree
(tracked and untracked, unignored files) copied into work/objproof/TAG/new, or
--new-rev exported there. Only src/, samples/, tests/fixtures/ and config/ are
copied. The two roots have equal length, so a __FILE__ literal keeps its size
and only the root text differs; that root is normalised away (object hashes
pinned in tests/fixtures depend on the checkout path for the same reason).
--old-dir/--new-dir compile two existing trees in place instead.

Units. Without UNITs, every .cpp under --roots (default src) whose include
closure (mcm2tool/include_graph.py) reaches a file that differs between the
trees, or whose compile flags differ. Each unit is compiled in each tree with
authentic VC6 the way tools/build_game.py compiles it: that tree's
config/game_build.json profile, /I directories and per-unit flags (plus --extra).
Needs VC6_ROOT. Objects and report.json stay in work/objproof/TAG.

Normalised before comparing: .debug$* sections, line-number symbols
(.bf/.lf/.ef/.file) and the COFF timestamp are dropped; the tree root in
section bytes, the `??_C@` names of literals that spell it and
anonymous-namespace stamps are normalised. Sections are keyed by their COMDAT
symbol (associative ones by their parent), so a section is named by the
function or datum it holds. Compiler-numbered names are named by place, not
number: $L/goto labels, $T EH tables and $SG strings by the section that
defines them, the $E/$S initialisers by first appearance. Verdicts:

  IDENTICAL     equal.
  NAME-ONLY     equal once old names go through the rename map: JSON
                {old: new}, applied as substring replacements, longest first,
                to symbol names, relocation targets and RTTI type-name strings.
  BSS-ORDER     equal except where .bss statics sit (VC6's .bss order follows
                the names, so renaming a file static can move it).
  COMDAT-ORDER  the same sections and symbols in a different order.
  CHANGED       anything else, with the differing sections (by function or
                datum), byte and relocation counts, and symbol differences.

A verdict names the strongest relaxation needed; JSON lists them all. When
names differ and the map does not explain them, the report proposes renames
(same place in both symbol tables, else the same ?Name@Scope@@ prefix);
--infer-map accepts them and --write-map saves them for review. Exit 0 when
every unit's verdict is in --accept (default IDENTICAL,NAME-ONLY), 1
otherwise (ERROR when a side fails to compile), 2 for usage errors.
"""
from __future__ import annotations

import argparse
import io
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import tarfile
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass, field
from pathlib import Path, PurePosixPath

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))

from mcm2tool.coff import CoffObject  # noqa: E402
from mcm2tool.include_graph import IncludeGraph, is_source, reaching, tree_files  # noqa: E402

VERDICTS = ('IDENTICAL', 'NAME-ONLY', 'BSS-ORDER', 'COMDAT-ORDER', 'CHANGED')
RELAXATION_VERDICT = {'names': 'NAME-ONLY', 'bss': 'BSS-ORDER', 'comdat': 'COMDAT-ORDER'}
# tried in this order; the first that makes the objects equal is the verdict
SEARCH = ((), ('names',), ('bss',), ('names', 'bss'), ('comdat',), ('names', 'comdat'),
          ('bss', 'comdat'), ('names', 'bss', 'comdat'))
COPY_ROOTS = ('src', 'samples', 'tests/fixtures', 'config')
DEFAULT_INCLUDES = ['src/krusty2', 'src/reconstructed']
DEFAULT_PROFILE = 'vc6_o2_mt'
UNIT_SUFFIXES = frozenset({'.c', '.cpp'})

SCN_UNINITIALIZED = 0x80
SCN_COMDAT = 0x1000
SELECT_ASSOCIATIVE = 5
LINE_CLASSES = {101, 103}          # .bf/.lf/.ef function records and .file
WEAK_EXTERNAL = 105
# Compiler-numbered names. Labels ($L, goto labels $name$N), EH tables ($T) and $SG strings
# are named by the section that defines them; the rest ($E/$S initialisers, whose order is
# the static-initialisation order) by first appearance in the symbol table.
LOCAL_COUNTER_RE = re.compile(r'^(\$(?:SG|T|L))\d+$|^(\$[A-Za-z_]\w*\$)\d+$')
COUNTER_RE = re.compile(r'^(_?\$(?:SG|T|L|E|S))\d+$|^(\$[A-Za-z_]\w*\$)\d+$')
ANON_RE = re.compile(r'\?A0x[0-9a-f]{8}@')
ANON_PATH_RE = re.compile(r'\?%[^@]*@')
SCOPE_RE = re.compile(r'(\?+[^@]*@[^@]*@@)')


# ---------------------------------------------------------------- normalised objects

class Renamer:
    """Old-to-new renames: exact whole-name pairs first, else substrings (longest first)."""

    def __init__(self, substrings: dict[str, str] | None = None, exact: dict[str, str] | None = None):
        self.exact = dict(exact or {})
        self.substrings = sorted((substrings or {}).items(), key=lambda kv: -len(kv[0]))

    def __bool__(self):
        return bool(self.exact or self.substrings)

    def __call__(self, name: str) -> str:
        if name in self.exact:
            return self.exact[name]
        for old, new in self.substrings:
            if old in name:
                name = name.replace(old, new)
        return name


def load_map(path: str | Path | None) -> dict[str, str]:
    if not path:
        return {}
    data = json.loads(Path(path).read_text(encoding='utf-8'))
    if not isinstance(data, dict) or not all(isinstance(k, str) and isinstance(v, str) for k, v in data.items()):
        raise ValueError(f'{path}: want a JSON object of old-name -> new-name strings')
    return data


def root_pattern(roots) -> re.Pattern | None:
    """Bytes regex for each tree root, in backslash and slash spelling, any letter case."""
    forms = set()
    for root in roots:
        text = str(Path(root).resolve())
        for form in (text.replace('/', '\\'), text.replace('\\', '/')):
            forms.add(re.escape(form.encode('latin-1')))
    if not forms:
        return None
    return re.compile(b'|'.join(sorted(forms, key=len, reverse=True)), re.I)


@dataclass
class Snapshot:
    """An object reduced to what reaches the linker, in object order.

    sections: (key, name, characteristics, comdat selection, size, data or None for
    uninitialised data, relocations as (offset, type, target)).
    symbols: (name, value, section key or number, type, storage class, weak default).
    """
    sections: list = field(default_factory=list)
    symbols: list = field(default_factory=list)


def is_internal(name) -> bool:
    """Normalised literal and counter names: never renamed by a map or proposed as a rename."""
    return not isinstance(name, str) or name.startswith('??_C@<') or '#' in name


def name_text(name) -> str:
    """Display form of a normalised name (section-local counters are tuples)."""
    if isinstance(name, tuple) and name[:1] == ('local',):
        return f'{name[2]}#{name[3]} in {label(name[1]) if name[1] else "?"}'
    return str(name)


def snapshot(obj: CoffObject | str | Path, roots=(), rename: Renamer | None = None,
             intern=None) -> Snapshot:
    """Normalise one object. `intern`, when given, replaces every name (for structure-only compares)."""
    obj = obj if isinstance(obj, CoffObject) else CoffObject(obj)
    root_re = root_pattern(roots)
    clean = (lambda raw: root_re.sub(b'<ROOT>', raw)) if root_re else (lambda raw: raw)
    sections = {s.index: s for s in obj.sections}
    kept = [s for s in obj.sections if not s.name.lower().startswith('.debug')]
    kept_index = {s.index for s in kept}

    def raw(sec):
        if sec.characteristics & SCN_UNINITIALIZED or not sec.raw_ptr:
            return b''
        return obj.data[sec.raw_ptr:sec.raw_ptr + sec.raw_size]

    def aux(sym, fmt):
        return struct.unpack_from(fmt, obj.data, obj.sym_ptr + (sym.index + 1) * 18)

    section_symbol, comdat_symbol, selection = {}, {}, {}
    for s in obj.symbols:
        if s.section_number <= 0:
            continue
        sec = sections.get(s.section_number)
        if (sec is not None and s.storage_class == 3 and s.name == sec.name and s.value == 0
                and s.aux_count and s.section_number not in section_symbol):
            section_symbol[s.section_number] = s.index
            _, _, _, _, number, select = aux(s, '<IHHIHB')
            selection[s.section_number] = (number, select)
        elif s.section_number not in comdat_symbol and s.storage_class in (2, 3):
            comdat_symbol[s.section_number] = s

    def associative(index):
        return selection.get(index, (0, 0))[1] == SELECT_ASSOCIATIVE

    # A section-local counter is named (owner section key, kind, ordinal) once the keys exist;
    # one that names its own COMDAT section cannot be, and is numbered globally instead.
    key_symbols = {sym.index for index, sym in comdat_symbol.items()
                   if sections[index].characteristics & SCN_COMDAT and not associative(index)}
    local_kind = {}
    for s in obj.symbols:
        m = LOCAL_COUNTER_RE.match(s.name)
        if m and s.section_number in kept_index and s.index not in key_symbols:
            local_kind[s.index] = m.group(1) or m.group(2)

    # other names: literal contents, anonymous namespaces and counters normalised, then renamed
    counters: dict[str, str] = {}
    kinds: dict[str, int] = {}
    names: dict[int, object] = {}
    for s in obj.symbols:
        if s.index in local_kind:
            continue
        name = s.name
        counter = COUNTER_RE.match(name)
        if name.startswith('??_C@') and s.section_number in kept_index:
            text = raw(sections[s.section_number])[s.value:].split(b'\0', 1)[0]
            cleaned = clean(text)
            if cleaned != text:
                name = '??_C@<' + cleaned.decode('latin-1') + '>'
        elif counter:
            if name not in counters:
                kind = counter.group(1) or counter.group(2)
                counters[name] = '%s#%d' % (kind, kinds.get(kind, 0))
                kinds[kind] = kinds.get(kind, 0) + 1
            name = counters[name]
        else:
            name = ANON_PATH_RE.sub('?%ANON@', ANON_RE.sub('?A0x@', name))
            if rename:
                name = rename(name)
        names[s.index] = name

    def nm(index):
        name = names.get(index, '#%d' % index)
        return intern(name) if intern and isinstance(name, str) else name

    keys: dict[int, tuple] = {}
    counts: dict[tuple, int] = {}

    def make(base):
        n = counts.get(base, 0)
        counts[base] = n + 1
        return base + (n,)

    for sec in kept:
        if not sec.characteristics & SCN_COMDAT:
            keys[sec.index] = make(('plain', sec.name))
        elif not associative(sec.index):
            sym = comdat_symbol.get(sec.index)
            keys[sec.index] = make(('comdat', nm(sym.index) if sym else None, sec.name))
    for sec in kept:
        if sec.index not in keys:
            keys[sec.index] = make(('assoc', keys.get(selection[sec.index][0]), sec.name))
    ordinals: dict[tuple, int] = {}
    for s in obj.symbols:
        if s.index in local_kind:
            place = (s.section_number, local_kind[s.index])
            ordinals[place] = ordinals.get(place, -1) + 1
            names[s.index] = ('local', keys[s.section_number], local_kind[s.index], ordinals[place])

    def target(index):
        sym = obj.symbol_by_index.get(index)
        if sym is None:
            return ('index', index)
        if section_symbol.get(sym.section_number) == index:
            return ('section', keys.get(sym.section_number))
        return ('symbol', nm(index))

    relocations: dict[int, list] = {}
    for r in obj.relocations:
        relocations.setdefault(r.section_number, []).append(r)
    snap = Snapshot()
    for sec in kept:
        comdat = selection.get(sec.index, (0, 0))[1] if sec.characteristics & SCN_COMDAT else 0
        if sec.characteristics & SCN_UNINITIALIZED:
            data, size = None, sec.raw_size
        else:
            data = clean(raw(sec))
            sym = comdat_symbol.get(sec.index)
            if sym is not None and sym.name.startswith('??_R0') and sym.name.endswith('@8'):
                # RTTI type descriptor: its name string spells the (renamed) symbol
                spelled = b'.' + sym.name[5:-2].encode('latin-1') + b'\0'
                if data[8:8 + len(spelled)] == spelled:
                    data = data[:8] + b'<TYPE>\0' + data[8 + len(spelled):]
            size = len(data)
        relocs = tuple((r.virtual_address, r.type, target(r.symbol_index))
                       for r in relocations.get(sec.index, ()))
        snap.sections.append((keys[sec.index], sec.name, sec.characteristics, comdat, size, data, relocs))
    for s in obj.symbols:
        if s.storage_class in LINE_CLASSES or (s.section_number > 0 and s.section_number not in kept_index):
            continue
        where = keys[s.section_number] if s.section_number > 0 else s.section_number
        weak = None
        if s.storage_class == WEAK_EXTERNAL and s.aux_count:
            weak = nm(aux(s, '<I')[0])
        snap.symbols.append((nm(s.index), s.value, where, s.type, s.storage_class, weak))
    return snap


def blank_bss(snap: Snapshot) -> tuple[list, list]:
    """The .bss sizes and the offsets of the symbols in .bss blanked, order kept."""
    bss = {s[0] for s in snap.sections if s[2] & SCN_UNINITIALIZED}
    sections = [s[:4] + (None,) + s[5:] if s[0] in bss else s for s in snap.sections]
    symbols = [y[:1] + (None,) + y[2:] if y[2] in bss else y for y in snap.symbols]
    return sections, symbols


def relaxed(snap: Snapshot, relaxations) -> tuple[list, list]:
    sections, symbols = snap.sections, snap.symbols
    if 'bss' in relaxations:
        sections, symbols = blank_bss(snap)
        bss = {s[0] for s in sections if s[2] & SCN_UNINITIALIZED}
        # the symbols placed in .bss may also be listed in another order
        symbols = [y for y in symbols if y[2] not in bss] + sorted((y for y in symbols if y[2] in bss), key=repr)
    if 'comdat' in relaxations:
        sections, symbols = sorted(sections, key=repr), sorted(symbols, key=repr)
    return sections, symbols


class Interner:
    """Replaces each name by its order of first appearance."""

    def __init__(self):
        self.names: list[str] = []
        self.ids: dict[str, int] = {}

    def __call__(self, name: str):
        if name not in self.ids:
            self.ids[name] = len(self.names)
            self.names.append(name)
        return ('#', self.ids[name])


def propose_renames(old: CoffObject, new: CoffObject, old_roots=(), new_roots=()) -> dict[str, str]:
    """Old -> new names that would make the objects equal, as far as they can be paired."""
    a, b = Interner(), Interner()
    sa, sb = snapshot(old, old_roots, intern=a), snapshot(new, new_roots, intern=b)
    if sa == sb or blank_bss(sa) == blank_bss(sb):     # a renamed static may also move in .bss
        return {x: y for x, y in zip(a.names, b.names) if x != y and not is_internal(x)}
    # the structure differs too: pair the names only one side has by their ?Name@Scope@@ prefix
    old_names = {y[0] for y in snapshot(old, old_roots).symbols if not is_internal(y[0])}
    new_names = {y[0] for y in snapshot(new, new_roots).symbols if not is_internal(y[0])}
    only_new = [n for n in new_names - old_names if '$' not in n and SCOPE_RE.match(n)]
    out = {}
    for name in sorted(old_names - new_names):
        m = SCOPE_RE.match(name)
        if not m or '$' in name:
            continue
        candidates = [n for n in only_new if SCOPE_RE.match(n).group(1) == m.group(1)]
        if len(candidates) == 1:
            out[name] = candidates[0]
    return out


def label(key) -> str:
    kind = key[0]
    if kind == 'comdat':
        return f'{key[1]} ({key[2]})'
    if kind == 'assoc':
        return f'{key[2]} of {label(key[1]) if key[1] else "?"}'
    return key[1] + (f' #{key[2]}' if key[2] else '')


def section_difference(a, b) -> str:
    parts = []
    if a[2] != b[2]:
        parts.append(f'characteristics 0x{a[2]:x} -> 0x{b[2]:x}')
    if a[3] != b[3]:
        parts.append(f'COMDAT selection {a[3]} -> {b[3]}')
    if a[4] != b[4]:
        parts.append(f'size {a[4]} -> {b[4]}')
    if a[5] != b[5] and a[5] is not None and b[5] is not None:
        diff = [i for i, (x, y) in enumerate(zip(a[5], b[5])) if x != y]
        count = len(diff) + abs(len(a[5]) - len(b[5]))
        first = diff[0] if diff else min(len(a[5]), len(b[5]))
        parts.append(f'{count} bytes differ from +0x{first:x}')
    if a[6] != b[6]:
        pairs = list(zip(a[6], b[6]))
        k = next((k for k, (x, y) in enumerate(pairs) if x != y), len(pairs))
        detail = ''
        if k < len(pairs):
            detail = f', first at +0x{pairs[k][0][0]:x}: {target_text(pairs[k][0][2])} -> {target_text(pairs[k][1][2])}'
        parts.append(f'relocations {len(a[6])} -> {len(b[6])}{detail}')
    return '; '.join(parts) or 'same contents'


def target_text(target) -> str:
    kind, value = target
    return label(value) if kind == 'section' and value else name_text(value)


def differences(old: Snapshot, new: Snapshot) -> list[str]:
    """What differs, by section key and symbol name (old already renamed)."""
    lines = []
    a = {s[0]: s for s in old.sections}
    b = {s[0]: s for s in new.sections}
    lines += [f'only in old: {label(k)}' for k in a if k not in b]
    lines += [f'only in new: {label(k)}' for k in b if k not in a]
    lines += [f'{label(k)}: {section_difference(a[k], b[k])}' for k in a if k in b and a[k] != b[k]]
    def by_name(symbols):
        out: dict[object, list] = {}
        for y in symbols:
            out.setdefault(y[0], []).append(y)
        return out
    sa, sb = by_name(old.symbols), by_name(new.symbols)
    for title, names in (('old', [n for n in sa if n not in sb]), ('new', [n for n in sb if n not in sa])):
        if names:
            lines.append(f'symbols only in {title} ({len(names)}): ' + ', '.join(map(name_text, names[:5]))
                         + (' ...' if len(names) > 5 else ''))
    for n, xs in sa.items():
        ys = sb.get(n)
        if ys and len(xs) == len(ys) == 1 and xs != ys:
            x, y = xs[0], ys[0]
            what = [w for w, i in (('section', 2), ('type', 3), ('class', 4), ('weak default', 5)) if x[i] != y[i]]
            if x[1] != y[1]:
                what.insert(0, f'value {x[1]} -> {y[1]}')
            lines.append(f'symbol {name_text(n)}: {", ".join(what)}')
    if not lines:
        lines.append('same contents in a different order')
    return lines


@dataclass
class Result:
    verdict: str
    relaxations: list[str] = field(default_factory=list)
    details: list[str] = field(default_factory=list)
    renames: dict[str, str] = field(default_factory=dict)      # renames the verdict relied on (inferred)
    proposed: dict[str, str] = field(default_factory=dict)     # renames that could explain a CHANGED


def classify(old_path, new_path, old_roots=(), new_roots=(), mapping: dict[str, str] | None = None,
             infer: bool = False) -> Result:
    old, new = CoffObject(old_path), CoffObject(new_path)
    if old.data[:4] + old.data[8:] == new.data[:4] + new.data[8:] and not old_roots and not new_roots:
        return Result('IDENTICAL')
    b = snapshot(new, new_roots)
    plain = snapshot(old, old_roots)
    proposed = {}
    renamer = Renamer(mapping)
    if infer:
        proposed = {k: v for k, v in propose_renames(old, new, old_roots, new_roots).items()
                    if renamer(k) != v}
        renamer = Renamer(mapping, proposed)
    mapped = snapshot(old, old_roots, renamer) if renamer else plain
    for relax in SEARCH:
        if 'names' in relax and (not renamer or mapped == plain):
            continue
        a = mapped if 'names' in relax else plain
        if relaxed(a, relax) == relaxed(b, relax):
            verdict = 'IDENTICAL'
            for item in relax:
                if VERDICTS.index(RELAXATION_VERDICT[item]) > VERDICTS.index(verdict):
                    verdict = RELAXATION_VERDICT[item]
            return Result(verdict, list(relax), renames=dict(proposed) if 'names' in relax else {})
    details = differences(mapped, b)
    if not infer:
        proposed = {k: v for k, v in propose_renames(old, new, old_roots, new_roots).items()
                    if renamer(k) != v}
    return Result('CHANGED', details=details, proposed=proposed)


# ---------------------------------------------------------------- trees and units

def git(*args, check=True, binary=False):
    r = subprocess.run(['git', *args], cwd=ROOT, capture_output=True, check=check)
    return r.stdout if binary else r.stdout.decode('utf-8')


def export_rev(rev: str, dest: Path) -> None:
    """`git archive REV` of the copied roots, unpacked into dest (working-tree line endings)."""
    roots = [r for r in COPY_ROOTS
             if subprocess.run(['git', 'cat-file', '-e', f'{rev}:{r}'], cwd=ROOT, capture_output=True).returncode == 0]
    if not roots:
        raise ValueError(f'{rev}: none of {", ".join(COPY_ROOTS)} exists')
    data = git('archive', '--format=tar', rev, '--', *roots, binary=True)
    with tarfile.open(fileobj=io.BytesIO(data)) as tar:
        for member in tar.getmembers():
            name = PurePosixPath(member.name)
            if not member.isfile() or name.is_absolute() or '..' in name.parts:
                continue
            target = dest.joinpath(*name.parts)
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(tar.extractfile(member).read())


def mirror_worktree(dest: Path) -> None:
    """Copy the working tree's tracked and untracked (unignored) files under the copied roots."""
    listed = git('ls-files', '-z', '--cached', '--others', '--exclude-standard', '--', *COPY_ROOTS)
    for name in sorted(set(filter(None, listed.split('\0')))):
        source = ROOT / name
        if source.is_file():
            target = dest / name
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(source, target)


def reset(path: Path) -> None:
    if path.exists():
        shutil.rmtree(path)
    path.mkdir(parents=True)


@dataclass
class Tree:
    label: str
    root: Path
    spec: dict
    unit_flags: dict | None = None
    flag_error: str | None = None

    @classmethod
    def load(cls, label: str, root: Path) -> 'Tree':
        root = root.resolve()
        try:
            spec = json.loads((root / 'config/game_build.json').read_text(encoding='utf-8'))
        except (OSError, ValueError):
            spec = {}
        tree = cls(label, root, spec)
        try:
            from tools.build_game import compile_flags
            tree.unit_flags = compile_flags(root, spec) if spec else {}
        except (ValueError, OSError, KeyError) as exc:
            tree.flag_error = str(exc)
        return tree

    @property
    def includes(self) -> list[str]:
        return list(self.spec.get('includes', DEFAULT_INCLUDES))

    def flags(self, unit: str) -> tuple[str, ...]:
        if self.flag_error:
            raise ValueError(f'{self.label} config/game_build.json: {self.flag_error}')
        return tuple(self.unit_flags.get((self.root / unit).resolve(), ()))

    def command(self, unit: str, obj: Path, vc6_root: str, extra=()) -> list[str]:
        profiles = self.root / 'config/compile_profiles.json'
        cmd = [sys.executable, str(ROOT / 'tools/compile.py'), str(self.root / unit), '-o', str(obj),
               '--compiler', 'vc6', '--vc6-root', vc6_root,
               '--profile', self.spec.get('profile', DEFAULT_PROFILE),
               '--profiles', str(profiles if profiles.is_file() else ROOT / 'config/compile_profiles.json')]
        for include in self.includes:
            cmd += ['--include', str(self.root / include)]
        for flag in (*self.flags(unit), *extra):
            cmd += ['--extra', flag]
        return cmd


def compile_unit(tree: Tree, unit: str, obj: Path, vc6_root: str, extra=()) -> str | None:
    """Compile one unit; None on success, else the first error line."""
    obj.parent.mkdir(parents=True, exist_ok=True)
    obj.unlink(missing_ok=True)
    try:
        cmd = tree.command(unit, obj, vc6_root, extra)
    except ValueError as exc:
        return str(exc)
    r = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, encoding='latin-1',
                       env=dict(os.environ, PYTHONPATH=str(ROOT)))
    obj.with_suffix('.log').write_text(r.stdout + r.stderr, encoding='utf-8')
    if r.returncode == 0 and obj.is_file():
        return None
    lines = [l for l in (r.stdout + r.stderr).splitlines() if 'error' in l.lower()]
    return (lines[0] if lines else f'compile failed (exit {r.returncode})')[:300]


def changed_between(old: Path, new: Path) -> list[str]:
    """Files under the copied roots whose bytes differ (or exist on one side only)."""
    def files(root):
        return {p.relative_to(root).as_posix(): p for sub in COPY_ROOTS if (root / sub).exists()
                for p in (root / sub).rglob('*') if p.is_file()}
    a, b = files(old), files(new)
    return sorted(n for n in a.keys() | b.keys()
                  if n not in a or n not in b or a[n].read_bytes() != b[n].read_bytes())


def affected_units(old: Tree, new: Tree, roots: list[str], changed: list[str]) -> dict[str, list[str]]:
    """{unit: reasons} for every unit under `roots` that a change can reach."""
    out: dict[str, list[str]] = {}

    def add(unit, why):
        if why not in out.setdefault(unit, []):
            out[unit].append(why)

    sources = [c for c in changed if is_source(c)]
    units = {}
    for tree in (old, new):
        units[tree.label] = tree_files(tree.root, roots, suffixes=UNIT_SUFFIXES)
        graph = IncludeGraph(tree.root, tree.includes)
        for unit, hits in reaching(graph, units[tree.label], sources).items():
            for hit in sorted(hits):
                add(unit, 'changed' if hit == unit else f'includes {hit}')
    # a build-wide setting reaches every unit
    everywhere = []
    if old.spec.get('profile', DEFAULT_PROFILE) != new.spec.get('profile', DEFAULT_PROFILE):
        everywhere.append('build profile changed')
    if old.includes != new.includes:
        everywhere.append('/I directories changed')
    if 'config/compile_profiles.json' in changed:
        everywhere.append('config/compile_profiles.json changed')
    for unit in sorted(set(units[old.label]) | set(units[new.label])):
        for why in everywhere:
            add(unit, why)
    for unit in sorted(set(units[old.label]) & set(units[new.label])):
        try:
            if old.flags(unit) != new.flags(unit):
                add(unit, 'compile flags changed')
        except ValueError:
            add(unit, 'config/game_build.json unreadable')
    return dict(sorted(out.items()))


def flat(unit: str) -> str:
    return unit.replace('/', '__').rsplit('.', 1)[0] + '.obj'


def prove(old: Tree, new: Tree, units: list[str], *, vc6_root: str, objdir: Path, mapping: dict,
          infer: bool, extra=(), jobs: int = 2) -> dict[str, dict]:
    """Compile every unit on both sides and classify; {unit: report row}."""
    tasks = [(tree, unit) for unit in units for tree in (old, new) if (tree.root / unit).is_file()]
    with ThreadPoolExecutor(max_workers=max(1, jobs)) as pool:
        outcomes = pool.map(lambda t: compile_unit(t[0], t[1], objdir / t[0].label / flat(t[1]), vc6_root, extra),
                            tasks)
        errors = {(tree.label, unit): error for (tree, unit), error in zip(tasks, outcomes)}
    report = {}
    for unit in units:
        row: dict = {'unit': unit}
        sides = {tree.label: (tree.label, unit) in errors for tree in (old, new)}
        failed = {side: errors[(side, unit)] for side in sides if errors.get((side, unit))}
        if failed:
            row.update(verdict='ERROR', details=[f'{side}: {err}' for side, err in failed.items()])
        elif not all(sides.values()):
            missing = [side for side, present in sides.items() if not present]
            row.update(verdict='CHANGED', details=[f'unit absent in the {missing[0]} tree'])
        else:
            result = classify(objdir / 'old' / flat(unit), objdir / 'new' / flat(unit),
                              (old.root,), (new.root,), mapping, infer)
            row.update(verdict=result.verdict, relaxations=result.relaxations, details=result.details)
            if result.renames:
                row['inferred_renames'] = result.renames
            if result.proposed:
                row['proposed_renames'] = result.proposed
        report[unit] = row
    return report


# ---------------------------------------------------------------- command line

def render_row(row: dict, verbose: bool) -> list[str]:
    extra = ''
    if row.get('relaxations'):
        extra = ' (' + ', '.join(row['relaxations']) + ')'
    if row.get('inferred_renames'):
        extra += f" [{len(row['inferred_renames'])} inferred renames]"
    lines = [f"{row['verdict']:<13} {row['unit']}{extra}"]
    details = row.get('details', [])
    for line in details if verbose else details[:8]:
        lines.append('    ' + line)
    if not verbose and len(details) > 8:
        lines.append(f'    ... {len(details) - 8} more (-v)')
    proposed = row.get('proposed_renames', {})
    if proposed:
        lines.append(f'    {len(proposed)} proposed renames (--infer-map accepts them):')
        for k, v in list(proposed.items())[:None if verbose else 5]:
            lines.append(f'      {k} -> {v}')
    return lines


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0],
                                 formatter_class=argparse.RawDescriptionHelpFormatter, epilog=__doc__)
    ap.add_argument('units', nargs='*', help='repository-relative .cpp units (default: every affected unit)')
    ap.add_argument('--base', default='HEAD', help='baseline revision (default HEAD)')
    ap.add_argument('--new-rev', help='compare with this revision instead of the working tree')
    ap.add_argument('--old-dir', type=Path, help='compile this tree in place as the baseline')
    ap.add_argument('--new-dir', type=Path, help='compile this tree in place as the new side')
    ap.add_argument('--compare', nargs=2, type=Path, metavar=('OLD_OBJ', 'NEW_OBJ'),
                    help='classify two existing objects')
    ap.add_argument('--old-root', type=Path, help='tree root to normalise in OLD_OBJ (--compare)')
    ap.add_argument('--new-root', type=Path, help='tree root to normalise in NEW_OBJ (--compare)')
    ap.add_argument('--map', help='JSON {old name: new name}')
    ap.add_argument('--infer-map', action='store_true', help='accept the renames the objects pair up')
    ap.add_argument('--write-map', type=Path, help='write the inferred or proposed renames as a map')
    ap.add_argument('--roots', default='src', help='comma-separated unit roots (default src)')
    ap.add_argument('--accept', default='IDENTICAL,NAME-ONLY', help='verdicts that pass (exit 0)')
    ap.add_argument('--extra', action='append', default=[], help='extra compiler flag on both sides')
    ap.add_argument('--jobs', type=int, default=2)
    ap.add_argument('--tag', default='proof', help='work/objproof/TAG holds trees, objects and report')
    ap.add_argument('--keep', action='store_true', help='keep the copied trees')
    ap.add_argument('--json', action='store_true')
    ap.add_argument('-v', '--verbose', action='store_true')
    args = ap.parse_args(argv)
    accept = {v.strip().upper() for v in args.accept.split(',') if v.strip()}
    if not accept <= set(VERDICTS):
        ap.error(f'--accept takes {", ".join(VERDICTS)}')
    try:
        mapping = load_map(args.map)
    except (OSError, ValueError) as exc:
        ap.error(str(exc))

    if args.compare:
        roots = lambda p: (p,) if p else ()
        result = classify(*args.compare, roots(args.old_root), roots(args.new_root), mapping, args.infer_map)
        report = {str(args.compare[1]): {'unit': str(args.compare[1]), 'verdict': result.verdict,
                                         'relaxations': result.relaxations, 'details': result.details,
                                         **({'inferred_renames': result.renames} if result.renames else {}),
                                         **({'proposed_renames': result.proposed} if result.proposed else {})}}
        return finish(args, report, accept)

    vc6_root = os.environ.get('VC6_ROOT')
    if not vc6_root:
        ap.error('set VC6_ROOT (docs/TOOLCHAIN.md)')
    if bool(args.old_dir) != bool(args.new_dir):
        ap.error('--old-dir and --new-dir go together')
    work = ROOT / 'work/objproof' / args.tag
    copied = []
    if args.old_dir:
        old_root, new_root = args.old_dir.resolve(), args.new_dir.resolve()
        if len(str(old_root)) != len(str(new_root)):
            print('note: the tree roots differ in length; a __FILE__ outside a literal COMDAT would '
                  'shift offsets', file=sys.stderr)
    else:
        old_root, new_root = work / 'old', work / 'new'
        reset(old_root)
        reset(new_root)
        copied = [old_root, new_root]
        try:
            export_rev(args.base, old_root)
            if args.new_rev:
                export_rev(args.new_rev, new_root)
            else:
                mirror_worktree(new_root)
        except (subprocess.CalledProcessError, ValueError) as exc:
            ap.error(getattr(exc, 'stderr', b'').decode('utf-8', 'replace').strip() or str(exc))
    try:
        old, new = Tree.load('old', old_root), Tree.load('new', new_root)
        if args.units:
            units = {Path(u).as_posix(): ['named'] for u in args.units}
            absent = [u for u in units if not (old.root / u).is_file() and not (new.root / u).is_file()]
            if absent:
                ap.error('no such unit in either tree: ' + ', '.join(absent))
        else:
            roots = [r.strip() for r in args.roots.split(',') if r.strip()]
            units = affected_units(old, new, roots, changed_between(old.root, new.root))
        report = prove(old, new, list(units), vc6_root=vc6_root, objdir=work / 'obj', mapping=mapping,
                       infer=args.infer_map, extra=args.extra, jobs=args.jobs)
        for unit, why in units.items():
            report[unit]['selected'] = why
    finally:
        if not args.keep:
            for path in copied:
                shutil.rmtree(path, ignore_errors=True)
    work.mkdir(parents=True, exist_ok=True)
    (work / 'report.json').write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
    return finish(args, report, accept)


def finish(args, report: dict, accept: set[str]) -> int:
    renames: dict[str, str] = {}
    for row in report.values():
        for k, v in {**row.get('proposed_renames', {}), **row.get('inferred_renames', {})}.items():
            renames.setdefault(k, v)
    if args.write_map and renames:
        args.write_map.write_text(json.dumps(dict(sorted(renames.items())), indent=1) + '\n', encoding='utf-8')
    if args.json:
        print(json.dumps({'units': list(report.values()), 'accept': sorted(accept)}, indent=2))
    else:
        counts: dict[str, int] = {}
        for row in report.values():
            counts[row['verdict']] = counts.get(row['verdict'], 0) + 1
            print('\n'.join(render_row(row, args.verbose)))
        print(f'{len(report)} units: ' + (', '.join(f'{k} {v}' for k, v in sorted(counts.items())) or 'none'))
    return 0 if all(row['verdict'] in accept for row in report.values()) else 1


if __name__ == '__main__':
    sys.exit(main())
