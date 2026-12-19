"""tools/mutation_search.py: the parser, each whitelisted edit, the template and the steering (no VC6 needed)."""
import unittest

import tools.sweep_variants as S
from tools.mutation_search import (KINDS, Part, Site, SiteFinder, _clash, apply_site, build_template, key_of,
                                   parse_accessors, parse_function, rank_sites, sound, steering, structure_worse,
                                   tokenize)

TYPES = frozenset({'Foo'})


def sites(text, kind):
    fn = parse_function(text, 'F', TYPES)
    return SiteFinder(fn).find((kind,))


def edited(text, kind):
    """Each site of `kind` applied alone, as {note: text} for every non-base alternative."""
    out = {}
    for s in sites(text, kind):
        for k in range(1, s.count):
            out[s.note if s.count == 2 else f'{s.note} [{s.labels[k]}]'] = apply_site(text, s, k)
    return out


def body(*lines, head='int F(int a, int b, int c, Foo *p)'):
    return head + '\n{\n' + ''.join(f'    {l}\n' for l in lines) + '}\n'


class ParseTests(unittest.TestCase):
    def test_tokens_skip_comments_and_keep_preprocessor_lines(self):
        toks = tokenize('a /* x */ + b; // c\n#define X 1\ny')
        self.assertEqual([t.text for t in toks], ['a', '+', 'b', ';', '#define X 1', 'y'])
        self.assertEqual(toks[4].kind, 'pp')

    def test_statement_kinds(self):
        text = body('int x = 0;', 'if (a) x = 1; else x = 2;', 'for (int i = 0; i < b; i++) x += i;',
                    'while (x) x--;', 'do { x++; } while (x < c);', 'switch (a) { case 1: x = 0; break; }',
                    'goto out;', 'out:', 'return x;')
        fn = parse_function(text, 'F', TYPES)
        self.assertEqual([s.kind for s in fn.body.kids],
                         ['decl', 'if', 'for', 'while', 'do', 'switch', 'goto', 'label', 'return'])

    def test_declarations_and_expressions(self):
        fn = parse_function(body('Foo *q = p;', 'a * b;', 'Foo f;', 'x(a);'), 'F', TYPES)
        self.assertEqual([s.kind for s in fn.body.kids], ['decl', 'decl', 'decl', 'expr'])
        self.assertEqual(fn.body.kids[0].decls[0].pointer, '*')

    def test_casts_need_a_known_type(self):
        fn = parse_function(body('return (Foo *)p != 0 && (a) - b;'), 'F', TYPES)
        expr = fn.body.kids[0].expr
        self.assertEqual(expr.kind, 'binary')
        self.assertEqual(expr.kids[0].kids[0].kind, 'cast')
        self.assertEqual(expr.kids[1].kind, 'binary')       # `(a) - b` is a subtraction

    def test_inline_asm_is_one_statement(self):
        text = body("int x = a;", "__asm {", "    mov eax, x      ; the group's pixels {", "    mov x, eax", "}",
                    "__asm mov eax, b", "return x;")
        fn = parse_function(text, 'F', TYPES)
        self.assertEqual([s.kind for s in fn.body.kids], ['decl', 'asm', 'asm', 'return'])
        self.assertEqual(sites(text, 'fold'), [])            # x is named inside the block
        self.assertEqual(sites(text, 'swap'), [])

    def test_params_and_overloads(self):
        text = 'int F(int a)\n{\n    return a;\n}\nint F(float a, Foo *p)\n{\n    return 0;\n}\n'
        fn = parse_function(text, 'F', TYPES, line=7)
        self.assertEqual(fn.params, {'a': 'float', 'p': 'Foo*'})


