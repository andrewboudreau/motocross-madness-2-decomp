#!/usr/bin/env python3
"""Member offsets, sizes and vtable slots of the classes in src/, from VC6's own debug types (ROADMAP W5).

usage:
  PYTHONPATH=. python tools/layout_report.py [--class NAME] [--jobs N] [--vc6-root DIR]
  PYTHONPATH=. python tools/layout_report.py --check [--class NAME] [--file PATH ...] [--json]
  options: --layout FILE  use a saved layout.json instead of compiling (no VC6 needed)
           --out DIR      where the reports go (default work/layout)

Build. Every canonical unit, the sources tools/build_game.py compiles with its
profile, /I directories and per-unit flags (/Z7 added when the profile lacks
it), is compiled with authentic VC6 into work/layout/objects/. An object is
reused while the text of the unit, its include closure and its flags are
unchanged (the .key file beside it). Each object's .debug$T (CodeView C11,
mcm2tool/codeview.py) gives every complete class, struct and union the unit
uses; VC6 writes no record for a class a unit never uses.

Layouts. Per class: size; bases with offsets (virtual bases with the vbptr
offset and the vbtable index); the class's own vfptr; every data member with
offset, type, size, bit position and width (members of an anonymous union
appear in the enclosing class, as CodeView lists them); static members; every
method, and each virtual method's slot in every vtable of the object (labelled
`vfptr@0xN`, or by virtual base, with the base path of its `??_7` name). Slots
come from the method records: an introducing virtual records its vtable offset
(VC6 records the offset of the last slot for every overload of a name; the
overloads fill consecutive slots in the order of the method list), an override
takes the slot of the base method with its name and parameter types, and a
virtual base's slot takes its final overrider from every path. Every computed
slot is cross-checked against the vtables the object itself defines (the
relocations of each `??_7` symbol name the method and class in each slot):
`vtable_check` in the report.

Source. Each class, struct and union defined in a tracked src file
(mcm2tool/cxx_decls.py) takes the record of its qualified name from the units
whose include closure holds the file (mcm2tool/include_graph.py, a superset);
when those units disagree, the record whose data members carry the source's
names. Templates take all their instantiations. A class no unit has a
complete record of has no layout.

Reports. work/layout/layout.json (every record by name with the units that
saw it, the source definitions, each unit's include closure, and
`code_sha256`, a digest of the src code with comments blanked) and layout.md;
with --class NAME only that class (also printed). --layout reads a saved
layout.json instead of compiling.

Check. --check ties the annotation that opens a // comment to the declaration
it is about and compares it with the layout. The comment is a trailing comment
on the declaration's line, or the first line of a comment block directly above
the declaration. The annotation is a run of items, joined by spaces, commas,
semicolons or slashes, parenthesised groups included; by subject:

  data member   `+0x1c`; a bare `0x1c` where tools/style_lint.py reads an offset
                (then the end, `,`, `:`, `;` or two spaces); `+0x4b4..+0x1364`
                or `0x14c..0x188` (an inclusive or exclusive end, or the start of
                the last element or field); `+0x1c, +0x20` (element offsets, on
                an array); `(0x14 bytes)` (its size; after a pointer member the
                size is the pointee's and ends the annotation);
                `TrackGameMode+0xa64` as the first item (the member inside a
                TrackGameMode, through members, arrays and bases). On `float x,
                y, z;` the offset may name any declarator.
  virtual method `slot 34`, `slot 0 @12` (the vtable at offset 12), `vbase vtable
                slot 10`; then `(+0x8c)`, `(0x58)`, `, +0x20` (4 * slot), and
                retail addresses, which agree when a binding holds them for the
                method (tools/strip_address_comments.py). No slot, no annotation.
  class         `0x94 bytes`, `0x2c-byte`, `TrackGameMode+0xa68` opening the
                comment on the head line or the first line of the block above
                it; else `(0x94 bytes)` anywhere in that line

Each annotation is `agree`, `disagree` or `unverifiable` (no layout, several
layouts, no such member, a bare number other than the offset (a value?), a
range over several members, an overload the parameter count does not single
out, a slot on a non-virtual method, ...). A disagreement is a finding: a wrong
comment, a wrong declaration, or a comment about a different object; its note
says when the number lies beyond the class or what sits at `Class+0xNN`.
work/layout/check.json and check.md hold the lists (a run filtered by --class
or --file prints and leaves them alone); --json prints them. Exit
0, or 2 for a usage or build error: disagreements are findings, not failures.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from dataclasses import asdict, dataclass, field
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))

from mcm2tool import codeview as cv  # noqa: E402
from mcm2tool.cxx_decls import ClassDef, Decl, SourceDecls, scan  # noqa: E402

OUT_DIR = ROOT / 'work/layout'
SCHEMA = 1
SOURCE_SUFFIXES = ('.cpp', '.h', '.c', '.inl')


# --------------------------------------------------------------------------
# Objects: compile the canonical units, read their classes
# --------------------------------------------------------------------------

def canonical_units(root: Path = ROOT) -> tuple[list[tuple[Path, tuple[str, ...]]], dict]:
    """[(unit source, extra flags)] in build_game's order, and the build spec."""
    from tools.build_game import compile_flags, source_files
    spec = json.loads((root / 'config/game_build.json').read_text(encoding='utf-8'))
    flags = compile_flags(root, spec)
    return [(source, flags.get(source, ())) for source in source_files(root, spec)], spec


def include_graph(root: Path, spec: dict):
    from mcm2tool.include_graph import IncludeGraph
    return IncludeGraph(root, spec.get('includes', []))


def unit_closure(graph, root: Path, unit: Path) -> list[str]:
    """The unit and every file it can include, repository-relative."""
    files = {unit.resolve()} | {Path(p) for p in graph.closure(unit)}
    out = []
    for path in files:
        try:
            out.append(path.resolve().relative_to(root.resolve()).as_posix())
        except ValueError:
            continue
    return sorted(out)


def cache_key(root: Path, files: list[str], flags: list[str]) -> str:
    h = hashlib.sha256(json.dumps(flags).encode())
    for rel in files:
        h.update(rel.encode() + b'\0' + hashlib.sha256((root / rel).read_bytes()).digest())
    return h.hexdigest()


