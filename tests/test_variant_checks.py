"""tools/variant_checks.py: the order check and the loop and branch shape check.

The synthetic listings need no private inputs. With VC6_ROOT and MCM2_EXE the first sweep's
not-taken edits (2026-12-07) are compiled and checked against retail: ComputeViewerDetail's `az`,
LoaderThreadProc's `loaded = 1`, RestoreRect's three swaps, WalkVisibilityQuadrants' do-while and
`!visible` come out contradicted, and ProbeNonLocalTextureMemory's old do-while its loop bottom.
"""
import os
import re
import tempfile
import unittest
from pathlib import Path

from tools import variant_checks as V
from tools.mutation_search import SiteFinder, parse_function

TYPES = frozenset({'Foo'})


def listing(*lines, start=0x1000, step=4):
    """Instructions at `start`, `step` bytes apart; `@n` in an operand is instruction n's address."""
    out = []
    for i, line in enumerate(lines):
        m, _, ops = line.partition(' ')
        ops = re.sub(r'@(\d+)', lambda g: hex(start + step * int(g.group(1))), ops)
        out.append(V.Insn(start + step * i, m, ops.strip(), step))
    return out


def owned(insns, *labels):
    """Tokens for each instruction and `labels[i]` as the owner of all of instruction i's."""
    for x, label in zip(insns, labels):
        x.tokens = V.instruction_tokens(x)
        x.owners = [label] * len(x.tokens)
    return insns


def verdict(base, variant, retail):
    """classify_order of the listings, the counterparts found by unique occurrence."""
    for x in retail:
        x.tokens = V.instruction_tokens(x)
    cp = V.Counterparts(base, retail, [], ((0, len(base)), (0, len(retail))))
    return V.classify_order(base, variant, retail, cp, (V.Flow(base), V.Flow(variant), V.Flow(retail)))


class TokenTests(unittest.TestCase):
    def tokens(self, text, depth=0):
        return V.instruction_tokens(listing(text)[0], False, depth)

    def test_operations_that_identify_a_value(self):
        self.assertEqual(self.tokens('mov dword ptr [ecx + 0x40], eax'), [('store', ('mem', 0x40))])
        self.assertEqual(self.tokens('mov eax, dword ptr [0x56c174]'), [('load', ('glob', 0x56c174))])
        self.assertEqual(self.tokens('call 0x4824c0'), [('call', ('call', 0x4824c0))])
        self.assertEqual(self.tokens('call dword ptr [eax + 0x34]'), [('call', ('icall', 0x34))])
        self.assertEqual(self.tokens('mov ebx, 1'), [('store', ('imm', 1))])
        self.assertEqual(self.tokens('xor esi, esi'), [('store', ('imm', 0))])
        self.assertEqual(self.tokens('or byte ptr [eax + 0x121], 2'),
                         [('load', ('mem', 0x121)), ('store', ('mem', 0x121))])
        self.assertEqual(self.tokens('push 0x5714f4'), [('load', ('glob', 0x5714f4))])

    def test_stack_operands_and_moves_identify_nothing(self):
        self.assertEqual(self.tokens('fld st(0)'), [])
        self.assertEqual(self.tokens('mov eax, ecx'), [])
        self.assertEqual(self.tokens('jl 0x1000'), [])

    def test_frame_slots_count_from_the_entry_esp(self):
        self.assertEqual(self.tokens('mov eax, dword ptr [esp + 0x18]', depth=0x10), [('load', ('slot', ('esp', 8)))])
        self.assertEqual(self.tokens('mov eax, dword ptr [esp + 0x18]', depth=0x24), [('load', ('slot', ('esp', -12)))])

    def test_slot_map_follows_the_aligned_instructions(self):
        a = listing('sub esp, 8', 'mov eax, dword ptr [esp + 4]', 'mov ecx, dword ptr [esp + 0xc]', 'ret')
        b = listing('sub esp, 8', 'mov eax, dword ptr [esp]', 'mov ecx, dword ptr [esp + 0xc]', 'ret')
        got = V.slot_map(a, b, V.aligned_pairs(a, b))
        self.assertEqual(got[('esp', -4)], ('esp', -8))
        self.assertEqual(got[('esp', 4)], ('esp', 4))         # an argument


