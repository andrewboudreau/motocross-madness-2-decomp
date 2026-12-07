"""tools/objproof.py: object normalisation, verdicts, unit selection and tree copies."""
from __future__ import annotations

import contextlib
import io
import json
import os
import struct
import subprocess
import tempfile
import unittest
from pathlib import Path
from unittest import mock

from tools import objproof
from tools.objproof import Tree, affected_units, changed_between, classify

ROOT = Path(__file__).resolve().parents[1]

TEXT = 0x60501020        # code, COMDAT, align 16, execute/read
DATA = 0xC0301040        # initialised data, COMDAT, align 4, read/write
XDATA = 0x40301040       # initialised data, COMDAT, align 4, read
BSS = 0xC0300080         # uninitialised data, align 4, read/write
DIR32, REL32 = 0x6, 0x14


class Obj:
    """A minimal i386 COFF writer; every section gets VC6's section symbol and aux record."""

    def __init__(self):
        self.sections = []       # [name, data, flags, size, selection, parent]
        self.symbols = []        # [name, value, section, type, class, aux]
        self.relocations = []    # (section, offset, symbol index or name, type)
        self.count = 0
        self.section_symbol = {}

    def _add(self, name, value, section, type_, cls, aux=None):
        index = self.count
        self.symbols.append([name, value, section, type_, cls, aux])
        self.count += 1 + (aux is not None)
        return index

    def section(self, name, data=b'', flags=TEXT, *, size=None, selection=2, parent=0):
        self.sections.append([name, data, flags, len(data) if size is None else size, selection, parent])
        number = len(self.sections)
        self.section_symbol[number] = self._add(name, 0, number, 0, 3, aux=number)
        return number

    def symbol(self, name, section, value=0, type_=0x20, cls=2):
        return self._add(name, value, section, type_, cls)

    def reloc(self, section, offset, target, type_=DIR32):
        self.relocations.append((section, offset, target, type_))

    def index(self, target):
        if isinstance(target, int):
            return target
        return next(i for i, (n, _, s, _, c, aux) in self._indexed() if n == target and aux is None)

    def _indexed(self):
        i = 0
        for row in self.symbols:
            yield i, row
            i += 1 + (row[5] is not None)

    def build(self, timestamp=0) -> bytes:
        strings = bytearray(4)

        def name8(name):
            raw = name.encode('latin-1')
            if len(raw) <= 8:
                return raw.ljust(8, b'\0')
            strings.extend(raw + b'\0')
            return struct.pack('<II', 0, len(strings) - len(raw) - 1)

        relocs = {n: [r for r in self.relocations if r[0] == n] for n in range(1, len(self.sections) + 1)}
        pos = 20 + 40 * len(self.sections)
        headers, payload = bytearray(), bytearray()
        for n, (name, data, flags, size, _, _) in enumerate(self.sections, 1):
            assert len(name) <= 8
            raw_ptr = 0 if flags & 0x80 else pos
            if not flags & 0x80:
                payload += data
                pos += len(data)
            reloc_ptr = pos if relocs[n] else 0
            for _, offset, target, type_ in relocs[n]:
                payload += struct.pack('<IIH', offset, self.index(target), type_)
                pos += 10
            headers += struct.pack('<8sIIIIIIHHI', name8(name), 0, 0, size, raw_ptr, reloc_ptr, 0,
                                   len(relocs[n]), 0, flags)
        table = bytearray()
        for name, value, section, type_, cls, aux in self.symbols:
            table += name8(name) + struct.pack('<IhHBB', value, section, type_, cls, aux is not None)
            if aux is not None:
                _, _, flags, size, selection, parent = self.sections[aux - 1]
                comdat = selection if flags & 0x1000 else 0
                table += struct.pack('<IHHIHB3x', size, len(relocs[aux]), 0, 0, parent, comdat)
        struct.pack_into('<I', strings, 0, len(strings))
        header = struct.pack('<HHIIIHH', 0x14c, len(self.sections), timestamp, pos, self.count, 0, 0)
        return header + bytes(headers) + bytes(payload) + bytes(table) + bytes(strings)