class EditTests(unittest.TestCase):
    def test_commute_keeps_the_tree(self):
        got = edited(body('int x = a - b + c;', 'f(a, b);', 'return p[0] == a * b;'), 'commute')
        self.assertIn('    int x = c + (a - b);\n', got['a - b + c -> c + (a - b)'])
        self.assertIn('    return a * b == p[0];\n', got['p[0] == a * b -> a * b == p[0]'])
        self.assertIn('a * b -> b * a', got)
        self.assertEqual(len(got), 3)          # never the call's arguments

    def test_commute_skips_side_effects_and_pointer_sums(self):
        self.assertEqual(sites(body('return g() + h();'), 'commute'), [])
        self.assertEqual(sites(body('return a++ + b;'), 'commute'), [])
        self.assertEqual(sites(body('Foo *q = p + a;', 'return 0;'), 'commute'), [])

    def test_swap_only_independent_neighbours(self):
        text = body('int x;', 'int y;', 'x = a;', 'y = x;', 'p->left = 1;', 'p->right = 2;', 'g();',
                    'p->left = 3;', head='void F(Foo *p, int a)')
        notes = [s.note for s in sites(text, 'swap')]
        self.assertEqual(notes, ['swap the statements at lines 3 and 4', 'swap the statements at lines 4 and 5',
                                 'swap the statements at lines 6 and 7', 'swap the statements at lines 7 and 8'])
        got = apply_site(text, sites(text, 'swap')[3], 1)
        self.assertIn('    p->right = 2;\n    p->left = 1;\n', got)

    def test_swap_stops_at_jumps(self):
        self.assertEqual(sites(body('a = 1;', 'return a;'), 'swap'), [])

    def test_fold_and_its_parentheses(self):
        text = body('float t = a + b;', 'return t * c;', head='float F(float a, float b, float c)')
        self.assertEqual(list(edited(text, 'fold').values()),
                         ['float F(float a, float b, float c)\n{\n    return (a + b) * c;\n}\n'])

    def test_fold_not_into_a_loop_or_across_a_type_change(self):
        loop = body('float t = a + b;', 'float s = 0;', 'for (int i = 0; i < c; i++)', '    s = s + t;',
                    'return s;', head='float F(float a, float b, int c)')
        self.assertEqual(sites(loop, 'fold'), [])
        widened = body('double t = a * b;', 'return t;', head='double F(float a, float b)')
        self.assertEqual(sites(widened, 'fold'), [])

    def test_introduce_a_named_temporary(self):
        got = edited(body('return a * b + c;', head='float F(float a, float b, float c)'), 'introduce')
        self.assertEqual(got['float product = a * b before line 3'],
                         'float F(float a, float b, float c)\n{\n    float product = a * b;\n'
                         '    return product + c;\n}\n')
        self.assertIn('float sum = a * b + c before line 3', got)      # the named result

    def test_introduce_no_copy_into_a_local(self):
        text = body('float x;', 'x = a / b;', 'p->w = a / c;', 'return x;', head='float F(float a, float b, float c, Foo *p)')
        notes = [s.note for s in sites(text, 'introduce')]
        self.assertEqual(notes, ['float quotient = a / c before line 5'])     # the named result of a store

    def test_introduce_not_from_a_conditional_operand(self):
        notes = [s.note for s in sites(body('return p && p->left + a;'), 'introduce')]
        self.assertEqual(notes, [])

    def test_loop_forms(self):
        text = body('int s = 0;', 'for (int i = 0; i < b; i++) {', '    s += a;', '}', 'return s;')
        got = edited(text, 'loop')
        self.assertEqual(got['for loop at line 4 as while / guarded do-while [while]'],
                         body('int s = 0;', 'int i = 0;', 'while (i < b) {', '    s += a;', '    i++;', '}',
                              'return s;'))
        self.assertEqual(got['for loop at line 4 as while / guarded do-while [guarded do-while]'],
                         body('int s = 0;', 'int i = 0;', 'if (i < b)', 'do {', '    s += a;', '    i++;',
                              '} while (i < b);', 'return s;'))

    def test_loop_with_continue_keeps_its_form(self):
        text = body('for (int i = 0; i < b; i++) {', '    if (a) continue;', '    c++;', '}', 'return c;')
        self.assertEqual(sites(text, 'loop'), [])

    def test_infinite_loops(self):
        got = edited(body('for (;;) {', '    break;', '}', 'while (1) {', '    break;', '}', 'return 0;'), 'loop')
        self.assertEqual(sorted(got), ['for (;;) -> while (1) at line 3', 'while (1) -> for (;;) at line 6'])

    def test_invert(self):
        text = body('int x;', 'if (!p) {', '    x = 1;', '} else {', '    x = 2;', '}', 'if (f < g)',
                    '    x = 3;', 'else', '    x = 4;', 'if (a < b)', '    x = 5;', 'else', '    x = 6;',
                    'return x;', head='int F(Foo *p, float f, float g, int a, int b)')
        got = list(edited(text, 'invert').values())
        self.assertIn('    if (p) {\n        x = 2;\n    } else {\n        x = 1;\n    }\n', got[0])
        self.assertIn('    if (!(f < g))\n        x = 4;\n    else\n        x = 3;\n', got[1])   # floats: NaN
        self.assertIn('    if (a >= b)\n        x = 6;\n    else\n        x = 5;\n', got[2])

    def test_compound(self):
        text = body('x = x + y;', 'x -= a + b;', 'x |= a | b;', 'f = f + g + h;', 'x = x | a | b;', 'return x;',
                    head='int F(int x, int y, int a, int b, float f, float g, float h)')
        self.assertEqual(sorted(edited(text, 'compound')),
                         ['x -= a + b -> x = x - (a + b)', 'x = x + y -> x += y', 'x = x | a | b -> x |= a | b',
                          'x |= a | b -> x = x | a | b'])

    def test_incdec(self):
        got = edited(body('int i = 0;', 'i++;', 'for (int k = 0; k < a; ++k)', '    g(k);', 'return i;'),
                     'incdec')
        self.assertEqual(sorted(got), ['++k -> k++', 'i++ -> ++i'])

    def test_nullcmp(self):
        text = body('if (!p)', '    return 0;', 'if (a == 0)', '    return 1;', 'if (p && a)', '    return 2;',
                    'return 3;')
        self.assertEqual(sorted(edited(text, 'nullcmp')),
                         ['!p -> p == NULL', 'a -> a != 0', 'a == 0 -> !a', 'p -> p != NULL'])

    def test_declaration_placement(self):
        text = body('int n;', 'int r = 0;', 'if (c) {', '    n = g();', '    r = n * 2;', '}', 'if (c > 1) {',
                    '    int k = c * 3;', '    r += k;', '}', 'return r;', head='int F(int c)')
        got = edited(text, 'declplace')
        self.assertEqual(got['n: declared at line 6 instead of 3 [initialised at its first assignment]'],
                         body('int r = 0;', 'if (c) {', '    int n = g();', '    r = n * 2;', '}', 'if (c > 1) {',
                              '    int k = c * 3;', '    r += k;', '}', 'return r;', head='int F(int c)'))
        self.assertIn('n: declared at line 6 instead of 3 [before its first use]', got)
        self.assertEqual(got['k: declared at function top instead of line 10'],
                         body('int n;', 'int r = 0;', 'int k;', 'if (c) {', '    n = g();', '    r = n * 2;', '}',
                              'if (c > 1) {', '    k = c * 3;', '    r += k;', '}', 'return r;',
                              head='int F(int c)'))

    def test_no_narrowing_an_address_taken_local(self):
        text = body('int v;', 'int* q = 0;', 'if (c) {', '    v = 1;', '    q = &v;', '}', 'return q ? *q : 0;',
                    head='int F(int c)')
        self.assertEqual([s for s in sites(text, 'declplace') if s.note.startswith('v:')], [])

    def test_no_declaration_past_a_label(self):
        text = body('int n = 0;', 'if (c) {', '    if (a) goto out;', '    n = 1;', 'out:', '    return n;', '}',
                    'return 0;', head='int F(int a, int c)')
        self.assertEqual(sites(text, 'declplace'), [])


