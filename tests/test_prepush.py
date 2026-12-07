"""tools/prepush.py: the step list, skipping without private inputs, stopping at the first failure."""
from __future__ import annotations

import contextlib
import io
import os
import sys
import unittest
from unittest import mock

from tools import prepush

ENV = {'VC6_ROOT': 'C:/vc6', 'MCM2_EXE': 'C:/game/mcm2.exe', 'PYTHONPATH': 'elsewhere', 'PATH': '/bin'}
INPUT_FREE = {'PATH': '/bin'}
GOOD = {
    'static-check': 'style-lint: PASS (9 flagged lines in 2 files, none above x)\n'
                    'static-check: PASS (1 Python files, 1 JSON files)\n',
    'progress': 'docs/DECOMPILATION_PROGRESS.md is up to date\n',
    'build': 'compiling 3 units\nLinked work/build/mcm2.exe; gameplay remains unverified.\n',
    'census': '12 bound retail functions, 900 retail bytes; 800 bytes at masked score 1.000\n'
              'Report: work/linked-accuracy/report.md\n',
    'registry': 'function-registry: 2 nonexact rows against the census of build-x (2 nonexact of 12): all equal\n',
    'audit': '# Binding audit\n\n3 files, 10 bindings, 0 findings.\n',
    'sentinels': 'unchanged  F  0x00401000  16/16\n6 sentinels, 0 changed or failed\n',
    'tests': '......\n----\nRan 6 tests in 0.1s\n\nOK\n',
}
SCRIPTS = {step.args[0]: step.name for step in prepush.STEPS}


class Stub:
    """A runner that answers each step from a table and records the calls."""

    def __init__(self, outputs=GOOD, codes=None):
        self.outputs, self.codes, self.calls = outputs, codes or {}, []

    def __call__(self, argv, env):
        name = SCRIPTS[argv[1]]
        self.calls.append((name, argv, env))
        return self.codes.get(name, 0), self.outputs[name]

    @property
    def names(self):
        return [name for name, _, _ in self.calls]


def run_main(*args):
    out = io.StringIO()
    with contextlib.redirect_stdout(out):
        code = prepush.main(list(args))
    return code, out.getvalue()


class StepTests(unittest.TestCase):
    def test_the_steps_follow_the_pre_push_routine(self):
        self.assertEqual(prepush.NAMES, ('static-check', 'progress', 'build', 'census', 'registry', 'audit',
                                         'sentinels', 'tests'))
        code, out = run_main('--list')
        self.assertEqual(code, 0)
        self.assertEqual([line.split()[0] for line in out.splitlines()], list(prepush.NAMES))
        self.assertIn('needs VC6_ROOT, MCM2_EXE', out)

    def test_commands_and_environments(self):
        steps = {step.name: step for step in prepush.STEPS}
        env = prepush.environment(steps['audit'], ENV)
        self.assertEqual(prepush.command(steps['audit'], env),
                         [sys.executable, 'tools/audit_bindings.py', '--retail', 'C:/game/mcm2.exe',
                          '--vc6-root', 'C:/vc6'])
        self.assertEqual(env['PYTHONPATH'].split(os.pathsep), [str(prepush.ROOT), 'elsewhere'])
        self.assertEqual(prepush.command(steps['build'], env)[1:], ['tools/build_game.py', '-j', '3'])
        # one strict census of the new build, and the registry checked against that report
        self.assertEqual(prepush.command(steps['census'], env)[1:],
                         ['tools/linked_accuracy.py', '--retail', 'C:/game/mcm2.exe', '--strict'])
        self.assertEqual(prepush.command(steps['registry'], env)[1:],
                         ['tools/function_registry.py', '--check-census', 'work/linked-accuracy/report.json'])
        tests_env = prepush.environment(steps['tests'], ENV)
        self.assertNotIn('VC6_ROOT', tests_env)
        self.assertNotIn('MCM2_EXE', tests_env)
        self.assertEqual(tests_env['PATH'], '/bin')
        self.assertEqual(prepush.command(steps['tests'], tests_env),
                         [sys.executable, '-m', 'unittest', 'discover', '-s', 'tests'])
        self.assertEqual(prepush.rerun_line(steps['tests']),
                         'PYTHONPATH=. env -u VC6_ROOT -u MCM2_EXE python -m unittest discover -s tests')
        self.assertEqual(prepush.rerun_line(steps['audit']),
                         'PYTHONPATH=. python tools/audit_bindings.py --retail "$MCM2_EXE" '
                         '--vc6-root "$VC6_ROOT"')

    def test_run_command_merges_stderr_and_returns_the_status(self):
        echoed = []
        code, output = prepush.run_command(
            [sys.executable, '-c', 'import sys; print("out"); sys.stderr.write("err\\n"); sys.exit(3)'],
            dict(os.environ), echoed.append)
        self.assertEqual(code, 3)
        self.assertEqual(sorted(output.split()), ['err', 'out'])
        self.assertEqual(''.join(echoed), output)


