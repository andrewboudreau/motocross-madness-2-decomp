#!/usr/bin/env python3
"""List the test modules a change can affect, pins included.

usage:
  PYTHONPATH=. python tools/tests_for.py [PATH ...]     # default: git diff --name-only HEAD + untracked
  PYTHONPATH=. python tools/tests_for.py --regex REGEX
  options: --why (the chain that selects each test), --json, --oneline

A test module (tests/test_*.py) is selected when its text names an affected
file: a changed file, or a C/C++ file under src/, samples/ or tests/fixtures/
whose include closure (mcm2tool/include_graph.py, with the game build's /I
directories) reaches a changed file. A file is named by its file name, in any
directory and any letter case. A text that joins a suffix to a name
(`'src/x/' + name + '.cpp'`, `f'src/x/{name}.cpp'`) also names each quoted
identifier in it with that suffix: tests that build unit paths from a table of
stems name the units that way. A plain grep misses some indirections, which are
followed too:

- tests/pins.json: a pin whose covered sources are affected selects the tests
  its entry lists, and a change to tests/pins.json itself selects the tests of
  the keys it changes against HEAD (every key without git);
- tests/fixtures: a fixture that names an affected file (a partials list, a
  case table) or a fixture source that includes a change selects every test
  that names the fixture (also through a `fixtures/prefix_{...}` template);
- helper modules in tests/ (gameui_unit.py, ...) select the tests that import
  them, and tools/emu_cases/*.py select tests/test_emu_diff.py (`--why` names
  the cases, which tools/emu_diff.py can run one by one).

A test that imports a selected test module (test_eco_quadtree_connections and
others are imported for their compile helpers) is selected too. A changed
Python module selects the tests that import it (as tools.x, from tools import
x, or bare x), directly or through other modules of tests/, tools/ and
mcm2tool/. With --regex the pattern is searched in the same texts instead of
the affected file names: a grep over the tests, plus the indirections (each
tests/pins.json entry is searched with its key).
"""
from __future__ import annotations

import argparse
import json
import re
import subprocess
import sys
from functools import cached_property
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))

from mcm2tool.include_graph import IncludeGraph, is_source, reaching, tree_files  # noqa: E402

SOURCE_ROOTS = ('src', 'samples', 'tests/fixtures')
DEFAULT_INCLUDES = ('src/krusty2', 'src/sdk')
EMU_TEST = 'tests/test_emu_diff.py'
REGISTRY = 'tests/pins.json'
# A run of file-name characters; a path's components are separate runs.
NAME_RUN = re.compile(r'[A-Za-z0-9_$.\-]+')
# A suffix joined to a name: 'src/x/' + name + '.cpp', f'src/x/{name}.cpp', '%s.cpp' % name,
# (ROOT / 'src/x' / name).with_suffix('.cpp').
SUFFIX_JOIN = re.compile(r'''(?:\+\s*['"]|\}|%s|with_suffix\(\s*['"])(\.[A-Za-z]\w*(?:\.\w+)*)['"]''')
QUOTED_NAME = re.compile(r'''(['"])([A-Za-z_][\w$\-]*)\1''')
TEMPLATE = re.compile(r'fixtures/([\w.-]*)\{')
FROM_IMPORT = re.compile(r'^[ \t]*from[ \t]+([\w.]+)[ \t]+import[ \t]+(\([^)]*\)|[^\n#;]+)', re.M)
PLAIN_IMPORT = re.compile(r'^[ \t]*import[ \t]+([^\n#;]+)', re.M)


def git_changes(root: Path = ROOT) -> list[str]:
    """Paths `git diff --name-only HEAD` lists, plus untracked files."""
    def run(*args):
        return subprocess.run(['git', *args], cwd=root, check=True, capture_output=True,
                              text=True, encoding='utf-8').stdout.split('\n')
    names = run('diff', '--name-only', '--no-renames', 'HEAD') + run('ls-files', '--others', '--exclude-standard')
    return sorted({n for n in names if n})