class FlowTests(unittest.TestCase):
    def test_an_arm_laid_out_last_runs_before_the_join(self):
        x = listing('test eax, eax', 'je @5', 'mov dword ptr [ecx + 4], 1', 'mov dword ptr [ecx + 8], 2', 'ret',
                    'mov dword ptr [ecx + 0xc], 3', 'jmp @3')
        f = V.Flow(x)
        self.assertTrue(f.before(5, 3))
        self.assertTrue(f.before(2, 3))
        self.assertIsNone(f.before(2, 5))                     # the two arms
        self.assertFalse(f.before(3, 0))

    def test_back_edges_do_not_order(self):
        x = listing('xor esi, esi', 'mov dword ptr [ecx + 4], esi', 'inc esi', 'cmp esi, 4', 'jl @1',
                    'mov dword ptr [ecx + 8], esi', 'ret')
        f = V.Flow(x)
        self.assertTrue(f.before(1, 5))
        self.assertFalse(f.before(5, 1))


class OrderTests(unittest.TestCase):
    A = 'mov dword ptr [ecx + 4], 1'
    B = 'mov dword ptr [ecx + 8], 2'

    def test_supported_contradicted_inert(self):
        base = owned(listing(self.A, self.B, 'ret'), 'A', 'B')
        swapped = owned(listing(self.B, self.A, 'ret'), 'B', 'A')
        self.assertEqual(verdict(base, swapped, listing(self.B, self.A, 'ret'))['verdict'], 'supported')
        got = verdict(base, swapped, listing(self.A, self.B, 'ret'))
        self.assertEqual(got['verdict'], 'contradicted')
        self.assertEqual(got['offsets'], ['+0x0', '+0x4'])
        self.assertIn("(the base's order)", got['evidence'][0])
        same = owned(listing(self.A, self.B, 'ret'), 'A', 'B')
        got = verdict(base, same, listing(self.B, self.A, 'ret'))
        self.assertEqual(got['verdict'], 'inert')
        self.assertEqual(got['retail_order'], 'variant')      # what retail does whatever the variant did

    def test_unanchored_without_retail_counterparts(self):
        base = owned(listing(self.A, self.B, 'ret'), 'A', 'B')
        swapped = owned(listing(self.B, self.A, 'ret'), 'B', 'A')
        got = verdict(base, swapped, listing('mov dword ptr [ecx + 0x10], 1', 'ret'))
        self.assertEqual(got['verdict'], 'unanchored')

    def test_loads_and_stores_disagree(self):
        """LoaderThreadProc's bitfield bytes: retail loads byte 0x1f5 first and stores 0x1f4 first."""
        la, lb = 'mov al, byte ptr [esi + 0x1f4]', 'mov cl, byte ptr [esi + 0x1f5]'
        sa, sb = 'mov byte ptr [esi + 0x1f4], al', 'mov byte ptr [esi + 0x1f5], cl'
        base = owned(listing(la, lb, sa, sb, 'ret'), 'A', 'B', 'A', 'B')
        swapped = owned(listing(lb, la, sb, sa, 'ret'), 'B', 'A', 'B', 'A')
        got = verdict(base, swapped, listing(lb, la, sa, sb, 'ret'))
        self.assertEqual(got['verdict'], 'mixed')
        self.assertEqual(got['classes'], {'effect': 'contradicted', 'load': 'supported'})
        self.assertEqual(got['retail_order'], 'mixed')

    def test_execution_order_not_address_order(self):
        """Retail lays the first store out last, in an arm that jumps back to the second: by address it
        runs the variant's order, by execution the base's."""
        base = owned(listing('test eax, eax', 'je @4', 'mov dword ptr [ecx + 4], 1', 'mov dword ptr [ecx + 8], 2',
                             'ret'), None, None, 'A', 'B')
        swapped = owned(listing('test eax, eax', 'je @4', 'mov dword ptr [ecx + 8], 2', 'mov dword ptr [ecx + 4], 1',
                                'ret'), None, None, 'B', 'A')
        retail = listing('test eax, eax', 'je @5', 'mov dword ptr [ecx + 8], 2', 'ret', 'nop',
                         'mov dword ptr [ecx + 4], 1', 'jmp @2')
        self.assertEqual(verdict(base, swapped, retail)['verdict'], 'contradicted')


