#!/usr/bin/env python3
"""Move or rename source files and rewrite every reference to them.

usage:
  PYTHONPATH=. python tools/move_unit.py SRC DST [options]        # dry run
  PYTHONPATH=. python tools/move_unit.py SRC DST --apply
  PYTHONPATH=. python tools/move_unit.py --batch MOVES.json [--apply]
  PYTHONPATH=. python tools/move_unit.py SRC DST --merge [--apply] # SRC's code has joined DST

A unit ``X.cpp`` moves with its companions next to it: ``X.bindings.json`` and
``X.targets.json`` take the new stem; ``X.h`` follows the folder and keeps its
name (``--header rename`` renames it too, ``--header keep`` leaves it). ``--also
OLD NEW`` adds any other file, such as the unit's doc. ``--batch`` takes a JSON
list of ``[old, new]`` pairs (or an object) and plans them together.

The dry run (the default) lists every edit grouped by kind. Kinds rewritten:

  repo-path     a repository-relative path (calibration cases, emu cases, tests,
                fixture keys, config, docs, comments); also after ``../`` or a root
  repo-stem     the same path without its suffix, closed by a quote (tests that
                append ``'.cpp'``)
  doc-link      a Markdown link target relative to the document
  manifest      a ``targets.json`` ``source``/``bindings`` value, relative to the
                manifest's folder
  include       an ``#include`` line (C/C++ files under src/, samples/, tests/,
                and include lines inside Python strings) that resolves to a moved
                file, or that a moved file needs respelled; quoted includes resolve
                next to the includer first, then in the game build's /I folders.
                Also a Python literal such as 'sub/Old.h' relative to an
                /I folder, while the file stays under that folder
  dir-prefix    a folder whose every file moves to one new folder, named on its own
                ('src/old', f'src/old/{stem}.cpp'); batch only
  file-key      ``__FILE__:<basename>`` binding keys (and mentions of them): VC6
                names the literal by the compiled path, the tools key it by the
                lower-cased basename
  basename      the file name in prose, comments and strings
  stem          a Python string literal equal to the old stem (tests build paths
                from stems), when the folder stays the same and no C/C++
                identifier has that name (``--stem-literals all`` rewrites them all)
  path-suffix   a path tail such as ``/Old.cpp`` or ``old/Old.cpp``
                that ends exactly one tracked file's path, a moved one: respelled
                from the same folder (``sub/Old.cpp`` names the file
                from src/krusty2/, and so does its new spelling)

Anything else that may refer to a moved file is reported as unclassified and left
alone: stem literals that are also C++ names (the report names the lines that build
a unit path from a name, such as ``f'src/krusty2/{owner}.cpp'``: where a class name
reaches one, the test needs a map from the class to its unit), a basename that
several files share, lines about renaming (history), file-name and stem literals in
Python whose folder changes, path tails whose frame is unknown, loose-case spellings, ``??_C@`` binding
keys that encode a build path, and includes whose resolution would change.
``--apply`` refuses while unclassified references remain unless
``--allow-unclassified`` is given.

Refusals: a missing or untracked source, an existing destination (a case-only
rename of the same file is allowed), two moves to one destination, and a build
unit whose new basename collides (case-insensitively) with another unit's (link
order and ``__FILE__`` keys are by basename).

``--apply`` runs ``git mv`` and writes byte-exact rewrites: files are read as
Latin-1 and only the matched spans change, so line endings stay as they are.

``--merge`` is for a unit whose definitions have joined an existing sibling unit
(docs/MOVING_UNITS.md, U3): DST must exist, and SRC's ``X.bindings.json`` merges
into DST's. References to SRC's files become references to DST's, as for a
rename, but a rewrite is reported (``merge``) where the text already names DST
(the line, or the Python tuple, list, set or dict holding the literal), where
another merged file becomes DST there too, inside DST, or where a JSON key would
then exist twice: the merged unit would be listed twice (check positional uses
such as ``SOURCES[3]``) or name itself. config/units.json and
config/style_baseline.json are left to the tools that regenerate them (a note
says which). SRC's header stays. ``--apply`` refuses while SRC holds code (move the
definitions to their retail places first and leave it without code), appends
SRC's bindings that DST lacks (one key bound to two addresses is refused; SRC's
``__FILE__`` key goes when DST has one) and removes SRC's files with ``git rm``.
"""
from __future__ import annotations

import argparse
import ast
import json
import os
import posixpath
import re
import subprocess
import sys
from collections import Counter, defaultdict
from dataclasses import dataclass, field
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))

C_SUFFIXES = frozenset({'.c', '.cc', '.cpp', '.cxx', '.h', '.hh', '.hpp', '.hxx', '.inl'})
UNIT_SUFFIXES = frozenset({'.c', '.cpp'})
INCLUDE_ROOTS = ('src', 'samples', 'tests')
IDENTIFIER_ROOTS = ('src', 'samples')
BINARY_SUFFIXES = frozenset({'.png', '.jpg', '.jpeg', '.gif', '.ico', '.bmp', '.obj', '.exe', '.dll',
                             '.lib', '.pdb', '.zip', '.7z', '.gz', '.bin', '.dat', '.tga', '.wav'})
# Edits by priority: an earlier kind keeps a span that a later kind also matches.
KINDS = ('manifest', 'include', 'doc-link', 'repo-path', 'repo-stem', 'dir-prefix', 'file-key', 'basename',
         'stem', 'path-suffix')
PATH_CHARS = r'A-Za-z0-9_.\-'
LEFT = r'(?<![A-Za-z0-9_.\-])'           # may follow '/', so ../ and root prefixes are kept
LEFT_NAME = r'(?<![A-Za-z0-9_.\-/\\])'   # a bare name: not the tail of a longer path
RIGHT = r'(?![A-Za-z0-9_\-]|\.[A-Za-z0-9])'
INCLUDE_RE = re.compile(r'^([ \t]*#[ \t]*include[ \t]*)([<"])([^>"\r\n]+)([>"])', re.M)
PY_INCLUDE_RE = re.compile(r'#[ \t]*include[ \t]*(<|\\?")([^>"\\\r\n]+)(>|\\?")')
PY_HEADER_LITERAL_RE = re.compile(r'(?<![A-Za-z0-9_])([\'"])([A-Za-z0-9_.\-]+(?:/[A-Za-z0-9_.\-]+)*'
                                  r'\.(?:h|hh|hpp|hxx|inl|c|cc|cpp|cxx))\1')
DRIVE_RE = re.compile(r'^[A-Za-z]:[\\/]')
MD_LINK_RE = re.compile(r'\]\(([^)\s]+)\)|^\[[^\]\r\n]+\]:[ \t]*(\S+)', re.M)
FILE_KEY_RE = r'__FILE__:'
# a ??_C@ string key naming a build path of this repository (a __FILE__ literal keyed by
# its mangled name); data paths such as C:\temp\... are left alone
PATH_LITERAL_KEY_RE = re.compile(r'"(\?\?_C@[^"]*[A-Za-z]\?3\?2[^"]*(?:motocross|\?2src\?2|\?2samples\?2)[^"]*)"',
                                 re.I)
HISTORY_RE = re.compile(r'renam', re.I)
# a unit path built from a name: f'src/krusty2/{owner}.cpp', 'src/krusty2/' + name + '.cpp'
PATH_TEMPLATE_RE = re.compile(r'\{[A-Za-z_][^{}\'"\n]*\}\.(?:c|cpp|bindings\.json|targets\.json)(?![A-Za-z0-9_])'
                              r'|\+\s*[\'"]\.(?:c|cpp|bindings\.json|targets\.json)[\'"]')