class AccessorTests(unittest.TestCase):
    UNIT = ('struct Foo { int handle; int* data; };\n'
            'static inline int HandleOf(Foo* f) { return f->handle; }\n'
            'static inline int Twice(int v) { return v + v; }\n'
            'struct Box {\n'
            '    void* context;\n'
            '    Foo* Host() const { return (Foo*)context; }\n'
            '    virtual int Kind() { return 1; }\n'
            '    int F(Foo* p);\n'
            '};\n')

    def finder(self, *lines):
        text = self.UNIT + body(*lines, head='int Box::F(Foo* p)')
        fn = parse_function(text, 'Box::F', TYPES | {'Box'})
        return text, SiteFinder(fn, None, parse_accessors(text)).find(('accessor',))

    def test_definitions(self):
        got = {(a.name, a.cls, tuple(a.params), a.expr) for a in parse_accessors(self.UNIT)}
        self.assertEqual(got, {('HandleOf', '', ('f',), 'f->handle'), ('Twice', '', ('v',), 'v + v'),
                               ('Host', 'Box', (), '(Foo*)context')})

    def test_virtual_and_constant_bodies_are_not_accessors(self):
        text = ('struct Q { virtual int Size(); int Code(); int n; };\n'
                'int Q::Size() { return n; }\nint Q::Code() { return 7; }\n')
        self.assertEqual(parse_accessors(text), [a for a in parse_accessors(text) if a.name == 'Size'])
        import tools.mutation_search as M
        from pathlib import Path
        import tempfile
        with tempfile.TemporaryDirectory() as d:
            unit = Path(d) / 'q.cpp'
            unit.write_text(text, encoding='latin-1')
            self.assertEqual(M.unit_accessors(unit), [])

    def test_read_in_place_at_every_use_or_one(self):
        text, found = self.finder('int a = Host()->handle;', 'return a + Host()->handle;')
        site = next(s for s in found if s.note.startswith('Host()'))
        self.assertEqual(site.count, 4)             # as is, every use, each use alone
        every = apply_site(text, site, 1)
        self.assertIn('int a = ((Foo*)context)->handle;', every)
        self.assertIn('return a + ((Foo*)context)->handle;', every)
        one = apply_site(text, site, 3)
        self.assertIn('int a = Host()->handle;', one)
        self.assertIn('return a + ((Foo*)context)->handle;', one)

    def test_through_the_accessor(self):
        text, found = self.finder('return p->handle + HandleOf(p);')
        notes = sorted(s.note for s in found)
        self.assertEqual(notes, ['HandleOf(p) -> p->handle (1 use)', 'p->handle -> HandleOf(p) (1 use)'])

    def test_no_double_evaluation(self):
        text, found = self.finder('int a = Twice(p->handle);', 'return Twice(g(a));')
        self.assertEqual([s.note for s in found if s.note.startswith('Twice')],
                         ['Twice(p->handle) -> p->handle + p->handle (1 use)'])

    def test_written_fields_stay(self):
        text, found = self.finder('p->handle = 0;', 'return 0;')
        self.assertEqual(found, [])


