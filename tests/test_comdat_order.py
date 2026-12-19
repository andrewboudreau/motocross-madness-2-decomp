"""tools/comdat_order.py: RTTI groups, the batch prediction and the map reader (no VC6)."""
from pathlib import Path
import tempfile
import unittest

from tools import comdat_order as co


def rtti(cls, bases=()):
    """The COMDAT rows VC6 writes for one class: R1 R2 R3 R0 R4 with their relocations."""
    r0, r1, r2, r3, r4 = (f'??_R0?AV{cls}@@@8', f'??_R1A@?0A@A@{cls}@@8', f'??_R2{cls}@@8',
                          f'??_R3{cls}@@8', f'??_R4{cls}@@6B@')
    return [
        {'section': '.rdata$r', 'symbol': r1, 'targets': [r0, r3]},
        {'section': '.rdata$r', 'symbol': r2, 'targets': [r1] + [f'??_R1A@?0A@A@{b}@@8' for b in bases]},
        {'section': '.rdata$r', 'symbol': r3, 'targets': [r2]},
        {'section': '.data', 'symbol': r0, 'targets': ['??_7type_info@@6B@']},
        {'section': '.rdata$r', 'symbol': r4, 'targets': [r0, r3]},
    ]


def base_rows(cls):
    return [{'section': '.data', 'symbol': f'??_R0?AV{cls}@@@8', 'targets': ['??_7type_info@@6B@']},
            {'section': '.rdata$r', 'symbol': f'??_R1A@?0A@A@{cls}@@8',
             'targets': [f'??_R0?AV{cls}@@@8', f'??_R3{cls}@@8']}]


def fn(name):
    return {'section': '.text', 'symbol': name, 'targets': []}


class NameTests(unittest.TestCase):
    def test_locator_class(self):
        self.assertEqual(co.r4_class('??_R4VCRDlg@@6B@'), 'VCRDlg')
        self.assertEqual(co.r4_class('??_R4SoultreePhysicsObject@@6BQuadTreeObject@@@'), 'SoultreePhysicsObject')
        self.assertIsNone(co.r4_class('??_R3VCRDlg@@8'))

    def test_thunk_class(self):
        self.assertEqual(co.thunk_class('?Tick@SoultreePhysicsObject@@$4PPPPPPPM@CNA@AEHM@Z'),
                         'SoultreePhysicsObject')
        self.assertEqual(co.thunk_class('??_ESoultreePhysicsBaseObject@@$4PPPPPPPM@A@AEPAXI@Z'),
                         'SoultreePhysicsBaseObject')
        self.assertIsNone(co.thunk_class('?Tick@SoultreePhysicsObject@@UAEHM@Z'))

    def test_retarget_keeps_the_rest_of_the_command(self):
        self.assertEqual(co.retarget(r'CL.EXE /c a.cpp /FoC:\x\a.obj', Path('b.obj')), 'CL.EXE /c a.cpp /Fob.obj')


class PredictionTests(unittest.TestCase):
    # bikerace.obj's BikeRace::Create group as the worktree build traced it:
    # VCRDlg 0x001c, KrustyVCR 0x2210, DemoDlg 0x3e64; UIDialog and VCRInterface are bases
    FE = [{'cls': 'VCRDlg', 'key': 0x001c}, {'cls': 'KrustyVCR', 'key': 0x2210}, {'cls': 'DemoDlg', 'key': 0x3e64}]

    def rows(self):
        out = [fn('?Create@BikeRace@@QAEXXZ')]
        for cls, base in (('DemoDlg', 'UIDialog'), ('VCRInterface', None), ('KrustyVCR', 'VCRInterface'),
                          ('UIDialog', None), ('VCRDlg', 'UIDialog')):
            out += base_rows(cls) if base is None else rtti(cls, [base])
        return out

    def test_group_is_descending_key_order(self):
        index = co.emission_index(self.FE)
        self.assertEqual(co.predict_group(['VCRDlg', 'DemoDlg', 'KrustyVCR'], index),
                         ['DemoDlg', 'KrustyVCR', 'VCRDlg'])
        self.assertEqual(co.predict_thunks(['DemoDlg', 'VCRDlg'], index), ['VCRDlg', 'DemoDlg'])

    def test_base_records_precede_the_class_that_reached_them_first(self):
        rows = self.rows()
        batch = co.rtti_batches(rows)[0]
        predicted = co.predict_batch(['DemoDlg', 'KrustyVCR', 'VCRDlg'], co.emission_index(self.FE), rows, set())
        self.assertEqual(predicted, batch)
        # VCRDlg is visited first, so UIDialog's records come right before VCRDlg's group
        self.assertEqual(predicted[-7:-5], ['??_R0?AVUIDialog@@@8', '??_R1A@?0A@A@UIDialog@@8'])
        self.assertEqual(co.check_sequences(rows, self.FE)[:2], (1, 1))

    def test_another_key_order_is_detected(self):
        swapped = [self.FE[0], self.FE[2], self.FE[1]]
        ok, total, bad = co.check_sequences(self.rows(), swapped)
        self.assertEqual((ok, total), (0, 1))
        self.assertEqual(co.check_rows([(r['section'], r['symbol']) for r in self.rows()], swapped)['groups_ok'], 0)

    def test_records_of_earlier_batches_are_not_written_again(self):
        rows = [fn('a')] + base_rows('Base') + rtti('A', ['Base']) + [fn('b')] + rtti('B', ['Base'])
        fe = [{'cls': 'A', 'key': 1}, {'cls': 'B', 'key': 2}]
        self.assertEqual(co.check_sequences(rows, fe)[:2], (2, 2))


class MapTests(unittest.TestCase):
    def test_map_lines(self):
        text = (' 0002:0000b138       ??_R4DemoDlg@@6B@          0055a138     bikerace.obj\n'
                ' 0001:00000000       ?f@@YAXXZ                  00401000 f   a.obj\n'
                ' Address         Publics by Value              Rva+Base       Lib:Object\n')
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / 'x.map'
            path.write_text(text)
            self.assertEqual(co.map_symbols(path), [('??_R4DemoDlg@@6B@', 0x55a138, 'bikerace.obj'),
                                                    ('?f@@YAXXZ', 0x401000, 'a.obj')])


if __name__ == '__main__':
    unittest.main()
