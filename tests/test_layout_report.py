"""tools/layout_report.py: vtable symbol names, annotation leads, and the --check verdicts."""
from __future__ import annotations

import tempfile
import unittest
from pathlib import Path

from tools import layout_report as L


def m(name, offset, type_='int', size=4, **extra):
    return dict(name=name, offset=offset, type=type_, size=size, **extra)


def cls(name, size, members=(), methods=(), bases=(), vfptr=None, kind='struct'):
    return {'name': name, 'kind': kind, 'size': size, 'bases': list(bases), 'vfptr': vfptr,
            'members': list(members), 'statics': [], 'methods': list(methods), 'vtables': []}


def virtual(name, slot, params=()):
    return {'name': name, 'kind': 'intro', 'params': list(params),
            'slots': [{'vtable': 'vfptr@0x0', 'offset': 0, 'vbase': None, 'slot': slot}]}


RECT = cls('Rect', 0x10, [m('top', 0, 'float'), m('bottom', 4, 'float'), m('left', 8, 'float'),
                          m('right', 0xc, 'float')])
ENGINE = cls('Engine', 0x60, vfptr=0, members=[
    m('rpm', 4, 'float'), m('torque', 8, 'float'), m('load', 0xc, 'float'),
    m('gears', 0x10, 'int[4]', 0x10, count=4, element_size=4),
    m('flags', 0x20, 'unsigned int'), m('mode', 0x24), m('state', 0x28), m('code', 0x2c), m('far', 0x30),
    m('setup', 0x34, 'Setup*'), m('rect', 0x38, 'Rect', 0x10, element='Rect'), m('spare', 0x48),
    m('spare2', 0x4c)],
    methods=[{'name': '~Engine', 'kind': 'intro', 'params': [],
              'slots': [{'vtable': 'vfptr@0x0', 'offset': 0, 'vbase': None, 'slot': 0}]},
             virtual('Tick', 1, ['float']), virtual('Draw', 2), {'name': 'Plain', 'kind': 'plain', 'params': []}])
GARAGE = cls('Garage', 0x94, [m('id', 0), m('engine', 0x10, 'Engine', 0x60, element='Engine')])
DATA = {'schema': L.SCHEMA, 'unit_files': {'src/game.cpp': ['src/game.cpp', 'src/game.h']},
        'classes': {layout['name']: [{'layout': layout, 'units': ['src/game.cpp']}]
                    for layout in (RECT, ENGINE, GARAGE)}}

SOURCE = '''struct Setup;
// Engine (0x60 bytes): the motor
struct Engine {
    virtual ~Engine();
    virtual int Tick(float dt);   // slot 1: advances the engine
    virtual void Draw();          // slot 9
    void Plain();                 // slot 4 calls Tick
    float rpm, torque, load;      // +0x08 about torque
    int gears[4];                 // +0x10, +0x14 the gear table
    unsigned flags;               // 0x3f when idle
    int mode;                     // 0x24
    int state;                    // 0x99: a value
    int code;                     // +0x2c: written by Tick
    int far;                      // +0x7a4 copied from the racer
    Setup* setup;                 // +0x34 0x5c-byte setup record
    Rect rect;                    // +0x38..+0x44 the screen square
    int spare;                    // +0x48..+0x50 spare words
    int spare2;                   // Garage+0x5c
};
// 0x94 bytes, one per player
struct Garage {
    int id;                       // Garage+0x7
    Engine engine;
};
struct Unused {
    int a;                        // +0x04
};
'''


def rows(text=SOURCE, data=DATA):
    model = L.LayoutModel(data)
    return L.check_rows(L.check_source('src/game.h', text, model, {}))


