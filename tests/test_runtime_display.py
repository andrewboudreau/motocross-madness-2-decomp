"""The runtime's emulated full screen against fake DirectDraw objects (issue #36).

tests/fixtures/runtime_display_harness.c links runtime/d3drm/present.c and
vtrace.c with VC6 and checks that the emulated mode list holds no mode larger
than the game's Direct3D devices accept (2048 on each side), that releasing
the emulated primary destroys its back buffer and that buffer's Z-buffer, and
that a second Z-buffer attached to the same surface replaces the first.
"""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
SOURCES = ['tests/fixtures/runtime_display_harness.c', 'runtime/d3drm/present.c',
           'runtime/d3drm/vtrace.c']


def vc6_root():
    for candidate in (os.environ.get('VC6_ROOT'), ROOT / 'work' / 'vc6sp3-disc'):
        if candidate and (Path(candidate) / 'VC98' / 'BIN' / 'CL.EXE').is_file():
            return Path(candidate)
    return None


@unittest.skipUnless(os.name == 'nt' and vc6_root(), 'needs VC6 on Windows')
class EmulatedDisplayTests(unittest.TestCase):
    def test_harness_passes(self):
        root = vc6_root()
        vc98 = root / 'VC98'
        env = dict(os.environ)
        env['INCLUDE'] = f'{vc98 / "INCLUDE"};{ROOT / "runtime" / "d3drm"}'
        env['LIB'] = str(vc98 / 'LIB')
        env['PATH'] = os.pathsep.join([str(vc98 / 'BIN'), str(root / 'COMMON' / 'MSDEV98' / 'BIN'),
                                       env.get('PATH', '')])
        with tempfile.TemporaryDirectory(prefix='mcm2-display-') as directory:
            exe = Path(directory) / 'harness.exe'
            build = subprocess.run(
                [str(vc98 / 'BIN' / 'CL.EXE'), '/nologo', '/O2', '/MT', '/W3',
                 f'/Fo{directory}\\', f'/Fe{exe}', *[str(ROOT / s) for s in SOURCES],
                 'kernel32.lib', 'user32.lib', 'gdi32.lib'],
                cwd=directory, env=env, capture_output=True, text=True, encoding='latin1')
            self.assertEqual(build.returncode, 0, build.stdout + build.stderr)
            run_env = {k: v for k, v in os.environ.items() if k != 'MCM2_NATIVE_FULLSCREEN'}
            result = subprocess.run([str(exe)], cwd=directory, env=run_env, capture_output=True,
                                    text=True, timeout=60)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertNotIn('FAIL', result.stdout)
        self.assertIn('passed: 0 failure(s)', result.stdout)


if __name__ == '__main__':
    unittest.main()