def unit(*, timestamp=0, root='', literal='GJMI', helper='?Helper@@YAHXZ', helper_first=True,
         bss=(('_s_a', 0), ('_s_b', 4)), body=b'\x55\x8b\xec', rtti='Foo', label=100, table=200,
         label_in_main=True) -> bytes:
    """A small object shaped like VC6 /O2 output: two COMDAT functions, a __FILE__ literal,
    .bss statics, an RTTI type descriptor and an EH table in an associative section."""
    o = Obj()
    main_code = body + b'\xe8\0\0\0\0' + b'\xa1\0\0\0\0' + b'\x68\0\0\0\0' + b'\xb8\0\0\0\0' + b'\x5d\xc3'

    def add_helper():
        number = o.section('.text', b'\x33\xc0\xc3\x90')
        o.symbol(helper, number, cls=3)
        return number

    def add_main():
        number = o.section('.text', main_code)
        o.symbol('?Main@@YAHXZ', number)
        return number

    first = add_helper() if helper_first else add_main()
    second = add_main() if helper_first else add_helper()
    main_section, helper_section = (second, first) if helper_first else (first, second)
    text = (root.replace('/', '\\') + '\\src\\a.cpp').encode('latin-1') + b'\0'
    literal_section = o.section('.data', text, DATA)
    o.symbol(f'??_C@_0{len(text):X}@{literal}@?$AA@', literal_section, type_=0, cls=2)
    bss_section = o.section('.bss', flags=BSS, size=8)
    for name, offset in bss:
        o.symbol(name, bss_section, offset, type_=0, cls=3)
    spelled = b'.?AV' + rtti.encode() + b'@@\0'
    rtti_section = o.section('.data', b'\0' * 8 + spelled, DATA)
    o.symbol(f'??_R0?AV{rtti}@@@8', rtti_section, type_=0, cls=2)
    type_info = o.symbol('??_7type_info@@6B@', 0, type_=0, cls=2)
    o.reloc(rtti_section, 0, type_info)
    xdata = o.section('.xdata$x', b'\xff\xff\xff\xff' + b'\0' * 12, XDATA, selection=5, parent=main_section)
    o.symbol(f'$T{table}', xdata, type_=0, cls=3)
    o.symbol(f'$L{label}', main_section if label_in_main else helper_section, len(body), type_=0, cls=6)
    o.reloc(main_section, len(body) + 1, helper, REL32)
    o.reloc(main_section, len(body) + 6, bss[0][0])
    o.reloc(main_section, len(body) + 11, f'??_C@_0{len(text):X}@{literal}@?$AA@')
    o.reloc(main_section, len(body) + 16, f'$T{table}')
    return o.build(timestamp)


class Objects(unittest.TestCase):
    def setUp(self):
        td = tempfile.TemporaryDirectory()
        self.addCleanup(td.cleanup)
        self.dir = Path(td.name)
        self.count = 0

    def obj(self, **kwargs) -> Path:
        self.count += 1
        path = self.dir / f'{self.count}.obj'
        path.write_bytes(unit(**kwargs))
        return path


