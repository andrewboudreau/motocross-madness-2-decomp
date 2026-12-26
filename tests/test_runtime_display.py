"""The runtime's emulated full screen against fake DirectDraw objects (issue #36).

tests/fixtures/runtime_display_harness.c links runtime/d3drm/present.c and
vtrace.c with VC6 and checks that the emulated mode list is the fixed table,
byte for byte the same whatever the system's DirectDraw lists, in the game's
own sort order (640x480x16 at index 12, nothing over 2048 on a side), that
it honours a filter descriptor, that SetDisplayMode and the emulated primary
take every listed mode, that releasing the emulated primary destroys its back
buffer and that buffer's Z-buffer, and that a second Z-buffer attached to the
same surface replaces the first. It also checks the log of what a fake
DirectInput mouse delivered. A second run with MCM2_NATIVE_FULLSCREEN=1
checks that the system's modes then pass through unchanged.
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
            emulated = subprocess.run([str(exe)], cwd=directory, env=run_env, capture_output=True,
                                      text=True, timeout=60)
            native = subprocess.run([str(exe), 'native'], cwd=directory,
                                    env=dict(run_env, MCM2_NATIVE_FULLSCREEN='1'),
                                    capture_output=True, text=True, timeout=60)
        for result in (emulated, native):
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertNotIn('FAIL', result.stdout)
            self.assertIn('passed: 0 failure(s)', result.stdout)
        self.assertIn('emulated mode table, 24 of 24 modes listed (12 8-bit, 12 16-bit); '
                      '640x480x16 is mode 12', emulated.stdout)
        self.assertIn('ok the emulation is off', native.stdout)
        self.assertRegex(emulated.stdout, r'mouse: 5 polls in \d+ ms, 3 moving, 1 failed; '
                         r'left 20 right 600 up 7 down 165, 1 presses; ')
        self.assertRegex(emulated.stdout, r'(?s)::Acquire -> 0x00000000.*mouse: 5 polls'
                         r'.*::Unacquire -> 0x00000000.*::Acquire -> 0x00000000')


if __name__ == '__main__':
    unittest.main()