class AttributionTests(unittest.TestCase):
    def test_owners_by_expected_token_and_sunk_stores(self):
        """VC6 gives stores it sinks past later statements the later line (Track::PlaceNear's candidate
        fields, 2026-12-08): in the same block, a few lines on, a leaf that expects the token owns it."""
        a = V.Leaf(None, frozenset({10}), [], keys={('store', ('mem', 12))}, label='A')
        b = V.Leaf(None, frozenset({11}), [], keys={('load', ('mem', 4)), ('store', ('mem', 0))}, label='B')
        c = V.Leaf(None, frozenset({12}), [], keys={('store', ('mem', 4))})
        x = listing('mov dword ptr [eax + 0xc], ebp', 'mov edx, dword ptr [ecx + 4]', 'mov dword ptr [eax], edx',
                    'mov dword ptr [eax + 4], esi', 'ret')
        for insn, line in zip(x, (10, 14, 14, 14, 15)):
            insn.line = line
            insn.tokens = V.instruction_tokens(insn)
        region = V.attribute(x, [a, b, c], lambda line: frozenset([line]), [0] * len(x))
        self.assertEqual([i.owners for i in x], [['A'], ['B'], ['B'], [None], []])
        self.assertEqual(region, [0, 1, 2])
        V.attribute(x, [a, b, c], lambda line: frozenset([line]))          # without blocks: lines only
        self.assertEqual([i.owners for i in x[1:4]], [[None], [None], [None]])

    def test_written_fields_are_stores(self):
        fn = parse_function('void F(Foo *p, int a)\n{\n    p->left = p->right + a;\n    p->top += 1;\n}\n', 'F', TYPES)
        first, second = fn.body.kids[0].expr, fn.body.kids[1].expr
        writes = V.Expectations.writes([first, second])
        self.assertEqual((writes[id(first.kids[0])], writes[id(second.kids[0])]), ('store', 'update'))
        self.assertNotIn(id(first.kids[1].kids[0]), writes)                # p->right is read
        ex = V.Expectations(None, {}, set())
        ex.bit_offsets = {0x1f4}
        self.assertEqual(ex._access('store', 'mem', [0x1f4]), {('load', ('mem', 0x1f4)), ('store', ('mem', 0x1f4))})
        self.assertEqual(ex._access('store', 'mem', [8]), {('store', ('mem', 8))})
        self.assertEqual(ex._access('update', 'glob', [0x550484]),
                         {('load', ('glob', 0x550484)), ('store', ('glob', 0x550484))})
        self.assertEqual(ex._access(None, 'mem', [4]), {('load', ('mem', 4))})


FOR_LOOP = ('test edx, edx', 'jle @10', 'mov ebp, 0x1e0', 'cmp dword ptr [eax + 4], ebp', 'je @9', 'inc ecx',
            'cmp ecx, edx', 'jl @3', 'jmp @10', 'mov dword ptr [esi + 8], ecx', 'ret')
DO_LOOP = ('test edx, edx', 'jle @10', 'mov ebp, 0x1e0', 'cmp dword ptr [eax + 4], ebp', 'je @9', 'inc ecx',
           'cmp ecx, edx', 'jge @10', 'jmp @3', 'mov dword ptr [esi + 8], ecx', 'ret')