# files a tool regenerates from the tree: a merge leaves them to it (their keys would collide)
GENERATED = {'config/units.json': 'tools/unit_manifest.py --write',
             'config/style_baseline.json': 'tools/style_lint.py --update'}
# what is not code in a source: comments and preprocessor lines (with their continuations)
NOT_CODE_RE = re.compile(r'//[^\n]*|/\*.*?\*/|^[ \t]*#(?:[^\n\\]|\\\r?\n|\\.)*', re.S | re.M)


class MoveError(Exception):
    """The plan is refused; nothing was changed."""


@dataclass
class Edit:
    path: str       # file holding the text (its location before the move)
    start: int
    end: int
    old: str
    new: str
    kind: str
    line: int = 0


@dataclass
class Finding:
    path: str
    line: int
    kind: str
    text: str
    reason: str


@dataclass
class Plan:
    root: Path
    moves: dict[str, str]                 # every moved file, old -> new
    primary: dict[str, str]               # the requested moves
    edits: list[Edit] = field(default_factory=list)
    unclassified: list[Finding] = field(default_factory=list)
    notes: list[str] = field(default_factory=list)
    pins: list[str] = field(default_factory=list)
    merged: dict[str, str] = field(default_factory=dict)   # files that merge into an existing one

    def files_edited(self) -> list[str]:
        return sorted({e.path for e in self.edits})

    def by_kind(self) -> dict[str, list[Edit]]:
        out: dict[str, list[Edit]] = defaultdict(list)
        for e in self.edits:
            out[e.kind].append(e)
        return {k: out[k] for k in KINDS if k in out}

    def new_text(self, path: str, text: str) -> str:
        """`text` (of `path`) with this plan's edits applied."""
        edits = sorted((e for e in self.edits if e.path == path), key=lambda e: e.start)
        parts, at = [], 0
        for e in edits:
            parts.append(text[at:e.start])
            parts.append(e.new)
            at = e.end
        parts.append(text[at:])
        return ''.join(parts)


# ---------------------------------------------------------------- repository

def git(root: Path, *args: str) -> str:
    result = subprocess.run(['git', *args], cwd=root, capture_output=True, text=True, encoding='utf-8')
    if result.returncode:
        raise MoveError(f'git {" ".join(args)} failed: {result.stderr.strip()}')
    return result.stdout


def repository_files(root: Path) -> list[str]:
    """Tracked files (repository-relative, POSIX). Untracked files are never scanned or
    rewritten: stage a new file first if it should follow the move."""
    return sorted({n for n in git(root, 'ls-files', '-z').split('\0') if n and (root / n).is_file()})


def read_text(root: Path, rel: str) -> str | None:
    """Latin-1 text of a file (a lossless byte mapping), or None for binary data."""
    if posixpath.splitext(rel)[1].lower() in BINARY_SUFFIXES:
        return None
    data = (root / rel).read_bytes()
    if b'\0' in data[:8192]:
        return None
    return data.decode('latin-1')


def include_dirs(root: Path) -> list[str]:
    try:
        return list(json.loads((root / 'config/game_build.json').read_text(encoding='utf-8'))['includes'])
    except (OSError, ValueError, KeyError):
        return ['src/krusty2', 'src/sdk']


def build_units(root: Path, files: list[str]) -> list[str]:
    """The game build's translation units (src/**/*.cpp minus included sources)."""
    try:
        spec = json.loads((root / 'config/game_build.json').read_text(encoding='utf-8'))
        roots = spec.get('source_roots', ['src'])
        included = {e['path'] for e in spec.get('included_sources', [])}
    except (OSError, ValueError):
        roots, included = ['src'], set()
    return [f for f in files if f.endswith('.cpp') and f.split('/', 1)[0] in roots and f not in included]


class Tree:
    """A set of repository paths with Windows-like case-insensitive lookup."""

    def __init__(self, files):
        self.files = set(files)
        self.folded: dict[str, str] = {}
        for f in sorted(self.files):
            self.folded.setdefault(f.casefold(), f)

    def lookup(self, rel: str) -> str | None:
        rel = posixpath.normpath(rel.replace('\\', '/'))
        if rel == '..' or rel.startswith('../') or rel.startswith('/'):
            return None
        return rel if rel in self.files else self.folded.get(rel.casefold())


def resolve_include(tree: Tree, includer_dir: str, spelling: str, dirs: list[str], quoted: bool):
    """('local', path) or ('I:<dir>', path) the way CL.EXE finds it, else None.

    The folders of the files that included the includer are not searched: an
    include found only there is reported as context-dependent when it names a
    moved file.
    """
    spelling = spelling.replace('\\', '/')
    if quoted:
        hit = tree.lookup(posixpath.join(includer_dir, spelling))
        if hit:
            return 'local', hit
    for d in dirs:
        hit = tree.lookup(posixpath.join(d, spelling))
        if hit:
            return 'I:' + d, hit
    return None


def relpath(target: str, start: str) -> str:
    return posixpath.relpath(target, start or '.')


def cpp_identifiers(root: Path, files: list[str]) -> set[str]:
    """Identifiers used in C/C++ code (comments, strings and preprocessor lines removed)."""
    out: set[str] = set()
    token = re.compile(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'|^[ \t]*#[^\n]*|[A-Za-z_]\w*',
                       re.S | re.M)
    for rel in files:
        if rel.split('/', 1)[0] not in IDENTIFIER_ROOTS or posixpath.splitext(rel)[1].lower() not in C_SUFFIXES:
            continue
        text = read_text(root, rel)
        if text is None:
            continue
        for m in token.finditer(text):
            word = m.group(0)
            if word[0].isalpha() or word[0] == '_':
                out.add(word)
    return out


def line_of(text: str, offset: int) -> int:
    return text.count('\n', 0, offset) + 1


def py_collection_literals(text: str) -> list[tuple[int, int, int, str, str]]:
    """The string literals that are items of a tuple, list, set or dict (keys and values)
    in Python source: (start, end, collection id, value, kind). Empty if it does not parse."""
    try:
        tree = ast.parse(text)
    except (SyntaxError, ValueError):
        return []
    starts = [0] + [m.end() for m in re.finditer('\n', text)]

    def offset(lineno: int, col: int) -> int:   # ast columns count UTF-8 bytes
        line = text[starts[lineno - 1]:starts[lineno] if lineno < len(starts) else len(text)]
        return starts[lineno - 1] + len(line.encode('utf-8')[:col].decode('utf-8', 'ignore'))

    kinds = {ast.Tuple: 'tuple', ast.List: 'list', ast.Set: 'set', ast.Dict: 'dict'}
    out = []
    for node in ast.walk(tree):
        kind = kinds.get(type(node))
        if kind is None:
            continue
        items = node.elts if kind != 'dict' else [k for k in node.keys if k is not None] + node.values
        for item in items:
            if isinstance(item, ast.Constant) and isinstance(item.value, str):
                out.append((offset(item.lineno, item.col_offset), offset(item.end_lineno, item.end_col_offset),
                            id(node), item.value, kind))
    return out


def json_key_exists(text: str, e: Edit) -> str | None:
    """The new text of the JSON key the edit falls in, when the file has that key already."""
    q1, q2 = text.rfind('"', 0, e.start), text.find('"', e.end)
    if q1 < 0 or q2 < 0 or '\n' in text[q1:q2] or not text[q2 + 1:q2 + 40].lstrip().startswith(':'):
        return None
    key = text[q1 + 1:e.start] + e.new + text[e.end:q2]
    return key if re.search('"' + re.escape(key) + r'"\s*:', text) else None


