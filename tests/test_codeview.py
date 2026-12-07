"""mcm2tool/codeview.py: C11 type records, class layouts and vtable slots.

The byte tests build .debug$T records by hand (cvinfo.h layouts, VC6 leaf
numbers), so the parser runs without VC6. The VC6 test compiles a probe with
/Z7 and holds every computed vtable against the ones the object defines.
"""
from __future__ import annotations

import os
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

from mcm2tool import codeview as cv

ROOT = Path(__file__).resolve().parents[1]
PUBLIC, VIRTUAL, INTRO = 3, 1 << 2, 4 << 2
T_VOID, T_INT4, T_UINT4, T_REAL32, T_RCHAR, T_ULONG = 0x03, 0x74, 0x75, 0x40, 0x70, 0x22
NEAR32 = 0x0a


def pstr(text: str) -> bytes:
    data = text.encode('latin-1')
    return bytes([len(data)]) + data


def num(value: int) -> bytes:
    return struct.pack('<H', value) if value < 0x8000 else struct.pack('<HI', 0x8004, value)


def pad(data: bytes, to: int = 0) -> bytes:
    """LF_PADn bytes (0xf3 0xf2 0xf1) up to a multiple of four (plus `to`)."""
    n = (to - len(data)) % 4
    return data + bytes(0xf0 + n - i for i in range(n))


def member(attr, ti, offset, name):
    return pad(struct.pack('<HHI', cv.LF_MEMBER_ST, attr, ti) + num(offset) + pstr(name))


def bclass(ti, offset):
    return pad(struct.pack('<HHI', cv.LF_BCLASS, PUBLIC, ti) + num(offset))


def vbclass(leaf, ti, vbptr_type, vbptr_offset, index):
    return pad(struct.pack('<HHII', leaf, PUBLIC, ti, vbptr_type) + num(vbptr_offset) + num(index))


def vfunctab(ti):
    return pad(struct.pack('<HHI', cv.LF_VFUNCTAB, 0, ti))


def onemethod(attr, ti, name, vtable_offset=None):
    extra = struct.pack('<I', vtable_offset) if vtable_offset is not None else b''
    return pad(struct.pack('<HHI', cv.LF_ONEMETHOD_ST, attr, ti) + extra + pstr(name))


def method(count, mlist, name):
    return pad(struct.pack('<HHI', cv.LF_METHOD_ST, count, mlist) + pstr(name))


def stmember(ti, name):
    return pad(struct.pack('<HHI', cv.LF_STMEMBER_ST, PUBLIC, ti) + pstr(name))


class Section:
    """A .debug$T section under construction; add() returns each record's type index."""

    def __init__(self):
        self.records: list[bytes] = []

    def add(self, leaf: int, body: bytes) -> int:
        data = pad(struct.pack('<H', leaf) + body, 2)
        self.records.append(struct.pack('<H', len(data)) + data)
        return 0x1000 + len(self.records) - 1

    def structure(self, name, fields=0, size=0, count=0, vshape=0, forward=False):
        prop = cv.PROP_FORWARD if forward else 0
        return self.add(cv.LF_STRUCTURE_ST, struct.pack('<HHIII', count, prop, fields, 0, vshape)
                        + num(size) + pstr(name))

    def pointer(self, ti):
        return self.add(cv.LF_POINTER, struct.pack('<II', ti, NEAR32))

    def arglist(self, *types):
        return self.add(cv.LF_ARGLIST, struct.pack(f'<I{len(types)}I', len(types), *types))

    def mfunction(self, cls, this, args, count, adjust=0):
        return self.add(cv.LF_MFUNCTION, struct.pack('<IIIBBHIi', T_VOID, cls, this, 0x0b, 0, count, args, adjust))

    def raw(self) -> bytes:
        return cv.CV_SIGNATURE_C11 + b''.join(self.records)


