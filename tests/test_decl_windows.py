"""tools/decl_windows.py: shift alignment, windows and the subset solver (no VC6)."""
import unittest

from tools import decl_windows as dw


def rotated(scores, added):
    """The map of a tree with `added` typedef-equivalents more ahead of the function."""
    return [scores[(k + added) % dw.PERIOD] for k in range(dw.PERIOD)]


class DeclWindowsTest(unittest.TestCase):
    # good at 0..9 and 40..63, bad at 10..39
    BASE = [5 if (k < 10 or k >= 40) else 3 for k in range(64)]
    # an irregular pattern, so one shift lines it up
    OTHER = [7 if k in (3, 4, 11, 30, 31, 50) else 9 for k in range(64)]

    def test_shift_reads_added_declarations(self):
        self.assertEqual(dw.shift(self.OTHER, rotated(self.OTHER, 13)), 13)
        self.assertEqual(dw.shift(self.OTHER, rotated(self.OTHER, -2)), 62)
        self.assertEqual(dw.shift(self.OTHER, self.OTHER), 0)

    def test_shift_is_none_when_ambiguous_or_unaligned(self):
        flat = [1] * 64
        self.assertIsNone(dw.shift(flat, flat))
        self.assertIsNone(dw.shift(self.OTHER, [9] * 64))

    def test_bad_shifts(self):
        self.assertEqual(dw.bad_shifts(self.BASE), list(range(10, 33)) + list(range(-31, -24)))

    def test_solve_finds_compensating_edits(self):
        base = {'a': self.BASE, 'b': self.OTHER}
        edits = {
            'held': {'a': 13, 'b': 13},      # alone: a moves out (13 is bad)
            'merge': {'a': 64 - 13, 'b': 64 - 13},  # cancels it
            'tiny': {'a': 1, 'b': 1},        # holds alone
        }
        subsets = dw.solve(base, edits)
        self.assertIn(('held', 'merge'), subsets)
        self.assertNotIn(('held',), subsets)
        self.assertEqual(subsets[-1], ())

    def test_unknown_shift_blocks_unless_flat(self):
        base = {'a': self.BASE, 'flat': [4] * 64}
        edits = {'e': {'a': 2, 'flat': None}, 'f': {'a': None, 'flat': 0}}
        subsets = dw.solve(base, edits)
        self.assertIn(('e',), subsets)
        self.assertNotIn(('f',), subsets)


if __name__ == '__main__':
    unittest.main()