class TailTests(unittest.TestCase):
    def test_copies_to_one_labelled_tail(self):
        text = body('if (a) {', '    if (b)', '        return 1;', '    Release();', '    return 0;', '}',
                    'if (c) {', '    Release();', '    return 0;', '}', 'Release();', 'return 0;')
        found = sites(text, 'tail')
        self.assertEqual(len(found), 1)
        site = found[0]
        self.assertEqual(site.count, 4)             # as is, both copies, each alone
        got = apply_site(text, site, 1)
        self.assertEqual(got, body('if (a) {', '    if (b)', '        return 1;', '    goto fail;', '}',
                                   'if (c) {', '    goto fail;', '}', 'fail:', 'Release();', 'return 0;'
                                   ).replace('    fail:', 'fail:'))
        one = apply_site(text, site, 3)             # the second copy alone
        self.assertEqual(one.count('goto fail;'), 1)
        self.assertIn('            return 1;\n        Release();\n        return 0;\n    }\n    if (c) {\n        goto fail;', one)

    def test_goto_to_its_copy(self):
        text = body('if (a)', '    goto failed;', 'if (b) {', '    goto failed;', '}', 'return 1;',
                    'failed:', '    *p = 0;', '    return 0;', head='int F(int a, int b, int* p)')
        found = sites(text, 'tail')
        self.assertEqual(len(found), 1)
        got = apply_site(text, found[0], 1)
        self.assertEqual(got, body('if (a) {', '    *p = 0;', '    return 0;', '}', 'if (b) {', '    *p = 0;',
                                   '    return 0;', '}', 'return 1;', '    *p = 0;', '    return 0;',
                                   head='int F(int a, int b, int* p)'))
        one = apply_site(text, found[0], 2)         # the first goto copied, the label kept for the other
        self.assertIn('failed:', one)
        self.assertIn('if (a) {\n        *p = 0;', one)


