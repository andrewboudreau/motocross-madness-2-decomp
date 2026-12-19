"""config/units.json: every unit once, retail names as retail spells them, and link and
line order no worse than the baselines (tools/unit_manifest.py)."""
from __future__ import annotations

import json
import re
import tempfile
import unittest
from pathlib import Path

from test_objproof import Obj
from tools import unit_manifest as um

ROOT = Path(__file__).resolve().parents[1]
BS = chr(92)
# docs/UNITS.md's Status rows: a file's retail unit, then its path, then
# (for a confirmed unit) the retail __FILE__ string and its address.
DOC_ROW = re.compile(r'^\| `([^`]+)` \| `([^`]+)` \|')
DOC_STRING = re.compile('`D:' + re.escape(BS + 'aardvark' + BS + 'VC' + BS + 'krusty2' + BS)
                        + r'([^`]+)` \(`(0x[0-9a-fA-F]+)`\)')


def original_units_rows(path: Path) -> dict[str, dict]:
    """The Status rows: {file: {'unit': name, 'string': (name, va) or None}}."""
    out, in_status = {}, False
    for line in path.read_text(encoding='utf-8').splitlines():
        if line.startswith('## '):
            in_status = line.strip() == '## Status'
        m = DOC_ROW.match(line) if in_status else None
        if m:
            s = DOC_STRING.search(line)
            out[m.group(2)] = {'unit': m.group(1), 'string': (s.group(1), s.group(2).lower()) if s else None}
    return out


class ManifestTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.manifest = um.load(ROOT)
        cls.retail = {u['name']: u for u in cls.manifest['retail_units']}
        cls.entries = {e['path']: e for e in cls.manifest['units']}

    def test_every_unit_is_listed_once(self):
        units, _ = um.build_units(ROOT)
        paths = [e['path'] for e in self.manifest['units']]
        self.assertEqual(len(paths), len(set(paths)), 'a unit is listed twice')
        self.assertEqual(sorted(set(units) - set(paths)), [], 'units missing: tools/unit_manifest.py --write')
        self.assertEqual(sorted(set(paths) - set(units)), [], 'not units of the build: --write')

    def test_retail_names_are_spelled_as_retail_strings(self):
        self.assertEqual(len(self.retail), len(self.manifest['retail_units']))
        for name, unit in self.retail.items():
            self.assertRegex(name, r'^[A-Za-z0-9_]+\.(cpp|CPP|c)$')
            self.assertRegex(unit['string_va'], r'^0x[0-9a-f]{8}$')
        for e in self.manifest['units']:
            if e['retail_name']:
                self.assertIn(e['retail_name'], self.retail, e['path'])
                self.assertIn(e['evidence'], um.TIERS, e['path'])
                stem = e['retail_name'].rsplit('.', 1)[0]
                self.assertEqual(e['planned'], f'{um.FLAT}/{stem}.cpp')
            else:
                self.assertIsNone(e['evidence'])
                self.assertEqual(e['plan'], 'unnamed')

    def test_original_units_rows_agree(self):
        """docs/UNITS.md cites the same strings and pairs files with the same units."""
        rows = original_units_rows(ROOT / 'docs/UNITS.md')
        self.assertGreater(len(rows), 50)
        for path, row in rows.items():
            with self.subTest(path):
                self.assertIn(path, self.entries)
                self.assertEqual(self.entries[path]['retail_name'], row['unit'])
                if row['string']:
                    name, va = row['string']
                    self.assertEqual(name, row['unit'])
                    self.assertEqual(self.retail[name]['string_va'], va)

    @unittest.skipUnless((ROOT / um.XREFS).is_file(), 'analysis/source_xrefs.json not generated')
    def test_retail_table_is_the_analysis(self):
        xrefs = json.loads((ROOT / um.XREFS).read_text(encoding='utf-8'))
        self.assertEqual(um.retail_units(xrefs), self.manifest['retail_units'])

    def test_retail_links_alphabetically(self):
        """Retail's unit names sorted case-insensitively are in string order and in the order
        of each unit's first __FILE__ load: LINK took the objects alphabetically."""
        by_string = sorted(self.retail, key=lambda n: int(self.retail[n]['string_va'], 16))
        self.assertEqual(by_string, sorted(self.retail, key=str.casefold))
        loaded = [n for n in by_string if self.retail[n]['first_load']]
        self.assertEqual(loaded, sorted(loaded, key=lambda n: int(self.retail[n]['first_load'], 16)))
        self.assertEqual(self.manifest['baseline']['retail_alphabetical'], 0)

    def test_orders_are_no_worse_than_the_baseline(self):
        now = um.measure(ROOT, self.manifest)
        self.assertEqual(um.regressions(self.manifest['baseline'], now), [])

    def test_a_fold_places_no_owner(self):
        """RenderTarget's slot 18 is a body DrawableGridNode's table holds at four other slots,
        inside Griddraw.cpp's code: an identical-code fold, which named the unit Griddraw.cpp
        until folds stopped counting. RenderTarget's own code names no retail unit."""
        e = self.entries['src/krusty2/RenderTarget.cpp']
        self.assertEqual((e['retail_name'], e['plan'], e['span'][0]), (None, 'unnamed', '0x004e8c50'))

    def test_a_pick_any_copy_places_no_owner(self):
        """Vec3ScaleCall 0x005015b0 lies between SoulTreePhysics.cpp's __FILE__ loads, but BikeAI.obj
        and four other objects emit it as Vec3Ops.h's inline operator*, a pick-any COMDAT, and the
        other three bodies of VectorCalls.cpp are copies or shared too: the file has no code that
        names a retail unit, so it is not planned as a merge into SoulTreePhysics.cpp."""
        e = self.entries['src/krusty2/VectorCalls.cpp']
        self.assertEqual((e['retail_name'], e['plan'], e['span'], e['functions']), (None, 'unnamed', None, 0))

    def test_plans(self):
        self.assertEqual(um.stale_plans(self.manifest['units']), [],
                         'a unit moved: PYTHONPATH=. python tools/unit_manifest.py --ratchet')
        for e in self.manifest['units']:
            with self.subTest(e['path']):
                if e['plan'] == 'merge':
                    primary = self.entries[e['merge_into']]
                    self.assertEqual(primary['retail_name'], e['retail_name'])
                    self.assertIn(primary['plan'], ('keep', 'move', 'rename'))
                elif e['plan'] in ('keep', 'move', 'rename'):
                    same_name = e['path'].rsplit('/', 1)[-1] == e['planned'].rsplit('/', 1)[-1]
                    self.assertEqual(e['plan'], 'keep' if e['path'] == e['planned']
                                     else 'move' if same_name else 'rename')