def leftover_code(text: str) -> str:
    """The code a source still holds once comments and preprocessor lines are gone, abridged."""
    rest = ' '.join(NOT_CODE_RE.sub(' ', text).split())
    return rest[:60] + ('...' if len(rest) > 60 else '')


def same_address(a, b) -> bool:
    try:
        return int(str(a), 16) == int(str(b), 16)
    except ValueError:
        return a == b


def union_bindings(target_text: str, old_text: str, unit_name: str) -> str:
    """The target's bindings with the merged unit's other keys appended in their order;
    the target's own text stays byte for byte. One key bound to two addresses is refused.
    The merged unit's __FILE__ key goes when the target has one (a unit loads one
    __FILE__ literal); otherwise it takes the target unit's name (``unit_name``)."""
    target = json.loads(target_text) if target_text.strip() else {}
    old = json.loads(old_text) if old_text.strip() else {}
    if not isinstance(target, dict) or not isinstance(old, dict):
        raise MoveError('bindings must be JSON objects')
    has_file = any(k.startswith('__FILE__:') for k in target)
    added: dict[str, object] = {}
    for key, value in old.items():
        if key.startswith('__FILE__:'):
            if has_file:
                continue
            key = '__FILE__:' + unit_name.lower()
        if key in target or key in added:
            have = target[key] if key in target else added[key]
            if not same_address(have, value):
                raise MoveError(f'{key} is bound to {have} in the target and to {value} in the merged unit')
            continue
        added[key] = value
    if not added:
        return target_text
    newline = '\r\n' if '\r\n' in target_text else '\n'
    lines = (',' + newline).join(f'  {json.dumps(k)}: {json.dumps(v)}' for k, v in added.items())
    if not target:
        return '{' + newline + lines + newline + '}' + newline
    end = target_text.rstrip().rfind('}')
    return target_text[:end].rstrip() + ',' + newline + lines + newline + target_text[end:]


def wholesale_folders(files: list[str], moves: dict[str, str]) -> dict[str, str]:
    """Folders every file of which (recursively) moves to one new folder under the same
    relative path: {old folder: new folder}. Only then is the folder prefix itself
    rewritten (dir-prefix), so paths built as '<folder>/' + name keep working."""
    candidates: dict[str, str | None] = {}
    for old, new in moves.items():
        old_dir, new_dir = posixpath.dirname(old), posixpath.dirname(new)
        if posixpath.basename(old) != posixpath.basename(new) or old_dir == new_dir or not old_dir:
            candidates[old_dir] = None
        elif candidates.setdefault(old_dir, new_dir) != new_dir:
            candidates[old_dir] = None
    out = {}
    for folder, target in candidates.items():
        if target is None:
            continue
        inside = [f for f in files if f.startswith(folder + '/')]
        if all(moves.get(f) == target + f[len(folder):] for f in inside):
            out[folder] = target
    return out


# ---------------------------------------------------------------- planning

def expand_moves(root: Path, pairs: list[tuple[str, str]], files: list[str], header: str = 'follow',
                 also: list[tuple[str, str]] = (), merge: bool = False
                 ) -> tuple[dict[str, str], dict[str, str], dict[str, str]]:
    """The requested moves plus their companions, and those of them that merge into an
    existing file (``merge``: a unit into a sibling, its bindings into the sibling's);
    raises MoveError on a refusal."""
    tracked = set(files)
    tree = Tree(files)
    primary: dict[str, str] = {}
    moves: dict[str, str] = {}
    merged: dict[str, str] = {}

    def add(old: str, new: str, why: str):
        if old in moves and moves[old] != new:
            raise MoveError(f'{old} would move twice ({moves[old]}, {new})')
        moves[old] = new

    for old, new in pairs:
        old, new = posixpath.normpath(old.replace('\\', '/')), posixpath.normpath(new.replace('\\', '/'))
        if old not in tracked:
            hit = tree.lookup(old)
            raise MoveError(f'{old} is not a tracked file' + (f' (did you mean {hit}?)' if hit else ''))
        if old == new:
            raise MoveError(f'{old}: source and destination are the same')
        if posixpath.splitext(old)[1].lower() != posixpath.splitext(new)[1].lower():
            raise MoveError(f'{old} -> {new}: the suffix must stay the same')
        if merge:
            if posixpath.splitext(old)[1].lower() not in UNIT_SUFFIXES:
                raise MoveError(f'{old}: only a unit (.cpp, .c) merges into another')
            if new not in tracked:
                hit = tree.lookup(new)
                raise MoveError(f'merge target {new} is not a tracked file'
                                + (f' (did you mean {hit}?)' if hit else ''))
            merged[old] = new
        primary[old] = new
        add(old, new, 'requested')
        old_dir, old_name = posixpath.split(old)
        new_dir, new_name = posixpath.split(new)
        old_stem, new_stem = posixpath.splitext(old_name)[0], posixpath.splitext(new_name)[0]
        if posixpath.splitext(old)[1].lower() not in UNIT_SUFFIXES:
            continue
        for suffix in ('.bindings.json', '.targets.json'):
            companion = posixpath.join(old_dir, old_stem + suffix)
            if companion in tracked:
                dest = posixpath.join(new_dir, new_stem + suffix)
                if merge and dest in tracked:
                    if suffix == '.targets.json':
                        raise MoveError(f'{companion} and {dest} both exist: merge the manifests first')
                    merged[companion] = dest
                add(companion, dest, 'companion')
        own_header = posixpath.join(old_dir, old_stem + '.h')
        if own_header in tracked and header != 'keep' and not merge:
            if header == 'rename':
                add(own_header, posixpath.join(new_dir, new_stem + '.h'), 'header')
            elif new_dir != old_dir:
                add(own_header, posixpath.join(new_dir, old_stem + '.h'), 'header')
    for old, new in also:
        old, new = posixpath.normpath(old.replace('\\', '/')), posixpath.normpath(new.replace('\\', '/'))
        if old not in tracked:
            raise MoveError(f'--also {old} is not a tracked file')
        add(old, new, 'also')

    seen: dict[str, str] = {}
    for old, new in moves.items():
        if new.split('/', 1)[0] == '..' or posixpath.isabs(new):
            raise MoveError(f'{new} is outside the repository')
        if old in merged:
            continue
        key = new.casefold()
        if key in seen:
            raise MoveError(f'{seen[key]} and {old} both move to {new}')
        seen[key] = old
        existing = tree.lookup(new)
        on_disk = (root / new).exists()
        same_file = existing == old or (on_disk and (root / old).exists() and os.path.samefile(root / old, root / new))
        if (existing or on_disk) and not same_file:
            raise MoveError(f'destination exists: {existing or new}')

    units = build_units(root, files)
    staying = {posixpath.basename(u).casefold(): u for u in units if u not in moves}
    for old, new in moves.items():
        if old in merged:
            continue
        if old in units or (new.endswith('.cpp') and new.split('/', 1)[0] == 'src'):
            clash = staying.get(posixpath.basename(new).casefold())
            if clash:
                raise MoveError(f'{new}: another build unit has the basename {posixpath.basename(clash)} '
                                f'({clash}); link order and __FILE__ keys are by basename')
    news = Counter(posixpath.basename(n).casefold() for o, n in moves.items() if o in units and o not in merged)
    for name, count in news.items():
        if count > 1:
            raise MoveError(f'two moved build units would share the basename {name}')
    return primary, moves, merged


