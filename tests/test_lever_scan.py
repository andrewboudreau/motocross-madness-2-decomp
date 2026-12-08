"""tools/lever_scan.py on synthetic signatures, histories, diffs and docs (no git history or VC6 needed)."""
import tempfile
import unittest
from pathlib import Path

from tools.lever_scan import (Matcher, added_blocks, canon, closures, doc_levers, insn_families, level, make_row,
                              mutation_kinds, names_va, parse_what, pick_levers, scan, shape_families)


def case(va, first, families, lever='', windows=()):
    return {'va': f'{va:#010x}', 'source': 'index', 'tu': 'x/Unit', 'class': 'c', 'note': '', 'first': first,
            'windows': [list(w) for w in windows], 'frame': None, 'families': sorted(families),
            'commit': 'abc', 'subject': 's', 'commit_message': '',
            'levers': [{'doc': 'U.md', 'section': '', 'category': '', 'source': 'closing', 'text': lever}]}


def row(retail, built, reason='', shape=None, va='0x00499999'):
    return make_row(va, 'src/krusty2/U.cpp', '?F@@', 100, 0.9, reason, retail, built, shape)


class SignatureTests(unittest.TestCase):
    def test_canon_writes_instructions_as_the_index_did(self):
        self.assertEqual(canon('mov eax, dword ptr [esp + 0x14]'), 'mov eax, [esp + N]')
        self.assertEqual(canon('fld dword ptr [esp]'), 'fld [esp + N]')
        self.assertEqual(canon('je 0x4bc5db'), 'je @')
        self.assertEqual(canon('jne @23'), 'jne @')
        self.assertEqual(canon('mov eax, dword ptr [0x56e26c]'), 'mov eax, [G]')
        self.assertEqual(canon('mov [esi], A'), 'mov [esi], G')
        self.assertEqual(canon('mov ecx, [esp + N]'), 'mov ecx, [esp + N]')
        self.assertIsNone(canon(None))

    def test_levels(self):
        a = ('mov eax, [esp + N]', 'mov ecx, [esp + N]')
        self.assertEqual(level(a, a), 4)
        self.assertEqual(level(a, ('mov edx, [esp + N]', 'mov ebx, [esp + N]')), 3)
        self.assertEqual(level(a, ('mov eax, [esi + 4]', 'mov ecx, [esp + N]')), 1)
        self.assertEqual(level(('fld [esp + N]', None), ('fld [ecx]', None)), 1)
        self.assertEqual(level(('fld [esp + N]', None), ('fld [esp + N]', 'fmul st(1)')), 0)   # missing side
        self.assertEqual(level(a, ('je @', 'jne @')), 0)

    def test_families_of_a_pair(self):
        self.assertEqual(insn_families('mov eax, [esp + N]', 'mov ecx, [esp + N]'), {'register'})
        self.assertEqual(insn_families('mov [esp + N], ebp', 'mov [esp + N], ebp'), {'frame-slot'})
        self.assertEqual(insn_families('fld [esp + N]', 'fld [eax + 4]'), {'x87-order'})
        self.assertEqual(insn_families('fmul st(1)', 'fld [esp + N]'), {'x87-form'})
        self.assertEqual(insn_families('je @', 'jne @'), {'control-flow'})
        self.assertEqual(insn_families('sub esp, 0x18', 'sub esp, 0x14'), {'frame-size'})
        self.assertEqual(insn_families('xor edi, edi', None), {'zero-register'})
        self.assertEqual(insn_families('push ebp', 'mov ebx, [esp + N]'), {'call'})

    def test_shape_families(self):
        self.assertEqual(shape_families({'diffs': [40, 10, 38, 9], 'calls': False}), {'frame-slot', 'call'})
        self.assertEqual(shape_families({'diffs': [40, 39, 12, 9], 'calls': True}), {'register'})
        self.assertEqual(shape_families(None), set())


class IndexNoteTests(unittest.TestCase):
    def test_pair_adds_and_frame(self):
        sig = parse_what('12 code diffs: `mov edi, ecx` vs `mov ebp, ecx`; retail adds `mov ebx, [esp + N]`; '
                         'frame 0x14 vs 0x18')
        self.assertEqual(sig['first'], ('mov ebp, ecx', 'mov edi, ecx'))        # (retail, ours)
        self.assertEqual(sig['frame'], (0x18, 0x14))
        self.assertEqual(sig['windows'], [['mov ebp, ecx'], ['mov edi, ecx'], ['mov ebx, [esp + N]']])

    def test_lacks_and_bare_counts(self):
        sig = parse_what('54 code diffs: retail lacks `mov eax, fs:[X] ; push -1 ; push A`; slots differ')
        self.assertEqual(sig['first'], (None, 'mov eax, fs:[x]'))
        self.assertTrue(sig['slots'])
        self.assertIsNone(parse_what('15 code diffs')['first'])


class HistoryTests(unittest.TestCase):
    def test_closures(self):
        history = [('a', 'd1', 's', {1: 'r1', 2: 'r2', 4: 'r4'}),
                   ('b', 'd2', 's', None),                  # the file absent: closes nothing
                   ('c', 'd3', 's', {2: 'r2', 4: 'r4b'}),
                   ('d', 'd4', 's', {2: 'r2', 3: 'r3'})]
        got = {c['va']: (c['commit'], c['row']) for c in closures(history, {1, 3, 4})}
        self.assertEqual(got, {1: ('c', 'r1'), 4: ('d', 'r4b')})    # 2 is not exact; 3 is still listed

    def test_added_blocks(self):
        diff = ('diff --git a/docs/FOO.md b/docs/FOO.md\n--- a/docs/FOO.md\n+++ b/docs/FOO.md\n@@ -1,0 +2,5 @@\n'
                '+- `0x00401000`, exact once `x` is declared in the loop.\n+  It frees a slot.\n'
                '+- Unrelated bullet.\n+| table | `0x00401000` |\n+## Heading\n@@ -9 +11 @@\n-old\n+New paragraph.\n')
        self.assertEqual(added_blocks(diff), [
            ('docs/FOO.md', '- `0x00401000`, exact once `x` is declared in the loop. It frees a slot.'),
            ('docs/FOO.md', '- Unrelated bullet.'), ('docs/FOO.md', 'New paragraph.')])

    def test_names_va(self):
        self.assertTrue(names_va('slot 3 `0x401000` is exact', 0x401000))
        self.assertTrue(names_va('`0x00401000`', 0x401000))
        self.assertFalse(names_va('`0x4010001`', 0x401000))


