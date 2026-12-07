"""One registry for every pinned object and function digest: tests/pins.json.

Tests pin what VC6 compiles: a whole object (its nondebug sections, flags, bytes
and relocation targets, as section and relocation counts plus a sha256), one
function's resolved bytes with its size and strict score, a fingerprint of a
body and its relocation targets, and so on. The test computes the value its own
way and hands it to

    check_pin(self, 'group:item', value)

which compares it with the registry entry of that key. A difference fails the
test with the key and the command that repins it. tools/pins.py lists, checks
and repins entries: it runs the test modules an entry names with
MCM2_PIN_RECORD set, which makes check_pin append each value to that file
instead of comparing it, and writes the recorded values back.

The registry (JSON):

    {"about": "...",
     "groups": {"<group>": {"how": "how its values are computed", "note": "..."}},
     "pins": {"<group>:<item>": {
         "covers": ["src/..."],          compiled sources the value depends on
         "tests": ["tests/test_x.py"],   the modules that check it
         "value": ...,                   the pinned value
         "note": "..."}}}                optional provenance

A key is `<group>:<item>`. The group names one computation (a test's object
view, or a shared one such as `resolved`); the item is the source path for a
whole object and `path:0xVA` (or `path:symbol` where a test has no address)
for a function; key() spells them. Values must not depend on the
checkout path: the views name __FILE__ literals of the checkout by their
repository-relative path, and tools/pins.py --update recomputes every value in a
second copy of the tree, at another root, before it writes it.
"""
from __future__ import annotations

import fnmatch
import json
import os
import shlex
import sys
from pathlib import Path
from typing import Iterable

ROOT = Path(__file__).resolve().parents[1]
REGISTRY = ROOT / 'tests' / 'pins.json'
RECORD_ENV = 'MCM2_PIN_RECORD'
REGISTRY_ENV = 'MCM2_PIN_REGISTRY'
ENTRY_FIELDS = ('covers', 'tests', 'value', 'note')
_cache: dict[str, tuple[tuple[int, int], dict]] = {}


class PinError(ValueError):
    """A malformed registry or key."""


def registry_path(path: str | Path | None = None) -> Path:
    if path is not None:
        return Path(path)
    override = os.environ.get(REGISTRY_ENV)
    return Path(override) if override else REGISTRY


def load(path: str | Path | None = None) -> dict:
    """The registry at `path` (default tests/pins.json), read once per file version."""
    path = registry_path(path)
    stat = path.stat()
    stamp = (stat.st_mtime_ns, stat.st_size)
    cached = _cache.get(str(path))
    if cached and cached[0] == stamp:
        return cached[1]
    data = json.loads(path.read_text(encoding='utf-8'))
    validate(data)
    _cache[str(path)] = (stamp, data)
    return data


def validate(data: dict) -> None:
    if not isinstance(data, dict) or not isinstance(data.get('pins'), dict):
        raise PinError('a pin registry is a JSON object with a "pins" object')
    groups = data.get('groups', {})
    for name, group in groups.items():
        if not isinstance(group, dict) or not isinstance(group.get('how'), str):
            raise PinError(f'group {name!r}: a group is an object with a "how" text')
    for key, entry in data['pins'].items():
        group = group_of(key)
        if group not in groups:
            raise PinError(f'pin {key!r}: group {group!r} is not described under "groups"')
        if not isinstance(entry, dict) or 'value' not in entry:
            raise PinError(f'pin {key!r}: an entry is an object with a "value"')
        unknown = set(entry) - set(ENTRY_FIELDS)
        if unknown:
            raise PinError(f'pin {key!r}: unknown fields {sorted(unknown)}')
        for name in ('covers', 'tests'):
            if not isinstance(entry.get(name, []), list):
                raise PinError(f'pin {key!r}: {name} is a list of paths')


def group_of(key: str) -> str:
    group, sep, item = key.partition(':')
    if not sep or not group or not item:
        raise PinError(f'pin key {key!r} is not <group>:<item>')
    return group


def key(group: str, *parts) -> str:
    """`group:part:part`, with integer parts (addresses) spelled 0x%x."""
    return ':'.join([group, *(f'{p:#x}' if isinstance(p, int) else str(p) for p in parts)])


def near_miss(result: dict, digest: str) -> dict:
    """The value pinned for a near-miss function: tools.match.compare()'s candidate
    size and strict matching positions, and a digest of the whole candidate body."""
    return {'candidate_size': result['candidate_size'],
            'matching_positions': result['strict_match'].get('matching_positions'),
            'sha256': digest}


def plain(value):
    """`value` as JSON gives it back: tuples become lists, keys strings."""
    return json.loads(json.dumps(value))


def dumps(data: dict) -> str:
    """Stable text: groups and pins sorted, one line per field, values compact."""
    def one(value):
        return json.dumps(value, ensure_ascii=False)
    lines = ['{']
    head = [(k, v) for k, v in data.items() if k not in ('groups', 'pins')]
    for name, value in head:
        lines.append(f'  {one(name)}: {one(value)},')
    groups = data.get('groups', {})
    lines.append('  "groups": {')
    for index, name in enumerate(sorted(groups)):
        comma = ',' if index < len(groups) - 1 else ''
        lines.append(f'    {one(name)}: {one(groups[name])}{comma}')
    lines.append('  },')
    pins = data['pins']
    lines.append('  "pins": {')
    for index, key in enumerate(sorted(pins)):
        entry = pins[key]
        fields = [name for name in ENTRY_FIELDS if name in entry]
        lines.append(f'    {one(key)}: {{')
        for number, name in enumerate(fields):
            comma = ',' if number < len(fields) - 1 else ''
            lines.append(f'      {one(name)}: {one(entry[name])}{comma}')
        lines.append('    }' + (',' if index < len(pins) - 1 else ''))
    lines.append('  }')
    lines.append('}')
    return '\n'.join(lines) + '\n'


