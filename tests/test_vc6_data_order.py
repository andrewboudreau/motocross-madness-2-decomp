"""VC6 SP3 /O2 data placement: the .bss walk and .data definition order (docs/compiler/DATA_ORDER.md).

Compiles tests/fixtures/vc6_data_order.cpp with the build's profile and reads the order and
offsets of its .bss and .data symbols.
"""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from mcm2tool.coff import CoffObject
from tools import data_order

ROOT = Path(__file__).resolve().parents[1]
FIXTURE = ROOT / 'tests/fixtures/vc6_data_order.cpp'

# the fixture's walked .bss symbols in declaration order (class members at the class body)
DECLARED = ['_kVec3Zero', '_kVec3XAxis', '_kVec3YAxis', '_kVec3ZAxis',
            '_s_lastTime', '?g_score@@3HA', '_s_frameCount', '?g_lives@@3HA', '_ae', '_ba',
            '?s_count@Registry@@2HA', '?s_shared@Registry@@2HA',
            '?s_level@Config@@3HA', '?s_volume@Config@@3HA',
            '_?s_calls@?1??CountCall@@YAHXZ@4HA']
ZERO = ['_s_zeroB', '_s_zeroA']


def section_order(obj, name):
    """[(offset, symbol)] of the named section's symbols, by offset."""
    index = {s.index for s in obj.sections if s.name == name}
    return sorted((s.value, s.name) for s in obj.symbols
                  if s.section_number in index and s.storage_class in (2, 3)
                  and not s.name.startswith(('.', '$', '??_C@')))


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT'), 'requires native VC6')
class Vc6DataOrderTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory(prefix='mcm2-data-order-')
        obj = Path(cls.tmp.name) / 'vc6_data_order.obj'
        result = subprocess.run([sys.executable, str(ROOT / 'tools/compile.py'), str(FIXTURE), '-o', str(obj),
                                 '--vc6-root', os.environ['VC6_ROOT'], '--profile', 'vc6_o2_mt'],
                                cwd=ROOT, capture_output=True, text=True, encoding='latin-1',
                                env={**os.environ, 'PYTHONPATH': str(ROOT)})
        if result.returncode:
            raise AssertionError(result.stdout + result.stderr)
        cls.obj = CoffObject(obj)
        cls.bss = section_order(cls.obj, '.bss')
        cls.bss_names = [n for _, n in cls.bss]

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def test_bss_follows_the_walk_then_the_zero_constants(self):
        self.assertEqual(self.bss_names, data_order.predict(DECLARED + ZERO, ZERO))
        self.assertEqual(self.bss_names, [
            '_kVec3Zero', '_kVec3ZAxis', '?s_volume@Config@@3HA', '?s_level@Config@@3HA',
            '_s_frameCount', '?g_lives@@3HA', '_?s_calls@?1??CountCall@@YAHXZ@4HA', '_ba', '_ae',
            '_s_lastTime', '?s_count@Registry@@2HA', '_kVec3XAxis', '?g_score@@3HA', '_kVec3YAxis',
            '?s_shared@Registry@@2HA', '_s_zeroB', '_s_zeroA'])

    def test_constant_vectors_order_by_their_identifiers(self):
        vectors = [n for n in self.bss_names if n.startswith('_kVec3')]
        self.assertEqual(vectors, ['_kVec3Zero', '_kVec3ZAxis', '_kVec3XAxis', '_kVec3YAxis'])

    def test_same_bucket_puts_the_later_declaration_first(self):
        self.assertEqual(data_order.bucket('ae'), data_order.bucket('ba'))
        self.assertLess(self.bss_names.index('_ba'), self.bss_names.index('_ae'))

    def test_twelve_byte_objects_are_eight_byte_aligned(self):
        offsets = [v for v, n in self.bss if n.startswith('_kVec3')]
        self.assertTrue(all(v % 8 == 0 for v in offsets), offsets)

    def test_initialised_data_keeps_definition_order(self):
        self.assertLess(data_order.bucket('s_dataLate'), data_order.bucket('s_dataEarly'))
        self.assertEqual([n for _, n in section_order(self.obj, '.data')], ['_s_dataEarly', '_s_dataLate'])

    def test_check_object_accepts_the_walk_part(self):
        rows = data_order.check_object(Path(self.tmp.name) / 'vc6_data_order.obj')
        self.assertEqual(len(rows), 1)
        # the zero constants break the walk order at the tail, where check_object places it
        self.assertFalse(rows[0]['ok'])
        self.assertEqual(rows[0]['symbols'][rows[0]['tail_from']:], ZERO)


if __name__ == '__main__':
    unittest.main()
