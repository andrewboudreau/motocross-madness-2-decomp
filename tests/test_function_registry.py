"""tools/function_registry.py: the schema, --check, --update never writing a hand field, the legacy
import (idempotent, never overwriting) and the page's freshness, on a small synthetic checkout."""
from __future__ import annotations

import contextlib
import copy
import io
import json
import tempfile
import unittest
from pathlib import Path

from tools import function_registry as FR

DIV = {'offset': 4, 'retail': 'push esi', 'built': 'push edi'}
UNIT = 'src/krusty2/Unit.cpp'
UNIT_DOC = ('# Unit.cpp\n\nExtent: `0x00401000..0x00401200`.\n\n'
            '## DoThing\n\nThe forms tried.\n\n## Other\n\nMore forms.\n')
GAP_DOC = '# Gaps\n\n## The gap\n\nExtent: `0x00409000..0x004090ff`.\n'
SOURCE = ('// Unit.cpp\n\n'
          '// Does the thing.\n'
          '//! nonmatching -> UNIT.md#dothing\n'
          'void Unit::DoThing(int count)\n{\n}\n\n'
          'int Unit::Other()\n{\n    return 0;\n}\n\n'
          '//! nonmatching -> UNIT.md#other\n'
          '\n'
          'int g_unitCount;\n')
BINDINGS = {'?DoThing@Unit@@QAEXH@Z': '0x00401000', '?Other@Unit@@QAEHXZ': '0x00401100',
            '?Exact@Unit@@QAEXXZ': '0x00401180'}


STRUCTURAL = {'kind': 'structural', 'insns': [10, 11], 'diffs': [4, 3, 3, 2], 'calls': True, 'misreads': None}
REG_ONLY = {'kind': 'reg-only', 'insns': [10, 10], 'diffs': [3, 3, 0, 0], 'calls': True, 'misreads': 0}
# retail's instructions once registers are masked, but two of them read each other's values
EXCHANGED = {'kind': 'structural', 'insns': [10, 10], 'diffs': [3, 3, 0, 0], 'calls': True, 'misreads': 2}
REG_CLAUSE = 'registers only: 3 of 10 instructions differ, none once registers are masked'


def census_row(va, symbol, score, size, first=DIV, obj='Unit.obj', shape=STRUCTURAL):
    return {'symbol': symbol, 'object': obj, 'retail_va': f'0x{va:08x}', 'retail_bytes': size,
            'built_insns': 10, 'retail_insns': 10, 'score': score, 'weight': 1.0, 'via': None,
            'other_bodies': [], 'unexpected_calls': [], 'missing_calls': [], 'first_divergence': first,
            'shape': None if first is None else shape}


FIRST_CENSUS = [census_row(0x401000, '?DoThing@Unit@@QAEXH@Z', 0.9, 256),
                census_row(0x401100, '?Other@Unit@@QAEHXZ', 0.5, 128),
                census_row(0x401180, '?Exact@Unit@@QAEXXZ', 1.0, 64, first=None)]


def run(root, *argv):
    out = io.StringIO()
    with contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
        code = FR.main(list(argv), root=root)
    return code, out.getvalue()


