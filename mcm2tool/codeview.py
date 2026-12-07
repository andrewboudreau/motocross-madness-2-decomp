"""CodeView C11 debug records of VC6 /Z7 objects: types (.debug$T) and frame symbols (.debug$S).

VC5 and VC6 write the C11 generation (section signature 2): 32-bit type
indices, and names as length-prefixed strings (the ``_ST`` leaves). The record
layouts follow microsoft/microsoft-pdb include/cvinfo.h. Leaves read here, with
the numbers VC6 writes:

  types       LF_VTSHAPE 0x000a, LF_MODIFIER 0x1001, LF_POINTER 0x1002,
              LF_ARRAY_ST 0x1003, LF_CLASS_ST 0x1004, LF_STRUCTURE_ST 0x1005,
              LF_UNION_ST 0x1006, LF_ENUM_ST 0x1007, LF_PROCEDURE 0x1008,
              LF_MFUNCTION 0x1009
  lists       LF_ARGLIST 0x1201, LF_FIELDLIST 0x1203, LF_BITFIELD 0x1205,
              LF_METHODLIST 0x1206
  field list  LF_ENUMERATE_ST 0x0403, LF_BCLASS 0x1400, LF_VBCLASS 0x1401,
              LF_IVBCLASS 0x1402, LF_FRIENDFCN_ST 0x1403, LF_INDEX 0x1404,
              LF_MEMBER_ST 0x1405, LF_STMEMBER_ST 0x1406, LF_METHOD_ST 0x1407,
              LF_NESTTYPE_ST 0x1408, LF_VFUNCTAB 0x1409, LF_FRIENDCLS 0x140a,
              LF_ONEMETHOD_ST 0x140b, LF_VFUNCOFF 0x140c, LF_NESTTYPEEX_ST 0x140d;
              LF_PAD0..LF_PAD15 (0xf0..0xff) align the entries
  numeric     values below 0x8000 inline; LF_CHAR 0x8000, LF_SHORT 0x8001,
              LF_USHORT 0x8002, LF_LONG 0x8003, LF_ULONG 0x8004,
              LF_QUADWORD 0x8009, LF_UQUADWORD 0x800a
  symbols     S_END 0x0006, S_BLOCK32 0x0207, S_REGISTER_ST 0x1001,
              S_BPREL32_ST 0x1006, S_GPROC32_ST 0x100a, S_LPROC32_ST 0x100b

Field attributes (CV_fldattr_t): access in bits 0-1 (1 private, 2 protected,
3 public), method property in bits 2-4 (0 plain, 1 virtual, 2 static, 3 friend,
4 introducing virtual, 5 pure virtual, 6 pure introducing virtual), bit 8 marks
a compiler-generated member. Only introducing virtuals carry their vtable
offset; an override takes the slot of the base method it overrides, which
`vtables` finds by name and parameter types (any destructor overrides a base
destructor).

`class_layout` turns one class record into its layout (size, bases, own vfptr,
data members with offsets and bit-fields, static members, methods); `vtables`
assigns every virtual method its slot in each vtable of the complete object.
"""
from __future__ import annotations

import struct
from dataclasses import dataclass, field

CV_SIGNATURE_C11 = b'\x02\x00\x00\x00'

LF_VTSHAPE = 0x000a
LF_MODIFIER = 0x1001
LF_POINTER = 0x1002
LF_ARRAY_ST = 0x1003
LF_CLASS_ST = 0x1004
LF_STRUCTURE_ST = 0x1005
LF_UNION_ST = 0x1006
LF_ENUM_ST = 0x1007
LF_PROCEDURE = 0x1008
LF_MFUNCTION = 0x1009
LF_ARGLIST = 0x1201
LF_FIELDLIST = 0x1203
LF_BITFIELD = 0x1205
LF_METHODLIST = 0x1206
LF_ENUMERATE_ST = 0x0403
LF_BCLASS = 0x1400
LF_VBCLASS = 0x1401
LF_IVBCLASS = 0x1402
LF_FRIENDFCN_ST = 0x1403
LF_INDEX = 0x1404
LF_MEMBER_ST = 0x1405
LF_STMEMBER_ST = 0x1406
LF_METHOD_ST = 0x1407
LF_NESTTYPE_ST = 0x1408
LF_VFUNCTAB = 0x1409
LF_FRIENDCLS = 0x140a
LF_ONEMETHOD_ST = 0x140b
LF_VFUNCOFF = 0x140c
LF_NESTTYPEEX_ST = 0x140d

CLASS_LEAVES = (LF_CLASS_ST, LF_STRUCTURE_ST, LF_UNION_ST)
CLASS_KIND = {LF_CLASS_ST: 'class', LF_STRUCTURE_ST: 'struct', LF_UNION_ST: 'union'}

PROP_FORWARD = 0x80          # CV_prop_t fwdref
ATTR_COMPILER_GENERATED = 0x100
ACCESS = {0: '', 1: 'private', 2: 'protected', 3: 'public'}
METHOD_KIND = {0: 'plain', 1: 'virtual', 2: 'static', 3: 'friend', 4: 'intro',
               5: 'pure', 6: 'pure-intro'}
