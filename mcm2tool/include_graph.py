"""Include closures of C/C++ files: which units a header edit can reach.

Quoted includes resolve the way CL.EXE resolves them: the including file's
directory first, then the directories of the files that included it, then the
/I directories. A name found next to the including file is taken from there
alone; otherwise every candidate in the /I directories and in the directory of
any file already in the closure is kept. Conditional includes count too. The
closure is therefore a superset of what the compiler reads, which is the safe
side for selecting tests or units to recompile. Angle-bracket includes are
looked up in the /I directories only; the VC6 headers are not part of a tree.
"""
from __future__ import annotations

import os
import re
from pathlib import Path
from typing import Iterable

INCLUDE_RE = re.compile(r'^[ \t]*#[ \t]*include[ \t]*([<"])([^>"\r\n]+)[>"]', re.M)
SOURCE_SUFFIXES = frozenset({'.c', '.cc', '.cpp', '.cxx', '.h', '.hh', '.hpp', '.hxx', '.inl'})


def is_source(path: str | Path) -> bool:
    return Path(path).suffix.lower() in SOURCE_SUFFIXES


class IncludeGraph:
    """Memoised include resolution over one tree (absolute, normalised paths)."""

    def __init__(self, root: str | Path, include_dirs: Iterable[str | Path] = ()):
        self.root = os.path.normcase(os.path.abspath(root))
        self.include_dirs = [os.path.abspath(os.path.join(self.root, d)) for d in include_dirs]
        self._exists: dict[str, bool] = {}
        self._direct: dict[str, tuple[frozenset[str], tuple[str, ...]]] = {}

    def _file(self, path: str) -> str | None:
        path = os.path.normcase(os.path.normpath(path))
        hit = self._exists.get(path)
        if hit is None:
            hit = self._exists[path] = os.path.isfile(path)
        return path if hit else None

    def includes(self, path: str) -> list[tuple[str, str]]:
        """(delimiter, name) for every #include line in `path`."""
        try:
            with open(path, encoding='latin-1') as handle:
                text = handle.read()
        except OSError:
            return []
        return INCLUDE_RE.findall(text)

    def direct(self, path: str) -> tuple[frozenset[str], tuple[str, ...]]:
        """Files `path` includes, and the quoted names not found next to it.

        Those names may also resolve in the directory of an includer, which
        only the closure of a particular unit knows.
        """
        path = os.path.normcase(os.path.abspath(path))
        cached = self._direct.get(path)
        if cached is not None:
            return cached
        found: set[str] = set()
        pending: list[str] = []
        here = os.path.dirname(path)
        for delimiter, name in self.includes(path):
            if delimiter == '"':
                own = self._file(os.path.join(here, name))
                if own:
                    found.add(own)
                    continue
                pending.append(name)
            for directory in self.include_dirs:
                hit = self._file(os.path.join(directory, name))
                if hit:
                    found.add(hit)
        cached = self._direct[path] = (frozenset(found), tuple(pending))
        return cached

    def closure(self, unit: str | Path) -> frozenset[str]:
        """Every file `unit` can include, directly or not (the unit excluded)."""
        start = os.path.normcase(os.path.abspath(unit))
        seen = {start}
        queue = [start]
        names: set[str] = set()
        while queue:
            while queue:
                current = queue.pop()
                found, pending = self.direct(current)
                names.update(pending)
                for item in found - seen:
                    seen.add(item)
                    queue.append(item)
            directories = {os.path.dirname(item) for item in seen}
            for name in names:
                for directory in directories:
                    hit = self._file(os.path.join(directory, name))
                    if hit and hit not in seen:
                        seen.add(hit)
                        queue.append(hit)
        seen.discard(start)
        return frozenset(seen)


def tree_files(root: str | Path, subdirs: Iterable[str], suffixes=SOURCE_SUFFIXES) -> list[str]:
    """Repository-relative paths of the C/C++ files under `subdirs` of `root`."""
    root = Path(root)
    out = []
    for sub in subdirs:
        base = root / sub
        if base.is_file():
            out.append(Path(sub).as_posix())
            continue
        if not base.is_dir():
            continue
        for path in base.rglob('*'):
            if path.is_file() and path.suffix.lower() in suffixes:
                out.append(path.relative_to(root).as_posix())
    return sorted(set(out))


def reaching(graph: IncludeGraph, files: Iterable[str], changed: Iterable[str]) -> dict[str, frozenset[str]]:
    """{file: the changed files it is or includes} for every file that reaches a change.

    `files` and `changed` are relative to the graph's root.
    """
    targets = {os.path.normcase(os.path.abspath(os.path.join(graph.root, c))): c for c in changed}
    out: dict[str, frozenset[str]] = {}
    for rel in files:
        path = os.path.normcase(os.path.abspath(os.path.join(graph.root, rel)))
        hits = {targets[p] for p in (graph.closure(path) | {path}) if p in targets}
        if hits:
            out[rel] = frozenset(hits)
    return out