def registry_pins(root: Path, text: str | None = None) -> dict:
    """The pins of tests/pins.json at `root`, or of the registry `text`; {} without one."""
    try:
        if text is None:
            text = (root / REGISTRY).read_text(encoding='utf-8')
        pins = json.loads(text).get('pins', {})
    except (OSError, ValueError, AttributeError):
        return {}
    return pins if isinstance(pins, dict) else {}


def changed_pins(root: Path, before: str | None = None) -> dict[str, list[str]]:
    """{key: its tests in either version} for the keys whose tests/pins.json entry differs from
    `before` (default: the registry at HEAD; every key when git cannot show it)."""
    if before is None:
        try:
            before = subprocess.run(['git', 'show', f'HEAD:{REGISTRY}'], cwd=root, check=True,
                                    capture_output=True).stdout.decode('utf-8')
        except (OSError, subprocess.CalledProcessError):
            before = ''
    now, then = registry_pins(root), registry_pins(root, before)
    out = {}
    for key in sorted(set(now) | set(then)):
        if now.get(key) != then.get(key):
            tests = [t for entry in (now.get(key), then.get(key)) if isinstance(entry, dict)
                     for t in entry.get('tests', [])]
            out[key] = sorted(set(tests))
    return out


def include_dirs(root: Path) -> list[str]:
    try:
        return json.loads((root / 'config/game_build.json').read_text(encoding='utf-8'))['includes']
    except (OSError, ValueError, KeyError):
        return list(DEFAULT_INCLUDES)


def module_names(path: str) -> set[str]:
    """Names Python code may import the module at `path` by: dotted from the root, or bare
    (tests put tests/ and sometimes tools/ on sys.path)."""
    p = Path(path)
    if p.suffix != '.py':
        return set()
    return {'.'.join(p.with_suffix('').parts), p.stem}


class Text:
    def __init__(self, path: Path, root: Path):
        self.path = path.relative_to(root).as_posix()
        self.text = path.read_bytes().decode('utf-8', 'replace')

    @cached_property
    def names(self) -> set[str]:
        """Lower-cased runs of file-name characters (path components, trailing dots dropped).

        A text that joins a suffix to a name (`'src/x/' + name + '.cpp'`) names each of its
        quoted identifiers with each such suffix as well, so a table of unit stems counts.
        """
        names = {run.rstrip('.').lower() for run in NAME_RUN.findall(self.text)}
        suffixes = {suffix.lower() for suffix in SUFFIX_JOIN.findall(self.text)}
        if suffixes:
            stems = {m.group(2).lower() for m in QUOTED_NAME.finditer(self.text)}
            names |= {stem + suffix for stem in stems for suffix in suffixes}
        return names

    @cached_property
    def imports(self) -> set[str]:
        """Imported modules: `import a.b, c as d` gives a.b and c; `from e import (f, g)`
        gives e, e.f and e.g (f may be a module)."""
        out = set()
        for m in PLAIN_IMPORT.finditer(self.text):
            out.update(part.split()[0] for part in m.group(1).split(',') if part.split())
        for m in FROM_IMPORT.finditer(self.text):
            base = m.group(1)
            if base.startswith('.'):        # relative to this module's package
                rest = base.lstrip('.')
                package = Path(self.path).parent.parts
                package = package[:len(package) - (len(base) - len(rest) - 1)]
                base = '.'.join((*package, rest) if rest else package)
            out.add(base)
            for part in m.group(2).strip('()').split(','):
                words = part.split()
                if words and words[0] not in ('*', '\\'):
                    out.add(f'{base}.{words[0]}')
        return out


