"""tools/type_census.py on a synthetic source tree: no game, compiler or SDK bytes are needed."""
import contextlib
import io
import json
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))

import type_census as tc  # noqa: E402

DESCRIPTORS = ['Base', 'Derived', 'Device', 'OnlyBase', 'Cpp', 'Dup', 'Missing']
HIERARCHIES = {'Base': ['OnlyBase'], 'Derived': ['Base', 'OnlyBase'], 'Device': [], 'Cpp': [], 'Dup': [],
               'Missing': []}

BASE_H = """
#pragma once
class OnlyBase { public: virtual ~OnlyBase(); };
class Base : public OnlyBase {
public:
    virtual ~Base();
    virtual void Tick();
    virtual int Draw(int x);
};
class Derived : public Base {
public:
    virtual void Tick();
    virtual void Extra();
    void Update(int a);
};
class Device { public: virtual ~Device(); virtual int Poll(); };
class Dup { public: virtual ~Dup(); };
"""

VIEWS_H = """
#pragma once
#include "Base.h"
// struct Commented { int a; };
#if 0
struct Disabled { int a; };
#endif
struct ComThing {
    virtual long __stdcall QueryInterface(const void* iid, void** object);
    virtual unsigned long __stdcall AddRef();
    virtual unsigned long __stdcall Release();
};
struct ComDerived : ComThing {};
struct V3 { float x, y, z; };
struct V3Call : V3 { V3Call(float x_, float y_, float z_); };
struct M4 {
    union {
        struct {
            float _11, _12, _13, _14;
            float _21, _22, _23, _24;
            float _31, _32, _33, _34;
            float _41, _42, _43, _44;
        };
        float m[4][4];
    };
};
struct M16 { float m[16]; };
struct DerivedView { virtual ~DerivedView(); virtual void Tick(); virtual int Draw(int x); virtual void Extra(); };
struct BaseView { virtual ~BaseView(); virtual void Tick(); };
struct Overlay : Base { int extra; };
struct WheelView { void Update(int a); };
struct ContactView { int x; };
struct DeviceView { int Poll(); };
struct Same { Same(); int a; };
struct Fold { Fold(); int a; };
struct CastView { int hp; };
struct PokeView { int n; };
struct LayoutView { void* vtable; int hp; };
struct Orphan { virtual void Run(); };
struct Plain { int a; };
struct UnknownThing { int a; };
struct Outer { struct Inner { int a; }; Inner inner; };
"""

USE_CPP = """
#include "Views.h"
void Derived::Update(int a) { ((CastView*)this)->hp = a; }
void Poke(Base* base) { reinterpret_cast<PokeView*>(base)->n = 1; }
const char* text = "struct InString { int a; };";
"""

BINDINGS = {
    '?Poll@DeviceView@@QAEHXZ': '0x00401100',
    '??0Same@@QAE@XZ': '0x00402000',
    '??0Derived@@QAE@XZ': '0x00402000',
    '_g_next': '0x00402100',
    '??0Fold@@QAE@XZ': '0x00403000',
    '??0Base@@QAE@XZ': '0x00403000',
    '_g_after': '0x00403010',
}
ALIASES = {
    '?Update@WheelView@@QAEXH@Z': '?Update@Derived@@QAEXH@Z',
    '?Merge@@YAXPAUContactView@@@Z': '?Merge@@YAXPAVBase@@@Z',
}
OVERRIDES = [{'class': 'Device', 'slots': [
    {'slot': 0, 'function_va': '0x00401000', 'relation': 'root'},
    {'slot': 1, 'function_va': '0x00401100', 'relation': 'introduced'}]}]


def synthetic_tree(root: Path) -> None:
    analysis = root / 'analysis'
    analysis.mkdir()
    (analysis / 'rtti_type_descriptors.json').write_text(json.dumps(
        [{'va': f'0x0056{i:04x}', 'decorated': f'.?AV{n}@@', 'name': n} for i, n in enumerate(DESCRIPTORS)]))
    (analysis / 'rtti_classes.json').write_text(json.dumps(
        [{'name': n, 'bases': [{'name': n}] + [{'name': b} for b in bases]} for n, bases in HIERARCHIES.items()]))
    (analysis / 'vtable_overrides.json').write_text(json.dumps(OVERRIDES))
    (root / 'config').mkdir()
    (root / 'config/game_build.json').write_text(json.dumps({'link_aliases': ALIASES}))
    x = root / 'src/x'
    x.mkdir(parents=True)
    (x / 'Base.h').write_text(BASE_H)
    (x / 'Views.h').write_text(VIEWS_H)
    (x / 'Use.cpp').write_text(USE_CPP)
    (x / 'Cpp.cpp').write_text('class Cpp { public: virtual ~Cpp(); };\n')
    (x / 'Other.cpp').write_text('class Dup { public: virtual ~Dup(); };\n')
    (x / 'A.bindings.json').write_text(json.dumps(BINDINGS))


class TypeCensusTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.td = tempfile.TemporaryDirectory()
        cls.root = Path(cls.td.name)
        synthetic_tree(cls.root)
        out = cls.root / 'work/types.json'
        with contextlib.redirect_stdout(io.StringIO()) as text:
            tc.main(['--root', str(cls.root), '--json', str(out)])
        cls.text = text.getvalue()
        cls.report = json.loads(out.read_text())
        cls.rows = {r['name']: r for r in cls.report['types']['rows']}

    @classmethod
    def tearDownClass(cls):
        cls.td.cleanup()

    def test_rtti_descriptors(self):
        r = self.report['rtti']
        self.assertEqual((r['descriptors'], r['with_locator'], r['base_only']), (7, 6, ['OnlyBase']))
        self.assertEqual(r['defined'], 6)
        self.assertEqual(r['only_in_cpp'], ['Cpp'])
        self.assertEqual(r['defined_more_than_once'], {'Dup': ['src/x/Base.h:17', 'src/x/Other.cpp:1']})
        self.assertEqual(r['not_defined'], ['Missing'])

    def test_categories(self):
        category = {n: r['category'] for n, r in self.rows.items()}
        for names, cat in ((('ComThing', 'ComDerived'), 'com'), (('V3', 'V3Call'), 'vector'),
                           (('M4', 'M16'), 'matrix'),
                           (('Plain', 'UnknownThing', 'Outer', 'Outer::Inner', 'Fold'), 'plain')):
            for name in names:
                self.assertEqual(category[name], cat, name)
        self.assertNotIn('Commented', self.rows)          # comments, #if 0 and strings are not code
        self.assertNotIn('Disabled', self.rows)
        self.assertNotIn('InString', self.rows)
        self.assertTrue(self.rows['UnknownThing'].get('named_like_view'))
        self.assertFalse(self.rows['Plain'].get('named_like_view'))
        self.assertEqual(self.report['types']['categories'],
                         {'view': 11, 'com': 2, 'vector': 2, 'matrix': 2, 'plain': 5})

    def test_view_evidence(self):
        expect = {
            'DerivedView': {'Derived': ['slot_names']},       # all three named slots, at Derived's indices
            'BaseView': {'Base': ['slot_names']},             # Derived agrees too; its base wins
            'WheelView': {'Derived': ['link_alias']},         # linked to a Derived member
            'ContactView': {'Base': ['link_alias']},          # same parameter of one linked function
            'DeviceView': {'Device': ['slot_va']},            # bound at Device's slot 1
            'Same': {'Derived': ['same_code']},               # bound with Derived's constructor
            'CastView': {'Derived': ['cast']},                # (CastView*)this in Derived::Update
            'PokeView': {'Base': ['cast']},                   # a Base* parameter cast to it
        }
        for name, views in expect.items():
            self.assertEqual(self.rows[name]['category'], 'view', name)
            self.assertEqual(self.rows[name]['views'], views, name)
        self.assertIn('rtti_base', self.rows['Overlay']['views']['Base'])
        for name in ('LayoutView', 'Orphan'):                # a vptr field; virtuals but no class
            self.assertEqual((self.rows[name]['category'], self.rows[name].get('views')), ('view', {}), name)
        self.assertEqual(self.rows['LayoutView']['vptr_field'], 'vtable')
        self.assertNotIn('views', self.rows['Fold'])        # a tiny shared constructor is no evidence
        self.assertEqual(self.report['types']['viewed_classes']['Device'], ['DeviceView'])

    def test_definitions_and_text_report(self):
        self.assertEqual(self.rows['ComThing']['definitions'], ['src/x/Views.h:8'])
        self.assertIn('RTTI type descriptors: 7 (6 with a complete object locator; 1 only as bases: OnlyBase)',
                      self.text)
        self.assertIn('\n  src/x/Views.h: BaseView, CastView, ContactView, DerivedView, DeviceView, LayoutView?, '
                      'Orphan?, Overlay, PokeView, Same, WheelView\n', self.text)
        self.assertIn('\n  Device: DeviceView (slot_va; src/x/Views.h:33)\n', self.text)

    def test_signature_classes(self):
        self.assertEqual(tc.signature_classes('?GetPositionIn@SoultreeObject@@QAEXPAV1@PAUVec3@@@Z'),
                         [None, 'SoultreeObject', 'Vec3'])
        self.assertEqual(tc.signature_classes('??H@YA?AUVec3@@ABU0@0@Z'), ['Vec3', 'Vec3', 'Vec3'])
        self.assertEqual(tc.signature_classes('??0Foo@@QAE@XZ'), [None])
        self.assertEqual(tc.signature_classes('?f@@YAXPAUInner@Outer@@0@Z'), [None, 'Outer::Inner', 'Outer::Inner'])
        self.assertIsNone(tc.signature_classes('?f@@YAXP6AXXZ@Z'))          # a function pointer: not read
        self.assertIsNone(tc.signature_classes('?g_x@@3PAUVec3@@A'))       # data, not a function
        self.assertEqual(tc.mangled_scope('?f@Inner@Outer@@QAEXXZ'), 'Outer::Inner')


if __name__ == '__main__':
    unittest.main()