class VtableSymbolTests(unittest.TestCase):
    def test_paths_back_references_and_nested_names(self):
        self.assertEqual(L.vtable_symbol('??_7Bike@@6BGameObject@@@'), ('Bike', ['GameObject']))
        self.assertEqual(L.vtable_symbol('??_7Character@@6B0@@'), ('Character', ['Character']))
        self.assertEqual(L.vtable_symbol('??_7Tire@@6B@'), ('Tire', []))
        self.assertEqual(L.vtable_symbol('??_7SoultreePhysicsObject@@6BGameObject@@SoultreePhysicsBaseObject@@@'),
                         ('SoultreePhysicsObject', ['GameObject', 'SoultreePhysicsBaseObject']))
        self.assertEqual(L.vtable_symbol('??_7Inner@Outer@@6B@'), ('Outer::Inner', []))
        self.assertIsNone(L.vtable_symbol('??_7?$Box@H@@6B@'))
        self.assertIsNone(L.vtable_symbol('??_R4Bike@@6B@'))

    def test_method_symbols_name_class_and_method(self):
        self.assertEqual(L.method_symbol('?Disable@D3DIMSoultreeCharacter@@WDAI@AEXXZ'),
                         ('D3DIMSoultreeCharacter', 'Disable'))
        self.assertEqual(L.method_symbol('?Tick@Inner@Outer@@UAEXXZ'), ('Outer::Inner', 'Tick'))
        self.assertIsNone(L.method_symbol('??_EBike@@UAEPAXI@Z'))


class LeadTests(unittest.TestCase):
    def kinds(self, text, subject='member', array=False, pointer=False):
        items, end = L.parse_lead(text, subject, array, pointer)
        return [(i.kind, i.text) for i in items], text[end:]

    def test_member_leads(self):
        self.assertEqual(self.kinds(' +0x1c8: set by E'), ([('offset', '+0x1c8')], ': set by E'))
        self.assertEqual(self.kinds(' 0x77C  lap times'), ([('bare', '0x77C')], '  lap times'))
        self.assertEqual(self.kinds(' 0x3f when queued'), ([], '0x3f when queued'))
        self.assertEqual(self.kinds(' 0x14c..0x188 are zeroed')[0], [('range', '0x14c..0x188')])
        self.assertEqual(self.kinds(' +0x000 (0x908 bytes)')[0], [('offset', '+0x000'), ('size', '0x908 bytes')])
        self.assertEqual(self.kinds(' TrackGameMode+0xa64 detail')[0], [('noff', 'TrackGameMode+0xa64')])

    def test_a_second_offset_counts_on_arrays_only_and_a_class_offset_only_first(self):
        self.assertEqual(self.kinds(' +0x10, +0x14 gears')[0], [('offset', '+0x10')])
        self.assertEqual(self.kinds(' +0x10, +0x14 gears', array=True)[0],
                         [('offset', '+0x10'), ('offset', '+0x14')])
        self.assertEqual(self.kinds(' +0x1  KrustyBike+0x784 finishPosition')[0], [('offset', '+0x1')])

    def test_a_size_after_a_pointer_member_is_text(self):
        self.assertEqual(self.kinds(' +0x04 0x24-byte root', pointer=True), ([('offset', '+0x04')], ' 0x24-byte root'))

    def test_method_leads_need_a_slot(self):
        self.assertEqual(self.kinds(' slot 35 (+0x8c)', 'method')[0], [('slot', 'slot 35'), ('offset', '+0x8c')])
        self.assertEqual(self.kinds(' 0x00465c20 (near miss)', 'method')[0], [])
        self.assertEqual(self.kinds(' Slot 10, 0x005306e0 (4178 bytes): x', 'method'),
                         ([('slot', 'Slot 10'), ('addr', '0x005306e0')], ' (4178 bytes): x'))


class CheckTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.rows = rows()

    def at(self, line):
        return [(r['kind'], r['verdict']) for r in self.rows if r['line'] == line]

    def row(self, line):
        return next(r for r in self.rows if r['line'] == line)

    def test_member_offsets_agree(self):
        self.assertEqual(self.at(11), [('bare', 'agree')])
        self.assertEqual(self.at(13), [('offset', 'agree')])
        self.assertEqual(self.at(15), [('offset', 'agree')])      # the pointee's size is text

    def test_an_offset_can_name_any_declarator(self):
        self.assertEqual(self.at(8), [('offset', 'agree')])
        self.assertEqual(self.row(8)['computed'], '+0x8 (torque)')

    def test_array_element_offsets(self):
        self.assertEqual(self.at(9), [('offset', 'agree'), ('offset', 'agree')])

    def test_values_are_not_offsets(self):
        self.assertEqual(self.at(10), [])                          # `0x3f when idle`
        self.assertEqual(self.at(12), [('bare', 'unverifiable')])  # `0x99:` is not the offset
        self.assertTrue(self.row(12)['reason'].startswith('a bare number'))

    def test_offset_beyond_the_class_is_a_disagreement_about_another_object(self):
        self.assertEqual(self.at(14), [('offset', 'disagree')])
        self.assertIn('beyond the end of Engine', self.row(14)['note'])

    def test_ranges(self):
        self.assertEqual(self.at(16), [('range', 'agree')])        # first..last field start
        self.assertEqual(self.at(17), [('range', 'unverifiable')])
        self.assertEqual(self.row(17)['reason'], 'a range over several members')

    def test_placements_inside_another_class(self):
        self.assertEqual(self.at(18), [('noff', 'agree')])         # Engine at Garage+0x10, spare2 at +0x4c
        self.assertEqual(self.at(22), [('noff', 'disagree')])      # Garage itself, not at +0x7
        self.assertEqual(self.at(26), [('offset', 'unverifiable')])

    def test_slots(self):
        self.assertEqual(self.at(5), [('slot', 'agree')])
        self.assertEqual(self.at(6), [('slot', 'disagree')])
        self.assertEqual(self.at(7), [('slot', 'unverifiable')])
        self.assertEqual(self.row(7)['reason'], 'not a virtual method')

    def test_class_sizes(self):
        self.assertEqual(self.at(2), [('size', 'agree')])           # inline `(0x60 bytes)`
        self.assertEqual(self.at(20), [('size', 'agree')])

    def test_several_layouts_are_told_apart_by_member_names(self):
        other = cls('Engine', 8, [m('first', 0), m('second', 4)])
        data = dict(DATA, classes=dict(DATA['classes'], Engine=[
            {'layout': ENGINE, 'units': ['src/game.cpp']}, {'layout': other, 'units': ['src/game.cpp']}]))
        model = L.LayoutModel(data)
        names = [m_['name'] for m_ in ENGINE['members']]
        self.assertIs(model.resolve('Engine', 'src/game.h', names)[0], ENGINE)
        self.assertIsNone(model.resolve('Engine', 'src/game.h')[0])

    def test_describe_offset_walks_members_and_arrays(self):
        model = L.LayoutModel(DATA)
        self.assertEqual(model.describe_offset('Garage', 0x10 + 0x14, 'src/game.h'), 'engine.gears[1] (int[4])')
        self.assertEqual(model.describe_offset('Garage', 0x10 + 0x3c, 'src/game.h'), 'engine.rect.bottom (float)')
        self.assertEqual(model.placement('Garage', 'Engine', 0x10, 'src/game.h')[0], 'agree')

    def test_code_digest_ignores_comments(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / 'a.h').write_bytes(b'int a; // +0x04\r\n')
            before = L.code_digest(root, ['a.h'])
            (root / 'a.h').write_bytes(b'int a; // stripped\r\n')
            self.assertEqual(L.code_digest(root, ['a.h']), before)
            (root / 'a.h').write_bytes(b'int b; // stripped\r\n')
            self.assertNotEqual(L.code_digest(root, ['a.h']), before)


if __name__ == '__main__':
    unittest.main()