def build_objects(vc6: Path, jobs: int, out: Path, root: Path = ROOT, progress=print) -> dict:
    """Compile (or reuse) every canonical unit; {unit: {'object', 'files', 'error'}}."""
    from tools.build_game import compile_source, verify_toolchain
    from mcm2tool.toolchain import find_vc6_bin
    units, spec = canonical_units(root)
    verify_toolchain(vc6)
    profiles = json.loads((root / 'config/compile_profiles.json').read_text(encoding='utf-8'))['profiles']
    profile = spec['profile']
    z7 = () if '/Z7' in profiles[profile] else ('/Z7',)
    includes = [root / name for name in spec['includes']]
    env = dict(os.environ)
    env['PYTHONPATH'] = str(root)
    env['PATH'] = str(find_vc6_bin(vc6)) + os.pathsep + env.get('PATH', '')
    graph = include_graph(root, spec)
    rows: dict[str, dict] = {}
    todo = []
    for source, flags in units:
        rel = source.relative_to(root).as_posix()
        files = unit_closure(graph, root, source)
        all_flags = list(profiles[profile]) + list(flags) + list(z7) + [str(i.relative_to(root)) for i in includes]
        key = cache_key(root, files, all_flags)
        obj = (out / 'objects' / rel).with_suffix('.obj')
        stamp = obj.with_suffix('.key')
        rows[rel] = {'object': str(obj), 'files': files, 'error': None}
        if obj.is_file() and stamp.is_file() and stamp.read_text().strip() == key:
            continue
        todo.append((source, tuple(flags) + z7, obj, stamp, key, rel))

    def run(item):
        source, flags, obj, stamp, key, rel = item
        row = compile_source(source, out, vc6, includes, profile, env, flags)
        if row.get('compiled'):
            stamp.write_text(key + '\n')
        else:
            rows[rel]['error'] = f"compile failed (log {row.get('log')})"
        return rel

    if todo:
        progress(f'compiling {len(todo)} of {len(units)} units with VC6 ({jobs} at a time)')
        with ThreadPoolExecutor(max_workers=jobs) as pool:
            list(pool.map(run, todo))
    return rows


def _qualified_name(text: str, pos: int, memory: list[str]) -> tuple[str, int]:
    """A mangled qualified name at `pos` (`Inner@Outer@@`, digits refer back to earlier
    names) as `Outer::Inner`, and the position after its closing `@`."""
    parts = []
    while text[pos] != '@':
        if text[pos].isdigit():
            parts.append(memory[int(text[pos])])
            pos += 1
            continue
        if text[pos] == '?':
            raise ValueError('template or special name')
        end = text.index('@', pos)
        fragment = text[pos:end]
        if fragment not in memory and len(memory) < 10:
            memory.append(fragment)
        parts.append(fragment)
        pos = end + 1
    return '::'.join(reversed(parts)), pos + 1


def vtable_symbol(name: str) -> tuple[str, list[str]] | None:
    """(class, mangled base path) of a `??_7Class@@6B<path>@` vftable symbol, else None."""
    if not name.startswith('??_7'):
        return None
    memory: list[str] = []
    try:
        cls, pos = _qualified_name(name, 4, memory)
        if not name.startswith('6B', pos):
            return None
        pos += 2
        path = []
        while name[pos] != '@':
            base, pos = _qualified_name(name, pos, memory)
            path.append(base)
        return (cls, path) if pos == len(name) - 1 else None
    except (ValueError, IndexError):
        return None


def method_symbol(name: str) -> tuple[str, str] | None:
    """(class, method) of a `?Method@Class@@...` symbol, else None."""
    if not name.startswith('?') or name.startswith('??'):
        return None
    memory: list[str] = []
    try:
        end = name.index('@')
        method = name[1:end]
        memory.append(method)
        cls, _ = _qualified_name(name, end + 1, memory)
        return cls, method
    except (ValueError, IndexError):
        return None


def vtable_check(obj, layouts: dict[str, cv.ClassLayout]) -> dict[str, dict]:
    """Compare each computed vtable with the ??_7 vtable the object defines.

    The symbol's mangled path picks the computed table. A slot agrees when its
    relocation names the method and class computed for it (`?Name@Class@@...`, an
    adjustor thunk included), a deleting destructor (`??_E`, `??_G`) for a
    destructor, `__purecall` for a pure virtual. {class: {'vtables', 'slots',
    'mismatches'}}.
    """
    out: dict[str, dict] = {}
    by_section: dict[int, dict[int, str]] = {}
    for rel in obj.relocations:
        target = obj.symbol_by_index.get(rel.symbol_index)
        if target is not None:
            by_section.setdefault(rel.section_number, {})[rel.virtual_address] = target.name
    tables_of: dict[str, list] = {}
    for sym in obj.symbols:
        parsed = vtable_symbol(sym.name) if sym.section_number > 0 else None
        if parsed is None:
            continue
        name, path = parsed
        layout = layouts.get(name)
        if layout is None:
            continue
        if name not in tables_of:
            tables_of[name] = cv.vtables(layout, layouts.get)
        candidates = [t for t in tables_of[name] if t.mangled == path]
        row = out.setdefault(name, {'vtables': 0, 'slots': 0, 'mismatches': []})
        if len(candidates) != 1:
            row['mismatches'].append({'vtable': sym.name, 'slot': None,
                                      'problem': f'{len(candidates)} computed tables fit'})
            continue
        table = candidates[0]
        row['vtables'] += 1
        relocs = by_section.get(sym.section_number, {})
        slot = 0
        while sym.value + 4 * slot in relocs:
            target = relocs[sym.value + 4 * slot]
            if target.startswith('??_R4'):
                break
            entry = table.entries[slot] if slot < len(table.entries) else None
            method = entry[1] if entry else None
            if target.startswith(('??_E', '??_G')):
                ok = method is not None and (method.name.startswith('~') or method.name == '__vecDelDtor')
            elif target == '__purecall':
                ok = method is not None and method.kind in ('pure', 'pure-intro')
            else:
                ok = method is not None and method_symbol(target) == (entry[0], method.name)
            row['slots'] += 1
            if not ok:
                row['mismatches'].append({'vtable': sym.name, 'slot': slot, 'object': target,
                                          'computed': f'{entry[0]}::{method.name}' if entry else None})
            slot += 1
        if slot < len([e for e in table.entries if e is not None]):
            row['mismatches'].append({'vtable': sym.name, 'slot': slot,
                                      'problem': f'object has {slot} slots, computed {len(table.entries)}'})
    return out


def layout_json(layout: cv.ClassLayout, layouts: dict[str, cv.ClassLayout], types) -> dict:
    """The JSON form of one class layout, with vtable slots."""
    tables = cv.vtables(layout, layouts.get)
    slots = cv.method_slots(layout, tables)
    members = []
    for m in layout.members:
        row = {'name': m.name, 'offset': m.offset, 'type': m.type, 'size': m.size}
        if m.bit_length is not None:
            row['bit_position'] = m.bit_position
            row['bit_length'] = m.bit_length
        if m.element:
            row['element'] = m.element
        if m.count != 1:
            row['count'] = m.count
            row['element_size'] = m.element_size
        if m.element and m.element.split('::')[-1] == '<unnamed-tag>':
            sub = cv.class_layout(m.element_index, types)
            if sub is not None:
                row['layout'] = layout_json(sub, layouts, types)
        members.append(row)
    methods = []
    for index, m in enumerate(layout.methods):
        if m.compiler_generated:
            continue
        row = {'name': m.name, 'kind': m.kind, 'params': m.params}
        if m.is_virtual:
            row['slots'] = [{'vtable': t.label(), 'offset': t.offset, 'vbase': t.vbase, 'slot': s}
                            for t, s in slots.get(index, [])]
        methods.append(row)
    return {
        'name': layout.name, 'kind': layout.kind, 'size': layout.size,
        'bases': [{k: v for k, v in asdict(b).items() if v not in (None, '')} for b in layout.bases],
        'vfptr': layout.vfptr,
        'members': members,
        'statics': [{'name': n, 'type': t} for n, t in layout.statics],
        'methods': methods,
        'vtables': [{'vtable': t.label(), 'offset': t.offset, 'vbase': t.vbase, 'mangled': t.mangled,
                     'entries': [f'{e[0]}::{e[1].name}' if e else None for e in t.entries]} for t in tables],
    }


