# VisibilityQuadTree.cpp

The scene's object tree, `VisibilityQuadTree`: a QuadTree that is also a
GameObject. Each frame its nodes' walk gathers the ones inside the view
frustum, and a debug toggle draws their boxes. The unit also holds the
clipper's frustum tests and projections, which other units call
(`src/krusty2/VisibilityQuadTree.cpp`, `src/krusty2/VisibilityQuadTree.h`).
Every function matches retail except VisibilityClipper::TestBox.

## Unit

The `__FILE__` string confirms the unit; TestBox and its corner array moved
in from a sample ([ORIGINAL_UNITS.md](ORIGINAL_UNITS.md)). The slices that
joined other units to it have their own docs:
[VISIBILITY_CONNECTIONS.md](VISIBILITY_CONNECTIONS.md) (the clipper's
methods), [CLIPPER_GLOBAL_CONNECTIONS.md](CLIPPER_GLOBAL_CONNECTIONS.md) (the
clipper pointer), [FROZEN_CAMERA_CONNECTIONS.md](FROZEN_CAMERA_CONNECTIONS.md)
(the frozen camera) and [VISIBILITYQUADTREE.md](#visibility-control-storage)
(the debug toggles and the query time). [NAMING.md](NAMING.md) has the
names' evidence, among it the render context and the camera the walks read.

## Class

From RTTI and the bytes (tier 1):

- `.?AVVisibilityQuadTree@@` derives from QuadTree (mdisp 0) and GameObject
  (mdisp 0x874), plain inheritance. The primary vtable `0x00558dfc` at
  offset 0 has QuadTree's two slots; the secondary vtable `0x00558d8c` at
  0x874 has GameObject's 27. QuadTree is 0x874 bytes (Quadtree.h), so
  GameObject sits right behind it.
- `.?AVVisibilityQuadTreeNode@@` derives from QuadTreeNode, vtable
  `0x00558e08`. The node declares no destructor: its deleting destructor
  `0x0052d530` calls the core `0x0052d550`, a jump to QuadTreeNode's
  `0x004dd0c0`.
- The constructor `0x0052d340` inlines QuadTree's (there is no out-of-line
  QuadTree constructor) and calls GameObject's constructor `0x00468ca0` on
  this+0x874.

## Data

### The file statics

The unit's `.CRT$XCU` entries 340-347 run in this order: an empty static
(`0x0052d2c0`), the frozen camera (`0x0052d2e0`), the query timer
(`0x0052d320`), Math3D.h's four vectors (`0x0052fdc0..`) and a second empty
static (`0x0052f080`, after RenderPost3D in the code, where the source
defines it). The empty statics' addresses never appear in the code, so
their types are unknown; a type with an empty user constructor reproduces
their initializers. VisibilityQuadTree.cpp tags `UnknownVisibilityStatic`
`//! codegen`.

### The clipper object

`g_visibilityClipper` (`0x00575a98`, initialised `.data`) holds `0x0068acd4`,
the address of a `.bss` object no method reads fields from
([CLIPPER_GLOBAL_CONNECTIONS.md](CLIPPER_GLOBAL_CONNECTIONS.md)). Best
guess: that object is the second empty static (its initializer `0x0052f080`
is a bare return), a VisibilityClipper. The class has no constructor, so the
source's VisibilityClipper static does not reproduce that initializer.
Every caller loads ecx from the pointer and the methods are thiscall;
CullQuad keeps ecx intact to pass it on to CullPolygon. The methods lie
between that initializer and the Math3D.h vector initializers (`0x0052fdc0`), so
they are this unit's (strong inference from the code range). TestBox's matrix
is camera+0xec; its seventh argument is never read, but its callers pass an
address there (`lea` at `0x00443d74` and `0x004822f2`), so it is a pointer.

### VisibilityClipPoint

Retail reserves 0x20 bytes for a clip-space point in ProjectPoint,
ProjectVertices and SphereInFrustum, and `s_boxCorners` is eight of them; the
last four floats are never used. VisibilityQuadTree.h tags the unused member
`//! codegen`.