class ClassifyTests(Objects):
    def test_timestamp_alone_is_identical(self):
        self.assertEqual(classify(self.obj(timestamp=1), self.obj(timestamp=2)).verdict, 'IDENTICAL')

    def test_tree_root_and_literal_name_are_normalised(self):
        a, b = self.dir / 'tree-a', self.dir / 'tree-b'
        old = self.obj(root=str(a.resolve()), literal='GJMI')
        new = self.obj(root=str(b.resolve()), literal='PDMB')
        self.assertEqual(classify(old, new, (a,), (b,)).verdict, 'IDENTICAL')
        result = classify(old, new)
        self.assertEqual(result.verdict, 'CHANGED')
        self.assertTrue(any('??_C@_0' in line for line in result.details), result.details)

    def test_compiler_numbering_and_anonymous_namespaces_are_normalised(self):
        old = self.obj(label=100, table=200, bss=(('?s_a@?A0x1234abcd@@3HA', 0), ('_s_b', 4)))
        new = self.obj(label=555, table=777, bss=(('?s_a@?A0x9999ffff@@3HA', 0), ('_s_b', 4)))
        self.assertEqual(classify(old, new).verdict, 'IDENTICAL')

    def test_labels_are_named_by_their_function(self):
        result = classify(self.obj(label_in_main=True), self.obj(label_in_main=False))
        self.assertEqual(result.verdict, 'CHANGED')

    def test_rename_needs_a_map(self):
        old, new = self.obj(helper='?Helper@@YAHXZ'), self.obj(helper='?Assist@@YAHXZ')
        result = classify(old, new)
        self.assertEqual(result.verdict, 'CHANGED')
        self.assertEqual(result.proposed, {'?Helper@@YAHXZ': '?Assist@@YAHXZ'})
        self.assertIn('symbols only in old (1): ?Helper@@YAHXZ', result.details)
        mapped = classify(old, new, mapping={'?Helper@@YAHXZ': '?Assist@@YAHXZ'})
        self.assertEqual((mapped.verdict, mapped.relaxations), ('NAME-ONLY', ['names']))
        inferred = classify(old, new, infer=True)
        self.assertEqual((inferred.verdict, inferred.renames), ('NAME-ONLY', {'?Helper@@YAHXZ': '?Assist@@YAHXZ'}))

    def test_class_rename_covers_the_rtti_name_string(self):
        old, new = self.obj(rtti='Foo'), self.obj(rtti='Panel')
        self.assertEqual(classify(old, new).verdict, 'CHANGED')
        self.assertEqual(classify(old, new, mapping={'Foo@@': 'Panel@@'}).verdict, 'NAME-ONLY')

    def test_comdat_order(self):
        result = classify(self.obj(helper_first=True), self.obj(helper_first=False))
        self.assertEqual((result.verdict, result.relaxations), ('COMDAT-ORDER', ['comdat']))

    def test_bss_order_and_a_renamed_static_that_moved(self):
        old = self.obj(bss=(('_s_a', 0), ('_s_b', 4)))
        self.assertEqual(classify(old, self.obj(bss=(('_s_a', 4), ('_s_b', 0)))).verdict, 'BSS-ORDER')
        moved = self.obj(bss=(('_s_c', 4), ('_s_b', 0)))
        result = classify(old, moved, mapping={'_s_a': '_s_c'})
        self.assertEqual((result.verdict, result.relaxations), ('BSS-ORDER', ['names', 'bss']))
        self.assertEqual(classify(old, moved).proposed, {'_s_a': '_s_c'})

    def test_code_change_names_the_function(self):
        result = classify(self.obj(body=b'\x55\x8b\xec'), self.obj(body=b'\x55\x8b\xed'))
        self.assertEqual(result.verdict, 'CHANGED')
        self.assertIn('?Main@@YAHXZ (.text): 1 bytes differ from +0x2', result.details)

    def test_map_file_and_compare_command(self):
        old, new = self.obj(helper='?Helper@@YAHXZ'), self.obj(helper='?Assist@@YAHXZ')
        mapping = self.dir / 'map.json'
        mapping.write_text(json.dumps({'?Helper@@YAHXZ': '?Assist@@YAHXZ'}))
        written = self.dir / 'written.json'

        def run(*argv):
            out = io.StringIO()
            with contextlib.redirect_stdout(out):
                code = objproof.main(['--compare', str(old), str(new), *argv])
            return code, out.getvalue()

        code, out = run('--json', '--write-map', str(written))
        self.assertEqual((code, json.loads(out)['units'][0]['verdict']), (1, 'CHANGED'))
        self.assertEqual(json.loads(written.read_text()), {'?Helper@@YAHXZ': '?Assist@@YAHXZ'})
        self.assertEqual(run('--map', str(mapping))[0], 0)
        self.assertEqual(run('--infer-map')[0], 0)
        self.assertEqual(run('--infer-map', '--accept', 'IDENTICAL')[0], 1)
        bad = self.dir / 'bad.json'
        bad.write_text('["not", "a", "map"]')
        with contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
            run('--map', str(bad))


class UnitSelectionTests(unittest.TestCase):
    def tree(self, label, files, spec=None):
        root = self.base / label
        for name, text in files.items():
            (root / name).parent.mkdir(parents=True, exist_ok=True)
            (root / name).write_text(text)
        return Tree(label, root.resolve(), spec or {'includes': ['src/inc']}, unit_flags={})

    def setUp(self):
        td = tempfile.TemporaryDirectory()
        self.addCleanup(td.cleanup)
        self.base = Path(td.name)
        self.files = {'src/a.cpp': '#include "a.h"\n', 'src/a.h': '#include <shared.h>\n',
                      'src/inc/shared.h': 'int shared;\n', 'src/b.cpp': 'int b;\n',
                      'src/c.cpp': '#include "shared.h"\n', 'src/README.md': 'notes\n'}

    def test_header_change_selects_its_includers(self):
        old = self.tree('old', self.files)
        new = self.tree('new', dict(self.files, **{'src/inc/shared.h': 'int shared; // c\n',
                                                   'src/README.md': 'more notes\n'}))
        changed = changed_between(old.root, new.root)
        self.assertEqual(changed, ['src/README.md', 'src/inc/shared.h'])
        self.assertEqual(affected_units(old, new, ['src'], changed),
                         {'src/a.cpp': ['includes src/inc/shared.h'], 'src/c.cpp': ['includes src/inc/shared.h']})

    def test_new_unit_and_build_settings(self):
        old = self.tree('old', self.files)
        new = self.tree('new', dict(self.files, **{'src/d.cpp': 'int d;\n'}),
                        {'includes': ['src/inc'], 'profile': 'vc6_o2_g6_mt'})
        new.unit_flags = {(new.root / 'src/b.cpp').resolve(): ('/Oy-',)}
        units = affected_units(old, new, ['src'], changed_between(old.root, new.root))
        self.assertEqual(sorted(units), ['src/a.cpp', 'src/b.cpp', 'src/c.cpp', 'src/d.cpp'])
        self.assertEqual(units['src/d.cpp'], ['changed', 'build profile changed'])
        self.assertEqual(units['src/b.cpp'], ['build profile changed', 'compile flags changed'])