class Planner:
    def __init__(self, root: Path, moves: dict[str, str], primary: dict[str, str], files: list[str],
                 stem_literals: str = 'auto', merged: dict[str, str] | None = None):
        self.root = root
        self.moves = moves
        self.primary = primary
        self.merged = dict(merged or {})
        self.files = files
        self.stem_policy = stem_literals
        self.old_tree = Tree(files)
        self.new_tree = Tree([moves.get(f, f) for f in files])
        self.dirs = include_dirs(root)
        self.plan = Plan(root, moves, primary, merged=self.merged)
        self.taken: dict[str, list[tuple[int, int]]] = defaultdict(list)
        self._identifiers: set[str] | None = None
        by_base: dict[str, list[str]] = defaultdict(list)
        for f in files:
            by_base[posixpath.basename(f).casefold()].append(f)
        self.by_base = by_base
        self.moved_names: dict[str, tuple[str, str]] = {}
        self.shared_names: set[str] = set()   # one old name, several moves with different new names
        for o, n in sorted(moves.items()):
            name = posixpath.basename(o)
            if name in self.moved_names and posixpath.basename(self.moved_names[name][1]) != posixpath.basename(n):
                self.shared_names.add(name)
            self.moved_names.setdefault(name, (o, n))
        self.moved_names_folded = {posixpath.basename(o).casefold(): (o, n) for o, n in sorted(moves.items())}
        self.wholesale = wholesale_folders(files, moves)
        self.top_folders = {f.split('/', 1)[0] for f in files if '/' in f}

    def folder_follows(self, old: str, new: str) -> bool:
        """True when a path built as <old folder>/<name> keeps working: the folder is the
        same, or the whole folder moves and its prefix is rewritten (dir-prefix)."""
        old_dir, new_dir = posixpath.dirname(old), posixpath.dirname(new)
        return old_dir == new_dir or self.wholesale.get(old_dir) == new_dir

    @property
    def identifiers(self) -> set[str]:
        if self._identifiers is None:
            self._identifiers = cpp_identifiers(self.root, self.files)
        return self._identifiers

    # -- bookkeeping
    def free(self, path: str, start: int, end: int) -> bool:
        return all(end <= s or start >= e for s, e in self.taken[path])

    def edit(self, path: str, text: str, start: int, end: int, new: str, kind: str) -> None:
        if not self.free(path, start, end):
            return
        self.taken[path].append((start, end))
        old = text[start:end]
        if old != new:
            self.plan.edits.append(Edit(path, start, end, old, new, kind, line_of(text, start)))

    def report(self, path: str, text: str, start: int, end: int, kind: str, reason: str) -> None:
        if not self.free(path, start, end):
            return
        self.taken[path].append((start, end))
        line = text[text.rfind('\n', 0, start) + 1:text.find('\n', end) if text.find('\n', end) >= 0 else len(text)]
        self.plan.unclassified.append(Finding(path, line_of(text, start), kind, line.strip()[:160], reason))

    # -- the scan
    def run(self) -> Plan:
        texts = {}
        for rel in self.files:
            text = read_text(self.root, rel)
            if text is not None:
                texts[rel] = text
        self.texts = texts
        for rel, text in texts.items():
            if rel in self.merged:
                continue   # merged away: its text goes
            self.scan_manifest(rel, text)
            self.scan_includes(rel, text)
            self.scan_doc_links(rel, text)
            self.scan_paths(rel, text)
            self.scan_folders(rel, text)
            self.scan_file_keys(rel, text)
            self.scan_names(rel, text)
            self.scan_stems(rel, text)
            self.scan_leftovers(rel, text)
        self.check_bindings()
        self.link_order_notes()
        if self.merged:
            self.merge_checks()
        self.plan.edits.sort(key=lambda e: (e.path, e.start))
        self.plan.unclassified.sort(key=lambda f: (f.path, f.line))
        return self.plan

    def scan_manifest(self, rel: str, text: str) -> None:
        if not rel.endswith('targets.json'):
            return
        manifest_dir = posixpath.dirname(rel)
        new_manifest_dir = posixpath.dirname(self.moves.get(rel, rel))
        for m in re.finditer(r'"(source|bindings)"\s*:\s*"([^"\\]*)"', text):
            value = m.group(2)
            target = self.old_tree.lookup(posixpath.join(manifest_dir, value))
            if target is None:
                continue
            new_target = self.moves.get(target, target)
            if new_target == target and new_manifest_dir == manifest_dir:
                continue
            self.edit(rel, text, m.start(2), m.end(2), relpath(new_target, new_manifest_dir), 'manifest')
        if rel in self.moves:
            return
        # a <Stem>.targets.json without "source" registers <Stem>.cpp next to it
        stem = posixpath.basename(rel)[:-len('.targets.json')] if rel.endswith('.targets.json') else ''
        paired = posixpath.join(manifest_dir, stem + '.cpp') if stem else None
        if paired in self.moves and '"source"' not in text:
            self.plan.notes.append(f'{rel} pairs with {paired} by name but does not move with it')

    def scan_includes(self, rel: str, text: str) -> None:
        suffix = posixpath.splitext(rel)[1].lower()
        if suffix in C_SUFFIXES and rel.split('/', 1)[0] in INCLUDE_ROOTS:
            for m in INCLUDE_RE.finditer(text):
                self.include(rel, text, m.start(3), m.end(3), m.group(3), m.group(2) == '"', embedded=False)
        elif suffix == '.py':
            for m in PY_INCLUDE_RE.finditer(text):
                self.include(rel, text, m.start(2), m.end(2), m.group(2), m.group(1) != '<', embedded=True)
            for m in PY_HEADER_LITERAL_RE.finditer(text):
                self.folder_literal(rel, text, m.start(2), m.end(2), m.group(2))

    def folder_literal(self, rel: str, text: str, start: int, end: int, spelling: str) -> None:
        """A Python literal such as 'sub/Old.h' that names a file under one of the
        /I folders: rewritten relative to the same folder, reported when it leaves it.
        A bare file name is left to the basename scan."""
        if '/' not in spelling:
            return
        old = resolve_include(self.old_tree, '', spelling, self.dirs, quoted=False)
        if old is None or old[1] not in self.moves:
            return
        base, target = old[0][2:], old[1]
        target_new = self.moves[target]
        if (target_new + '/').startswith(base + '/'):
            self.edit(rel, text, start, end, relpath(target_new, base), 'include')
        elif self.wholesale.get(posixpath.dirname(target)) == posixpath.dirname(target_new):
            self.edit(rel, text, start, end, relpath(target_new, posixpath.dirname(target_new)), 'include')
        else:
            self.report(rel, text, start, end, 'include',
                        f'a literal relative to {base}/; {target_new} leaves that folder')

    def include(self, rel: str, text: str, start: int, end: int, spelling: str, quoted: bool, embedded: bool) -> None:
        if embedded:   # a generated source in a temporary folder: only the /I folders apply
            here_old = here_new = None
        else:
            here_old = posixpath.dirname(rel)
            here_new = posixpath.dirname(self.moves.get(rel, rel))

        def find(tree, here, name):
            if here is None:
                return resolve_include(tree, '', name, self.dirs, quoted=False)
            return resolve_include(tree, here, name, self.dirs, quoted)

        old = find(self.old_tree, here_old, spelling)
        name = posixpath.basename(spelling.replace('\\', '/'))
        if old is None:
            new = find(self.new_tree, here_new, spelling)
            if new is not None and new[1] in self.moves.values():
                self.report(rel, text, start, end, 'include', f'unresolved today, would resolve to {new[1]}')
            elif name.casefold() in self.moved_names_folded and quoted and not embedded:
                self.report(rel, text, start, end, 'include',
                            'names a moved file but resolves only through an includer\'s folder')
            return
        kind, target = old
        target_new = self.moves.get(target, target)
        new = find(self.new_tree, here_new, spelling)
        if new is not None and new[1] == target_new and (new[0] == 'local' or kind != 'local'):
            return
        candidates = []
        if kind.startswith('I:') and (target_new + '/').startswith(kind[2:] + '/'):
            candidates.append(relpath(target_new, kind[2:]))
        if here_new is not None:
            candidates.append(relpath(target_new, here_new))
        for d in self.dirs:
            if (target_new + '/').startswith(d + '/') and not embedded and kind != 'local':
                candidates.append(relpath(target_new, d))
        for cand in candidates:
            got = find(self.new_tree, here_new, cand)
            if got is not None and got[1] == target_new and (got[0] == 'local' or kind != 'local'):
                self.edit(rel, text, start, end, cand, 'include')
                return
        self.report(rel, text, start, end, 'include', f'no spelling resolves to {target_new} from here')

    def scan_doc_links(self, rel: str, text: str) -> None:
        if not rel.lower().endswith('.md'):
            return
        here = posixpath.dirname(rel)
        here_new = posixpath.dirname(self.moves.get(rel, rel))
        for m in MD_LINK_RE.finditer(text):
            group = 1 if m.group(1) is not None else 2
            target = m.group(group)
            if re.match(r'^[a-z]+:', target) or target.startswith('#'):
                continue
            path, sep, anchor = target.partition('#')
            hit = self.old_tree.lookup(posixpath.join(here, path)) if path else None
            if hit is None:
                continue
            new_hit = self.moves.get(hit, hit)
            if new_hit == hit and here_new == here:
                continue
            self.edit(rel, text, m.start(group), m.end(group), relpath(new_hit, here_new) + sep + anchor, 'doc-link')

    def path_pattern(self, paths) -> re.Pattern | None:
        paths = sorted(paths, key=len, reverse=True)
        if not paths:
            return None
        return re.compile(LEFT + '(' + '|'.join(re.escape(p) for p in paths) + ')' + RIGHT)

    def scan_paths(self, rel: str, text: str) -> None:
        if not hasattr(self, '_path_re'):
            self._path_re = self.path_pattern(self.moves)
            stems = {posixpath.splitext(o)[0]: posixpath.splitext(n)[0] for o, n in self.primary.items()
                     if posixpath.splitext(o)[1].lower() in UNIT_SUFFIXES}
            self._stems = stems
            self._stem_path_re = (re.compile(LEFT + '(' + '|'.join(re.escape(s) for s in sorted(stems, key=len, reverse=True))
                                             + r')(?=[\'"])') if stems else None)
        for m in self._path_re.finditer(text):
            self.edit(rel, text, m.start(1), m.end(1), self.moves[m.group(1)], 'repo-path')
        if self._stem_path_re is not None:
            for m in self._stem_path_re.finditer(text):
                self.edit(rel, text, m.start(1), m.end(1), self._stems[m.group(1)], 'repo-stem')

    def scan_folders(self, rel: str, text: str) -> None:
        """dir-prefix: a folder that moves as a whole, named on its own ('src/old',
        f'src/old/{name}.cpp', ROOT / 'src/old' / name)."""
        if not self.wholesale:
            return
        if not hasattr(self, '_folder_re'):
            folders = sorted(self.wholesale, key=len, reverse=True)
            self._folder_re = re.compile(LEFT + '(' + '|'.join(re.escape(f) for f in folders) + r')(?![A-Za-z0-9_\-.])')
        for m in self._folder_re.finditer(text):
            self.edit(rel, text, m.start(1), m.end(1), self.wholesale[m.group(1)], 'dir-prefix')

    def scan_file_keys(self, rel: str, text: str) -> None:
        if not hasattr(self, '_key_re'):
            keys = {}
            for old, new in self.moves.items():
                o, n = posixpath.basename(old).lower(), posixpath.basename(new).lower()
                if posixpath.splitext(o)[1] in ('.c', '.cpp', '.h') and o != n:
                    keys[o] = n
            self._keys = keys
            self._key_re = (re.compile(FILE_KEY_RE + '(' + '|'.join(re.escape(k) for k in keys) + ')' + RIGHT, re.I)
                            if keys else None)
        if self._key_re is None:
            return
        for m in self._key_re.finditer(text):
            self.edit(rel, text, m.start(1), m.end(1), self._keys[m.group(1).lower()], 'file-key')

    def scan_names(self, rel: str, text: str) -> None:
        """basename: the file name on its own. A renamed file's name is rewritten; a
        file-name literal in Python whose folder changes is reported (paths are built
        from such literals), unless the whole folder moves (dir-prefix)."""
        if not hasattr(self, '_name_re'):
            names = sorted({posixpath.basename(o) for o in self.moves}, key=len, reverse=True)
            self._name_re = re.compile(LEFT_NAME + '(' + '|'.join(re.escape(n) for n in names) + ')' + RIGHT)
        is_py = rel.endswith('.py')
        for m in self._name_re.finditer(text):
            name = m.group(1)
            old, new = self.moved_names[name]
            renamed = posixpath.basename(new) != name
            literal = is_py and self.whole_literal(text, m.start(1), m.end(1))
            if not renamed:
                if literal and not self.folder_follows(old, new):
                    self.report(rel, text, m.start(1), m.end(1), 'basename',
                                'a file-name literal and the folder changes: check how the path is built')
                continue
            others = [f for f in self.by_base[name.casefold()] if f != old and f not in self.moves]
            line_start = text.rfind('\n', 0, m.start()) + 1
            line_end = text.find('\n', m.end())
            line = text[line_start:line_end if line_end >= 0 else len(text)]
            if others or name in self.shared_names:
                self.report(rel, text, m.start(1), m.end(1), 'basename',
                            f'{name} also names {", ".join(others[:3]) or "another moved file"}')
            elif HISTORY_RE.search(line):
                self.report(rel, text, m.start(1), m.end(1), 'basename', 'the line talks about renaming (history?)')
            elif literal and not self.folder_follows(old, new):
                self.report(rel, text, m.start(1), m.end(1), 'basename',
                            'a file-name literal and the folder changes: check how the path is built')
            else:
                self.edit(rel, text, m.start(1), m.end(1), posixpath.basename(new), 'basename')

    @staticmethod
    def whole_literal(text: str, start: int, end: int) -> bool:
        return (start > 0 and end < len(text) and text[start - 1] in '\'"' and text[end] == text[start - 1])

    def scan_stems(self, rel: str, text: str) -> None:
        """stem: a Python literal equal to a moved unit's stem (tests build paths from
        stems). Rewritten when its folder follows and, under the default policy, when no
        C/C++ identifier has that name; otherwise reported."""
        if not rel.endswith('.py'):
            return
        if not hasattr(self, '_stem_re'):
            stems = {}
            for old, new in self.primary.items():
                if posixpath.splitext(old)[1].lower() not in UNIT_SUFFIXES:
                    continue
                o = posixpath.splitext(posixpath.basename(old))[0]
                n = posixpath.splitext(posixpath.basename(new))[0]
                if o != n or not self.folder_follows(old, new):
                    stems[o] = (n, self.folder_follows(old, new))
            self._stem_map = stems
            self._stem_re = (re.compile(r'(?<![A-Za-z0-9_\'"])([\'"])(' + '|'.join(re.escape(s) for s in stems) + r')\1')
                             if stems else None)
        if self._stem_re is None:
            return
        for m in self._stem_re.finditer(text):
            stem = m.group(2)
            new, follows = self._stem_map[stem]
            if not follows:
                self.report(rel, text, m.start(2), m.end(2), 'stem',
                            'stem literal and the folder changes: check how the path is built'
                            + self.template_hint(text))
            elif self.stem_policy == 'none':
                self.report(rel, text, m.start(2), m.end(2), 'stem', 'stem literal (--stem-literals none)')
            elif self.stem_policy == 'auto' and stem in self.identifiers:
                self.report(rel, text, m.start(2), m.end(2), 'stem',
                            f'stem literal, but {stem} is also a C/C++ name: a file stem or a class?'
                            + self.template_hint(text))
            else:
                self.edit(rel, text, m.start(2), m.end(2), new, 'stem')

    @staticmethod
    def template_hint(text: str) -> str:
        """The lines that build a unit path from a name (``f'src/krusty2/{owner}.cpp'``,
        ``'src/krusty2/' + name + '.cpp'``). A literal that is a class name too may reach
        one: then the test needs a map from the class to its unit, not a new literal."""
        lines = sorted({line_of(text, m.start()) for m in PATH_TEMPLATE_RE.finditer(text)})
        if not lines:
            return ''
        shown = ', '.join(map(str, lines[:4])) + (', ...' if len(lines) > 4 else '')
        many = len(lines) > 1
        return (f'; line{"s" if many else ""} {shown} build{"" if many else "s"} a unit path from a name: '
                'where a class name reaches it, map the class to its unit')

    def scan_leftovers(self, rel: str, text: str) -> None:
        """path-suffix for a unique tail of a moved path; otherwise report path tails and
        loose-case spellings of a moved name. Absolute Windows paths (retail's
        D:\\aardvark\\...) are never this repository's files."""
        if not hasattr(self, '_tail_re'):
            names = '|'.join(re.escape(n) for n in sorted({posixpath.basename(o) for o in self.moves},
                                                          key=len, reverse=True))
            self._tail_re = re.compile(r'[/\\](' + names + ')' + RIGHT, re.I)
            self._loose_re = re.compile(LEFT_NAME + '(' + names + ')' + RIGHT, re.I)
            self._new_names = {posixpath.basename(n) for n in self.moves.values()}
        for m in self._tail_re.finditer(text):
            name = m.group(1)
            if name not in self.moved_names and name in self._new_names:
                continue
            start = m.start()
            while start > 0 and (text[start - 1].isalnum() or text[start - 1] in '_.-/\\:'):
                start -= 1
            token = text[start:m.end(1)]
            if DRIVE_RE.match(token) or not self.free(rel, start, m.end(1)):
                continue
            if name not in self.moved_names:   # Windows finds it, but no rule rewrites it
                if any(h in self.moves for h in self.tail_hits(token, fold=True)):
                    old, _ = self.moved_names_folded[name.casefold()]
                    self.report(rel, text, start, m.end(1), 'loose-case',
                                f'a path ending in {name}, which differs from {posixpath.basename(old)} only in case')
                continue
            hits = self.tail_hits(token)
            if hits and not any(h in self.moves for h in hits):
                continue   # the tail of other files' paths (another folder's targets.json)
            renamed = any(posixpath.basename(o) == name and posixpath.basename(n) != name
                          for o, n in self.moves.items())
            bare = '/' not in token.replace('\\', '/').lstrip('/')
            if not renamed and (bare or not hits):
                continue   # a name that stays, or a path that ends in no tracked file: nothing to respell
            if not hits and token.replace('\\', '/').lstrip('/').split('/')[0] in self.top_folders:
                continue   # a whole repository path of a file that does not exist (a plan, a fake)
            new = self.suffix_rewrite(token)
            if new is None:
                self.report(rel, text, start, m.end(1), 'path-tail',
                            'a path ending in a moved file name; not a unique tail of a moved path, '
                            'or its folder changes too')
            else:
                self.edit(rel, text, start, m.end(1), new, 'path-suffix')
        for m in self._loose_re.finditer(text):
            name = m.group(1)
            if name in self.moved_names or name in self._new_names:
                continue
            if text[max(0, m.start() - len(FILE_KEY_RE)):m.start()] == FILE_KEY_RE:
                continue
            old, new = self.moved_names_folded[name.casefold()]
            if posixpath.basename(old) == posixpath.basename(new):
                continue   # the name stays: a bare spelling of it (retail's, say) is not a path
            if self.free(rel, m.start(1), m.end(1)):
                self.report(rel, text, m.start(1), m.end(1), 'loose-case',
                            f'{name} differs from {posixpath.basename(old)} only in case')

    def tail_hits(self, token: str, fold: bool = False) -> list[str]:
        """Tracked files whose path is `token` or ends with it at a folder boundary
        (`fold`: compared case-insensitively, as Windows opens files)."""
        tail = token.replace('\\', '/').lstrip('/')
        key = (lambda s: s.casefold()) if fold else (lambda s: s)
        return [f for f in self.by_base[posixpath.basename(tail).casefold()]
                if key(f) == key(tail) or key(f).endswith('/' + key(tail))]

    def suffix_rewrite(self, token: str) -> str | None:
        """The new spelling of a path tail (``/X.cpp``, ``reconstructed/X.cpp``) that ends
        exactly one tracked file's path, a moved one, at a folder boundary; else None.
        The tail keeps its frame: ``sub/Old.cpp`` names
        src/krusty2/sub/Old.cpp from src/krusty2/, so it becomes the new path
        from src/krusty2/ too, and None when the new path leaves that folder. A bare
        ``/name`` only needs the new name."""
        if '\\' in token:
            return None
        tail = token.lstrip('/')
        hits = self.tail_hits(token)
        if len(hits) != 1 or hits[0] not in self.moves:
            return None
        old, new = hits[0], self.moves[hits[0]]
        prefix = token[:len(token) - len(tail)]
        if '/' not in tail:
            return prefix + posixpath.basename(new)
        frame = old[:len(old) - len(tail)]
        return prefix + new[len(frame):] if new.startswith(frame) else None

    def merge_checks(self) -> None:
        """A rewrite into a merge target is reported instead where the text already names
        the target (its line, or the Python tuple, list, set or dict holding the literal),
        where another merged file becomes the same target there, inside the target
        itself, or where a JSON key would then exist twice: the merged unit would be
        listed twice, or name itself. The files a tool regenerates are left to it."""
        by_name: dict[str, str] = {}
        for old in self.merged:
            base = posixpath.basename(old)
            by_name[base] = old
            by_name.setdefault(base.lower(), old)          # __FILE__ keys are lower case
            if posixpath.splitext(old)[1].lower() in UNIT_SUFFIXES:
                by_name[posixpath.splitext(base)[0]] = old   # stem literals

        def source_of(e: Edit) -> str | None:
            tail = e.old.split('#', 1)[0].replace('\\', '/').rstrip('/').rsplit('/', 1)[-1]
            return by_name.get(tail) or (by_name.get(tail.lower()) if e.kind == 'file-key' else None)

        def names_re(target: str) -> re.Pattern:
            base = posixpath.basename(target)
            alternatives = [LEFT + re.escape(base) + RIGHT, re.escape(FILE_KEY_RE + base.lower()) + RIGHT]
            if posixpath.splitext(base)[1].lower() in UNIT_SUFFIXES:
                alternatives.append(r'(?P<q>[\'"])' + re.escape(posixpath.splitext(base)[0]) + r'(?P=q)')
            return re.compile('|'.join(alternatives))

        mine = [(e, self.merged[s]) for e in self.plan.edits for s in [source_of(e)] if s in self.merged]
        named = {t: names_re(t) for t in set(self.merged.values())}
        owner: dict[str, str] = {}   # each merged file -> the unit it joins
        for o, t in self.merged.items():
            if posixpath.splitext(o)[1].lower() in UNIT_SUFFIXES:
                owner[o] = owner[posixpath.splitext(o)[0] + '.bindings.json'] = t
        flagged: dict[int, str] = {}
        by_line: dict[tuple[str, int, str], set[str]] = defaultdict(set)
        for e, target in mine:
            by_line[(e.path, e.line, target)].add(source_of(e))
        collections = {}
        dropped: set[int] = set()
        for e, target in mine:
            old = source_of(e)
            base_old, base_target = posixpath.basename(old), posixpath.basename(target)
            text = self.texts[e.path]
            start = text.rfind('\n', 0, e.start) + 1
            end = text.find('\n', e.start)
            line = text[start:end if end >= 0 else len(text)]
            if e.path in GENERATED:
                dropped.add(id(e))
                note = f'{e.path} is generated: run {GENERATED[e.path]} after the merge'
                if note not in self.plan.notes:
                    self.plan.notes.append(note)
            elif e.path in (target, owner.get(old, target)):
                flagged[id(e)] = f'names {base_old} inside {posixpath.basename(e.path)}, which it merges into: reword'
            elif e.path.endswith('.json') and json_key_exists(text, e):
                flagged[id(e)] = f'the key {json_key_exists(text, e)} exists already: merge the two entries'
            elif named[target].search(line):
                flagged[id(e)] = f'the line names {base_target} already: the merged unit would appear twice'
            elif len(by_line[(e.path, e.line, target)]) > 1:
                others = sorted(posixpath.basename(s) for s in by_line[(e.path, e.line, target)] if s != old)
                flagged[id(e)] = f'{base_old} and {", ".join(others)} both become {base_target} on this line'
            elif e.path.endswith('.py'):
                if e.path not in collections:
                    collections[e.path] = py_collection_literals(text)
                found = collections[e.path]
                holder = next((c for c in found if c[0] <= e.start and e.end <= c[1]), None)
                if holder is None:
                    continue
                siblings = [c for c in found if c[2] == holder[2] and c is not holder]
                if any(named[target].search(repr(c[3])) for c in siblings):
                    flagged[id(e)] = (f'the {holder[4]} holding it names {base_target} already: the merged '
                                      'unit would be listed twice (check positional uses)')
                else:
                    twins = {source_of(x) for x, t in mine if t == target and x.path == e.path
                             and any(c[0] <= x.start and x.end <= c[1] for c in siblings)}
                    twins.discard(old)
                    if twins:
                        flagged[id(e)] = (f'{base_old} and {", ".join(sorted(posixpath.basename(s) for s in twins))} '
                                          f'both become {base_target} in this {holder[4]}')
        if not flagged and not dropped:
            return
        keep = []
        for e in self.plan.edits:
            reason = flagged.get(id(e))
            if reason is None:
                if id(e) not in dropped:
                    keep.append(e)
                continue
            text = self.texts[e.path]
            start = text.rfind('\n', 0, e.start) + 1
            end = text.find('\n', e.start)
            line = text[start:end if end >= 0 else len(text)]
            self.plan.unclassified.append(Finding(e.path, e.line, 'merge', line.strip()[:160], reason))
        self.plan.edits = keep

    def check_bindings(self) -> None:
        for old in self.moves:
            if not old.endswith('.bindings.json'):
                continue
            text = self.texts.get(old, '')
            for m in PATH_LITERAL_KEY_RE.finditer(text):
                self.report(old, text, m.start(1), m.end(1), 'path-literal',
                            'a ??_C@ key whose literal starts with a build path; its name changes with the path')

    def link_order_notes(self) -> None:
        units = build_units(self.root, self.files)
        before = sorted(units, key=lambda p: (posixpath.basename(p).casefold(), p.casefold()))
        after = sorted((self.moves.get(u, u) for u in units if u not in self.merged),
                       key=lambda p: (posixpath.basename(p).casefold(), p.casefold()))
        back = {v: k for k, v in self.moves.items() if k not in self.merged}
        for old, new in self.primary.items():
            if old not in units:
                continue
            if old in self.merged:
                self.plan.notes.append(f'link order: {posixpath.basename(old)} goes; its code links in '
                                       f'{posixpath.basename(new)}')
                continue
            i, j = before.index(old), after.index(new)
            prev_b = before[i - 1] if i else None
            prev_a = back.get(after[j - 1], after[j - 1]) if j else None
            if prev_b == prev_a:
                self.plan.notes.append(f'link order unchanged for {posixpath.basename(new)} '
                                       f'(after {posixpath.basename(prev_b) if prev_b else "nothing"})')
            else:
                self.plan.notes.append(f'link order changes: {posixpath.basename(new)} now links after '
                                       f'{posixpath.basename(after[j - 1]) if j else "nothing"} '
                                       f'(was after {posixpath.basename(prev_b) if prev_b else "nothing"})')