def object_classes(path: Path) -> tuple[dict[str, dict], dict[str, dict]]:
    """({class name: layout json}, {class name: vtable check}) of one object."""
    from mcm2tool.coff import CoffObject
    obj = CoffObject(path)
    types, _ = cv.debug_sections(obj)
    layouts = cv.class_layouts(types)
    return ({name: layout_json(layout, layouts, types) for name, layout in layouts.items()},
            vtable_check(obj, layouts))


def merge_units(rows: dict[str, dict]) -> tuple[dict[str, list[dict]], dict[str, dict]]:
    """Collect every unit's classes into variants: {name: [{'layout', 'units'}]}, and vtable checks."""
    variants: dict[str, dict[str, dict]] = {}
    checks: dict[str, dict] = {}
    for unit, row in sorted(rows.items()):
        if row.get('error') or not Path(row['object']).is_file():
            continue
        classes, vchecks = object_classes(Path(row['object']))
        row['classes'] = len(classes)
        for name, layout in classes.items():
            fingerprint = json.dumps(layout, sort_keys=True)
            entry = variants.setdefault(name, {}).setdefault(fingerprint, {'layout': layout, 'units': []})
            entry['units'].append(unit)
        for name, check in vchecks.items():
            total = checks.setdefault(name, {'vtables': 0, 'slots': 0, 'mismatches': []})
            total['vtables'] += check['vtables']
            total['slots'] += check['slots']
            total['mismatches'].extend(dict(m, unit=unit) for m in check['mismatches'])
    return {name: list(v.values()) for name, v in sorted(variants.items())}, checks


# --------------------------------------------------------------------------
# The model: layouts by name, as seen from a source file
# --------------------------------------------------------------------------

class LayoutModel:
    """Class layouts by name, with the units (and so the files) that saw each variant."""

    def __init__(self, data: dict):
        self.data = data
        self.variants: dict[str, list[dict]] = data.get('classes', {})
        self.unit_files: dict[str, list[str]] = data.get('unit_files', {})
        self.file_units: dict[str, set[str]] = {}
        for unit, files in self.unit_files.items():
            for name in files:
                self.file_units.setdefault(name, set()).add(unit)
        self.templates: dict[str, list[str]] = {}
        self._offsets: dict[tuple, list[int] | None] = {}
        for name in self.variants:
            if '<' in name:
                self.templates.setdefault(name.split('<', 1)[0], []).append(name)

    def visible(self, name: str, path: str | None) -> list[dict]:
        """The distinct layouts of `name` in the units that can include `path` (all units when None)."""
        units = self.file_units.get(path, set()) if path is not None else None
        out = []
        for variant in self.variants.get(name, []):
            if units is None or units & set(variant['units']):
                out.append(variant['layout'])
        return out

    def resolve(self, name: str, path: str | None, member_names: list[str] | None = None) -> tuple[dict | None, str]:
        """The one layout of `name` seen from `path`, or (None, why not)."""
        seen = self.visible(name, path)
        if not seen:
            if name in self.variants:
                return None, 'no unit that includes the file has a complete record of the class'
            return None, 'no unit has a complete record of the class'
        if len(seen) == 1:
            return seen[0], ''
        if member_names:
            named = [layout for layout in seen if [m['name'] for m in layout['members']] == member_names]
            if len(named) == 1:
                return named[0], ''
        return None, f'{len(seen)} different layouts of {name}'

    def lookup(self, name: str, path: str | None) -> dict | None:
        """A layout for a name met while walking members and bases: the file's, else a unique one."""
        layout, _ = self.resolve(name, path)
        if layout is None:
            every = self.visible(name, None)
            layout = every[0] if len(every) == 1 else None
        return layout

    def instantiations(self, template: str) -> list[str]:
        return sorted(self.templates.get(template, []))

    def offsets_of(self, outer: str, inner: str, path: str | None, depth: int = 0,
                   cap: int = 512) -> list[int] | None:
        """Offsets of every `inner` subobject of an `outer` object, through non-virtual bases,
        members and array elements (None when `outer` has no layout)."""
        if outer == inner:
            return [0]
        key = (outer, inner, path)
        cache = self._offsets
        if key in cache:
            return cache[key]
        layout = self.lookup(outer, path)
        if layout is None:
            return None
        found: list[int] = []
        if depth <= 8:
            for base in layout['bases']:
                if base.get('offset') is not None:
                    sub = self.offsets_of(base['name'], inner, path, depth + 1, cap) or []
                    found += [base['offset'] + s for s in sub]
            for member in layout['members']:
                element = member.get('element')
                size = member.get('element_size') or member.get('size')
                if not element or not size or len(found) > cap:
                    continue
                sub = self.offsets_of(element, inner, path, depth + 1, cap) or []
                for i in range(min(member.get('count', 1), cap) if sub else 0):
                    found += [member['offset'] + i * size + s for s in sub]
        cache[key] = found[:cap]
        return cache[key]

    def describe_offset(self, outer: str, offset: int, path: str | None, _depth: int = 0) -> str:
        """What sits at `offset` in an `outer` object: `member[2].field (type)`, '' when unknown."""
        layout = self.lookup(outer, path)
        if layout is None or _depth > 8 or not 0 <= offset < max(layout['size'], 1):
            return ''
        for base in layout['bases']:
            sub = self.lookup(base['name'], path) if base.get('offset') is not None else None
            if sub is not None and 0 <= offset - base['offset'] < sub['size'] and sub['members']:
                inner = self.describe_offset(base['name'], offset - base['offset'], path, _depth + 1)
                if inner:
                    return f"{base['name']}::{inner}"
        hit = next((m for m in layout['members']
                    if m['offset'] <= offset < m['offset'] + max(m.get('size') or 1, 1)), None)
        if hit is None:
            return f'padding in {outer}'
        rel = offset - hit['offset']
        text = hit['name']
        elem = hit.get('element_size')
        if hit.get('count', 1) > 1 and elem:
            index, rel = divmod(rel, elem)
            text += f'[{index}]'
        if rel and hit.get('element'):
            inner = hit.get('layout')
            if inner is not None:
                deeper = next((m for m in inner['members']
                               if m['offset'] <= rel < m['offset'] + max(m.get('size') or 1, 1)), None)
                if deeper is not None:
                    return f"{text}.{deeper['name']}" + (f"+{rel - deeper['offset']:#x}"
                                                          if rel != deeper['offset'] else '')
            deeper_text = self.describe_offset(hit['element'], rel, path, _depth + 1)
            if deeper_text:
                return f'{text}.{deeper_text}'
        return text + (f'+{rel:#x}' if rel else '') + f" ({hit['type']})"

    def placement(self, outer: str, inner: str, offset: int, path: str | None) -> tuple[str, str]:
        """(verdict, computed) for the claim that an `inner` subobject sits at `outer`+`offset`."""
        if outer == inner:
            return ('agree' if offset == 0 else 'disagree'), f'{inner} is the {outer} object itself'
        found = self.offsets_of(outer, inner, path)
        if found is None:
            return 'unverifiable', f'no layout of {outer}'
        if not found:
            return 'unverifiable', f'no {inner} inside {outer}'
        shown = ', '.join(f'+{o:#x}' for o in found[:4]) + (' ...' if len(found) > 4 else '')
        return ('agree' if offset in found else 'disagree'), f'{inner} at {outer}{shown}'