VIRTUAL_KINDS = frozenset({'virtual', 'intro', 'pure', 'pure-intro'})
INTRO_KINDS = frozenset({'intro', 'pure-intro'})

# CodeView primitive type sizes (the low byte is the kind, 0x04xx a 32-bit near pointer).
_PRIMITIVE_SIZES = {
    0x10: 1, 0x20: 1, 0x70: 1, 0x30: 1, 0x68: 1, 0x69: 1,   # char, uchar, rchar, bool08, int1, uint1
    0x11: 2, 0x21: 2, 0x31: 2, 0x71: 2, 0x72: 2, 0x73: 2,   # short, ushort, bool16, wchar, int2, uint2
    0x12: 4, 0x22: 4, 0x32: 4, 0x40: 4, 0x74: 4, 0x75: 4,   # long, ulong, bool32, real32, int4, uint4
    0x13: 8, 0x23: 8, 0x41: 8, 0x76: 8, 0x77: 8,            # quad, uquad, real64, int8, uint8
    0x42: 10, 0x03: 0, 0x08: 4,                             # real80, void, HRESULT
}
_PRIMITIVE_NAMES = {
    0x03: 'void', 0x08: 'HRESULT',
    0x10: 'signed char', 0x11: 'short', 0x12: 'long', 0x13: '__int64',
    0x20: 'unsigned char', 0x21: 'unsigned short', 0x22: 'unsigned long', 0x23: 'unsigned __int64',
    0x30: 'bool', 0x31: 'bool16', 0x32: 'bool32',
    0x40: 'float', 0x41: 'double', 0x42: 'long double',
    0x68: 'signed char', 0x69: 'unsigned char',
    0x70: 'char', 0x71: 'wchar_t', 0x72: 'short', 0x73: 'unsigned short',
    0x74: 'int', 0x75: 'unsigned int', 0x76: '__int64', 0x77: 'unsigned __int64',
}
# Pointer-to-member sizes by CV_pmtype (data: single, multiple, virtual, general; then functions).
_MEMBER_POINTER_SIZES = {1: 4, 2: 4, 3: 8, 4: 12, 5: 4, 6: 8, 7: 12, 8: 16}


def primitive_size(ti: int) -> int | None:
    """Size of a CodeView primitive type index, None when unknown."""
    if ti >= 0x1000:
        return None
    mode = (ti >> 8) & 0x7
    if mode in (2, 4, 6):   # far/near 32-bit pointer modes
        return 4
    if mode != 0:
        return None
    return _PRIMITIVE_SIZES.get(ti & 0xff)


def primitive_name(ti: int) -> str:
    base = _PRIMITIVE_NAMES.get(ti & 0xff, f'<primitive {ti & 0xff:#x}>')
    return base + '*' if (ti >> 8) & 0x7 else base


def numeric_leaf(body: bytes, pos: int) -> tuple[int, int]:
    """Decode a CodeView numeric leaf at ``pos``: (value, next position)."""
    v = struct.unpack_from('<H', body, pos)[0]
    if v < 0x8000:
        return v, pos + 2
    if v == 0x8000:   # LF_CHAR
        return struct.unpack_from('<b', body, pos + 2)[0], pos + 3
    if v == 0x8001:   # LF_SHORT
        return struct.unpack_from('<h', body, pos + 2)[0], pos + 4
    if v == 0x8002:   # LF_USHORT
        return struct.unpack_from('<H', body, pos + 2)[0], pos + 4
    if v == 0x8003:   # LF_LONG
        return struct.unpack_from('<i', body, pos + 2)[0], pos + 6
    if v == 0x8004:   # LF_ULONG
        return struct.unpack_from('<I', body, pos + 2)[0], pos + 6
    if v == 0x8009:   # LF_QUADWORD
        return struct.unpack_from('<q', body, pos + 2)[0], pos + 10
    if v == 0x800a:   # LF_UQUADWORD
        return struct.unpack_from('<Q', body, pos + 2)[0], pos + 10
    raise ValueError(f'unsupported numeric leaf {v:#x}')


def pascal(body: bytes, pos: int) -> str:
    n = body[pos]
    return body[pos + 1:pos + 1 + n].decode('latin1')


# --------------------------------------------------------------------------
# Type records
# --------------------------------------------------------------------------

@dataclass
class CvField:
    """One entry of an LF_FIELDLIST."""
    kind: str                      # base vbase ivbase member static method onemethod nested
                                   # vfunctab friendfcn friendcls index enumerate
    name: str = ''
    type: int = 0                  # member/base type; method type or LF_METHODLIST (kind 'method')
    attr: int = 0
    offset: int | None = None      # member and base offset, vfptr offset
    vbptr_offset: int | None = None    # virtual bases: vbptr offset from the address point
    vbtable_index: int | None = None   # virtual bases: index of the base's entry in the vbtable
    count: int | None = None       # LF_METHOD_ST: number of overloads
    vtable_offset: int | None = None   # introducing virtual: byte offset of its slot
    value: int | None = None       # LF_ENUMERATE_ST