def fixture_pins(root: Path, plan: Plan) -> list[str]:
    """Object-hash pins (tests/fixtures/*.json with a sha256) that the plan edits, or that
    a test edited by the plan (directly or through an edited helper module) reads."""
    from tools.tests_for import Texts
    texts = Texts(root)
    edited = set(plan.files_edited()) | set(plan.moves)
    tests = {t.path for t in texts.tests if t.path in edited}
    for helper in texts.helpers:
        if helper.path in edited:
            tests.update(texts.importers(helper.path))
    pins = []
    for fixture in texts.fixtures:
        if not fixture.path.endswith('.json') or '"sha256"' not in fixture.text:
            continue
        users = sorted(t for t in texts.fixture_users(fixture.path) if t in tests)
        if users or fixture.path in edited:
            pins.append(f'{fixture.path} ({", ".join(users) if users else "edited"})')
    return pins


def plan_moves(root: Path, pairs, header: str = 'follow', also=(), stem_literals: str = 'auto',
               pins: bool = True, merge: bool = False) -> Plan:
    root = Path(root)
    files = repository_files(root)
    primary, moves, merged = expand_moves(root, list(pairs), files, header, list(also), merge)
    plan = Planner(root, moves, primary, files, stem_literals, merged).run()
    if pins:
        plan.pins = fixture_pins(root, plan)
    return plan


