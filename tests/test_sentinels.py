"""tools/sentinels.py: the declaration-window sentinel table, its statuses and exit codes."""
from __future__ import annotations

import contextlib
import io
import json
import os
import tempfile
import unittest
from pathlib import Path
from unittest import mock

from tools import match_one, sentinels

ROOT = Path(__file__).resolve().parents[1]

ROW = {'name': 'F', 'source': 'src/x.cpp', 'va': '0x00401000', 'size': 16,
       'symbol': '?F@@YAXXZ', 'expected': [16, 16]}


class TableTests(unittest.TestCase):
    def test_every_row_agrees_with_the_recorded_target(self):
        from tools.run_calibration import CASES
        rows = sentinels.load_table()
        self.assertEqual(len(rows), 6)
        for row in rows:
            source = ROOT / row['source']
            self.assertTrue(source.is_file(), row['name'])
            evidence = []          # (va, size or None) from bindings, calibration and target manifests
            bindings = source.with_suffix('.bindings.json')
            if bindings.is_file():
                bound = json.loads(bindings.read_text(encoding='utf-8')).get(row['symbol'])
                if bound is not None:
                    evidence.append((int(bound, 16), None))
            evidence += [(int(case['target_va'], 16), case['target_size']) for case in CASES
                         if case['source'] == row['source'] and case['symbol'] == row['symbol']]
            manifest = source.parent / 'targets.json'
            if manifest.is_file():
                evidence += [(int(t['target_va'], 16), t['target_size'])
                             for t in json.loads(manifest.read_text(encoding='utf-8'))
                             if t.get('source') == source.name
                             and t.get('candidate_symbol_contains', '\0') in row['symbol']]
            self.assertTrue(evidence, row['name'])
            for va, size in evidence:
                self.assertEqual(va, int(row['va'], 16), row['name'])
                self.assertIn(size, (None, row['size']), row['name'])
            # the strict compare spans the whole retail extent
            self.assertEqual(row['expected'][1], row['size'], row['name'])
            self.assertTrue(row.get('window'), row['name'])

    def test_malformed_tables_are_rejected(self):
        cases = [
            ({'rows': []}, 'sentinels'),
            ({'sentinels': [dict(ROW, va='zz')]}, 'not hex'),
            ({'sentinels': [dict(ROW, size='16')]}, 'size must be a int'),
            ({'sentinels': [dict(ROW, expected=[17, 16])]}, r'\[matching, compared\]'),
            ({'sentinels': [dict(ROW, expected=[16])]}, r'\[matching, compared\]'),
            ({'sentinels': [ROW, ROW]}, 'listed twice'),
            ({'sentinels': [{k: v for k, v in ROW.items() if k != 'symbol'}]}, 'symbol must be a str'),
        ]
        with tempfile.TemporaryDirectory() as td:
            path = Path(td) / 'table.json'
            for table, message in cases:
                path.write_text(json.dumps(table))
                with self.assertRaisesRegex(sentinels.TableError, message):
                    sentinels.load_table(path)


class MeasureTests(unittest.TestCase):
    def measure(self, outcome, row=ROW):
        def fake(*args, **kwargs):
            if isinstance(outcome, Exception):
                raise outcome
            return row['symbol'], outcome, None, None
        with mock.patch.object(match_one, 'score', fake):
            return sentinels.measure(row, vc6_root='vc6', pe=None, workdir=Path('.'))

    def test_statuses(self):
        exact = {'mode': 'strict', 'matching': 16, 'compared': 16, 'exact': True}
        self.assertEqual(self.measure(exact)['status'], 'unchanged')
        self.assertEqual(self.measure(dict(exact, matching=15))['status'], 'changed')
        # an improvement moves the window too, so it is a change to review
        self.assertEqual(self.measure(exact, dict(ROW, expected=[15, 16]))['status'], 'changed')
        self.assertEqual(self.measure(dict(exact, mode='normalized'))['status'], 'changed')
        self.assertEqual(self.measure(dict(exact, strict_error='relocation'))['error'], 'strict: relocation')
        self.assertEqual(self.measure(match_one.CompileError('C2065'))['error'], 'compile: C2065')
        self.assertEqual(self.measure(IndexError('no symbol'))['error'], 'IndexError: no symbol')


class CommandLineTests(unittest.TestCase):
    def run_main(self, argv, statuses=None, env=('vc6', 'mcm2.exe')):
        statuses = statuses or {}
        seen = []

        def fake_measure(row, **kwargs):
            seen.append(row['name'])
            status = statuses.get(row['name'], 'unchanged')
            actual = row['expected'] if status == 'unchanged' else [0, row['size']]
            return dict(row, status=status, mode='strict', actual=actual, exact=False)

        variables = {k: v for k, v in os.environ.items() if k not in ('VC6_ROOT', 'MCM2_EXE')}
        if env:
            variables.update(VC6_ROOT=env[0], MCM2_EXE=env[1])
        out, err = io.StringIO(), io.StringIO()
        with mock.patch.dict(os.environ, variables, clear=True), \
                mock.patch.object(sentinels, 'measure', fake_measure), \
                mock.patch('mcm2tool.pe.PEImage', lambda path: object()), \
                contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = sentinels.main(argv)
        return code, out.getvalue(), seen

    def test_exit_codes_and_reports(self):
        names = [row['name'] for row in sentinels.load_table()]
        code, out, seen = self.run_main([])
        self.assertEqual((code, seen), (0, names))
        self.assertTrue(out.endswith('6 sentinels, 0 changed or failed\n'), out)
        code, out, _ = self.run_main(['--json'], {names[3]: 'changed'})
        self.assertEqual((code, json.loads(out)['changed']), (1, 1))
        code, out, _ = self.run_main([], {names[0]: 'changed'})
        self.assertIn('CHANGED    ' + names[0], out)

    def test_only_and_missing_inputs(self):
        code, _, seen = self.run_main(['--only', 'AddCircuitRow', '--only', 'ReadLight'])
        self.assertEqual((code, seen), (0, ['PCStartupDlg::AddCircuitRow', 'Scene::ReadLight']))
        self.assertEqual(self.run_main(['--only', 'NoSuchFunction'])[0], 2)
        self.assertEqual(self.run_main([], env=None)[0], 2)


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE'),
                     'requires authentic VC6 and private retail')
class RealSentinelTests(unittest.TestCase):
    def test_every_sentinel_holds_its_expected_score(self):
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            code = sentinels.main(['--json'])
        report = json.loads(out.getvalue())
        self.assertEqual({r['name']: r['status'] for r in report['sentinels']},
                         {r['name']: 'unchanged' for r in sentinels.load_table()}, report)
        self.assertEqual(code, 0)


if __name__ == '__main__':
    unittest.main()