def build() -> tuple[cv.CvTypes, dict[str, int]]:
    """Base { virtual ~Base(); virtual void f(int); virtual void f(float); int a; },
    Derived : Base { f(int); virtual g(); unsigned x:3, y:5; char name[16]; static int count; },
    Second { virtual h(); }, Multi : Base, Second { h(); },
    VB { virtual v(); int q; }, D1 : virtual VB { int r; }, D2 : virtual VB { v(); },
    Join : D1, D2, Own : virtual VB { virtual own(); }."""
    s = Section()
    shape = s.add(cv.LF_VTSHAPE, struct.pack('<H', 4) + b'\x00\x00')
    vfptr = s.pointer(shape)
    none, one_int, one_float = s.arglist(), s.arglist(T_INT4), s.arglist(T_REAL32)
    ti = {}

    fwd = s.structure('Base', forward=True)
    this = s.pointer(fwd)
    dtor, f_int, f_float = (s.mfunction(fwd, this, none, 0), s.mfunction(fwd, this, one_int, 1),
                            s.mfunction(fwd, this, one_float, 1))
    # VC6 lists the overloads in reverse order of declaration and records the offset
    # of the group's last slot for each.
    overloads = s.add(cv.LF_METHODLIST, struct.pack('<HHII', PUBLIC | INTRO, 0, f_float, 8)
                      + struct.pack('<HHII', PUBLIC | INTRO, 0, f_int, 8))
    fields = s.add(cv.LF_FIELDLIST, vfunctab(vfptr) + member(PUBLIC, T_INT4, 4, 'a')
                   + onemethod(PUBLIC | INTRO, dtor, '~Base', 0) + method(2, overloads, 'f'))
    ti['Base'] = s.structure('Base', fields, 8, 4, shape)

    fwd = s.structure('Derived', forward=True)
    this = s.pointer(fwd)
    g, df = s.mfunction(fwd, this, none, 0), s.mfunction(fwd, this, one_int, 1)
    x = s.add(cv.LF_BITFIELD, struct.pack('<IBB', T_UINT4, 3, 0))
    y = s.add(cv.LF_BITFIELD, struct.pack('<IBB', T_UINT4, 5, 3))
    name = s.add(cv.LF_ARRAY_ST, struct.pack('<II', T_RCHAR, T_ULONG) + num(16) + pstr(''))
    fields = s.add(cv.LF_FIELDLIST, bclass(ti['Base'], 0) + onemethod(PUBLIC | VIRTUAL, df, 'f')
                   + onemethod(PUBLIC | INTRO, g, 'g', 12) + member(PUBLIC, x, 8, 'x')
                   + member(PUBLIC, y, 8, 'y') + member(PUBLIC, name, 12, 'name') + stmember(T_INT4, 'count'))
    ti['Derived'] = s.structure('Derived', fields, 28, 7, shape)

    fwd = s.structure('Second', forward=True)
    h = s.mfunction(fwd, s.pointer(fwd), none, 0)
    ti['Second'] = s.structure('Second', s.add(cv.LF_FIELDLIST, vfunctab(vfptr) + onemethod(PUBLIC | INTRO, h, 'h', 0)),
                               4, 2, shape)
    fwd = s.structure('Multi', forward=True)
    mh = s.mfunction(fwd, s.pointer(fwd), none, 0, adjust=8)
    ti['Multi'] = s.structure('Multi', s.add(cv.LF_FIELDLIST, bclass(ti['Base'], 0) + bclass(ti['Second'], 8)
                                             + onemethod(PUBLIC | VIRTUAL, mh, 'h')), 12, 3)

    vbptr = s.pointer(s.pointer(T_INT4))
    fwd = s.structure('VB', forward=True)
    v = s.mfunction(fwd, s.pointer(fwd), none, 0)
    ti['VB'] = s.structure('VB', s.add(cv.LF_FIELDLIST, vfunctab(vfptr) + onemethod(PUBLIC | INTRO, v, 'v', 0)
                                       + member(PUBLIC, T_INT4, 4, 'q')), 8, 3, shape)
    ti['D1'] = s.structure('D1', s.add(cv.LF_FIELDLIST, vbclass(cv.LF_VBCLASS, ti['VB'], vbptr, 0, 1)
                                       + member(PUBLIC, T_INT4, 4, 'r')), 16, 2)
    fwd = s.structure('D2', forward=True)
    d2v = s.mfunction(fwd, s.pointer(fwd), none, 0)
    ti['D2'] = s.structure('D2', s.add(cv.LF_FIELDLIST, vbclass(cv.LF_VBCLASS, ti['VB'], vbptr, 0, 1)
                                       + onemethod(PUBLIC | VIRTUAL, d2v, 'v')), 12, 2)
    ti['Join'] = s.structure('Join', s.add(cv.LF_FIELDLIST, bclass(ti['D1'], 0) + bclass(ti['D2'], 8)
                                           + vbclass(cv.LF_IVBCLASS, ti['VB'], vbptr, 0, 1)), 20, 3)
    fwd = s.structure('Own', forward=True)
    own = s.mfunction(fwd, s.pointer(fwd), none, 0)
    ti['Own'] = s.structure('Own', s.add(cv.LF_FIELDLIST, vfunctab(vfptr)
                                         + vbclass(cv.LF_VBCLASS, ti['VB'], vbptr, 4, 1)
                                         + onemethod(PUBLIC | INTRO, own, 'own', 0)), 16, 3, shape)
    return cv.parse_cv_types(s.raw()), ti


class CodeViewBytesTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.types, cls.ti = build()
        cls.layouts = cv.class_layouts(cls.types)

    def slots(self, name):
        """{(table mangled path, slot): 'Class::method(params)'} of one class."""
        out = {}
        for table in cv.vtables(self.layouts[name], self.layouts.get):
            for slot, entry in enumerate(table.entries):
                if entry is not None:
                    out[(tuple(table.mangled), slot)] = f"{entry[0]}::{entry[1].name}({','.join(entry[1].params)})"
        return out

    def test_numeric_leaves_and_names(self):
        self.assertEqual(cv.numeric_leaf(struct.pack('<HI', 0x8004, 0x12345), 0), (0x12345, 6))
        self.assertEqual(cv.numeric_leaf(struct.pack('<Hh', 0x8001, -2), 0), (-2, 4))
        self.assertEqual(cv.numeric_leaf(struct.pack('<H', 0x7fff), 0), (0x7fff, 2))
        self.assertEqual(cv.pascal(pstr('Base'), 0), 'Base')

    def test_forward_references_resolve_to_the_complete_record(self):
        forward = next(i for i, t in self.types.items() if t.name == 'Base' and t.forward)
        self.assertEqual(cv.resolve(forward, self.types), self.ti['Base'])
        self.assertEqual(cv.type_size(forward, self.types), 8)

    def test_members_offsets_bitfields_arrays_and_statics(self):
        derived = self.layouts['Derived']
        self.assertEqual((derived.size, [(b.name, b.offset) for b in derived.bases]), (28, [('Base', 0)]))
        x, y, name = derived.member('x'), derived.member('y'), derived.member('name')
        self.assertEqual((x.offset, x.bit_position, x.bit_length, x.type), (8, 0, 3, 'unsigned int'))
        self.assertEqual((y.offset, y.bit_position, y.bit_length), (8, 3, 5))
        self.assertEqual((name.offset, name.size, name.count, name.element_size, name.type),
                         (12, 16, 16, 1, 'char[16]'))
        self.assertEqual(derived.statics, [('count', 'int')])
        self.assertEqual(self.layouts['Base'].vfptr, 0)

    def test_overloaded_introducing_virtuals_take_consecutive_slots_in_list_order(self):
        methods = {(m.name, tuple(m.params)): m.vtable_offset for m in self.layouts['Base'].methods}
        self.assertEqual(methods[('f', ('float',))], 4)
        self.assertEqual(methods[('f', ('int',))], 8)

    def test_single_inheritance_override_and_new_virtual(self):
        self.assertEqual(self.slots('Derived'), {
            ((), 0): 'Base::~Base()', ((), 1): 'Base::f(float)', ((), 2): 'Derived::f(int)',
            ((), 3): 'Derived::g()'})

    def test_multiple_inheritance_names_each_table_by_its_base(self):
        slots = self.slots('Multi')
        self.assertEqual(slots[(('Base',), 2)], 'Base::f(int)')
        self.assertEqual(slots[(('Second',), 0)], 'Multi::h()')
        tables = {tuple(t.mangled): t.offset for t in cv.vtables(self.layouts['Multi'], self.layouts.get)}
        self.assertEqual(tables, {('Base',): 0, ('Second',): 8})

    def test_virtual_base_table_and_final_overrider_from_any_path(self):
        d1 = cv.vtables(self.layouts['D1'], self.layouts.get)
        self.assertEqual([(t.vbase, t.offset, t.mangled) for t in d1], [('VB', 0, [])])
        join = cv.vtables(self.layouts['Join'], self.layouts.get)
        self.assertEqual(len(join), 1)                       # VB's table, reached through D1 and D2
        self.assertEqual(join[0].entries[0][0], 'D2')        # D2::v overrides VB::v on the other path

    def test_own_vfptr_beside_a_virtual_base_is_named_by_the_class(self):
        tables = {tuple(t.mangled): (t.vbase, t.offset) for t in cv.vtables(self.layouts['Own'], self.layouts.get)}
        self.assertEqual(tables, {('Own',): (None, 0), ('VB',): ('VB', 0)})

    def test_method_slots_lists_each_virtual_once_per_table(self):
        layout = self.layouts['Derived']
        tables = cv.vtables(layout, self.layouts.get)
        slots = cv.method_slots(layout, tables)
        by_name = {layout.methods[i].name: [s for _, s in hits] for i, hits in slots.items()}
        self.assertEqual(by_name, {'f': [2], 'g': [3]})