class Texts:
    """The texts that can select a test, read once."""

    def __init__(self, root: Path):
        tests = root / 'tests'
        self.tests = [Text(p, root) for p in sorted(tests.glob('test_*.py'))]
        self.paths = {t.path for t in self.tests}
        self.helpers = [Text(p, root) for p in sorted(tests.glob('*.py'))
                        if not p.name.startswith('test_') and p.name != 'conftest.py']
        self.fixtures = [Text(p, root) for p in sorted((tests / 'fixtures').rglob('*')) if p.is_file()]
        self.emu_cases = [Text(p, root) for p in sorted((root / 'tools/emu_cases').glob('*.py'))]
        self.templates = {t.path: [p for p in TEMPLATE.findall(t.text) if p] for t in self.tests}
        self._root = root

    @cached_property
    def modules(self) -> list[Text]:
        """Python modules of tools/ and mcm2tool/: followed for imports only, never for names."""
        return [Text(p, self._root) for base in ('tools', 'mcm2tool')
                for p in sorted((self._root / base).rglob('*.py'))
                if 'emu_cases' not in p.parts and '__pycache__' not in p.parts]

    def fixture_users(self, fixture: str) -> list[str]:
        """Tests that name a fixture file, directly or through a `fixtures/prefix_{...}` template."""
        name = Path(fixture).name.lower()
        return [t.path for t in self.tests
                if name in t.names or any(name.startswith(p.lower()) for p in self.templates[t.path])]

    def importers(self, module: str) -> list[str]:
        """Tests that import a Python module, directly or through other modules.

        A module of tests/ is only imported by tests and helpers (tests/ is on
        their sys.path); any other module can reach a test through tools/ and
        mcm2tool/ modules as well.
        """
        names = set(module_names(module))
        via = self.helpers if Path(module).parent == Path('tests') else self.helpers + self.modules
        frontier = list(names)
        while frontier:
            name = frontier.pop()
            for other in via:
                if name in other.imports and not module_names(other.path) <= names:
                    names |= module_names(other.path)
                    frontier.extend(module_names(other.path))
        return [t.path for t in self.tests if t.path != module and names & t.imports]


def select(texts: Texts, matcher, describe) -> dict[str, list[str]]:
    """{test: [reasons]}; matcher(Text) -> what it matched (falsy if nothing), describe(match) -> phrase."""
    reasons: dict[str, list[str]] = {}

    def add(test, why):
        bucket = reasons.setdefault(test, [])
        if why not in bucket:
            bucket.append(why)

    for t in texts.tests:
        hit = matcher(t)
        if hit:
            add(t.path, 'names ' + describe(hit))
    for t in texts.fixtures:
        hit = matcher(t)
        if hit:
            for test in texts.fixture_users(t.path):
                add(test, f'fixture {t.path} names {describe(hit)}')
    for t in texts.helpers:
        hit = matcher(t)
        if hit:
            for test in texts.importers(t.path):
                add(test, f'imports {t.path}, which names {describe(hit)}')
    cases = sorted(Path(t.path).stem for t in texts.emu_cases if matcher(t))
    if cases and any(t.path == EMU_TEST for t in texts.tests):
        add(EMU_TEST, 'emu cases ' + ', '.join(cases))
    return with_importers(texts, reasons)


def with_importers(texts: Texts, reasons: dict[str, list[str]]) -> dict[str, list[str]]:
    """Add the tests that import a selected test module, transitively."""
    queue = sorted(reasons)
    while queue:
        selected = queue.pop()
        for test in texts.importers(selected):
            if test not in reasons:
                reasons[test] = [f'imports {selected}']
                queue.append(test)
    return reasons


def affected_files(changed: list[str], root: Path = ROOT) -> dict[str, frozenset[str]]:
    """{file: the changed files it is or includes} for the changed files and their includers.

    A unit's bindings sidecar (X.bindings.json) stands for the unit too: tests
    derive its path from the source's.
    """
    via: dict[str, frozenset[str]] = {c: frozenset([c]) for c in changed}
    for c in changed:
        if c.endswith('.bindings.json'):
            unit = c[:-len('.bindings.json')] + '.cpp'
            if (root / unit).is_file():
                via[unit] = via.get(unit, frozenset()) | {c}
    sources = [c for c in changed if is_source(c)]
    if sources:
        graph = IncludeGraph(root, include_dirs(root))
        for path, hits in reaching(graph, tree_files(root, SOURCE_ROOTS), sources).items():
            via[path] = via.get(path, frozenset()) | hits
    return via


def add_reason(reasons: dict[str, list[str]], texts: Texts, test: str, why: str) -> None:
    """Add `why` for `test` if it is a test module of the tree."""
    if test in texts.paths:
        bucket = reasons.setdefault(test, [])
        if why not in bucket:
            bucket.append(why)