@dataclass
class CvMethodEntry:
    """One entry of an LF_METHODLIST."""
    attr: int
    type: int
    vtable_offset: int | None = None


@dataclass
class CvType:
    leaf: int
    size: int | None = None
    name: str = ''
    forward: bool = False
    base: int | None = None        # LF_MODIFIER/LF_POINTER/LF_ARRAY/LF_BITFIELD/LF_ENUM underlying type
    attr: int = 0                  # modifier or pointer attributes
    count: int = 0                 # members, parameters or vtable entries
    prop: int = 0
    field_list: int = 0
    derived: int = 0
    vshape: int = 0
    index_type: int = 0
    return_type: int = 0
    class_type: int = 0
    this_type: int = 0
    call: int = 0
    arglist: int = 0
    this_adjust: int = 0
    containing_class: int = 0      # pointer to member
    bit_length: int = 0
    bit_position: int = 0
    items: list = field(default_factory=list)   # LF_ARGLIST types, LF_FIELDLIST CvFields,
                                                # LF_METHODLIST CvMethodEntries


class CvTypes(dict):
    """{type index: CvType} with a lazily built index of complete records by name."""

    _by_name: dict | None = None

    def complete(self, name: str, leaves=CLASS_LEAVES) -> list[int]:
        if self._by_name is None:
            by_name: dict[str, list[int]] = {}
            for ti, t in self.items():
                if t.leaf in CLASS_LEAVES + (LF_ENUM_ST,) and not t.forward:
                    by_name.setdefault(t.name, []).append(ti)
            self._by_name = by_name
        return [ti for ti in self._by_name.get(name, ()) if self[ti].leaf in leaves]


def parse_field_list(body: bytes) -> list[CvField]:
    """The entries of an LF_FIELDLIST body (after the leaf). Raises ValueError on an unknown entry."""
    out: list[CvField] = []
    pos, n = 0, len(body)
    while pos + 2 <= n:
        first = body[pos]
        if first >= 0xf0:                 # LF_PADn: skip to the next entry
            pos += (first & 0x0f) or 1
            continue
        leaf = struct.unpack_from('<H', body, pos)[0]
        p = pos + 2
        if leaf == LF_BCLASS:
            attr, ti = struct.unpack_from('<HI', body, p)
            off, p = numeric_leaf(body, p + 6)
            out.append(CvField('base', type=ti, attr=attr, offset=off))
        elif leaf in (LF_VBCLASS, LF_IVBCLASS):
            attr, ti, _vbptr = struct.unpack_from('<HII', body, p)
            vbpoff, p = numeric_leaf(body, p + 10)
            vbindex, p = numeric_leaf(body, p)
            out.append(CvField('vbase' if leaf == LF_VBCLASS else 'ivbase', type=ti, attr=attr,
                               vbptr_offset=vbpoff, vbtable_index=vbindex))
        elif leaf == LF_ENUMERATE_ST:
            attr = struct.unpack_from('<H', body, p)[0]
            value, p = numeric_leaf(body, p + 2)
            name = pascal(body, p)
            p += 1 + len(name)
            out.append(CvField('enumerate', name=name, attr=attr, value=value))
        elif leaf in (LF_FRIENDFCN_ST, LF_NESTTYPE_ST):
            ti = struct.unpack_from('<I', body, p + 2)[0]
            name = pascal(body, p + 6)
            p += 7 + len(name)
            out.append(CvField('friendfcn' if leaf == LF_FRIENDFCN_ST else 'nested', name=name, type=ti))
        elif leaf in (LF_INDEX, LF_FRIENDCLS):
            ti = struct.unpack_from('<I', body, p + 2)[0]
            p += 6
            out.append(CvField('index' if leaf == LF_INDEX else 'friendcls', type=ti))
        elif leaf == LF_MEMBER_ST:
            attr, ti = struct.unpack_from('<HI', body, p)
            off, p = numeric_leaf(body, p + 6)
            name = pascal(body, p)
            p += 1 + len(name)
            out.append(CvField('member', name=name, type=ti, attr=attr, offset=off))
        elif leaf in (LF_STMEMBER_ST, LF_NESTTYPEEX_ST):
            attr, ti = struct.unpack_from('<HI', body, p)
            name = pascal(body, p + 6)
            p += 7 + len(name)
            out.append(CvField('static' if leaf == LF_STMEMBER_ST else 'nested', name=name, type=ti, attr=attr))
        elif leaf == LF_METHOD_ST:
            count, mlist = struct.unpack_from('<HI', body, p)
            name = pascal(body, p + 6)
            p += 7 + len(name)
            out.append(CvField('method', name=name, type=mlist, count=count))
        elif leaf == LF_VFUNCTAB:
            ti = struct.unpack_from('<I', body, p + 2)[0]
            p += 6
            out.append(CvField('vfunctab', type=ti, offset=0))
        elif leaf == LF_VFUNCOFF:
            ti, off = struct.unpack_from('<Ii', body, p + 2)
            p += 10
            out.append(CvField('vfunctab', type=ti, offset=off))
        elif leaf == LF_ONEMETHOD_ST:
            attr, ti = struct.unpack_from('<HI', body, p)
            p += 6
            vt = None
            if METHOD_KIND.get((attr >> 2) & 7) in INTRO_KINDS:
                vt = struct.unpack_from('<I', body, p)[0]
                p += 4
            name = pascal(body, p)
            p += 1 + len(name)
            out.append(CvField('onemethod', name=name, type=ti, attr=attr, vtable_offset=vt))
        else:
            raise ValueError(f'unknown field list leaf {leaf:#06x} at {pos}')
        pos = p
    return out