def save_model(path: Path, data: dict) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(data, indent=1, sort_keys=True) + '\n', encoding='utf-8')


def load_model(path: Path) -> LayoutModel:
    data = json.loads(path.read_text(encoding='utf-8'))
    if data.get('schema') != SCHEMA:
        raise SystemExit(f'{path}: schema {data.get("schema")} is not {SCHEMA}; rerun tools/layout_report.py')
    return LayoutModel(data)


# --------------------------------------------------------------------------
# Source definitions
# --------------------------------------------------------------------------

def tracked_sources(root: Path = ROOT) -> list[str]:
    try:
        listed = subprocess.run(['git', 'ls-files', '-z', '--', 'src'], cwd=root, capture_output=True,
                                text=True, check=True).stdout.split('\0')
    except (OSError, subprocess.CalledProcessError):
        listed = [p.relative_to(root).as_posix() for p in (root / 'src').rglob('*') if p.is_file()]
    return sorted(p for p in listed if p.endswith(SOURCE_SUFFIXES) and (root / p).is_file())


def read_source(root: Path, rel: str) -> str:
    return (root / rel).read_bytes().decode('latin-1')


def code_digest(root: Path, files: list[str]) -> str:
    """sha256 of the sources' code with comments blanked: a comment edit keeps it."""
    from mcm2tool.cxx_decls import blank
    h = hashlib.sha256()
    for rel in files:
        code, _ = blank(read_source(root, rel))
        h.update(rel.encode() + b'\0' + '\n'.join(line.rstrip() for line in code).encode('latin-1'))
    return h.hexdigest()


def data_member_names(sd: SourceDecls, cls: ClassDef) -> list[str]:
    """Data member names CodeView lists for `cls`, in order (anonymous unions flattened)."""
    names = []
    for decl in sd.decls:
        if decl.kind != 'data' or decl.owner is None:
            continue
        if decl.owner is cls or (decl.owner.anonymous and decl.owner.named_owner is cls):
            names.extend(decl.names)
    return names


def definitions(model: LayoutModel, root: Path, files: list[str]) -> list[dict]:
    """Every class defined in `files`, with the layout it binds to (or why none)."""
    out = []
    for rel in files:
        sd = scan(read_source(root, rel))
        for cls in sd.classes:
            if cls.anonymous:
                continue
            row = {'file': rel, 'line': cls.head_line, 'name': cls.qualified, 'kind': cls.kind}
            if cls.template:
                names = model.instantiations(cls.qualified)
                row['template'] = True
                row['instantiations'] = [n for n in names if model.visible(n, rel)]
                row['status'] = 'bound' if row['instantiations'] else 'no layout'
            else:
                layout, why = model.resolve(cls.qualified, rel, data_member_names(sd, cls))
                row['status'] = 'bound' if layout is not None else 'no layout'
                if why:
                    row['reason'] = why
                if layout is not None:
                    row['size'] = layout['size']
            out.append(row)
    return out


# --------------------------------------------------------------------------
# Reports
# --------------------------------------------------------------------------

def markdown_layout(layout: dict) -> list[str]:
    lines = [f"### {layout['kind']} {layout['name']} ({layout['size']:#x} bytes)", '']
    for base in layout['bases']:
        where = f"+{base['offset']:#x}" if base.get('offset') is not None else \
            f"virtual (vbptr +{base.get('vbptr_offset', 0):#x}, vbtable[{base.get('vbtable_index')}])"
        lines.append(f"- base `{base['name']}` {where}")
    if layout.get('vfptr') is not None:
        lines.append(f"- vfptr +{layout['vfptr']:#x}")
    if layout['members']:
        lines += ['', '| offset | size | type | member |', '|---|---|---|---|']
        for m in layout['members']:
            bits = f" : {m['bit_length']} (bit {m['bit_position']})" if m.get('bit_length') is not None else ''
            size = f"{m['size']:#x}" if m.get('size') is not None else '?'
            lines.append(f"| +{m['offset']:#x} | {size} | `{m['type']}` | {m['name']}{bits} |")
    virtuals = [m for m in layout['methods'] if m.get('slots')]
    if virtuals:
        lines += ['', '| slot | vtable | method |', '|---|---|---|']
        for m in sorted(virtuals, key=lambda m: (m['slots'][0]['vtable'], m['slots'][0]['slot'])):
            for s in m['slots']:
                lines.append(f"| {s['slot']} | {s['vtable']} | {m['name']}({', '.join(m['params'])}) |")
    if layout['statics']:
        lines += ['', 'static: ' + ', '.join(f"`{s['type']} {s['name']}`" for s in layout['statics'])]
    return lines + ['']


def layout_markdown(model: LayoutModel, only: str | None) -> list[str]:
    """The lines of layout.md: every class defined in src, or the class named `only`."""
    data = model.data
    names = sorted(model.variants)
    defined = {d['name'] for d in data.get('definitions', [])}
    if only:
        names = [n for n in names if n == only or n.split('<', 1)[0] == only or n.endswith('::' + only)]
    lines = ['# Class layouts from VC6 debug types', '',
             f"Generated by tools/layout_report.py from {len(data.get('unit_files', {}))} units "
             f"at {data.get('source_revision', {}).get('commit', '?')}.", '']
    checks = data.get('vtable_check', {})
    slots = sum(c['slots'] for c in checks.values())
    bad = sum(len(c['mismatches']) for c in checks.values())
    lines += [f'vtable cross-check: {slots} slots in {sum(c["vtables"] for c in checks.values())} object '
              f'vtables, {bad} mismatches.', '']
    for name in names:
        if not only and name not in defined:
            continue
        variants = model.variants[name]
        for i, variant in enumerate(variants):
            block = markdown_layout(variant['layout'])
            if len(variants) > 1:
                block[0] += f' (variant {i + 1} of {len(variants)})'
            units = variant['units']
            block.insert(1, '')
            block.insert(2, f"units: {', '.join(units[:6])}{' ...' if len(units) > 6 else ''}")
            lines += block
    return lines


