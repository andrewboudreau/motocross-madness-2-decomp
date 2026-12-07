"""mcm2tool/cxx_decls.py: classes, members, methods and comments found by the lexical scanner."""
from __future__ import annotations

import unittest

from mcm2tool.cxx_decls import blank, scan

SOURCE = '''// header
#define X(a) (a)
struct Base;
class Engine : public Base, private Other {
public:
    virtual ~Engine();
    virtual int Tick(float dt) = 0;   // slot 1
    static int count;
    int Inline() const { return rpm; }
    float rpm, torque;                // +0x04
    int gears[4];
    unsigned flags : 3;
    void (*callback)(int, float);
    union {
        int asInt;
        float asFloat;
    };
    struct Inner {
        int depth;
    } inner;
    struct {
        short a;
    } anon;
    friend class Base;
};
typedef struct {
    int x;
} Point;
template <class T> struct Box {
    T value;
};
int Engine::Tick(float dt) {
    int local = 0;   // +0x99 inside a body: no declaration
    return local;
}
'''


class CxxDeclsTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.sd = scan(SOURCE)

    def decl(self, name):
        return next(d for d in self.sd.decls if name in d.names)

    def test_classes_with_their_lines_bases_and_scopes(self):
        found = {(c.qualified, c.kind, c.head_line, c.close_line) for c in self.sd.classes}
        self.assertIn(('Engine', 'class', 4, 25), found)
        self.assertIn(('Engine::Inner', 'struct', 18, 20), found)
        self.assertIn(('Point', 'struct', 26, 28), found)          # named by its typedef
        engine = next(c for c in self.sd.classes if c.name == 'Engine')
        self.assertIn('public Base', engine.bases)
        box = next(c for c in self.sd.classes if c.name == 'Box')
        self.assertTrue(box.template)

    def test_data_members_and_their_declarators(self):
        self.assertEqual(self.decl('rpm').names, ['rpm', 'torque'])
        self.assertEqual(self.decl('gears').kind, 'data')
        self.assertEqual(self.decl('flags').kind, 'data')
        self.assertEqual(self.decl('callback').kind, 'data')      # a function pointer member
        self.assertEqual(self.decl('count').kind, 'static')
        self.assertEqual(self.decl('rpm').owner.qualified, 'Engine')

    def test_anonymous_union_members_belong_to_the_enclosing_class(self):
        as_int = self.decl('asInt')
        self.assertTrue(as_int.owner.anonymous)
        self.assertEqual(as_int.owner.named_owner.qualified, 'Engine')

    def test_unnamed_struct_with_a_declarator_is_its_own_owner(self):
        a = self.decl('a')
        self.assertTrue(a.owner.anonymous)
        self.assertEqual(a.owner.declarators, ['anon'])
        self.assertEqual(self.decl('anon').owner.qualified, 'Engine')

    def test_methods_virtual_pure_and_parameter_counts(self):
        dtor = self.decl('~Engine')
        self.assertEqual((dtor.kind, dtor.virtual, dtor.params), ('method', True, 0))
        tick = next(d for d in self.sd.decls if d.names == ['Tick'] and d.kind == 'method')
        self.assertEqual((tick.virtual, tick.pure, tick.params), (True, True, 1))
        inline = self.decl('Inline')
        self.assertTrue(inline.definition)

    def test_out_of_class_definition_records_its_qualifier(self):
        definition = next(d for d in self.sd.decls if d.kind == 'method-def')
        self.assertEqual((definition.qualifier, definition.names, definition.params), ('Engine', ['Tick'], 1))
        self.assertFalse(any('local' in d.names for d in self.sd.decls))

    def test_comments_record_column_text_and_trailing(self):
        comments = self.sd.comments
        self.assertFalse(comments[1].trailing)
        self.assertEqual((comments[7].text, comments[7].trailing), (' slot 1', True))
        self.assertEqual(SOURCE.split('\n')[9][comments[10].column:], '// +0x04')

    def test_blank_keeps_lines_and_drops_comments_literals_and_directives(self):
        code, comments = blank('int a; // c\n#define B 1\nconst char* s = "x // y";\r\n')
        self.assertEqual(len(code), 4)
        self.assertEqual(code[0].rstrip(), 'int a;')
        self.assertEqual(code[1], '')
        self.assertNotIn('y', code[2])
        self.assertEqual(list(comments), [1])

    def test_typedef_and_template_bodies_are_scanned(self):
        self.assertEqual(self.decl('x').owner.qualified, 'Point')
        self.assertEqual(self.decl('value').owner.qualified, 'Box')


if __name__ == '__main__':
    unittest.main()