def parse_method_list(body: bytes) -> list[CvMethodEntry]:
    out = []
    pos = 0
    while pos + 8 <= len(body):
        attr, _pad, ti = struct.unpack_from('<HHI', body, pos)
        pos += 8
        vt = None
        if METHOD_KIND.get((attr >> 2) & 7) in INTRO_KINDS:
            vt = struct.unpack_from('<I', body, pos)[0]
            pos += 4
        out.append(CvMethodEntry(attr, ti, vt))
    return out


def _parse_type(leaf: int, body: bytes) -> CvType:
    t = CvType(leaf)
    if leaf == LF_MODIFIER:
        t.base, t.attr = struct.unpack_from('<IH', body, 0)
    elif leaf == LF_POINTER:
        t.base, t.attr = struct.unpack_from('<II', body, 0)
        t.size = 4
        if (t.attr >> 5) & 7 in (2, 3) and len(body) >= 14:     # pointer to data / function member
            t.containing_class, pmtype = struct.unpack_from('<IH', body, 8)
            t.size = _MEMBER_POINTER_SIZES.get(pmtype, 4)
    elif leaf == LF_ARRAY_ST:     # element type, index type, numeric length, name
        t.base, t.index_type = struct.unpack_from('<II', body, 0)
        t.size, p = numeric_leaf(body, 8)
        t.name = pascal(body, p)
    elif leaf in (LF_CLASS_ST, LF_STRUCTURE_ST):    # count, property, fields, derived, vshape, length, name
        t.count, t.prop, t.field_list, t.derived, t.vshape = struct.unpack_from('<HHIII', body, 0)
        t.size, p = numeric_leaf(body, 16)
        t.name = pascal(body, p)
        t.forward = bool(t.prop & PROP_FORWARD)
    elif leaf == LF_UNION_ST:     # count, property, fields, length, name
        t.count, t.prop, t.field_list = struct.unpack_from('<HHI', body, 0)
        t.size, p = numeric_leaf(body, 8)
        t.name = pascal(body, p)
        t.forward = bool(t.prop & PROP_FORWARD)
    elif leaf == LF_ENUM_ST:      # count, property, underlying type, fields, name
        t.count, t.prop, t.base, t.field_list = struct.unpack_from('<HHII', body, 0)
        t.name = pascal(body, 12)
        t.size = primitive_size(t.base) or 4
        t.forward = bool(t.prop & PROP_FORWARD)
    elif leaf == LF_PROCEDURE:    # return type, call, reserved, parameter count, arglist
        t.return_type, t.call, _r, t.count, t.arglist = struct.unpack_from('<IBBHI', body, 0)
    elif leaf == LF_MFUNCTION:    # return, class, this, call, reserved, count, arglist, this adjust
        (t.return_type, t.class_type, t.this_type, t.call, _r, t.count, t.arglist,
         t.this_adjust) = struct.unpack_from('<IIIBBHIi', body, 0)
    elif leaf == LF_VTSHAPE:
        t.count = struct.unpack_from('<H', body, 0)[0]
    elif leaf == LF_ARGLIST:
        n = struct.unpack_from('<I', body, 0)[0]
        t.count = n
        t.items = list(struct.unpack_from(f'<{n}I', body, 4))
    elif leaf == LF_BITFIELD:     # underlying type, length, position
        t.base, t.bit_length, t.bit_position = struct.unpack_from('<IBB', body, 0)
    elif leaf == LF_FIELDLIST:
        t.items = parse_field_list(body)
    elif leaf == LF_METHODLIST:
        t.items = parse_method_list(body)
    return t


def parse_cv_types(raw: bytes) -> CvTypes:
    """Parse a .debug$T section (C11 leaves) into {type index: CvType}.

    A record that does not decode keeps only its leaf, so later indices stay right.
    """
    types = CvTypes()
    pos = 4 if raw[:4] == CV_SIGNATURE_C11 else 0
    index = 0x1000
    while pos + 4 <= len(raw):
        length, leaf = struct.unpack_from('<HH', raw, pos)
        if length < 2:
            break
        body = raw[pos + 4:pos + 2 + length]
        try:
            t = _parse_type(leaf, body)
        except (struct.error, IndexError, ValueError):
            t = CvType(leaf)
        types[index] = t
        index += 1
        pos += 2 + length
    return types