class TemplateTests(unittest.TestCase):
    def render_all(self, text, kinds=KINDS):
        fn = parse_function(text, 'F', TYPES)
        found = SiteFinder(fn).find(kinds)
        template, kept = build_template(text, found)
        nodes = S.parse_template(template)
        return template, kept, nodes

    def test_base_reproduces_the_unit(self):
        text = body('int x = a * b + c;', 'for (int i = 0; i < a; i++) {', '    x += i;', '}', 'if (!p)',
                    '    return x;', 'return x - 1;')
        template, kept, nodes = self.render_all(text)
        self.assertTrue(kept)
        self.assertEqual(S.render(nodes, {}), text)

    def test_single_choices_render_as_applied(self):
        text = body('int x = a * b + c;', 'int y = a & b;', 'return x + y;')
        fn = parse_function(text, 'F', TYPES)
        found = SiteFinder(fn).find(('commute', 'swap'))
        template, kept = build_template(text, found)
        nodes = S.parse_template(template)
        for s in kept:
            self.assertEqual(S.render(nodes, {s.name: 1}), apply_site(text, s, 1), s.note)

    def test_nested_commutes_link_by_name(self):
        text = body('return (a + b) * c;')
        template, kept, nodes = self.render_all(text, ('commute',))
        outer = next(s for s in kept if s.note.startswith('(a + b) * c'))
        inner = next(s for s in kept if s.note.startswith('a + b'))
        self.assertIn('    return c * (b + a);\n', S.render(nodes, {outer.name: 1, inner.name: 1}))

    def test_introduce_does_not_nest_in_itself(self):
        text = body('return a * b + c;', head='float F(float a, float b, float c)')
        found = SiteFinder(parse_function(text, 'F', TYPES)).find(('introduce',))
        self.assertEqual(len(found), 2)
        template, kept = build_template(text, found)
        self.assertEqual(len(kept), 1)          # two insertions at one point clash; the first stays
        product = next(s for s in found if 'product' in s.note)
        template, kept = build_template(text, [product])
        self.assertIn('    float product = a * b;\n    return product + c;\n',
                      S.render(S.parse_template(template), {product.name: 1}))

    def test_clash_rules(self):
        a = Part(10, 20, [])
        self.assertTrue(_clash(a, Part(15, 25, [])))        # partial overlap
        self.assertTrue(_clash(a, Part(10, 20, [])))        # one span
        self.assertFalse(_clash(a, Part(12, 18, [])))       # nested
        self.assertFalse(_clash(a, Part(20, 30, [])))       # adjacent
        self.assertTrue(_clash(Part(5, 5, []), Part(5, 5, [])))
        self.assertFalse(_clash(Part(10, 10, []), a))