## Functions

### VisibilityClipper::TransformVectors

`0x0052f0a0`, exact. Accumulating `t += ...` statements keep retail's x, z, y
term order; VC6 reorders a single sum expression (the term order of
a + b + c does not follow the source). VisibilityQuadTree.cpp tags it
`//! codegen`.

### VisibilityClipper::ProjectVertices

`0x0052f190`, exact. The x87 operand order of the twelve products follows
the age of their leaves ([VC6_OPERAND_ORDER.md](VC6_OPERAND_ORDER.md)):
`vertex`, a local copy of the vertex cursor, makes the vertex components
newer than the matrix parameter's elements; the parenthesised x sum and the
second matrix name (`matrix`) used by the row-0 terms of y and z give
retail's order in every product. VisibilityQuadTree.cpp tags it
`//! codegen`.

### VisibilityClipper::TestBox

`0x0052f570`, near miss: strict 1000 of 1358 bytes, 388 of 464 instructions
aligned, 1353 bytes compiled (re-measured 2026-12-07). VisibilityQuadTree.cpp
tags it `//! nonmatching`. Not taken (2026-12-07): the first corner's y scale
written `corner->y * ((float)camera->viewport[3] * inverse)`, the form the
loop's x scale has, which the mutation sweep scored 0.816 -> 0.882 (strict
984, 419 aligned). The first corner's own instructions are the same in both
forms; the gain is in the screen-rectangle loop after them, and a copy of a
corner field into a new local, which no one would write, gives almost the
same gain (0.880). Griddraw.cpp and D3DIMSoultreeShadow.cpp call this
body directly, as retail has a single function.

Retail rounds the screen rectangle with its inline-asm fistp helper (current
rounding mode, round-to-nearest-even; `0x0052f92a..0x0052fa17`;
FloatToIntFistp.h, [INLINE_ASM_FLOATTOINT.md](INLINE_ASM_FLOATTOINT.md)),
which also gives the body its EBP frame. A box corner near or behind the eye
plane (small or negative w) projects outside int, or to an infinity or NaN
when w is 0, where the 32-bit store gives 0x80000000.

Compared with retail instruction by instruction, the outcodes, the trivial
accepts, the shared-bit reject, the projection, the clamp and the viewport
offset agree. With the split arrays and the parenthesised x scale, 0 of 6000
runs of `tools/emu_cases/visibility_testbox.py` differ under 53- and 24-bit
precision.

The source shapes that give retail's code:

- The centre's trivial accept sums each row's z term first and tests x, then
  y, then z on the unrounded sums.
- The corner products sit in twelve two-float arrays, written in retail's
  straight-line order, rather than one `px[4][2]`: with one array VC6
  reassociates the corner sums as x+z+y, which rounds differently from
  retail's x+y+z under 24-bit precision (`tools/emu_cases/visibility_testbox.py`).
- The corner outcode is written out in the loop on `s_boxCorners[i]`. An
  inline taking floats by value copies w and x to temporaries; one taking the
  point keeps a corner pointer at .w, where retail indexes from .y.
- One `code` serves the centre and corner tests (retail's frame 0x68 and the
  zero in esi).
- The camera's viewport size is read per use, and the clamp is written back
  into screenRect before the origin offset. Reading the height per use lets
  VC6 reassociate the corner y scale to (h * inverse) * y, which differs under
  24-bit precision (86 of 1000 runs); the parenthesised (h * y) * inverse
  keeps retail's order. The clamp compares signed, as retail does.

What remains is in the screen-rectangle loop and the clamp. Retail steps a
pointer at `s_boxCorners[i].x` with a signed compare against `0x0068acc8`.
It copies each corner value into the helper's argument through the FPU
(`fld; fstp`), reusing the dead matrix and extent argument slots, where VC6
gives an integer move. It compares as `r >= viewport` with the viewport size
as the default, and orders the px/py frame arrays the other way.

Forms tried on 2026-11-29 (none kept):

- `s_boxCorners[i]` indexed directly in that loop: retail's .x base and
  signed compare; strict 999, aligned 440/464.