def resolve(ti: int, types: dict[int, CvType]) -> int:
    """The complete record a forward class/union/enum reference names (``ti`` when none)."""
    t = types.get(ti)
    if t is None or not t.forward:
        return ti
    leaves = (LF_UNION_ST,) if t.leaf == LF_UNION_ST else (LF_ENUM_ST,) if t.leaf == LF_ENUM_ST \
        else (LF_CLASS_ST, LF_STRUCTURE_ST)
    if isinstance(types, CvTypes):
        found = types.complete(t.name, leaves)
    else:
        found = [k for k, o in types.items() if o.leaf in leaves and o.name == t.name and not o.forward]
    return found[0] if found else ti


def type_size(ti: int, types: dict[int, CvType]) -> int | None:
    """Byte size of CodeView type ``ti``; forward references resolve by name."""
    p = primitive_size(ti)
    if p is not None:
        return p
    t = types.get(ti)
    if t is None:
        return None
    if t.leaf in (LF_MODIFIER, LF_BITFIELD) and t.base is not None:
        return type_size(t.base, types)
    if t.forward or (t.size == 0 and t.leaf in CLASS_LEAVES):
        target = resolve(ti, types)
        if target == ti:
            for other in types.values():     # a zero-size record: any complete one of the name
                if other.leaf == t.leaf and other.name == t.name and not other.forward and other.size:
                    return other.size
            return None
        return types[target].size
    return t.size