class TreeCopyTests(unittest.TestCase):
    def test_export_and_mirror_take_the_copied_roots_only(self):
        with tempfile.TemporaryDirectory() as td:
            repo = Path(td) / 'repo'
            files = {'src/a.cpp': 'int a;\n', 'config/game_build.json': '{}\n', 'docs/x.md': 'x\n',
                     '.gitignore': '*.obj\n'}
            for name, text in files.items():
                (repo / name).parent.mkdir(parents=True, exist_ok=True)
                (repo / name).write_text(text)
            git = ['git', '-c', 'user.name=t', '-c', 'user.email=t@example.invalid', '-c', 'core.autocrlf=false']
            for args in (('init', '-q'), ('add', '.'), ('commit', '-q', '-m', 'base')):
                subprocess.run([*git, *args], cwd=repo, check=True, capture_output=True)
            (repo / 'src/a.cpp').write_text('int a; // edited\n')
            (repo / 'src/new.h').write_text('int n;\n')
            (repo / 'src/skip.obj').write_text('ignored\n')
            old, new = Path(td) / 'old', Path(td) / 'new'
            with mock.patch.object(objproof, 'ROOT', repo):
                objproof.export_rev('HEAD', old)
                objproof.mirror_worktree(new)

            def listing(root):
                return sorted(p.relative_to(root).as_posix() for p in root.rglob('*') if p.is_file())
            self.assertEqual(listing(old), ['config/game_build.json', 'src/a.cpp'])
            self.assertEqual(listing(new), ['config/game_build.json', 'src/a.cpp', 'src/new.h'])
            self.assertEqual((old / 'src/a.cpp').read_bytes().replace(b'\r\n', b'\n'), b'int a;\n')
            self.assertEqual(changed_between(old, new), ['src/a.cpp', 'src/new.h'])


PROBE = '''// objproof end-to-end probe
typedef int (*Compare)(const void*, const void*);
extern void Sort(void* base, unsigned count, unsigned size, Compare compare);

static int s_calls;

static int CompareFirst(const void* a, const void* b) {
    int left = *(const int*)a;
    int right = *(const int*)b;
    return left - right;
}

const char* SourceName() { return __FILE__; }

void SortValues(int* values, unsigned count) {
    ++s_calls;
    Sort(values, count, sizeof(int), CompareFirst);
}
'''


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT'), 'requires authentic VC6')
class Vc6ProofTests(unittest.TestCase):
    def test_local_rename_is_identical_and_static_rename_is_name_only(self):
        variants = {
            't0': PROBE,
            # comments, layout and a local variable's name do not reach the object
            't1': PROBE.replace('left', 'first').replace('right', 'second')
                       .replace('    ++s_calls;', '    /* count the calls */\n    ++s_calls;'),
            't2': PROBE.replace('CompareFirst', 'CompareAscending'),
        }
        with tempfile.TemporaryDirectory() as td:
            objects = {}
            for label, text in variants.items():
                root = (Path(td) / label).resolve()
                (root / 'src').mkdir(parents=True)
                (root / 'src/probe.cpp').write_text(text)
                tree = Tree(label, root, {'includes': []}, unit_flags={})
                obj = Path(td) / 'obj' / f'{label}.obj'
                self.assertIsNone(objproof.compile_unit(tree, 'src/probe.cpp', obj, os.environ['VC6_ROOT']))
                objects[label] = (obj, root)

            def verdict(new, **kwargs):
                (a, ra), (b, rb) = objects['t0'], objects[new]
                return classify(a, b, (ra,), (rb,), **kwargs)

            self.assertEqual(verdict('t1').verdict, 'IDENTICAL')
            renamed = {'?CompareFirst@@YAHPBX0@Z': '?CompareAscending@@YAHPBX0@Z'}
            changed = verdict('t2')
            self.assertEqual((changed.verdict, changed.proposed), ('CHANGED', renamed))
            self.assertEqual(verdict('t2', mapping=renamed).verdict, 'NAME-ONLY')


if __name__ == '__main__':
    unittest.main()