def save(data: dict, path: str | Path | None = None) -> None:
    """Write the registry, keeping the file's line endings."""
    validate(data)
    path = registry_path(path)
    newline = '\n'
    if path.is_file() and b'\r\n' in path.read_bytes():
        newline = '\r\n'
    path.write_bytes(dumps(data).replace('\n', newline).encode('utf-8'))
    _cache.pop(str(path), None)


def quote(key: str) -> str:
    return shlex.quote(key)


def repin_command(key: str) -> str:
    return f'PYTHONPATH=. python tools/pins.py --update {quote(key)}'


def _module_of(test) -> str:
    module = sys.modules.get(type(test).__module__)
    path = getattr(module, '__file__', None)
    if not path:
        return type(test).__module__
    path = Path(path).resolve()
    for base in (ROOT, Path.cwd().resolve()):
        try:
            return path.relative_to(base).as_posix()
        except ValueError:
            continue
    return path.as_posix()


def check_pin(test, key: str, actual, path: str | Path | None = None) -> None:
    """Compare `actual` with the registry's value for `key` (or record it; see the module doc).

    `test` is the unittest.TestCase that computed the value; its assertEqual
    shows the difference and the message names the key and the repin command.
    """
    group_of(key)
    actual = plain(actual)
    record = os.environ.get(RECORD_ENV)
    if record:
        line = {'key': key, 'value': actual, 'test': test.id() if test is not None else None,
                'module': _module_of(test) if test is not None else None}
        with open(record, 'a', encoding='utf-8') as handle:
            handle.write(json.dumps(line) + '\n')
        return
    where = registry_path(path)
    try:
        where_text = where.resolve().relative_to(ROOT).as_posix()
    except ValueError:
        where_text = where.as_posix()
    entry = load(where)['pins'].get(key)
    if entry is None:
        message = (f'pin {key!r} is not in {where_text}; record it with\n'
                   f'  PYTHONPATH=. python tools/pins.py --update {quote(key)} --test {_module_of(test)}')
        if test is None:
            raise AssertionError(message)
        test.fail(message)
    message = (f'pin {key!r} in {where_text} differs from the value computed here'
               f' (covers {", ".join(entry.get("covers", [])) or "nothing listed"}).'
               f' If the change is intended, repin it:\n  {repin_command(key)}')
    if test is None:
        if actual != entry['value']:
            raise AssertionError(message)
        return
    test.assertEqual(actual, entry['value'], message)


def pinned(key: str, path: str | Path | None = None):
    """The registry's value for `key`: for consistency checks over the registry itself."""
    return load(path)['pins'][key]['value']


def keys(group: str, path: str | Path | None = None) -> list[str]:
    """Keys of one group, sorted."""
    prefix = group + ':'
    return sorted(k for k in load(path)['pins'] if k.startswith(prefix))


def read_records(path: str | Path) -> list[dict]:
    path = Path(path)
    if not path.is_file():
        return []
    return [json.loads(line) for line in path.read_text(encoding='utf-8').splitlines() if line.strip()]


def normal_path(path: str | Path, root: Path = ROOT) -> str:
    """Repository-relative posix spelling of a path given relative to `root` or absolute."""
    p = Path(path)
    if p.is_absolute():
        try:
            p = p.resolve().relative_to(root.resolve())
        except ValueError:
            return p.as_posix()
    return Path(os.path.normpath(p)).as_posix()


def match_keys(data: dict, patterns: Iterable[str]) -> tuple[list[str], list[str]]:
    """(selected keys, patterns that select nothing). A pattern is an exact key or an fnmatch glob."""
    pins = data['pins']
    selected, unmatched = [], []
    for pattern in patterns:
        if pattern in pins:
            hits = [pattern]
        else:
            hits = [k for k in pins if fnmatch.fnmatchcase(k, pattern)]
        if not hits:
            unmatched.append(pattern)
        selected.extend(hits)
    return sorted(set(selected)), unmatched


def keys_for_paths(data: dict, paths: Iterable[str], root: Path = ROOT,
                   include_dirs: Iterable[str] | None = None) -> dict[str, list[str]]:
    """{key: the given paths it depends on}: a path is a covered source or in a covered source's
    include closure (mcm2tool/include_graph.py, with the game build's /I directories)."""
    from mcm2tool.include_graph import IncludeGraph, reaching
    wanted = sorted({normal_path(p, root) for p in paths})
    if include_dirs is None:
        try:
            include_dirs = json.loads((root / 'config/game_build.json').read_text(encoding='utf-8'))['includes']
        except (OSError, ValueError, KeyError):
            include_dirs = ['src/krusty2', 'src/reconstructed']
    covers = sorted({c for entry in data['pins'].values() for c in entry.get('covers', [])})
    graph = IncludeGraph(root, include_dirs)
    lowered = {w.lower(): w for w in wanted}
    hits = {c: set(h) for c, h in reaching(graph, [c for c in covers if (root / c).is_file()], wanted).items()}
    for c in covers:
        if c.lower() in lowered:
            hits.setdefault(c, set()).add(lowered[c.lower()])
    out = {}
    for key, entry in data['pins'].items():
        found = set()
        for c in entry.get('covers', []):
            found |= hits.get(c, set())
        if found:
            out[key] = sorted(found)
    return dict(sorted(out.items()))