class ShapeTests(unittest.TestCase):
    def test_loop_features(self):
        x = listing(*FOR_LOOP)
        self.assertEqual(V.loops_of(x), [(3, 7)])
        got = V.loop_features(x, 3, 7)
        self.assertEqual(got, {'back_edge': 'jl back', 'exit': 'jmp out', 'counter': 'inc; cmp reg',
                               'guard': 'jle', 'cached': '0x1e0'})
        x = listing(*DO_LOOP)
        self.assertEqual(V.loops_of(x), [(3, 8)])
        got = V.loop_features(x, 3, 8)
        self.assertEqual(got['back_edge'], 'jge out; jmp back')
        self.assertEqual(got['counter'], 'inc; cmp reg')

    def test_a_down_counted_loop_spills_its_counter(self):
        x = listing('xor esi, esi', 'mov eax, dword ptr [ecx]', 'inc esi', 'dec eax',
                    'mov dword ptr [esp + 0x7c], eax', 'jne @1', 'ret')
        got = V.loop_features(x, 1, 5)
        self.assertEqual((got['back_edge'], got['counter'], got['exit'], got['guard']),
                         ('jne back', 'dec', 'falls out', 'none'))

    def test_locate_the_loop_that_holds_the_anchors(self):
        x = listing('xor edi, edi', 'xor esi, esi', 'mov dword ptr [ecx + 4], esi', 'inc esi', 'cmp esi, 4', 'jl @2',
                    'inc edi', 'cmp edi, 4', 'jl @1', 'ret')
        inner = V.locate_loop(x, [2], [])
        self.assertEqual(inner, (2, 5))
        self.assertEqual(V.locate_loop(x, [1, 2, 6], [inner]), (1, 8))

    def test_compare_features(self):
        base, variant, retail = (V.loop_features(listing(*s), 3, k) for s, k in
                                 ((FOR_LOOP, 7), (DO_LOOP, 8), (FOR_LOOP, 7)))
        got = V.compare_features(base, variant, retail)
        self.assertEqual(got['verdict'], 'contradicted')
        self.assertEqual(got['contradicted'], ['back_edge'])
        got = V.compare_features(variant, base, retail)
        self.assertEqual((got['verdict'], got['supported']), ('supported', ['back_edge', 'exit']))
        self.assertEqual(V.compare_features(None, variant, retail)['verdict'], 'contradicted')
        cached = dict(retail, cached='0x10 0x1e0')
        self.assertEqual(V.compare_features(None, retail, cached)['verdict'], 'differs')    # reported, not marking

    def test_branch_shape(self):
        x = listing(*['nop'] * 8)
        self.assertEqual(V.branch_shape({'then': [2], 'else': [3], 'after': [5]}, x)['placement'], 'adjacent')
        got = V.branch_shape({'then': [6], 'else': [2], 'after': [4]}, x)
        self.assertEqual((got['first'], got['placement']), ('else', 'apart'))
        self.assertIsNone(V.branch_shape({'then': [2], 'else': []}, x))

    def test_prologue(self):
        self.assertEqual(V.prologue(listing('sub esp, 0x94', 'push ebx', 'push esi', 'call 0x1000', 'push edi')),
                         'frame 0x94 ebx esi')


class VariantLineTests(unittest.TestCase):
    def test_each_variant_line_knows_its_base_line(self):
        text = 'int F(int a, int b, Foo *p)\n{\n    p->x = a;\n    p->y = b;\n    return a;\n}\n'
        fn = parse_function(text, 'F', TYPES)
        sites = SiteFinder(fn).find(('swap',))
        site = next(s for s in sites if text[s.refs['a'].start:s.refs['a'].end] == 'p->x = a;')
        nodes = V.encoded_template(text, sites)
        out, origins = V.variant_lines(text, nodes, {site.name: 1})
        self.assertIn('    p->y = b;\n    p->x = a;\n', out)
        lines = [sorted({text.count('\n', 0, o) + 1 for o in got}) for got in origins]
        self.assertEqual(lines[2:5], [[4], [3], [5]])


PRIVATE = os.name == 'nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE')