# --------------------------------------------------------------------------
# Annotations: parse the lead of a comment, tie it to a declaration, compare
# --------------------------------------------------------------------------

HEX = r'0[xX][0-9a-fA-F]+'
END = r'(?=$|[\s,;:.)\]/])'
# A bare number is an offset only where tools/style_lint.py reads one (LEADING_OFFSET:
# then the end, `,`, `:`, `;` or two spaces), or before the `)` of a group.
BARE_END = r'(?=$|[,:;)]|\s\s)'
ITEM_PATTERNS = (
    ('range', re.compile(r'\+?\s?(?P<a>' + HEX + r')\s?\.\.\s?\+?(?P<b>' + HEX + r')?' + END)),
    ('size', re.compile(r'(?P<v>' + HEX + r')(?:-byte\b|\s+bytes\b)' + END)),
    ('noff', re.compile(r'(?P<name>[A-Za-z_]\w*)\s?\+\s?(?P<v>' + HEX + r')' + END)),
    ('offset', re.compile(r'\+\s?(?P<v>' + HEX + r')' + END)),
    ('slot', re.compile(r'(?P<vb>vbase\s+vtable\s+)?[Ss]lot\s+(?P<n>\d+)(?:\s?@\s?(?P<at>' + HEX
                        + r'|\d+))?' + END)),
    ('addr', re.compile(r'(?P<v>0[xX](?:00)?[4-6][0-9a-fA-F]{5})' + END)),
    ('bare', re.compile(r'(?P<v>0[xX][0-9a-fA-F]{1,4})' + BARE_END)),
)
SEPARATOR = re.compile(r'[\s,;/]*')
INLINE_SIZE = re.compile(r'\s?\((?P<v>' + HEX + r') bytes\)')
# What a lead can hold, by subject. `Class+0xNN` on a member is its place in a
# Class object only as the first item: after the member's offset it names
# another field (`+0x1  KrustyBike+0x784 finishPosition`).
FIRST_ITEMS = {'member': ('offset', 'bare', 'range', 'noff'), 'method': ('slot', 'addr'),
               'class': ('size', 'noff')}
NEXT_ITEMS = {'member': ('offset', 'size'), 'method': ('slot', 'addr', 'offset', 'bare'),
              'class': ('size', 'noff')}


@dataclass
class Item:
    kind: str
    text: str
    start: int
    end: int
    values: dict
    verdict: str = 'unverifiable'
    computed: str = ''
    reason: str = ''
    note: str = ''                  # for a disagreement: what the number may be about instead


@dataclass
class Subject:
    kind: str                       # member, method, class
    class_name: str                 # the CodeView class whose layout applies
    name: str = ''                  # member or method name
    decl: Decl | None = None
    class_def: ClassDef | None = None
    params: int | None = None
    declared_virtual: bool = False
    code: str = ''                  # the declaration's code (for binding checks)
    via: str = ''                   # member of an anonymous struct with a declarator: that declarator
    template: bool = False
    member_names: list[str] = field(default_factory=list)
    names: list[str] = field(default_factory=list)      # every declarator of a member declaration

    def describe(self) -> str:
        if self.kind == 'class':
            return f'class {self.class_name}'
        return f'{self.kind} {self.class_name}::{self.name}'


@dataclass
class CommentCheck:
    file: str
    line: int
    text: str                       # the comment after '//'
    position: str                   # trailing or block
    subject: Subject
    items: list[Item]
    lead_end: int                   # where the lead stops in `text`
    shape: str                      # lead or inline-size


def parse_lead(text: str, subject_kind: str, array: bool = False,
               pointer: bool = False) -> tuple[list[Item], int]:
    """The annotation items that open `text` for a subject of `subject_kind`, and where they end.

    The lead is a run of items (parenthesised groups included) joined by spaces,
    commas, semicolons or slashes; it stops at the first thing that is not an item
    the subject can carry. A second plain offset on a member counts only when the
    member is an array (element offsets); a size on a pointer member describes the
    object it points to and is text. A method's lead must hold a slot.
    """
    items, lead_end = _lead_items(text, subject_kind, array, pointer)
    if subject_kind == 'method' and not any(i.kind == 'slot' for i in items):
        return [], len(text) - len(text.lstrip())
    return items, lead_end


def _lead_items(text: str, subject_kind: str, array: bool, pointer: bool) -> tuple[list[Item], int]:
    items: list[Item] = []
    pos = len(text) - len(text.lstrip())
    lead_end = pos
    depth = 0
    paren_items = 0
    paren_at = None
    while pos < len(text):
        allowed = FIRST_ITEMS[subject_kind] if not items else NEXT_ITEMS[subject_kind]
        if text[pos] == '(' and depth == 0 and items:
            depth, paren_at, paren_items = 1, pos, 0
            pos += 1
            continue
        if text[pos] == ')' and depth == 1:
            if not paren_items:
                break
            depth = 0
            pos += 1
            lead_end = pos
            sep = SEPARATOR.match(text, pos)
            pos = sep.end()
            continue
        hit = None
        for kind, pattern in ITEM_PATTERNS:
            m = pattern.match(text, pos)
            if m:
                hit = (kind, m)
                break
        if hit is None or hit[0] not in allowed:
            break
        kind, m = hit
        if subject_kind == 'member' and items and kind == 'offset' and not array:
            break
        if subject_kind == 'member' and kind == 'size' and pointer:
            break
        if kind == 'noff' and m.group('name') == 'this':
            kind = 'offset'
        items.append(Item(kind, m.group(0), m.start(), m.end(), {k: v for k, v in m.groupdict().items()}))
        if depth:
            paren_items += 1
        pos = m.end()
        if not depth:
            lead_end = pos
        sep = SEPARATOR.match(text, pos)
        pos = sep.end()
    if depth:       # an unclosed or non-annotation parenthesis: drop what it opened
        items = [i for i in items if i.start < paren_at]
        lead_end = max([i.end for i in items], default=len(text) - len(text.lstrip()))
    return items, lead_end


def _int(value: str | None) -> int | None:
    return int(value, 16) if value and value.lower().startswith('0x') else int(value) if value else None