class Checkout:
    """A temporary checkout with one unit, its docs and a census."""

    def __init__(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.root = Path(self.tmp.name)
        files = {'docs/UNIT.md': UNIT_DOC, 'docs/GAPS.md': GAP_DOC,
                 UNIT: SOURCE, 'src/krusty2/Unit.bindings.json': json.dumps(BINDINGS),
                 'config/units.json': json.dumps({'units': [{'path': UNIT}]})}
        for name, text in files.items():
            (self.root / name).parent.mkdir(parents=True, exist_ok=True)
            (self.root / name).write_text(text, encoding='utf-8')

    def census(self, rows, name='la', strict=True) -> str:
        folder = self.root / 'work' / name
        folder.mkdir(parents=True, exist_ok=True)
        (folder / 'report.json').write_text(json.dumps(rows), encoding='utf-8')
        meta = {'build': 'build-test', 'source_revision': 'abcdef12', 'strict': strict, 'min_size': 32,
                'libraries': False}
        (folder / 'census.json').write_text(json.dumps(meta), encoding='utf-8')
        return str(folder / 'report.json')

    def registry(self) -> dict:
        return FR.load(self.root)

    def text(self) -> str:
        return (self.root / FR.REGISTRY).read_text(encoding='utf-8')

    def close(self):
        self.tmp.cleanup()


class RegistryTestCase(unittest.TestCase):
    def setUp(self):
        self.checkout = Checkout()
        self.root = self.checkout.root
        self.addCleanup(self.checkout.close)

    def imported(self) -> dict:
        """--update from the first census, --import-legacy, then the two extents the docs quote, which
        the registry records by hand."""
        code, out = run(self.root, '--update', self.checkout.census(FIRST_CENSUS))
        self.assertEqual(code, 0, out)
        code, out = run(self.root, '--import-legacy')
        self.assertEqual(code, 0, out)
        data = self.checkout.registry()
        data['functions']['0x00401000']['extent'] = {'end': '0x00401200', 'docs': ['UNIT.md#unitcpp']}
        data['functions']['0x00409000'] = {'extent': {'end': '0x00409100', 'docs': ['GAPS.md#the-gap']}}
        FR.save(data, self.root)
        FR.write_page(data, self.root)
        return self.checkout.registry()


class SchemaTests(unittest.TestCase):
    def valid(self) -> dict:
        measured = {'symbol': '?F@@YAXXZ', 'object': 'Unit.obj', 'score': 0.5, 'size': 64, 'first_divergence': DIV,
                    'shape': dict(REG_ONLY)}
        return {'about': 'x', 'census': {'label': 'build-x', 'min_size': 32}, 'lanes': {UNIT: 'body'},
                'functions': {'0x00401000': {'unit': UNIT, 'diagnosis': 'R', 'reason': 'slots', 'doc': 'UNIT.md#x',
                                             'note': None, 'measured': measured},
                              '0x00402000': {'extent': {'end': '0x00403000', 'docs': ['UNIT.md#y']}}}}

    def problems(self, change) -> list[str]:
        data = self.valid()
        change(data)
        return FR.schema_problems(data)

    def test_a_valid_registry_has_no_problems_and_dumps_stably(self):
        data = self.valid()
        self.assertEqual(FR.schema_problems(data), [])
        text = FR.dumps(data)
        self.assertEqual(FR.dumps(json.loads(text)), text)
        self.assertLess(text.index('"0x00401000"'), text.index('"0x00402000"'))
        # a nonexact row writes every hand field, an extent row only what it has
        self.assertIn('"note": null', text)
        self.assertNotIn('"diagnosis": null', text)

    def test_each_malformed_field_is_named(self):
        f = '0x00401000'
        cases = [
            (lambda d: d['functions'].update({'0x401000': {'extent': {'end': '0x00403000', 'docs': ['A.md']}}}),
             'eight lower-case hex digits'),
            (lambda d: d['functions'][f].update(diagnosis='X'), 'is not "R", "S" or null'),
            (lambda d: d['functions'][f].update({'class': 'b'}), "unknown fields ['class']"),
            (lambda d: d['functions'][f].update(reason='two\nlines'), 'reason is one line'),
            (lambda d: d['functions'][f].update(doc='UNIT#x'), 'is not DOC.md or DOC.md#anchor'),
            (lambda d: d['functions'][f].update(unit='src/krusty2/Unit.h'), 'is not a .cpp or .c path'),
            (lambda d: d['functions'][f]['measured'].update(score=1.0, first_divergence=None), 'is an exact body'),
            (lambda d: d['functions'][f]['measured'].pop('size'), 'measured holds exactly'),
            (lambda d: d['functions'][f]['measured'].pop('shape'), 'measured holds exactly'),
            (lambda d: d['functions'][f]['measured']['shape'].pop('calls'), 'measured shape holds kind'),
            (lambda d: d['functions'][f]['measured']['shape'].update(kind='renamed'), 'is not one of identical'),
            (lambda d: d['functions'][f]['measured']['shape'].update(diffs=[1, 0]), 'diffs is four counts'),
            (lambda d: d['functions'][f]['measured']['shape'].update(insns=[1, -1]), 'insns is [built, retail]'),
            (lambda d: d['functions'][f]['measured']['shape'].update(misreads=-1), 'misreads is a count'),
            (lambda d: d['functions'][f]['measured']['shape'].update(misreads=2), 'an R shape reads the values'),
            (lambda d: d['functions'][f]['measured']['shape'].update(misreads=None), 'an R shape reads the'),
            (lambda d: d['functions']['0x00402000'].update(note='x'), 'belong to a nonexact (measured) row'),
            (lambda d: d['functions']['0x00402000']['extent'].update(end='0x00401000'), 'not above the row VA'),
            (lambda d: d['functions'].update({'0x00405000': {'unit': UNIT}}), 'records an extent'),
            (lambda d: d['lanes'].update({UNIT: '?'}), 'is not one of render, shell, rider, body'),
            (lambda d: d.update(census=None), 'no "census"'),
        ]
        for change, expected in cases:
            with self.subTest(expected=expected):
                found = self.problems(change)
                self.assertTrue(any(expected in p for p in found), found)

    def test_a_score_of_one_with_a_divergence_is_a_registry_row(self):
        # the census rounds to three places, so a body one instruction in thousands off reads 1.000
        self.assertEqual(self.problems(lambda d: d['functions']['0x00401000']['measured'].update(score=1.0)), [])
        self.assertTrue(FR.is_nonexact({'score': 1.0, 'first_divergence': DIV}))
        self.assertFalse(FR.is_nonexact({'score': 1.0, 'first_divergence': None}))


class UpdateTests(RegistryTestCase):
    def test_update_creates_rows_with_null_hand_fields(self):
        code, out = run(self.root, '--update', self.checkout.census(FIRST_CENSUS))
        self.assertEqual(code, 0, out)
        data = self.checkout.registry()
        self.assertEqual(sorted(data['functions']), ['0x00401000', '0x00401100'])     # the exact body has none
        row = data['functions']['0x00401000']
        self.assertEqual({k: row[k] for k in FR.ROW_HAND}, dict.fromkeys(FR.ROW_HAND))
        self.assertEqual(row['measured'], {'symbol': '?DoThing@Unit@@QAEXH@Z', 'object': 'Unit.obj', 'score': 0.9,
                                           'size': 256, 'first_divergence': DIV, 'shape': STRUCTURAL})
        self.assertEqual(data['census'], {'label': 'build-test at abcdef12', 'min_size': 32})
        self.assertIn('wrote docs/NONEXACT.md', out)

    def test_update_never_writes_a_hand_field(self):
        data = self.imported()
        row = data['functions']['0x00401000']
        row.update(diagnosis='R', reason='frame slots only', note='by hand')
        FR.save(data, self.root)
        hand = {k: copy.deepcopy(row.get(k)) for k in FR.HAND_FIELDS}
        self.assertIsNotNone(hand['extent'])
        second = [census_row(0x401000, '?DoThing@Unit@@QAEXH@Z', 0.95, 256, {'offset': 8, 'retail': 'pop esi',
                                                                             'built': 'pop edi'}),
                  census_row(0x401100, '?Other@Unit@@QAEHXZ', 1.0, 128, first=None),
                  census_row(0x401180, '?Exact@Unit@@QAEXXZ', 0.7, 64)]
        report = self.checkout.census(second, 'la2')
        code, out = run(self.root, '--check-census', report)
        self.assertEqual(code, 1)
        self.assertRegex(out, r'changed +0x00401000: score 0.9 -> 0.95; first_divergence')
        self.assertRegex(out, r'exact +0x00401100')
        self.assertRegex(out, r'missing +0x00401180')
        code, out = run(self.root, '--update', report, '--dry-run')
        self.assertEqual(code, 0)
        self.assertEqual(self.checkout.registry(), data)                              # a dry run writes nothing
        code, out = run(self.root, '--update', report)
        self.assertEqual(code, 0, out)
        after = self.checkout.registry()
        row = after['functions']['0x00401000']
        self.assertEqual({k: row.get(k) for k in FR.HAND_FIELDS}, hand)
        self.assertEqual(row['measured']['score'], 0.95)
        self.assertNotIn('0x00401100', after['functions'])                            # exact now: dropped
        self.assertIn('0x00401100: exact now', out)
        self.assertEqual({k: after['functions']['0x00401180'][k] for k in FR.ROW_HAND}, dict.fromkeys(FR.ROW_HAND))
        self.assertEqual(run(self.root, '--check-census', report)[0], 0)

    def test_an_exact_row_keeps_its_quoted_extent(self):
        data = self.imported()
        report = self.checkout.census([census_row(0x401000, '?DoThing@Unit@@QAEXH@Z', 1.0, 256, first=None),
                                       FIRST_CENSUS[1]], 'la2')
        run(self.root, '--update', report)
        self.assertEqual(self.checkout.registry()['functions']['0x00401000'],
                         {'unit': UNIT, 'extent': data['functions']['0x00401000']['extent']})

    def test_a_masked_or_older_census_is_refused(self):
        rows = FIRST_CENSUS
        code, out = run(self.root, '--update', self.checkout.census(rows, 'masked', strict=False))
        self.assertEqual(code, 2)
        self.assertIn('not a strict census', out)
        old = [{k: v for k, v in r.items() if k != 'first_divergence'} for r in rows]
        code, out = run(self.root, '--update', self.checkout.census(old, 'old'))
        self.assertEqual(code, 2)
        self.assertIn('no first_divergence', out)
        unshaped = [{k: v for k, v in r.items() if k != 'shape'} for r in rows]
        code, out = run(self.root, '--update', self.checkout.census(unshaped, 'unshaped'))
        self.assertEqual(code, 2)
        self.assertIn('no shape', out)
        (self.root / 'work/old/census.json').unlink()
        code, out = run(self.root, '--update', str(self.root / 'work/old/report.json'))
        self.assertEqual(code, 2)
        self.assertIn('census.json', out)
        self.assertFalse((self.root / FR.REGISTRY).exists())


class ImportTests(RegistryTestCase):
    def test_import_fills_hand_fields_from_each_legacy_source(self):
        data = self.imported()
        first, other = data['functions']['0x00401000'], data['functions']['0x00401100']
        self.assertEqual(first['doc'], 'UNIT.md#dothing')                    # the tag
        self.assertIsNone(first['note'])                                     # notes are written by hand
        self.assertEqual(first['unit'], UNIT)
        self.assertIsNone(other['doc'])                                      # no tag
        self.assertEqual(data['lanes'], {})                                  # lanes too

    def test_import_takes_no_extent_from_the_docs(self):
        run(self.root, '--update', self.checkout.census(FIRST_CENSUS))
        code, out = run(self.root, '--import-legacy')
        self.assertEqual(code, 0, out)
        data = self.checkout.registry()
        self.assertIsNone(data['functions']['0x00401000'].get('extent'))
        self.assertNotIn('0x00409000', data['functions'])

    def test_import_reports_what_it_cannot_place(self):
        self.imported()
        code, out = run(self.root, '--import-legacy', '--dry-run')
        self.assertIn('not placed: tag src/krusty2/Unit.cpp:14: no function definition follows it', out)

    def test_import_is_idempotent_and_never_overwrites(self):
        self.imported()
        before = self.checkout.text()
        code, out = run(self.root, '--import-legacy')
        self.assertEqual(code, 0)
        self.assertIn('filled: nothing', out)
        self.assertEqual(self.checkout.text(), before)
        data = self.checkout.registry()
        data['functions']['0x00401000']['doc'] = 'UNIT.md#other'
        data['functions']['0x00401100']['note'] = 'written by hand'
        FR.save(data, self.root)
        code, out = run(self.root, '--import-legacy')
        after = self.checkout.registry()
        self.assertEqual(after['functions']['0x00401000']['doc'], 'UNIT.md#other')
        self.assertEqual(after['functions']['0x00401100']['note'], 'written by hand')
        self.assertIn('kept: 0x00401000 doc: the registry has "UNIT.md#other"; tags says "UNIT.md#dothing"', out)

    def test_definition_heads_name_the_function(self):
        cases = {
            'void Bike::ApplyCollisionEvent(int notify, int eventKind, void* event)': ('Bike', 'ApplyCollisionEvent'),
            'Bike::Bike(int kind)': ('Bike', 'Bike'),
            'Bike::~Bike()': ('Bike', '~Bike'),
            'static int __cdecl Halve8888(void* a, int b)': (None, 'Halve8888'),
            'Vec3& Vec3::operator+=(const Vec3& other)': ('Vec3', 'operator'),
            '__declspec(naked) void Fistp(float value)': (None, 'Fistp'),
            'int g_count;': None,
            '#define X 1': None,
        }
        for head, expected in cases.items():
            with self.subTest(head=head):
                self.assertEqual(FR.declared_name(head), expected)

    def test_function_names_for_the_page(self):
        self.assertEqual(FR.function_name('?DoThing@Unit@@QAEXH@Z'), 'Unit::DoThing')
        self.assertEqual(FR.function_name('??0Bike@@QAE@H@Z'), 'Bike::Bike')
        self.assertEqual(FR.function_name('??1Bike@@UAE@XZ'), 'Bike::~Bike')
        self.assertEqual(FR.function_name('?Halve8888@@YAHPAX0HHHH@Z'), 'Halve8888')
        self.assertEqual(FR.function_name('_RecorderThread@4'), 'RecorderThread')


class CheckTests(RegistryTestCase):
    def check(self, change=None) -> FR.CheckResult:
        data = self.checkout.registry()
        if change:
            change(data)
            FR.save(data, self.root)
            FR.write_page(data, self.root)
        return FR.check(self.root)

    def test_an_imported_registry_passes(self):
        self.imported()
        result = self.check()
        self.assertTrue(result.ok, result.report)
        self.assertIn('1 extent rows start at a VA no binding names', result.report)
        self.assertEqual(result.verdict, 'function-registry: PASS; 3 rows, 2 nonexact, 2 with a quoted extent')
        self.assertEqual(run(self.root, '--check')[0], 0)

    def test_each_failure_is_named(self):
        self.imported()
        cases = [
            (lambda d: d['functions']['0x00401000'].update(doc='UNIT.md#nosuch'),
             'doc UNIT.md#nosuch names #nosuch, which is no heading of docs/UNIT.md'),
            (lambda d: d['functions']['0x00401000'].update(doc='GONE.md'), 'names docs/GONE.md, which is not'),
            (lambda d: d['functions']['0x00401100'].update(unit='src/krusty2/Gone.cpp'), 'does not exist'),
            (lambda d: d['functions'].update({'0x00402000': copy.deepcopy(d['functions']['0x00401100'])}),
             '0x00402000: no src/ or samples/ *.bindings.json binds it'),
            (lambda d: d['functions']['0x00409000']['extent'].update(docs=['GAPS.md#nosuch']),
             'extent GAPS.md#nosuch names #nosuch'),
            # the registry is the extents' source: a doc that quotes another end, or an extent no row has
            (lambda d: d['functions']['0x00409000']['extent'].update(end='0x00409200'),
             'quotes extent 0x00409000..0x00409100; the registry row ends at 0x00409200'),
            (lambda d: d['functions']['0x00401000'].update(extent=None),
             'quotes extent 0x00401000..0x00401200, which no registry row records'),
        ]
        for change, expected in cases:
            with self.subTest(expected=expected):
                saved = self.checkout.text()
                result = self.check(change)
                self.assertFalse(result.ok)
                self.assertTrue(any(expected in e for e in result.errors), result.errors)
                (self.root / FR.REGISTRY).write_text(saved, encoding='utf-8')
                FR.write_page(self.checkout.registry(), self.root)
        self.assertTrue(self.check().ok)

    def test_a_targets_binding_is_named_not_failed(self):
        self.imported()
        data = self.checkout.registry()
        data['functions']['0x00402000'] = copy.deepcopy(data['functions']['0x00401100'])
        FR.save(data, self.root)
        FR.write_page(data, self.root)
        (self.root / 'src/krusty2/targets.json').write_text(json.dumps(
            [{'source': 'Unit.cpp', 'candidate_symbol_contains': 'Later@Unit', 'target_va': '0x00402000'}]))
        result = FR.check(self.root)
        self.assertTrue(result.ok, result.report)
        self.assertIn('1 nonexact rows are bound by a targets.json candidate_symbol_contains', result.report)


class DiagnosisTests(RegistryTestCase):
    """An R diagnosis quotes the census's measured shape and stays true with it; --fill-r is the only
    mode that writes one."""

    def setUp(self):
        super().setUp()
        census = [census_row(0x401000, '?DoThing@Unit@@QAEXH@Z', 0.9, 256, shape=REG_ONLY), FIRST_CENSUS[1]]
        self.report = self.checkout.census(census)
        for argv in (('--update', self.report), ('--import-legacy',)):
            code, out = run(self.root, *argv)
            self.assertEqual(code, 0, out)
        data = self.checkout.registry()                      # the extents the fixture docs quote
        data['functions']['0x00401000']['extent'] = {'end': '0x00401200', 'docs': ['UNIT.md#unitcpp']}
        data['functions']['0x00409000'] = {'extent': {'end': '0x00409100', 'docs': ['GAPS.md#the-gap']}}
        FR.save(data, self.root)
        FR.write_page(data, self.root)

    def errors(self, change) -> list[str]:
        data = self.checkout.registry()
        change(data['functions'])
        FR.save(data, self.root)
        FR.write_page(data, self.root)
        return FR.check(self.root).errors

    def test_fill_r_writes_only_null_diagnoses_of_r_shapes_and_prints_each(self):
        self.assertIn('1 undiagnosed rows measure an R shape; --fill-r diagnoses them: 0x00401000',
                      FR.check(self.root).report)
        before = self.checkout.text()
        code, out = run(self.root, '--fill-r', '--dry-run')
        self.assertEqual(code, 0)
        self.assertIn(f'0x00401000: R: {REG_CLAUSE}', out)
        self.assertIn('1 row(s) diagnosed R from their measured shape (dry run: nothing written)', out)
        self.assertEqual(self.checkout.text(), before)
        code, out = run(self.root, '--fill-r')
        self.assertEqual(code, 0, out)
        rows = self.checkout.registry()['functions']
        self.assertEqual((rows['0x00401000']['diagnosis'], rows['0x00401000']['reason']), ('R', REG_CLAUSE))
        self.assertEqual((rows['0x00401100']['diagnosis'], rows['0x00401100']['reason']), (None, None))  # structural
        self.assertTrue(FR.check(self.root).ok, FR.check(self.root).report)
        self.assertIn('0 row(s) diagnosed R', run(self.root, '--fill-r')[1])
        # an S diagnosis is never written over, even on an R shape (--check names it instead)
        data = self.checkout.registry()
        data['functions']['0x00401000'].update(diagnosis='S', reason='an inline boundary')
        FR.save(data, self.root)
        self.assertIn('0 row(s) diagnosed R', run(self.root, '--fill-r')[1])
        self.assertEqual(self.checkout.registry()['functions']['0x00401000']['reason'], 'an inline boundary')

    def test_a_spill_shape_quotes_the_count_with_both_masks(self):
        spill = {'kind': 'spill', 'insns': [10, 12], 'diffs': [6, 5, 4, 3], 'calls': True, 'misreads': 0}
        self.assertEqual(FR.r_clause(spill),
                         'spills only: 3 of 12 instructions differ with registers and frame offsets masked, each '
                         'basic block holding retail\'s instructions, in its order or another, but for the moves, '
                         'saves and reload jumps of another register allocation')
        self.assertIsNone(FR.r_clause(dict(spill, kind='structural')))

    def test_check_holds_each_diagnosis_to_the_measured_shape(self):
        run(self.root, '--fill-r')
        cases = [
            (lambda f: f['0x00401000'].update(reason='registers only'), 'the R reason does not quote the census'),
            (lambda f: f['0x00401100'].update(diagnosis='R', reason=REG_CLAUSE),
             '0x00401100: diagnosis R, but the census measures the body structural'),
            (lambda f: f['0x00401000'].update(diagnosis='S', reason='an inline boundary'),
             '0x00401000: diagnosis S, but the census measures the body reg-only'),
            (lambda f: f['0x00401100'].update(diagnosis='S'), '0x00401100: diagnosis S without a reason'),
            (lambda f: f['0x00401100'].update(reason='a guess'), '0x00401100: a reason without a diagnosis'),
        ]
        for change, expected in cases:
            with self.subTest(expected=expected):
                saved = self.checkout.text()
                errors = self.errors(change)
                self.assertTrue(any(expected in e for e in errors), errors)
                (self.root / FR.REGISTRY).write_text(saved, encoding='utf-8')
                FR.write_page(self.checkout.registry(), self.root)
        # an R reason may say more than the clause it quotes; an S row of a structural shape passes
        errors = self.errors(lambda f: (f['0x00401000'].update(reason=f'{REG_CLAUSE}: esi and edi swapped'),
                                        f['0x00401100'].update(diagnosis='S', reason='an inline boundary')))
        self.assertEqual(errors, [])

    def test_a_census_that_contradicts_a_diagnosis_is_named_until_it_is_rediagnosed(self):
        run(self.root, '--fill-r')
        moved = [census_row(0x401000, '?DoThing@Unit@@QAEXH@Z', 0.85, 256, shape=STRUCTURAL), FIRST_CENSUS[1]]
        report = self.checkout.census(moved, 'la2')
        code, out = run(self.root, '--check-census', report)
        self.assertEqual(code, 1)
        self.assertRegex(out, r'diagnosis +0x00401000: diagnosis R, but the census measures the body structural')
        self.assertIn('fix diagnosis findings after the update', out)
        code, out = run(self.root, '--update', report)
        self.assertEqual(code, 0, out)
        self.assertIn('0x00401000: diagnosis R, but the census measures the body structural (2 of 11 instructions '
                      'differ with registers and frame offsets masked, 10 built, and not only in order or by spills '
                      'inside each block): diagnose it S or set diagnosis and reason null (--check fails until it is '
                      'fixed)', out)
        self.assertFalse(FR.check(self.root).ok)
        self.assertEqual(run(self.root, '--check-census', report)[0], 0)      # measured fields are current
        self.assertEqual(self.errors(lambda f: f['0x00401000'].update(diagnosis=None, reason=None)), [])
        self.assertIn('0 row(s) diagnosed R', run(self.root, '--fill-r')[1])  # structural: stays undiagnosed

    def test_an_exchange_the_masks_hide_is_named(self):
        run(self.root, '--fill-r')
        exchanged = [census_row(0x401000, '?DoThing@Unit@@QAEXH@Z', 0.9, 256, shape=EXCHANGED), FIRST_CENSUS[1]]
        code, out = run(self.root, '--update', self.checkout.census(exchanged, 'la2'))
        self.assertEqual(code, 0, out)
        self.assertIn('0x00401000: diagnosis R, but the census measures the body structural (each block holds '
                      "retail's instructions once masked, spills aside, but 2 operands read other values than "
                      "retail's: "
                      'registers or frame slots exchanged, not renamed)', out)
        self.assertFalse(FR.check(self.root).ok)

    def test_update_measures_a_registry_written_before_shapes(self):
        text = self.checkout.text()
        for older in ('shape', 'misreads'):        # before the census measured shapes; before it counted misreads
            data = json.loads(text)
            for row in data['functions'].values():
                measured = row.get('measured', {})
                (measured.get('shape') or {} if older == 'misreads' else measured).pop(older, None)
            (self.root / FR.REGISTRY).write_text(json.dumps(data), encoding='utf-8')
            self.assertFalse(FR.check(self.root).ok)
            code, out = run(self.root, '--update', self.report)
            self.assertEqual(code, 0, out)
            self.assertEqual(self.checkout.registry()['functions']['0x00401000']['measured']['shape'], REG_ONLY)


class PageTests(RegistryTestCase):
    def test_the_page_comes_from_the_registry_alone_and_must_be_fresh(self):
        data = self.imported()
        data['functions']['0x00401000']['note'] = 'frame slots ([UNIT](UNIT.md#other))'   # by hand
        FR.save(data, self.root)
        self.assertEqual(run(self.root, '--page')[1].strip(), 'wrote docs/NONEXACT.md')
        page = (self.root / FR.PAGE).read_text(encoding='utf-8')
        self.assertEqual(page, FR.render_page(data))
        self.assertIn('Census: build-test at abcdef12, bodies of 32 bytes or more.', page)
        self.assertIn('## Unit.cpp', page)
        # until a row has a reason, its note stands in the reason column
        self.assertIn('| `0x00401000` | Unit::DoThing | 0.900 | 256 |  | note: frame slots ([UNIT](UNIT.md#other)) | '
                      '[UNIT.md#dothing](UNIT.md#dothing) |', page)
        self.assertIn('2 nonexact functions in 1 units, 384 retail bytes, 1 with a search record.\n\n'
                      'Diagnosed: R 0, S 0, not yet 2.\n', page)
        # a hand edit of the registry leaves the page stale until --page
        data['functions']['0x00401100'].update(diagnosis='S', reason='an inline boundary')
        FR.save(data, self.root)
        self.assertTrue(any('NONEXACT.md is stale' in e for e in FR.check(self.root).errors))
        code, out = run(self.root, '--page')
        self.assertEqual((code, out.strip()), (0, 'wrote docs/NONEXACT.md'))
        self.assertTrue(FR.check(self.root).ok)
        self.assertEqual(run(self.root, '--page')[1].strip(), 'docs/NONEXACT.md is up to date')
        self.assertIn('| S | an inline boundary |', (self.root / FR.PAGE).read_text(encoding='utf-8'))

    def test_crlf_files_stay_crlf(self):
        self.imported()
        path = self.root / FR.REGISTRY
        path.write_bytes(path.read_bytes().replace(b'\n', b'\r\n'))
        data = self.checkout.registry()
        data['functions']['0x00401000']['reason'] = 'slots'
        FR.save(data, self.root)
        raw = path.read_bytes()
        self.assertEqual(raw.count(b'\r\n'), raw.count(b'\n'))


class RepositoryTests(unittest.TestCase):
    def test_the_repository_registry_passes_its_check(self):
        result = FR.check(FR.ROOT)
        self.assertTrue(result.ok, result.report)


if __name__ == '__main__':
    unittest.main()