class RunTests(unittest.TestCase):
    def run_steps(self, env, outputs=GOOD, codes=None, steps=prepush.STEPS):
        stub, lines = Stub(outputs, codes), []
        code = prepush.run(steps, env, stub, out=lines.append)
        return code, lines, stub

    def test_every_step_passes_with_the_private_inputs(self):
        code, lines, stub = self.run_steps(ENV)
        self.assertEqual(code, 0)
        self.assertEqual(stub.names, list(prepush.NAMES))
        self.assertEqual([line.split()[:2] for line in lines[:-1]],
                         [['PASS', name] for name in prepush.NAMES])
        self.assertTrue(lines[0].endswith('static-check: PASS (1 Python files, 1 JSON files)'))
        self.assertTrue(lines[2].endswith('Linked work/build/mcm2.exe; gameplay remains unverified.'))
        self.assertTrue(lines[3].endswith('12 bound retail functions, 900 retail bytes; 800 bytes at masked score 1.000'))
        self.assertTrue(lines[4].endswith('(2 nonexact of 12): all equal'))
        self.assertTrue(lines[5].endswith('3 files, 10 bindings, 0 findings.'))
        self.assertTrue(lines[6].endswith('6 sentinels, 0 changed or failed'))
        self.assertTrue(lines[7].endswith('Ran 6 tests in 0.1s; OK'))
        self.assertEqual(lines[-1], 'prepush: PASS (8 passed, 0 skipped)')

    def test_steps_that_need_private_inputs_are_skipped_without_them(self):
        code, lines, stub = self.run_steps(INPUT_FREE)
        self.assertEqual(code, 0)
        self.assertEqual(stub.names, ['static-check', 'progress', 'tests'])
        self.assertEqual(lines[2], f'SKIP  {"build":<13} VC6_ROOT is not set')
        self.assertEqual(lines[3], f'SKIP  {"census":<13} VC6_ROOT and MCM2_EXE are not set')
        self.assertEqual(lines[5], f'SKIP  {"audit":<13} VC6_ROOT and MCM2_EXE are not set')
        self.assertEqual(lines[-1], 'prepush: PASS (3 passed, 5 skipped)')
        code, lines, stub = self.run_steps({'VC6_ROOT': 'C:/vc6'})
        self.assertEqual(stub.names, ['static-check', 'progress', 'build', 'tests'])
        self.assertEqual(lines[3], f'SKIP  {"census":<13} MCM2_EXE is not set')
        self.assertEqual(lines[5], f'SKIP  {"audit":<13} MCM2_EXE is not set')
        code, lines, stub = self.run_steps(dict(ENV, MCM2_EXE=''))
        self.assertEqual(stub.names, ['static-check', 'progress', 'build', 'tests'])

    def test_a_registry_finding_stops_the_run_after_the_census(self):
        finding = ('missing  0x00401000: nonexact in the census (0.950, 64 bytes, ?F@@YAXXZ) but no measured row\n'
                   'function-registry: 1 nonexact rows against the census of build-x (2 nonexact of 12): 1 missing\n')
        code, lines, stub = self.run_steps(ENV, dict(GOOD, registry=finding), {'registry': 1})
        self.assertEqual(code, 1)
        self.assertEqual(stub.names, ['static-check', 'progress', 'build', 'census', 'registry'])
        self.assertRegex(lines[-2], r'^FAIL  registry +\(\d+\.\ds\) exit 1; function-registry: .*: 1 missing$')
        self.assertTrue(lines[-1].endswith('python tools/function_registry.py --check-census '
                                           'work/linked-accuracy/report.json'))

    def test_the_first_failure_stops_the_run(self):
        code, lines, stub = self.run_steps(ENV, dict(GOOD, progress='x is stale; run: make progress\n'),
                                           {'progress': 1})
        self.assertEqual(code, 1)
        self.assertEqual(stub.names, ['static-check', 'progress'])
        self.assertIn('  | x is stale; run: make progress', lines)
        self.assertRegex(lines[-2], r'^FAIL  progress +\(\d+\.\ds\) exit 1$')
        self.assertTrue(lines[-1].startswith('prepush: FAIL at progress (1 passed, 0 skipped before it); '
                                             'rerun: '))
        self.assertTrue(lines[-1].endswith('tools/decompilation_progress.py --check'))

    def test_a_step_without_its_expected_line_fails(self):
        code, lines, stub = self.run_steps(ENV, dict(GOOD, build='compiling 3 units\n'))
        self.assertEqual(code, 1)
        self.assertEqual(stub.names[-1], 'build')
        self.assertTrue(lines[-2].endswith('no line matching /^Linked /'))
        code, lines, stub = self.run_steps(ENV, dict(GOOD, audit='3 files, 10 bindings, 2 findings.\n'))
        self.assertEqual(code, 1)
        self.assertEqual(stub.names[-1], 'audit')
        self.assertTrue(lines[-2].endswith('/; 3 files, 10 bindings, 2 findings.'))
        # a failing exit quotes the summary line too
        code, lines, _ = self.run_steps(ENV, dict(GOOD, audit='3 files, 10 bindings, 2 findings.\n'),
                                        {'audit': 1})
        self.assertRegex(lines[-2], r'^FAIL  audit +\(\d+\.\ds\) exit 1; 3 files, 10 bindings, 2 findings\.$')

    def test_the_failure_shows_the_end_of_the_output(self):
        output = ''.join(f'line {n}\n' for n in range(100))
        code, lines, _ = self.run_steps(ENV, dict(GOOD, tests=output), {'tests': 1})
        shown = [line for line in lines if line.startswith('  | ')]
        self.assertEqual(shown[0], '  | line 60')
        self.assertEqual(shown[-1], '  | line 99')

    def test_from_starts_at_the_named_step(self):
        stub = Stub()
        with mock.patch.object(prepush, 'run_command', lambda argv, env, echo: stub(argv, env)), \
                mock.patch.dict(os.environ, {'VC6_ROOT': 'C:/vc6', 'MCM2_EXE': 'C:/game/mcm2.exe'}):
            code, out = run_main('--from', 'audit')
        self.assertEqual(code, 0)
        self.assertEqual(stub.names, ['audit', 'sentinels', 'tests'])
        self.assertIn('prepush: PASS (3 passed, 0 skipped)', out)
        with contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit) as exit_:
            prepush.main(['--from', 'nosuch'])
        self.assertEqual(exit_.exception.code, 2)


if __name__ == '__main__':
    unittest.main()