class HelperTest(unittest.TestCase):
    def test_qualified_names(self):
        cases = {
            '?Draw@UIEditBox@@QAEXXZ': 'UIEditBox::Draw',
            '?Draw@UIEditBox@@': 'UIEditBox::Draw',
            'Release@BaseObject': 'BaseObject::Release',
            '??0QuadTreeNode': 'QuadTreeNode::QuadTreeNode',
            '??1Camera@@UAE@XZ': 'Camera::~Camera',
            '?InitFastMath@@YAXXZ': 'InitFastMath',
            '_FloatToInt': 'FloatToInt',
            '_$E2': None, '??_GCamera@@UAEPAXI@Z': None, '??4Vec@@QAEAAV0@ABV0@@Z': None,
            '??$Max@H@@YAHHH@Z': None,
        }
        for symbol, name in cases.items():
            self.assertEqual(um.qualified_name(symbol), name, symbol)

    def test_definitions_skip_calls_and_member_tails(self):
        text = ('void Camera::Update(int a)\n{\n    Camera::Update(a);\n}\n'
                'int Update(int a) { return a; }\n'
                'Camera::Camera() : Base(1) {\n}\n')
        self.assertEqual(len(um.definitions(text, 'Camera::Update')), 1)
        self.assertEqual([m.start() for m in um.definitions(text, 'Update')], [text.index('int Update')])
        self.assertEqual(len(um.definitions(text, 'Camera::Camera')), 1)

    def test_line_order_counts_external_definitions_only(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            (root / 'Unit.cpp').write_text(
                'void A::Second() {\n}\n'
                'static void Helper() {\n}\n'
                'void A::First() {\n}\n'
                'void A::Third() {\n}\n#include "Part.cpp"\n', encoding='latin-1')
            (root / 'Part.cpp').write_text('void A::Fourth() {\n}\n', encoding='latin-1')
            members = [{'va': va, 'symbol': s} for va, s in (
                (0x20, '?Second@A@@QAEXXZ'), (0x10, '?First@A@@QAEXXZ'), (0x30, '?Third@A@@QAEXXZ'),
                (0x05, '?Helper@@YAXXZ'), (0x40, '?Fourth@A@@QAEXXZ'), (0x50, '??_GA@@QAEPAXI@Z'))]
            placed, unplaced = um.line_order(root, 'Unit.cpp', members, {'Part.cpp': 'Unit.cpp'})
        self.assertEqual([name for _, _, name in placed], ['A::Second', 'A::First', 'A::Third', 'A::Fourth'])
        self.assertEqual(unplaced, 2)   # the static helper and the ??_G destructor
        self.assertEqual(len(placed) - um.lis([va for _, va, _ in placed]), 1)

    def test_folds(self):
        """A body at two slot indices, or one that two classes hold as their own, is a fold;
        a base's body that a derived class's table inherits is not."""
        tables = [
            {'class': 'Base', 'object_offset': 0, 'entries': ['0x10', '0x20']},
            {'class': 'Derived', 'object_offset': 0, 'entries': ['0x10', '0x40']},
            {'class': 'Grid', 'object_offset': 0, 'entries': ['0x50', '0x60', '0x60']},
            {'class': 'Left', 'object_offset': 0, 'entries': ['0x70', '0x80']},
            {'class': 'Right', 'object_offset': 0, 'entries': ['0x90', '0x80']},
        ]

        def slots(*rows):
            return [{'slot': i, 'function_va': va, 'relation': rel} for i, (va, rel) in enumerate(rows)]

        overrides = [
            {'class': 'Base', 'slots': slots(('0x10', 'root'), ('0x20', 'root'))},
            {'class': 'Derived', 'slots': slots(('0x10', 'inherited'), ('0x40', 'override'))},
            {'class': 'Grid', 'slots': slots(('0x50', 'root'), ('0x60', 'introduced'), ('0x60', 'introduced'))},
            {'class': 'Left', 'slots': slots(('0x70', 'override'), ('0x80', 'override'))},
            {'class': 'Right', 'slots': slots(('0x90', 'override'), ('0x80', 'override'))},
        ]
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            (root / 'analysis').mkdir()
            (root / um.VTABLES).write_text(json.dumps(tables), encoding='utf-8')
            (root / um.OVERRIDES).write_text(json.dumps(overrides), encoding='utf-8')
            self.assertEqual(um.fold_addresses(root), {0x60, 0x80})

    def test_pick_any_copies(self):
        """A body another unit's object emits as a pick-any COMDAT places no owner; the
        registering unit's own pick-any copy, a plain definition and a reference do not count."""
        a, b = Obj(), Obj()
        a.symbol('??D@YA?AUVec3@@ABU0@M@Z', a.section('.text', b'\xc3', selection=2))      # inline copy
        a.symbol('?Plain@@YAXXZ', a.section('.text', b'\xc3', selection=1))                 # definition
        b.symbol('?Vec3ScaleCall@@YAPAUVec3@@PAU1@PBU1@M@Z', b.section('.text', b'\xc3', selection=1))
        b.symbol('??1Own@@UAE@XZ', b.section('.text', b'\xc3', selection=2))                # its own copy
        b.symbol('??D@YA?AUVec3@@ABU0@M@Z', 0)                                              # a reference
        bindings = {'A': {'??D@YA?AUVec3@@ABU0@M@Z': '0x10', '?Plain@@YAXXZ': '0x30'},
                    'B': {'?Vec3ScaleCall@@YAPAUVec3@@PAU1@PBU1@M@Z': '0x10', '??1Own@@UAE@XZ': '0x20',
                          '??D@YA?AUVec3@@ABU0@M@Z': '0x10'}}
        with tempfile.TemporaryDirectory() as td:
            root, build = Path(td), Path(td) / 'work/game-build/build-x'
            (root / 'src').mkdir()
            (build / 'objects/src').mkdir(parents=True)
            for name, obj in (('A', a), ('B', b)):
                (root / f'src/{name}.bindings.json').write_text(json.dumps(bindings[name]), encoding='utf-8')
                (build / f'objects/src/{name}.obj').write_bytes(obj.build())
            self.assertEqual(um.pick_any_functions(build / 'objects/src/B.obj'), {'??1Own@@UAE@XZ'})
            copies = um.pick_any_copies(root, build, ['src/A.cpp', 'src/B.cpp'])
        self.assertEqual(copies, {0x10: {'src/A.cpp'}, 0x20: {'src/B.cpp'}})
        functions = [{'va': 0x10, 'object': 'src/B.cpp'}, {'va': 0x20, 'object': 'src/B.cpp'},
                     {'va': 0x30, 'object': 'src/A.cpp'}, {'va': 0x40, 'object': 'src/A.cpp'}]
        self.assertEqual([f['va'] for f in um.owned(functions, {0x40}, copies)], [0x20, 0x30])

    def test_ratchet_only_falls(self):
        base = {'retail_alphabetical': 0, 'link_order': {'current': 5, 'planned': 4},
                'line_order_total': 3, 'line_order': {'a.cpp': 2, 'b.cpp': 1}}
        better = {'retail_alphabetical': 0, 'link_order': {'current': 4, 'planned': 4},
                  'line_order_total': 2, 'line_order': {'a.cpp': 2}}
        worse = {'retail_alphabetical': 0, 'link_order': {'current': 6, 'planned': 4},
                 'line_order_total': 4, 'line_order': {'a.cpp': 2, 'b.cpp': 1, 'c.cpp': 1}}
        self.assertEqual(um.regressions(base, better), [])
        self.assertEqual(um.ratchet(base, better)['line_order'], {'a.cpp': 2})
        self.assertEqual(um.ratchet(base, better)['link_order'], {'current': 4, 'planned': 4})
        self.assertEqual(len(um.regressions(base, worse)), 3)
        self.assertEqual(um.ratchet(base, worse), base)   # c.cpp is new: it stays at 0

    def test_a_move_leaves_a_plan_that_ratchet_refreshes(self):
        entries = [
            {'path': 'src/old/Big.cpp', 'retail_name': 'big.cpp', 'evidence': 'confirmed',
             'counts': {'anchor': 2}},
            {'path': 'src/old/BigToo.cpp', 'retail_name': 'big.cpp', 'evidence': 'confirmed',
             'counts': {'between': 1}},
        ]
        um.plan_entries(entries)
        self.assertEqual([e['plan'] for e in entries], ['rename', 'merge'])
        self.assertEqual(um.stale_plans(entries), [])
        # tools/move_unit.py rewrites the paths, not the plans
        entries[0]['path'] = entries[1]['merge_into'] = 'src/old/big.cpp'
        self.assertEqual(um.stale_plans(entries), ['src/old/big.cpp: rename -> move'])
        um.plan_entries(entries)
        self.assertEqual([e['plan'] for e in entries], ['move', 'merge'])
        self.assertEqual(entries[1]['merge_into'], 'src/old/big.cpp')
        self.assertEqual(um.stale_plans(entries), [])

    def test_longest_ascending(self):
        values = [3, 1, 2, 5, 4, 6]
        keep = um.longest_ascending(values)
        self.assertEqual(len(keep), um.lis(values))
        self.assertEqual([values[i] for i in sorted(keep)], sorted(values[i] for i in keep))


if __name__ == '__main__':
    unittest.main()