def _last_starts(member: dict, model: LayoutModel, path: str) -> set[int]:
    """Where the member's last element, and the last field of that element, start."""
    out = set()
    start = member['offset']
    count, elem = member.get('count', 1), member.get('element_size')
    if count > 1 and elem:
        start += (count - 1) * elem
        out.add(start)
    inner = member.get('layout') or (model.lookup(member['element'], path) if member.get('element') else None)
    if inner and inner['members']:
        out.add(start + max(m['offset'] for m in inner['members']))
    return out


def _beyond(item: Item, value: int, layout: dict) -> None:
    if value >= layout['size']:
        item.note = f"beyond the end of {layout['name']} ({layout['size']:#x} bytes): about another object"


def _placement(item: Item, model: LayoutModel, outer: str, inner: str, at: int, path: str,
               suffix: str = '') -> None:
    """Verdict for `outer+at` holding an `inner` object; says what is there when it does not."""
    verdict, computed = model.placement(outer, inner, at, path)
    item.verdict = verdict
    there = model.describe_offset(outer, at, path)
    if verdict == 'unverifiable':
        item.reason = computed + (f' ({outer}+{at:#x} is {there})' if there else '')
    else:
        item.computed = computed + suffix
        if verdict == 'disagree' and there:
            item.note = f'{outer}+{at:#x} is {there}'


def verify_member(items: list[Item], subject: Subject, layout: dict, model: LayoutModel, path: str) -> None:
    members = {}
    for m in layout['members']:
        members.setdefault(m['name'], m)
    member = members.get(subject.name)
    if member is None:
        static = any(s['name'] == subject.name for s in layout.get('statics', []))
        for item in items:
            item.reason = 'static member' if static else f'no member {subject.name} in the layout'
        return
    for index, item in enumerate(items):
        v = item.values
        if index == 0 and item.kind in ('offset', 'bare'):
            value = _int(v['v'])
            other = next((members[n] for n in subject.names[1:]
                          if n in members and members[n]['offset'] == value), None)
            if value == member['offset']:
                item.verdict, item.computed = 'agree', f"+{member['offset']:#x}"
            elif other is not None:         # float x, y, z;  // +0x78 (about z)
                member = other
                item.verdict, item.computed = 'agree', f"+{value:#x} ({other['name']})"
            elif item.kind == 'bare':
                item.computed = f"+{member['offset']:#x}"
                item.reason = 'a bare number other than the offset (a value?)'
            else:
                item.verdict, item.computed = 'disagree', f"+{member['offset']:#x}"
                _beyond(item, value, layout)
            continue
        offset, size = member['offset'], member.get('size')
        count, elem = member.get('count', 1), member.get('element_size')
        last = offset + max(size or 1, 1) - 1
        if item.kind == 'offset':                       # array element offsets
            value = _int(v['v'])
            item.computed = f'elements +{offset:#x} step {elem:#x} x{count}' if elem else f'+{offset:#x}'
            ok = elem and (value - offset) % elem == 0 and 0 <= (value - offset) // elem < count
            item.verdict = 'agree' if ok else 'disagree'
        elif item.kind == 'range':
            a, b = _int(v['a']), _int(v.get('b'))
            item.computed = f'+{offset:#x}..+{last:#x}'
            if a == offset and (b is None or b in {last, last + 1} | _last_starts(member, model, path)):
                item.verdict = 'agree'
            elif (a < offset and (b is None or b >= offset)) or (a == offset and last < b < layout['size']):
                item.reason = 'a range over several members'
            else:
                item.verdict = 'disagree'
                _beyond(item, a, layout)
        elif item.kind == 'size':
            value = _int(v['v'])
            if size is None:
                item.reason = 'no size for the member type'
                continue
            item.computed = f'{size:#x} bytes' + (f', elements {elem:#x}' if count > 1 and elem else '')
            item.verdict = 'agree' if value == size or (count > 1 and value == elem) else 'disagree'
        elif item.kind == 'noff':
            _placement(item, model, v['name'], layout['name'], _int(v['v']) - offset, path,
                       f' (member +{offset:#x})')
        else:
            item.reason = f'{item.kind} on a data member'


def verify_method(items: list[Item], subject: Subject, layout: dict, by_va, lines_of_subject: str) -> None:
    from tools.strip_address_comments import bound_to
    methods = [m for m in layout['methods'] if m['name'] == subject.name]
    virtual = [m for m in methods if m.get('slots')]
    if subject.params is not None and len(virtual) > 1:
        virtual = [m for m in virtual if len(m['params']) == subject.params] or virtual
    agreed_slot = None
    for item in items:
        v = item.values
        if item.kind == 'addr':
            va = int(v['v'], 16)
            item.computed = 'bound' if bound_to(va, lines_of_subject, by_va) else 'not bound'
            if item.computed == 'bound':
                item.verdict = 'agree'
            else:
                item.reason = 'no binding holds the address for this declaration'
            continue
        if not methods:
            item.reason = f'no method {subject.name} in the layout'
            continue
        if not virtual:
            item.reason = 'not a virtual method'
            continue
        if len(virtual) > 1:
            item.reason = f'{len(virtual)} virtual overloads of {subject.name}'
            continue
        slots = virtual[0]['slots']
        if not slots:
            item.reason = 'no slot found for the method'
            continue
        if item.kind == 'slot':
            n = int(v['n'])
            at = _int(v.get('at')) if v.get('at') else None
            if v.get('vb'):
                pool = [s for s in slots if s['vbase']]
            elif at is not None:
                pool = [s for s in slots if not s['vbase'] and s['offset'] == at]
            else:
                pool = slots
            numbers = sorted({s['slot'] for s in pool})
            item.computed = ', '.join(f"slot {s['slot']} ({s['vtable']})" for s in pool) or 'no such vtable'
            if not pool:
                item.verdict = 'disagree'
            elif len(numbers) == 1:
                item.verdict = 'agree' if numbers[0] == n else 'disagree'
                agreed_slot = n if item.verdict == 'agree' else None
            elif n in numbers:
                item.reason = 'the method has different slots in several vtables'
            else:
                item.verdict = 'disagree'
        elif item.kind in ('offset', 'bare'):
            value = _int(v['v'])
            if agreed_slot is None:
                item.reason = 'a vtable offset without a verified slot'
                continue
            item.computed = f'+{4 * agreed_slot:#x}'
            item.verdict = 'agree' if value == 4 * agreed_slot else 'disagree'
        else:
            item.reason = f'{item.kind} on a method'


def verify_class(items: list[Item], subject: Subject, layout: dict, model: LayoutModel, path: str) -> None:
    for item in items:
        v = item.values
        if item.kind == 'size':
            item.computed = f"{layout['size']:#x} bytes"
            item.verdict = 'agree' if _int(v['v']) == layout['size'] else 'disagree'
        elif item.kind == 'noff':
            _placement(item, model, v['name'], layout['name'], _int(v['v']), path)
        else:
            item.reason = f'{item.kind} on a class'


def decl_code(sd: SourceDecls, decl: Decl) -> str:
    return ' '.join(sd.lines[i - 1].split('//', 1)[0].strip() for i in range(decl.first_line, decl.last_line + 1)
                    if 0 < i <= len(sd.lines))