# ---------------------------------------------------------------- output and apply

def summary(plan: Plan, every: bool = False) -> str:
    kinds = plan.by_kind()
    head = (f'{len(plan.moves)} file(s) move or merge ({len(plan.merged)} into existing files)' if plan.merged
            else f'{len(plan.moves)} file(s) move')
    lines = [f'move_unit: {head}, {len(plan.edits)} edit(s) in '
             f'{len(plan.files_edited())} file(s), {len(plan.unclassified)} unclassified']
    lines.append('moves:')
    for old, new in sorted(plan.moves.items()):
        lines.append(f'  {old} -> {new}' + ('  (merge)' if old in plan.merged
                                            else '' if old in plan.primary else '  (companion)'))
    lines.append('edits by kind:')
    for kind, edits in kinds.items():
        per_file = Counter(e.path for e in edits)
        lines.append(f'  {kind}: {len(edits)} in {len(per_file)} file(s)')
        shown = 0
        for path in sorted(per_file):
            mine = [e for e in edits if e.path == path]
            changes = Counter((e.old, e.new) for e in mine)
            for (old, new), n in sorted(changes.items()):
                lines.append(f'    {path}:{min(e.line for e in mine if (e.old, e.new) == (old, new))}  '
                             f'{old} -> {new}' + (f'  (x{n})' if n > 1 else ''))
                shown += 1
            if not every and shown >= 40:
                rest = len(per_file) - sorted(per_file).index(path) - 1
                if rest:
                    lines.append(f'    ... {rest} more file(s); --list shows all')
                break
    if plan.unclassified:
        lines.append('unclassified (not rewritten):')
        for f in plan.unclassified:
            lines.append(f'  {f.path}:{f.line}  [{f.kind}] {f.reason}')
            lines.append(f'      {f.text}')
    if plan.notes:
        lines.append('notes:')
        lines += [f'  {n}' for n in plan.notes]
    if plan.pins:
        lines.append('object-hash pins to re-verify after the move (repin only a __FILE__-name change):')
        lines += [f'  {p}' for p in plan.pins]
    news = ' '.join(sorted(set(plan.moves.values())))
    lines.append('after --apply: PYTHONPATH=. python tools/tests_for.py ' + news + ' --why')
    return '\n'.join(lines)