PROBE = r'''
struct Base { virtual ~Base(); virtual void f(int); virtual void f(float); int a; };
struct Derived : Base { void f(int); virtual void g(); unsigned x : 3; unsigned y : 5; char name[16];
                        static int count; };
struct Second { virtual void h(); };
struct Multi : Base, Second { void h(); };
struct VB { virtual void v(); int q; };
struct D1 : virtual VB { int r; };
struct D2 : virtual VB { void v(); };
struct Join : D1, D2 { };
struct Own : virtual VB { virtual void own(); };
struct Holder { union { int asInt; float asFloat; }; struct { short lo, hi; } pair; Derived inner[2]; };
Base::~Base() {}
void Base::f(int) {}
void Base::f(float) {}
void Derived::f(int) {}
void Derived::g() {}
void Second::h() {}
void Multi::h() {}
void VB::v() {}
void D2::v() {}
void Own::own() {}
int Derived::count;
Holder holder;
Base* Make(int kind) {
    if (kind == 1) return new Derived;
    if (kind == 2) return new Multi;
    if (kind == 3) { new Join; return 0; }
    if (kind == 4) { new Own; return 0; }
    return new Base;
}
'''


@unittest.skipUnless(os.environ.get('VC6_ROOT'), 'requires VC6 (VC6_ROOT)')
class CodeViewVc6Tests(unittest.TestCase):
    def test_probe_layouts_and_every_vtable_slot_match_the_object(self):
        from mcm2tool.coff import CoffObject
        from tools.layout_report import vtable_check
        with tempfile.TemporaryDirectory(prefix='mcm2-codeview-') as directory:
            source, obj = Path(directory) / 'probe.cpp', Path(directory) / 'probe.obj'
            source.write_text(PROBE, encoding='ascii')
            result = subprocess.run([sys.executable, str(ROOT / 'tools/compile.py'), str(source), '-o', str(obj),
                                     '--vc6-root', os.environ['VC6_ROOT'], '--profile', 'vc6_o2_mt'],
                                    cwd=ROOT, capture_output=True, text=True, encoding='latin-1',
                                    env={**os.environ, 'PYTHONPATH': str(ROOT)})
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            coff = CoffObject(obj)
            types, _ = cv.debug_sections(coff)
            layouts = cv.class_layouts(types)
            derived = layouts['Derived']
            self.assertEqual(derived.size, 28)
            self.assertEqual([(m.name, m.offset, m.bit_position, m.bit_length) for m in derived.members],
                             [('x', 8, 0, 3), ('y', 8, 3, 5), ('name', 12, None, None)])
            holder = layouts['Holder']
            self.assertEqual([(m.name, m.offset) for m in holder.members],
                             [('asInt', 0), ('asFloat', 0), ('pair', 4), ('inner', 8)])
            self.assertEqual((holder.member('inner').count, holder.member('inner').element), (2, 'Derived'))
            checks = vtable_check(coff, layouts)
            self.assertGreaterEqual(set(checks), {'Base', 'Derived', 'Multi', 'Join', 'Own'})
            self.assertEqual([m for check in checks.values() for m in check['mismatches']], [])
            self.assertGreaterEqual(sum(check['slots'] for check in checks.values()), 15)


if __name__ == '__main__':
    unittest.main()