def tests_for_paths(changed: list[str], root: Path = ROOT) -> dict[str, list[str]]:
    """{test module: [reasons]} for repository-relative changed paths."""
    changed = sorted({Path(c).as_posix() for c in changed})
    texts = Texts(root)
    via = affected_files(changed, root)
    by_name: dict[str, list[str]] = {}
    for path in sorted(via):
        if path != REGISTRY:            # selected by the keys it changes, below
            by_name.setdefault(Path(path).name.lower(), []).append(path)

    def matcher(t: Text):
        return [path for name in sorted(t.names & by_name.keys()) for path in by_name[name]]

    def describe(hits):
        parts = []
        for path in hits[:3]:
            through = sorted(via.get(path, frozenset()) - {path})
            parts.append(path + (f' (includes {", ".join(through[:3])})' if through else ''))
        return '; '.join(parts) + (f' and {len(hits) - 3} more' if len(hits) > 3 else '')

    reasons = select(texts, matcher, describe)
    affected = {path.lower(): path for path in via}
    for key, entry in sorted(registry_pins(root).items()):
        hits = [affected[c.lower()] for c in entry.get('covers', []) if c.lower() in affected]
        if hits:
            for test in entry.get('tests', []):
                add_reason(reasons, texts, test, f'pin {key} covers {describe(hits)}')
    if REGISTRY in changed:
        for key, tests in changed_pins(root).items():
            for test in tests:
                add_reason(reasons, texts, test, f'{REGISTRY} changes pin {key}')
    for path in changed:
        if path.endswith('.py'):
            for test in texts.importers(path):
                if f'imports {path}' not in reasons.setdefault(test, []):
                    reasons[test].append(f'imports {path}')
    cases = [Path(c).stem for c in changed if Path(c).parent == Path('tools/emu_cases') and c.endswith('.py')]
    if cases and any(t.path == EMU_TEST for t in texts.tests):
        reasons.setdefault(EMU_TEST, []).append('changed emu cases ' + ', '.join(cases))
    for path in changed:
        if any(t.path == path for t in texts.tests):
            reasons.setdefault(path, []).insert(0, 'changed')
    return dict(sorted(with_importers(texts, reasons).items()))


def tests_for_regex(regex: str, root: Path = ROOT) -> dict[str, list[str]]:
    pattern = re.compile(regex)
    texts = Texts(root)
    reasons = select(texts, lambda t: pattern.search(t.text), lambda m: repr(m.group(0)))
    for key, entry in sorted(registry_pins(root).items()):
        found = pattern.search(key + ' ' + json.dumps(entry, ensure_ascii=False))
        if found:
            for test in entry.get('tests', []):
                add_reason(reasons, texts, test, f'pin {key} in {REGISTRY} matches {found.group(0)!r}')
    return dict(sorted(with_importers(texts, reasons).items()))


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0],
                                 formatter_class=argparse.RawDescriptionHelpFormatter, epilog=__doc__)
    ap.add_argument('paths', nargs='*', help='changed repository-relative paths')
    ap.add_argument('--regex', help='select by a regex over the texts instead of changed paths')
    ap.add_argument('--why', action='store_true', help='print the chain that selects each test')
    ap.add_argument('--json', action='store_true')
    ap.add_argument('--oneline', action='store_true', help='space-separated, for a pytest command line')
    args = ap.parse_args(argv)
    if args.regex and args.paths:
        ap.error('give changed paths or --regex, not both')
    if args.regex:
        changed, reasons = [], tests_for_regex(args.regex)
    else:
        changed = args.paths or git_changes()
        reasons = tests_for_paths(changed) if changed else {}
    if args.json:
        print(json.dumps({'changed': changed, 'regex': args.regex, 'tests': reasons}, indent=2))
    elif args.oneline:
        print(' '.join(reasons))
    else:
        for test, why in reasons.items():
            print(test)
            if args.why:
                for reason in why:
                    print('    ' + reason)
    return 0


if __name__ == '__main__':
    sys.exit(main())