def subject_for(sd: SourceDecls, decl: Decl) -> Subject | None:
    """What a comment on `decl` can annotate, and which layout applies."""
    code = decl_code(sd, decl)
    if decl.kind == 'class' and decl.class_def is not None and not decl.class_def.anonymous:
        cls = decl.class_def
        return Subject('class', cls.qualified, decl=decl, class_def=cls, code=code, template=cls.template,
                       member_names=data_member_names(sd, cls))
    if decl.kind in ('data', 'static') and decl.owner is not None and decl.names:
        owner = decl.owner.named_owner
        via = ''
        if owner is not None and owner.anonymous:      # struct {...} name; its members
            via = owner.declarators[0]
            owner = owner.parent
        if owner is None:
            return None
        return Subject('member', owner.qualified, decl.names[0], decl, owner, code=code, via=via,
                       template=owner.template, member_names=data_member_names(sd, owner),
                       names=list(decl.names))
    if decl.kind == 'method' and decl.owner is not None and decl.names:
        owner = decl.owner.named_owner
        if owner is None:
            return None
        return Subject('method', owner.qualified, decl.names[0], decl, owner, decl.params, decl.virtual, code,
                       template=owner.template, member_names=data_member_names(sd, owner))
    if decl.kind == 'method-def' and decl.names:
        return Subject('method', decl.qualifier, decl.names[0], decl, None, decl.params, False, code)
    return None


def comment_subjects(sd: SourceDecls) -> list[tuple[int, str, Decl]]:
    """(line, 'trailing'|'block', declaration) for every comment that can annotate one."""
    out = []
    comments = sd.comments
    for line, comment in sorted(comments.items()):
        if comment.trailing:
            ending = [d for d in sd.decls if d.last_line == line and d.kind != 'function']
            starting = [d for d in sd.decls if d.first_line == line and d.kind != 'function']
            decl = (ending or starting or [None])[0]
            if decl is not None:
                out.append((line, 'trailing', decl))
            continue
        previous = comments.get(line - 1)
        if previous is not None and not previous.trailing:
            continue        # not the first line of its block
        end = line
        while end + 1 in comments and not comments[end + 1].trailing:
            end += 1
        following = [d for d in sd.decls if d.first_line == end + 1 and d.kind != 'function']
        if following:
            out.append((line, 'block', following[0]))
    return out


def check_source(rel: str, text: str, model: LayoutModel, by_va, sd: SourceDecls | None = None) -> list[CommentCheck]:
    """The annotations of one source file's comments, each compared with the layout."""
    sd = sd or scan(text)
    out = []
    for line, position, decl in comment_subjects(sd):
        subject = subject_for(sd, decl)
        if subject is None:
            continue
        comment = sd.comments[line].text
        layouts, why = subject_layouts(subject, model, rel)
        member = None
        if subject.kind == 'member' and layouts:
            member = next((m for m in layouts[0]['members'] if m['name'] == subject.name), None)
        array = bool(member and member.get('count', 1) > 1)
        pointer = bool(member and (member['type'].endswith('*') or '(*)' in member['type']))
        items, lead_end = parse_lead(comment, subject.kind, array, pointer)
        shape = 'lead'
        if not items and subject.kind == 'class':
            m = INLINE_SIZE.search(comment)
            if m:
                items = [Item('size', m.group(0), m.start(), m.end(), {'v': m.group('v')})]
                lead_end = m.end()
                shape = 'inline-size'
        if not items:
            continue
        if not layouts:
            for item in items:
                item.reason = why
        else:
            verdicts = []
            for layout in layouts:
                trial = [Item(i.kind, i.text, i.start, i.end, dict(i.values)) for i in items]
                verify(trial, subject, layout, model, rel, by_va)
                verdicts.append(trial)
            for index, item in enumerate(items):
                seen = {(t[index].verdict, t[index].computed, t[index].reason) for t in verdicts}
                if len(seen) == 1:
                    done = verdicts[0][index]
                    item.verdict, item.computed, item.reason, item.note = \
                        done.verdict, done.computed, done.reason, done.note
                else:
                    item.reason = 'the template instantiations differ'
        out.append(CommentCheck(rel, line, comment, position, subject, items, lead_end, shape))
    return out


def subject_layouts(subject: Subject, model: LayoutModel, rel: str) -> tuple[list[dict], str]:
    """The layout(s) a subject is checked against: one, or every instantiation of a template."""
    if subject.template:
        names = [n for n in model.instantiations(subject.class_name) if model.visible(n, rel)]
        layouts = [layout for n in names for layout in model.visible(n, rel)]
        return layouts, '' if layouts else 'no instantiation of the template'
    layout, why = model.resolve(subject.class_name, rel, subject.member_names or None)
    if layout is None:
        return [], why
    if subject.via:
        member = next((m for m in layout['members'] if m['name'] == subject.via), None)
        if member is None or 'layout' not in member:
            return [], f'no layout of the unnamed struct {subject.via}'
        return [member['layout']], ''
    return [layout], ''


def verify(items: list[Item], subject: Subject, layout: dict, model: LayoutModel, rel: str, by_va) -> None:
    if subject.kind == 'member':
        verify_member(items, subject, layout, model, rel)
    elif subject.kind == 'method':
        verify_method(items, subject, layout, by_va, subject.code)
    else:
        verify_class(items, subject, layout, model, rel)


def check_tree(model: LayoutModel, root: Path, files: list[str], only: str | None = None) -> list[CommentCheck]:
    from tools.strip_address_comments import load_bindings
    by_va = load_bindings(root)
    out = []
    for rel in files:
        for check in check_source(rel, read_source(root, rel), model, by_va):
            if only and check.subject.class_name != only and not check.subject.class_name.endswith('::' + only):
                continue
            out.append(check)
    return out


def check_rows(checks: list[CommentCheck]) -> list[dict]:
    rows = []
    for c in checks:
        for item in c.items:
            rows.append({'file': c.file, 'line': c.line, 'comment': c.text.strip(), 'position': c.position,
                         'subject': c.subject.describe(), 'kind': item.kind, 'written': item.text,
                         'computed': item.computed, 'verdict': item.verdict, 'reason': item.reason,
                         'note': item.note})
    return rows


def check_summary(rows: list[dict]) -> dict:
    summary: dict = {'annotations': len(rows), 'comments': len({(r['file'], r['line']) for r in rows})}
    for key in ('verdict', 'kind'):
        counts: dict[str, int] = {}
        for r in rows:
            counts[r[key]] = counts.get(r[key], 0) + 1
        summary['by_' + key] = dict(sorted(counts.items()))
    reasons: dict[str, int] = {}
    for r in rows:
        if r['verdict'] == 'unverifiable':
            reason = re.sub(r'\b[A-Z]\w*(::\w+)*\b|\b\d+\b', 'X', r['reason'].split(' (')[0])
            reasons[reason] = reasons.get(reason, 0) + 1
    summary['unverifiable_reasons'] = dict(sorted(reasons.items(), key=lambda kv: -kv[1]))
    return summary