class SteeringTests(unittest.TestCase):
    def test_reason_and_shape_pick_kinds(self):
        row = {'reason': 'x87 operand order: ...', 'measured': {
            'shape': {'kind': 'structural', 'diffs': [40, 10, 38, 9], 'calls': True},
            'first_divergence': {'retail': 'fld dword ptr [esp + 4]', 'built': 'fmul st(1)'}}}
        prio = steering(row)
        for k in ('commute', 'compound', 'fold', 'introduce', 'declplace'):
            self.assertEqual(prio[k], 0, k)
        self.assertEqual(prio['loop'], 1)
        flow = steering({'reason': 'block layout: ...', 'measured': {
            'shape': {'diffs': [10, 10, 10, 10], 'calls': False}, 'first_divergence': {'retail': 'jne X'}}})
        self.assertEqual([k for k in KINDS if flow[k] == 0], ['swap', 'loop', 'invert', 'nullcmp', 'tail'])

    def test_rank_by_priority_then_distance(self):
        def site(kind, line):
            return Site(kind, [Part(0, 1, [[], []])], kind, line, line)
        ranked = rank_sites([site('commute', 50), site('swap', 12), site('loop', 11), site('commute', 10)],
                            {'commute': 0, 'swap': 1, 'loop': 1}, 10)
        self.assertEqual([(s.kind, s.first_line) for s in ranked],
                         [('commute', 10), ('commute', 50), ('loop', 11), ('swap', 12)])

    def test_masked_structure_guards_the_census(self):
        base = [50, 20, 40, 10]
        self.assertFalse(structure_worse([30, 20, 25, 10], base))      # fewer differences as is, none masked
        self.assertTrue(structure_worse([30, 21, 25, 10], base))       # frame slots masked: one more
        self.assertTrue(structure_worse([30, 18, 41, 11], base))       # both masked: one more
        self.assertFalse(structure_worse([60, 20, 45, 10], base))      # registers alone may move
        sound = {'census': 0.70, 'structure_worse': False}
        lucky = {'census': 0.75, 'structure_worse': True}
        exact = {'census': 1.0, 'exact': True, 'structure_worse': False}
        self.assertEqual(sorted([lucky, sound, exact], key=key_of, reverse=True), [exact, sound, lucky])

    def test_a_contradicted_variant_ranks_below_sound_ones(self):
        fine = {'census': 0.70, 'structure_worse': False, 'contradicted': []}
        against = {'census': 0.80, 'structure_worse': False, 'contradicted': ['SWAP12']}
        self.assertTrue(sound(fine))
        self.assertFalse(sound(against))
        self.assertEqual(sorted([against, fine], key=key_of, reverse=True), [fine, against])


class SiteReferenceTests(unittest.TestCase):
    """The statements each edit moves, which tools/variant_checks.py's checks read."""

    def text(self, text, node):
        return text[node.start:node.end]

    def test_swap_fold_introduce_and_declplace_name_their_statements(self):
        text = body('int n;', 'float t = a + b;', 'p->left = 1;', 'p->right = 2;', 'n = c * 2;', 'return t * n;',
                    head='float F(float a, float b, int c, Foo *p)')
        pairs = [(self.text(text, s.refs['a']), self.text(text, s.refs['b'])) for s in sites(text, 'swap')]
        self.assertIn(('p->left = 1;', 'p->right = 2;'), pairs)
        fold = next(s for s in sites(text, 'fold') if self.text(text, s.refs['decl']).startswith('float t'))
        self.assertEqual(self.text(text, fold.refs['use']), 'return t * n;')
        self.assertEqual([self.text(text, s) for s in fold.refs['mid']], ['p->left = 1;', 'p->right = 2;',
                                                                          'n = c * 2;'])
        intro = next(s for s in sites(text, 'introduce') if self.text(text, s.refs['expr']) == 't * n')
        self.assertEqual(self.text(text, intro.refs['stmt']), 'return t * n;')
        self.assertFalse([s for s in sites(text, 'declplace') if s.refs])      # no initializer moves
        text = body('int r = 0;', 'p->left = 1;', 'if (c) {', '    r += c;', '    p->right = r;', '}', 'return 0;',
                    head='int F(int c, Foo *p)')
        place = sites(text, 'declplace')[0]
        self.assertEqual((self.text(text, place.refs['decl']), self.text(text, place.refs['holder'])),
                         ('int r = 0;', 'r += c;'))

    def test_loop_and_invert_name_their_statement(self):
        text = body('int s = 0;', 'for (int i = 0; i < b; i++) {', '    s += a;', '}', 'if (s) s = 1; else s = 2;',
                    'return s;')
        self.assertTrue(self.text(text, sites(text, 'loop')[0].refs['loop']).startswith('for (int i = 0;'))
        self.assertTrue(self.text(text, sites(text, 'invert')[0].refs['if']).startswith('if (s)'))


if __name__ == '__main__':
    unittest.main()
