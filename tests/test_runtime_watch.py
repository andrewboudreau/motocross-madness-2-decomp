"""The runtime's memory watch, poke and breakpoints (runtime/d3drm/watch.c) without the game.

tests/fixtures/runtime_watch_harness.c includes watch.c, stubs the rest of the
runtime, and checks the watch-list and poke parsers, change logging through
pointer hops and vtable guards (a null hop and a failed guard read `-`), busy
summaries, a poke at a frame, and a hardware write and execute breakpoint on
its own thread. A second run without MCM2_WATCH checks that nothing happens.
tools/watchlog_report.py then summarises the log the harness wrote, and the
watch lists tools/runtime_watchlist.py writes for a synthetic tree must load
without an error.
"""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
HARNESS = 'tests/fixtures/runtime_watch_harness.c'


def vc6_root():
    for candidate in (os.environ.get('VC6_ROOT'), ROOT / 'work' / 'vc6sp3-disc'):
        if candidate and (Path(candidate) / 'VC98' / 'BIN' / 'CL.EXE').is_file():
            return Path(candidate)
    return None


@unittest.skipUnless(os.name == 'nt' and vc6_root(), 'needs VC6 on Windows')
class WatchHarnessTests(unittest.TestCase):
    def test_harness_passes(self):
        root = vc6_root()
        vc98 = root / 'VC98'
        env = dict(os.environ)
        env['INCLUDE'] = f'{vc98 / "INCLUDE"};{ROOT / "runtime" / "d3drm"}'
        env['LIB'] = str(vc98 / 'LIB')
        env['PATH'] = os.pathsep.join([str(vc98 / 'BIN'), str(root / 'COMMON' / 'MSDEV98' / 'BIN'),
                                       env.get('PATH', '')])
        with tempfile.TemporaryDirectory(prefix='mcm2-watch-') as directory:
            exe = Path(directory) / 'harness.exe'
            build = subprocess.run(
                [str(vc98 / 'BIN' / 'CL.EXE'), '/nologo', '/O2', '/MT', '/W3', f'/Fo{directory}\\',
                 f'/Fe{exe}', str(ROOT / HARNESS), 'kernel32.lib', 'user32.lib'],
                cwd=directory, env=env, capture_output=True, text=True, encoding='latin1')
            self.assertEqual(build.returncode, 0, build.stdout + build.stderr)
            self.assertNotIn('warning', build.stdout)
            run_env = {k: v for k, v in os.environ.items() if k not in ('MCM2_WATCH', 'MCM2_POKE')}
            unset = subprocess.run([str(exe), 'unset'], cwd=directory, env=run_env,
                                   capture_output=True, text=True, timeout=60)
            watched = subprocess.run([str(exe)], cwd=directory, env=run_env, capture_output=True,
                                     text=True, timeout=60)
            for result in (unset, watched):
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                self.assertNotIn('FAIL', result.stdout)
                self.assertIn('passed: 0 failure(s)', result.stdout)
            report = subprocess.run(
                [sys.executable, str(ROOT / 'tools/watchlog_report.py'),
                 str(Path(directory) / 'watchlog.txt'), '--json', str(Path(directory) / 'r.json')],
                cwd=ROOT, capture_output=True, text=True)
            self.assertEqual(report.returncode, 0, report.stdout + report.stderr)
            names = json.loads((Path(directory) / 'r.json').read_text())['names']
            # the lists tools/runtime_watchlist.py writes load without an error
            from test_runtime_watchlist import make_tree
            from tools import runtime_watchlist
            tree = Path(directory) / 'tree'
            tree.mkdir()
            self.assertEqual(runtime_watchlist.main(make_tree(tree)), 0)
            for name, expected in (('watch.txt', 'parsed 6 entries, 0 break, 0 error(s)'),
                                   ('break-slots-1.txt', 'parsed 7 entries, 1 break, 0 error(s)')):
                parsed = subprocess.run([str(exe), 'parse', str(tree / 'out' / name)], cwd=directory,
                                        env=run_env, capture_output=True, text=True, timeout=60)
                self.assertEqual(parsed.returncode, 0, parsed.stdout)
                self.assertIn(expected, parsed.stdout)
        self.assertEqual(names['obj.level']['values'], ['-2', '40', '-'])
        self.assertEqual(names['ticker']['numeric'], {'min': 0.0, 'max': 199.0})
        self.assertTrue(names['obj.count']['writers'])
        self.assertEqual(names['target']['executions'][0]['hits'], 2)
        self.assertEqual(names['obj.wrong']['changes'], 0)
        self.assertEqual(names['ticker']['near_marks'], [1])


class WatchlogReportTests(unittest.TestCase):
    def test_several_marks(self):
        # Every name gets its near marks even when the log holds more than one mark
        # (the change frames used to be popped once per mark).
        from tools import watchlog_report
        log = '\n'.join([
            '10\t0\tM100\tmark\t-\t\t1\tScroll Lock',
            '20\t0\tM100\tchange\ta\t0\t1\t',
            '400\t0\tM100\tmark\t-\t\t2\tScroll Lock',
            '410\t0\tM100\tchange\ta\t1\t2\t',
            '420\t0\tM100\tchange\tb\t0\t5\t',
            '2000\t0\tM100\tchange\tc\t0\t7\t',
        ])
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / 'watchlog.txt'
            path.write_text(log + '\n')
            names = watchlog_report.report(watchlog_report.parse(path), ([], []), {})['names']
        self.assertEqual(names['a']['near_marks'], [1, 2])
        self.assertEqual(names['b']['near_marks'], [2])
        self.assertEqual(names['c']['near_marks'], [])


if __name__ == '__main__':
    unittest.main()