def _row(r: dict, note: str) -> str:
    comment = r['comment'].replace('|', '\\|')
    return (f"| {r['file']}:{r['line']} | {r['subject']} | `{comment[:120]}` | {r['written']} | "
            f"{r['computed']} | {note} |")


def summary_line(summary: dict) -> str:
    verdicts = ', '.join(f'{v} {k}' for k, v in summary['by_verdict'].items())
    return f"{summary['comments']} comments, {summary['annotations']} annotations" + (f': {verdicts}' if verdicts else '')


def write_check_reports(rows: list[dict], out: Path) -> dict:
    summary = check_summary(rows)
    out.mkdir(parents=True, exist_ok=True)
    (out / 'check.json').write_text(json.dumps({'summary': summary, 'annotations': rows}, indent=1) + '\n',
                                    encoding='utf-8')
    lines = ['# Offset and slot annotations against the VC6 layouts', '',
             'Generated by `tools/layout_report.py --check`.', '',
             summary_line(summary) + '.', '',
             '| kind | annotations |', '|---|---|']
    lines += [f'| {k} | {v} |' for k, v in summary['by_kind'].items()]
    lines += ['', '## Disagreements', '',
              'A wrong comment, a wrong declaration, or a comment about a different object.', '',
              '| file:line | subject | comment | written | computed | note |', '|---|---|---|---|---|---|']
    lines += [_row(r, r['note']) for r in rows if r['verdict'] == 'disagree']
    lines += ['', '## Bare numbers other than the offset', '',
              'A bare `0xNN` opening a member comment that is not the offset: a value, or a wrong offset.', '',
              '| file:line | subject | comment | written | computed | note |', '|---|---|---|---|---|---|']
    lines += [_row(r, '') for r in rows if r['reason'].startswith('a bare number')]
    lines += ['', '## Unverifiable, by reason', '', '| reason | annotations |', '|---|---|']
    lines += [f'| {k} | {v} |' for k, v in summary['unverifiable_reasons'].items()]
    (out / 'check.md').write_text('\n'.join(lines) + '\n', encoding='utf-8')
    return summary


# --------------------------------------------------------------------------
# Main
# --------------------------------------------------------------------------

def source_revision(root: Path) -> dict:
    from tools.build_game import source_revision as revision
    return revision(root)


def build_model(vc6: Path, jobs: int, out: Path, root: Path = ROOT) -> LayoutModel:
    rows = build_objects(vc6, jobs, out, root)
    failed = {unit: row['error'] for unit, row in rows.items() if row.get('error')}
    variants, checks = merge_units(rows)
    files = tracked_sources(root)
    data = {
        'schema': SCHEMA,
        'source_revision': source_revision(root),
        'code_sha256': code_digest(root, files),
        'units': {unit: {'object': row['object'], 'classes': row.get('classes', 0), 'error': row.get('error')}
                  for unit, row in rows.items()},
        'unit_files': {unit: row['files'] for unit, row in rows.items() if not row.get('error')},
        'classes': variants,
        'vtable_check': checks,
        'failed_units': failed,
    }
    model = LayoutModel(data)
    data['definitions'] = definitions(model, root, files)
    return model


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('--class', dest='only', help='only this class (qualified name)')
    parser.add_argument('--check', action='store_true', help='compare the source annotations with the layouts')
    parser.add_argument('--file', action='append', default=[], help='with --check: only this source (repeatable)')
    parser.add_argument('--json', action='store_true', help='print the JSON report')
    parser.add_argument('--layout', type=Path, help='a saved layout.json (skips compiling)')
    parser.add_argument('--out', type=Path, default=OUT_DIR)
    parser.add_argument('--jobs', '-j', type=int, default=3)
    parser.add_argument('--vc6-root', type=Path, default=os.environ.get('VC6_ROOT'))
    args = parser.parse_args(argv)
    out = args.out
    if args.layout:
        model = load_model(args.layout)
    else:
        if not args.vc6_root:
            print('set VC6_ROOT, pass --vc6-root, or give --layout work/layout/layout.json', file=sys.stderr)
            return 2
        try:
            model = build_model(args.vc6_root.resolve(), max(1, args.jobs), out)
        except (ValueError, OSError) as exc:
            print(f'layout build failed: {exc}', file=sys.stderr)
            return 2
        save_model(out / 'layout.json', model.data)
        lines = layout_markdown(model, None)
        (out / 'layout.md').write_text('\n'.join(lines) + '\n', encoding='utf-8')
    data = model.data
    files = tracked_sources(ROOT)
    if data.get('code_sha256') and data['code_sha256'] != code_digest(ROOT, files):
        print('note: the code changed since the layouts were built; rerun without --layout', file=sys.stderr)
    if data.get('failed_units'):
        print(f"warning: {len(data['failed_units'])} units failed to compile: "
              + ', '.join(sorted(data['failed_units'])[:5]), file=sys.stderr)
    if args.check:
        chosen = [f for f in files if not args.file or f in {Path(p).as_posix() for p in args.file}]
        rows = check_rows(check_tree(model, ROOT, chosen, args.only))
        whole_tree = not args.file and not args.only     # a filtered run only prints
        summary = write_check_reports(rows, out) if whole_tree else check_summary(rows)
        if args.json:
            print(json.dumps({'summary': summary, 'annotations': rows}, indent=1))
        else:
            print(summary_line(summary))
            for r in rows:
                if r['verdict'] == 'disagree':
                    note = f"; {r['note']}" if r['note'] else ''
                    print(f"  {r['file']}:{r['line']}: {r['written']!r} != {r['computed']}  "
                          f"({r['subject']}{note})")
            if whole_tree:
                print(f'report: {out / "check.md"}')
        return 0
    defined = data.get('definitions', [])
    bound = sum(1 for d in defined if d['status'] == 'bound')
    checks = data.get('vtable_check', {})
    if args.only:
        lines = layout_markdown(model, args.only)
        print('\n'.join(lines))
        if args.json:
            print(json.dumps({n: model.variants.get(n) for n in model.variants
                              if n == args.only or n.split('<', 1)[0] == args.only}, indent=1))
        return 0
    print(f"{len(model.variants)} class records from {len(data.get('unit_files', {}))} units; "
          f"{bound} of {len(defined)} src definitions bound to a layout")
    print(f"vtable cross-check: {sum(c['slots'] for c in checks.values())} slots, "
          f"{sum(len(c['mismatches']) for c in checks.values())} mismatches")
    print(f'reports: {out / "layout.json"}, {out / "layout.md"}')
    return 0


if __name__ == '__main__':
    sys.exit(main())
