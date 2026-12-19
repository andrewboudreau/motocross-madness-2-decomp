"""VC6 SP3 /O2 COMDAT order: RTTI groups, vtables and vtordisp thunks (docs/compiler/COMDAT_ORDER.md).

Compiles scratch copies of tests/fixtures/vc6_comdat_order.cpp with authentic VC6 under the
tracer of mcm2tool/vc6_trace.py, which reads the front end's class keys (record & 0x3fff).
The keys depend on the scratch path, so the tests check the order against the traced keys
and check key differences, never absolute keys.
"""
import os
from pathlib import Path
import re
import tempfile
import unittest

from mcm2tool.coff import CoffObject
from tools import comdat_order as co

ROOT = Path(__file__).resolve().parents[1]
FIXTURE = ROOT / 'tests/fixtures/vc6_comdat_order.cpp'
SHAPES = ['Circle', 'Square', 'Triangle', 'Hexagon', 'Octagon', 'Ellipse']


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT'), 'requires native VC6 on Windows')
class Vc6ComdatOrderTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        from mcm2tool.vc6_trace import check_c1xx
        cls.vc98 = Path(os.environ['VC6_ROOT']) / 'VC98'
        check_c1xx(cls.vc98 / 'BIN' / 'C1XX.DLL')
        cls.tmp = tempfile.TemporaryDirectory(prefix='mcm2-comdat-order-')
        cls.source = FIXTURE.read_text()
        cls.keys, cls.fe, cls.rows = cls.compile(cls.source)

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    @classmethod
    def compile(cls, text, folder='probe'):
        """(class -> key, traced emissions, COMDAT rows) of `text` compiled in a scratch folder.

        The folder's name is part of every key, so variants use names of one length.
        """
        from mcm2tool.vc6_trace import trace_vtable_keys
        directory = Path(cls.tmp.name) / folder
        directory.mkdir(exist_ok=True)
        cpp, obj = directory / 'vc6_comdat_order.cpp', directory / 'vc6_comdat_order.obj'
        cpp.write_text(text)
        command = (f'{cls.vc98 / "BIN" / "CL.EXE"} /nologo /c /O2 /GR /GX /MT /Z7 '
                   f'/I{cls.vc98 / "INCLUDE"} {cpp} /Fo{obj}')
        fe = trace_vtable_keys(command, str(directory))
        return {row['cls']: row['key'] for row in fe}, fe, co.comdat_rows(CoffObject(obj))

    def pairs(self, rows):
        return [(r['section'], r['symbol']) for r in rows]

    def test_front_end_emits_in_ascending_key_order(self):
        keys = [row['key'] for row in self.fe]
        self.assertEqual(keys, sorted(keys))

    def test_rtti_group_runs_in_descending_key_order(self):
        group = co.rtti_groups(self.pairs(self.rows))[0]
        self.assertEqual(sorted(group), sorted(SHAPES))
        self.assertEqual(group, sorted(SHAPES, key=lambda c: -self.keys[c]))

    def test_every_rtti_record_is_where_the_rule_puts_it(self):
        ok, total, bad = co.check_sequences(self.rows, self.fe)
        self.assertEqual((ok, total), (4, 4), bad)
        batch = co.rtti_batches(self.rows)[0]
        # each class's records run R1 R2 R3 R0 R4; the shared base's R0 and R1 come
        # just before the group of the class visited first (the lowest key)
        first = min(SHAPES, key=self.keys.get)
        at = batch.index(f'??_R1A@?0A@A@{first}@@8')
        self.assertEqual(batch[at - 2:at + 5], [
            '??_R0?AUShape@@@8', '??_R1A@?0A@A@Shape@@8', f'??_R1A@?0A@A@{first}@@8', f'??_R2{first}@@8',
            f'??_R3{first}@@8', f'??_R0?AU{first}@@@8', f'??_R4{first}@@6B@'])

    def test_vtables_follow_the_code_last_reference_first(self):
        vtables = [r["symbol"][4:-5] for r in self.rows if r['symbol'].startswith('??_7')][:6]
        self.assertEqual(vtables, SHAPES[::-1])

    def test_vtordisp_thunks_keep_ascending_key_order(self):
        thunks = co.thunk_classes(self.pairs(self.rows))
        self.assertEqual(thunks, sorted(['Elbow', 'Knee', 'Wrist'], key=self.keys.get))

    def test_order_of_use_does_not_move_the_rtti(self):
        cases = re.findall(r'    case \d: return new \w+;\n', self.source)
        reordered = self.source.replace(''.join(cases), ''.join(cases[::-1]))
        self.assertNotEqual(reordered, self.source)
        keys, _, rows = self.compile(reordered, 'cases')
        self.assertEqual(keys, self.keys)
        self.assertEqual(co.rtti_groups(self.pairs(rows))[0], co.rtti_groups(self.pairs(self.rows))[0])

    def test_a_member_spelling_moves_the_later_class_records(self):
        moved = ['Circle', 'Square', 'Triangle', 'Hexagon', 'Octagon']
        for folder, spelling, delta in (('same1', 'slab', 0), ('long1', 'slotslot', 4), ('used1', 'early', -8)):
            with self.subTest(spelling=spelling):
                keys, _, _ = self.compile(re.sub(r'\bslot\b', spelling, self.source), folder)
                self.assertEqual(keys['Shape'], self.keys['Shape'])     # its record precedes its members
                self.assertEqual([keys[c] - self.keys[c] for c in moved], [delta] * len(moved))

    def test_the_source_path_moves_the_keys_and_the_output_path_does_not(self):
        longer, _, _ = self.compile(self.source, 'probe_in_a_folder_with_a_longer_name')
        self.assertNotEqual(longer, self.keys)
        from mcm2tool.vc6_trace import trace_vtable_keys
        directory = Path(self.tmp.name) / 'probe'
        cpp = directory / 'vc6_comdat_order.cpp'
        obj = Path(self.tmp.name) / 'an' / 'output' / 'folder' / 'far' / 'away.obj'
        obj.parent.mkdir(parents=True)
        command = (f'{self.vc98 / "BIN" / "CL.EXE"} /nologo /c /O2 /GR /GX /MT /Z7 '
                   f'/I{self.vc98 / "INCLUDE"} {cpp} /Fo{obj}')
        elsewhere = {row['cls']: row['key'] for row in trace_vtable_keys(command, str(directory))}
        self.assertEqual(elsewhere, self.keys)


if __name__ == '__main__':
    unittest.main()
