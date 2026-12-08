"""tools/comdat_selection.py: the map's inline flag, direct references,
selection mismatches and (with MCM2_EXE) retail's classified copies."""
import os
import struct
import unittest
from pathlib import Path

from tools import comdat_selection as cs

MAP = """\
  Address         Publics by Value              Rva+Base     Lib:Object

 0001:00000940       ?GetRefCount@BaseObject@@UAEHXZ 00401940 f i ArcadeObject.obj
 0001:00063e90       ?DetectSubtype@PCKeyboardDevice@@UAEXXZ 00464e90 f   PCInputDeviceType.obj
 0001:00063f00       _memset                    00464f00 f   LIBCMT:memset.obj
 0003:00000010       ?g_value@@3HA              00560010     Globals.obj

 Static symbols

 0001:00001060       _$E13                      00402060 f   AuralScape.obj
"""


def rel32(site: int, target: int) -> bytes:
    return struct.pack('<i', target - (site + 5))


class MapFunctionsTests(unittest.TestCase):
    def test_inline_flag_objects_and_library_members(self):
        functions = cs.map_functions(MAP)
        self.assertEqual(functions['?GetRefCount@BaseObject@@UAEHXZ'], (0x401940, True, 'ArcadeObject.obj'))
        self.assertEqual(functions['?DetectSubtype@PCKeyboardDevice@@UAEXXZ'],
                         (0x464e90, False, 'PCInputDeviceType.obj'))
        self.assertEqual(functions['_$E13'], (0x402060, False, 'AuralScape.obj'))
        self.assertNotIn('_memset', functions)
        self.assertNotIn('?g_value@@3HA', functions)


class DirectReferenceTests(unittest.TestCase):
    BASE = 0x401000

    def code(self) -> bytes:
        code = bytearray(b'\x90' * 0x40)
        code[0x00:0x05] = b'\xe8' + rel32(0x401000, 0x401030)   # call
        code[0x08:0x0d] = b'\xe9' + rel32(0x401008, 0x401030)   # tail jump
        code[0x10:0x15] = b'\xe9' + rel32(0x401010, 0x401020)   # an initializer thunk
        code[0x20] = 0xc3                                        # its body
        code[0x30] = 0xc3
        return bytes(code)

    def test_calls_and_jumps(self):
        refs = cs.direct_references([(self.BASE, self.code())])
        self.assertEqual(refs[0x401030], [(0x401000, 'call'), (0x401008, 'jmp')])
        self.assertEqual(refs[0x401020], [(0x401010, 'jmp')])
        only = cs.direct_references([(self.BASE, self.code())], [0x401030])
        self.assertEqual(set(only), {0x401030})

    def test_initializer_bodies(self):
        refs = cs.direct_references([(self.BASE, self.code())])
        self.assertTrue(cs.is_initializer_body(0x401020, refs))
        self.assertFalse(cs.is_initializer_body(0x401030, refs))
        self.assertFalse(cs.is_initializer_body(0x401040, refs))


class MismatchTests(unittest.TestCase):
    PAIRS = (cs.CopyPair('ret', b'\xc3', 0x100, 0x200),)

    def test_selection_must_match_the_copy(self):
        functions = {'Inline': (0x10, True, 'a.obj'), 'Outline': (0x20, False, 'b.obj'),
                     'Wrong': (0x20, False, 'c.obj'), 'Other': (0x30, False, 'd.obj')}
        claims = {'Inline': {(0x100, 'binding')},
                  'Outline': {(0x200, 'slot 3 of ??_7X@@6B@')},
                  'Wrong': {(0x100, 'slot 1 of ??_7Y@@6B@'), (0x100, 'binding')},
                  'Other': {(0x300, 'binding')},
                  'Unbuilt': {(0x100, 'binding')}}
        found, agree = cs.mismatches(functions, claims, self.PAIRS)
        self.assertEqual([(m.symbol, m.retail, m.inline, m.obj, m.how) for m in found],
                         [('Wrong', 0x100, False, 'c.obj', ('binding', 'slot 1 of ??_7Y@@6B@'))])
        self.assertEqual(dict(agree), {0x100: 1, 0x200: 1})


@unittest.skipUnless(os.environ.get('MCM2_EXE') and Path(os.environ['MCM2_EXE']).is_file(),
                     'MCM2_EXE (retail image) not set')
class RetailCopyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        from mcm2tool.pe import PEImage
        cls.image = PEImage(os.environ['MCM2_EXE'])
        cls.problems, cls.refs, cls.targets = cs.check_retail(cls.image)

    def test_each_pair_is_its_body_twice(self):
        self.assertEqual(self.problems, [])

    def test_direct_references(self):
        def kinds(va):
            return sorted(kind for _site, kind in self.refs.get(va, ()))
        self.assertEqual(kinds(0x00464e90), ['call'] * 10 + ['jmp'] * 4)
        self.assertEqual(kinds(0x00464e80), ['call'] * 41)
        self.assertEqual(kinds(0x00467ae0), ['call'])
        self.assertEqual(kinds(0x00478fe0), ['call'])
        self.assertEqual(kinds(0x004673b0), ['call'] * 3)

    def test_no_other_shared_short_body(self):
        self.assertEqual(cs.unclassified_shared_bodies(self.image, self.targets), {})


if __name__ == '__main__':
    unittest.main()