def type_name(ti: int, types: dict[int, CvType], depth: int = 0) -> str:
    """A C-like spelling of type ``ti`` (``int``, ``Vec3*``, ``float[3][4]``, ``void (*)(int)``)."""
    if ti < 0x1000:
        return primitive_name(ti)
    t = types.get(ti)
    if t is None or depth > 12:
        return f'<type {ti:#x}>'
    if t.leaf in CLASS_LEAVES or t.leaf == LF_ENUM_ST:
        return t.name
    if t.leaf == LF_MODIFIER:
        quals = ' '.join(q for bit, q in ((1, 'const'), (2, 'volatile'), (4, '__unaligned')) if t.attr & bit)
        return f'{quals} {type_name(t.base, types, depth + 1)}'.strip()
    if t.leaf == LF_BITFIELD:
        return type_name(t.base, types, depth + 1)
    if t.leaf == LF_POINTER:
        mode = (t.attr >> 5) & 7
        target = types.get(t.base)
        const = ' const' if t.attr & 0x400 else ''
        if mode == 3 or (target is not None and target.leaf == LF_MFUNCTION):
            return _function_name(t.base, types, '(' + _scope(t.containing_class, types) + '*)', depth)
        if mode == 2:
            return f'{type_name(t.base, types, depth + 1)} {_scope(t.containing_class, types)}*'
        if target is not None and target.leaf == LF_PROCEDURE:
            return _function_name(t.base, types, '(*)', depth)
        return type_name(t.base, types, depth + 1) + ('&' if mode == 1 else '*') + const
    if t.leaf == LF_ARRAY_ST:
        dims = []
        cur = t
        while cur is not None and cur.leaf == LF_ARRAY_ST:
            elem_size = type_size(cur.base, types)
            dims.append(str(cur.size // elem_size) if elem_size else '?')
            base = cur.base
            cur = types.get(base) if base >= 0x1000 else None
        return type_name(base, types, depth + 1) + ''.join(f'[{d}]' for d in dims)
    if t.leaf in (LF_PROCEDURE, LF_MFUNCTION):
        return _function_name(ti, types, '', depth)
    return f'<leaf {t.leaf:#x}>'


def _scope(ti: int, types) -> str:
    return type_name(ti, types) + '::' if ti else ''


def parameter_types(ti: int, types: dict[int, CvType]) -> list[str]:
    """Spelled parameter types of an LF_PROCEDURE or LF_MFUNCTION (``void`` alone is no parameter)."""
    t = types.get(ti)
    if t is None:
        return []
    args = types.get(t.arglist)
    names = [type_name(a, types) for a in (args.items if args is not None else [])]
    return [] if names == ['void'] else names


def _function_name(ti: int, types, declarator: str, depth: int) -> str:
    t = types.get(ti)
    if t is None:
        return f'<type {ti:#x}>'
    ret = type_name(t.return_type, types, depth + 1)
    params = ', '.join(parameter_types(ti, types))
    return f'{ret} {declarator}({params})' if declarator else f'{ret} ({params})'


def element_type(ti: int, types: dict[int, CvType]) -> tuple[int, int]:
    """(element type, element count) of a member type: arrays flatten to their innermost
    element, modifiers are dropped, anything else is one element of itself."""
    count = 1
    for _ in range(16):
        t = types.get(ti) if ti >= 0x1000 else None
        if t is None:
            break
        if t.leaf == LF_MODIFIER and t.base is not None:
            ti = t.base
        elif t.leaf == LF_ARRAY_ST and t.base is not None:
            elem = type_size(t.base, types)
            count *= (t.size // elem) if elem else 1
            ti = t.base
        else:
            break
    return resolve(ti, types), count


def field_entries(ti: int, types: dict[int, CvType]) -> list[CvField]:
    """Every entry of field list ``ti``, LF_INDEX continuations followed."""
    out: list[CvField] = []
    seen = set()
    while ti and ti not in seen:
        seen.add(ti)
        t = types.get(ti)
        if t is None or t.leaf != LF_FIELDLIST:
            break
        ti = 0
        for entry in t.items:
            if entry.kind == 'index':
                ti = entry.type
            else:
                out.append(entry)
    return out


# --------------------------------------------------------------------------
# Class layouts and vtables
# --------------------------------------------------------------------------

@dataclass
class Member:
    name: str
    offset: int
    type: str
    size: int | None
    bit_position: int | None = None
    bit_length: int | None = None
    access: str = ''
    type_index: int = 0
    element: str | None = None         # class/struct/union name of the (innermost array) element
    count: int = 1                     # array elements (1 for a non-array)
    element_size: int | None = None
    element_index: int = 0             # type index of the element


@dataclass
class Base:
    name: str
    offset: int | None                 # None for a virtual base (found through the vbtable)
    virtual: str = ''                  # '' direct, 'virtual', or 'indirect' (a base's virtual base)
    vbptr_offset: int | None = None
    vbtable_index: int | None = None
    access: str = ''


@dataclass
class Method:
    name: str
    kind: str                          # plain, virtual, static, friend, intro, pure, pure-intro
    access: str
    params: list[str]
    vtable_offset: int | None = None   # introducing virtuals: byte offset of the slot
    this_adjust: int = 0
    compiler_generated: bool = False
    type_index: int = 0

    @property
    def is_virtual(self) -> bool:
        return self.kind in VIRTUAL_KINDS

    def key(self) -> tuple:
        return ('~',) if self.name.startswith('~') else (self.name, tuple(self.params))


@dataclass
class ClassLayout:
    name: str
    kind: str                          # class, struct, union
    size: int
    bases: list[Base] = field(default_factory=list)
    vfptr: int | None = None           # offset of the class's own vfptr (LF_VFUNCTAB)
    members: list[Member] = field(default_factory=list)
    statics: list[tuple[str, str]] = field(default_factory=list)
    methods: list[Method] = field(default_factory=list)
    nested: list[str] = field(default_factory=list)
    type_index: int = 0

    def member(self, name: str) -> Member | None:
        for m in self.members:
            if m.name == name:
                return m
        return None


def class_layout(ti: int, types: dict[int, CvType]) -> ClassLayout | None:
    """The layout of class/struct/union record ``ti`` (a forward reference resolves by name)."""
    ti = resolve(ti, types)
    t = types.get(ti)
    if t is None or t.leaf not in CLASS_LEAVES or t.forward:
        return None
    out = ClassLayout(t.name, CLASS_KIND[t.leaf], t.size or 0, type_index=ti)
    for entry in field_entries(t.field_list, types):
        access = ACCESS.get(entry.attr & 3, '')
        if entry.kind == 'base':
            out.bases.append(Base(type_name(entry.type, types), entry.offset, access=access))
        elif entry.kind in ('vbase', 'ivbase'):
            out.bases.append(Base(type_name(entry.type, types), None,
                                  'virtual' if entry.kind == 'vbase' else 'indirect',
                                  entry.vbptr_offset, entry.vbtable_index, access))
        elif entry.kind == 'vfunctab':
            out.vfptr = entry.offset
        elif entry.kind == 'member':
            member_type = types.get(entry.type)
            bitfield = member_type is not None and member_type.leaf == LF_BITFIELD
            elem, count = element_type(entry.type, types)
            elem_record = types.get(elem)
            out.members.append(Member(entry.name, entry.offset, type_name(entry.type, types),
                                      type_size(entry.type, types),
                                      member_type.bit_position if bitfield else None,
                                      member_type.bit_length if bitfield else None,
                                      access, entry.type,
                                      elem_record.name if elem_record is not None
                                      and elem_record.leaf in CLASS_LEAVES else None,
                                      count, type_size(elem, types), elem))
        elif entry.kind == 'static':
            out.statics.append((entry.name, type_name(entry.type, types)))
        elif entry.kind == 'nested':
            out.nested.append(entry.name)
        elif entry.kind == 'onemethod':
            out.methods.append(_method(entry.name, entry.attr, entry.type, entry.vtable_offset, types))
        elif entry.kind == 'method':
            mlist = types.get(entry.type)
            group = [_method(entry.name, item.attr, item.type, item.vtable_offset, types)
                     for item in (mlist.items if mlist is not None and mlist.leaf == LF_METHODLIST else [])]
            out.methods.extend(_spread_overloads(group))
    return out


def _spread_overloads(group: list[Method]) -> list[Method]:
    """Give each introducing overload of one name its own slot.

    VC6 groups the new overloads of a name in consecutive slots, in the order
    of the LF_METHODLIST (the reverse of declaration order), and records the
    offset of the group's last slot for every one of them.
    """
    by_offset: dict[int, list[Method]] = {}
    for method in group:
        if method.kind in INTRO_KINDS and method.vtable_offset is not None:
            by_offset.setdefault(method.vtable_offset, []).append(method)
    for recorded, same in by_offset.items():
        for i, method in enumerate(same):
            method.vtable_offset = recorded - 4 * (len(same) - 1 - i)
    return group


def _method(name: str, attr: int, ti: int, vtable_offset: int | None, types) -> Method:
    t = types.get(ti)
    return Method(name, METHOD_KIND.get((attr >> 2) & 7, 'plain'), ACCESS.get(attr & 3, ''),
                  parameter_types(ti, types), vtable_offset,
                  t.this_adjust if t is not None and t.leaf == LF_MFUNCTION else 0,
                  bool(attr & ATTR_COMPILER_GENERATED), ti)


@dataclass
class VTable:
    offset: int | None                 # object offset of the vfptr; within `vbase` when that is set
    vbase: str | None = None           # the virtual base whose vfptr this is
    path: list[str] = field(default_factory=list)   # bases from the class down to the introducer
    entries: list = field(default_factory=list)     # per slot: (introducing class, Method) or None
    mangled: list[str] = field(default_factory=list)  # the names of ??_7Class@@6B<names>@
    vbases: list[str] = field(default_factory=list)   # virtual bases on the path, deepest first
    next_mangle: str | None = None     # the name added if the mangled path is still ambiguous

    def label(self) -> str:
        where = f'vfptr@{self.offset:#x}' if self.offset is not None else 'vfptr@?'
        return f'{where} in virtual base {self.vbase}' if self.vbase else where


def derives(name: str, base: str, lookup, _depth: int = 0) -> bool:
    """Whether class ``name`` is ``base`` or has it among its bases."""
    if name == base:
        return True
    layout = lookup(name) if _depth < 24 else None
    return layout is not None and any(derives(b.name, base, lookup, _depth + 1) for b in layout.bases)


def _merge_overriders(shared: VTable, other: VTable, lookup) -> None:
    """A virtual base's table reached again by another path: keep each slot's final overrider."""
    for slot, entry in enumerate(other.entries):
        if entry is None:
            continue
        while len(shared.entries) <= slot:
            shared.entries.append(None)
        mine = shared.entries[slot]
        if mine is None or (mine[0] != entry[0] and derives(entry[0], mine[0], lookup)):
            shared.entries[slot] = entry


def _rebucket(tables: list[VTable]) -> bool:
    """Extend the mangled paths that are still ambiguous by one base; whether any changed."""
    buckets: dict[tuple[str, ...], list[VTable]] = {}
    for table in tables:
        buckets.setdefault(tuple(table.mangled), []).append(table)
    changed = False
    for same in buckets.values():
        if len(same) > 1:
            for table in same:
                if table.next_mangle:
                    table.mangled.append(table.next_mangle)
                    table.next_mangle = None
                    changed = True
    return changed


def vtables(layout: ClassLayout, lookup, _depth: int = 0) -> list[VTable]:
    """The vtables of ``layout``'s complete object; ``lookup(name)`` gives a base's ClassLayout.

    Tables come from the class's own vfptr and, in order, from each direct base;
    a virtual base's tables come once, through the first base that reaches it,
    and take the final overrider of each slot from every path. The primary table
    (the class's own vfptr, else the one at offset 0) takes the introducing
    virtuals at their recorded offsets; an override replaces every inherited
    entry with its key (name and parameter types; destructors match any
    destructor). ``mangled`` is the path the object's ``??_7`` symbol names: MSVC
    adds a base to the paths that would otherwise share a name (clang's
    MicrosoftVTableContext::computeVTablePaths; it matches VC6 here). A base that
    ``lookup`` cannot give leaves its tables out.
    """
    if _depth > 24:
        return []
    tables: list[VTable] = []
    if layout.vfptr is not None:
        tables.append(VTable(layout.vfptr, None, [layout.name], next_mangle=layout.name))
    seen: set[str] = set()
    for base in layout.bases:
        if base.virtual == 'indirect':
            continue                    # reached through the direct bases
        virtual = base.virtual == 'virtual'
        sub = lookup(base.name)
        if sub is None:
            continue
        for table in vtables(sub, lookup, _depth + 1):
            vbases = table.vbases + ([base.name] if virtual else [])
            if (virtual and base.name in seen) or seen & set(table.vbases):
                shared = next((t for t in tables if t.vbase == vbases[0] and t.offset == table.offset), None)
                if shared is not None:
                    _merge_overriders(shared, table, lookup)
                continue
            keep = table.mangled and table.mangled[-1] == base.name
            tables.append(VTable(table.offset if vbases else base.offset + table.offset,
                                 vbases[0] if vbases else None, [base.name] + table.path,
                                 list(table.entries), list(table.mangled), vbases,
                                 table.next_mangle if keep else base.name))
        if virtual:
            seen.add(base.name)
        seen |= {b.name for b in sub.bases if b.virtual}
    while _rebucket(tables):
        pass
    primary = tables[0] if layout.vfptr is not None else \
        next((t for t in tables if t.vbase is None and t.offset == 0), None)
    # Declared methods first: the compiler-generated __vecDelDtor records the
    # destructor's slot too and must not displace it.
    for method in sorted(layout.methods, key=lambda m: m.compiler_generated):
        if not method.is_virtual:
            continue
        if method.kind in INTRO_KINDS and method.vtable_offset is not None and primary is not None:
            slot = method.vtable_offset // 4
            while len(primary.entries) <= slot:
                primary.entries.append(None)
            if primary.entries[slot] is None or not method.compiler_generated:
                primary.entries[slot] = (layout.name, method)
            continue
        if method.compiler_generated:
            continue
        key = method.key()
        for table in tables:
            for slot, entry in enumerate(table.entries):
                if entry is not None and entry[1].key() == key:
                    table.entries[slot] = (layout.name, method)
    return tables


def method_slots(layout: ClassLayout, tables: list[VTable]) -> dict[int, list[tuple[VTable, int]]]:
    """{index in layout.methods: [(table, slot), ...]} for the virtual methods ``layout`` declares."""
    out: dict[int, list[tuple[VTable, int]]] = {}
    for index, method in enumerate(layout.methods):
        if not method.is_virtual:
            continue
        hits = []
        for table in tables:
            for slot, entry in enumerate(table.entries):
                if entry is not None and entry[0] == layout.name and entry[1] is method:
                    hits.append((table, slot))
        out[index] = hits
    return out


def class_layouts(types: dict[int, CvType]) -> dict[str, ClassLayout]:
    """{name: layout} of every complete class, struct and union record of one object."""
    out: dict[str, ClassLayout] = {}
    for ti, t in types.items():
        if t.leaf in CLASS_LEAVES and not t.forward and t.name not in out:
            layout = class_layout(ti, types)
            if layout is not None:
                out[t.name] = layout
    return out


# --------------------------------------------------------------------------
# Symbols (.debug$S): procedures and their frame locals
# --------------------------------------------------------------------------

@dataclass
class CvLocal:
    name: str
    bprel: int
    type_index: int
    block: int          # nesting depth: 0 = function scope, 1+ = S_BLOCK32 nesting
    block_id: int       # id of the innermost enclosing block (0 = function scope)
    size: int | None = None
    register: int | None = None   # S_REGISTER locals (not on the frame)


@dataclass
class CvProc:
    name: str
    length: int
    locals: list[CvLocal] = field(default_factory=list)
    blocks: list[tuple[int, int, int, int]] = field(default_factory=list)   # (id, parent, offset, length)


def parse_cv_procs(raw: bytes) -> list[CvProc]:
    """Parse a .debug$S section (C11) into procedures with their frame locals.

    Only the records the frame layout needs are read: S_GPROC32_ST/S_LPROC32_ST
    (0x100a/0x100b), S_BPREL32_ST (0x1006), S_REGISTER_ST (0x1001), S_BLOCK32
    (0x207) and S_END (0x6).
    """
    procs: list[CvProc] = []
    pos = 4 if raw[:4] == CV_SIGNATURE_C11 else 0
    cur: CvProc | None = None
    block_stack: list[int] = []
    next_block = 0
    while pos + 4 <= len(raw):
        length, kind = struct.unpack_from('<HH', raw, pos)
        if length < 2:
            break
        body = raw[pos + 4:pos + 2 + length]
        if kind in (0x100a, 0x100b):
            plen = struct.unpack_from('<I', body, 12)[0]
            cur = CvProc(pascal(body, 35), plen)
            procs.append(cur)
            block_stack = []
        elif kind == 0x6:
            if block_stack:
                block_stack.pop()
            else:
                cur = None
        elif kind == 0x207 and cur is not None:
            blen, boff = struct.unpack_from('<II', body, 8)
            next_block += 1
            parent = block_stack[-1] if block_stack else 0
            cur.blocks.append((next_block, parent, boff, blen))
            block_stack.append(next_block)
        elif kind == 0x1006 and cur is not None:
            off, ti = struct.unpack_from('<iI', body, 0)
            cur.locals.append(CvLocal(pascal(body, 8), off, ti, len(block_stack),
                                      block_stack[-1] if block_stack else 0))
        elif kind == 0x1001 and cur is not None:
            ti, reg = struct.unpack_from('<IH', body, 0)
            cur.locals.append(CvLocal(pascal(body, 6), 0, ti, len(block_stack),
                                      block_stack[-1] if block_stack else 0, register=reg))
        pos += 2 + length
    return procs


def debug_sections(obj) -> tuple[CvTypes, list[CvProc]]:
    """The types and procedures of a CoffObject's .debug$T and .debug$S sections."""
    types = CvTypes()
    procs: list[CvProc] = []
    for sec in obj.sections:
        raw = obj.data[sec.raw_ptr:sec.raw_ptr + sec.raw_size]
        if sec.name == '.debug$T':
            types.update(parse_cv_types(raw))
        elif sec.name == '.debug$S':
            procs.extend(parse_cv_procs(raw))
    types._by_name = None
    return types, procs