@unittest.skipUnless(PRIVATE, 'needs authentic VC6 SP3 (VC6_ROOT) and retail mcm2.exe (MCM2_EXE)')
class RetailVerdictTests(unittest.TestCase):
    """The first sweep's not-taken edits against retail (docs/GRIDDRAW.md, PCAUDIO.md,
    OVERLAY.md, PCVIDEOCARD.md)."""

    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory(prefix='variant-checks-')
        cls.prepared = {}

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def prepare(self, va):
        import tools.mutation_search as M
        if va not in self.prepared:
            out = Path(self.tmp.name) / va
            self.prepared[va] = (M.prepare(va, out, os.environ['VC6_ROOT'], os.environ['MCM2_EXE'], 2), out)
        return self.prepared[va]

    @staticmethod
    def text(p, stmt):
        return p.text[stmt.start:stmt.end]

    def site(self, p, kind, test):
        got = [s for s in p.sites if s.kind == kind and test(s.refs)]
        self.assertTrue(got, f'no {kind} site')
        return got[0]

    def check(self, va, pick, choice=1):
        """The check of one edit: `pick(p)` gives the site."""
        import tools.mutation_search as M
        p, out = self.prepare(va)
        site = pick(p)
        row, _ = M.evaluate(p, {site.name: choice}, out / site.name)
        self.assertIn('checks', row, row.get('check_error') or row.get('compile_error'))
        return site.name, row

    def swap(self, va, first, second):
        def pick(p):
            return self.site(p, 'swap', lambda r: self.text(p, r['a']).startswith(first)
                             and self.text(p, r['b']).startswith(second))
        name, row = self.check(va, pick)
        return row['checks']['order'][name]

    def test_compute_viewer_detail_az(self):
        got = self.swap('0x004815e0', 'if (ax < 0.0f)', 'float az =')
        self.assertEqual(got['verdict'], 'contradicted')
        self.assertTrue(any('mem +0x68' in e for e in got['evidence']), got['evidence'])

    def test_loader_thread_loaded(self):
        got = self.swap('0x004bdc00', 'loaded = 1;', 'if (!sound->isStopped)')
        self.assertEqual(got['verdict'], 'contradicted')
        self.assertIn('+0x152', got['offsets'])

    def test_restore_rect_swaps(self):
        for first, second in (('int left = view->left;', 'int initialTop = view->top;'),
                              ('bytes = ', 'whole = 0;'), ('source += sourcePitch;', 'bits += pitch;')):
            with self.subTest(first):
                self.assertEqual(self.swap('0x004b6710', first, second)['verdict'], 'contradicted')

    def test_walk_visibility_do_while_and_not_visible(self):
        va = '0x00481de0'

        def corners(p):
            return self.site(p, 'loop', lambda r: self.text(p, r['loop']).startswith('for (j = 0; j < size; j++)'))
        name, row = self.check(va, corners, choice=2)
        got = row['checks']['shape'][name]
        self.assertEqual(got['verdict'], 'contradicted')
        self.assertIn('L back_edge', got['contradicted'])

        def visible(p):
            return self.site(p, 'invert', lambda r: self.text(p, r['if']).startswith('if (visible) {\n')
                             and 'if (corners != 0)' in self.text(p, r['if']))
        name, row = self.check(va, visible)
        got = row['checks']['shape'][name]
        self.assertEqual((got['verdict'], got['contradicted']), ('contradicted', ['first']))

    def test_probe_non_local_do_while_conflict(self):
        """The exact `for` (2026-12-19) has retail's loop and prologue; the guarded do-while it replaced
        has retail's prologue but not its loop bottom (`jge out; jmp back` for retail's `jl back; jmp out`)."""
        import tools.mutation_search as M
        out = Path(self.tmp.name) / 'probe'
        rep = V.unit_shapes('0x004ca5a0', None, os.environ['VC6_ROOT'], os.environ['MCM2_EXE'], out_dir=out / 'for')
        self.assertEqual(rep['prologue']['built'], rep['prologue']['retail'])
        loop = next(lp for lp in rep['loops'] if lp['kind'] == 'for')
        feats = loop['loops']['L']['features']
        self.assertEqual((feats['back_edge']['verdict'], feats['exit']['verdict']), ('agrees', 'agrees'))
        self.assertEqual(feats['cached']['verdict'], 'agrees')
        text, newline = M.read_unit(M.resolve_target('0x004ca5a0').unit)
        found = re.search(r'( +)for \(int i = 0; i < displayModeCount; i\+\+\) \{\n(.*?\n +break;\n +\}\n)'
                          r' +\}\n', text, re.S)
        if found is None:
            self.skipTest('the mode search is no longer the `for`')
        indent, body = found.group(1), found.group(2)
        body = ''.join('    ' + line if line.strip() else line for line in body.splitlines(True))
        form = (f'{indent}int i = 0;\n{indent}if (displayModeCount > 0) {{\n{indent}    do {{\n{body}'
                f'{indent}        i++;\n{indent}    }} while (i < displayModeCount);\n{indent}}}\n')
        source = out / 'PCVideoCard.cpp'
        source.parent.mkdir(parents=True, exist_ok=True)
        M.write_text(source, text.replace(found.group(0), form), newline)
        rep = V.unit_shapes('0x004ca5a0', source, os.environ['VC6_ROOT'], os.environ['MCM2_EXE'], out_dir=out / 'do')
        self.assertEqual(rep['prologue']['built'], rep['prologue']['retail'])
        loop = next(lp for lp in rep['loops'] if lp['kind'] == 'do')
        feats = loop['loops']['L']['features']
        self.assertEqual(feats['back_edge']['verdict'], 'contradicted')

if __name__ == '__main__':
    unittest.main()
