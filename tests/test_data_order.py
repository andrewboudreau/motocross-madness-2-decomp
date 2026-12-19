"""tools/data_order.py: the identifier hash, symbol keys and the predicted .bss order (no VC6)."""
import json
from pathlib import Path
import tempfile
import unittest

from tools import data_order as do


class HashTest(unittest.TestCase):
    def test_hash_steps(self):
        self.assertEqual(do.identifier_hash('a'), 97)
        # (97 << 2) + (97 >> 4) + 98
        self.assertEqual(do.identifier_hash('ab'), 492)
        # past 16 bits the fold mixes the high half in
        h = do.identifier_hash('kVec3Zero')
        self.assertEqual(h, 0x0099ccb1)
        self.assertEqual(do.folded_hash('kVec3Zero'), 0x0099 ^ 0xccb1)
        self.assertEqual(do.bucket('kVec3Zero'), (0x0099 ^ 0xccb1) & 0x3ff)

    def test_measured_ties_and_non_ties(self):
        # measured with VC6: ae/ba share a bucket, jy/pa do not (the >> 4 term)
        self.assertEqual(do.bucket('ae'), do.bucket('ba'))
        self.assertLess(do.bucket('jy'), do.bucket('pa'))

    def test_constant_vector_names(self):
        self.assertEqual(do.predict(['kVec3Zero', 'kVec3XAxis', 'kVec3YAxis', 'kVec3ZAxis']),
                         ['kVec3Zero', 'kVec3ZAxis', 'kVec3XAxis', 'kVec3YAxis'])


class SymbolKeyTest(unittest.TestCase):
    def test_file_static_and_global_hash_the_identifier(self):
        self.assertEqual(do.walk_path('_s_frameCount'), [('s_frameCount', 1024)])
        self.assertEqual(do.walk_path('?g_score@@3HA'), [('g_score', 1024)])
        self.assertEqual(do.walk_key('?g_BitReaderWord@@3IA'), (do.bucket('g_BitReaderWord'),))

    def test_class_member_and_local_static_hash_the_decorated_name(self):
        self.assertEqual(do.walk_path('?s_count@Registry@@2HA'), [('?s_count@Registry@@2HA', 1024)])
        self.assertEqual(do.walk_path('?m@C@@0PAVR@@A'), [('?m@C@@0PAVR@@A', 1024)])
        local = '_?s_calls@?1??CountCall@@YAHXZ@4HA'
        self.assertEqual(do.walk_path(local), [(local[1:], 1024)])

    def test_namespace_member_walks_inside_its_namespace(self):
        self.assertEqual(do.walk_path('?s_level@Config@@3HA'), [('Config', 1024), ('s_level', 256)])
        self.assertEqual(do.walk_path('?x@Inner@Outer@@3HA'), [('Outer', 1024), ('Inner', 256), ('x', 256)])

    def test_rename_symbol(self):
        self.assertEqual(do.rename_symbol('_s_old', 's_old', 's_new'), '_s_new')
        self.assertEqual(do.rename_symbol('?g_old@@3HA', 'g_old', 'g_new'), '?g_new@@3HA')
        self.assertEqual(do.rename_symbol('?g_older@@3HA', 'g_old', 'g_new'), '?g_older@@3HA')


class PredictTest(unittest.TestCase):
    def test_same_bucket_later_declaration_first(self):
        self.assertEqual(do.predict(['_ae', '_ba']), ['_ba', '_ae'])
        self.assertEqual(do.predict(['_ba', '_ae']), ['_ae', '_ba'])

    def test_zero_constants_follow_in_definition_order(self):
        self.assertEqual(do.predict(['_b', '_zz', '_a', '_c'], ['_zz', '_a']), ['_b', '_c', '_zz', '_a'])

    def test_namespace_block_sits_at_the_namespace_bucket(self):
        names = ['_kVec3Zero', '?s_level@Config@@3HA', '?s_volume@Config@@3HA', '_kVec3ZAxis']
        # Config (181) comes after kVec3ZAxis (146); inside it s_volume (199) before s_level (225)
        self.assertEqual(do.predict(names), ['_kVec3Zero', '_kVec3ZAxis', '?s_volume@Config@@3HA',
                                             '?s_level@Config@@3HA'])

    def test_inversions_and_tail(self):
        keys = [(1,), (5,), (9,), (3,), (2,)]
        self.assertEqual(do.zero_tail(keys), 3)
        self.assertEqual(do.inversions([(2,), (1,)]), [(0, 1)])


class RetailReportTest(unittest.TestCase):
    def test_retail_orders_by_va_without_literals(self):
        rows = [{'symbol': '_b', 'object': 'u.obj', 'section': '.bss', 'retail_va': '0x00600010'},
                {'symbol': '_a', 'object': 'u.obj', 'section': '.bss', 'retail_va': '0x00600000'},
                {'symbol': '??_C@_00A@?$AA@', 'object': 'u.obj', 'section': '.bss', 'retail_va': '0x00600020'},
                {'symbol': '_c', 'object': 'u.obj', 'section': '.data', 'retail_va': '0x00500000'},
                {'symbol': '_d', 'object': 'u.obj', 'section': '.bss', 'retail_va': None}]
        with tempfile.TemporaryDirectory() as tmp:
            report = Path(tmp) / 'report.json'
            report.write_text(json.dumps({'rows': rows}))
            orders = do.retail_orders(report)
        self.assertEqual([r['symbol'] for r in orders['u.obj']], ['_a', '_b'])


if __name__ == '__main__':
    unittest.main()
