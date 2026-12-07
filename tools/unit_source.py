"""Pull function definitions out of an original-unit source file.

Original units (``src/reconstructed/racesnd.cpp`` ...) hold every function of a
retail object, exact or not. Native behaviour tests link one function against
retail, so they compile a private validation unit made of the unit's
``#include`` lines and the definitions they test. This module builds that
text; it never edits the unit.

Every slice is anchored on code (a declarator, a declaration, a ``#define``),
never on comment text: address and prose comments move out of the source.
"""
from __future__ import annotations

import re
from pathlib import Path

_INCLUDE = re.compile(r'^\s*#\s*include\s+([<"])([^>"]+)[>"]', re.M)


def _skip_literal(text: str, i: int) -> int:
    """Return the index after the literal or comment starting at ``i`` (or ``i``)."""
    if text.startswith('//', i):
        j = text.find('\n', i)
        return len(text) if j < 0 else j
    if text.startswith('/*', i):
        j = text.find('*/', i + 2)
        return len(text) if j < 0 else j + 2
    if text[i] in '"\'':
        quote, j = text[i], i + 1
        while j < len(text) and text[j] != quote:
            j += 2 if text[j] == '\\' else 1
        return j + 1
    return i


def function_definition(text: str, qualified: str) -> str:
    """The definition of ``Class::Name`` or ``Name``, from its line to the closing brace.

    The declarator must start a line (``void RaceSound::RefillStream() {``, or a
    constructor's ``Camera::Camera(int flags) : Base(flags) {``) and be the only
    definition with that qualified name; overloads are rejected.
    """
    name = re.escape(qualified)
    pattern = re.compile(r'^(?=[^\s#/])[^;{}()\n]*?\b' + name + r'\s*\([^;{}]*\)[^;{}]*\{', re.M)
    matches = list(pattern.finditer(text))
    if len(matches) != 1:
        raise ValueError(f'{qualified}: expected one definition, found {len(matches)}')
    match = matches[0]
    return text[match.start():_block_end(text, match.end(), qualified)]


def _block_end(text: str, i: int, what: str) -> int:
    """The index after the brace closing the block whose body starts at ``i``."""
    depth = 1
    while depth:
        if i >= len(text):
            raise ValueError(f'{what}: unbalanced braces')
        j = _skip_literal(text, i)
        if j != i:
            i = j
            continue
        depth += (text[i] == '{') - (text[i] == '}')
        i += 1
    return i


def _find_once(text: str, code: str, start: int = 0) -> int:
    """The index of ``code`` in ``text[start:]``, which must hold it exactly once."""
    i = text.find(code, start)
    if i < 0 or text.find(code, i + 1) >= 0:
        raise ValueError(f'{code!r}: expected once, found {text.count(code, start)}')
    return i


def definition_at(text: str, start: str) -> str:
    """The definition beginning with the code ``start``, through its closing brace.

    For a body ``function_definition`` cannot name, such as one of two
    overloads: ``start`` is the declarator's opening text
    (``inline Vec3 FollowCameraCross(``) and must occur once.
    """
    i = j = _find_once(text, start)
    while text[j] != '{':
        k = _skip_literal(text, j)
        if k == j and text[j] == ';':
            raise ValueError(f'{start!r}: a declaration, not a definition')
        j = k if k != j else j + 1
        if j >= len(text):
            raise ValueError(f'{start!r}: no body')
    return text[i:_block_end(text, j + 1, start)]


def source_lines(text: str, first: str, last: str | None = None) -> str:
    """Whole lines, from the one holding the code ``first`` through the one holding ``last``.

    Each anchor must occur once (``last`` after ``first``); without ``last``
    the slice is the line holding ``first``. File-scope declarations a
    validation unit needs (statics, imports, macros) are sliced this way.
    """
    i = _find_once(text, first)
    j = i if last is None else _find_once(text, last, i)
    end = text.find('\n', j)
    return text[text.rfind('\n', 0, i) + 1:len(text) if end < 0 else end + 1]


def include_lines(path: Path) -> list[str]:
    """The unit's ``#include`` lines, quoted paths made absolute (POSIX)."""
    text = path.read_text(encoding='latin1')
    lines = []
    for match in _INCLUDE.finditer(text):
        kind, name = match.groups()
        if kind == '"' and (path.parent / name).is_file():
            lines.append('#include "%s"' % (path.parent / name).resolve().as_posix())
        elif kind == '"':
            lines.append('#include "%s"' % name)
        else:
            lines.append('#include <%s>' % name)
    return lines


def define_lines(path: Path, skip=()) -> str:
    """The unit's one-line ``#define`` lines, such as its SDK value macros.

    A validation unit holding only some definitions needs the unit's macros
    too. Names in ``skip`` are left out (for one a header already defines).
    """
    text = path.read_text(encoding='latin1')
    lines = []
    for match in re.finditer(r'^#define\s+(\w+).*$', text, re.M):
        line = match.group(0).rstrip()
        if match.group(1) not in skip and not line.endswith('\\'):
            lines.append(line)
    return ''.join(line + '\n' for line in lines)


def standalone_source(path: Path, qualified_names, prelude: str = '') -> str:
    """A validation unit: the unit's includes, ``prelude``, then the named definitions."""
    text = path.read_text(encoding='latin1')
    parts = include_lines(path)
    if prelude:
        parts.append(prelude.rstrip('\n'))
    parts += [function_definition(text, name) for name in qualified_names]
    return '\n'.join(parts) + '\n'