- The same, with the clamps written `viewport < r ? viewport : r`: aligned
  444/464, but strict 998 (the code is 1 byte short, so the bytes after it
  shift). Still left: the four integer-move argument copies, the cmp operand
  order and the px/py frame-slot swap.
- A `for (corner = ...; corner < &s_boxCorners[8]; corner++)` loop: strict
  1107/1361, but only by position. It compares with an unsigned jb, while
  retail's signed jl shows an int index, and it is 3 bytes longer.
- Locals for the projected x/y; an inline range-extend helper by value or
  reference; locals for the clamped edges. All of these are worse (strict
  586 to 984).

### VisibilityClipper::SphereInFrustum

`0x0052fbb0`, exact. `side` is taken before the depth is computed: VC6 homes
`depth` and `nearDepth` in the dead camera and center argument slots in the
order of the arguments' first use, and the address of the side-plane column
is the camera's first use ([VC6_FRAME_LAYOUT.md](VC6_FRAME_LAYOUT.md)).
VisibilityQuadTree.cpp tags it `//! codegen`.

## Visibility control storage

`src/krusty2/VisibilityQuadTree.cpp` defines three mutable four-byte cells
that its debug drawing, key handler and query use. Their retail addresses lie
in the writable `.data` section's zero-filled virtual tail (`.bss`); none has
file-backed initial bytes.

| Cell | Retail address | Decoded use |
| --- | --- | --- |
| `g_visibilityQueryTicks` | `0x0068ab88` | Stores the clock difference around the query and supplies profiling reads |
| `g_visibilityDebugDraw` | `0x0068ab9c` | Updated to `1 - value` for input code `0x44`; gates debug drawing |
| `g_visibilityFreeze` | `0x0068aba0` | Updated to `1 - value` for input code `0x57`; selects the saved camera |

The names are provisional. The unit is strong inference: all three cells lie
inside VisibilityQuadTree.cpp's own `.bss` block, between statics the unit
defines and binds. The query cell follows the frozen camera
(`0x0068a968`..`0x0068ab87`) and precedes the query timer at `0x0068ab90`;
the two toggle cells follow the timer and precede `g_collisionQuadTree`
(`0x0068aba4`) and the unit's Math3D.h vectors (`0x0068aba8`..). They are
separate globals, not a recovered contiguous structure. Until W4 U5 they were
defined in a file of their own, `VisibilityControlState.cpp`; the unit now
defines them where it declared them `extern`, before their first user.

The exhaustive encoded-address scan finds nine references:

| Cell | Operand addresses |
| --- | --- |
| Query ticks | `0x52ef99`, `0x52efc2`, `0x52f02d` |
| Debug draw | `0x52e3b1`, `0x52eee0`, `0x52eeed` |
| Freeze | `0x52ef11`, `0x52ef1e`, `0x52ef5c` |

Every reference belongs to one of three complete, independently strict source
consumers: debug drawing at `0x52e3b0` (148 bytes), OnControlPress at `0x52eec0`
(135 bytes), and PrepareGeometry at `0x52ef50` (252 bytes). Their declarations,
instructions and destination bindings are unchanged. The regression retains
all nine DIR32 destinations and the actual read/write sequences. It also
checks the camera copy's 0x88 DWORD count and the per-frame query's explicit
`-0x874` receiver adjustment; it does not collapse the secondary GameObject
base into the primary QuadTree pointer.

In the unit's authentic VC6 object the three are public definitions in its
`.bss` section, at offsets VC6 chooses; no code section changed when they
moved in.

`tests/test_visibility_control_state.py` checks PE section flags and zero-fill
extent, complete explicit address coverage, all three full strict consumers,
and the three definitions in the unit's `.bss`. This is storage and
instruction evidence; it does not execute keyboard events, camera freezing,
scene queries or rendering. The explicit address scan does not exclude
possible indirect uses.

```powershell
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
$env:PYTHONPATH='.;tests'
python -m unittest test_visibility_control_state -v
```