class DocTests(unittest.TestCase):
    def test_doc_levers(self):
        with tempfile.TemporaryDirectory() as tmp:
            docs = Path(tmp)
            (docs / 'VC6_MATCHING.md').write_text(
                '# VC6\n\n## Source-shape levers\n\nFrame slots:\n\n- Declaring `count` in each block shares one '
                'slot (`0x0049a8b0`).\n\nControl flow:\n\n- A guarded do-while keeps `jne @` at the bottom.\n\n'
                '## Other\n\n- Not a lever `0x00401000`.\n', encoding='utf-8')
            (docs / 'FOO.md').write_text('# Foo\n\n## Bar\n\n`0x00402000`, exact as `a * b`.\n\n'
                                         '| x | `0x00403000` |\n', encoding='utf-8')
            (docs / 'HANDOFF.md').write_text('`0x00404000` is exact.\n', encoding='utf-8')
            by_va, rules = doc_levers(docs)
        self.assertEqual(sorted(by_va), [0x00402000, 0x0049a8b0])
        self.assertEqual(by_va[0x0049a8b0][0]['source'], 'lever')
        self.assertEqual(by_va[0x0049a8b0][0]['category'], 'Frame slots')
        self.assertEqual(by_va[0x00402000][0]['source'], 'unit')
        self.assertEqual([r['families'] for r in rules], [['frame-slot'], ['control-flow']])
        self.assertEqual(rules[1]['snippets'], ['jne @'])

    def test_specific_levers_before_summaries(self):
        summary = {'source': 'closing', 'doc': 'A.md', 'text': 'Exact: `0x401000`, `0x402000`, `0x403000`, '
                   '`0x404000` and `0x405000`.'}
        lever = {'source': 'unit', 'doc': 'B.md', 'text': '`0x401000`: exact once `int n` is declared first.'}
        self.assertEqual(pick_levers([summary], [lever])[0], lever)


class ScanTests(unittest.TestCase):
    def table(self):
        cases = [case(0x401000, ('fld [esp + N]', 'fld [eax + 4]'), {'x87-order'}, 'swap the factors'),
                 case(0x402000, ('je @', 'jne @'), {'control-flow'}, 'write the loop as a guarded do-while'),
                 case(0x403000, ('mov eax, [esp + N]', 'mov ecx, [esp + N]'), {'register'}, 'declare it first'),
                 case(0x404000, ('mov eax, [esp + N]', 'mov ecx, [esp + N]'), {'register'}, 'another'),
                 case(0x405000, None, {'frame-slot'}, 'a block-scoped buffer reload',
                      windows=[['fstp [esp + N]', 'fld [esp + N]']])]
        return {'cases': cases, 'rules': [
            {'id': 'VC6_MATCHING.md: Control flow: x', 'doc': 'VC6_MATCHING.md', 'section': 'Source-shape levers',
             'category': 'Control flow', 'source': 'lever', 'text': 'A guarded do-while', 'families': ['control-flow'],
             'snippets': ['jne @']}]}

    def test_best_case_and_kinds(self):
        rows = [row('fld dword ptr [esp + 0x10]', 'fld dword ptr [eax + 4]', 'x87 operand order: retail ...'),
                row('je 0x401000', 'jne 0x401010', 'block layout: retail branches ...')]
        got = scan(self.table(), rows, 3)
        self.assertEqual(got[0]['candidates'][0]['va'], '0x00401000')
        self.assertEqual(got[0]['candidates'][0]['level'], 4)
        self.assertEqual(got[0]['kinds'][:2], ['commute', 'compound'])
        self.assertEqual(got[1]['candidates'][0]['va'], '0x00402000')
        self.assertEqual(got[1]['kinds'][0], 'invert')
        self.assertEqual(got[1]['rules'][0]['id'], 'VC6_MATCHING.md: Control flow: x')

    def test_rare_keys_count_for_more(self):
        m = Matcher(self.table())
        self.assertGreater(m.spec(('fld [esp + N]', 'fld [eax + 4]'), 'exact'),
                           m.spec(('mov eax, [esp + N]', 'mov ecx, [esp + N]'), 'exact'))

    def test_window_fallback_and_own_row(self):
        r = row('fld dword ptr [esp + 8]', None, 'spill: retail reloads', va='0x00405000')
        m = Matcher(self.table())
        score, why = m.case(r, 4)
        self.assertEqual(why['level'], 0)
        self.assertEqual(why['pair'], 1.0)           # the note's window holds the instruction
        got = scan(self.table(), [r], 5)
        self.assertNotIn('0x00405000', [c['va'] for c in got[0]['candidates']])

    def test_reason_families_lead_the_kinds(self):
        r = row('je 0x401000', 'jne 0x401010', 'x87 operand order: retail ...')
        self.assertEqual(mutation_kinds(r, [])[:4], ['commute', 'compound', 'fold', 'introduce'])
        self.assertIn('invert', mutation_kinds(r, []))


if __name__ == '__main__':
    unittest.main()