def as_json(plan: Plan) -> dict:
    return {
        'moves': plan.moves, 'primary': plan.primary,
        'edits': [e.__dict__ for e in plan.edits],
        'edit_counts': {k: len(v) for k, v in plan.by_kind().items()},
        'unclassified': [f.__dict__ for f in plan.unclassified],
        'notes': plan.notes, 'pins': plan.pins, 'merged': plan.merged,
    }


def apply_plan(plan: Plan) -> list[str]:
    """git mv every move, then write the rewritten texts; a merge appends the merged
    unit's bindings to the target's and removes its files. Every refusal comes before
    the first change. Returns the paths written."""
    root = plan.root
    for old, new in sorted(plan.merged.items()):
        if posixpath.splitext(old)[1].lower() in UNIT_SUFFIXES:
            left = leftover_code((root / old).read_bytes().decode('latin-1'))
            if left:
                raise MoveError(f'{old} still holds code ({left}): move its definitions to their places '
                                f'in {new} first')
    contents = {}
    for path in plan.files_edited():
        if path not in plan.merged:
            contents[path] = plan.new_text(path, (root / path).read_bytes().decode('latin-1'))
    for old, new in sorted(plan.merged.items()):
        if old.endswith('.bindings.json'):
            unit = next((t for o, t in plan.merged.items() if posixpath.splitext(o)[1].lower() in UNIT_SUFFIXES
                         and posixpath.splitext(o)[0] + '.bindings.json' == old), new)
            base = contents.get(new)
            if base is None:
                base = (root / new).read_bytes().decode('latin-1')
            contents[new] = union_bindings(base, (root / old).read_bytes().decode('latin-1'),
                                           posixpath.basename(unit))
    for old, new in sorted(plan.moves.items()):
        if old in plan.merged:
            continue
        (root / new).parent.mkdir(parents=True, exist_ok=True)
        git(root, 'mv', '--', old, new)
    written = []
    for path, text in contents.items():
        data = text.encode('latin-1')
        target = root / plan.moves.get(path, path)
        if target.is_file() and target.read_bytes() == data:
            continue   # a bindings union that added nothing
        target.write_bytes(data)
        if target.read_bytes() != data:
            raise MoveError(f'{target}: write did not round-trip')
        written.append(plan.moves.get(path, path))
    for old in sorted(plan.merged):
        git(root, 'rm', '-q', '-f', '--', old)
    return written


