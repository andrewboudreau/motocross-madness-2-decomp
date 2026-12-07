# GraphicsTest (debug drawing base)

`src/krusty2/core/GraphicsTest.cpp` holds retail `0x0047bc70..0x0047c87c`:
the constructor, the destructor, the line, circle, sphere, box and marker
helpers, the colour setters and the four Math3D.h vector initializers. The
class name comes from RTTI (tier 1); there is no `__FILE__` literal, so the
file name is ours (tier 3). The 18 functions listed in
`src/krusty2/core/targets.json` are exact. `DrawCircle` is the near miss.

## DrawCircle `0x0047bd10` (917 bytes)

885 of 917 bytes in place, 269 of 273 instructions aligned (836 and 268
before 2026-12-07). Two operand orders remain (confirmed from the listing):

- The second inline cross product, `v = CrossProduct(n, u)` at
  `0x0047bda4..0x0047bde4`. Retail loads n's component first in all three
  rows (`fld [esp + 0x28]; fmul [esp + 0x20]`). VC6 here loads u's component
  first, which it reads from the first product's temporary.
- The x component of the centre sum at `0x0047bfc2`. Retail loads the point
  first (`fld [ecx]; fadd [edx]`), VC6 here the centre. The y and z
  components match.

### Basis stores (adopted 2026-12-07)

The basis rows are written through Matrix4's `(row, column)` accessor
(`basis(0, 0) = v.x`). In retail's transform, each row loads the matrix
element before the vector component, and the first element load
(`fld [esp + 0x68]`) is hoisted above the by-value copy of the point. Only
two kinds of store give that order. With member stores
(`basis._11 = v.x`) or `basis.m[0][0] = v.x` stores, VC6 loads the vector
first. How the helper reads the matrix (`m->_11`, `m->m[0][0]`,
`(*m)(0, 0)`) makes no difference, and neither does a `const Matrix4*`
local. Whole-row struct copies (`*(Vec3*)&basis._11 = v` or `memcpy`) also
load the matrix first, but they reorder the basis block (367 of 927).

The accessor is the D3DMATRIX D3D_OVERLOADS member, and CarProcedural's
sensor frame is written with it in the same way (`transform(0, 0) =
rightAxis.x`). Inference (tier 2): a store through the accessor creates no
leaf for the element, so the elements are the newer leaves at the products
([VC6_OPERAND_ORDER](VC6_OPERAND_ORDER.md) section 1.2).

Two earlier forms still give retail's code with the accessor stores:

- Storing the point as x, z, y, with the constant y last. This puts the
  `[eax - 4]` store where retail has it. x, y, z gives 871, y, x, z 854.
- Passing `points[i]` rather than `*point` as the transform's by-value
  argument. `*point` gives 881.

### Second cross product

Retail copies `*axis` into `[esp + 0x24]`, and that slot later receives n
from `CrossProductCall`. v takes the first product's slot (`[esp + 0x18]`).
So retail's copy is n itself (strong inference from the slots), which the
source writes as `Vec3 n = *axis;`.

When n is a named copy in the if block, VC6 always loads the first product
first. Forms tried on 2026-12-07 with the accessor stores (score in bytes in
place):

- n by assignment, or `Vec3 u, n, v;` declared first: 885.
- n copied before the first product: 820.
- v holding the first product, then `u = v;`: 881.
- The first product computed from n: 139; from n and the axis members: 161.
- d3dvec.inl-style `operator[]` cross helpers, with or without
  parentheses, for either product: 839 to 881.
- Constructor-form cross helpers: 843 to 866.
- The first product with by-value parameters: 115.

With the member stores: `Vec3 n(axis->x, axis->y, axis->z)` 123, a
member-wise copy 127, the first product computed from n 140.

Two forms load n's component first. In the first, the second product is an
inline whose first parameter is by value (`Cross(Vec3 a, const Vec3& b)`
called with `*axis`, 897). In the second, the copy is a local of a nested
block (`{ Vec3 w = *axis; v = CrossProduct(w, u); }`, 897). Both pack v
into the copy's slot and n into the first product's slot, which is the
reverse of retail. Four declaration orders and scopes left that packing
unchanged. Neither form reads naturally, so neither is adopted.

### Centre sum

With the accessor stores, `*point += *center`, `points[i] += *center` and
a component-wise sum compile the same (885). Storing x, z or y through
`point->` gives 885, 881 and 838. Declaring the pointer before the stores,
or `0.0f` for the y store, changes nothing.

### Forms before 2026-12-07

These were scored with member stores, and all gave 836 unless noted:

- the matrix by reference;
- the three other parameter orders;
- a caller-side Vec3 copy;
- parenthesised or regrouped row sums;
- matrix-first products in the source;
- a transform that copies `*out` itself;
- a component-wise centre sum.

These scored lower:

| Form | Bytes in place |
|---|---|
| `const Vec3* c = center; *point += *c` (fixes x, flips y) | 834 |
| `const Vec3& in` copied inside the helper | 834 |
| float locals for the components | 832 |
| a `const Matrix4* m = &basis` local | 828 |
| `points[i] += *center` | 828 |
| `&points[i]` as the output argument | 828 |
| a Vec3-returning helper | 528 |
| `*point = *point + *center` | 500 |
| the pointer local also used for the cos and sin stores | 799 |

The last of these is the pointer local that made DrawBox exact.

## Checks

Both control words differ in 0 of 400 runs, and the axis-basis probe is
reached in 626 retail runs. The other 18 targets stay exact.

```bash
PYTHONPATH=. python tools/match_one.py src/krusty2/core/GraphicsTest.cpp 0x47bd10 917 DrawCircle -q
PYTHONPATH=. python tools/emu_diff.py --compile graphics_test_draw_circle -n 400 --fpcw 0x27f,0x7f
PYTHONPATH=. python tools/unit_flag_matrix.py src/krusty2/core/GraphicsTest.cpp
```
