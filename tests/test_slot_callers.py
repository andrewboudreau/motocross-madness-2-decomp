"""tools/slot_callers.py on synthetic code: no private inputs."""
import unittest

from tools import slot_callers as SC

BASE = 0x401000
# mov eax, [ecx]; call [eax+0x138]; call [eax+0x13c]; call [esp+0x138]; call [eax+8]; ret
CODE = bytes.fromhex('8b01' 'ff9038010000' 'ff903c010000' 'ff942438010000' 'ff5008' 'c3')


class SlotCallTests(unittest.TestCase):
    def test_finds_calls_through_the_slot_offsets_only(self):
        found = [(va, disp) for va, disp, _ in SC.slot_calls(CODE, BASE, {0x138, 0x13c})]
        self.assertEqual(found, [(BASE + 2, 0x138), (BASE + 8, 0x13c)])     # not the esp-based call

    def test_small_slots_use_the_short_displacement(self):
        found = [(va, disp, text) for va, disp, text in SC.slot_calls(CODE, BASE, {8})]
        self.assertEqual(found, [(BASE + 0x15, 8, 'call dword ptr [eax + 8]')])

    def test_containing_names_the_nearest_bound_function_below(self):
        functions = [(0x401000, '?A@@YAXXZ'), (0x401100, '?B@@YAXXZ')]
        self.assertEqual(SC.containing(functions, 0x401108), '?B@@YAXXZ (0x00401100+0x8)')
        self.assertEqual(SC.containing(functions, 0x400fff), '?')


if __name__ == '__main__':
    unittest.main()