def load_batch(path: Path) -> list[tuple[str, str]]:
    data = json.loads(Path(path).read_text(encoding='utf-8'))
    if isinstance(data, dict):
        data = list(data.items())
    if not all(isinstance(p, (list, tuple)) and len(p) == 2 and all(isinstance(x, str) for x in p) for p in data):
        raise MoveError(f'{path}: want a list of [old, new] pairs or an object of old: new')
    return [tuple(p) for p in data]


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0],
                                 formatter_class=argparse.RawDescriptionHelpFormatter, epilog=__doc__)
    ap.add_argument('src', nargs='?', help='repository-relative source path')
    ap.add_argument('dst', nargs='?', help='repository-relative destination path')
    ap.add_argument('--batch', type=Path, help='JSON list of [old, new] pairs, planned together')
    ap.add_argument('--header', choices=('follow', 'rename', 'keep'), default='follow',
                    help='the unit\'s same-stem header: follow the folder (default), take the new stem, or stay')
    ap.add_argument('--merge', action='store_true',
                    help='SRC\'s definitions have joined DST, an existing unit: rewrite references to it, '
                         'union the bindings and remove its files (--apply)')
    ap.add_argument('--also', nargs=2, action='append', default=[], metavar=('OLD', 'NEW'),
                    help='move another file with it (a doc, a fixture), rewriting its references too')
    ap.add_argument('--stem-literals', choices=('auto', 'all', 'none'), default='auto',
                    help='Python literals equal to the old stem: auto rewrites those that are no C/C++ name')
    ap.add_argument('--apply', action='store_true', help='git mv and rewrite (default: dry run)')
    ap.add_argument('--allow-unclassified', action='store_true',
                    help='apply even though some references are reported as unclassified')
    ap.add_argument('--list', action='store_true', help='list every edit in the dry run')
    ap.add_argument('--json', action='store_true', help='print the plan as JSON')
    ap.add_argument('--root', type=Path, default=ROOT, help=argparse.SUPPRESS)
    args = ap.parse_args(argv)
    if args.batch and (args.src or args.dst):
        ap.error('give SRC DST or --batch, not both')
    if not args.batch and not (args.src and args.dst):
        ap.error('give SRC and DST, or --batch')
    try:
        pairs = load_batch(args.batch) if args.batch else [(args.src, args.dst)]
        plan = plan_moves(args.root, pairs, args.header, [tuple(a) for a in args.also], args.stem_literals,
                          merge=args.merge)
    except MoveError as exc:
        print(f'move_unit: refused: {exc}', file=sys.stderr)
        return 2
    if args.json:
        print(json.dumps(as_json(plan), indent=2))
    else:
        print(summary(plan, args.list))
    if not args.apply:
        return 0
    if plan.unclassified and not args.allow_unclassified:
        print(f'move_unit: not applied: {len(plan.unclassified)} unclassified reference(s); '
              'fix them first or pass --allow-unclassified', file=sys.stderr)
        return 1
    try:
        written = apply_plan(plan)
    except MoveError as exc:
        print(f'move_unit: apply failed: {exc}', file=sys.stderr)
        return 2
    if plan.merged:
        print(f'move_unit: applied {len(plan.moves) - len(plan.merged)} move(s) and {len(plan.merged)} '
              f'merge(s), rewrote {len(written)} file(s)')
    else:
        print(f'move_unit: applied {len(plan.moves)} move(s), rewrote {len(written)} file(s)')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
