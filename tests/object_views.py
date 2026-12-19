"""Helpers the retail-fact tests share: source extracts and whole-object views.

function_text and extract cut one definition out of a source file by its
signature and brace depth. whole_object is a compiled object's nondebug
contents (sections, characteristics, bytes, relocations by target) with the
checkout's path removed from the __FILE__ literals of the given sources, so
its digest does not depend on where the tree is.
"""
from __future__ import annotations

import json
import posixpath
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def function_text(source: str, signature: str) -> str:
    """The definition that starts at signature, through its closing brace."""
    start = source.index(signature)
    end, depth = source.index('{', start) + 1, 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[start:end]


def extract(source: Path, signature: str) -> str:
    """function_text of a file, under a #line naming the file and the line it
    starts on, so a __FILE__ or __LINE__ inside it is the production one."""
    text = source.read_text()
    start = text.index(signature)
    body = function_text(text, signature)
    return '#line %d %s\n%s\n' % (text[:start].count('\n') + 1, json.dumps(str(source)), body)


def whole_object(obj, filenames=(), roots=(ROOT,), normalize_paths=False):
    """Every nondebug section of obj, keyed by its labels, with the relocations
    by target. A __FILE__ literal naming one of filenames (repository-relative)
    under one of roots becomes 'source:<filename>'; normalize_paths first
    collapses its . and .. segments."""
    sections = [s for s in obj.sections if not s.name.startswith('.debug')]
    prefixes = [str(root).replace('\\', '/') + '/' for root in roots]

    def filename(data):
        value, nul, tail = data.partition(b'\0')
        path = value.decode('latin1').replace('\\', '/')
        if normalize_paths:
            path = posixpath.normpath(path)
        for prefix in prefixes:
            if nul and path.lower().startswith(prefix.lower()) and path[len(prefix):] in filenames:
                return ('source:' + path[len(prefix):]).encode() + nul + tail
        return data

    def name(symbol):
        if symbol.name.startswith('??_C@') and symbol.section_number > 0:
            section = obj.section(symbol.section_number)
            data = obj.data[section.raw_ptr + symbol.value:section.raw_ptr + section.raw_size]
            normalized = filename(data)
            if normalized != data:
                return normalized.split(b'\0')[0].decode()
        return symbol.name

    keys, anonymous = {}, {}
    for section in sections:
        labels = tuple(sorted((name(s), s.value) for s in obj.symbols
                       if s.section_number == section.index and (s.storage_class == 2 or s.type == 32)))
        if labels:
            keys[section.index] = ('named', labels)
        else:
            ordinal = anonymous.get(section.name, 0)
            anonymous[section.name] = ordinal + 1
            keys[section.index] = ('anonymous', section.name, ordinal)
    assert len(set(keys.values())) == len(keys)

    def target(symbol):
        if symbol.section_number > 0:
            return ('defined', keys[symbol.section_number], symbol.value)
        return ('external', symbol.name, symbol.value, symbol.section_number)

    rows = []
    for section in sections:
        data = obj.data[section.raw_ptr:section.raw_ptr + section.raw_size] if section.raw_ptr else bytes(section.raw_size)
        relocations = [(r.virtual_address, r.type, target(obj.symbol_by_index[r.symbol_index]))
                       for r in obj.relocations if r.section_number == section.index]
        rows.append((keys[section.index], section.characteristics, filename(data).hex(), relocations))
    return sorted(rows, key=lambda row: repr(row[0]))
